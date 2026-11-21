#ifndef __DRIVERS_TYPED_RTC_CALENDAR_H
#define __DRIVERS_TYPED_RTC_CALENDAR_H

#include <nuttx/typed/rtc.h>

os_result os_typed_rtc_validate_calendar(const os_calendar_time *time,
                                         uint16_t minimum_year,
                                         uint16_t maximum_year);
int os_typed_rtc_compare_calendar(const os_calendar_time *left,
                                   const os_calendar_time *right);

#endif
