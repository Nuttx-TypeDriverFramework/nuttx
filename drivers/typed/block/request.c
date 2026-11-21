#include "private.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/request.h>
#include <nuttx/kmalloc.h>
#include <nuttx/irq.h>

#include <limits.h>
#include <string.h>

static void block_deliver(void *context, os_request *request)
{
  struct block_transfer *transfer = context;
  os_block_progress progress;

  if (transfer->completion == NULL)
    {
      return;
    }

  memset(&progress, 0, sizeof(progress));
  progress.completion.abi.abi_size = sizeof(progress);
  progress.completion.abi.abi_major = 1;
  if (os_block_request_get_result(request, &progress).code == OS_OK)
    {
      transfer->completion(transfer->completion_context,
                           os_typed_request_id(request), &progress);
    }
}

void block_transfer_destroy(void *context)
{
  struct block_transfer *transfer = context;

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

  kmm_free(transfer->owned_tx);
  kmm_free(transfer);
}

static os_result block_prepare_transport(struct block_transfer *transfer,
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
  os_deadline now;
  os_result result;

  if (transfer->adapter->forwarded)
    {
      transfer->plan.route = OS_BLOCK_ROUTE_FORWARDED;
      transfer->plan.cpu_bytes = transfer->owned_tx != NULL ?
                                 transfer->owned_tx :
                                 transfer->plan.cpu_bytes;
      return block_result(OS_OK);
    }

  if (transfer->plan.direction == OS_TRANSPORT_DIRECTION_NONE)
    {
      transfer->plan.route = OS_TRANSPORT_MODE_PIO;
      return block_result(OS_OK);
    }

  memset(&policy, 0, sizeof(policy));
  result = os_typed_transport_get(
      os_typed_session_descriptor(session), 0, transfer->plan.direction,
      epoch, &policy, &constraint);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (policy.mode == OS_TRANSPORT_MODE_PIO ||
      policy.mode == OS_TRANSPORT_MODE_IRQ)
    {
      transfer->plan.route = policy.mode;
      transfer->plan.cpu_bytes = transfer->owned_tx != NULL ?
                                 transfer->owned_tx :
                                 transfer->plan.cpu_bytes;
      return block_result(OS_OK);
    }

  if (policy.mode != OS_TRANSPORT_MODE_DMA)
    {
      return block_result(OS_CONFIG_CONFLICT);
    }

  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(policy.path_id, epoch, &path, &cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (path.id != policy.path_id || path.channel_group_id == 0 ||
      path.master_id == 0 ||
      transfer->plan.length_bytes > path.maximum_bytes)
    {
      return block_result(OS_CONFIG_CONFLICT);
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
  now.monotonic_ns = os_typed_now_ns();
  result = os_resource_group_acquire(&group, now, &transfer->channel);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&channel, 0, sizeof(channel));
  channel.abi.abi_size = sizeof(channel);
  channel.abi.abi_major = 1;
  result = os_dma_resource_group_get_channel(transfer->channel,
                                             path.channel_group_id, &channel);
  if (result.code != OS_OK || channel.epoch != epoch ||
      channel.path_id != path.id ||
      channel.master_id != path.master_id ||
      channel.route_id != path.route_id)
    {
      return result.code == OS_OK ?
             block_result(OS_CONFIG_CONFLICT) : result;
    }

  memset(&options, 0, sizeof(options));
  options.device_id = os_typed_session_device_id(session);
  options.cpu_id = cpu;
  options.path_id = policy.path_id;
  options.direction = transfer->plan.direction;
  options.allow_bounce = policy.allow_bounce;
  options.range.data = transfer->owned_tx != NULL ?
                       transfer->owned_tx : transfer->plan.cpu_bytes;
  options.range.length = transfer->plan.length_bytes;
  options.range.allocation_base = options.range.data;
  options.range.allocation_length = options.range.length;
  result = os_dma_prepare(&options, &transfer->mapping);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_dma_mapping_get_info(transfer->mapping,
                                   &transfer->plan.dma);
  if (result.code != OS_OK || transfer->plan.dma.report_epoch != epoch ||
      transfer->plan.dma.path_id != path.id ||
      transfer->plan.dma.master_id != channel.master_id ||
      transfer->plan.dma.route != path.route_id ||
      transfer->plan.dma.length < transfer->plan.length_bytes)
    {
      return result.code == OS_OK ?
             block_result(OS_CONFIG_CONFLICT) : result;
    }

  transfer->plan.cpu_bytes = NULL;
  transfer->plan.route = OS_TRANSPORT_MODE_DMA;
  return block_result(OS_OK);
}

static os_result block_validate(struct block_adapter *adapter,
                                uint32_t operation, uint64_t lba,
                                uint32_t count, uint8_t *bytes,
                                uint32_t buffer_bytes,
                                const os_submit_options *options)
{
  uint32_t capability;
  uint64_t length;

  if (options == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return block_result(OS_VERSION_MISMATCH);
    }

  if (options->reserved != 0 || options->flags != 0 ||
      options->priority > OS_PRIORITY_HIGH ||
      (options->buffer_policy != OS_BUFFER_BORROW &&
       options->buffer_policy != OS_BUFFER_COPY_TX) ||
      (options->buffer_policy == OS_BUFFER_COPY_TX &&
       operation != BLOCK_WRITE_OPERATION))
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  switch (operation)
    {
      case BLOCK_READ_OPERATION: capability = BLOCK_CAP_READ; break;
      case BLOCK_WRITE_OPERATION: capability = BLOCK_CAP_WRITE; break;
      case BLOCK_FLUSH_OPERATION: capability = BLOCK_CAP_FLUSH; break;
      case BLOCK_DISCARD_OPERATION: capability = BLOCK_CAP_DISCARD; break;
      default: return block_result(OS_INVALID_ARGUMENT);
    }

  if ((adapter->caps.capability_mask & capability) == 0)
    {
      return block_result(OS_UNSUPPORTED);
    }

  if (operation == BLOCK_WRITE_OPERATION &&
      adapter->geometry.write_protected)
    {
      os_result denied = block_result(OS_PERMISSION_DENIED);
      denied.detail = 0x0201u;
      return denied;
    }

  if (operation == BLOCK_FLUSH_OPERATION)
    {
      return count == 0 && bytes == NULL && buffer_bytes == 0 ?
             block_result(OS_OK) : block_result(OS_INVALID_ARGUMENT);
    }

  if (count == 0 || count > adapter->caps.max_blocks_per_request ||
      lba >= adapter->geometry.block_count ||
      count > adapter->geometry.block_count - lba)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  if (operation == BLOCK_DISCARD_OPERATION)
    {
      uint32_t granularity = adapter->geometry.discard_granularity_blocks;
      return bytes == NULL && buffer_bytes == 0 && granularity != 0 &&
             lba % granularity == 0 && count % granularity == 0 ?
             block_result(OS_OK) : block_result(OS_INVALID_ARGUMENT);
    }

  length = (uint64_t)count * adapter->geometry.block_bytes;
  if (bytes == NULL || length > UINT32_MAX || length > buffer_bytes)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  return block_result(OS_OK);
}

static void block_reject_admitted(struct block_transfer *transfer,
                                  os_result reason)
{
  transfer->operation_result = reason;
  transfer->completed = true;
  transfer->quiesced = true;
  os_typed_request_schedule(transfer->request, block_start_worker,
                             transfer);
}

os_result block_submit(os_block_session *block, uint32_t operation,
                       uint64_t lba, uint32_t count, uint8_t *bytes,
                       uint32_t buffer_bytes,
                       const os_submit_options *options,
                       os_block_completion completion, void *context,
                       os_request **out)
{
  struct os_session_core *session;
  const struct os_typed_backend *backend;
  struct block_adapter *adapter;
  struct block_transfer *transfer;
  os_result result;
  irqstate_t flags;
  bool first;

  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_view_session(block, OS_FAMILY_BLOCK, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_BLOCK, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  flags = spin_lock_irqsave(&adapter->lock);
  result = block_validate(adapter, operation, lba, count, bytes,
                          buffer_bytes, options);
  if (adapter->shutting_down || !adapter->initialized)
    {
      result = block_result(OS_BUSY);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  if (result.code != OS_OK)
    {
      return result;
    }

  transfer = kmm_zalloc(sizeof(*transfer));
  if (transfer == NULL)
    {
      return block_result(OS_NO_MEMORY);
    }

  transfer->adapter = adapter;
  transfer->count = count;
  transfer->buffer_policy = options->buffer_policy;
  transfer->completion = completion;
  transfer->completion_context = context;
  transfer->plan.abi.abi_size = sizeof(transfer->plan);
  transfer->plan.abi.abi_major = 1;
  transfer->plan.report_epoch = backend->epoch;
  transfer->plan.operation = operation & 0xffffu;
  transfer->plan.block_bytes = adapter->geometry.block_bytes;
  transfer->plan.lba = lba;
  transfer->plan.block_count = count;
  transfer->plan.length_bytes = (operation == BLOCK_READ_OPERATION ||
                                  operation == BLOCK_WRITE_OPERATION) ?
                                 count * adapter->geometry.block_bytes : 0;
  transfer->plan.cpu_bytes = bytes;
  transfer->plan.direction = operation == BLOCK_READ_OPERATION ?
                             OS_TRANSPORT_DIRECTION_RX :
                             operation == BLOCK_WRITE_OPERATION ?
                             OS_TRANSPORT_DIRECTION_TX :
                             OS_TRANSPORT_DIRECTION_NONE;
  transfer->progress.completion.abi.abi_size = sizeof(transfer->progress);
  transfer->progress.completion.abi.abi_major = 1;
  transfer->progress.media_generation = adapter->geometry.media_generation;
  if (options->buffer_policy == OS_BUFFER_COPY_TX)
    {
      transfer->owned_tx = kmm_malloc(transfer->plan.length_bytes);
      if (transfer->owned_tx == NULL)
        {
          block_transfer_destroy(transfer);
          return block_result(OS_NO_MEMORY);
        }

      memcpy(transfer->owned_tx, bytes, transfer->plan.length_bytes);
    }

  result = block_prepare_transport(transfer, session, backend->epoch);
  if (result.code != OS_OK)
    {
      block_transfer_destroy(transfer);
      return result;
    }

  result = os_typed_request_admit(
      session, operation, 0, 0, options,
      options->buffer_policy == OS_BUFFER_BORROW &&
      transfer->plan.length_bytes != 0,
      completion != NULL ? block_deliver : NULL, transfer, out);
  if (result.code != OS_OK)
    {
      block_transfer_destroy(transfer);
      return result;
    }

  transfer->request = *out;
  transfer->plan.marker = os_typed_request_id(*out);
  transfer->progress.completion.request_id = transfer->plan.marker;
  result = os_typed_request_set_payload(*out, transfer,
                                        block_transfer_destroy);
  if (result.code != OS_OK)
    {
      block_reject_admitted(transfer, result);
      return block_result(OS_OK);
    }

  flags = spin_lock_irqsave(&adapter->lock);
  first = adapter->head == NULL;
  transfer->sequence = ++adapter->next_sequence;
  transfer->queued = true;
  if (adapter->tail == NULL)
    {
      adapter->head = transfer;
    }
  else
    {
      adapter->tail->next = transfer;
    }

  adapter->tail = transfer;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (first)
    {
      os_typed_request_schedule(*out, block_start_worker, transfer);
    }

  return block_result(OS_OK);
}

void block_start_worker(void *context)
{
  struct block_transfer *transfer = context;
  struct block_adapter *adapter = transfer->adapter;
  os_result reason;
  os_result result;
  irqstate_t flags;
  bool head;
  bool completed;

  flags = spin_lock_irqsave(&adapter->lock);
  completed = transfer->completed && transfer->quiesced;
  head = adapter->head == transfer;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (completed)
    {
      block_finish_worker(context);
      return;
    }

  if (!head && os_typed_request_stop_reason(transfer->request,
                                             &reason).code != OS_OK)
    {
      return;
    }

  if (os_typed_request_stop_reason(transfer->request, &reason).code == OS_OK)
    {
      block_reject_admitted(transfer, reason);
      return;
    }

  if (!head)
    {
      return;
    }

  if (transfer->started)
    {
      return;
    }

  result = os_typed_request_mark_prepared(transfer->request);
  if (result.code != OS_OK)
    {
      block_reject_admitted(transfer, result);
      return;
    }

  if (transfer->mapping != NULL)
    {
      result = os_dma_mapping_mark_submitted(transfer->mapping);
      if (result.code != OS_OK)
        {
          block_reject_admitted(transfer, result);
          return;
        }

      transfer->submitted_mapping = true;
    }

  result = os_typed_request_mark_started(transfer->request);
  if (result.code != OS_OK)
    {
      block_reject_admitted(transfer, result);
      return;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  transfer->started = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  result = adapter->ops->start(adapter->context, &transfer->plan);
  if (result.code != OS_OK)
    {
      /* start failure guarantees that hardware never touched the payload. */
      block_reject_admitted(transfer, result);
    }
}

os_result os_block_submit_read(os_block_session *block,
                               const os_block_read *read,
                               const os_submit_options *options,
                               os_block_completion completion,
                               void *context, os_request **out)
{
  if (read == NULL)
    {
      if (out != NULL) *out = NULL;
      return block_result(OS_INVALID_ARGUMENT);
    }

  return block_submit(block, BLOCK_READ_OPERATION, read->lba, read->count,
                      read->buffer, read->buffer_bytes, options,
                      completion, context, out);
}

os_result os_block_submit_write(os_block_session *block,
                                const os_block_write *write,
                                const os_submit_options *options,
                                os_block_completion completion,
                                void *context, os_request **out)
{
  if (write == NULL)
    {
      if (out != NULL) *out = NULL;
      return block_result(OS_INVALID_ARGUMENT);
    }

  return block_submit(block, BLOCK_WRITE_OPERATION, write->lba,
                      write->count, (uint8_t *)write->buffer,
                      write->buffer_bytes, options, completion, context, out);
}

os_result block_sync(os_block_session *block, uint32_t operation,
                     uint64_t lba, uint32_t count, uint8_t *bytes,
                     uint32_t buffer_bytes, os_deadline deadline,
                     os_block_progress *out)
{
  os_submit_options options;
  os_request_result base;
  os_request *request;
  os_result result;

  if (out != NULL &&
      (out->completion.abi.abi_size < sizeof(*out) ||
       out->completion.abi.abi_major != 1))
    {
      return block_result(OS_VERSION_MISMATCH);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      result = block_result(OS_INVALID_CONTEXT);
      goto failed;
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline = deadline;
  options.buffer_policy = OS_BUFFER_BORROW;
  result = block_submit(block, operation, lba, count, bytes, buffer_bytes,
                        &options, NULL, NULL, &request);
  if (result.code != OS_OK)
    {
      goto failed;
    }

  memset(&base, 0, sizeof(base));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_wait(request, deadline, &base);
  if (result.code == OS_TIMEOUT)
    {
      os_request_cancel(request);
      result = os_request_wait(request,
                               (os_deadline){UINT64_MAX}, &base);
    }

  if (result.code == OS_OK)
    {
      if (out != NULL)
        {
          result = os_block_request_get_result(request, out);
          if (result.code == OS_OK)
            {
              result = out->completion.result;
            }
        }
      else
        {
          result = base.completion.result;
        }
    }

  os_request_release(request);
  return result;

failed:
  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
      out->completion.abi.abi_size = sizeof(*out);
      out->completion.abi.abi_major = 1;
      out->completion.result = result;
    }

  return result;
}

os_result os_block_read_blocks(os_block_session *block,
                               const os_block_read *read,
                               os_deadline deadline, os_block_progress *out)
{
  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  return read == NULL ? block_sync(block, BLOCK_READ_OPERATION,
                                   0, 0, NULL, 0, deadline, out) :
         block_sync(block, BLOCK_READ_OPERATION, read->lba, read->count,
                    read->buffer, read->buffer_bytes, deadline, out);
}

os_result os_block_write_blocks(os_block_session *block,
                                const os_block_write *write,
                                os_deadline deadline, os_block_progress *out)
{
  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  return write == NULL ? block_sync(block, BLOCK_WRITE_OPERATION,
                                    0, 0, NULL, 0, deadline, out) :
         block_sync(block, BLOCK_WRITE_OPERATION, write->lba,
                    write->count, (uint8_t *)write->buffer,
                    write->buffer_bytes, deadline, out);
}

os_result os_block_flush(os_block_session *block, os_deadline deadline)
{
  return block_sync(block, BLOCK_FLUSH_OPERATION, 0, 0, NULL, 0,
                    deadline, NULL);
}

os_result os_block_discard(os_block_session *block,
                           const os_block_range *range,
                           os_deadline deadline)
{
  if (range == NULL || range->count > UINT32_MAX)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  return block_sync(block, BLOCK_DISCARD_OPERATION, range->lba,
                    (uint32_t)range->count, NULL, 0, deadline, NULL);
}
