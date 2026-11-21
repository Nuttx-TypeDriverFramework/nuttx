#include "private.h"
#include "../core/internal.h"
#include "../core/session_private.h"

#include <nuttx/irq.h>
#include <assert.h>
#include <limits.h>

static os_result uart_session_adapter(os_uart_session *uart,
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

static os_result uart_acquire_known(struct os_session_core *session,
                                    struct uart_adapter *adapter,
                                    uint64_t packet_id, bool by_id,
                                    os_uart_rx_lease **out)
{
  struct os_uart_rx_lease *lease = NULL;
  uint64_t first = UINT64_MAX;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (by_id && adapter->profile.mode !=
      OS_UART_RX_DELIMITED_PACKET)
    {
      return uart_result(OS_UNSUPPORTED);
    }

  if (by_id && packet_id == 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_session_lease_acquire(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (!adapter->opened || adapter->closing || adapter->configuring)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      os_typed_session_lease_return(session);
      return uart_result(OS_UNAVAILABLE);
    }

  if (adapter->profile.mode == OS_UART_RX_DELIMITED_PACKET)
    {
      for (i = 0; i < adapter->packet_count; i++)
        {
          struct os_uart_packet_slot *slot = &adapter->packets[i];
          if (slot->owner == UART_SLOT_READY &&
              (by_id ? slot->view.packet_id == packet_id :
                       slot->ready_order < first))
            {
              lease = &slot->lease;
              first = slot->ready_order;
              lease->slot = i;
              if (by_id)
                {
                  break;
                }
            }
        }
    }
  else
    {
      for (i = 0; i < adapter->chunk_count; i++)
        {
          struct os_uart_rx_chunk_slot *slot = &adapter->chunks[i];
          if (slot->owner == UART_SLOT_READY &&
              slot->ready_order < first)
            {
              lease = &slot->lease;
              first = slot->ready_order;
              lease->slot = i;
            }
        }
    }

  if (lease == NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      os_typed_session_lease_return(session);
      return uart_result(by_id ? OS_NOT_FOUND : OS_PENDING);
    }

  lease->adapter = adapter;
  lease->session = session;
  lease->packet = adapter->profile.mode == OS_UART_RX_DELIMITED_PACKET;
  lease->live = 1;
  if (lease->packet)
    {
      adapter->packets[lease->slot].owner = UART_SLOT_APP_LEASED;
      adapter->state.rx_available_bytes -=
          adapter->packets[lease->slot].view.length;
    }
  else
    {
      adapter->chunks[lease->slot].owner = UART_SLOT_APP_LEASED;
      adapter->state.rx_available_bytes -=
          adapter->chunks[lease->slot].view.length;
    }

  adapter->state.outstanding_rx_leases++;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  *out = lease;
  return uart_result(OS_OK);
}

static os_result uart_acquire(os_uart_session *uart, uint64_t packet_id,
                              bool by_id, os_uart_rx_lease **out)
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  os_result result;

  result = uart_session_adapter(uart, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  return uart_acquire_known(session, adapter, packet_id, by_id, out);
}

os_result os_uart_try_receive(os_uart_session *uart,
                              os_uart_rx_lease **out)
{
  return uart_acquire(uart, 0, false, out);
}

os_result os_uart_acquire_packet(os_uart_session *uart,
                                 uint64_t packet_id,
                                 os_uart_rx_lease **out)
{
  return uart_acquire(uart, packet_id, true, out);
}

os_result os_uart_receive(os_uart_session *uart, os_deadline deadline,
                          os_uart_rx_lease **out)
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  os_result result;
  irqstate_t flags;

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return uart_result(OS_INVALID_CONTEXT);
    }

  result = uart_session_adapter(uart, &session, &adapter);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_hold_internal(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  for (;;)
    {
      result = uart_acquire_known(session, adapter, 0, false, out);
      if (result.code != OS_PENDING)
        {
          break;
        }

      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->rx_waiters++;
      if (adapter->closing)
        {
          adapter->rx_waiters--;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          result = uart_result(OS_UNAVAILABLE);
          break;
        }

      spin_unlock_irqrestore(&g_uart_lock, flags);
      result = os_typed_wait_changed(&adapter->rx_changed, deadline);
      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->rx_waiters--;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      if (result.code != OS_OK)
        {
          break;
        }
    }

  os_typed_session_release_internal(session);
  return result;
}

os_result os_uart_rx_get_view(os_uart_rx_lease *lease,
                               os_uart_rx_view *out)
{
  struct uart_adapter *adapter;
  irqstate_t flags;

  if (lease == NULL || out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (!lease->live || lease->adapter == NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_INVALID_ARGUMENT);
    }

  adapter = lease->adapter;
  *out = lease->packet ? adapter->packets[lease->slot].view :
                         adapter->chunks[lease->slot].view;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  return uart_result(OS_OK);
}

os_result os_uart_release_rx(os_uart_rx_lease *lease)
{
  struct uart_adapter *adapter;
  struct os_session_core *session;
  os_result result;
  irqstate_t flags;

  if (lease == NULL || up_interrupt_context())
    {
      return uart_result(lease == NULL ? OS_INVALID_ARGUMENT :
                         OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (!lease->live || lease->adapter == NULL)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_INVALID_ARGUMENT);
    }

  adapter = lease->adapter;
  session = lease->session;
  if (lease->packet)
    {
      adapter->packets[lease->slot].owner = UART_SLOT_FREE;
    }
  else
    {
      adapter->chunks[lease->slot].owner = UART_SLOT_FREE;
    }

  lease->live = 0;
  adapter->state.outstanding_rx_leases--;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  result = os_typed_session_lease_return(session);
  DEBUGASSERT(result.code == OS_OK);
  nxsem_post(&adapter->rx_changed);
  if (!adapter->closing)
    {
      os_typed_session_producer_notify(session);
    }

  return result;
}
