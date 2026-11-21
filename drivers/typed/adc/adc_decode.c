#include "adc_decode.h"

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static os_result adc_decode_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_ADC, 0, 0};
  return result;
}

static uint32_t adc_code(const uint8_t *bytes, uint32_t storage_bytes)
{
  uint32_t value = 0;
  memcpy(&value, bytes, storage_bytes);
  return value;
}

static bool adc_decode_value(uint32_t raw, uint32_t resolution_bits,
                              uint32_t signed_code, uint32_t encoding,
                              int32_t minimum, int32_t maximum,
                              int32_t *out)
{
  uint32_t mask = resolution_bits == 32 ? UINT32_MAX :
                  (UINT32_C(1) << resolution_bits) - 1;
  uint32_t code = raw & mask;
  int64_t value;

  if (signed_code == 0)
    {
      value = code;
    }
  else if (encoding == 1)
    {
      value = (code & (UINT32_C(1) << (resolution_bits - 1))) != 0 ?
              (int64_t)code - (INT64_C(1) << resolution_bits) : code;
    }
  else
    {
      value = (int64_t)code - (INT64_C(1) << (resolution_bits - 1));
    }

  if (value < INT32_MIN || value > INT32_MAX ||
      value < minimum || value > maximum)
    {
      return false;
    }

  *out = (int32_t)value;
  return true;
}

os_result os_typed_adc_decode_prefix(
    const uint8_t *canonical, uint32_t canonical_bytes,
    const os_adc_channel_info *channels, uint32_t channel_count,
    uint32_t storage_bytes, uint32_t signed_encoding,
    uint32_t frames, int32_t *codes, uint32_t capacity_codes,
    uint32_t *decoded_frames)
{
  uint64_t code_count = (uint64_t)frames * channel_count;
  uint64_t byte_count = code_count * storage_bytes;
  uint64_t frame_start;
  uint32_t frame;
  uint32_t channel;
  int32_t decoded;

  if (decoded_frames == NULL || channels == NULL ||
      (frames != 0 && (canonical == NULL || codes == NULL)) ||
      channel_count == 0 ||
      (storage_bytes != 1 && storage_bytes != 2 && storage_bytes != 4) ||
      signed_encoding > 2 || code_count > UINT32_MAX ||
      byte_count > canonical_bytes || code_count > capacity_codes)
    {
      return adc_decode_result(OS_INVALID_ARGUMENT);
    }

  *decoded_frames = 0;
  for (channel = 0; channel < channel_count; channel++)
    {
      if (channels[channel].abi.abi_size < sizeof(channels[channel]) ||
          channels[channel].abi.abi_major != 1 ||
          channels[channel].resolution_bits == 0 ||
          channels[channel].resolution_bits > storage_bytes * 8 ||
          channels[channel].signed_code > 1 ||
          channels[channel].signed_code != 0 && signed_encoding == 0 ||
          channels[channel].minimum_code > channels[channel].maximum_code)
        {
          return adc_decode_result(OS_INVALID_ARGUMENT);
        }
    }

  for (frame = 0; frame < frames; frame++)
    {
      frame_start = (uint64_t)frame * channel_count;
      /* Check every channel before writing any code in this frame. */
      for (channel = 0; channel < channel_count; channel++)
        {
          uint64_t index = frame_start + channel;
          uint32_t raw = adc_code(canonical + index * storage_bytes,
                                  storage_bytes);
          if (!adc_decode_value(raw, channels[channel].resolution_bits,
                                channels[channel].signed_code,
                                signed_encoding,
                                channels[channel].minimum_code,
                                channels[channel].maximum_code, &decoded))
            {
              os_result result = adc_decode_result(OS_IO_ERROR);
              if (*decoded_frames != 0)
                {
                  result.flags = OS_RESULT_PARTIAL;
                }

              return result;
            }
        }

      for (channel = 0; channel < channel_count; channel++)
        {
          uint64_t index = frame_start + channel;
          uint32_t raw = adc_code(canonical + index * storage_bytes,
                                  storage_bytes);
          adc_decode_value(raw, channels[channel].resolution_bits,
                           channels[channel].signed_code, signed_encoding,
                           channels[channel].minimum_code,
                           channels[channel].maximum_code, &decoded);
          codes[index] = decoded;
        }

      *decoded_frames = frame + 1;
    }

  return adc_decode_result(OS_OK);
}
