#include "dac_pack.h"

#include <stdint.h>

static os_result dac_pack_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_DAC, 0, 0};
  return result;
}

os_result os_typed_dac_validate_format(const os_dac_native_format *format)
{
  uint32_t bits;

  if (format == NULL)
    {
      return dac_pack_result(OS_INVALID_ARGUMENT);
    }

  if (format->abi.abi_size < sizeof(*format) || format->abi.abi_major != 1)
    {
      return dac_pack_result(OS_VERSION_MISMATCH);
    }

  if (format->channel_count == 0 || format->code_bits == 0 ||
      format->code_bits > 31 ||
      (format->byte_order != 1 && format->byte_order != 2) ||
      format->required_alignment_bytes == 0 ||
      (format->required_alignment_bytes &
       (format->required_alignment_bytes - 1)) != 0)
    {
      return dac_pack_result(OS_INVALID_ARGUMENT);
    }

  bits = format->code_bits;
  if (format->layout == 1 && format->storage_bytes == 2 &&
      bits <= 16 && format->code0_lsb <= 16 - bits &&
      format->code1_lsb == 0 && format->channel_stride_bytes == 2 &&
      (uint64_t)format->channel_count * 2 == format->frame_stride_bytes)
    {
      return dac_pack_result(OS_OK);
    }

  if (format->layout == 2 && format->storage_bytes == 4 &&
      format->code0_lsb <= 32 - bits &&
      format->code1_lsb == 0 && format->channel_stride_bytes == 4 &&
      (uint64_t)format->channel_count * 4 == format->frame_stride_bytes)
    {
      return dac_pack_result(OS_OK);
    }

  if (format->layout == 3 && format->storage_bytes == 4 &&
      format->channel_count == 2 && bits <= 16 &&
      format->frame_stride_bytes == 4 &&
      format->channel_stride_bytes == 0 &&
      format->code0_lsb <= 32 - bits &&
      format->code1_lsb <= 32 - bits &&
      (format->code0_lsb + bits <= format->code1_lsb ||
       format->code1_lsb + bits <= format->code0_lsb))
    {
      return dac_pack_result(OS_OK);
    }

  return dac_pack_result(OS_UNSUPPORTED);
}

static void dac_write_word(uint8_t *out, uint32_t word, uint32_t bytes,
                            uint32_t byte_order)
{
  uint32_t index;
  for (index = 0; index < bytes; index++)
    {
      uint32_t shift = byte_order == 1 ? index * 8 :
                       (bytes - index - 1) * 8;
      out[index] = (uint8_t)(word >> shift);
    }
}

os_result os_typed_dac_pack(const os_dac_native_format *format,
                            const uint32_t *codes, uint32_t frames,
                            uint8_t *native_bytes, uint32_t capacity_bytes,
                            uint32_t *written_bytes)
{
  os_result result = os_typed_dac_validate_format(format);
  uint64_t count;
  uint64_t byte_count;
  uint32_t mask;
  uint32_t frame;
  uint32_t channel;

  if (result.code != OS_OK)
    {
      return result;
    }

  count = (uint64_t)frames * format->channel_count;
  byte_count = (uint64_t)frames * format->frame_stride_bytes;
  if (frames == 0 || codes == NULL || native_bytes == NULL ||
      written_bytes == NULL || count > UINT32_MAX ||
      byte_count > capacity_bytes || byte_count > UINT32_MAX ||
      (uintptr_t)native_bytes % format->required_alignment_bytes != 0)
    {
      return dac_pack_result(OS_INVALID_ARGUMENT);
    }

  mask = (UINT32_C(1) << format->code_bits) - 1;
  for (uint64_t index = 0; index < count; index++)
    {
      if ((codes[index] & ~mask) != 0)
        {
          return dac_pack_result(OS_INVALID_ARGUMENT);
        }
    }

  for (frame = 0; frame < frames; frame++)
    {
      uint8_t *frame_out = native_bytes +
                           (uint64_t)frame * format->frame_stride_bytes;
      if (format->layout == 3)
        {
          uint32_t word =
              (codes[(uint64_t)frame * 2] << format->code0_lsb) |
              (codes[(uint64_t)frame * 2 + 1] << format->code1_lsb);
          dac_write_word(frame_out, word, 4, format->byte_order);
        }
      else
        {
          for (channel = 0; channel < format->channel_count; channel++)
            {
              uint32_t word = codes[(uint64_t)frame *
                                    format->channel_count + channel] <<
                                    format->code0_lsb;
              dac_write_word(frame_out +
                             (uint64_t)channel * format->storage_bytes,
                             word, format->storage_bytes,
                             format->byte_order);
            }
        }
    }

  *written_bytes = (uint32_t)byte_count;
  return dac_pack_result(OS_OK);
}
