#include "private.h"
#include "../core/internal.h"
#include "../core/publication_internal.h"

#include <nuttx/kmalloc.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/memory.h>
#include <string.h>

static spinlock_t g_can_report_lock = SP_UNLOCKED;

static os_result can_retain_event(const void *event, const void **owned)
{
  os_can_event *copy = kmm_malloc(sizeof(*copy));
  if (copy == NULL)
    {
      return can_result(OS_NO_MEMORY);
    }

  *copy = *(const os_can_event *)event;
  *owned = copy;
  return can_result(OS_OK);
}

static void can_release_event(const void *event)
{
  kmm_free((void *)event);
}

static os_result can_publish_frame(
    const os_typed_publication_frame *frame, os_descriptor_id descriptor,
    uint32_t kind, const os_can_event *event)
{
  const struct os_typed_registry_instance *device;
  os_result result = os_typed_publication_find_descriptor(
      frame, descriptor, &device);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (device->family_id != OS_FAMILY_CAN)
    {
      return can_result(OS_TYPE_MISMATCH);
    }

  return os_typed_subscription_publish_device(device->device_id,
      os_typed_publication_epoch(frame),
      OS_FAMILY_CAN, 1u << (kind - 1), event,
      can_retain_event, can_release_event);
}

static os_result can_publish(os_descriptor_id descriptor,
                             uint32_t kind, const os_can_event *event)
{
  os_typed_publication_frame *frame;
  os_result result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = can_publish_frame(frame, descriptor, kind, event);
  os_typed_publication_release(frame);
  return result;
}

os_result can_publish_state(os_descriptor_id descriptor,
                            struct can_adapter *adapter)
{
  os_can_event event;
  irqstate_t flags;
  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_CAN_EVENT_CONTROLLER_STATE;
  flags = spin_lock_irqsave(&g_can_lock);
  event.data.state = adapter->state;
  spin_unlock_irqrestore(&g_can_lock, flags);
  return can_publish(descriptor, event.kind, &event);
}

static void can_finish_report(void *context)
{
  struct can_transfer *transfer = context;
  os_can_backend_progress progress;
  os_dma_completion_info done;
  os_result result;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_can_report_lock);
  if (transfer->settled || !transfer->report_seen ||
      !transfer->reported.hardware_quiesced)
    {
      spin_unlock_irqrestore(&g_can_report_lock, flags);
      return;
    }

  transfer->settled = true;
  progress = transfer->reported;
  spin_unlock_irqrestore(&g_can_report_lock, flags);
  if (transfer->mapping != NULL)
    {
      if (transfer->mapping_submitted && !transfer->mapping_done)
        {
          memset(&done, 0, sizeof(done));
          done.hardware_quiesced = 1;
          done.status = progress.status;
          done.valid_bytes = progress.transmitted_frames ?
                             transfer->plan.frame.length : 0;
          result = os_dma_mapping_complete(transfer->mapping, &done);
          if (result.code != OS_OK)
            {
              goto retained;
            }

          transfer->mapping_done = true;
        }

      result = os_dma_mapping_release(transfer->mapping);
      if (result.code != OS_OK)
        {
          goto retained;
        }

      transfer->mapping = NULL;
    }

  if (transfer->channel != NULL)
    {
      result = os_resource_group_release(transfer->channel);
      if (result.code != OS_OK)
        {
          goto retained;
        }

      transfer->channel = NULL;
    }

  transfer->result.transmitted_frames = progress.transmitted_frames;
  transfer->result.timestamp_valid = progress.timestamp_valid;
  transfer->result.bus_complete_ns = progress.timestamp_valid ?
                                      progress.bus_complete_ns : 0;
  result = os_typed_request_mark_quiesced(transfer->request,
                                           progress.status);
  if (result.code != OS_OK)
    {
      goto retained;
    }

  result = os_typed_request_quiesced_result(transfer->request,
                                             &transfer->result.completion.result);
  if (result.code != OS_OK)
    {
      goto retained;
    }

  transfer->event.abi.abi_size = sizeof(transfer->event);
  transfer->event.abi.abi_major = 1;
  transfer->event.kind = transfer->result.completion.result.code == OS_OK ?
                         OS_CAN_EVENT_TX_SUCCESS :
                         (transfer->result.completion.result.code ==
                          OS_CANCELLED ? OS_CAN_EVENT_TX_CANCELLED :
                          (transfer->result.completion.result.code ==
                           OS_REMOVED ? OS_CAN_EVENT_TX_REMOVED :
                           OS_CAN_EVENT_TX_FAILURE));
  transfer->event.data.tx = transfer->result;

  flags = spin_lock_irqsave(&g_can_lock);
  transfer->adapter->active--;
  transfer->adapter->slots &= ~(UINT64_C(1) << transfer->plan.slot);
  if (progress.transmitted_frames == 1)
    {
      transfer->adapter->state.tx_completed++;
    }

  spin_unlock_irqrestore(&g_can_lock, flags);
  os_typed_request_publish_terminal(transfer->request);
  return;

retained:
  flags = spin_lock_irqsave(&g_can_report_lock);
  transfer->settled = false;
  spin_unlock_irqrestore(&g_can_report_lock, flags);
}

os_result os_can_backend_report_tx(os_descriptor_id descriptor,
                                   const os_can_backend_progress *progress)
{
  const void *payload;
  struct can_transfer *transfer;
  os_request *request;
  os_result result;
  irqstate_t flags;

  if (descriptor == 0 || progress == NULL || progress->marker == 0)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  if (progress->abi.abi_size < sizeof(*progress) ||
      progress->abi.abi_major != 1)
    {
      return can_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_request_lookup(progress->marker, OS_FAMILY_CAN,
                                    &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_request_peek_payload(request, CAN_SEND_OPERATION,
                                          &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code == OS_OK ? can_result(OS_NOT_FOUND) : result;
    }

  transfer = (struct can_transfer *)payload;
  if (transfer->descriptor != descriptor ||
      progress->transmitted_frames > 1 ||
      progress->timestamp_valid > 1 ||
      progress->hardware_quiesced > 1 ||
      progress->reserved != 0 ||
      (progress->transmitted_frames == 1 &&
       progress->status.code != OS_OK) ||
      (progress->status.code == OS_OK &&
       progress->hardware_quiesced &&
       progress->transmitted_frames != 1))
    {
      os_typed_request_unpin(request);
      return can_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_can_report_lock);
  if (transfer->settled ||
      (transfer->report_seen && transfer->reported.hardware_quiesced))
    {
      spin_unlock_irqrestore(&g_can_report_lock, flags);
      os_typed_request_unpin(request);
      return can_result(OS_BUSY);
    }

  transfer->reported = *progress;
  transfer->report_seen = true;
  spin_unlock_irqrestore(&g_can_report_lock, flags);
  if (progress->hardware_quiesced)
    {
      result = os_typed_request_schedule(request, can_finish_report,
                                          transfer);
    }
  else
    {
      result = can_result(OS_OK);
    }

  os_typed_request_unpin(request);
  return result;
}

os_result os_can_backend_report_state(os_descriptor_id descriptor,
                                      const os_can_state *state)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *device;
  const struct os_typed_backend *backend;
  struct can_adapter *adapter;
  os_can_event event;
  os_result result;
  irqstate_t flags;

  if (state == NULL || state->abi.abi_size < sizeof(*state) ||
      state->abi.abi_major != 1 || state->reserved != 0 ||
      state->state > OS_CAN_STATE_REMOVED)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_descriptor(frame, descriptor,
                                                 &device);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  if (device->family_id != OS_FAMILY_CAN)
    {
      os_typed_publication_release(frame);
      return can_result(OS_TYPE_MISMATCH);
    }

  result = os_typed_publication_backend(frame, descriptor,
                                        OS_FAMILY_CAN, &backend);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  adapter = backend->context;
  if (adapter == NULL)
    {
      os_typed_publication_release(frame);
      return can_result(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_can_lock);
  adapter->state.state = state->state;
  adapter->state.tx_error_count = state->tx_error_count;
  adapter->state.rx_error_count = state->rx_error_count;
  spin_unlock_irqrestore(&g_can_lock, flags);

  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_CAN_EVENT_CONTROLLER_STATE;
  flags = spin_lock_irqsave(&g_can_lock);
  event.data.state = adapter->state;
  spin_unlock_irqrestore(&g_can_lock, flags);
  result = can_publish_frame(frame, descriptor, event.kind, &event);
  os_typed_publication_release(frame);
  return result;
}

os_result os_can_backend_report_error(os_descriptor_id descriptor,
                                      const os_can_error_event *error)
{
  os_can_event event;
  if (error == NULL || error->cause > OS_CAN_DETAIL_CONFIG_TIMING ||
      error->counter_valid > 1)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_CAN_EVENT_ERROR;
  event.data.error = *error;
  return can_publish(descriptor, event.kind, &event);
}

os_result os_can_backend_report_overflow(
    os_descriptor_id descriptor, const os_can_overflow_event *overflow)
{
  os_can_event event;
  if (overflow == NULL || overflow->reason != OS_CAN_OVERFLOW_HW_FIFO ||
      overflow->count_valid > 1)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  memset(&event, 0, sizeof(event));
  event.abi.abi_size = sizeof(event);
  event.abi.abi_major = 1;
  event.kind = OS_CAN_EVENT_OVERFLOW;
  event.data.overflow = *overflow;
  return can_publish(descriptor, event.kind, &event);
}
