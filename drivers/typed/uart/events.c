#include "private.h"
#include "../core/internal.h"

#include <nuttx/irq.h>
#include <assert.h>
#include <stddef.h>
#include <string.h>

struct uart_event_source
{
  os_uart_event event;
  struct uart_adapter *adapter;
};

static os_result uart_event_retain(const void *source, const void **owned)
{
  const struct uart_event_source *from = source;
  struct uart_adapter *adapter = from->adapter;
  struct os_uart_packet_receipt *receipt;
  struct os_uart_packet_receipt *pool =
      from->event.kind == OS_UART_EVENT_RX_PACKET ?
      adapter->receipts : adapter->diag_receipts;
  uint32_t count = from->event.kind == OS_UART_EVENT_RX_PACKET ?
                   adapter->receipt_count : adapter->diag_receipt_count;
  uint32_t expected;
  uint32_t i;

  for (i = 0; i < count; i++)
    {
      receipt = &pool[i];
      expected = 0;
      if (__atomic_compare_exchange_n(&receipt->active, &expected, 1,
                                      false, __ATOMIC_ACQ_REL,
                                      __ATOMIC_RELAXED))
        {
          receipt->event = from->event;
          receipt->adapter = adapter;
          *owned = &receipt->event;
          return uart_result(OS_OK);
        }
    }

  return uart_result(OS_NO_MEMORY);
}

static void uart_event_release(const void *owned)
{
  struct os_uart_packet_receipt *receipt =
      (struct os_uart_packet_receipt *)owned;
  struct uart_adapter *adapter = receipt->adapter;
  __atomic_store_n(&receipt->active, 0, __ATOMIC_RELEASE);
  if (adapter->closing && adapter->close_partial_pending)
    {
      os_typed_session_producer_notify(adapter->session);
    }
}

static void uart_event_deliver(void *context, const void *event)
{
  struct os_uart_subscriber *subscriber = context;
  subscriber->callback(subscriber->context, event);
}

static void uart_subscriber_destroy(void *context)
{
  struct os_uart_subscriber *subscriber = context;
  if (subscriber->packet_receiver)
    {
      __atomic_fetch_sub(&subscriber->adapter->packet_receiver_used, 1,
                         __ATOMIC_ACQ_REL);
      subscriber->packet_receiver = 0;
    }

  __atomic_store_n(&subscriber->active, 0, __ATOMIC_RELEASE);
}

os_result os_uart_subscribe(os_uart_session *uart, uint32_t mask,
                            os_uart_callback callback, void *context,
                            os_subscription **out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct uart_adapter *adapter;
  struct os_uart_subscriber *subscriber = NULL;
  os_result result;
  uint32_t expected;
  uint32_t receivers;
  uint32_t i;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (callback == NULL || mask == 0 || (mask & ~0xffu) != 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(uart, OS_FAMILY_UART, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_UART, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  if (adapter->session != session)
    {
      return uart_result(OS_UNAVAILABLE);
    }

  if (adapter->profile.mode == OS_UART_RX_RAW_CHUNK &&
      (mask & (1u << (OS_UART_EVENT_RX_PACKET - 1))) != 0)
    {
      return uart_result(OS_UNSUPPORTED);
    }

  for (i = 0; i < adapter->subscriber_count; i++)
    {
      expected = 0;
      if (__atomic_compare_exchange_n(&adapter->subscribers[i].active,
                                      &expected, 1, false,
                                      __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
        {
          subscriber = &adapter->subscribers[i];
          break;
        }
    }

  if (subscriber == NULL)
    {
      return uart_result(OS_NO_MEMORY);
    }

  subscriber->adapter = adapter;
  subscriber->callback = callback;
  subscriber->context = context;
  subscriber->packet_receiver = 0;
  if ((mask & (1u << (OS_UART_EVENT_RX_PACKET - 1))) != 0)
    {
      receivers = __atomic_load_n(&adapter->packet_receiver_used,
                                  __ATOMIC_ACQUIRE);
      for (;;)
        {
          if (receivers == adapter->packet_receiver_max)
            {
              uart_subscriber_destroy(subscriber);
              return uart_result(OS_NO_MEMORY);
            }

          if (__atomic_compare_exchange_n(
                  &adapter->packet_receiver_used, &receivers,
                  receivers + 1, false, __ATOMIC_ACQ_REL,
                  __ATOMIC_ACQUIRE))
            {
              subscriber->packet_receiver = 1;
              break;
            }
        }
    }

  result = os_typed_subscription_create(session, mask,
      uart_event_deliver, subscriber, uart_subscriber_destroy, out);
  if (result.code != OS_OK)
    {
      uart_subscriber_destroy(subscriber);
    }

  return result;
}

os_result uart_packet_publish(struct uart_adapter *adapter, uint32_t index)
{
  struct uart_event_source source;
  struct os_uart_packet_slot *slot = &adapter->packets[index];
  os_result result;
  irqstate_t flags;
  uint64_t batch;

  memset(&source, 0, sizeof(source));
  source.adapter = adapter;
  source.event.abi.abi_size = sizeof(source.event);
  source.event.abi.abi_major = 1;
  source.event.kind = OS_UART_EVENT_RX_PACKET;
  source.event.data.packet.packet_id = slot->view.packet_id;
  source.event.data.packet.config_epoch = slot->view.config_epoch;
  source.event.data.packet.source_device_id = slot->view.source_device_id;
  source.event.data.packet.length = slot->view.length;
  source.event.data.packet.flags = slot->view.flags;
  source.event.data.packet.first_timestamp_ns =
      slot->view.first_timestamp_ns;
  source.event.data.packet.timestamp_valid = slot->view.timestamp_valid;
  source.event.data.packet.delivery_mode = slot->view.delivery_mode;
  source.event.data.packet.terminator_kind = slot->view.terminator_kind;

  result = os_typed_subscription_prepare_session(adapter->session,
      1u << (OS_UART_EVENT_RX_PACKET - 1), &source,
      uart_event_retain, uart_event_release, &batch);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      slot->owner = UART_SLOT_FREE;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  slot->owner = UART_SLOT_READY;
  slot->ready_order = ++adapter->next_ready_order;
  adapter->state.rx_available_bytes += slot->view.length;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  nxsem_post(&adapter->rx_changed);
  result = os_typed_subscription_commit_batch(batch);
  DEBUGASSERT(result.code == OS_OK);
  return result;
}

os_result uart_diag_publish(struct uart_adapter *adapter,
                            const os_uart_event *event)
{
  struct uart_event_source source;
  source.event = *event;
  source.adapter = adapter;
  return os_typed_subscription_publish_session(adapter->session,
      1u << (event->kind - 1), &source,
      uart_event_retain, uart_event_release);
}

void uart_state_publish(struct uart_adapter *adapter)
{
  os_uart_event event;
  irqstate_t flags;

  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_UART_EVENT_STATE;
  flags = spin_lock_irqsave(&g_uart_lock);
  event.data.state = adapter->state;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  uart_diag_publish(adapter, &event);
}
