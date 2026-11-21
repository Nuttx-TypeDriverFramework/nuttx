/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_PWM_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_PWM_H

typedef struct os_pwm_backend_config os_pwm_backend_config;
typedef struct os_pwm_backend_duty os_pwm_backend_duty;
typedef struct os_pwm_backend_ops os_pwm_backend_ops;
typedef struct os_pwm_capabilities os_pwm_capabilities;
typedef struct os_pwm_state os_pwm_state;

#include <nuttx/typed/pwm.h>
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

typedef struct os_pwm_backend_config { os_abi_header abi; uint64_t period_ticks; uint64_t high_ticks; uint64_t deadtime_ticks; uint32_t polarity; uint32_t center_aligned; uint32_t complementary; uint32_t inactive_value; } os_pwm_backend_config;
typedef struct os_pwm_backend_duty { os_abi_header abi; uint32_t channel_index; uint32_t reserved; uint64_t high_ticks; } os_pwm_backend_duty;
typedef struct os_pwm_backend_ops { os_abi_header abi; os_result (*get_capabilities)(void *, os_pwm_capabilities *); os_result (*configure)(void *, const os_pwm_backend_config *); os_result (*start)(void *); os_result (*update_group)(void *, const os_pwm_backend_duty *, uint32_t count); os_result (*get_state)(void *, os_pwm_state *); os_result (*clear_fault)(void *); os_result (*quiesce)(void *, os_deadline); } os_pwm_backend_ops;

os_result os_pwm_backend_register(os_descriptor_id, const os_pwm_backend_ops *, void *);
os_result os_pwm_backend_report_fault(os_descriptor_id, uint32_t active);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
