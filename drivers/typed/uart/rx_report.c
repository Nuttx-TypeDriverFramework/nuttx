#include "private.h"
#include "../core/internal.h"

#include <nuttx/irq.h>
#include <nuttx/typed/memory.h>
#include <assert.h>
#include <limits.h>
#include <string.h>

static bool uart_packet_free(struct uart_adapter *adapter)
{
  irqstate_t flags;
  uint32_t i;
  bool free_slot = false;

  flags = spin_lock_irqsave(&g_uart_lock);
  for (i = 0; i < adapter->packet_count; i++)
    {
      if (adapter->packets[i].owner == UART_SLOT_FREE)
        {
          free_slot = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  return free_slot;
}

static bool uart_raw_sink(struct uart_adapter *adapter,
                          struct os_uart_rx_chunk_slot *slot)
{
  return adapter->profile.mode == OS_UART_RX_RAW_CHUNK &&
         (adapter->caps.flags & OS_UART_CAP_RX_STOP) == 0 &&
         slot == &adapter->chunks[adapter->chunk_count - 1];
}

static void uart_rx_publish_state(struct uart_adapter *adapter,
                                   uint32_t kind)
{
  os_uart_event event;
  irqstate_t flags;
  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = kind;
  flags = spin_lock_irqsave(&g_uart_lock);
  event.data.state = adapter->state;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  uart_diag_publish(adapter, &event);
}

static void uart_rx_publish_error(struct uart_adapter *adapter,
                                   const os_uart_rx_error *error)
{
  os_uart_event event;
  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_UART_EVENT_RX_ERROR;
  event.data.error = *error;
  uart_diag_publish(adapter, &event);
}

static os_result uart_rx_publish_drop(struct uart_adapter *adapter,
                                       const os_uart_rx_drop *drop)
{
  os_uart_event event;
  if (drop->reason == 0)
    {
      return uart_result(OS_OK);
    }

  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_UART_EVENT_RX_DISCARD;
  event.data.drop = *drop;
  return uart_diag_publish(adapter, &event);
}

os_result os_uart_backend_report_rx(
    os_descriptor_id descriptor,
    const os_uart_backend_rx_progress *progress)
{
  struct uart_adapter *adapter;
  struct os_uart_rx_chunk_slot *slot = NULL;
  os_uart_backend_rx_progress merged;
  irqstate_t flags;
  uint32_t i;

  if (descriptor == 0 || progress == NULL ||
      progress->producer_marker == 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (progress->abi.abi_size < sizeof(*progress) ||
      progress->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  adapter = uart_find_adapter(descriptor);
  if (adapter == NULL)
    {
      return uart_result(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (!adapter->rx_active || progress->producer_marker !=
      adapter->rx_plan.producer_marker ||
      progress->slot >= adapter->rx_plan.slot_count ||
      progress->slot_quiesced > 1 || progress->idle_end > 1 ||
      progress->timestamp_valid > 1 ||
      progress->producer_quiesced > 1 ||
      progress->error.count_valid > 1 ||
      (!progress->error.count_valid &&
       progress->error.affected_bytes != 0) ||
      (progress->error.errors & ~0x0fu) != 0 ||
      (progress->timestamp_valid &&
       (adapter->caps.flags & OS_UART_CAP_RX_TIMESTAMP) == 0) ||
      (progress->idle_end && adapter->config.rx_idle_us == 0) ||
      (!progress->timestamp_valid &&
       progress->first_timestamp_ns != 0))
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].producer_marker ==
              progress->producer_marker &&
          adapter->chunks[i].backend.slot == progress->slot)
        {
          slot = &adapter->chunks[i];
          break;
        }
    }

  if (slot == NULL || progress->valid_bytes > slot->backend.capacity ||
      ((progress->slot_quiesced && slot->slot_quiesced_seen) ||
       (slot->report_pending && slot->reported.slot_quiesced)) &&
      !progress->producer_quiesced)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (slot->slot_quiesced_seen && progress->producer_quiesced)
    {
      adapter->rx_final_seen = true;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return os_typed_session_producer_notify(adapter->session);
    }

  merged = *progress;
  if (slot->reported.producer_marker == progress->producer_marker &&
      !slot->slot_quiesced_seen)
    {
      if (progress->valid_bytes < slot->reported.valid_bytes)
        {
          spin_unlock_irqrestore(&g_uart_lock, flags);
          return uart_result(OS_INVALID_ARGUMENT);
        }

      merged.error.errors |= slot->reported.error.errors;
      if (slot->reported.error.errors != 0)
        {
          if (!slot->reported.error.count_valid ||
              !progress->error.count_valid)
            {
              merged.error.count_valid = 0;
              merged.error.affected_bytes = 0;
            }
          else if (merged.error.affected_bytes <
                   slot->reported.error.affected_bytes)
            {
              merged.error.affected_bytes =
                  slot->reported.error.affected_bytes;
            }
        }

      merged.idle_end |= slot->reported.idle_end;
      if (slot->reported.timestamp_valid)
        {
          merged.first_timestamp_ns =
              slot->reported.first_timestamp_ns;
          merged.timestamp_valid = 1;
        }
    }

  slot->reported = merged;
  slot->reported.producer_quiesced |= progress->producer_quiesced;
  slot->report_pending = 1;
  if (progress->slot_quiesced)
    {
      slot->slot_quiesced_seen = 1;
    }
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return os_typed_session_producer_notify(adapter->session);
}

static os_result uart_rx_mapping_finish(struct os_uart_rx_chunk_slot *slot,
                                        uint32_t valid_bytes)
{
  os_dma_completion_info done;
  os_result result;

  if (slot->mapping == NULL)
    {
      return uart_result(OS_OK);
    }

  if (!slot->mapping_done)
    {
      memset(&done, 0, sizeof(done));
      done.hardware_quiesced = 1;
      done.status = uart_result(OS_OK);
      done.valid_bytes = valid_bytes;
      result = os_dma_mapping_complete(slot->mapping, &done);
      if (result.code != OS_OK)
        {
          return result;
        }

      slot->mapping_done = 1;
      slot->mapping_submitted = 0;
    }

  result = os_dma_mapping_release(slot->mapping);
  if (result.code == OS_OK)
    {
      slot->mapping = NULL;
      slot->mapping_done = 0;
    }

  return result;
}

static void uart_rx_process_slot(struct uart_adapter *adapter,
                                  struct os_uart_rx_chunk_slot *slot,
                                  const os_uart_backend_rx_progress *report)
{
  os_uart_rx_drop drop;
  os_result result;
  irqstate_t flags;
  uint32_t completed;
  uint32_t valid_bytes;
  uint32_t i;
  uint8_t *bytes;
  os_uart_rx_error error;
  bool stopped;

  result = uart_rx_mapping_finish(slot, report->valid_bytes);
  if (result.code != OS_OK)
    {
      uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
      return;
    }

  bytes = adapter->rx_bytes + (slot - adapter->chunks) *
          adapter->chunk_bytes;
  flags = spin_lock_irqsave(&g_uart_lock);
  stopped = adapter->rx_stop_requested;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  valid_bytes = report->valid_bytes;
  error = report->error;
  if (adapter->config.data_bits == 7)
    {
      for (i = 0; i < valid_bytes; i++)
        {
          if ((bytes[i] & 0x80u) != 0)
            {
              valid_bytes = i;
              error.errors |= OS_UART_ERROR_FRAMING;
              error.affected_bytes = 0;
              error.count_valid = 0;
              break;
            }
        }
    }

  if (error.errors != 0)
    {
      uart_rx_publish_error(adapter, &error);
      if ((error.errors & OS_UART_ERROR_OVERRUN) != 0)
        {
          os_uart_event event;
          memset(&event, 0, sizeof(event));
          event.abi.abi_size = sizeof(event);
          event.abi.abi_major = 1;
          event.kind = OS_UART_EVENT_RX_OVERFLOW;
          event.data.drop.reason = OS_UART_DROP_TRANSPORT_LOSS;
          event.data.drop.bytes_count_valid =
              error.count_valid;
          event.data.drop.discarded_bytes =
              error.count_valid ? error.affected_bytes : 0;
          uart_diag_publish(adapter, &event);
        }

      if (error.count_valid)
        {
          flags = spin_lock_irqsave(&g_uart_lock);
          adapter->state.rx_lost_bytes += error.affected_bytes;
          spin_unlock_irqrestore(&g_uart_lock, flags);
        }

    }

  if (valid_bytes == 0)
    {
      if (error.errors != 0 &&
          adapter->profile.mode == OS_UART_RX_DELIMITED_PACKET)
        {
          flags = spin_lock_irqsave(&g_uart_lock);
          uart_packet_gap(adapter, OS_UART_DROP_RX_ERROR, &drop);
          spin_unlock_irqrestore(&g_uart_lock, flags);
        }

      flags = spin_lock_irqsave(&g_uart_lock);
      slot->owner = UART_SLOT_FREE;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return;
    }

  if (adapter->profile.mode == OS_UART_RX_RAW_CHUNK)
    {
      if (uart_raw_sink(adapter, slot))
        {
          struct os_uart_rx_chunk_slot *target = NULL;
          for (i = 0; i + 1 < adapter->chunk_count; i++)
            {
              flags = spin_lock_irqsave(&g_uart_lock);
              if (adapter->chunks[i].owner == UART_SLOT_FREE)
                {
                  adapter->chunks[i].owner = UART_SLOT_PRODUCER;
                  target = &adapter->chunks[i];
                }

              spin_unlock_irqrestore(&g_uart_lock, flags);
              if (target != NULL)
                {
                  break;
                }
            }

          if (target == NULL)
            {
              os_uart_event event;
              memset(&event, 0, sizeof(event));
              event.abi.abi_size = sizeof(event);
              event.abi.abi_major = 1;
              event.kind = OS_UART_EVENT_RX_OVERFLOW;
              event.data.drop.reason = OS_UART_DROP_TRANSPORT_LOSS;
              event.data.drop.discarded_bytes = valid_bytes;
              event.data.drop.bytes_count_valid = 1;
              flags = spin_lock_irqsave(&g_uart_lock);
              adapter->state.rx_lost_bytes += valid_bytes;
              slot->owner = UART_SLOT_FREE;
              spin_unlock_irqrestore(&g_uart_lock, flags);
              uart_diag_publish(adapter, &event);
              return;
            }

          memcpy(adapter->rx_bytes + (target - adapter->chunks) *
                 adapter->chunk_bytes, bytes, valid_bytes);
          flags = spin_lock_irqsave(&g_uart_lock);
          slot->owner = UART_SLOT_FREE;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          slot = target;
          bytes = adapter->rx_bytes + (slot - adapter->chunks) *
                  adapter->chunk_bytes;
        }

      memset(&slot->view, 0, sizeof(slot->view));
      slot->view.abi.abi_size = sizeof(slot->view);
      slot->view.abi.abi_major = 1;
      slot->view.bytes = bytes;
      slot->view.length = valid_bytes;
      slot->view.source_device_id =
          os_typed_session_device_id(adapter->session);
      slot->view.delivery_mode = OS_UART_RX_RAW_CHUNK;
      slot->view.config_epoch = adapter->rx_plan.config_epoch;
      slot->view.first_timestamp_ns = report->timestamp_valid ?
                                      report->first_timestamp_ns : 0;
      slot->view.timestamp_valid = report->timestamp_valid;
      slot->view.flags = report->idle_end ? OS_UART_RX_IDLE_END : 0;
      if (stopped &&
          report->valid_bytes < slot->backend.capacity)
        {
          slot->view.flags |= OS_UART_RX_PARTIAL;
        }

      if (error.errors != 0)
        {
          slot->view.flags |= OS_UART_RX_ERROR_PRESENT |
                              OS_UART_RX_PARTIAL;
        }
      flags = spin_lock_irqsave(&g_uart_lock);
      slot->owner = UART_SLOT_READY;
      slot->ready_order = ++adapter->next_ready_order;
      adapter->state.rx_available_bytes += valid_bytes;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      nxsem_post(&adapter->rx_changed);
      uart_rx_publish_state(adapter, report->idle_end ?
          OS_UART_EVENT_RX_IDLE : OS_UART_EVENT_RX_AVAILABLE);
      return;
    }

  for (i = 0; i < valid_bytes; i++)
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      uart_packet_feed(adapter, bytes[i],
          i == 0 ? report->first_timestamp_ns : 0,
          i == 0 ? report->timestamp_valid : 0,
          &completed, &drop);
      spin_unlock_irqrestore(&g_uart_lock, flags);
      uart_rx_publish_drop(adapter, &drop);
      if (completed != UINT32_MAX)
        {
          result = uart_packet_publish(adapter, completed);
          if (result.code != OS_OK)
            {
              memset(&drop, 0, sizeof(drop));
              drop.reason = OS_UART_DROP_PACKET_POOL_FULL;
              drop.discarded_bytes =
                  adapter->packets[completed].view.length;
              drop.discarded_packets = 1;
              drop.bytes_count_valid = 1;
              drop.packets_count_valid = 1;
              uart_rx_publish_drop(adapter, &drop);
            }
          else if ((adapter->caps.flags & OS_UART_CAP_RX_STOP) != 0 &&
                   !uart_packet_free(adapter))
            {
              uart_rx_stop(adapter);
            }
        }
    }

  if (error.errors != 0)
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      uart_packet_gap(adapter, OS_UART_DROP_RX_ERROR, &drop);
      spin_unlock_irqrestore(&g_uart_lock, flags);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  slot->owner = UART_SLOT_FREE;
  spin_unlock_irqrestore(&g_uart_lock, flags);
}

void uart_rx_worker(void *context)
{
  struct uart_adapter *adapter = context;
  struct os_uart_rx_chunk_slot *slot = NULL;
  os_uart_backend_rx_progress report;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool more = false;
  bool closing;
  bool quiesced;
  bool producer_lease;
  bool rs485_wait;
  bool rx_active;
  bool configuring;
  bool configured;
  bool failed_open;
  bool unavailable;
  struct uart_transfer *tx_head;

  flags = spin_lock_irqsave(&g_uart_lock);
  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].report_pending)
        {
          slot = &adapter->chunks[i];
          report = slot->reported;
          slot->report_pending = 0;
          break;
        }
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (slot != NULL && report.slot_quiesced)
    {
      uart_rx_process_slot(adapter, slot, &report);
    }

  if (slot != NULL && report.producer_quiesced)
    {
      adapter->rx_final_seen = true;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].report_pending)
        {
          more = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (more)
    {
      os_typed_session_producer_notify(adapter->session);
      return;
    }

  if (adapter->rx_final_seen && adapter->rx_active)
    {
      for (i = 0; i < adapter->chunk_count; i++)
        {
          struct os_uart_rx_chunk_slot *remaining = &adapter->chunks[i];
          if (remaining->producer_marker ==
              adapter->rx_plan.producer_marker &&
              remaining->owner == UART_SLOT_PRODUCER)
            {
              if (!remaining->slot_quiesced_seen)
                {
                  uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
                  return;
                }

              uart_rx_process_slot(adapter, remaining,
                                    &remaining->reported);
              if (remaining->owner == UART_SLOT_PRODUCER)
                {
                  uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
                  return;
                }
            }
        }

      if (adapter->rx_channel != NULL)
        {
          result = os_resource_group_release(adapter->rx_channel);
          if (result.code != OS_OK)
            {
              uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
              return;
            }

          adapter->rx_channel = NULL;
        }

      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->rx_active = false;
      adapter->rx_quiesced = true;
      adapter->rx_stop_requested = 0;
      adapter->rx_final_seen = false;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      nxsem_post(&adapter->rx_changed);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  closing = adapter->closing;
  quiesced = adapter->rx_quiesced;
  producer_lease = adapter->rx_producer_lease;
  rs485_wait = adapter->rs485_tx_wait;
  rx_active = adapter->rx_active;
  configuring = adapter->configuring;
  configured = adapter->configured;
  failed_open = adapter->failed_open;
  unavailable = adapter->state.state == OS_UART_STATE_UNAVAILABLE;
  tx_head = adapter->tx_head;
  spin_unlock_irqrestore(&g_uart_lock, flags);

  if (closing && quiesced && producer_lease && !failed_open)
    {
      if (!adapter->close_partial_pending &&
          adapter->assembler != NULL &&
          (adapter->assembler->slot != UINT32_MAX ||
           adapter->assembler->discarding))
        {
          memset(&adapter->close_partial_drop, 0,
                 sizeof(adapter->close_partial_drop));
          adapter->close_partial_drop.reason =
              OS_UART_DROP_CLOSE_PARTIAL;
          adapter->close_partial_drop.discarded_bytes =
              adapter->assembler->length;
          adapter->close_partial_drop.discarded_packets = 1;
          adapter->close_partial_drop.bytes_count_valid =
              !adapter->assembler->discarding;
          adapter->close_partial_drop.packets_count_valid = 1;
          flags = spin_lock_irqsave(&g_uart_lock);
          if (adapter->assembler->slot != UINT32_MAX)
            {
              adapter->packets[adapter->assembler->slot].owner =
                  UART_SLOT_FREE;
            }

          adapter->assembler->slot = UINT32_MAX;
          adapter->assembler->length = 0;
          adapter->assembler->discarding = 0;
          adapter->assembler->prev_cr = 0;
          adapter->close_partial_pending = true;
          spin_unlock_irqrestore(&g_uart_lock, flags);
        }

      if (adapter->close_partial_pending)
        {
          result = uart_rx_publish_drop(adapter,
                                         &adapter->close_partial_drop);
          if (result.code != OS_OK)
            {
              if (result.code == OS_NO_MEMORY)
                {
                  os_typed_session_producer_wait_event_slot(
                      adapter->session);
                }

              return;
            }

          adapter->close_partial_pending = false;
        }

      adapter->rx_producer_lease = false;
      result = os_typed_session_producer_lease_return(adapter->session);
      DEBUGASSERT(result.code == OS_OK);
      nxsem_post(&adapter->rx_changed);
    }
  else if (rs485_wait && quiesced && tx_head != NULL &&
           !tx_head->started)
    {
      os_typed_request_schedule(tx_head->request,
                                 uart_tx_worker, tx_head);
    }
  else if (!closing && !configuring && !rs485_wait &&
           !rx_active && !unavailable && configured)
    {
      if (adapter->profile.mode == OS_UART_RX_DELIMITED_PACKET &&
          (adapter->caps.flags & OS_UART_CAP_RX_STOP) != 0 &&
          adapter->assembler->slot == UINT32_MAX &&
          !uart_packet_free(adapter))
        {
          uart_state_set(adapter, OS_UART_STATE_RX_PAUSED);
          return;
        }

      result = uart_rx_start(adapter, false);
      if (result.code != OS_OK && result.code != OS_BUSY)
        {
          uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
        }
    }
}
