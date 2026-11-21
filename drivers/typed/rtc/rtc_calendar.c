#include "rtc_calendar.h"

#include <stdint.h>

static uint32_t rtc_days_in_month(uint16_t year, uint8_t month)
{
  static const uint8_t days[12] =
    {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  uint32_t count = days[month - 1];

  if (month == 2 && year % 4 == 0 &&
      (year % 100 != 0 || year % 400 == 0))
    {
      count++;
    }

  return count;
}

os_result os_typed_rtc_validate_calendar(const os_calendar_time *time,
                                         uint16_t minimum_year,
                                         uint16_t maximum_year)
{
  os_result result = {OS_OK, OS_DOMAIN_RTC, 0, 0};

  if (time == NULL || minimum_year > maximum_year)
    {
      result.code = OS_INVALID_ARGUMENT;
      return result;
    }

  if (time->abi.abi_size < sizeof(*time) || time->abi.abi_major != 1)
    {
      result.code = OS_VERSION_MISMATCH;
      return result;
    }

  if (time->valid != 1 || time->reserved != 0 ||
      time->year < minimum_year || time->year > maximum_year ||
      time->month < 1 || time->month > 12 ||
      time->day < 1 || time->day > rtc_days_in_month(time->year,
                                                     time->month) ||
      time->hour > 23 || time->minute > 59 || time->second > 59 ||
      time->nanosecond >= 1000000000u)
    {
      result.code = OS_INVALID_ARGUMENT;
    }

  return result;
}

int os_typed_rtc_compare_calendar(const os_calendar_time *left,
                                   const os_calendar_time *right)
{
#define RTC_CMP(member) \
  do \
    { \
      if (left->member < right->member) return -1; \
      if (left->member > right->member) return 1; \
    } \
  while (0)

  RTC_CMP(year);
  RTC_CMP(month);
  RTC_CMP(day);
  RTC_CMP(hour);
  RTC_CMP(minute);
  RTC_CMP(second);
  RTC_CMP(nanosecond);
#undef RTC_CMP
  return 0;
}
