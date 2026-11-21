/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_PM_H
#define __INCLUDE_NUTTX_TYPED_PM_H

typedef struct os_pm_options os_pm_options;
typedef struct os_pm_result os_pm_result;
typedef struct os_pm_transition os_pm_transition;

#include <nuttx/typed/types.h>

#define OS_PM_PHASE_APPLYING 3u
#define OS_PM_PHASE_QUIESCING 2u
#define OS_PM_PHASE_RESTORING 4u
#define OS_PM_PHASE_TERMINAL 5u
#define OS_PM_PHASE_VALIDATING 1u
#define OS_PM_TARGET_IDLE 1u
#define OS_PM_TARGET_RESUME 3u
#define OS_PM_TARGET_SUSPEND 2u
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

typedef struct os_pm_options { os_abi_header abi; os_device_id root; uint32_t target; uint32_t reserved2; } os_pm_options;
typedef struct os_pm_result { os_abi_header abi; os_result status; uint32_t target; uint32_t phase; os_device_id failed_device; } os_pm_result;
typedef struct os_pm_transition os_pm_transition;

os_result os_pm_begin(const os_pm_options *options, os_pm_transition **out);
os_result os_pm_cancel(os_pm_transition *transition);
os_result os_pm_get_result(os_pm_transition *transition, os_pm_result *out);
os_result os_pm_release(os_pm_transition *transition);
os_result os_pm_wait(os_pm_transition *transition, os_deadline deadline, os_pm_result *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
