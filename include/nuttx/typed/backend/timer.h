/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H

typedef struct os_timer_backend_ops os_timer_backend_ops;
typedef struct os_timer_capabilities os_timer_capabilities;
typedef struct os_timer_capture_options os_timer_capture_options;
typedef struct os_timer_counter_sample os_timer_counter_sample;

#include <nuttx/typed/timer.h>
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

typedef struct os_timer_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_timer_capabilities *); os_result (*arm_compare)(void *, os_request_id, uint64_t absolute_tick); os_result (*start_capture)(void *, const os_timer_capture_options *); os_result (*read_counter)(void *, os_timer_counter_sample *sample); os_result (*quiesce)(void *, os_deadline); } os_timer_backend_ops;
typedef struct os_timer_counter_sample { os_abi_header abi; uint64_t extended_ticks; uint64_t tick_hz; uint64_t monotonic_ns; uint64_t clock_epoch; uint64_t uncertainty_ns; } os_timer_counter_sample;

os_result os_timer_backend_register(os_descriptor_id, const os_timer_backend_ops *, void *);
os_result os_timer_backend_report_capture(os_descriptor_id, uint64_t extended_ticks, uint64_t clock_epoch, uint32_t edge, uint32_t overrun);
os_result os_timer_backend_report_compare(os_descriptor_id, os_request_id, uint64_t extended_ticks, uint64_t clock_epoch);
os_result os_timer_backend_report_fault(os_descriptor_id, uint64_t clock_epoch, os_result);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
