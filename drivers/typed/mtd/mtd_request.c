#include "private.h"
#include "../core/publication_internal.h"

#include <nuttx/irq.h>
#include <nuttx/kmalloc.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/request.h>

#include <limits.h>
#include <string.h>

static const uint32_t g_mtd_operations[] =
{
  MTD_READ_OPERATION, MTD_PROGRAM_OPERATION,
  MTD_ERASE_OPERATION, MTD_SYNC_OPERATION
};

static os_result mtd_payload(os_request *request, bool terminal,
                             const void **out)
{
  os_result result;
  uint32_t i;

  for (i = 0; i < sizeof(g_mtd_operations) /
                  sizeof(g_mtd_operations[0]); i++)
    {
      result = terminal ?
          os_typed_request_get_payload(request, g_mtd_operations[i], out) :
          os_typed_request_peek_payload(request, g_mtd_operations[i], out);
      if (result.code != OS_TYPE_MISMATCH)
        {
          return result;
        }
    }

  return mtd_result(OS_TYPE_MISMATCH);
}

void mtd_transfer_destroy(void *context)
{
  struct mtd_transfer *transfer = context;
  if (transfer != NULL)
    {
      kmm_free(transfer->owned_tx);
      kmm_free(transfer);
    }
}

static void mtd_deliver(void *context, os_request *request)
{
  struct mtd_transfer *transfer = context;
  os_mtd_progress progress;

  if (transfer->completion == NULL)
    {
      return;
    }

  memset(&progress, 0, sizeof(progress));
  progress.completion.abi.abi_size = sizeof(progress);
  progress.completion.abi.abi_major = 1;
  if (os_mtd_request_get_result(request, &progress).code == OS_OK)
    {
      transfer->completion(transfer->completion_context,
          os_typed_request_id(request), &progress);
    }
}

static os_result mtd_validate(const os_mtd_caps *caps,
                              const os_mtd_geometry *geometry,
                              uint32_t operation, uint64_t offset,
                              uint64_t count, const uint8_t *bytes,
                              const os_submit_options *options,
                              bool stop_new_writes)
{
  uint32_t capability;

  if (options == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return mtd_result(OS_VERSION_MISMATCH);
    }

  if (options->reserved != 0 || options->flags != 0 ||
      options->priority > OS_PRIORITY_HIGH ||
      (options->buffer_policy != OS_BUFFER_BORROW &&
       options->buffer_policy != OS_BUFFER_COPY_TX) ||
      (options->buffer_policy == OS_BUFFER_COPY_TX &&
       operation != MTD_PROGRAM_OPERATION))
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  switch (operation)
    {
      case MTD_READ_OPERATION:
        capability = 0;
        break;
      case MTD_PROGRAM_OPERATION:
        capability = MTD_CAP_PROGRAM;
        break;
      case MTD_ERASE_OPERATION:
        capability = MTD_CAP_ERASE;
        break;
      case MTD_SYNC_OPERATION:
        capability = MTD_CAP_SYNC;
        break;
      default:
        return mtd_result(OS_INVALID_ARGUMENT);
    }

  if (capability != 0 && (caps->capability_mask & capability) == 0)
    {
      return mtd_result(OS_UNSUPPORTED);
    }

  if (stop_new_writes && (operation == MTD_PROGRAM_OPERATION ||
                          operation == MTD_ERASE_OPERATION))
    {
      return mtd_result(OS_UNAVAILABLE);
    }

  if (operation == MTD_SYNC_OPERATION)
    {
      return offset == 0 && count == 0 && bytes == NULL ?
          mtd_result(OS_OK) : mtd_result(OS_INVALID_ARGUMENT);
    }

  if (operation == MTD_ERASE_OPERATION)
    {
      return count != 0 && bytes == NULL &&
             offset < geometry->erase_block_count &&
             count <= geometry->erase_block_count - offset ?
             mtd_result(OS_OK) : mtd_result(OS_INVALID_ARGUMENT);
    }

  if (count == 0 || count > UINT32_MAX || bytes == NULL ||
      offset >= geometry->capacity_bytes ||
      count > geometry->capacity_bytes - offset)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  if (operation == MTD_PROGRAM_OPERATION &&
      (offset % geometry->program_alignment_bytes != 0 ||
       count % geometry->program_alignment_bytes != 0))
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return mtd_result(OS_OK);
}

static void mtd_reject_admitted(struct mtd_transfer *transfer,
                                os_result reason)
{
  transfer->operation_result = reason;
  transfer->chunk_completed = true;
  transfer->chunk_quiesced = true;
  os_typed_request_schedule(transfer->request, mtd_worker, transfer);
}

os_result mtd_submit(os_mtd_session *mtd, uint32_t operation,
                     uint64_t offset, uint64_t count, uint8_t *bytes,
                     const os_submit_options *options,
                     os_mtd_completion completion, void *context,
                     os_request **out)
{
  struct os_session_core *session;
  struct os_typed_publication_frame *frame;
  const struct os_typed_backend *backend;
  struct mtd_adapter *adapter;
  struct mtd_transfer *transfer;
  os_mtd_caps caps;
  os_mtd_geometry geometry;
  os_epoch epoch;
  os_result result;
  irqstate_t flags;
  bool first;
  bool stop_new_writes;

  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (up_interrupt_context())
    {
      return mtd_result(OS_INVALID_CONTEXT);
    }

  result = os_typed_view_session(mtd, OS_FAMILY_MTD, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(session, OS_FAMILY_MTD, &backend);
  if (result.code != OS_OK)
    {
      return result;
    }

  adapter = backend->context;
  flags = spin_lock_irqsave(&adapter->lock);
  caps = adapter->caps;
  geometry = adapter->geometry;
  stop_new_writes = adapter->stop_new_writes;
  result = adapter->initialized && !adapter->retiring &&
           !adapter->shutdown_done && !adapter->maintenance ?
           mtd_result(OS_OK) : mtd_result(OS_UNAVAILABLE);
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = mtd_validate(&caps, &geometry, operation, offset, count, bytes,
                         options, stop_new_writes);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (!adapter->forwarded)
    {
      /* This selected W25 software slice has no physical MTD transport. */
      return mtd_result(OS_UNSUPPORTED);
    }

  transfer = kmm_zalloc(sizeof(*transfer));
  if (transfer == NULL)
    {
      return mtd_result(OS_NO_MEMORY);
    }

  transfer->adapter = adapter;
  transfer->offset = offset;
  transfer->count = count;
  transfer->bytes = bytes;
  transfer->operation = operation;
  transfer->unit_kind = operation == MTD_ERASE_OPERATION ? 2u : 1u;
  transfer->buffer_policy = options->buffer_policy;
  transfer->completion = completion;
  transfer->completion_context = context;
  transfer->operation_result = mtd_result(OS_OK);
  transfer->progress.completion.abi.abi_size =
      sizeof(transfer->progress);
  transfer->progress.completion.abi.abi_major = 1;
  transfer->progress.unit_kind = transfer->unit_kind;
  if (options->buffer_policy == OS_BUFFER_COPY_TX)
    {
      transfer->owned_tx = kmm_malloc((size_t)count);
      if (transfer->owned_tx == NULL)
        {
          mtd_transfer_destroy(transfer);
          return mtd_result(OS_NO_MEMORY);
        }

      memcpy(transfer->owned_tx, bytes, (size_t)count);
      transfer->bytes = transfer->owned_tx;
    }

  result = os_typed_session_execution_acquire(session, &frame, &epoch);
  if (result.code != OS_OK)
    {
      mtd_transfer_destroy(transfer);
      return result;
    }

  result = os_typed_request_admit(session, operation, 0, epoch, options,
      operation == MTD_READ_OPERATION ||
      (operation == MTD_PROGRAM_OPERATION &&
       options->buffer_policy == OS_BUFFER_BORROW),
      completion == NULL ? NULL : mtd_deliver, transfer, out);
  os_typed_publication_release(frame);
  if (result.code != OS_OK)
    {
      mtd_transfer_destroy(transfer);
      return result;
    }

  transfer->request = *out;
  transfer->plan.abi.abi_size = sizeof(transfer->plan);
  transfer->plan.abi.abi_major = 1;
  transfer->plan.marker = os_typed_request_id(*out);
  transfer->plan.report_epoch = epoch;
  transfer->plan.route = OS_MTD_ROUTE_FORWARDED;
  transfer->plan.operation = operation & 0xffffu;
  transfer->plan.unit_kind = transfer->unit_kind;
  transfer->progress.completion.request_id = transfer->plan.marker;
  result = os_typed_request_set_payload(*out, transfer,
                                         mtd_transfer_destroy);
  if (result.code != OS_OK)
    {
      mtd_reject_admitted(transfer, result);
      return mtd_result(OS_OK);
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->next_sequence == UINT64_MAX || adapter->maintenance ||
      adapter->retiring || adapter->shutdown_done ||
      (adapter->stop_new_writes &&
       (operation == MTD_PROGRAM_OPERATION ||
        operation == MTD_ERASE_OPERATION)))
    {
      result = mtd_result(adapter->next_sequence == UINT64_MAX ?
                          OS_NO_MEMORY : OS_UNAVAILABLE);
      spin_unlock_irqrestore(&adapter->lock, flags);
      mtd_reject_admitted(transfer, result);
      return mtd_result(OS_OK);
    }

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
      result = os_typed_request_schedule(*out, mtd_worker, transfer);
      if (result.code != OS_OK)
        {
          transfer->schedule_failed = true;
          os_typed_request_stop_intent(*out, result);
        }
    }

  return mtd_result(OS_OK);
}

static os_result mtd_plan_chunk(struct mtd_transfer *transfer)
{
  struct mtd_adapter *adapter = transfer->adapter;
  uint64_t remaining = transfer->count - transfer->cursor;
  uint64_t chunk = remaining;
  uint64_t address;
  uint32_t alignment = adapter->geometry.program_alignment_bytes;

  if (transfer->chunk_serial == UINT64_MAX)
    {
      return mtd_result(OS_NO_MEMORY);
    }

  transfer->chunk_serial++;
  transfer->plan.chunk_serial = transfer->chunk_serial;
  memset(&transfer->plan.dma, 0, sizeof(transfer->plan.dma));
  transfer->plan.cpu_bytes = NULL;
  transfer->plan.length_bytes = 0;
  transfer->plan.direction = 0;
  transfer->plan.offset = 0;
  transfer->plan.count = 0;
  if (transfer->operation == MTD_SYNC_OPERATION)
    {
      transfer->chunk_units = 0;
      return mtd_result(OS_OK);
    }

  if (transfer->offset > UINT64_MAX - transfer->cursor)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  address = transfer->offset + transfer->cursor;
  if (transfer->operation == MTD_ERASE_OPERATION)
    {
      transfer->plan.offset = address;
      transfer->plan.count = 1;
      transfer->chunk_units = 1;
      return mtd_result(OS_OK);
    }

  if (chunk > adapter->caps.max_transfer_bytes)
    {
      chunk = adapter->caps.max_transfer_bytes;
    }

  if (transfer->operation == MTD_PROGRAM_OPERATION &&
      adapter->geometry.program_page_bytes != 0)
    {
      uint32_t page = adapter->geometry.program_page_bytes;
      uint32_t page_remaining = page - (uint32_t)(address % page);
      if (chunk > page_remaining)
        {
          chunk = page_remaining;
        }

      chunk -= chunk % alignment;
    }

  if (chunk == 0 || chunk > UINT32_MAX)
    {
      return mtd_result(OS_CONFIG_CONFLICT);
    }

  transfer->plan.offset = address;
  transfer->plan.count = chunk;
  transfer->plan.length_bytes = (uint32_t)chunk;
  transfer->plan.cpu_bytes = transfer->bytes + (size_t)transfer->cursor;
  transfer->plan.direction = transfer->operation == MTD_READ_OPERATION ?
                              OS_TRANSPORT_DIRECTION_RX :
                              OS_TRANSPORT_DIRECTION_TX;
  transfer->chunk_units = chunk;
  return mtd_result(OS_OK);
}

static void mtd_finish(struct mtd_transfer *transfer)
{
  struct mtd_adapter *adapter = transfer->adapter;
  struct mtd_transfer *previous = NULL;
  struct mtd_transfer *item;
  struct mtd_transfer *next = NULL;
  os_result stop_reason;
  os_result result;
  irqstate_t flags;
  bool covered_failure = false;

  flags = spin_lock_irqsave(&adapter->lock);
  if (transfer->finishing ||
      (transfer->chunk_started &&
       !(transfer->chunk_completed && transfer->chunk_quiesced)))
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return;
    }

  transfer->finishing = true;
  result = transfer->operation_result;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (os_typed_request_stop_reason(transfer->request,
                                    &stop_reason).code == OS_OK &&
      !(result.code == OS_OK &&
        transfer->progress.completed_units == transfer->count))
    {
      result = stop_reason;
    }
  else if (result.code == OS_OK &&
           transfer->progress.completed_units < transfer->count)
    {
      result = mtd_result(OS_CONFIG_CONFLICT);
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (transfer->operation == MTD_SYNC_OPERATION &&
      result.code == OS_OK && adapter->failed_write_sequence != 0 &&
      adapter->failed_write_sequence < transfer->sequence)
    {
      result = adapter->failed_write_result;
      covered_failure = true;
    }

  if ((transfer->operation == MTD_PROGRAM_OPERATION ||
       transfer->operation == MTD_ERASE_OPERATION) &&
      result.code != OS_OK && adapter->failed_write_sequence == 0)
    {
      adapter->failed_write_sequence = transfer->sequence;
      adapter->failed_write_result = result;
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  if (result.code != OS_OK &&
      (transfer->progress.completed_units != 0 ||
       transfer->progress.uncertain_units != 0))
    {
      result.flags |= OS_RESULT_PARTIAL;
    }

  if (os_typed_request_mark_quiesced(transfer->request,
                                      result).code != OS_OK)
    {
      flags = spin_lock_irqsave(&adapter->lock);
      transfer->finishing = false;
      spin_unlock_irqrestore(&adapter->lock, flags);
      return;
    }

  flags = spin_lock_irqsave(&adapter->lock);
  if (covered_failure &&
      adapter->failed_write_sequence < transfer->sequence)
    {
      adapter->failed_write_sequence = 0;
    }

  for (item = adapter->head; item != NULL && item != transfer;
       item = item->next)
    {
      previous = item;
    }

  if (item != NULL)
    {
      if (previous == NULL)
        {
          adapter->head = transfer->next;
          next = adapter->head;
        }
      else
        {
          previous->next = transfer->next;
        }

      if (adapter->tail == transfer)
        {
          adapter->tail = previous;
        }
    }

  transfer->queued = false;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (next != NULL)
    {
      os_typed_request_schedule(next->request, mtd_worker, next);
    }

  os_typed_request_publish_terminal(transfer->request);
}

void mtd_worker(void *context)
{
  struct mtd_transfer *transfer = context;
  struct mtd_adapter *adapter = transfer->adapter;
  os_result stop_reason;
  os_result result;
  irqstate_t flags;
  bool head;
  bool start_outer;
  bool start_chunk;
  bool resume_chunk;

  flags = spin_lock_irqsave(&adapter->lock);
  if (transfer->finishing)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      return;
    }

  head = adapter->head == transfer || !transfer->queued;
  if (transfer->chunk_completed && transfer->chunk_quiesced)
    {
      if (transfer->operation_result.code != OS_OK ||
          transfer->progress.completed_units == transfer->count ||
          transfer->operation == MTD_SYNC_OPERATION)
        {
          spin_unlock_irqrestore(&adapter->lock, flags);
          mtd_finish(transfer);
          return;
        }

      transfer->cursor = transfer->progress.completed_units;
      transfer->chunk_started = false;
      transfer->chunk_completed = false;
      transfer->chunk_quiesced = false;
      transfer->chunk_units = 0;
    }

  start_outer = !transfer->started;
  start_chunk = !transfer->chunk_started;
  resume_chunk = transfer->chunk_started;
  spin_unlock_irqrestore(&adapter->lock, flags);

  if (os_typed_request_stop_reason(transfer->request,
                                    &stop_reason).code == OS_OK &&
      start_chunk)
    {
      flags = spin_lock_irqsave(&adapter->lock);
      transfer->operation_result = stop_reason;
      spin_unlock_irqrestore(&adapter->lock, flags);
      mtd_finish(transfer);
      return;
    }

  if (!head)
    {
      return;
    }

  if (resume_chunk)
    {
      if (adapter->ops->resume != NULL)
        {
          adapter->ops->resume(adapter->context,
                               os_typed_request_id(transfer->request));
        }

      return;
    }

  if (start_outer)
    {
      result = os_typed_request_mark_prepared(transfer->request);
      if (result.code == OS_OK)
        {
          result = os_typed_request_mark_started(transfer->request);
        }

      if (result.code != OS_OK)
        {
          if (os_typed_request_stop_reason(transfer->request,
                                            &stop_reason).code == OS_OK)
            {
              result = stop_reason;
            }

          flags = spin_lock_irqsave(&adapter->lock);
          transfer->operation_result = result;
          spin_unlock_irqrestore(&adapter->lock, flags);
          mtd_finish(transfer);
          return;
        }

      flags = spin_lock_irqsave(&adapter->lock);
      transfer->started = true;
      spin_unlock_irqrestore(&adapter->lock, flags);
    }

  flags = spin_lock_irqsave(&adapter->lock);
  result = mtd_plan_chunk(transfer);
  if (result.code == OS_OK)
    {
      transfer->chunk_started = true;
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  if (result.code == OS_OK)
    {
      result = adapter->ops->start(adapter->context, &transfer->plan);
    }

  if (result.code != OS_OK)
    {
      /* A start rejection is only legal before that chunk accessed hardware. */
      if (os_typed_request_stop_reason(transfer->request,
                                        &stop_reason).code == OS_OK)
        {
          result = stop_reason;
        }

      flags = spin_lock_irqsave(&adapter->lock);
      transfer->chunk_started = false;
      transfer->operation_result = result;
      spin_unlock_irqrestore(&adapter->lock, flags);
      mtd_finish(transfer);
    }
}

os_result os_mtd_backend_report(os_descriptor_id descriptor,
                                 const os_mtd_backend_notice *notice)
{
  const void *payload;
  struct mtd_transfer *transfer;
  struct mtd_adapter *adapter;
  os_request *request;
  os_result result;
  irqstate_t flags;
  bool finish;
  bool stop;

  if (descriptor == 0 || notice == NULL || notice->marker == 0 ||
      notice->chunk_serial == 0 || notice->notice_kind < 1 ||
      notice->notice_kind > 3 ||
      (notice->unit_kind != 1 && notice->unit_kind != 2))
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_request_lookup(notice->marker, OS_FAMILY_MTD,
                                    &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = mtd_payload(request, false, &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code == OS_OK ? mtd_result(OS_NOT_FOUND) : result;
    }

  transfer = (struct mtd_transfer *)payload;
  adapter = transfer->adapter;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->descriptor != descriptor || transfer->finishing ||
      !transfer->chunk_started ||
      notice->chunk_serial != transfer->plan.chunk_serial ||
      notice->unit_kind != transfer->unit_kind)
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      os_typed_request_unpin(request);
      return mtd_result(OS_REMOVED);
    }

  if (notice->completed_units > transfer->count ||
      notice->completed_units >
          transfer->cursor + transfer->chunk_units ||
      notice->completed_units < transfer->cursor ||
      notice->uncertain_units >
          transfer->cursor + transfer->chunk_units - notice->completed_units ||
      notice->uncertain_units >
          transfer->count - notice->completed_units ||
      notice->uncertain_units > transfer->chunk_units ||
      notice->completed_units < transfer->progress.completed_units ||
      (transfer->chunk_completed && notice->notice_kind == 1) ||
      (transfer->chunk_completed &&
       notice->completed_units != transfer->progress.completed_units) ||
      (transfer->chunk_completed &&
       notice->uncertain_units != transfer->progress.uncertain_units) ||
      (transfer->operation == MTD_READ_OPERATION &&
       notice->uncertain_units != 0) ||
      (notice->notice_kind == 2 && transfer->chunk_completed) ||
      (notice->notice_kind == 3 && transfer->chunk_quiesced) ||
      (notice->status.code == OS_OK && notice->notice_kind == 2 &&
       notice->completed_units !=
           transfer->cursor + transfer->chunk_units))
    {
      spin_unlock_irqrestore(&adapter->lock, flags);
      os_typed_request_unpin(request);
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  transfer->progress.completed_units = notice->completed_units;
  transfer->progress.uncertain_units = notice->uncertain_units;
  if (notice->notice_kind == 2)
    {
      transfer->operation_result = notice->status;
      transfer->chunk_completed = true;
    }
  else if (notice->notice_kind == 3)
    {
      transfer->chunk_quiesced = true;
    }

  finish = transfer->chunk_completed && transfer->chunk_quiesced;
  stop = notice->notice_kind == 2 && notice->status.code != OS_OK;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (stop)
    {
      os_typed_request_stop_intent(request, notice->status);
    }

  result = finish ? os_typed_request_schedule(request, mtd_worker,
                                               transfer) : mtd_result(OS_OK);
  os_typed_request_unpin(request);
  return result;
}

os_result os_mtd_backend_report_ecc(os_descriptor_id descriptor,
                                     os_request_id marker,
                                     uint32_t corrected_bits)
{
  const void *payload;
  struct mtd_transfer *transfer;
  struct mtd_adapter *adapter;
  os_request *request;
  os_result result;
  irqstate_t flags;

  if (descriptor == 0 || marker == 0)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_request_lookup(marker, OS_FAMILY_MTD, &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = mtd_payload(request, false, &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code != OS_OK ? result : mtd_result(OS_NOT_FOUND);
    }

  transfer = (struct mtd_transfer *)payload;
  adapter = transfer->adapter;
  flags = spin_lock_irqsave(&adapter->lock);
  if (adapter->descriptor != descriptor ||
      (adapter->caps.capability_mask & MTD_CAP_ECC) == 0 ||
      transfer->ecc_reported || transfer->chunk_completed)
    {
      result = mtd_result(OS_UNSUPPORTED);
    }
  else
    {
      transfer->progress.corrected_bit_count = corrected_bits;
      transfer->ecc_reported = true;
      result = mtd_result(OS_OK);
    }

  spin_unlock_irqrestore(&adapter->lock, flags);
  os_typed_request_unpin(request);
  return result;
}

os_result os_mtd_backend_kick(os_descriptor_id child_descriptor,
                               os_device_id expected_child_device,
                               uint64_t expected_child_generation,
                               os_epoch expected_request_epoch,
                               os_request_id outer_marker)
{
  const void *payload;
  struct mtd_transfer *transfer;
  struct mtd_adapter *adapter;
  os_request *request;
  os_result result;
  irqstate_t flags;
  uint64_t serial;
  bool active;

  if (child_descriptor == 0 || expected_child_device == 0 ||
      expected_child_generation == 0 || expected_request_epoch == 0 ||
      outer_marker == 0)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_request_lookup(outer_marker, OS_FAMILY_MTD, &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = mtd_payload(request, false, &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code != OS_OK ? result : mtd_result(OS_NOT_FOUND);
    }

  transfer = (struct mtd_transfer *)payload;
  adapter = transfer->adapter;
  flags = spin_lock_irqsave(&adapter->lock);
  active = adapter->descriptor == child_descriptor &&
           adapter->device_id == expected_child_device &&
           adapter->generation == expected_child_generation &&
           !adapter->retiring && !adapter->shutdown_done &&
           transfer->plan.report_epoch == expected_request_epoch &&
           transfer->plan.marker == outer_marker &&
           transfer->plan.route == OS_MTD_ROUTE_FORWARDED &&
           transfer->queued && transfer->chunk_started &&
           !transfer->finishing;
  serial = transfer->plan.chunk_serial;
  spin_unlock_irqrestore(&adapter->lock, flags);
  if (!active)
    {
      os_typed_request_unpin(request);
      return mtd_result(OS_REMOVED);
    }

  result = os_typed_request_schedule(request, mtd_worker, transfer);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&adapter->lock);
      active = transfer->chunk_started && !transfer->finishing &&
               transfer->plan.chunk_serial == serial;
      if (active)
        {
          transfer->schedule_failed = true;
          adapter->stop_new_writes = true;
          if (transfer->operation_result.code == OS_OK)
            {
              transfer->operation_result = result;
            }
        }

      spin_unlock_irqrestore(&adapter->lock, flags);
      if (active)
        {
          os_typed_request_stop_intent(request, result);
        }
      else
        {
          result = mtd_result(OS_REMOVED);
        }
    }

  os_typed_request_unpin(request);
  return result;
}

os_result os_mtd_request_get_result(os_request *request,
                                    os_mtd_progress *out)
{
  const void *payload;
  const struct mtd_transfer *transfer;
  os_request_result base;
  os_mtd_progress progress;
  os_result result;

  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return mtd_result(OS_VERSION_MISMATCH);
    }

  result = mtd_payload(request, true, &payload);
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

  if (base.family_operation != MTD_READ_OPERATION &&
      base.family_operation != MTD_PROGRAM_OPERATION &&
      base.family_operation != MTD_ERASE_OPERATION &&
      base.family_operation != MTD_SYNC_OPERATION)
    {
      return mtd_result(OS_TYPE_MISMATCH);
    }

  transfer = payload;
  progress = transfer->progress;
  progress.completion = base.completion;
  progress.completion.abi.abi_size = sizeof(progress);
  *out = progress;
  return mtd_result(OS_OK);
}

os_result os_mtd_submit_read(os_mtd_session *mtd,
                             const os_mtd_read_description *read,
                             const os_submit_options *options,
                             os_mtd_completion completion, void *context,
                             os_request **out)
{
  if (read == NULL)
    {
      if (out != NULL) *out = NULL;
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return mtd_submit(mtd, MTD_READ_OPERATION, read->offset,
                    read->length, read->buffer, options,
                    completion, context, out);
}

os_result os_mtd_submit_program(os_mtd_session *mtd,
                                const os_mtd_program_description *program,
                                const os_submit_options *options,
                                os_mtd_completion completion, void *context,
                                os_request **out)
{
  if (program == NULL)
    {
      if (out != NULL) *out = NULL;
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return mtd_submit(mtd, MTD_PROGRAM_OPERATION, program->offset,
                    program->length, (uint8_t *)program->buffer, options,
                    completion, context, out);
}

os_result os_mtd_submit_erase(os_mtd_session *mtd,
                              const os_mtd_erase_range *range,
                              const os_submit_options *options,
                              os_mtd_completion completion, void *context,
                              os_request **out)
{
  if (range == NULL)
    {
      if (out != NULL) *out = NULL;
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return mtd_submit(mtd, MTD_ERASE_OPERATION, range->first_block,
                    range->count, NULL, options, completion, context, out);
}

os_result mtd_sync_operation(os_mtd_session *mtd, uint32_t operation,
                             uint64_t offset, uint64_t count, uint8_t *bytes,
                             os_deadline deadline, os_mtd_progress *out)
{
  os_submit_options options;
  os_request_result base;
  os_request *request;
  os_result result;
  os_result release_result;

  if (out != NULL &&
      (out->completion.abi.abi_size < sizeof(*out) ||
       out->completion.abi.abi_major != 1))
    {
      return mtd_result(OS_VERSION_MISMATCH);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      result = mtd_result(OS_INVALID_CONTEXT);
      goto failed;
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.deadline = deadline;
  options.buffer_policy = OS_BUFFER_BORROW;
  result = mtd_submit(mtd, operation, offset, count, bytes, &options,
                      NULL, NULL, &request);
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
      os_typed_request_stop_intent(request, mtd_result(OS_TIMEOUT));
      result = os_request_wait(request, (os_deadline){UINT64_MAX}, &base);
    }

  if (result.code == OS_OK)
    {
      if (out != NULL)
        {
          result = os_mtd_request_get_result(request, out);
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

  release_result = os_request_wait_callbacks(request,
                                             (os_deadline){UINT64_MAX});
  if (release_result.code == OS_OK)
    {
      release_result = os_request_release(request);
    }

  return release_result.code == OS_OK ? result : release_result;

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

os_result os_mtd_read(os_mtd_session *mtd,
                       const os_mtd_read_description *read,
                       os_deadline deadline, os_mtd_progress *out)
{
  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return read == NULL ?
      mtd_sync_operation(mtd, MTD_READ_OPERATION, 0, 0, NULL,
                         deadline, out) :
      mtd_sync_operation(mtd, MTD_READ_OPERATION, read->offset,
                         read->length, read->buffer, deadline, out);
}

os_result os_mtd_program(os_mtd_session *mtd,
                          const os_mtd_program_description *program,
                          os_deadline deadline, os_mtd_progress *out)
{
  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return program == NULL ?
      mtd_sync_operation(mtd, MTD_PROGRAM_OPERATION, 0, 0, NULL,
                         deadline, out) :
      mtd_sync_operation(mtd, MTD_PROGRAM_OPERATION, program->offset,
                         program->length, (uint8_t *)program->buffer,
                         deadline, out);
}

os_result os_mtd_erase(os_mtd_session *mtd,
                        const os_mtd_erase_range *range,
                        os_deadline deadline, os_mtd_progress *out)
{
  if (out == NULL)
    {
      return mtd_result(OS_INVALID_ARGUMENT);
    }

  return range == NULL ?
      mtd_sync_operation(mtd, MTD_ERASE_OPERATION, 0, 0, NULL,
                         deadline, out) :
      mtd_sync_operation(mtd, MTD_ERASE_OPERATION, range->first_block,
                         range->count, NULL, deadline, out);
}

os_result os_mtd_sync(os_mtd_session *mtd, os_deadline deadline)
{
  return mtd_sync_operation(mtd, MTD_SYNC_OPERATION, 0, 0, NULL,
                             deadline, NULL);
}
