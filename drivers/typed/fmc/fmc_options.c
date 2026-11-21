#include "fmc_internal.h"

#include <stdint.h>
#include <stdbool.h>

static os_result fmc_options_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_MEMORY, 0, 0};
  return result;
}

static bool fmc_span_valid(os_fmc_option_span span, uint32_t stride,
                            uint32_t alignment,
                            uint32_t bytes)
{
  return (span.count == 0 && span.offset == 0) ||
         (span.count != 0 && span.offset >= sizeof(os_fmc_options) &&
          span.offset % alignment == 0 && span.offset <= bytes &&
          span.count <= (bytes - span.offset) / stride);
}

static bool fmc_spans_overlap(os_fmc_option_span a, uint32_t a_stride,
                               os_fmc_option_span b, uint32_t b_stride)
{
  uint32_t a_end;
  uint32_t b_end;

  if (a.count == 0 || b.count == 0)
    {
      return false;
    }

  a_end = a.offset + a.count * a_stride;
  b_end = b.offset + b.count * b_stride;
  return a.offset < b_end && b.offset < a_end;
}

os_result os_fmc_validate_options(const os_fmc_options *options,
                                  uint32_t available_bytes)
{
  os_fmc_option_span spans[5];
  uint32_t strides[5];
  uint32_t alignments[5];
  const uint8_t *bytes;
  const os_fmc_target_desc *targets;
  const os_fmc_init_sequence *sequences;
  uint32_t i;
  uint32_t j;

  if (options == NULL || available_bytes < sizeof(*options) ||
      ((uintptr_t)options % 8) != 0)
    {
      return fmc_options_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_major != 1 ||
      options->abi.abi_size != sizeof(*options) ||
      options->total_bytes < sizeof(*options) ||
      options->total_bytes > available_bytes ||
      options->binding_version == 0)
    {
      return fmc_options_result(OS_VERSION_MISMATCH);
    }

  spans[0] = options->targets;
  spans[1] = options->sdram_timings;
  spans[2] = options->async_timings;
  spans[3] = options->sequences;
  spans[4] = options->commands;
  strides[0] = sizeof(os_fmc_target_desc);
  strides[1] = sizeof(os_sdram_timing);
  strides[2] = sizeof(os_fmc_async_timing);
  strides[3] = sizeof(os_fmc_init_sequence);
  strides[4] = sizeof(os_fmc_init_command);
  alignments[0] = _Alignof(os_fmc_target_desc);
  alignments[1] = _Alignof(os_sdram_timing);
  alignments[2] = _Alignof(os_fmc_async_timing);
  alignments[3] = _Alignof(os_fmc_init_sequence);
  alignments[4] = _Alignof(os_fmc_init_command);

  for (i = 0; i < 5; i++)
    {
      if (!fmc_span_valid(spans[i], strides[i], alignments[i],
                          options->total_bytes))
        {
          return fmc_options_result(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < i; j++)
        {
          if (fmc_spans_overlap(spans[i], strides[i], spans[j], strides[j]))
            {
              return fmc_options_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  bytes = (const uint8_t *)options;
  targets = (const os_fmc_target_desc *)(bytes + options->targets.offset);
  sequences = (const os_fmc_init_sequence *)(bytes + options->sequences.offset);
  for (i = 0; i < options->sequences.count; i++)
    {
      if (sequences[i].first_command > options->commands.count ||
          sequences[i].command_count >
          options->commands.count - sequences[i].first_command)
        {
          return fmc_options_result(OS_CONFIG_CONFLICT);
        }
    }

  for (i = 0; i < options->targets.count; i++)
    {
      const os_fmc_target_desc *target = &targets[i];
      uint32_t timing_count = target->kind == OS_FMC_SDRAM ?
                              options->sdram_timings.count :
                              options->async_timings.count;

      if (os_fmc_validate_geometry(target).code != OS_OK ||
          target->timing_index >= timing_count ||
          target->initialization_sequence_index >= options->sequences.count)
        {
          return fmc_options_result(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < i; j++)
        {
          if (target->controller_device_id == targets[j].controller_device_id &&
              (target->bank_id == targets[j].bank_id ||
               target->target_device_id == targets[j].target_device_id))
            {
              return fmc_options_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  return fmc_options_result(OS_OK);
}
