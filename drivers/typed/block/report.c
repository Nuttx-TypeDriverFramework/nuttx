#include "private.h"

#include <nuttx/typed/device.h>
#include <nuttx/typed/request.h>
#include <nuttx/clock.h>

#include <stdint.h>
#include <string.h>

static void block_cleanup_wake(wdparm_t arg)
{
  struct block_adapter *adapter =
      (struct block_adapter *)(uintptr_t)arg;
  struct block_transfer *transfer;
  irqstate_t flags = spin_lock_irqsave(&adapter->lock);

  adapter->cleanup_waiting = false;
  for (transfer = adapter->head; transfer != NULL;
       transfer = transfer->next)
    {
      if (transfer->completed && transfer->quiesced && !transfer->finishing)
        {
          os_typed_request_schedule(transfer->request,
                                     block_start_worker, transfer);
        }
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
}

static os_result block_payload(os_request *request, bool terminal,
                                const void **out)
{
  static const uint32_t operations[] =
    {
      BLOCK_READ_OPERATION, BLOCK_WRITE_OPERATION,
      BLOCK_FLUSH_OPERATION, BLOCK_DISCARD_OPERATION
    };
  os_result result;
  uint32_t i;

  for (i = 0; i < sizeof(operations) / sizeof(operations[0]); i++)
    {
      result = terminal ?
               os_typed_request_get_payload(request, operations[i], out) :
               os_typed_request_peek_payload(request, operations[i], out);
      if (result.code != OS_TYPE_MISMATCH)
        {
          return result;
        }
    }

  return block_result(OS_TYPE_MISMATCH);
}

void block_finish_worker(void *context)
{
  struct block_transfer *transfer = context;
  struct block_adapter *adapter = transfer->adapter;
  struct block_transfer *previous;
  struct block_transfer *next;
  os_dma_completion_info done;
  os_result stop_reason;
  os_result result;
  irqstate_t flags;
  bool covered_failure = false;
  bool backend_flush_ok = false;

  flags = spin_lock_irqsave(&adapter->lock);
  if (transfer->finishing || !transfer->completed || !transfer->quiesced)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return;
    }

  transfer->finishing = true;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (transfer->mapping != NULL)
    {
      if (transfer->submitted_mapping)
        {
          memset(&done, 0, sizeof(done));
          done.hardware_quiesced = 1;
          done.status = transfer->operation_result;
          done.valid_bytes = transfer->plan.operation == 0x0201u ?
                             transfer->progress.completed_blocks *
                             transfer->plan.block_bytes : 0;
          result = os_dma_mapping_complete(transfer->mapping, &done);
          if (result.code != OS_OK)
            {
              goto retry;
            }

          transfer->submitted_mapping = false;
        }

      result = os_dma_mapping_release(transfer->mapping);
      if (result.code != OS_OK)
        {
          goto retry;
        }

      transfer->mapping = NULL;
    }

  if (transfer->channel != NULL)
    {
      result = os_resource_group_release(transfer->channel);
      if (result.code != OS_OK)
        {
          goto retry;
        }

      transfer->channel = NULL;
    }

  if (transfer->operation_result.code == OS_OK &&
      transfer->progress.completed_blocks < transfer->count &&
      os_typed_request_stop_reason(transfer->request,
                                   &stop_reason).code == OS_OK)
    {
      transfer->operation_result = stop_reason;
    }

  if (transfer->plan.operation == 0x0203u)
    {
      backend_flush_ok = transfer->operation_result.code == OS_OK;
      flags = spin_lock_irqsave(&adapter->lock);
      covered_failure = adapter->failed_write_sequence != 0 &&
          adapter->failed_write_sequence < transfer->sequence;
      if (covered_failure)
        {
          transfer->operation_result = adapter->write_error;
        }

      spin_unlock_irqrestore(&adapter->lock, flags);
    }

  if (transfer->operation_result.code != OS_OK &&
      (transfer->progress.completed_blocks != 0 ||
       transfer->progress.uncertain_blocks != 0))
    {
      transfer->operation_result.flags |= OS_RESULT_PARTIAL;
    }

  result = os_typed_request_mark_quiesced(transfer->request,
                                           transfer->operation_result);
  if (result.code != OS_OK)
    {
      goto retry;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (transfer->plan.operation == 0x0202u &&
      transfer->operation_result.code != OS_OK &&
      adapter->failed_write_sequence == 0)
    {
      adapter->failed_write_sequence = transfer->sequence;
      adapter->write_error = transfer->operation_result;
    }

  /* A failed backend flush has not crossed the durability boundary. */
  if (transfer->plan.operation == 0x0203u && covered_failure &&
      backend_flush_ok &&
      adapter->failed_write_sequence < transfer->sequence)
    {
      adapter->failed_write_sequence = 0;
    }

  previous = NULL;
  for (next = adapter->head; next != NULL && next != transfer;
       next = next->next)
    {
      previous = next;
    }

  if (next != NULL)
    {
      next = transfer->next;
      if (previous == NULL)
        {
          adapter->head = next;
        }
      else
        {
          previous->next = next;
        }

      if (adapter->tail == transfer)
        {
          adapter->tail = previous;
        }
    }
  else
    {
      next = NULL;
    }

  transfer->queued = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (previous == NULL && next != NULL)
    {
      os_typed_request_schedule(next->request, block_start_worker, next);
    }

  os_typed_request_publish_terminal(transfer->request);
  return;

retry:
  flags = spin_lock_irqsave(&adapter->lock);
  transfer->finishing = false;
  if (!adapter->cleanup_waiting)
    {
      adapter->cleanup_waiting = true;
      spin_unlock_irqrestore(&adapter->lock, flags);
      if (wd_start(&adapter->cleanup_wdog,
                   MSEC2TICK(10) == 0 ? 1 : MSEC2TICK(10),
                   block_cleanup_wake,
                   (wdparm_t)(uintptr_t)adapter) < 0)
        {
          block_cleanup_wake((wdparm_t)(uintptr_t)adapter);
        }

      return;
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
}

os_result os_block_backend_report(os_descriptor_id descriptor,
                                  const os_block_backend_notice *notice)
{
  struct block_transfer *transfer;
  struct block_adapter *adapter;
  const void *payload;
  os_request *request;
  os_result result;
  irqstate_t flags;
  bool finish;

  if (descriptor == 0 || notice == NULL || notice->marker == 0 ||
      notice->notice_kind < 1 || notice->notice_kind > 3 ||
      notice->unit_kind != 1)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_request_lookup(notice->marker, OS_FAMILY_BLOCK,
                                   &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = block_payload(request, false, &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code == OS_OK ? block_result(OS_NOT_FOUND) : result;
    }

  transfer = (struct block_transfer *)payload;
  adapter = transfer->adapter;
  if (adapter->descriptor != descriptor ||
      notice->completed_units > transfer->count ||
      notice->uncertain_units > transfer->count - notice->completed_units ||
      (transfer->plan.operation == 0x0201u &&
       notice->uncertain_units != 0) ||
      (notice->status.code == OS_OK &&
       notice->notice_kind == 2 &&
       notice->completed_units != transfer->count &&
       transfer->plan.operation != 0x0203u))
    {
      os_typed_request_unpin(request);
      return block_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (!transfer->started || transfer->finishing ||
      transfer->completed &&
      notice->notice_kind == 2 ||
      notice->completed_units < transfer->progress.completed_blocks)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      os_typed_request_unpin(request);
      return block_result(OS_BUSY);
    }

  transfer->progress.completed_blocks = (uint32_t)notice->completed_units;
  transfer->progress.uncertain_blocks =
      (uint32_t)notice->uncertain_units;
  if (notice->notice_kind == 2)
    {
      transfer->operation_result = notice->status;
      transfer->completed = true;
    }
  else if (notice->notice_kind == 3)
    {
      transfer->quiesced = true;
    }

  finish = transfer->completed && transfer->quiesced;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (finish)
    {
      result = os_typed_request_schedule(request, block_start_worker,
                                         transfer);
    }
  else
    {
      result = block_result(OS_OK);
    }

  os_typed_request_unpin(request);
  return result;
}

os_result os_block_request_get_result(os_request *request,
                                      os_block_progress *out)
{
  const void *payload;
  os_request_result base;
  os_block_progress snapshot;
  os_result result;

  if (out == NULL)
    {
      return block_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return block_result(OS_VERSION_MISMATCH);
    }

  result = block_payload(request, true, &payload);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&base, 0, sizeof(base));
  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_get_result(request, &base);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (base.family_operation != BLOCK_READ_OPERATION &&
      base.family_operation != BLOCK_WRITE_OPERATION &&
      base.family_operation != BLOCK_FLUSH_OPERATION &&
      base.family_operation != BLOCK_DISCARD_OPERATION)
    {
      return block_result(OS_TYPE_MISMATCH);
    }

  snapshot = ((const struct block_transfer *)payload)->progress;
  snapshot.completion = base.completion;
  *out = snapshot;
  return block_result(OS_OK);
}
