#include "private.h"
#include "../core/internal.h"
#include "../core/session_private.h"
#include "../core/default_profile.h"

#include <generated/typed/product_profile.h>
#include <nuttx/irq.h>
#include <nuttx/typed/device.h>
#include <assert.h>
#include <string.h>

#define UART_ALLOC(n) ((n) > 0 ? (n) : 1)
#ifndef OS_CFG_UART_RX_ALIGNMENT
#  define OS_CFG_UART_RX_ALIGNMENT 1u
#endif
#define UART_ALIGN(n) (((n) + OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT - 1) / \
                       OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT * \
                       OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT)
_Static_assert(OS_CFG_UART_RX_ALIGNMENT != 0u &&
               (OS_CFG_UART_RX_ALIGNMENT &
                (OS_CFG_UART_RX_ALIGNMENT - 1u)) == 0u,
               "UART RX pool alignment is a power of two");

spinlock_t g_uart_lock = SP_UNLOCKED;
static struct uart_adapter g_uart_adapters[UART_ALLOC(OS_CFG_UARTS_COUNT)];
static struct os_uart_session_record
  g_uart_session_records[UART_ALLOC(OS_CFG_UART_SESSION_SLOTS_TOTAL)];
static struct os_uart_rx_chunk_slot
  g_uart_chunks[UART_ALLOC(OS_CFG_UART_RX_CHUNK_SLOTS_TOTAL)];
static os_uart_backend_rx_slot
  g_uart_backend_slots[UART_ALLOC(OS_CFG_UART_RX_CHUNK_SLOTS_TOTAL)];
static _Alignas(OS_CFG_UART_RX_ALIGNMENT) uint8_t
  g_uart_rx_bytes[UART_ALLOC(OS_CFG_UART_RX_RING_BYTES_TOTAL)];
static struct os_uart_packet_slot
  g_uart_packets[UART_ALLOC(OS_CFG_UART_PACKET_SLOTS_TOTAL)];
static _Alignas(OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT) uint8_t
  g_uart_packet_payload[UART_ALLOC(OS_CFG_UART_PACKET_PAYLOAD_BYTES_TOTAL)];
static struct os_uart_assembler_state
  g_uart_assemblers[UART_ALLOC(OS_CFG_UART_ASSEMBLERS_TOTAL)];
static struct os_uart_packet_receipt
  g_uart_receipts[UART_ALLOC(OS_CFG_UART_METADATA_RECEIPTS_TOTAL)];
static struct os_uart_packet_receipt
  g_uart_diag_receipts[UART_ALLOC(OS_CFG_UART_DIAG_RECEIPTS_TOTAL)];
static struct os_uart_subscriber
  g_uart_subscribers[UART_ALLOC(OS_CFG_UART_SUBSCRIBERS_TOTAL)];
static struct uart_transfer
  g_uart_transfers[UART_ALLOC(OS_CFG_UART_REQUEST_SLOTS_TOTAL)];
static uint8_t g_uart_copy_tx[UART_ALLOC(OS_CFG_UART_COPY_TX_BYTES_TOTAL)];

os_result uart_result(uint32_t code)
{
  os_result result = {0};
  result.code = code;
  result.domain = OS_DOMAIN_UART;
  return result;
}

struct uart_adapter *uart_find_adapter(os_descriptor_id descriptor)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_UARTS_COUNT; i++)
    {
      if (g_uart_adapters[i].descriptor == descriptor)
        {
          return &g_uart_adapters[i];
        }
    }

  return NULL;
}

void uart_state_set(struct uart_adapter *adapter, uint32_t state)
{
  irqstate_t flags = spin_lock_irqsave(&g_uart_lock);
  adapter->state.state = state;
  if (adapter->session_record != NULL &&
      adapter->session_record->session == adapter->session)
    {
      adapter->session_record->last_state = adapter->state;
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
}

static struct os_uart_session_record *uart_find_record(
    struct os_session_core *session)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_UART_SESSION_SLOTS_TOTAL; i++)
    {
      if (g_uart_session_records[i].in_use &&
          g_uart_session_records[i].session == session)
        {
          return &g_uart_session_records[i];
        }
    }

  return NULL;
}

static void uart_session_record_release(void *context)
{
  struct os_uart_session_record *record = context;
  irqstate_t flags = spin_lock_irqsave(&g_uart_lock);
  if (record->adapter->session_record == record &&
      !record->adapter->opened)
    {
      record->adapter->session_record = NULL;
    }

  record->session = NULL;
  record->in_use = 0;
  spin_unlock_irqrestore(&g_uart_lock, flags);
}

static os_result uart_open_prepare(struct os_session_core *session,
                                   void *context)
{
  const os_uart_open_options *options = context;
  const struct os_typed_backend *backend;
  struct uart_adapter *adapter;
  os_result result;
  irqstate_t flags;

  result = os_typed_session_backend(session, OS_FAMILY_UART, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->pending_session != NULL || adapter->opened)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_BUSY);
    }

  adapter->pending_session = session;
  adapter->open_options = *options;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

static void uart_open_rollback(struct os_session_core *session,
                               void *context)
{
  const struct os_typed_backend *backend;
  struct uart_adapter *adapter;
  irqstate_t flags;

  (void)context;

  if (os_typed_session_backend(session, OS_FAMILY_UART,
                               &backend).code != OS_OK)
    {
      return;
    }

  adapter = backend->context;
  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->pending_session == session)
    {
      adapter->pending_session = NULL;
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
}

os_result os_uart_validate_default_options(
    const os_uart_default_options *options, uint32_t byte_length)
{
  const os_uart_open_options *open;
  const os_uart_config *line;

  if (options == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (byte_length < sizeof(*options))
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  open = &options->open;
  line = &options->initial_line;
  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_size > byte_length ||
      options->abi.abi_major != 1 ||
      open->abi.abi_size < sizeof(*open) ||
      open->abi.abi_major != 1 ||
      open->rx_profile.abi.abi_size < sizeof(open->rx_profile) ||
      open->rx_profile.abi.abi_major != 1 ||
      line->abi.abi_size < sizeof(*line) ||
      line->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  if (open->flags != 0 || open->reserved != 0 ||
      open->rx_ring_bytes == 0 || open->rx_chunk_bytes == 0 ||
      open->rx_ring_bytes % open->rx_chunk_bytes != 0 ||
      open->rx_ring_bytes / open->rx_chunk_bytes < 2 ||
      line->reserved != 0 || line->baudrate == 0 ||
      (line->data_bits != 7 && line->data_bits != 8) ||
      line->parity > OS_UART_PARITY_ODD ||
      line->stop_half_bits < 2 || line->stop_half_bits > 4 ||
      line->flow_control > OS_UART_FLOW_RTS_CTS ||
      line->rs485_mode > OS_UART_RS485_HALF_DUPLEX ||
      (line->flow_control != OS_UART_FLOW_NONE &&
       line->rs485_mode != OS_UART_RS485_OFF) ||
      (line->rs485_mode == OS_UART_RS485_OFF &&
       (line->de_assert_ns != 0 || line->de_release_ns != 0)))
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (open->rx_profile.mode == OS_UART_RX_RAW_CHUNK)
    {
      if (open->rx_profile.delimiter != OS_UART_DELIMITER_NONE ||
          open->rx_profile.max_packet_bytes != 0 ||
          open->rx_profile.packet_pool_count != 0)
        {
          return uart_result(OS_INVALID_ARGUMENT);
        }
    }
  else if (open->rx_profile.mode == OS_UART_RX_DELIMITED_PACKET)
    {
      uint32_t minimum = open->rx_profile.delimiter ==
                         OS_UART_DELIMITER_CRLF ? 2 : 1;
      if (open->rx_profile.delimiter < OS_UART_DELIMITER_CR ||
          open->rx_profile.delimiter > OS_UART_DELIMITER_CRLF ||
          open->rx_profile.packet_pool_count < 2 ||
          open->rx_profile.max_packet_bytes < minimum)
        {
          return uart_result(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  return uart_result(OS_OK);
}

static os_result uart_backend_finalize(void *context,
                                        struct os_session_core *session)
{
  struct uart_adapter *adapter = context;
  os_uart_rx_drop drop;
  os_uart_event event;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  (void)session;

  if (adapter->close_finalized)
    {
      return uart_result(OS_OK);
    }

  if (adapter->rx_bound && !adapter->rx_quiesced)
    {
      return uart_result(OS_BUSY);
    }

  memset(&drop, 0, sizeof(drop));
  drop.reason = OS_UART_DROP_READY_ON_CLOSE;
  drop.bytes_count_valid = 1;
  drop.packets_count_valid = 1;
  flags = spin_lock_irqsave(&g_uart_lock);
  for (i = 0; i < adapter->packet_count; i++)
    {
      if (adapter->packets[i].owner == UART_SLOT_READY)
        {
          drop.discarded_bytes += adapter->packets[i].view.length;
          drop.discarded_packets++;
        }
    }

  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].owner == UART_SLOT_READY)
        {
          drop.discarded_bytes += adapter->chunks[i].view.length;
        }
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (drop.discarded_bytes != 0 || drop.discarded_packets != 0)
    {
      memset(&event, 0, sizeof(event));
      event.abi.abi_size = sizeof(event);
      event.abi.abi_major = 1;
      event.kind = OS_UART_EVENT_RX_DISCARD;
      event.data.drop = drop;
      result = uart_diag_publish(adapter, &event);
      if (result.code != OS_OK)
        {
          return result.code == OS_NO_MEMORY ? uart_result(OS_BUSY) :
                 result;
        }
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  for (i = 0; i < adapter->packet_count; i++)
    {
      if (adapter->packets[i].owner == UART_SLOT_READY)
        {
          adapter->state.rx_available_bytes -=
              adapter->packets[i].view.length;
          adapter->packets[i].owner = UART_SLOT_FREE;
        }
    }

  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].owner == UART_SLOT_READY)
        {
          adapter->state.rx_available_bytes -=
              adapter->chunks[i].view.length;
          adapter->chunks[i].owner = UART_SLOT_FREE;
        }
    }

  adapter->close_finalized = true;
  spin_unlock_irqrestore(&g_uart_lock, flags);

  return uart_result(OS_OK);
}

os_result os_uart_open(const char *path, const os_uart_open_options *options,
                       os_uart_session **out)
{
  os_device_open_options common;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (path == NULL || options == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1 ||
      options->rx_profile.abi.abi_size < sizeof(options->rx_profile) ||
      options->rx_profile.abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  if ((options->flags & ~(OS_OPEN_CONFIG_OWNER | OS_OPEN_SHARED)) != 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if ((options->flags & OS_OPEN_SHARED) != 0)
    {
      return uart_result(OS_UNSUPPORTED);
    }

  if (options->flags != OS_OPEN_CONFIG_OWNER || options->reserved != 0 ||
      options->rx_ring_bytes == 0 || options->rx_chunk_bytes == 0 ||
      options->rx_ring_bytes % options->rx_chunk_bytes != 0 ||
      options->rx_ring_bytes / options->rx_chunk_bytes < 2)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  memset(&common, 0, sizeof(common));
  common.abi.abi_size = sizeof(common);
  common.abi.abi_major = 1;
  common.flags = options->flags;
  return os_typed_view_open_path_ex(path, OS_FAMILY_UART, &common,
      uart_open_prepare, uart_open_rollback, (void *)options,
      (void **)out);
}

static os_result uart_failed_open_cleanup(void *context,
                                           struct os_session_core *session)
{
  struct uart_adapter *adapter = context;
  os_result result;
  irqstate_t flags;

  if (adapter->session != session)
    {
      return uart_result(OS_OK);
    }

  if (adapter->rx_active)
    {
      result = uart_rx_stop(adapter);
      return result.code == OS_OK ? uart_result(OS_BUSY) : result;
    }

  result = uart_rx_cleanup(adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (!adapter->failed_open_shutdown)
    {
      result = adapter->ops->shutdown(adapter->context);
      if (result.code != OS_OK)
        {
          return result;
        }

      adapter->failed_open_shutdown = true;
    }

  if (adapter->rx_bound)
    {
      result = os_typed_session_producer_unbind(session);
      if (result.code != OS_OK)
        {
          return result;
        }

      adapter->rx_bound = false;
    }

  if (adapter->rx_producer_lease)
    {
      result = os_typed_session_producer_lease_return(session);
      if (result.code != OS_OK)
        {
          return result;
        }

      adapter->rx_producer_lease = false;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->opened = false;
  adapter->configured = false;
  adapter->session = NULL;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

static os_result uart_backend_open(void *context,
                                   struct os_session_core *session,
                                   const os_device_open_options *options)
{
  struct uart_adapter *adapter = context;
  const os_cfg_uart_capacity *row;
  const struct os_typed_backend *backend;
  const os_uart_default_options *defaults;
  const void *default_view;
  os_typed_source_key default_key = {0, 2003};
  uint32_t default_bytes;
  os_uart_capabilities caps;
  os_uart_open_options selected;
  os_uart_config initial_line;
  os_uart_config actual_line;
  struct os_uart_session_record *record = NULL;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  result = os_typed_session_uart_capacity(session, &row);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (row->rx_ring_bytes == 0 || row->rx_chunk_slots < 2 ||
      row->rx_chunk_bytes == 0 || adapter->tx_request_quota == 0)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  result = os_typed_session_backend(session, OS_FAMILY_UART, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_default_get(session, default_key,
                                         &default_view, &default_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }

  defaults = default_view;
  result = os_uart_validate_default_options(defaults, default_bytes);
  if (result.code != OS_OK)
    {
      return result;
    }

  if ((options->flags & ~(OS_OPEN_CONFIG_OWNER | OS_OPEN_SHARED)) != 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if ((options->flags & OS_OPEN_SHARED) != 0)
    {
      return uart_result(OS_UNSUPPORTED);
    }

  selected = defaults->open;
  selected.flags = options->flags;
  initial_line = defaults->initial_line;

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->opened)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_BUSY);
    }

  if (adapter->pending_session != NULL &&
      adapter->pending_session != session)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_BUSY);
    }

  if (adapter->pending_session == session)
    {
      selected.rx_ring_bytes = adapter->open_options.rx_ring_bytes;
      selected.rx_chunk_bytes = adapter->open_options.rx_chunk_bytes;
      selected.rx_profile = adapter->open_options.rx_profile;
    }
  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (selected.rx_ring_bytes > row->rx_ring_bytes ||
      selected.rx_chunk_bytes > row->rx_chunk_bytes ||
      selected.rx_ring_bytes / selected.rx_chunk_bytes >
          row->rx_chunk_slots)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = adapter->ops->describe(adapter->context, &caps);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (caps.abi.abi_size < sizeof(caps) ||
      caps.abi.abi_major != 1 ||
      caps.baudrate_min == 0 ||
      caps.baudrate_min > caps.baudrate_max ||
      (caps.data_bits_mask & ((1u << 7) | (1u << 8))) == 0 ||
      caps.rx_ring_max_bytes == 0 ||
      caps.rx_chunk_max_bytes == 0 ||
      caps.max_tx_bytes == 0 || caps.max_requests == 0)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  if (selected.rx_ring_bytes > caps.rx_ring_max_bytes ||
      selected.rx_chunk_bytes > caps.rx_chunk_max_bytes ||
      caps.max_tx_bytes == 0 || caps.max_requests == 0)
    {
      return uart_result(OS_UNSUPPORTED);
    }

  if (caps.max_requests > adapter->tx_request_quota)
    {
      caps.max_requests = adapter->tx_request_quota;
    }

  if (caps.rx_ring_max_bytes > row->rx_ring_bytes)
    {
      caps.rx_ring_max_bytes = row->rx_ring_bytes;
    }

  if (caps.rx_chunk_max_bytes > row->rx_chunk_bytes)
    {
      caps.rx_chunk_max_bytes = row->rx_chunk_bytes;
    }

  if (caps.max_packet_bytes > row->max_packet_bytes)
    {
      caps.max_packet_bytes = row->max_packet_bytes;
    }

  if (caps.packet_pool_max_count > row->packet_pool_count)
    {
      caps.packet_pool_max_count = row->packet_pool_count;
    }

  if (initial_line.baudrate < caps.baudrate_min ||
      initial_line.baudrate > caps.baudrate_max ||
      (caps.data_bits_mask & (1u << initial_line.data_bits)) == 0 ||
      (initial_line.flow_control == OS_UART_FLOW_RTS_CTS &&
       (caps.flags & OS_UART_CAP_RTS_CTS) == 0) ||
      (initial_line.rs485_mode == OS_UART_RS485_HALF_DUPLEX &&
       (caps.flags & OS_UART_CAP_RS485) == 0) ||
      (initial_line.rx_idle_us != 0 &&
       (caps.flags & OS_UART_CAP_IDLE_DETECT) == 0))
    {
      return uart_result(OS_UNSUPPORTED);
    }

  if (selected.rx_profile.mode == OS_UART_RX_RAW_CHUNK)
    {
      if (selected.rx_profile.delimiter != OS_UART_DELIMITER_NONE ||
          selected.rx_profile.max_packet_bytes != 0 ||
          selected.rx_profile.packet_pool_count != 0)
        {
          return uart_result(OS_INVALID_ARGUMENT);
        }
    }
  else if (selected.rx_profile.mode == OS_UART_RX_DELIMITED_PACKET)
    {
      uint32_t minimum = selected.rx_profile.delimiter ==
                         OS_UART_DELIMITER_CRLF ? 2 : 1;
      if (selected.rx_profile.delimiter < OS_UART_DELIMITER_CR ||
          selected.rx_profile.delimiter > OS_UART_DELIMITER_CRLF ||
          selected.rx_profile.packet_pool_count < 2 ||
          selected.rx_profile.packet_pool_count > row->packet_pool_count ||
          selected.rx_profile.packet_pool_count >
              caps.packet_pool_max_count ||
          selected.rx_profile.max_packet_bytes < minimum ||
          selected.rx_profile.max_packet_bytes > row->max_packet_bytes ||
          selected.rx_profile.max_packet_bytes > caps.max_packet_bytes)
        {
          return uart_result(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  for (i = 0; i < OS_CFG_UART_SESSION_SLOTS_TOTAL; i++)
    {
      if (!g_uart_session_records[i].in_use)
        {
          record = &g_uart_session_records[i];
          record->in_use = 1;
          record->session = session;
          record->adapter = adapter;
          record->profile = selected.rx_profile;
          record->caps = caps;
          adapter->session_record = record;
          break;
        }
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (record == NULL)
    {
      return uart_result(OS_NO_MEMORY);
    }

  result = os_typed_session_finalizer_bind(session,
                                            uart_session_record_release,
                                            record);
  if (result.code != OS_OK)
    {
      uart_session_record_release(record);
      return result;
    }

  result = os_typed_session_producer_lease_acquire(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_close_finalize_bind(session,
                                                 uart_backend_finalize,
                                                 adapter);
  if (result.code != OS_OK)
    {
      os_typed_session_producer_lease_return(session);
      return result;
    }

  result = os_typed_session_failed_open_cleanup_bind(
      session, uart_failed_open_cleanup, adapter);
  if (result.code != OS_OK)
    {
      os_typed_session_producer_lease_return(session);
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->caps = caps;
  adapter->profile = selected.rx_profile;
  adapter->open_options = selected;
  adapter->chunk_count = selected.rx_ring_bytes /
                         selected.rx_chunk_bytes;
  adapter->chunk_bytes = selected.rx_chunk_bytes;
  adapter->ring_bytes = selected.rx_ring_bytes;
  adapter->packet_count = selected.rx_profile.packet_pool_count;
  adapter->session = session;
  adapter->report_epoch = backend->epoch;
  adapter->state.abi.abi_size = sizeof(adapter->state);
  adapter->state.abi.abi_major = 1;
  adapter->state.state = OS_UART_STATE_UNAVAILABLE;
  adapter->state.actual_baudrate = 0;
  adapter->configured = false;
  adapter->opened = true;
  adapter->rx_producer_lease = true;
  adapter->rx_active = false;
  adapter->rx_quiesced = true;
  adapter->rx_bound = false;
  adapter->closing = false;
  adapter->configuring = false;
  adapter->close_finalized = false;
  adapter->tx_accepted = 0;
  adapter->tx_settled = 0;
  adapter->tx_head = NULL;
  adapter->tx_tail = NULL;
  adapter->tx_active = false;
  adapter->tx_reserving = 0;
  adapter->break_active = false;
  adapter->rs485_tx_wait = false;
  adapter->close_partial_pending = false;
  adapter->failed_open_shutdown = false;
  adapter->failed_open = false;
  adapter->state.config_epoch = 0;
  adapter->state.rx_available_bytes = 0;
  adapter->state.rx_lost_bytes = 0;
  adapter->state.outstanding_rx_leases = 0;
  record->last_state = adapter->state;
  adapter->pending_session = NULL;
  for (uint32_t i = 0; i < adapter->chunk_count; i++)
    {
      adapter->chunks[i].owner = UART_SLOT_FREE;
    }

  for (uint32_t i = 0; i < adapter->packet_count; i++)
    {
      adapter->packets[i].owner = UART_SLOT_FREE;
    }
  if (adapter->assembler != NULL)
    {
      adapter->assembler->slot = UINT32_MAX;
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  memset(&actual_line, 0, sizeof(actual_line));
  actual_line.abi.abi_size = sizeof(actual_line);
  actual_line.abi.abi_major = 1;
  result = adapter->ops->configure(adapter->context,
                                     &initial_line, &actual_line);
  if (result.code != OS_OK)
    {
      goto failed_open;
    }

  if (actual_line.baudrate < caps.baudrate_min ||
      actual_line.baudrate > caps.baudrate_max ||
      actual_line.data_bits != initial_line.data_bits ||
      actual_line.parity != initial_line.parity ||
      actual_line.stop_half_bits != initial_line.stop_half_bits ||
      actual_line.flow_control != initial_line.flow_control ||
      actual_line.rs485_mode != initial_line.rs485_mode ||
      actual_line.de_assert_ns < initial_line.de_assert_ns ||
      actual_line.de_release_ns < initial_line.de_release_ns ||
      actual_line.rx_idle_us != initial_line.rx_idle_us)
    {
      result = uart_result(OS_CONFIG_CONFLICT);
      goto failed_open;
    }

  adapter->config = actual_line;
  adapter->configured = true;
  adapter->state.actual_baudrate = actual_line.baudrate;
  adapter->state.config_epoch = 1;
  result = os_typed_session_producer_bind(session,
                                           uart_rx_worker, adapter);
  if (result.code != OS_OK)
    {
      goto failed_open;
    }

  adapter->rx_bound = true;
  result = uart_rx_start(adapter, true);
  if (result.code != OS_OK || !adapter->rx_active)
    {
      if (result.code == OS_OK)
        {
          result = uart_result(OS_CONFIG_CONFLICT);
        }

      goto failed_open;
    }

  return uart_result(OS_OK);

failed_open:
  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->failed_open = true;
  adapter->closing = true;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return result;
}

static os_result uart_backend_stop(void *context, os_request_id marker)
{
  struct uart_adapter *adapter = context;
  os_request *request;
  const void *payload;
  struct uart_transfer *transfer;
  os_result result;
  irqstate_t flags;
  bool started;
  bool head;

  result = os_typed_request_lookup(marker, OS_FAMILY_UART, &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_request_peek_payload(request,
                                          UART_SEND_OPERATION, &payload);
  if (result.code == OS_OK)
    {
      transfer = (struct uart_transfer *)payload;
      flags = spin_lock_irqsave(&g_uart_lock);
      started = transfer->started;
      head = adapter->tx_head == transfer;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      if (started)
        {
          result = adapter->ops->request_stop_tx(adapter->context,
                                                   marker);
        }
      else if (head)
        {
          result = os_typed_request_schedule(request,
                                              uart_tx_worker, transfer);
        }
    }

  os_typed_request_unpin(request);
  return result;
}

static os_result uart_backend_preclose(void *context,
                                       struct os_session_core *session)
{
  struct uart_adapter *adapter = context;
  os_result result;
  irqstate_t flags;
  uint32_t old_state;
  uint32_t waiters;

  flags = spin_lock_irqsave(&g_uart_lock);
  old_state = adapter->state.state;
  adapter->closing = true;
  adapter->state.state = OS_UART_STATE_CLOSING;
  waiters = adapter->rx_waiters;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  while (waiters-- > 0)
    {
      nxsem_post(&adapter->rx_changed);
    }
  result = uart_tx_retry_retained(adapter);
  if (result.code != OS_OK)
    {
      goto failed_preclose;
    }

  if (!adapter->rx_bound && adapter->rx_producer_lease)
    {
      adapter->rx_producer_lease = false;
      return os_typed_session_producer_lease_return(session);
    }

  result = adapter->rx_bound ? uart_rx_stop(adapter) :
           uart_result(OS_OK);
failed_preclose:
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->closing = false;
      adapter->state.state = old_state;
      spin_unlock_irqrestore(&g_uart_lock, flags);
    }

  return result;
}

static os_result uart_backend_close(void *context,
                                    struct os_session_core *session)
{
  struct uart_adapter *adapter = context;
  os_result result;
  uint32_t i;
  irqstate_t flags;

  result = uart_rx_cleanup(adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (adapter->rx_channel != NULL)
    {
      return uart_result(OS_BUSY);
    }

  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].mapping != NULL)
        {
          return uart_result(OS_BUSY);
        }
    }

  if (adapter->rx_bound)
    {
      result = os_typed_session_producer_unbind(session);
      if (result.code != OS_OK)
        {
          return result;
        }

      adapter->rx_bound = false;
    }

  result = adapter->ops->shutdown(adapter->context);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->session_record != NULL &&
      adapter->session_record->session == session)
    {
      adapter->session_record->last_state = adapter->state;
    }

  adapter->opened = false;
  adapter->session = NULL;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

static os_result uart_backend_retire(void *context,
                                     os_descriptor_id descriptor,
                                     os_epoch epoch)
{
  struct uart_adapter *adapter = context;
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->descriptor != descriptor ||
      adapter->report_epoch != epoch || adapter->opened ||
      adapter->tx_request_used != 0 ||
      adapter->rx_channel != NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_BUSY);
    }

  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].mapping != NULL)
        {
          spin_unlock_irqrestore(&g_uart_lock, flags);
          return uart_result(OS_BUSY);
        }
    }

  adapter->descriptor = 0;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  nxsem_destroy(&adapter->rx_changed);
  nxsem_destroy(&adapter->tx_changed);
  return uart_result(OS_OK);
}

os_result os_uart_backend_register(os_descriptor_id descriptor,
                                    const os_uart_backend_ops *ops,
                                    void *context)
{
  struct uart_adapter *adapter;
  struct os_typed_registration_info registration;
  os_device_id device;
  uint32_t chunk_offset = 0;
  uint32_t ring_offset = 0;
  uint32_t packet_offset = 0;
  uint32_t payload_offset = 0;
  uint32_t receipt_offset = 0;
  uint32_t assembler_offset = 0;
  uint32_t tx_slot_offset = 0;
  uint32_t tx_copy_offset = 0;
  uint32_t device_row;
  uint32_t i;
  os_result result;

  if (descriptor == 0 || ops == NULL ||
      ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1 ||
      ops->describe == NULL || ops->configure == NULL ||
      ops->start_tx == NULL || ops->request_stop_tx == NULL ||
      ops->query_tx == NULL || ops->start_rx == NULL ||
      ops->request_stop_rx == NULL || ops->query_rx == NULL ||
      ops->shutdown == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_registry_registration_info(descriptor, &registration);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (registration.family_id != OS_FAMILY_UART ||
      registration.role != OS_DEVICE_ROLE_PRIMARY ||
      registration.generation == 0 || registration.snapshot == NULL)
    {
      return uart_result(OS_TYPE_MISMATCH);
    }

  device = registration.device_id;

  for (i = 0; i < OS_CFG_UARTS_COUNT; i++)
    {
      if (os_cfg_uart_capacities[i].device_id == device)
        {
          break;
        }

      chunk_offset += os_cfg_uart_capacities[i].rx_chunk_slots;
      ring_offset += os_cfg_uart_capacities[i].rx_ring_bytes;
      packet_offset += os_cfg_uart_capacities[i].packet_pool_count;
      payload_offset += UART_ALIGN(
          os_cfg_uart_capacities[i].max_packet_bytes) *
          os_cfg_uart_capacities[i].packet_pool_count;
      receipt_offset += os_cfg_uart_capacities[i].packet_pool_count *
          os_cfg_uart_capacities[i].metadata_receivers_max;
      assembler_offset +=
          os_cfg_uart_capacities[i].packet_pool_count != 0;
    }

  if (i == OS_CFG_UARTS_COUNT)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  for (device_row = 0; device_row < OS_CFG_DEVICES_COUNT; device_row++)
    {
      if (os_cfg_device_capacities[device_row].device_id == device)
        {
          break;
        }

    }

  if (device_row == OS_CFG_DEVICES_COUNT)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  for (uint32_t j = 0; j < OS_CFG_UARTS_COUNT; j++)
    {
      if (os_cfg_uart_capacities[j].device_id >= device)
        {
          break;
        }

      for (uint32_t k = 0; k < OS_CFG_DEVICES_COUNT; k++)
        {
          if (os_cfg_device_capacities[k].device_id ==
              os_cfg_uart_capacities[j].device_id)
            {
              tx_slot_offset += os_cfg_device_capacities[k].requests;
              tx_copy_offset += os_cfg_device_capacities[k].copy_tx_bytes;
              break;
            }
        }
    }

  adapter = &g_uart_adapters[i];
  if (adapter->descriptor != 0)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  adapter->ops = ops;
  adapter->context = context;
  adapter->descriptor = descriptor;
  adapter->report_epoch = 0;
  adapter->chunks = &g_uart_chunks[chunk_offset];
  adapter->backend_slots = &g_uart_backend_slots[chunk_offset];
  adapter->rx_bytes = &g_uart_rx_bytes[ring_offset];
  adapter->packets = &g_uart_packets[packet_offset];
  adapter->receipts = &g_uart_receipts[receipt_offset];
  adapter->diag_receipts = g_uart_diag_receipts;
  adapter->diag_receipt_count = OS_CFG_UART_DIAG_RECEIPTS_TOTAL;
  adapter->receipt_count =
      os_cfg_uart_capacities[i].packet_pool_count *
      os_cfg_uart_capacities[i].metadata_receivers_max;
  adapter->packet_count = os_cfg_uart_capacities[i].packet_pool_count;
  adapter->assembler = adapter->packet_count != 0 ?
      &g_uart_assemblers[assembler_offset] : NULL;
  adapter->subscribers = g_uart_subscribers;
  adapter->subscriber_count = OS_CFG_UART_SUBSCRIBERS_TOTAL;
  adapter->packet_receiver_max =
      os_cfg_uart_capacities[i].metadata_receivers_max;
  adapter->transfers = &g_uart_transfers[tx_slot_offset];
  adapter->copy_bytes = &g_uart_copy_tx[tx_copy_offset];
  adapter->tx_request_quota =
      os_cfg_device_capacities[device_row].requests;
  adapter->tx_copy_quota =
      os_cfg_device_capacities[device_row].copy_tx_bytes;
  for (uint32_t j = 0; j < adapter->packet_count; j++)
    {
      adapter->packets[j].payload = &g_uart_packet_payload[
          payload_offset + j * UART_ALIGN(
              os_cfg_uart_capacities[i].max_packet_bytes)];
      adapter->packets[j].capacity =
          os_cfg_uart_capacities[i].max_packet_bytes;
    }

  nxsem_init(&adapter->rx_changed, 0, 0);
  nxsem_init(&adapter->tx_changed, 0, 0);
  result = os_typed_backend_register_descriptor(descriptor, OS_FAMILY_UART,
      adapter, uart_backend_open, uart_backend_stop,
      uart_backend_preclose, uart_backend_close, uart_backend_retire);
  if (result.code != OS_OK)
    {
      nxsem_destroy(&adapter->rx_changed);
      nxsem_destroy(&adapter->tx_changed);
      adapter->descriptor = 0;
    }

  return result;
}

static os_result uart_from_view(os_uart_session *uart,
                                 struct os_session_core **session,
                                 struct uart_adapter **adapter)
{
  const struct os_typed_backend *backend;
  os_result result;

  result = os_typed_view_session(uart, OS_FAMILY_UART, session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(*session, OS_FAMILY_UART, &backend);
  if (result.code == OS_OK)
    {
      *adapter = backend->context;
    }

  return result;
}

os_result os_uart_get_capabilities(os_uart_session *uart,
                                    os_uart_capabilities *out)
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  struct os_uart_session_record *record;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  result = uart_from_view(uart, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  record = uart_find_record(session);
  if (record == NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_NOT_FOUND);
    }

  *out = record->caps;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

os_result os_uart_get_rx_profile(os_uart_session *uart,
                                  os_uart_rx_profile *out)
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  struct os_uart_session_record *record;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  result = uart_from_view(uart, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  record = uart_find_record(session);
  if (record == NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_NOT_FOUND);
    }

  *out = record->profile;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

os_result os_uart_get_state(os_uart_session *uart, os_uart_state *out)
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  struct os_uart_session_record *record;
  os_result result;
  irqstate_t flags;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  result = uart_from_view(uart, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  record = uart_find_record(session);
  if (record == NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_NOT_FOUND);
    }

  *out = adapter->session == session ? adapter->state :
                                     record->last_state;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

os_result os_uart_close(os_uart_session *uart, os_deadline deadline)
{
  return os_typed_view_close(uart, deadline);
}

os_result os_uart_release(os_uart_session *uart)
{
  return os_typed_view_release(uart);
}

os_result os_uart_drain(os_uart_session *uart, os_deadline deadline)
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  uint64_t watermark;
  uint64_t settled_at_start;
  os_result result;
  irqstate_t flags;

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return uart_result(OS_INVALID_CONTEXT);
    }

  result = uart_from_view(uart, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  /* shortcut: one concurrent Drain per UART, add waiter slots if needed. */
  if (adapter->session != session)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_UNAVAILABLE);
    }

  if (adapter->drain_waiting)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_BUSY);
    }

  watermark = adapter->tx_accepted;
  settled_at_start = adapter->tx_settled;
  adapter->drain_waiting = true;
  adapter->drain_watermark = watermark;
  adapter->drain_start = settled_at_start;
  adapter->drain_failure = uart_result(OS_OK);
  spin_unlock_irqrestore(&g_uart_lock, flags);
  result = uart_tx_retry_retained(adapter);
  while (settled_at_start < watermark)
    {
      if (result.code != OS_OK)
        {
          break;
        }

      result = os_typed_wait_changed(&adapter->tx_changed, deadline);
      if (result.code != OS_OK)
        {
          break;
        }

      flags = spin_lock_irqsave(&g_uart_lock);
      settled_at_start = adapter->tx_settled;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      if (settled_at_start < watermark)
        {
          result = uart_tx_retained_error(adapter);
        }
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (result.code == OS_OK)
    {
      result = adapter->drain_failure;
    }

  adapter->drain_waiting = false;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return result;
}

os_result os_uart_set_break(os_uart_session *owner,
                             uint64_t duration_ns, os_deadline deadline)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  struct uart_adapter *adapter;
  os_result result;
  irqstate_t flags;

  if (duration_ns == 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return uart_result(OS_INVALID_CONTEXT);
    }

  result = uart_from_view(owner, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (adapter->session != session)
    {
      return uart_result(OS_UNAVAILABLE);
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return uart_result(OS_PERMISSION_DENIED);
    }

  if ((adapter->caps.flags & OS_UART_CAP_BREAK) == 0 ||
      adapter->ops->set_break == NULL)
    {
      return uart_result(OS_UNSUPPORTED);
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->tx_head != NULL || adapter->tx_reserving != 0 ||
      adapter->break_active || adapter->configuring ||
      adapter->closing ||
      !adapter->configured)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      os_session_control_mark_quiesced(guard);
      os_session_control_leave(guard);
      return uart_result(OS_BUSY);
    }

  adapter->break_active = true;
  adapter->state.state = OS_UART_STATE_TX_BUSY;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  result = adapter->ops->set_break(adapter->context, duration_ns, deadline);
  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->break_active = false;
  adapter->state.state = adapter->closing ? OS_UART_STATE_CLOSING :
                         OS_UART_STATE_READY;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  os_session_control_mark_quiesced(guard);
  os_session_control_leave(guard);
  return result;
}

os_result os_uart_configure(os_uart_session *owner,
                            const os_uart_config *config)
{
  struct os_session_core *session;
  struct os_control_call_guard *guard;
  struct uart_adapter *adapter;
  os_uart_config actual;
  os_uart_config previous;
  uint64_t previous_epoch;
  bool had_previous;
  os_result result;
  os_result restore;
  irqstate_t flags;

  if (config == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (config->abi.abi_size < sizeof(*config) ||
      config->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  result = uart_from_view(owner, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (adapter->session != session)
    {
      return uart_result(OS_UNAVAILABLE);
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0)
    {
      return uart_result(OS_PERMISSION_DENIED);
    }

  if (config->reserved != 0 || config->baudrate == 0 ||
      (config->data_bits != 7 && config->data_bits != 8) ||
      config->parity > OS_UART_PARITY_ODD ||
      config->stop_half_bits < 2 || config->stop_half_bits > 4 ||
      config->flow_control > OS_UART_FLOW_RTS_CTS ||
      config->rs485_mode > OS_UART_RS485_HALF_DUPLEX ||
      (config->rs485_mode == OS_UART_RS485_OFF &&
       (config->de_assert_ns != 0 || config->de_release_ns != 0)))
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (config->baudrate < adapter->caps.baudrate_min ||
      config->baudrate > adapter->caps.baudrate_max ||
      (adapter->caps.data_bits_mask & (1u << config->data_bits)) == 0 ||
      (config->flow_control == OS_UART_FLOW_RTS_CTS &&
       (adapter->caps.flags & OS_UART_CAP_RTS_CTS) == 0) ||
      (config->rs485_mode == OS_UART_RS485_HALF_DUPLEX &&
       (adapter->caps.flags & OS_UART_CAP_RS485) == 0) ||
      (config->rx_idle_us != 0 &&
       (adapter->caps.flags & OS_UART_CAP_IDLE_DETECT) == 0) ||
      (config->flow_control != OS_UART_FLOW_NONE &&
       config->rs485_mode != OS_UART_RS485_OFF))
    {
      return uart_result(OS_UNSUPPORTED);
    }

  result = os_session_control_enter(session, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->tx_head != NULL || adapter->tx_reserving != 0 ||
      adapter->break_active || adapter->configuring || adapter->closing ||
      adapter->state.outstanding_rx_leases != 0 ||
      (adapter->assembler != NULL &&
       (adapter->assembler->slot != UINT32_MAX ||
        adapter->assembler->discarding)))
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      os_session_control_mark_quiesced(guard);
      os_session_control_leave(guard);
      return uart_result(OS_BUSY);
    }

  previous = adapter->config;
  previous_epoch = adapter->state.config_epoch;
  had_previous = adapter->configured;
  adapter->configuring = true;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (had_previous)
    {
      result = uart_rx_stop(adapter);
      if (result.code == OS_OK)
        {
          for (;;)
            {
              bool quiesced;
              flags = spin_lock_irqsave(&g_uart_lock);
              quiesced = adapter->rx_quiesced;
              spin_unlock_irqrestore(&g_uart_lock, flags);
              if (quiesced)
                {
                  break;
                }

              result = os_typed_wait_changed(&adapter->rx_changed,
                  (os_deadline){UINT64_MAX});
              if (result.code != OS_OK)
                {
                  break;
                }
            }
        }

      if (result.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_uart_lock);
          adapter->configuring = false;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          os_session_control_mark_quiesced(guard);
          os_session_control_leave(guard);
          return result;
        }
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->tx_head != NULL || adapter->tx_reserving != 0 ||
      adapter->state.outstanding_rx_leases != 0 || adapter->closing ||
      (adapter->assembler != NULL &&
       (adapter->assembler->slot != UINT32_MAX ||
        adapter->assembler->discarding)))
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      result = uart_result(OS_BUSY);
      goto restore_rx;
    }
  spin_unlock_irqrestore(&g_uart_lock, flags);

  memset(&actual, 0, sizeof(actual));
  actual.abi.abi_size = sizeof(actual);
  actual.abi.abi_major = 1;
  result = adapter->ops->configure(adapter->context, config, &actual);
  if (result.code != OS_OK)
    {
      goto restore_line;
    }

  if (actual.baudrate < adapter->caps.baudrate_min ||
      actual.baudrate > adapter->caps.baudrate_max ||
      actual.data_bits != config->data_bits ||
      actual.parity != config->parity ||
      actual.stop_half_bits != config->stop_half_bits ||
      actual.flow_control != config->flow_control ||
      actual.rs485_mode != config->rs485_mode ||
      actual.de_assert_ns < config->de_assert_ns ||
      actual.de_release_ns < config->de_release_ns ||
      actual.rx_idle_us != config->rx_idle_us)
    {
      result = uart_result(OS_CONFIG_CONFLICT);
      goto restore_line;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->config = actual;
  adapter->configured = true;
  adapter->state.actual_baudrate = actual.baudrate;
  adapter->state.config_epoch++;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (!adapter->rx_bound)
    {
      result = os_typed_session_producer_bind(session,
                                               uart_rx_worker, adapter);
      if (result.code != OS_OK)
        {
          goto restore_line;
        }

      adapter->rx_bound = true;
    }

  result = uart_rx_start(adapter, true);
  if (result.code == OS_OK)
    {
      uart_state_set(adapter, adapter->rx_active ?
          OS_UART_STATE_READY : OS_UART_STATE_RX_PAUSED);
      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->configuring = false;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      os_session_control_mark_quiesced(guard);
      os_session_control_leave(guard);
      uart_state_publish(adapter);
      return uart_result(OS_OK);
    }

restore_line:
  if (had_previous)
    {
      memset(&actual, 0, sizeof(actual));
      actual.abi.abi_size = sizeof(actual);
      actual.abi.abi_major = 1;
      restore = adapter->ops->configure(adapter->context,
                                         &previous, &actual);
      if (restore.code != OS_OK ||
          actual.baudrate != previous.baudrate)
        {
          uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
          result = uart_result(OS_PARTIAL_FAILURE);
          goto leave;
        }

      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->config = previous;
      adapter->state.actual_baudrate = previous.baudrate;
      adapter->state.config_epoch = previous_epoch;
      spin_unlock_irqrestore(&g_uart_lock, flags);
    }
  else
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->configured = false;
      adapter->state.actual_baudrate = 0;
      adapter->state.config_epoch = previous_epoch;
      spin_unlock_irqrestore(&g_uart_lock, flags);
    }

restore_rx:
  if (had_previous && uart_rx_start(adapter, true).code != OS_OK)
    {
      uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
      result = uart_result(OS_PARTIAL_FAILURE);
    }
  else if (!had_previous && adapter->rx_bound)
    {
      os_typed_session_producer_unbind(session);
      adapter->rx_bound = false;
    }

leave:
  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->configuring = false;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  os_session_control_mark_quiesced(guard);
  os_session_control_leave(guard);
  uart_state_publish(adapter);
  return result;
}
