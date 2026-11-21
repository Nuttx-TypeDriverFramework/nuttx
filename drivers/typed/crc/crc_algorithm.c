#include "crc_algorithm.h"

#include <stdint.h>

static uint64_t crc_mask(uint32_t width)
{
  return width == 64 ? UINT64_MAX : (UINT64_C(1) << width) - 1;
}

static uint8_t crc_reverse_byte(uint8_t value)
{
  uint8_t reversed = 0;
  uint32_t bit;

  for (bit = 0; bit < 8; bit++)
    {
      reversed = (uint8_t)((reversed << 1) | (value & 1));
      value >>= 1;
    }

  return reversed;
}

static uint64_t crc_reverse_width(uint64_t value, uint32_t width)
{
  uint64_t reversed = 0;
  uint32_t bit;

  for (bit = 0; bit < width; bit++)
    {
      reversed = (reversed << 1) | (value & 1);
      value >>= 1;
    }

  return reversed;
}

os_result os_typed_crc_validate_profile(const os_crc_profile *profile)
{
  os_result result = {OS_OK, OS_DOMAIN_CRC, 0, 0};
  uint64_t mask;

  if (profile == NULL)
    {
      result.code = OS_INVALID_ARGUMENT;
      return result;
    }

  if (profile->abi.abi_size < sizeof(*profile) ||
      profile->abi.abi_major != 1)
    {
      result.code = OS_VERSION_MISMATCH;
      return result;
    }

  if (profile->width == 0 || profile->width > 64 ||
      profile->reflect_input > 1 || profile->reflect_output > 1 ||
      profile->reserved != 0)
    {
      result.code = OS_INVALID_ARGUMENT;
      return result;
    }

  mask = crc_mask(profile->width);
  if (profile->polynomial == 0 || (profile->polynomial & ~mask) != 0 ||
      (profile->initial & ~mask) != 0 ||
      (profile->xor_output & ~mask) != 0)
    {
      result.code = OS_INVALID_ARGUMENT;
    }

  return result;
}

uint64_t os_typed_crc_update_normal(const os_crc_profile *profile,
                                     uint64_t state, const uint8_t *bytes,
                                     uint32_t length)
{
  uint64_t mask = crc_mask(profile->width);
  uint32_t index;
  uint32_t bit;
  uint8_t value;
  uint64_t mix;

  for (index = 0; index < length; index++)
    {
      value = profile->reflect_input ? crc_reverse_byte(bytes[index]) :
              bytes[index];
      for (bit = 0; bit < 8; bit++)
        {
          mix = ((state >> (profile->width - 1)) ^
                 (value >> (7 - bit))) & 1;
          state = (state << 1) & mask;
          if (mix != 0)
            {
              state ^= profile->polynomial;
            }
        }
    }

  return state;
}

uint64_t os_typed_crc_finish_normal(const os_crc_profile *profile,
                                     uint64_t state)
{
  uint64_t mask = crc_mask(profile->width);
  uint64_t output = profile->reflect_output ?
                    crc_reverse_width(state, profile->width) : state;
  return (output ^ profile->xor_output) & mask;
}
