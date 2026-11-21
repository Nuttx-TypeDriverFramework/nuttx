/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_RTC_H
#define __INCLUDE_NUTTX_TYPED_RTC_H

typedef struct os_calendar_time os_calendar_time;
typedef struct os_rtc_alarm os_rtc_alarm;
typedef struct os_rtc_alarm_result os_rtc_alarm_result;
typedef struct os_rtc_capabilities os_rtc_capabilities;
typedef struct os_rtc_session os_rtc_session;

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#define OS_TYPED_HEADER_ASSERT(e, m) static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) alignas(n)
#else
#define OS_TYPED_HEADER_ASSERT(e, m) _Static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) _Alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) _Alignas(n)
#endif

typedef struct os_calendar_time { os_abi_header abi; uint16_t year;  uint8_t month;  uint8_t day;  uint8_t hour;  uint8_t minute;  uint8_t second;  uint8_t reserved; uint32_t nanosecond;  uint32_t valid;  } os_calendar_time;
typedef struct os_rtc_alarm { os_abi_header abi; os_calendar_time when; uint32_t time_basis;  uint32_t wake;  } os_rtc_alarm;
typedef struct os_rtc_alarm_result { os_completion_header completion; os_calendar_time scheduled; os_calendar_time observed; uint64_t observed_monotonic_ns; uint32_t reason;  uint32_t reserved; } os_rtc_alarm_result;
typedef struct os_rtc_capabilities { os_abi_header abi; uint16_t minimum_year; uint16_t maximum_year; uint32_t alarm_count; uint64_t resolution_ns; int32_t minimum_correction_ppb; int32_t maximum_correction_ppb; uint32_t retained_on_reset; uint32_t retained_without_main_power; } os_rtc_capabilities;
typedef void (*os_rtc_completion)(void *, os_request_id, const os_rtc_alarm_result *);
typedef struct os_rtc_session os_rtc_session;

os_result os_rtc_close(os_rtc_session *, os_deadline);
os_result os_rtc_get_alarm_result(os_request *, os_rtc_alarm_result *out);
os_result os_rtc_get_capabilities(os_rtc_session *, os_rtc_capabilities *out);
os_result os_rtc_get_time(os_rtc_session *, os_calendar_time *out);
os_result os_rtc_open(const char *, uint32_t open_flags, os_rtc_session **out);
os_result os_rtc_release(os_rtc_session *);
os_result os_rtc_set_alarm(os_rtc_session *, const os_rtc_alarm *, os_rtc_completion, void *, os_request **out);
os_result os_rtc_set_correction(os_rtc_session *, int32_t correction_ppb);
os_result os_rtc_set_time(os_rtc_session *, const os_calendar_time *);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
