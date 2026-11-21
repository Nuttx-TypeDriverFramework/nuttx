#include "fmc_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#define FMC_NS_PER_SECOND UINT64_C(1000000000)

static os_result fmc_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_MEMORY, 0, 0};
  return result;
}

/* Split the product before multiplying so a valid long interval does not
 * overflow just because ns * Hz is wider than uint64_t. */
static os_result fmc_periods(uint64_t ns, uint64_t hz, bool round_up,
                             uint64_t *out)
{
  uint64_t whole;
  uint64_t remainder;
  uint64_t tail;
  uint64_t hz_whole;
  uint64_t hz_remainder;

  if (out == NULL || hz == 0)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  whole = ns / FMC_NS_PER_SECOND;
  remainder = ns % FMC_NS_PER_SECOND;
  hz_whole = hz / FMC_NS_PER_SECOND;
  hz_remainder = hz % FMC_NS_PER_SECOND;
  if (whole > UINT64_MAX / hz ||
      (hz_whole != 0 && remainder > UINT64_MAX / hz_whole))
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  whole *= hz;
  tail = remainder * hz_whole;
  if (whole > UINT64_MAX - tail)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  whole += tail;
  tail = remainder * hz_remainder;
  if (round_up)
    {
      tail = tail / FMC_NS_PER_SECOND +
             ((tail % FMC_NS_PER_SECOND) != 0);
    }
  else
    {
      tail /= FMC_NS_PER_SECOND;
    }

  if (whole > UINT64_MAX - tail)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  *out = whole + tail;
  return fmc_result(OS_OK);
}

os_result os_fmc_wait_cycles(uint64_t ns, uint32_t minimum,
                             uint64_t clock_hz, uint32_t maximum,
                             uint32_t *out)
{
  uint64_t cycles;
  os_result status;

  if (out == NULL || maximum == 0)
    {
      return fmc_result(OS_INVALID_ARGUMENT);
    }

  status = fmc_periods(ns, clock_hz, true, &cycles);
  if (status.code != OS_OK)
    {
      return status;
    }

  if (cycles < minimum)
    {
      cycles = minimum;
    }

  if (cycles == 0 || cycles > maximum)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  *out = (uint32_t)cycles;
  return fmc_result(OS_OK);
}

os_result os_fmc_refresh_cycles(uint64_t maximum_interval_ns,
                                uint64_t clock_hz, uint32_t fixed_latency,
                                uint32_t safety, uint32_t minimum,
                                uint32_t maximum, uint32_t *out)
{
  uint64_t cycles;
  os_result status;

  if (out == NULL || maximum == 0 || minimum == 0 ||
      maximum < minimum)
    {
      return fmc_result(OS_INVALID_ARGUMENT);
    }

  status = fmc_periods(maximum_interval_ns, clock_hz, false, &cycles);
  if (status.code != OS_OK)
    {
      return status;
    }

  if (cycles <= (uint64_t)fixed_latency + safety)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  cycles -= (uint64_t)fixed_latency + safety;
  if (cycles < minimum)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  if (cycles > maximum)
    {
      cycles = maximum;
    }

  *out = (uint32_t)cycles;
  return fmc_result(OS_OK);
}

os_result os_fmc_validate_geometry(const os_fmc_target_desc *target)
{
  const os_memory_geometry *geometry;
  uint64_t bytes;
  uint64_t factors[3];
  unsigned int i;

  if (target == NULL || target->controller_device_id == 0 ||
      target->target_device_id == 0)
    {
      return fmc_result(OS_INVALID_ARGUMENT);
    }

  geometry = &target->geometry;
  if (target->kind == OS_FMC_LCD)
    {
      return geometry->capacity_bytes == 0 && target->backing_id == 0 ?
             fmc_result(OS_OK) : fmc_result(OS_CONFIG_CONFLICT);
    }

  if (geometry->capacity_bytes == 0 ||
      geometry->mapped_base > UINT64_MAX - geometry->capacity_bytes)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  if (target->kind != OS_FMC_SDRAM)
    {
      if (target->kind == OS_FMC_SRAM)
        {
          return target->backing_id != 0 ? fmc_result(OS_OK) :
                 fmc_result(OS_CONFIG_CONFLICT);
        }

      return (target->kind == OS_FMC_NOR || target->kind == OS_FMC_NAND) &&
             target->backing_id == 0 ? fmc_result(OS_OK) :
             fmc_result(OS_CONFIG_CONFLICT);
    }

  if (target->backing_id == 0 || geometry->row_bits == 0 ||
      geometry->column_bits == 0 || geometry->row_bits >= 64 ||
      geometry->column_bits >= 64 ||
      geometry->row_bits + geometry->column_bits >= 64 ||
      geometry->data_width_bits == 0 ||
      geometry->data_width_bits % 8 != 0 ||
      geometry->internal_bank_count == 0 || geometry->rank_count == 0)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  bytes = UINT64_C(1) << (geometry->row_bits + geometry->column_bits);
  factors[0] = geometry->internal_bank_count;
  factors[1] = geometry->data_width_bits / 8;
  factors[2] = geometry->rank_count;
  for (i = 0; i < 3; i++)
    {
      if (bytes > UINT64_MAX / factors[i])
        {
          return fmc_result(OS_CONFIG_CONFLICT);
        }

      bytes *= factors[i];
    }

  return bytes == geometry->capacity_bytes ? fmc_result(OS_OK) :
         fmc_result(OS_CONFIG_CONFLICT);
}

os_result os_fmc_validate_caps(const os_fmc_caps *caps)
{
  const uint32_t kinds = OS_FMC_KIND_MASK_SDRAM |
                         OS_FMC_KIND_MASK_SRAM |
                         OS_FMC_KIND_MASK_NOR |
                         OS_FMC_KIND_MASK_NAND |
                         OS_FMC_KIND_MASK_LCD;
  const uint32_t widths = OS_FMC_WIDTH_8 |
                          OS_FMC_WIDTH_16 |
                          OS_FMC_WIDTH_32;
  const uint32_t shared = OS_FMC_SHARED_TRCD |
                          OS_FMC_SHARED_TRP |
                          OS_FMC_SHARED_TRAS |
                          OS_FMC_SHARED_TRC |
                          OS_FMC_SHARED_TXSR |
                          OS_FMC_SHARED_TMRD |
                          OS_FMC_SHARED_TWR |
                          OS_FMC_SHARED_REFRESH |
                          OS_FMC_SHARED_ADDRESS_SETUP |
                          OS_FMC_SHARED_ADDRESS_HOLD |
                          OS_FMC_SHARED_DATA_SETUP |
                          OS_FMC_SHARED_BUS_TURNAROUND |
                          OS_FMC_SHARED_ACCESS |
                          OS_FMC_SHARED_RECOVERY;

  if (caps == NULL)
    {
      return fmc_result(OS_INVALID_ARGUMENT);
    }

  if (caps->abi.abi_size < sizeof(*caps) || caps->abi.abi_major != 1)
    {
      return fmc_result(OS_VERSION_MISMATCH);
    }

  if (caps->maximum_banks == 0 ||
      caps->timing_cycle_max == 0 ||
      caps->supported_kind_mask == 0 ||
      ((caps->supported_kind_mask &
        (OS_FMC_KIND_MASK_SDRAM | OS_FMC_KIND_MASK_SRAM |
         OS_FMC_KIND_MASK_NOR | OS_FMC_KIND_MASK_NAND)) != 0 &&
       caps->data_width_mask == 0) ||
      (caps->supported_kind_mask & ~kinds) != 0 ||
      (caps->data_width_mask & ~widths) != 0 ||
      (caps->shared_timing_mask & ~shared) != 0 ||
      caps->supports_runtime_retention > 1)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  if ((caps->supported_kind_mask & OS_FMC_KIND_MASK_SDRAM) != 0)
    {
      if (caps->refresh_counter_min_cycles == 0 ||
          caps->refresh_counter_min_cycles >
              caps->refresh_counter_max_cycles)
        {
          return fmc_result(OS_CONFIG_CONFLICT);
        }
    }
  else if (caps->refresh_counter_min_cycles != 0 ||
           caps->refresh_counter_max_cycles != 0 ||
           caps->refresh_fixed_latency_cycles != 0 ||
           (caps->shared_timing_mask & OS_FMC_SHARED_REFRESH) != 0)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  return fmc_result(OS_OK);
}

static uint32_t kind_mask(uint32_t kind)
{
  switch (kind)
    {
      case OS_FMC_SDRAM: return OS_FMC_KIND_MASK_SDRAM;
      case OS_FMC_SRAM: return OS_FMC_KIND_MASK_SRAM;
      case OS_FMC_NOR: return OS_FMC_KIND_MASK_NOR;
      case OS_FMC_NAND: return OS_FMC_KIND_MASK_NAND;
      case OS_FMC_LCD: return OS_FMC_KIND_MASK_LCD;
      default: return 0;
    }
}

static uint32_t width_mask(uint32_t bits)
{
  switch (bits)
    {
      case 8: return OS_FMC_WIDTH_8;
      case 16: return OS_FMC_WIDTH_16;
      case 32: return OS_FMC_WIDTH_32;
      default: return 0;
    }
}

#define FMC_WAIT(field, ns, minimum) do { \
  status = os_fmc_wait_cycles((ns), (minimum), clock_hz, \
                              caps->timing_cycle_max, &out->field); \
  if (status.code != OS_OK) return status; \
} while (0)

os_result os_fmc_solve_plan(const os_fmc_target_desc *target,
                            const os_sdram_timing *sdram,
                            const os_fmc_async_timing *async_timing,
                            uint64_t clock_hz, const os_fmc_caps *caps,
                            os_fmc_register_plan *out)
{
  os_result status;

  if (target == NULL || caps == NULL || out == NULL || clock_hz == 0)
    {
      return fmc_result(OS_INVALID_ARGUMENT);
    }

  status = os_fmc_validate_geometry(target);
  if (status.code != OS_OK)
    {
      return status;
    }

  status = os_fmc_validate_caps(caps);
  if (status.code != OS_OK)
    {
      return status;
    }

  if (kind_mask(target->kind) == 0 ||
      (caps->supported_kind_mask & kind_mask(target->kind)) == 0 ||
      (target->kind != OS_FMC_LCD &&
       width_mask(target->geometry.data_width_bits) == 0) ||
      (target->geometry.data_width_bits != 0 &&
       (caps->data_width_mask &
        width_mask(target->geometry.data_width_bits)) == 0))
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  memset(out, 0, sizeof(*out));
  out->controller_device_id = target->controller_device_id;
  out->target_device_id = target->target_device_id;
  out->backing_id = target->backing_id;
  out->bank_id = target->bank_id;
  out->target_kind = target->kind;
  out->geometry = target->geometry;
  out->actual_clock_hz = clock_hz;
  out->cas_latency_cycles = target->cas_latency_cycles;
  out->burst_length = target->burst_length;
  out->burst_type = target->burst_type;
  out->write_burst_mode = target->write_burst_mode;
  out->read_pipe_cycles = target->read_pipe_cycles;
  out->read_burst_enabled = target->read_burst_enabled;
  out->sdram_mode_register = target->sdram_mode_register;
  out->ecc_mode = target->ecc_mode;
  out->nand_page_bytes = target->nand_page_bytes;
  out->nand_spare_bytes = target->nand_spare_bytes;
  out->nand_pages_per_block = target->nand_pages_per_block;
  out->lcd_command_offset = target->lcd_command_offset;
  out->lcd_data_offset = target->lcd_data_offset;

  if (target->kind == OS_FMC_SDRAM)
    {
      if (sdram == NULL || target->refresh_row_count == 0)
        {
          return fmc_result(OS_CONFIG_CONFLICT);
        }

      FMC_WAIT(trcd, sdram->trcd_ns, sdram->minimum_trcd_cycles);
      FMC_WAIT(trp, sdram->trp_ns, sdram->minimum_trp_cycles);
      FMC_WAIT(tras, sdram->tras_ns, sdram->minimum_tras_cycles);
      FMC_WAIT(trc, sdram->trc_ns, sdram->minimum_trc_cycles);
      FMC_WAIT(txsr, sdram->txsr_ns, sdram->minimum_txsr_cycles);
      FMC_WAIT(tmrd, sdram->tmrd_ns, sdram->minimum_tmrd_cycles);
      FMC_WAIT(twr, sdram->twr_ns, sdram->minimum_twr_cycles);
      return os_fmc_refresh_cycles(sdram->refresh_max_interval_ns,
                                   clock_hz,
                                   caps->refresh_fixed_latency_cycles,
                                   sdram->refresh_safety_cycles,
                                   caps->refresh_counter_min_cycles,
                                   caps->refresh_counter_max_cycles,
                                   &out->refresh_cycles);
    }

  if (async_timing == NULL)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  FMC_WAIT(address_setup, async_timing->address_setup_ns, 1);
  FMC_WAIT(address_hold, async_timing->address_hold_ns, 1);
  FMC_WAIT(data_setup, async_timing->data_setup_ns, 1);
  FMC_WAIT(bus_turnaround, async_timing->bus_turnaround_ns, 1);
  FMC_WAIT(access, async_timing->access_ns, 1);
  FMC_WAIT(recovery, async_timing->recovery_ns, 1);
  out->wait_signal_mode = async_timing->wait_signal_mode;
  out->synchronous_mode = async_timing->synchronous_mode;
  return fmc_result(OS_OK);
}

static void merge_max(os_fmc_register_plan *plans, uint32_t count,
                      size_t offset, bool sdram)
{
  uint32_t value = 0;
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      uint32_t field;
      if ((plans[i].target_kind == OS_FMC_SDRAM) != sdram)
        {
          continue;
        }

      field = *(uint32_t *)((uint8_t *)&plans[i] + offset);
      if (field > value)
        {
          value = field;
        }
    }

  for (i = 0; i < count; i++)
    {
      if ((plans[i].target_kind == OS_FMC_SDRAM) == sdram)
        {
          *(uint32_t *)((uint8_t *)&plans[i] + offset) = value;
        }
    }
}

os_result os_fmc_merge_shared_plans(const os_fmc_caps *caps,
                                    os_fmc_register_plan *plans,
                                    uint32_t count)
{
  uint32_t i;
  uint32_t j;
  uint32_t refresh = UINT32_MAX;
  os_result result = os_fmc_validate_caps(caps);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (plans == NULL || count == 0 || count > caps->maximum_banks)
    {
      return fmc_result(OS_CONFIG_CONFLICT);
    }

  for (i = 0; i < count; i++)
    {
      if (plans[i].controller_device_id == 0 ||
          plans[i].target_device_id == 0 ||
          plans[i].actual_clock_hz == 0 ||
          kind_mask(plans[i].target_kind) == 0 ||
          (caps->supported_kind_mask &
           kind_mask(plans[i].target_kind)) == 0 ||
          (plans[i].target_kind != OS_FMC_SDRAM &&
           plans[i].refresh_cycles != 0) ||
          (plans[i].target_kind == OS_FMC_SDRAM &&
           (plans[i].refresh_cycles <
                caps->refresh_counter_min_cycles ||
            plans[i].refresh_cycles >
                caps->refresh_counter_max_cycles)))
        {
          return fmc_result(OS_CONFIG_CONFLICT);
        }

      if (plans[i].target_kind == OS_FMC_SDRAM &&
          plans[i].refresh_cycles < refresh)
        {
          refresh = plans[i].refresh_cycles;
        }

      for (j = 0; j < i; j++)
        {
          if (plans[i].controller_device_id !=
                  plans[j].controller_device_id ||
              plans[i].bank_id == plans[j].bank_id ||
              plans[i].target_device_id ==
                  plans[j].target_device_id ||
              (plans[i].backing_id != 0 &&
               plans[i].backing_id == plans[j].backing_id) ||
              (caps->shared_timing_mask != 0 &&
               plans[i].actual_clock_hz != plans[j].actual_clock_hz))
            {
              return fmc_result(OS_CONFIG_CONFLICT);
            }
        }
    }

#define MERGE(bit, field, is_sdram) \
  do { if ((caps->shared_timing_mask & (bit)) != 0) \
         merge_max(plans, count, offsetof(os_fmc_register_plan, field), \
                   is_sdram); } while (0)
  MERGE(OS_FMC_SHARED_TRCD, trcd, true);
  MERGE(OS_FMC_SHARED_TRP, trp, true);
  MERGE(OS_FMC_SHARED_TRAS, tras, true);
  MERGE(OS_FMC_SHARED_TRC, trc, true);
  MERGE(OS_FMC_SHARED_TXSR, txsr, true);
  MERGE(OS_FMC_SHARED_TMRD, tmrd, true);
  MERGE(OS_FMC_SHARED_TWR, twr, true);
  MERGE(OS_FMC_SHARED_ADDRESS_SETUP, address_setup, false);
  MERGE(OS_FMC_SHARED_ADDRESS_HOLD, address_hold, false);
  MERGE(OS_FMC_SHARED_DATA_SETUP, data_setup, false);
  MERGE(OS_FMC_SHARED_BUS_TURNAROUND, bus_turnaround, false);
  MERGE(OS_FMC_SHARED_ACCESS, access, false);
  MERGE(OS_FMC_SHARED_RECOVERY, recovery, false);
#undef MERGE

  if ((caps->shared_timing_mask & OS_FMC_SHARED_REFRESH) != 0 &&
      refresh != UINT32_MAX)
    {
      for (i = 0; i < count; i++)
        {
          if (plans[i].target_kind == OS_FMC_SDRAM)
            {
              plans[i].refresh_cycles = refresh;
            }
        }
    }

  return fmc_result(OS_OK);
}
