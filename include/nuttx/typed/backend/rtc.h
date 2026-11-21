/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_RTC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_RTC_H

typedef struct os_calendar_time os_calendar_time;
typedef struct os_rtc_backend_ops os_rtc_backend_ops;
typedef struct os_rtc_capabilities os_rtc_capabilities;

#include <nuttx/typed/rtc.h>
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

typedef struct os_rtc_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_rtc_capabilities *); os_result (*get_time)(void *, os_calendar_time *); os_result (*set_time)(void *, const os_calendar_time *); os_result (*set_correction)(void *, int32_t ppb); os_result (*arm_alarm)(void *, uint32_t slot, const os_calendar_time *); os_result (*stop_alarm)(void *, uint32_t slot, os_deadline); } os_rtc_backend_ops;

os_result os_rtc_backend_register(os_descriptor_id, const os_rtc_backend_ops *, void *);
os_result os_rtc_backend_report_alarm(os_descriptor_id, uint32_t slot, const os_calendar_time *, uint64_t monotonic_ns);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
