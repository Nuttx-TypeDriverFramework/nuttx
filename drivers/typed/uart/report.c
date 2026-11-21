#include "private.h"
#include "../core/internal.h"

#include <nuttx/spinlock.h>
#include <nuttx/typed/memory.h>

#include <string.h>

static spinlock_t g_uart_report_lock = SP_UNLOCKED;

static void uart_finish_report(void *context)
{
  struct uart_transfer *transfer = context;
  os_uart_backend_tx_progress progress;
  os_dma_completion_info done;
  os_result result;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_uart_report_lock);
  if (transfer->settled || !transfer->report_seen ||
      !transfer->reported.hardware_quiesced ||
      (transfer->reported.status.code == OS_OK &&
       !transfer->reported.uart_tc) ||
      !transfer->reported.de_released)
    {
      spin_unlock_irqrestore(&g_uart_report_lock, flags);
      return;
    }

  transfer->settled = true;
  progress = transfer->reported;
  spin_unlock_irqrestore(&g_uart_report_lock, flags);
  if (transfer->mapping != NULL)
    {
      if (transfer->mapping_submitted && !transfer->mapping_done)
        {
          memset(&done, 0, sizeof(done));
          done.hardware_quiesced = 1;
          done.status = progress.status;
          done.valid_bytes = progress.dma_consumed_bytes;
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

  transfer->result.bytes_on_wire = progress.progress_valid ?
                                    progress.bytes_on_wire : 0;
  transfer->result.progress_valid = progress.progress_valid;
  transfer->result.line_complete = progress.status.code == OS_OK;
  transfer->result.line_complete_ns = progress.status.code == OS_OK ?
                                       progress.line_complete_ns : 0;
  result = os_typed_request_mark_quiesced(transfer->request,
                                           progress.status);
  if (result.code != OS_OK)
    {
      goto retained;
    }

  uart_tx_finish(transfer, progress.status);
  os_typed_request_publish_terminal(transfer->request);
  return;

retained:
  flags = spin_lock_irqsave(&g_uart_report_lock);
  if (transfer->cleanup_error.code == OS_OK)
    {
      transfer->cleanup_error = result;
    }

  transfer->settled = false;
  if (++transfer->cleanup_retries <= 2)
    {
      spin_unlock_irqrestore(&g_uart_report_lock, flags);
      os_typed_request_schedule(transfer->request, uart_finish_report,
                                transfer);
      return;
    }

  spin_unlock_irqrestore(&g_uart_report_lock, flags);
  nxsem_post(&transfer->adapter->tx_changed);
}

os_result uart_tx_retry_retained(struct uart_adapter *adapter)
{
  struct uart_transfer *transfer;
  const void *payload;
  os_request *request;
  os_request_id marker;
  os_result result;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_uart_lock);
  transfer = adapter->tx_head;
  marker = transfer == NULL ? 0 : transfer->plan.marker;
  spin_unlock_irqrestore(&g_uart_lock, flags);
  if (marker == 0)
    {
      return uart_result(OS_OK);
    }

  result = os_typed_request_lookup(marker, OS_FAMILY_UART, &request);
  if (result.code == OS_NOT_FOUND)
    {
      return uart_result(OS_OK);
    }

  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_request_peek_payload(request, UART_SEND_OPERATION,
                                         &payload);
  if (result.code != OS_OK || payload != transfer)
    {
      os_typed_request_unpin(request);
      return result.code == OS_OK ? uart_result(OS_OK) : result;
    }

  flags = spin_lock_irqsave(&g_uart_report_lock);
  if (transfer->cleanup_error.code == OS_OK ||
      transfer->settled)
    {
      spin_unlock_irqrestore(&g_uart_report_lock, flags);
      os_typed_request_unpin(request);
      return uart_result(OS_OK);
    }

  transfer->cleanup_retries = 0;
  spin_unlock_irqrestore(&g_uart_report_lock, flags);
  result = os_typed_request_schedule(request, uart_finish_report,
                                     transfer);
  os_typed_request_unpin(request);
  return result;
}

os_result uart_tx_retained_error(struct uart_adapter *adapter)
{
  struct uart_transfer *transfer;
  os_result result = uart_result(OS_OK);
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_uart_lock);
  transfer = adapter->tx_head;
  if (transfer != NULL)
    {
      irqstate_t report_flags = spin_lock_irqsave(&g_uart_report_lock);
      if (transfer->cleanup_retries > 2)
        {
          result = transfer->cleanup_error;
          result.flags |= OS_RESULT_BUFFER_RETAINED |
                          OS_RESULT_CONTEXT_RETAINED;
        }

      spin_unlock_irqrestore(&g_uart_report_lock, report_flags);
    }

  spin_unlock_irqrestore(&g_uart_lock, flags);
  return result;
}

os_result os_uart_backend_report_tx(
    os_descriptor_id descriptor,
    const os_uart_backend_tx_progress *progress)
{
  const void *payload;
  struct uart_transfer *transfer;
  os_request *request;
  os_result result;
  irqstate_t flags;

  if (descriptor == 0 || progress == NULL || progress->marker == 0)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (progress->abi.abi_size < sizeof(*progress) ||
      progress->abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_request_lookup(progress->marker, OS_FAMILY_UART,
                                    &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_request_peek_payload(request, UART_SEND_OPERATION,
                                          &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code == OS_OK ? uart_result(OS_NOT_FOUND) : result;
    }

  transfer = (struct uart_transfer *)payload;
  if (transfer->descriptor != descriptor ||
      progress->hardware_quiesced > 1 ||
      progress->progress_valid > 1 ||
      progress->uart_tc > 1 || progress->de_released > 1 ||
      progress->bytes_on_wire > transfer->plan.length ||
      progress->dma_consumed_bytes > transfer->plan.length ||
      (!progress->progress_valid && progress->bytes_on_wire != 0) ||
      (progress->status.code == OS_OK &&
       progress->hardware_quiesced &&
       (progress->bytes_on_wire != transfer->plan.length ||
        !progress->progress_valid || !progress->uart_tc ||
        !progress->de_released ||
        progress->line_complete_ns == 0)) ||
      (progress->status.code != OS_OK &&
       progress->line_complete_ns != 0))
    {
      os_typed_request_unpin(request);
      return uart_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_uart_report_lock);
  if (transfer->settled ||
      (transfer->report_seen && transfer->reported.hardware_quiesced))
    {
      spin_unlock_irqrestore(&g_uart_report_lock, flags);
      os_typed_request_unpin(request);
      return uart_result(OS_BUSY);
    }

  transfer->reported = *progress;
  transfer->report_seen = true;
  spin_unlock_irqrestore(&g_uart_report_lock, flags);
  if (progress->hardware_quiesced &&
      (progress->status.code != OS_OK || progress->uart_tc) &&
      progress->de_released)
    {
      result = os_typed_request_schedule(request, uart_finish_report,
                                          transfer);
    }
  else
    {
      result = uart_result(OS_OK);
    }

  os_typed_request_unpin(request);
  return result;
}
