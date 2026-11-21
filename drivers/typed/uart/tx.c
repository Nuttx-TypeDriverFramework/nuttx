#include "private.h"
#include "../core/internal.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <nuttx/irq.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/request.h>
#include <assert.h>
#include <string.h>

#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
extern void n1_probe_sync_timeout_observed(void);
#endif

void uart_transfer_destroy(void *payload)
{
  struct uart_transfer *transfer = payload;
  irqstate_t flags;
  if (transfer == NULL)
    {
      return;
    }

  if (transfer->mapping != NULL)
    {
      os_dma_mapping_release(transfer->mapping);
    }

  if (transfer->channel != NULL)
    {
      os_resource_group_release(transfer->channel);
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (transfer->copy_length != 0)
    {
      transfer->adapter->tx_copy_used -= transfer->copy_length;
    }

  transfer->adapter->tx_request_used--;
  transfer->occupied = false;
  spin_unlock_irqrestore(&g_uart_lock, flags);
}

static uint32_t uart_copy_offset(struct uart_adapter *adapter,
                                  uint32_t length)
{
  uint32_t offset = 0;
  uint32_t i;
  bool collided;

  while (offset <= adapter->tx_copy_quota - length)
    {
      collided = false;
      for (i = 0; i < adapter->tx_request_quota; i++)
        {
          struct uart_transfer *other = &adapter->transfers[i];
          if (other->occupied && other->copy_length != 0 &&
              offset < other->copy_offset + other->copy_length &&
              other->copy_offset < offset + length)
            {
              offset = other->copy_offset + other->copy_length;
              collided = true;
              break;
            }
        }

      if (!collided)
        {
          return offset;
        }
    }

  return UINT32_MAX;
}

static void uart_deliver(void *context, os_request *request)
{
  struct uart_transfer *transfer = context;
  os_uart_progress progress;

  if (transfer->completion == NULL)
    {
      return;
    }

  memset(&progress, 0, sizeof(progress));
  progress.completion.abi.abi_size = sizeof(progress);
  progress.completion.abi.abi_major = 1;
  if (os_uart_request_get_result(request, &progress).code == OS_OK)
    {
      transfer->completion(transfer->completion_context,
                           os_typed_request_id(request), &progress);
    }
}

static os_result uart_prepare_transport(struct uart_transfer *transfer,
                                        struct os_session_core *session,
                                        os_epoch epoch)
{
  os_transport_policy_entry policy;
  os_transport_path_desc path;
  os_resource_claim claim;
  os_resource_group_description group;
  os_dma_channel_info channel;
  os_dma_prepare_options options;
  os_master_id cpu;
  uint32_t constraint;
  os_result result;

  memset(&policy, 0, sizeof(policy));
  result = os_typed_transport_get(transfer->descriptor, 0,
      OS_TRANSPORT_DIRECTION_TX, epoch, &policy, &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  switch (policy.mode)
    {
      case OS_TRANSPORT_MODE_PIO:
        transfer->plan.execution = OS_UART_EXEC_PIO;
        return uart_result(OS_OK);
      case OS_TRANSPORT_MODE_IRQ:
        transfer->plan.execution = OS_UART_EXEC_IRQ;
        return uart_result(OS_OK);
      case OS_TRANSPORT_MODE_DMA:
        transfer->plan.execution = OS_UART_EXEC_DMA;
        break;
      default:
        return uart_result(OS_CONFIG_CONFLICT);
    }

  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(policy.path_id, epoch, &path,
                                        &cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (path.id != policy.path_id || path.master_id == 0 ||
      path.channel_group_id == 0)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  memset(&claim, 0, sizeof(claim));
  claim.abi.abi_size = sizeof(claim);
  claim.abi.abi_major = 1;
  claim.consumer = os_typed_session_device_id(session);
  claim.epoch = epoch;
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
      (os_deadline){os_typed_now_ns()}, &transfer->channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&channel, 0, sizeof(channel));
  channel.abi.abi_size = sizeof(channel);
  channel.abi.abi_major = 1;
  result = os_dma_resource_group_get_channel(transfer->channel,
      path.channel_group_id, &channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (channel.epoch != epoch || channel.path_id != path.id ||
      channel.master_id != path.master_id ||
      channel.route_id != path.route_id)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  memset(&options, 0, sizeof(options));
  options.device_id = os_typed_session_device_id(session);
  options.cpu_id = cpu;
  options.path_id = policy.path_id;
  options.direction = OS_TRANSPORT_DIRECTION_TX;
  options.allow_bounce = policy.allow_bounce;
  options.range.data = (void *)transfer->plan.pio_tx;
  options.range.length = transfer->plan.length;
  options.range.allocation_base = (void *)transfer->plan.pio_tx;
  options.range.allocation_length = transfer->plan.length;
  result = os_dma_prepare(&options, &transfer->mapping);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_dma_mapping_get_info(transfer->mapping,
                                    &transfer->plan.dma);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (transfer->plan.dma.report_epoch != epoch ||
      transfer->plan.dma.path_id != policy.path_id ||
      transfer->plan.dma.master_id != channel.master_id ||
      transfer->plan.dma.length < transfer->plan.length)
    {
      return uart_result(OS_CONFIG_CONFLICT);
    }

  transfer->plan.dma_channel = channel.channel_id;
  transfer->plan.pio_tx = NULL;
  return uart_result(OS_OK);
}

static void uart_reject_started(struct uart_transfer *transfer,
                                os_result reason)
{
  os_uart_backend_tx_progress report;
  memset(&report, 0, sizeof(report));
  report.abi.abi_size = sizeof(report);
  report.abi.abi_major = 1;
  report.marker = transfer->plan.marker;
  report.status = reason;
  report.hardware_quiesced = 1;
  report.de_released = 1;
  os_uart_backend_report_tx(transfer->descriptor, &report);
}

void uart_tx_finish(struct uart_transfer *transfer, os_result status)
{
  struct uart_adapter *adapter = transfer->adapter;
  struct uart_transfer *next;
  irqstate_t flags;
  os_result result;

  flags = spin_lock_irqsave(&g_uart_lock);
  DEBUGASSERT(adapter->tx_head == transfer);
  adapter->tx_head = transfer->next;
  if (adapter->tx_head == NULL)
    {
      adapter->tx_tail = NULL;
    }

  next = adapter->tx_head;
  transfer->next = NULL;
  transfer->queued = false;
  adapter->tx_active = false;
  if (next == NULL)
    {
      adapter->rs485_tx_wait = false;
    }
  adapter->tx_settled = transfer->sequence;
  if (status.code != OS_OK)
    {
      if (adapter->drain_waiting &&
          transfer->sequence > adapter->drain_start &&
          transfer->sequence <= adapter->drain_watermark &&
          adapter->drain_failure.code == OS_OK)
        {
          adapter->drain_failure = status;
        }
    }

  adapter->state.state = adapter->closing ? OS_UART_STATE_CLOSING :
                         OS_UART_STATE_READY;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  nxsem_post(&adapter->tx_changed);
  uart_state_publish(adapter);
  if (next != NULL)
    {
      result = os_typed_request_schedule(next->request,
                                         uart_tx_worker, next);
      DEBUGASSERT(result.code == OS_OK);
    }
  else if (!adapter->closing &&
           adapter->config.rs485_mode == OS_UART_RS485_HALF_DUPLEX)
    {
      os_typed_session_producer_notify(adapter->session);
    }
}

void uart_tx_worker(void *context)
{
  struct uart_transfer *transfer = context;
  struct uart_adapter *adapter = transfer->adapter;
  os_result result;
  os_result reason;
  irqstate_t flags;
  bool rx_quiesced;

  flags = spin_lock_irqsave(&g_uart_lock);
  if (adapter->tx_head != transfer || transfer->started)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return;
    }

  adapter->tx_active = true;
  adapter->state.state = OS_UART_STATE_TX_BUSY;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  result = os_typed_request_stop_reason(transfer->request, &reason);
  if (result.code == OS_OK)
    {
      result = os_typed_request_mark_quiesced(transfer->request,
                                               reason);
      DEBUGASSERT(result.code == OS_OK);
      uart_tx_finish(transfer, reason);
      os_typed_request_publish_terminal(transfer->request);
      return;
    }

  if (adapter->config.rs485_mode == OS_UART_RS485_HALF_DUPLEX)
    {
      flags = spin_lock_irqsave(&g_uart_lock);
      adapter->rs485_tx_wait = true;
      rx_quiesced = adapter->rx_quiesced;
      spin_unlock_irqrestore(&g_uart_lock, flags);
      if (!rx_quiesced)
        {
          result = uart_rx_stop(adapter);
          if (result.code != OS_OK)
            {
              uart_reject_started(transfer, result);
            }

          return;
        }
    }

  result = uart_prepare_transport(transfer, adapter->session,
                                   transfer->plan.report_epoch);
  if (result.code == OS_OK)
    {
      result = os_typed_request_mark_prepared(transfer->request);
    }

  if (result.code == OS_OK && transfer->mapping != NULL)
    {
      result = os_dma_mapping_mark_submitted(transfer->mapping);
      if (result.code == OS_OK)
        {
          transfer->mapping_submitted = true;
        }
    }

  if (result.code == OS_OK)
    {
      result = os_typed_request_mark_started(transfer->request);
    }

  if (result.code == OS_OK)
    {
      result = adapter->ops->start_tx(adapter->context,
                                       &transfer->plan);
      if (result.code == OS_OK)
        {
          flags = spin_lock_irqsave(&g_uart_lock);
          transfer->started = true;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          if (os_typed_request_stop_reason(transfer->request,
                                           &reason).code == OS_OK)
            {
              adapter->ops->request_stop_tx(adapter->context,
                                             transfer->plan.marker);
            }
        }
    }

  if (result.code != OS_OK)
    {
      if (os_typed_request_stop_reason(transfer->request,
                                       &reason).code == OS_OK)
        {
          result = reason;
        }

      uart_reject_started(transfer, result);
    }
}

os_result os_uart_submit(os_uart_session *uart, const uint8_t *bytes,
                          uint32_t length, const os_submit_options *options,
                          os_uart_completion completion, void *context,
                          os_request **out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct uart_adapter *adapter;
  struct uart_transfer *transfer;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool first;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (bytes == NULL || length == 0 || options == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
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

  if (length > adapter->caps.max_tx_bytes ||
      (options->buffer_policy != OS_BUFFER_BORROW &&
       options->buffer_policy != OS_BUFFER_COPY_TX))
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (adapter->config.data_bits == 7)
    {
      for (i = 0; i < length; i++)
        {
          if ((bytes[i] & 0x80u) != 0)
            {
              return uart_result(OS_INVALID_ARGUMENT);
            }
        }
    }

  flags = spin_lock_irqsave(&g_uart_lock);
  if (!adapter->configured || adapter->closing || adapter->configuring ||
      adapter->break_active ||
      adapter->state.state == OS_UART_STATE_UNAVAILABLE)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_BUSY);
    }

  if (adapter->tx_request_used == adapter->tx_request_quota ||
      adapter->tx_request_used == adapter->caps.max_requests ||
      (options->buffer_policy == OS_BUFFER_COPY_TX &&
       (length > adapter->tx_copy_quota ||
        length > adapter->tx_copy_quota - adapter->tx_copy_used)))
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_NO_MEMORY);
    }

  for (i = 0; i < adapter->tx_request_quota; i++)
    {
      if (!adapter->transfers[i].occupied)
        {
          break;
        }
    }

  if (i == adapter->tx_request_quota)
    {
      spin_unlock_irqrestore(&g_uart_lock, flags);
      return uart_result(OS_NO_MEMORY);
    }

  transfer = &adapter->transfers[i];
  memset(transfer, 0, sizeof(*transfer));
  transfer->occupied = true;
  transfer->adapter = adapter;
  adapter->tx_request_used++;
  adapter->tx_reserving++;
  if (options->buffer_policy == OS_BUFFER_COPY_TX)
    {
      transfer->copy_offset = uart_copy_offset(adapter, length);
      if (transfer->copy_offset == UINT32_MAX)
        {
          transfer->occupied = false;
          adapter->tx_request_used--;
          adapter->tx_reserving--;
          spin_unlock_irqrestore(&g_uart_lock, flags);
          return uart_result(OS_NO_MEMORY);
        }

      transfer->copy_length = length;
      adapter->tx_copy_used += length;
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  transfer->adapter = adapter;
  transfer->descriptor = backend->descriptor_id;
  transfer->completion = completion;
  transfer->completion_context = context;
  transfer->plan.abi.abi_size = sizeof(transfer->plan);
  transfer->plan.abi.abi_major = 1;
  transfer->plan.report_epoch = backend->epoch;
  transfer->plan.length = length;
  if (options->buffer_policy == OS_BUFFER_COPY_TX)
    {
      transfer->owned_tx = adapter->copy_bytes + transfer->copy_offset;
      memcpy(transfer->owned_tx, bytes, length);
      transfer->plan.pio_tx = transfer->owned_tx;
    }
  else
    {
      transfer->plan.pio_tx = bytes;
    }

  result = os_typed_request_admit(session, UART_SEND_OPERATION, 0, 0,
      options, options->buffer_policy == OS_BUFFER_BORROW,
      completion != NULL ? uart_deliver : NULL, transfer, out);
  if (result.code != OS_OK)
    {
      goto undo_transfer;
    }

  transfer->request = *out;
  transfer->plan.marker = os_typed_request_id(*out);
  transfer->result.completion.abi.abi_size = sizeof(transfer->result);
  transfer->result.completion.abi.abi_major = 1;
  transfer->result.completion.request_id = transfer->plan.marker;
  result = os_typed_request_set_payload(*out, transfer,
                                        uart_transfer_destroy);
  DEBUGASSERT(result.code == OS_OK);
  flags = spin_lock_irqsave(&g_uart_lock);
  transfer->sequence = ++adapter->tx_accepted;
  transfer->queued = true;
  if (adapter->tx_tail != NULL)
    {
      adapter->tx_tail->next = transfer;
    }
  else
    {
      adapter->tx_head = transfer;
    }

  adapter->tx_tail = transfer;
  first = adapter->tx_head == transfer;
  adapter->tx_reserving--;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (first)
    {
      result = os_typed_request_schedule(*out, uart_tx_worker, transfer);
      DEBUGASSERT(result.code == OS_OK);
    }

  return uart_result(OS_OK);

undo_transfer:
  flags = spin_lock_irqsave(&g_uart_lock);
  adapter->tx_reserving--;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  uart_transfer_destroy(transfer);
  return result;
}

os_result os_uart_send(os_uart_session *uart, const uint8_t *bytes,
                        uint32_t length, os_deadline deadline,
                        os_uart_progress *out)
{
  os_submit_options options;
  os_request_result base;
  os_request *request;
  os_result result;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return uart_result(OS_INVALID_CONTEXT);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline = deadline;
  result = os_uart_submit(uart, bytes, length, &options, NULL, NULL,
                          &request);
  if (result.code != OS_OK)
    {
      memset(out, 0, sizeof(*out));
      out->completion.abi.abi_size = sizeof(*out);
      out->completion.abi.abi_major = 1;
      out->completion.result = result;
      return result;
    }

  memset(&base, 0, sizeof(base));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_wait(request, deadline, &base);
  if (result.code == OS_TIMEOUT)
    {
#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
      n1_probe_sync_timeout_observed();
#endif
      os_typed_request_stop_intent(request, uart_result(OS_TIMEOUT));
      result = os_request_wait(request, (os_deadline){UINT64_MAX}, &base);
    }

  if (result.code != OS_OK)
    {
      PANIC();
    }

  result = os_uart_request_get_result(request, out);
  if (result.code != OS_OK)
    {
      PANIC();
    }

  result = os_request_wait_callbacks(request, (os_deadline){UINT64_MAX});
  if (result.code != OS_OK || os_request_release(request).code != OS_OK)
    {
      PANIC();
    }

  result = out->completion.result;
  return result;
}
