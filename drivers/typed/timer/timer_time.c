#include "timer_time.h"

#include <stdbool.h>
#include <stdint.h>

static os_result timer_time_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_TIMER, 0, 0};
  return result;
}

/* Compute remainder*1e9/divisor without a 128-bit temporary on 32-bit MCUs. */
static uint32_t timer_fraction_ns(uint64_t remainder, uint64_t divisor)
{
  uint64_t residue = 0;
  uint32_t quotient = 0;
  uint32_t bit;

  for (bit = 1u << 29; bit != 0; bit >>= 1)
    {
      uint32_t carry = 0;

      if (residue >= divisor - residue)
        {
          residue -= divisor - residue;
          carry = 1;
        }
      else
        {
          residue += residue;
        }

      quotient = quotient * 2 + carry;
      if ((1000000000u & bit) != 0)
        {
          if (residue >= divisor - remainder)
            {
              residue -= divisor - remainder;
              quotient++;
            }
          else
            {
              residue += remainder;
            }
        }
    }

  if (residue >= (divisor >> 1) + (divisor & 1))
    {
      quotient++;
    }

  return quotient;
}

os_result os_typed_timer_time_from_ticks(
    const os_timer_counter_sample *anchor, uint64_t event_ticks,
    uint64_t event_epoch, uint64_t *out_monotonic_ns)
{
  uint64_t delta;
  uint64_t whole_seconds;
  uint64_t offset;
  uint64_t value;
  uint32_t fraction;
  bool before;

  if (anchor == NULL || out_monotonic_ns == NULL ||
      anchor->tick_hz == 0)
    {
      return timer_time_result(OS_INVALID_ARGUMENT);
    }

  if (anchor->abi.abi_size < sizeof(*anchor) ||
      anchor->abi.abi_major != 1)
    {
      return timer_time_result(OS_VERSION_MISMATCH);
    }

  if (event_epoch != anchor->clock_epoch)
    {
      return timer_time_result(OS_UNAVAILABLE);
    }

  before = event_ticks < anchor->extended_ticks;
  delta = before ? anchor->extended_ticks - event_ticks :
          event_ticks - anchor->extended_ticks;
  whole_seconds = delta / anchor->tick_hz;
  if (whole_seconds > UINT64_MAX / 1000000000ull)
    {
      return timer_time_result(OS_INVALID_ARGUMENT);
    }

  offset = whole_seconds * 1000000000ull;
  fraction = timer_fraction_ns(delta % anchor->tick_hz,
                               anchor->tick_hz);
  if (offset > UINT64_MAX - fraction)
    {
      return timer_time_result(OS_INVALID_ARGUMENT);
    }

  offset += fraction;
  if (before)
    {
      if (offset > anchor->monotonic_ns)
        {
          return timer_time_result(OS_INVALID_ARGUMENT);
        }

      value = anchor->monotonic_ns - offset;
    }
  else
    {
      if (offset > UINT64_MAX - anchor->monotonic_ns)
        {
          return timer_time_result(OS_INVALID_ARGUMENT);
        }

      value = anchor->monotonic_ns + offset;
    }

  *out_monotonic_ns = value;
  return timer_time_result(OS_OK);
}
