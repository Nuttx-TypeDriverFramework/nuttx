#include "private.h"
#include "../core/internal.h"

#include <nuttx/typed/device.h>
#include <nuttx/typed/memory.h>

#include <nuttx/spinlock.h>
#include <stdint.h>

static spinlock_t g_spi_report_lock = SP_UNLOCKED;

static os_result spi_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

void spi_finish_report(void *context)
{
  struct spi_transfer *transfer = context;
  os_spi_backend_progress report;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  uint32_t word_bytes;

  flags = spin_lock_irqsave(&g_spi_report_lock);
  if (transfer->settled || !transfer->report_seen ||
      !transfer->reported.hardware_quiesced ||
      !transfer->reported.cs_released)
    {
      spin_unlock_irqrestore(&g_spi_report_lock, flags);
      return;
    }

  transfer->settled = true;
  report = transfer->reported;
  spin_unlock_irqrestore(&g_spi_report_lock, flags);

  word_bytes = (transfer->plan.config.word_bits + 7) / 8;
  for (i = 0; i < transfer->segment_count; i++)
    {
      os_dma_completion_info done;
      uint32_t tx_words;
      uint32_t rx_words;

      if (transfer->segments[i].execution != OS_SPI_EXEC_DMA)
        {
          continue;
        }

      tx_words = i < report.completed_segments ?
                 transfer->segments[i].word_count :
                 (i == report.active_segment && report.tx_prefix_valid ?
                  report.active_tx_words : 0);
      rx_words = i < report.completed_segments ?
                 transfer->segments[i].word_count :
                 (i == report.active_segment && report.rx_prefix_valid ?
                  report.active_rx_words : 0);
      done.hardware_quiesced = 1;
      done.status = report.status;
      if (transfer->tx_mappings != NULL &&
          transfer->tx_mappings[i] != NULL)
        {
          if (transfer->tx_mapping_submitted[i] &&
              !transfer->tx_mapping_done[i])
            {
              done.valid_bytes = tx_words * word_bytes;
              result = os_dma_mapping_complete(transfer->tx_mappings[i],
                                               &done);
              if (result.code != OS_OK)
                {
                  goto retained;
                }

              transfer->tx_mapping_done[i] = 1;
            }

          result = os_dma_mapping_release(transfer->tx_mappings[i]);
          if (result.code != OS_OK)
            {
              goto retained;
            }

          transfer->tx_mappings[i] = NULL;
        }

      if (transfer->rx_mappings != NULL &&
          transfer->rx_mappings[i] != NULL)
        {
          if (transfer->rx_mapping_submitted[i] &&
              !transfer->rx_mapping_done[i])
            {
              done.valid_bytes = rx_words * word_bytes;
              result = os_dma_mapping_complete(transfer->rx_mappings[i],
                                               &done);
              if (result.code != OS_OK)
                {
                  goto retained;
                }

              transfer->rx_mapping_done[i] = 1;
            }

          result = os_dma_mapping_release(transfer->rx_mappings[i]);
          if (result.code != OS_OK)
            {
              goto retained;
            }

          transfer->rx_mappings[i] = NULL;
        }
    }

  if (transfer->dma_channels != NULL)
    {
      result = os_resource_group_release(transfer->dma_channels);
      if (result.code != OS_OK)
        {
          goto retained;
        }

      transfer->dma_channels = NULL;
    }

  if (transfer->plan.config.word_bits % 8 != 0)
    {
      uint8_t low_mask =
          (uint8_t)((1u << (transfer->plan.config.word_bits % 8)) - 1u);
      for (i = 0; i < transfer->segment_count; i++)
        {
          uint32_t valid_words;
          uint32_t word;

          if (transfer->rx_buffers[i] == NULL)
            {
              continue;
            }

          valid_words = i < report.completed_segments ?
                        transfer->segments[i].word_count :
                        (i == report.active_segment &&
                         report.rx_prefix_valid ? report.active_rx_words : 0);
          for (word = 0; word < valid_words; word++)
            {
              transfer->rx_buffers[i][word * word_bytes + word_bytes - 1] &=
                  low_mask;
            }
        }
    }

  transfer->result.completed_segments = report.completed_segments;
  transfer->result.active_segment = report.active_segment;
  transfer->result.active_tx_words = report.tx_prefix_valid ?
                                      report.active_tx_words : 0;
  transfer->result.active_rx_words = report.rx_prefix_valid ?
                                      report.active_rx_words : 0;
  transfer->result.tx_prefix_valid = report.tx_prefix_valid;
  transfer->result.rx_prefix_valid = report.rx_prefix_valid;
  transfer->result.clock_complete_ns = report.status.code == OS_OK ?
                                        report.clock_complete_ns : 0;
  result = os_typed_request_mark_quiesced(transfer->request, report.status);
  if (result.code == OS_OK)
    {
      spi_transfer_fault_clear(transfer);
      spi_release_controller(transfer->adapter, transfer->plan.target);
      os_typed_request_publish_terminal(transfer->request);
    }

  return;

retained:
  flags = spin_lock_irqsave(&g_spi_report_lock);
  transfer->settled = false;
  spin_unlock_irqrestore(&g_spi_report_lock, flags);
}

os_result os_spi_backend_report_progress(
    os_descriptor_id controller, const os_spi_backend_progress *progress)
{
  const void *payload;
  struct spi_transfer *transfer;
  os_request *request;
  os_result result;
  irqstate_t flags;
  uint32_t active;

  if (controller == 0 || progress == NULL || progress->marker == 0)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (progress->abi.abi_size < sizeof(*progress) ||
      progress->abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_request_lookup(progress->marker, OS_FAMILY_SPI,
                                   &request);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_request_peek_payload(request, SPI_TRANSFER_OPERATION,
                                         &payload);
  if (result.code != OS_OK || payload == NULL)
    {
      os_typed_request_unpin(request);
      return result.code == OS_OK ? spi_result(OS_NOT_FOUND) : result;
    }

  transfer = (struct spi_transfer *)payload;
  active = progress->active_segment;
  if (transfer->controller != controller ||
      progress->completed_segments > transfer->segment_count ||
      (progress->completed_segments == transfer->segment_count &&
       active != UINT32_MAX) ||
      (progress->completed_segments < transfer->segment_count &&
       active != progress->completed_segments) ||
      progress->tx_prefix_valid > 1 || progress->rx_prefix_valid > 1 ||
      (!progress->tx_prefix_valid && progress->active_tx_words != 0) ||
      (!progress->rx_prefix_valid && progress->active_rx_words != 0) ||
      progress->hardware_quiesced > 1 || progress->cs_released > 1 ||
      (progress->status.code == OS_OK &&
       progress->completed_segments != transfer->segment_count &&
       progress->hardware_quiesced != 0))
    {
      os_typed_request_unpin(request);
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (active != UINT32_MAX &&
      (progress->active_tx_words > transfer->segments[active].word_count ||
       progress->active_rx_words > transfer->segments[active].word_count))
    {
      os_typed_request_unpin(request);
      return spi_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_spi_report_lock);
  if (transfer->settled ||
      (transfer->report_seen &&
       progress->completed_segments < transfer->reported.completed_segments))
    {
      spin_unlock_irqrestore(&g_spi_report_lock, flags);
      os_typed_request_unpin(request);
      return spi_result(OS_BUSY);
    }

  transfer->reported = *progress;
  transfer->report_seen = true;
  spin_unlock_irqrestore(&g_spi_report_lock, flags);

  if (progress->hardware_quiesced && progress->cs_released)
    {
      result = os_typed_request_schedule(request, spi_transfer_worker,
                                         transfer);
    }
  else
    {
      result = spi_result(OS_OK);
    }

  os_typed_request_unpin(request);
  return result;
}
