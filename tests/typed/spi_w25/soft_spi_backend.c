#include "soft_spi_backend.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <nuttx/typed/spi.h>

#define RESULT(code) ((os_result){ (code), OS_DOMAIN_SPI, 0, 0 })

extern bool os_typed_in_engine(void);

void nspi_soft_spi_init(struct nspi_soft_spi *spi,
                        os_descriptor_id controller)
{
  memset(spi, 0, sizeof(*spi));
  InitializeSRWLock(&spi->lock);
  spi->controller = controller;
  spi->control_quiesced = 1u;
}

static os_result describe(void *context, os_spi_capabilities *out)
{
  struct nspi_soft_spi *spi = context;
  if (out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1u)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockExclusive(&spi->lock);
  spi->describe_calls++;
  ReleaseSRWLockExclusive(&spi->lock);

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1u;
  out->flags = OS_SPI_CAP_FULL_DUPLEX;
  out->word_bits_mask = UINT64_C(1) << 7;
  out->frequency_min_hz = 100000u;
  out->frequency_max_hz = 10000000u;
  out->max_segments = 4u;
  out->max_words_per_segment = 64u;
  out->max_requests = 1u;
  return RESULT(OS_OK);
}

static os_result prepare_config(void *context, os_descriptor_id target,
                                const os_spi_config *desired,
                                os_spi_config *resolved)
{
  (void)context;
  if (target < 2u || target > 3u || desired == NULL || resolved == NULL ||
      (desired->mode != OS_SPI_MODE_0 &&
       desired->mode != OS_SPI_MODE_1 &&
       desired->mode != OS_SPI_MODE_3) || desired->word_bits != 8u ||
      desired->bit_order != OS_SPI_MSB_FIRST ||
      !((desired->frequency_hz == 1000000u &&
         desired->rate_goal_kind == OS_RATE_GOAL_EXACT) ||
        (desired->frequency_hz == 2000000u &&
         desired->rate_goal_kind == OS_RATE_GOAL_CEILING)))
    {
      return RESULT(OS_UNSUPPORTED);
    }

  *resolved = *desired;
  resolved->frequency_hz = desired->frequency_hz == 2000000u ?
                           1500000u : 1000000u;
  return RESULT(OS_OK);
}

static os_result configure(void *context, os_descriptor_id target,
                           const os_spi_config *desired,
                           os_spi_config *actual)
{
  struct nspi_soft_spi *spi = context;
  os_result result = prepare_config(context, target, desired, actual);
  if (result.code != OS_OK)
    {
      return result;
    }

  bool pause = false;
  AcquireSRWLockExclusive(&spi->lock);
  if (target == 2u && desired->mode == OS_SPI_MODE_0 &&
      spi->pause_transaction_fault_once)
    {
      spi->pause_transaction_fault_once = 0u;
      pause = true;
    }

  ReleaseSRWLockExclusive(&spi->lock);
  if (pause)
    {
      SetEvent(spi->config_fault_entered);
      if (WaitForSingleObject(spi->config_fault_continue, 3000) !=
          WAIT_OBJECT_0)
        {
          abort();
        }
    }

  AcquireSRWLockExclusive(&spi->lock);
  if (target == 2u && desired->frequency_hz == 2000000u &&
      spi->fault_invalid_once)
    {
      spi->fault_invalid_once = 0u;
      spi->fault_invalid_rollback_once = 1u;
      actual->abi.abi_size = 0u;
      actual->frequency_hz = 0u;
    }
  else if (target == 2u && desired->frequency_hz == 1000000u &&
           spi->fault_invalid_rollback_once)
    {
      spi->fault_invalid_rollback_once = 0u;
      actual->abi.abi_size = 0u;
      actual->frequency_hz = 0u;
    }
  else if (target == 2u && desired->frequency_hz == 2000000u &&
      spi->fault_config_once)
    {
      spi->fault_config_once = 0u;
      spi->fault_rollback_once = 1u;
      actual->mode = OS_SPI_MODE_1;
      spi->control_quiesced = 0u;
    }
  else if (target == 2u && desired->frequency_hz == 1000000u &&
           spi->fault_rollback_once)
    {
      spi->fault_rollback_once = 0u;
      actual->mode = OS_SPI_MODE_1;
      spi->control_quiesced = 0u;
    }
  else if (target == 2u && desired->mode == OS_SPI_MODE_1 &&
           spi->fault_mode1_once)
    {
      spi->fault_mode1_once = 0u;
      actual->mode = OS_SPI_MODE_2;
      spi->control_quiesced = 1u;
    }
  else if (target == 2u && desired->mode == OS_SPI_MODE_0 &&
           spi->fault_transaction_once)
    {
      spi->fault_transaction_once = 0u;
      actual->mode = OS_SPI_MODE_1;
      spi->control_quiesced = 0u;
    }
  else
    {
      spi->control_quiesced = 1u;
    }

  spi->hardware_line = *actual;
  ReleaseSRWLockExclusive(&spi->lock);
  return RESULT(OS_OK);
}

void nspi_soft_spi_confirm_control_quiesced(struct nspi_soft_spi *spi)
{
  AcquireSRWLockExclusive(&spi->lock);
  spi->control_quiesced = 1u;
  ReleaseSRWLockExclusive(&spi->lock);
}

static os_result start(void *context, const os_spi_backend_plan *plan)
{
  struct nspi_soft_spi *spi = context;
  if (plan == NULL || plan->report_epoch == 0 ||
      (plan->config.mode != OS_SPI_MODE_0 &&
       plan->config.mode != OS_SPI_MODE_1 &&
       plan->config.mode != OS_SPI_MODE_3) ||
      plan->config.word_bits != 8u ||
      plan->expected_frequency_hz !=
          (plan->config.frequency_hz == 2000000u ? 1500000u : 1000000u) ||
      !((plan->config.frequency_hz == 1000000u &&
         plan->config.rate_goal_kind == OS_RATE_GOAL_EXACT) ||
        (plan->config.frequency_hz == 2000000u &&
         plan->config.rate_goal_kind == OS_RATE_GOAL_CEILING)) ||
      (plan->target == 2u && plan->chip_select_id != 11u) ||
      (plan->target == 3u && plan->chip_select_id != 12u))
    {
      return RESULT(OS_CONFIG_CONFLICT);
    }

  AcquireSRWLockExclusive(&spi->lock);
  if (spi->active)
    {
      ReleaseSRWLockExclusive(&spi->lock);
      return RESULT(OS_BUSY);
    }

  if (spi->hardware_line.mode != plan->config.mode ||
      spi->hardware_line.frequency_hz != plan->expected_frequency_hz ||
      spi->hardware_line.word_bits != plan->config.word_bits ||
      spi->hardware_line.bit_order != plan->config.bit_order)
    {
      spi->wrong_line_attempts++;
      ReleaseSRWLockExclusive(&spi->lock);
      return RESULT(OS_CONFIG_CONFLICT);
    }

  spi->active = 1u;
  spi->active_plan = *plan;
  spi->stop_requested = 0u;
  spi->cs_asserts++;
  spi->segment_count += plan->segment_count;
  spi->last_cs = plan->chip_select_id;
  spi->last_requested_frequency = plan->config.frequency_hz;
  spi->last_rate_goal = plan->config.rate_goal_kind;
  spi->last_hw_mode = spi->hardware_line.mode;
  spi->last_hw_frequency_hz = spi->hardware_line.frequency_hz;
  spi->last_epoch = plan->report_epoch;
  spi->engine_starts += os_typed_in_engine() ? 1u : 0u;
  uint32_t hold = spi->hold;
  ReleaseSRWLockExclusive(&spi->lock);
  return hold ? RESULT(OS_OK) : nspi_soft_spi_finish(spi);
}

os_result nspi_soft_spi_finish(struct nspi_soft_spi *spi)
{
  os_spi_backend_progress progress;
  os_spi_backend_plan plan;
  uint32_t stopped;
  uint32_t i;
  AcquireSRWLockExclusive(&spi->lock);
  if (!spi->active)
    {
      ReleaseSRWLockExclusive(&spi->lock);
      return RESULT(OS_NOT_FOUND);
    }

  plan = spi->active_plan;
  stopped = spi->stop_requested;
  if (!stopped)
    {
      for (i = 0; i < plan.segment_count; i++)
        {
          const os_spi_backend_segment *segment = &plan.segments[i];
          if (segment->execution != OS_SPI_EXEC_PIO)
            {
              ReleaseSRWLockExclusive(&spi->lock);
              return RESULT(OS_UNSUPPORTED);
            }

          if (segment->pio_rx != NULL)
            {
              if (segment->pio_tx != NULL)
                {
                  memcpy(segment->pio_rx, segment->pio_tx,
                         segment->word_count);
                }
              else
                {
                  memset(segment->pio_rx, 0xa5, segment->word_count);
                }
            }
        }
    }

  memset(&progress, 0, sizeof(progress));
  progress.abi.abi_size = sizeof(progress);
  progress.abi.abi_major = 1u;
  progress.marker = plan.marker;
  progress.status = RESULT(stopped ? OS_CANCELLED : OS_OK);
  progress.hardware_quiesced = 1u;
  progress.cs_released = 1u;
  progress.completed_segments = stopped ? 0u : plan.segment_count;
  progress.active_segment = stopped ? 0u : UINT32_MAX;
  spi->last_progress = progress;
  spi->active = 0u;
  spi->cs_releases++;
  ReleaseSRWLockExclusive(&spi->lock);
  return os_spi_backend_report_progress(spi->controller, &progress);
}

static os_result request_stop(void *context, os_request_id marker)
{
  struct nspi_soft_spi *spi = context;
  AcquireSRWLockExclusive(&spi->lock);
  if (spi->active && spi->active_plan.marker == marker)
    {
      spi->stop_requested = 1u;
    }

  ReleaseSRWLockExclusive(&spi->lock);
  return RESULT(OS_OK);
}

static os_result query_progress(void *context, os_request_id marker,
                                os_spi_backend_progress *out)
{
  struct nspi_soft_spi *spi = context;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockShared(&spi->lock);
  if (spi->active && spi->active_plan.marker == marker)
    {
      memset(out, 0, sizeof(*out));
      out->abi.abi_size = sizeof(*out);
      out->abi.abi_major = 1u;
      out->marker = marker;
      out->active_segment = 0u;
      out->status = RESULT(OS_OK);
    }
  else if (spi->last_progress.marker == marker)
    {
      *out = spi->last_progress;
    }
  else
    {
      ReleaseSRWLockShared(&spi->lock);
      return RESULT(OS_NOT_FOUND);
    }

  ReleaseSRWLockShared(&spi->lock);
  return RESULT(OS_OK);
}

static os_result shutdown(void *context)
{
  struct nspi_soft_spi *spi = context;
  AcquireSRWLockShared(&spi->lock);
  uint32_t active = spi->active || !spi->control_quiesced;
  ReleaseSRWLockShared(&spi->lock);
  if (!active)
    {
      AcquireSRWLockExclusive(&spi->lock);
      spi->shutdown_calls++;
      memset(&spi->hardware_line, 0, sizeof(spi->hardware_line));
      ReleaseSRWLockExclusive(&spi->lock);
    }

  return RESULT(active ? OS_BUSY : OS_OK);
}

const os_spi_backend_ops nspi_soft_spi_ops =
{
  .abi = { sizeof(os_spi_backend_ops), 1u, 0u },
  .describe = describe,
  .prepare_config = prepare_config,
  .configure = configure,
  .start = start,
  .request_stop = request_stop,
  .query_progress = query_progress,
  .shutdown = shutdown
};
