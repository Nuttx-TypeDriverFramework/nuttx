#include "private.h"
#include "frame.h"
#include "../core/internal.h"
#include "../config/internal.h"

#include <nuttx/kmalloc.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/request.h>
#include <string.h>

void can_transfer_destroy(void *payload)
{
  struct can_transfer *transfer = payload;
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

  kmm_free(transfer);
}

static void can_deliver(void *context, os_request *request)
{
  struct can_transfer *transfer = context;
  os_can_send_result result;

  if (transfer->completion == NULL)
    {
      return;
    }

  memset(&result, 0, sizeof(result));
  result.completion.abi.abi_size = sizeof(result);
  result.completion.abi.abi_major = 1;
  if (os_can_request_get_result(request, &result).code == OS_OK)
    {
      transfer->completion(transfer->completion_context,
                           os_typed_request_id(request), &result);
    }
}

static os_result can_prepare_transport(struct can_transfer *transfer,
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
                                  OS_TRANSPORT_DIRECTION_TX, epoch,
                                  &policy, &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  switch (policy.mode)
    {
      case OS_TRANSPORT_MODE_PIO:
        transfer->plan.execution = OS_CAN_EXEC_PIO;
        return can_result(OS_OK);
      case OS_TRANSPORT_MODE_IRQ:
        transfer->plan.execution = OS_CAN_EXEC_IRQ;
        return can_result(OS_OK);
      case OS_TRANSPORT_MODE_DMA:
        transfer->plan.execution = OS_CAN_EXEC_DMA;
        break;
      default:
        return can_result(OS_CONFIG_CONFLICT);
    }

  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(policy.path_id, epoch,
                                        &path, &cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (path.id != policy.path_id || path.master_id == 0 ||
      path.channel_group_id == 0)
    {
      return can_result(OS_CONFIG_CONFLICT);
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
                                              path.channel_group_id,
                                              &channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (channel.epoch != epoch || channel.path_id != path.id ||
      channel.master_id != path.master_id ||
      channel.route_id != path.route_id)
    {
      return can_result(OS_CONFIG_CONFLICT);
    }

  transfer->plan.dma_channel = channel.channel_id;
  if (transfer->plan.frame.length == 0)
    {
      return can_result(OS_OK);
    }

  memset(&options, 0, sizeof(options));
  options.device_id = os_typed_session_device_id(session);
  options.cpu_id = cpu;
  options.path_id = policy.path_id;
  options.direction = OS_TRANSPORT_DIRECTION_TX;
  options.allow_bounce = policy.allow_bounce;
  options.range.data = transfer->plan.frame.data;
  options.range.length = transfer->plan.frame.length;
  options.range.allocation_base = transfer->plan.frame.data;
  options.range.allocation_length = sizeof(transfer->plan.frame.data);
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
      transfer->plan.dma.length < transfer->plan.frame.length)
    {
      return can_result(OS_CONFIG_CONFLICT);
    }

  return can_result(OS_OK);
}

static void can_reject_started(struct can_transfer *transfer,
                               os_result reason)
{
  os_can_backend_progress report;
  memset(&report, 0, sizeof(report));
  report.abi.abi_size = sizeof(report);
  report.abi.abi_major = 1;
  report.marker = transfer->plan.marker;
  report.status = reason;
  report.hardware_quiesced = 1;
  os_can_backend_report_tx(transfer->descriptor, &report);
}

os_result os_can_submit(os_can_session *can, const os_can_frame *frame,
                        const os_submit_options *options,
                        os_can_completion completion, void *context,
                        os_request **out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct can_adapter *adapter;
  struct can_transfer *transfer;
  os_result result;
  irqstate_t flags;
  uint32_t slot;

  if (out == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (frame == NULL || options == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_view_session(can, OS_FAMILY_CAN, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_CAN, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  result = os_can_validate_frame(frame, &adapter->caps, 1);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (options->buffer_policy != OS_BUFFER_BORROW &&
      options->buffer_policy != OS_BUFFER_COPY_TX)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_can_lock);
  if (!adapter->configured || adapter->state.state != OS_CAN_STATE_ACTIVE ||
      adapter->config.mode == OS_CAN_MODE_LISTEN_ONLY ||
      adapter->config.mode == OS_CAN_MODE_LOOPBACK_SILENT ||
      adapter->active >= adapter->caps.tx_mailboxes)
    {
      spin_unlock_irqrestore(&g_can_lock, flags);
      return can_result(adapter->config.mode == OS_CAN_MODE_LISTEN_ONLY ||
                        adapter->config.mode == OS_CAN_MODE_LOOPBACK_SILENT ?
                        OS_PERMISSION_DENIED : OS_BUSY);
    }

  for (slot = 0; slot < adapter->caps.tx_mailboxes; slot++)
    {
      if ((adapter->slots & (UINT64_C(1) << slot)) == 0)
        {
          adapter->slots |= UINT64_C(1) << slot;
          adapter->active++;
          break;
        }
    }

  spin_unlock_irqrestore(&g_can_lock, flags);
  transfer = kmm_zalloc(sizeof(*transfer));
  if (transfer == NULL)
    {
      result = can_result(OS_NO_MEMORY);
      goto undo_active;
    }

  transfer->adapter = adapter;
  transfer->descriptor = backend->descriptor_id;
  transfer->completion = completion;
  transfer->completion_context = context;
  transfer->plan.abi.abi_size = sizeof(transfer->plan);
  transfer->plan.abi.abi_major = 1;
  transfer->plan.slot = slot;
  transfer->plan.report_epoch = backend->epoch;
  transfer->plan.frame = *frame;
  result = can_prepare_transport(transfer, session, backend->epoch);
  if (result.code != OS_OK)
    {
      goto undo_transfer;
    }

  result = os_typed_request_admit(session, CAN_SEND_OPERATION,
      (1u << (OS_CAN_EVENT_TX_SUCCESS - 1)) |
      (1u << (OS_CAN_EVENT_TX_FAILURE - 1)) |
      (1u << (OS_CAN_EVENT_TX_CANCELLED - 1)) |
      (1u << (OS_CAN_EVENT_TX_REMOVED - 1)),
      0, options, options->buffer_policy == OS_BUFFER_BORROW,
      completion != NULL ? can_deliver : NULL, transfer, out);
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
                                        can_transfer_destroy);
  if (result.code == OS_OK)
    {
      result = os_typed_request_mark_prepared(*out);
    }

  if (result.code != OS_OK)
    {
      can_reject_started(transfer, result);
      return can_result(OS_OK);
    }

  if (transfer->mapping != NULL)
    {
      result = os_dma_mapping_mark_submitted(transfer->mapping);
      if (result.code != OS_OK)
        {
          can_reject_started(transfer, result);
          return can_result(OS_OK);
        }

      transfer->mapping_submitted = true;
    }

  result = os_typed_request_mark_started(*out);
  if (result.code == OS_OK)
    {
      result = adapter->ops->start(adapter->context, &transfer->plan);
    }

  if (result.code != OS_OK)
    {
      can_reject_started(transfer, result);
    }

  return can_result(OS_OK);

undo_transfer:
  can_transfer_destroy(transfer);
undo_active:
  flags = spin_lock_irqsave(&g_can_lock);
  adapter->active--;
  adapter->slots &= ~(UINT64_C(1) << slot);
  spin_unlock_irqrestore(&g_can_lock, flags);
  return result;
}

os_result os_can_send(os_can_session *can, const os_can_frame *frame,
                      os_deadline deadline, os_can_send_result *out)
{
  os_submit_options options;
  os_request_result base;
  os_request *request;
  os_result result;

  if (out == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return can_result(OS_INVALID_CONTEXT);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline = deadline;
  options.buffer_policy = OS_BUFFER_BORROW;
  result = os_can_submit(can, frame, &options, NULL, NULL, &request);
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
      os_request_cancel(request);
      result = os_request_wait(request, (os_deadline){UINT64_MAX}, &base);
    }

  if (result.code == OS_OK)
    {
      result = os_can_request_get_result(request, out);
      if (result.code == OS_OK)
        {
          result = out->completion.result;
        }
    }

  os_request_release(request);
  return result;
}
