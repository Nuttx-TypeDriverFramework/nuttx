#include "private.h"
#include "../core/internal.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <nuttx/irq.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>
#include <string.h>

static os_result uart_rx_channel_acquire(struct uart_adapter *adapter,
                                         os_transport_policy_entry *policy,
                                         uint32_t constraint,
                                         os_master_id *cpu,
                                         os_dma_channel_info *channel)
{
  os_transport_path_desc path;
  os_resource_claim claim;
  os_resource_group_description group;
  os_result result;

  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(policy->path_id,
      adapter->report_epoch, &path, cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (path.id != policy->path_id || path.master_id == 0 ||
      path.channel_group_id == 0)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  memset(&claim, 0, sizeof(claim));
  claim.abi.abi_size = sizeof(claim);
  claim.abi.abi_major = 1;
  claim.consumer = os_typed_session_device_id(adapter->session);
  claim.epoch = adapter->report_epoch;
  claim.resource.kind = OS_RESOURCE_DMA_ROUTE;
  claim.resource.id = path.channel_group_id;
  claim.use = OS_RESOURCE_USE_RUN;
  claim.constraint_index = constraint;
  memset(&group, 0, sizeof(group));
  group.abi.abi_size = sizeof(group);
  group.abi.abi_major = 1;
  group.claims = &claim;
  group.claim_count = 1;
  result = os_resource_group_acquire(&group,
      (os_deadline){os_typed_now_ns()}, &adapter->rx_channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(channel, 0, sizeof(*channel));
  channel->abi.abi_size = sizeof(*channel);
  channel->abi.abi_major = 1;
  result = os_dma_resource_group_get_channel(adapter->rx_channel,
      path.channel_group_id, channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  return channel->epoch == adapter->report_epoch &&
         channel->path_id == path.id &&
         channel->master_id == path.master_id &&
         channel->route_id == path.route_id ?
         uart_result(OS_OK) : uart_result(OS_CONFIG_CONFLICT);
}

static os_result uart_rx_undo(struct uart_adapter *adapter)
{
  os_result first = uart_result(OS_OK);
  os_result result;
  irqstate_t flags;
  uint32_t i;
  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].mapping != NULL)
        {
          if (adapter->chunks[i].mapping_submitted)
            {
              os_dma_completion_info done;
              memset(&done, 0, sizeof(done));
              done.hardware_quiesced = 1;
              done.status = uart_result(OS_CANCELLED);
              result = os_dma_mapping_complete(
                  adapter->chunks[i].mapping, &done);
              if (result.code != OS_OK)
                {
                  if (first.code == OS_OK)
                    {
                      first = result;
                    }

                  continue;
                }

              adapter->chunks[i].mapping_submitted = 0;
            }

          result = os_dma_mapping_release(
              adapter->chunks[i].mapping);
          if (result.code != OS_OK)
            {
              if (first.code == OS_OK)
                {
                  first = result;
                }

              continue;
            }

          adapter->chunks[i].mapping = NULL;
        }

      flags = spin_lock_irqsave(&g_uart_lock);
      if (adapter->chunks[i].owner == UART_SLOT_PRODUCER)
        {
          adapter->chunks[i].owner = UART_SLOT_FREE;
        }

      spin_unlock_irqrestore(&g_uart_lock, flags);
    }

  if (adapter->rx_channel != NULL && first.code == OS_OK)
    {
      result = os_resource_group_release(adapter->rx_channel);
      if (result.code == OS_OK)
        {
          adapter->rx_channel = NULL;
        }
      else
        {
          first = result;
        }
    }

  return first;
}

os_result uart_rx_cleanup(struct uart_adapter *adapter)
{
  if (adapter->rx_active)
    {
      return uart_result(OS_BUSY);
    }

  return uart_rx_undo(adapter);
}

os_result uart_rx_start(struct uart_adapter *adapter, bool control_owned)
{
  os_transport_policy_entry policy;
  os_dma_channel_info channel;
  os_dma_prepare_options options;
  os_master_id cpu = 0;
  os_result result;
  irqstate_t flags;
  uint32_t constraint;
  uint32_t count = 0;
  uint32_t i;
  bool stop_after_start;

  if (adapter->rx_active || adapter->closing ||
      adapter->rx_channel != NULL)
    {
      return uart_result(OS_BUSY);
    }

  memset(&policy, 0, sizeof(policy));
  result = os_typed_transport_get(adapter->descriptor, 0,
      OS_TRANSPORT_DIRECTION_RX, adapter->report_epoch, &policy,
      &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (policy.mode == OS_TRANSPORT_MODE_PIO)
    {
      adapter->rx_execution = OS_UART_EXEC_PIO;
    }
  else if (policy.mode == OS_TRANSPORT_MODE_IRQ)
    {
      adapter->rx_execution = OS_UART_EXEC_IRQ;
    }
  else if (policy.mode == OS_TRANSPORT_MODE_DMA)
    {
      adapter->rx_execution = OS_UART_EXEC_DMA;
      result = uart_rx_channel_acquire(adapter, &policy, constraint,
                                        &cpu, &channel);
      if (result.code != OS_OK)
        {
          os_result cleanup = uart_rx_undo(adapter);
          return cleanup.code == OS_OK ? result :
                 uart_result(OS_PARTIAL_FAILURE);
        }
    }
  else
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  if (++adapter->next_producer_marker == 0)
    {
      adapter->next_producer_marker++;
    }

  for (i = 0; i < adapter->chunk_count; i++)
    {
      struct os_uart_rx_chunk_slot *slot = &adapter->chunks[i];
      os_uart_backend_rx_slot *backend_slot;
      flags = spin_lock_irqsave(&g_uart_lock);
      if (slot->owner != UART_SLOT_FREE)
        {
          spin_unlock_irqrestore(&g_uart_lock, flags);
          continue;
        }

      slot->owner = UART_SLOT_PRODUCER;
      slot->producer_marker = adapter->next_producer_marker;
      slot->mapping_done = 0;
      slot->mapping_submitted = 0;
      slot->slot_quiesced_seen = 0;
      slot->report_pending = 0;
      spin_unlock_irqrestore(&g_uart_lock, flags);

      backend_slot = &adapter->backend_slots[count];
      memset(backend_slot, 0, sizeof(*backend_slot));
      backend_slot->slot = count;
      backend_slot->capacity = adapter->chunk_bytes;
      slot->backend = *backend_slot;
      memset(&slot->reported, 0, sizeof(slot->reported));
      if (adapter->rx_execution == OS_UART_EXEC_DMA)
        {
          memset(&options, 0, sizeof(options));
          options.device_id = os_typed_session_device_id(adapter->session);
          options.cpu_id = cpu;
          options.path_id = policy.path_id;
          options.direction = OS_TRANSPORT_DIRECTION_RX;
          options.allow_bounce = policy.allow_bounce;
          options.range.data = adapter->rx_bytes + i *
                               adapter->chunk_bytes;
          options.range.length = adapter->chunk_bytes;
          options.range.allocation_base = options.range.data;
          options.range.allocation_length = adapter->chunk_bytes;
          flags = spin_lock_irqsave(&g_uart_lock);
          if (slot->owner != UART_SLOT_PRODUCER ||
              slot->producer_marker != adapter->next_producer_marker)
            {
              spin_unlock_irqrestore(&g_uart_lock, flags);
              result = uart_result(OS_BUSY);
              goto fail;
            }
          options.range.exclusive_extent = 1u;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          result = os_dma_prepare(&options, &slot->mapping);
          if (result.code != OS_OK)
            {
              goto fail;
            }

          result = os_dma_mapping_get_info(slot->mapping,
                                            &backend_slot->dma);
          if (result.code != OS_OK ||
              backend_slot->dma.report_epoch != adapter->report_epoch ||
              backend_slot->dma.path_id != policy.path_id ||
              backend_slot->dma.master_id != channel.master_id ||
              backend_slot->dma.length < adapter->chunk_bytes)
            {
              result = uart_result(OS_CONFIG_CONFLICT);
              goto fail;
            }
        }
      else
        {
          backend_slot->pio_rx = adapter->rx_bytes + i *
                                 adapter->chunk_bytes;
        }

      slot->backend = *backend_slot;
      count++;
      if (adapter->rx_execution != OS_UART_EXEC_IRQ)
        {
          break;
        }
    }

  if (count == 0)
    {
      if (uart_rx_undo(adapter).code != OS_OK)
        {
          uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
          return uart_result(OS_PARTIAL_FAILURE);
        }

      uart_state_set(adapter, OS_UART_STATE_RX_PAUSED);
      return uart_result(OS_OK);
    }

  memset(&adapter->rx_plan, 0, sizeof(adapter->rx_plan));
  adapter->rx_plan.abi.abi_size = sizeof(adapter->rx_plan);
  adapter->rx_plan.abi.abi_major = 1;
  adapter->rx_plan.producer_marker = adapter->next_producer_marker;
  adapter->rx_plan.report_epoch = adapter->report_epoch;
  adapter->rx_plan.config_epoch = adapter->state.config_epoch;
  adapter->rx_plan.slots = adapter->backend_slots;
  adapter->rx_plan.slot_count = count;
  adapter->rx_plan.execution = adapter->rx_execution;
  adapter->rx_plan.dma_channel =
      adapter->rx_execution == OS_UART_EXEC_DMA ? channel.channel_id : 0;
  for (i = 0; i < adapter->chunk_count; i++)
    {
      if (adapter->chunks[i].producer_marker ==
              adapter->next_producer_marker &&
          adapter->chunks[i].mapping != NULL)
        {
          result = os_dma_mapping_mark_submitted(
              adapter->chunks[i].mapping);
          if (result.code != OS_OK)
            {
              goto fail;
            }

          adapter->chunks[i].mapping_submitted = 1;
        }
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->closing ||
      (adapter->configuring && !control_owned) ||
      adapter->rs485_tx_wait)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      result = uart_result(OS_BUSY);
      goto fail;
    }

  adapter->rx_active = true;
  adapter->rx_starting = true;
  adapter->rx_quiesced = false;
  adapter->rx_final_seen = false;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  result = adapter->ops->start_rx(adapter->context, &adapter->rx_plan);
  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->rx_starting = false;
  if (result.code != OS_OK)
    {
      adapter->rx_active = false;
      adapter->rx_quiesced = true;
    }

  stop_after_start = adapter->rx_stop_requested;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  if (stop_after_start)
    {
      result = adapter->ops->request_stop_rx(
          adapter->context, adapter->rx_plan.producer_marker);
      if (result.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_uart_lock);
          adapter->rx_stop_requested = 0;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
          return result;
        }
    }

  uart_state_set(adapter, adapter->tx_active || adapter->break_active ?
                          OS_UART_STATE_TX_BUSY :
                          OS_UART_STATE_READY);
  return uart_result(OS_OK);

fail:
  if (uart_rx_undo(adapter).code != OS_OK)
    {
      uart_state_set(adapter, OS_UART_STATE_UNAVAILABLE);
      return uart_result(OS_PARTIAL_FAILURE);
    }

  if (adapter->closing)
    {
      os_typed_session_producer_notify(adapter->session);
    }

  return result;
}

os_result uart_rx_stop(struct uart_adapter *adapter)
{
  os_result result;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_uart_lock);

  if (!adapter->rx_active)
    {
      adapter->rx_quiesced = true;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      os_typed_session_producer_notify(adapter->session);
      return uart_result(OS_OK);
    }

  if (adapter->rx_stop_requested)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_OK);
    }

  adapter->rx_stop_requested = 1;
  if (adapter->rx_starting)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_OK);
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);

  result = adapter->ops->request_stop_rx(adapter->context,
                                          adapter->rx_plan.producer_marker);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->rx_stop_requested = 0;
      spin_unlock_irqrestore(&g_uart_lock, flags);
    }

  return result;
}
