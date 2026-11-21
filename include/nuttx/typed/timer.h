/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_TIMER_H
#define __INCLUDE_NUTTX_TYPED_TIMER_H

typedef struct os_timer_capabilities os_timer_capabilities;
typedef struct os_timer_capture_options os_timer_capture_options;
typedef struct os_timer_event os_timer_event;
typedef struct os_timer_options os_timer_options;
typedef struct os_timer_result os_timer_result;
typedef struct os_timer_session os_timer_session;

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

typedef void (*os_timer_callback)(void *, const os_timer_event *);
typedef struct os_timer_capabilities { os_abi_header abi; uint64_t resolution_ns; uint64_t minimum_period_ns; uint64_t maximum_period_ns; uint32_t capture_supported;  uint32_t counter_bits;  uint32_t timestamp_kind;  uint32_t reserved; } os_timer_capabilities;
typedef struct os_timer_capture_options { os_abi_header abi; uint32_t edge;  uint32_t reserved; os_device_id input_line; } os_timer_capture_options;
typedef void (*os_timer_completion)(void *, os_request_id, const os_timer_result *);
typedef struct os_timer_event { os_abi_header abi; uint64_t sequence; uint64_t scheduled_ns; uint64_t observed_ns; uint64_t missed_periods; uint32_t kind;  uint32_t edge;  } os_timer_event;
typedef struct os_timer_options { os_abi_header abi; os_deadline first; uint64_t period_ns;  uint64_t maximum_lateness_ns; } os_timer_options;
typedef struct os_timer_result { os_completion_header completion; uint64_t fired_count; uint64_t missed_count; } os_timer_result;
typedef struct os_timer_session os_timer_session;

os_result os_timer_arm(os_timer_session *, const os_timer_options *, os_timer_completion, void *context, os_request **out);
os_result os_timer_capture_start(os_timer_session *, const os_timer_capture_options *);
os_result os_timer_capture_stop(os_timer_session *, os_deadline);
os_result os_timer_close(os_timer_session *, os_deadline);
os_result os_timer_get_capabilities(os_timer_session *, os_timer_capabilities *out);
os_result os_timer_get_result(os_request *, os_timer_result *out);
os_result os_timer_open(const char *, os_timer_session **out);
os_result os_timer_release(os_timer_session *);
os_result os_timer_subscribe(os_timer_session *, os_timer_callback, void *, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
