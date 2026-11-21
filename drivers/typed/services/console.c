#include <nuttx/config.h>
#include <generated/typed/product_profile.h>

#if defined(CONFIG_TYPED_DRIVER_FRAMEWORK) && OS_CFG_CONSOLES_COUNT > 0
#include <assert.h>
#include <stdbool.h>
#include <errno.h>
#include <time.h>
#include <string.h>
#include <nuttx/irq.h>
#include <nuttx/sched.h>
#include <nuttx/typed/request.h>
#include "../core/session_private.h"
#include "../core/console_admission.h"
#include "../platform/memory_internal.h"
#include "private.h"

spinlock_t g_console_lock = SP_UNLOCKED;

#define CONSOLE_ALLOC(n) ((n) == 0 ? 1 : (n))

static os_console g_console_records[OS_CFG_CONSOLES_COUNT];
static struct os_console_packet_lease g_console_slots[
    CONSOLE_ALLOC(OS_CFG_CONSOLES_PACKET_SLOTS_TOTAL)];
static _Alignas(OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT) uint8_t g_console_payload[
    CONSOLE_ALLOC(OS_CFG_CONSOLES_PAYLOAD_BYTES_TOTAL)];
static struct os_console_fd_desc g_console_fd_descs[
    CONSOLE_ALLOC(OS_CFG_CONSOLES_READ_DESCRIPTIONS_TOTAL +
                  OS_CFG_CONSOLES_WRITE_DESCRIPTIONS_TOTAL)];
static struct os_console_poll_waiter g_console_poll_waiters[
    CONSOLE_ALLOC(OS_CFG_CONSOLES_POLL_WAITERS_TOTAL)];

static os_result console_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CORE, 0, 0};
  return result;
}

os_result os_console_open_uart(os_uart_session *uart,
                                const os_console_options *options,
                                os_console **out)
{
  const os_cfg_console_capacity *capacity;
  os_uart_rx_profile profile;
  os_uart_state uart_state;
  os_console *console;
  struct os_session_core *session;
  os_result result;
  uint64_t slots;
  uint64_t descriptions;
  size_t slot_offset = 0;
  size_t payload_offset = 0;
  size_t fd_offset = 0;
  size_t poll_offset = 0;
  size_t payload_stride;
  irqstate_t flags;
  uint32_t i;
  uint32_t j;
  bool ready_initialized = false;
  bool changed_initialized = false;
  bool tx_initialized = false;
  bool close_initialized = false;

  if (out == NULL || uart == NULL || options == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return console_result(OS_INVALID_CONTEXT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return console_result(OS_VERSION_MISMATCH);
    }

  if (options->flags != 0 || options->packet_queue_count == 0 ||
      options->packet_bytes == 0 ||
      (options->input_route != CONSOLE_ROUTE_STDIO &&
       options->input_route != CONSOLE_ROUTE_SHELL))
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  memset(&profile, 0, sizeof(profile));
  profile.abi.abi_size = sizeof(profile);
  profile.abi.abi_major = 1;
  result = os_uart_get_rx_profile(uart, &profile);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&uart_state, 0, sizeof(uart_state));
  uart_state.abi.abi_size = sizeof(uart_state);
  uart_state.abi.abi_major = 1;
  result = os_uart_get_state(uart, &uart_state);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (uart_state.state != OS_UART_STATE_READY ||
      profile.mode != OS_UART_RX_DELIMITED_PACKET ||
      profile.max_packet_bytes != options->packet_bytes ||
      profile.packet_pool_count < 2 ||
      (profile.delimiter != OS_UART_DELIMITER_CR &&
       profile.delimiter != OS_UART_DELIMITER_LF &&
       profile.delimiter != OS_UART_DELIMITER_CRLF))
    {
      return console_result(OS_CONFIG_CONFLICT);
    }

  result = os_typed_view_session(uart, OS_FAMILY_UART, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  for (i = 0; i < OS_CFG_CONSOLES_COUNT; i++)
    {
      if (os_cfg_console_capacities[i].device_id ==
          os_typed_session_device_id(session))
        {
          break;
        }
    }

  if (i == OS_CFG_CONSOLES_COUNT)
    {
      return console_result(OS_NOT_FOUND);
    }

  console = &g_console_records[i];
  flags = spin_lock_irqsave(&g_console_lock);
  if (console->used)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return console_result(OS_CONFIG_CONFLICT);
    }

  memset(console, 0, sizeof(*console));
  console->used = true;
  spin_unlock_irqrestore(&g_console_lock, flags);

  result = os_typed_console_admit_uart_view(uart, &console->admission,
                                             &capacity);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_console_lock);
      console->used = false;
      spin_unlock_irqrestore(&g_console_lock, flags);
      return result.code == OS_BUSY ?
             console_result(OS_CONFIG_CONFLICT) : result;
    }

  if (options->packet_queue_count > capacity->queue_count ||
      options->packet_bytes > capacity->packet_bytes ||
      (options->input_route == CONSOLE_ROUTE_SHELL &&
       capacity->shell_workers == 0))
    {
      result = console_result(OS_CONFIG_CONFLICT);
      goto fail;
    }

  if (capacity != &os_cfg_console_capacities[i])
    {
      result = console_result(OS_CONFIG_CONFLICT);
      goto fail;
    }

  for (j = 0; j < i; j++)
    {
      const os_cfg_console_capacity *row = &os_cfg_console_capacities[j];
      size_t row_slots = (size_t)row->queue_count + row->packet_leases +
                         row->read_descriptions + row->shell_workers;
      size_t row_stride = ((size_t)row->packet_bytes +
                           OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT - 1) &
                          ~(size_t)(OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT - 1);
      slot_offset += row_slots;
      payload_offset += row_slots * row_stride;
      fd_offset += row->read_descriptions + row->write_descriptions;
      poll_offset += row->poll_waiters;
    }

  slots = (uint64_t)options->packet_queue_count + capacity->packet_leases +
          capacity->read_descriptions + capacity->shell_workers;
  descriptions = (uint64_t)capacity->read_descriptions +
                 capacity->write_descriptions;
  payload_stride = ((size_t)capacity->packet_bytes +
                    OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT - 1) &
                   ~(size_t)(OS_CFG_CONSOLES_PAYLOAD_ALIGNMENT - 1);
  if (slots > UINT32_MAX || descriptions > UINT32_MAX ||
      slot_offset + slots > OS_CFG_CONSOLES_PACKET_SLOTS_TOTAL ||
      payload_offset + slots * payload_stride >
          OS_CFG_CONSOLES_PAYLOAD_BYTES_TOTAL ||
      fd_offset + descriptions >
          OS_CFG_CONSOLES_READ_DESCRIPTIONS_TOTAL +
          OS_CFG_CONSOLES_WRITE_DESCRIPTIONS_TOTAL ||
      poll_offset + capacity->poll_waiters >
          OS_CFG_CONSOLES_POLL_WAITERS_TOTAL)
    {
      result = console_result(OS_NO_MEMORY);
      goto fail;
    }

  console->capacity = capacity;
  console->uart = uart;
  console->slot_count = slots;
  console->queue_limit = options->packet_queue_count;
  console->lease_limit = capacity->packet_leases;
  console->packet_bytes = options->packet_bytes;
  console->input_route = options->input_route;
  console->read_fd_capacity = capacity->read_descriptions;
  console->write_fd_capacity = capacity->write_descriptions;
  console->fd_capacity = descriptions;
  console->poll_capacity = capacity->poll_waiters;
  console->first = UINT32_MAX;
  console->last = UINT32_MAX;
  console->slots = &g_console_slots[slot_offset];
  console->payload = &g_console_payload[payload_offset];
  if (descriptions != 0)
    {
      console->fd_descs = &g_console_fd_descs[fd_offset];
    }

  if (console->poll_capacity != 0)
    {
      console->poll_waiters = &g_console_poll_waiters[poll_offset];
    }

  if (os_typed_internal_range_check(console, sizeof(*console)).code != OS_OK ||
      os_typed_internal_range_check(console->slots,
          slots * sizeof(*console->slots)).code != OS_OK ||
      os_typed_internal_range_check(console->payload,
          slots * payload_stride).code != OS_OK ||
      (descriptions != 0 &&
       os_typed_internal_range_check(console->fd_descs,
           descriptions * sizeof(*console->fd_descs)).code != OS_OK) ||
      (console->poll_capacity != 0 &&
       os_typed_internal_range_check(console->poll_waiters,
           console->poll_capacity * sizeof(*console->poll_waiters)).code !=
           OS_OK))
    {
      result = console_result(OS_NO_MEMORY);
      goto fail;
    }

  memset(console->slots, 0,
         console->slot_count * sizeof(*console->slots));
  if (descriptions != 0)
    {
      memset(console->fd_descs, 0,
             descriptions * sizeof(*console->fd_descs));
    }

  if (console->poll_capacity != 0)
    {
      memset(console->poll_waiters, 0,
             console->poll_capacity * sizeof(*console->poll_waiters));
    }

  for (i = 0; i < console->slot_count; i++)
    {
      console->slots[i].console = console;
      console->slots[i].bytes = console->payload +
                                (size_t)i * payload_stride;
    }

  if (nxsem_init(&console->ready, 0, 0) < 0)
    {
      result = console_result(OS_IO_ERROR);
      goto fail;
    }

  ready_initialized = true;
  if (nxsem_init(&console->changed, 0, 0) < 0)
    {
      result = console_result(OS_IO_ERROR);
      goto fail;
    }

  changed_initialized = true;
  if (nxmutex_init(&console->tx_lock) < 0)
    {
      result = console_result(OS_IO_ERROR);
      goto fail;
    }

  tx_initialized = true;
  if (nxmutex_init(&console->close_lock) < 0)
    {
      result = console_result(OS_IO_ERROR);
      goto fail;
    }

  close_initialized = true;
  result = os_uart_subscribe(uart, 1u << (OS_UART_EVENT_RX_PACKET - 1),
                             os_console_rx_event, console,
                             &console->subscription);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  *out = console;
  return console_result(OS_OK);

fail:
  {
    os_result released = os_typed_console_admission_release(
        &console->admission);
    if (released.code != OS_OK)
      {
        /* A valid admission's internal refs must release on Open unwind. */
        PANIC();
        return released;
      }
  }

  if (close_initialized)
    {
      nxmutex_destroy(&console->close_lock);
    }

  if (tx_initialized)
    {
      nxmutex_destroy(&console->tx_lock);
    }

  if (changed_initialized)
    {
      nxsem_destroy(&console->changed);
    }

  if (ready_initialized)
    {
      nxsem_destroy(&console->ready);
    }

  flags = spin_lock_irqsave(&g_console_lock);
  memset(console, 0, sizeof(*console));
  spin_unlock_irqrestore(&g_console_lock, flags);
  return result;
}

static void console_drop_slot(struct os_console *console,
                              struct os_console_packet_lease *slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_console_lock);
  slot->state = CONSOLE_SLOT_FREE;
  slot->source_lease = NULL;
  if (console->copying != 0)
    {
      console->copying--;
    }

  console->whole_packets_dropped++;
  spin_unlock_irqrestore(&g_console_lock, flags);
}

void os_console_rx_event(void *context, const os_uart_event *event)
{
  struct os_console *console = context;
  struct os_console_packet_lease *slot = NULL;
  os_uart_rx_lease *source = NULL;
  os_uart_rx_view view;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool wake = false;
  bool published = false;

  if (console == NULL || event == NULL ||
      event->kind != OS_UART_EVENT_RX_PACKET)
    {
      return;
    }

  result = os_uart_acquire_packet(console->uart,
                                  event->data.packet.packet_id, &source);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_console_lock);
      console->whole_packets_dropped++;
      spin_unlock_irqrestore(&g_console_lock, flags);
      return;
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state == CONSOLE_OPEN &&
      console->queued + console->copying < console->queue_limit)
    {
      for (i = 0; i < console->slot_count; i++)
        {
          if (console->slots[i].state == CONSOLE_SLOT_FREE)
            {
              slot = &console->slots[i];
              slot->state = CONSOLE_SLOT_COPYING;
              slot->source_lease = source;
              console->copying++;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  if (slot == NULL)
    {
      result = os_uart_release_rx(source);
      if (result.code != OS_OK)
        {
          PANIC();
          return;
        }

      flags = spin_lock_irqsave(&g_console_lock);
      console->whole_packets_dropped++;
      spin_unlock_irqrestore(&g_console_lock, flags);
      return;
    }

  view.abi.abi_size = sizeof(view);
  view.abi.abi_major = 1;
  view.abi.abi_minor = 0;
  result = os_uart_rx_get_view(source, &view);
  if (result.code == OS_OK && view.length != 0 &&
      view.length <= console->packet_bytes && view.bytes != NULL &&
      view.delivery_mode == OS_UART_RX_DELIMITED_PACKET &&
      (view.flags & (OS_UART_RX_PACKET_COMPLETE |
                     OS_UART_RX_TERMINATOR_INCLUDED)) ==
          (OS_UART_RX_PACKET_COMPLETE | OS_UART_RX_TERMINATOR_INCLUDED) &&
      view.packet_id == event->data.packet.packet_id)
    {
      memcpy(slot->bytes, view.bytes, view.length);
      slot->source_device_id = view.source_device_id;
      slot->packet_id = view.packet_id;
      slot->epoch = view.config_epoch;
      slot->length = view.length;
      slot->delimiter = view.terminator_kind;
    }
  else
    {
      result = console_result(OS_IO_ERROR);
    }

  /* The copied bytes are independent of the UART ring before publication. */
  if (os_uart_release_rx(source).code != OS_OK)
    {
      PANIC();
      return;
    }

  if (result.code != OS_OK)
    {
      console_drop_slot(console, slot);
      return;
    }

  flags = spin_lock_irqsave(&g_console_lock);
  console->copying--;
  slot->source_lease = NULL;
  if (console->state != CONSOLE_OPEN)
    {
      slot->state = CONSOLE_SLOT_FREE;
      console->whole_packets_dropped++;
    }
  else
    {
      slot->state = CONSOLE_SLOT_QUEUED;
      slot->next = UINT32_MAX;
      if (console->last == UINT32_MAX)
        {
          console->first = i;
        }
      else
        {
          console->slots[console->last].next = i;
        }

      console->last = i;
      console->queued++;
      console->packets_received++;
      if (console->queued > console->queue_high_water)
        {
          console->queue_high_water = console->queued;
        }

      wake = console->waiters != 0;
      published = true;
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  if (wake)
    {
      nxsem_post(&console->ready);
    }

  if (published)
    {
      os_console_fd_notify(console, POLLIN);
    }
}

os_result os_console_acquire_packet(os_console *console,
                                    os_deadline deadline,
                                    os_console_packet_lease **out)
{
  struct os_console_packet_lease *slot;
  os_result result;
  irqstate_t flags;
  uint32_t index;
  bool shell_owned;

  if (out == NULL || console == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (console->input_route != CONSOLE_ROUTE_SHELL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return console_result(OS_INVALID_CONTEXT);
    }

  for (;;)
    {
      flags = spin_lock_irqsave(&g_console_lock);
      if (console->state != CONSOLE_OPEN)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          return console_result(OS_UNAVAILABLE);
        }

      shell_owned = console->shell_consumers != 0;
      if (shell_owned && nxsched_gettid() != console->shell_worker_pid)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          return console_result(OS_BUSY);
        }

      if (console->shell_stop_requested)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          return console_result(OS_CANCELLED);
        }

      if (!shell_owned && console->lease_limit == 0)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          return console_result(OS_NO_MEMORY);
        }

      if (console->queued != 0 &&
          (shell_owned ? console->leased <
              console->lease_limit + console->capacity->shell_workers :
              console->app_leased < console->lease_limit))
        {
          index = console->first;
          slot = &console->slots[index];
          console->first = slot->next;
          console->queued--;
          if (console->queued == 0)
            {
              console->last = UINT32_MAX;
            }

          slot->state = CONSOLE_SLOT_LEASED;
          slot->shell_owned = shell_owned;
          console->leased++;
          if (!shell_owned)
            {
              console->app_leased++;
            }
          spin_unlock_irqrestore(&g_console_lock, flags);
          *out = slot;
          return console_result(OS_OK);
        }

      console->waiters++;
      spin_unlock_irqrestore(&g_console_lock, flags);
      result = os_typed_wait_changed(&console->ready, deadline);
      flags = spin_lock_irqsave(&g_console_lock);
      console->waiters--;
      spin_unlock_irqrestore(&g_console_lock, flags);
      if (result.code != OS_OK)
        {
          return result;
        }
    }
}

os_result os_console_packet_get_view(os_console_packet_lease *lease,
                                      os_console_packet_view *out)
{
  if (lease == NULL || out == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return console_result(OS_VERSION_MISMATCH);
    }

  if (lease->state != CONSOLE_SLOT_LEASED)
    {
      return console_result(OS_UNAVAILABLE);
    }

  out->source_device_id = lease->source_device_id;
  out->packet_id = lease->packet_id;
  out->configuration_epoch = lease->epoch;
  out->bytes = lease->bytes;
  out->length = lease->length;
  out->delimiter = lease->delimiter;
  return console_result(OS_OK);
}

os_result os_console_packet_release(os_console_packet_lease *lease)
{
  irqstate_t flags;
  struct os_console *console;
  bool wake;
  bool close_wake;

  if (lease == NULL || lease->console == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  console = lease->console;
  flags = spin_lock_irqsave(&g_console_lock);
  if (lease->state != CONSOLE_SLOT_LEASED)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return console_result(OS_UNAVAILABLE);
    }

  lease->state = CONSOLE_SLOT_FREE;
  console->leased--;
  if (!lease->shell_owned)
    {
      console->app_leased--;
    }

  lease->shell_owned = false;
  wake = console->waiters != 0;
  close_wake = console->close_waiters != 0;
  spin_unlock_irqrestore(&g_console_lock, flags);
  if (wake)
    {
      nxsem_post(&console->ready);
    }

  if (close_wake)
    {
      nxsem_post(&console->changed);
    }

  return console_result(OS_OK);
}

os_result os_console_write(os_console *console, const uint8_t *bytes,
                            uint32_t length, os_deadline deadline,
                            uint32_t *out_written)
{
  os_uart_progress progress;
  os_result result;
  irqstate_t flags;
  struct timespec until;
  int ret;

  if (console == NULL || out_written == NULL ||
      (bytes == NULL && length != 0))
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  *out_written = 0;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return console_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_OPEN)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return console_result(OS_UNAVAILABLE);
    }

  /* Count TX waiters too; Close must retain the mutex and poll backing. */
  console->active_writes++;
  spin_unlock_irqrestore(&g_console_lock, flags);

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      ret = nxmutex_lock(&console->tx_lock);
    }
  else
    {
      until.tv_sec = deadline.monotonic_ns / 1000000000ull;
      until.tv_nsec = deadline.monotonic_ns % 1000000000ull;
      ret = nxmutex_clocklock(&console->tx_lock, CLOCK_MONOTONIC,
                              &until);
    }

  if (ret == -ETIMEDOUT)
    {
      result = console_result(OS_TIMEOUT);
      goto done;
    }

  if (ret < 0)
    {
      result = console_result(OS_IO_ERROR);
      goto done;
    }

  if (deadline.monotonic_ns != UINT64_MAX &&
      os_typed_now_ns() >= deadline.monotonic_ns)
    {
      nxmutex_unlock(&console->tx_lock);
      os_console_fd_notify(console, POLLOUT);
      result = console_result(OS_TIMEOUT);
      goto done;
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_OPEN)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      nxmutex_unlock(&console->tx_lock);
      os_console_fd_notify(console, POLLOUT);
      result = console_result(OS_UNAVAILABLE);
      goto done;
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  if (deadline.monotonic_ns != UINT64_MAX &&
      os_typed_now_ns() >= deadline.monotonic_ns)
    {
      result = console_result(OS_TIMEOUT);
    }
  else if (length == 0)
    {
      result = console_result(OS_OK);
    }
  else
    {
      memset(&progress, 0, sizeof(progress));
      progress.completion.abi.abi_size = sizeof(progress);
      progress.completion.abi.abi_major = 1;
      result = os_uart_send(console->uart, bytes, length,
                            deadline, &progress);
      if (progress.progress_valid)
        {
          if (progress.bytes_on_wire <= length)
            {
              *out_written = progress.bytes_on_wire;
            }
          else
            {
              result = console_result(OS_IO_ERROR);
            }
        }

      if (result.code == OS_OK &&
          (!progress.progress_valid || *out_written != length))
        {
          result = console_result(OS_IO_ERROR);
        }
    }

  nxmutex_unlock(&console->tx_lock);
  os_console_fd_notify(console, POLLOUT);

done:
  /* Last Console access: drop and wake Close under the same short lock. */
  flags = spin_lock_irqsave(&g_console_lock);
  console->active_writes--;
  if (console->close_waiters != 0)
    {
      nxsem_post(&console->changed);
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  return result;
}

os_result os_console_close(os_console *console, os_deadline deadline)
{
  os_result result;
  irqstate_t flags;
  struct timespec until;
  uint32_t i;
  uint32_t waiting;
  int ret;

  if (console == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return console_result(OS_INVALID_CONTEXT);
    }

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      ret = nxmutex_lock(&console->close_lock);
    }
  else
    {
      until.tv_sec = deadline.monotonic_ns / 1000000000ull;
      until.tv_nsec = deadline.monotonic_ns % 1000000000ull;
      ret = nxmutex_clocklock(&console->close_lock, CLOCK_MONOTONIC,
                              &until);
    }

  if (ret == -ETIMEDOUT)
    {
      return console_result(OS_TIMEOUT);
    }

  if (ret < 0)
    {
      return console_result(OS_IO_ERROR);
    }

  if (deadline.monotonic_ns != UINT64_MAX &&
      os_typed_now_ns() >= deadline.monotonic_ns)
    {
      nxmutex_unlock(&console->close_lock);
      return console_result(OS_TIMEOUT);
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state == CONSOLE_CLOSED)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      nxmutex_unlock(&console->close_lock);
      return console_result(OS_OK);
    }

  console->state = CONSOLE_CLOSING;
  waiting = console->waiters;
  spin_unlock_irqrestore(&g_console_lock, flags);
  for (i = 0; i < waiting; i++)
    {
      nxsem_post(&console->ready);
    }

  os_console_fd_notify(console, POLLHUP);

  if (console->subscription != NULL)
    {
      if (!console->subscription_closed)
        {
          result = os_subscription_close(console->subscription, deadline);
          if (result.code != OS_OK)
            {
              goto out;
            }

          console->subscription_closed = true;
        }

      result = os_subscription_release(console->subscription);
      if (result.code != OS_OK)
        {
          goto out;
        }

      console->subscription = NULL;
    }

  for (;;)
    {
      flags = spin_lock_irqsave(&g_console_lock);
      if (console->active_writes == 0 && console->copying == 0 &&
          console->leased == 0 && console->fd_refs == 0 &&
          console->shell_consumers == 0)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          break;
        }

      console->close_waiters++;
      spin_unlock_irqrestore(&g_console_lock, flags);
      result = os_typed_wait_changed(&console->changed, deadline);
      flags = spin_lock_irqsave(&g_console_lock);
      console->close_waiters--;
      spin_unlock_irqrestore(&g_console_lock, flags);
      if (result.code != OS_OK)
        {
          goto out;
        }
    }

  /* Existing STDIO descriptions can drain the queue while Closing. */
  flags = spin_lock_irqsave(&g_console_lock);
  for (i = 0; i < console->slot_count; i++)
    {
      if (console->slots[i].state == CONSOLE_SLOT_QUEUED)
        {
          console->slots[i].state = CONSOLE_SLOT_FREE;
          console->whole_packets_dropped++;
          console->queued--;
        }
    }

  DEBUGASSERT(console->queued == 0);
  console->first = UINT32_MAX;
  console->last = UINT32_MAX;
  spin_unlock_irqrestore(&g_console_lock, flags);

  if (!console->uart_closed)
    {
      result = os_uart_close(console->uart, deadline);
      if (result.code != OS_OK)
        {
          goto out;
        }

      console->uart_closed = true;
    }

  if (console->uart != NULL)
    {
      result = os_uart_release(console->uart);
      if (result.code != OS_OK)
        {
          goto out;
        }

      console->uart = NULL;
    }

  result = os_typed_console_admission_release(&console->admission);
  if (result.code != OS_OK)
    {
      goto out;
    }

  flags = spin_lock_irqsave(&g_console_lock);
  console->state = CONSOLE_CLOSED;
  spin_unlock_irqrestore(&g_console_lock, flags);
  result = console_result(OS_OK);

out:
  nxmutex_unlock(&console->close_lock);
  return result;
}

os_result os_console_shell_get_diagnostics(
    os_console *console, os_console_shell_diagnostics *out)
{
  irqstate_t flags;

  if (console == NULL || out == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return console_result(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_console_lock);
  out->packets_received = console->packets_received;
  out->whole_packets_dropped = console->whole_packets_dropped;
  out->parse_errors = console->parse_errors;
  out->unknown_commands = console->unknown_commands;
  out->completed_commands = console->completed_commands;
  out->queue_used = console->queued;
  out->queue_high_water = console->queue_high_water;
  spin_unlock_irqrestore(&g_console_lock, flags);
  return console_result(OS_OK);
}

os_result os_console_release(os_console *console)
{
  irqstate_t flags;

  if (console == NULL)
    {
      return console_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return console_result(OS_INVALID_CONTEXT);
    }

  if (nxmutex_lock(&console->close_lock) < 0)
    {
      return console_result(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_CLOSED ||
      console->shell_backing_refs != 0 || console->fd_refs != 0)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      nxmutex_unlock(&console->close_lock);
      return console_result(OS_BUSY);
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  nxmutex_unlock(&console->close_lock);
  nxmutex_destroy(&console->tx_lock);
  nxmutex_destroy(&console->close_lock);
  nxsem_destroy(&console->ready);
  nxsem_destroy(&console->changed);
  flags = spin_lock_irqsave(&g_console_lock);
  memset(console, 0, sizeof(*console));
  spin_unlock_irqrestore(&g_console_lock, flags);
  return console_result(OS_OK);
}
#endif
