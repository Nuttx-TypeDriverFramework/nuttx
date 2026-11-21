/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_PWM_H
#define __INCLUDE_NUTTX_TYPED_PWM_H

typedef struct os_pwm_capabilities os_pwm_capabilities;
typedef struct os_pwm_config os_pwm_config;
typedef struct os_pwm_duty_update os_pwm_duty_update;
typedef struct os_pwm_session os_pwm_session;
typedef struct os_pwm_state os_pwm_state;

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

typedef struct os_pwm_capabilities { os_abi_header abi; uint64_t minimum_period_ns; uint64_t maximum_period_ns; uint64_t tick_ns; uint32_t complementary_supported;  uint32_t atomic_group_update;  uint64_t maximum_deadtime_ns; uint64_t tick_hz_numerator;  uint64_t tick_hz_denominator;  } os_pwm_capabilities;
typedef struct os_pwm_config { os_abi_header abi; uint64_t period_ns; uint32_t duty_numerator; uint32_t duty_denominator; uint64_t deadtime_ns; uint32_t polarity;  uint32_t center_aligned;  uint32_t complementary;  uint32_t inactive_value;  uint64_t maximum_period_error_ns; } os_pwm_config;
typedef struct os_pwm_duty_update { os_abi_header abi; uint32_t channel_index; uint32_t numerator; uint32_t denominator; uint32_t reserved; } os_pwm_duty_update;
typedef struct os_pwm_session os_pwm_session;
typedef struct os_pwm_state { os_abi_header abi; uint64_t actual_period_ns; uint64_t actual_deadtime_ns; uint64_t actual_high_ticks; uint64_t actual_period_ticks; uint32_t running;  uint32_t fault_latched;  } os_pwm_state;

os_result os_pwm_clear_fault(os_pwm_session *);
os_result os_pwm_close(os_pwm_session *, os_deadline);
os_result os_pwm_configure(os_pwm_session *, const os_pwm_config *);
os_result os_pwm_get_capabilities(os_pwm_session *, os_pwm_capabilities *out);
os_result os_pwm_get_state(os_pwm_session *, os_pwm_state *out);
os_result os_pwm_open_channel(const char *, const os_device_open_options *, os_pwm_session **out);
os_result os_pwm_release(os_pwm_session *);
os_result os_pwm_start(os_pwm_session *);
os_result os_pwm_stop(os_pwm_session *, os_deadline);
os_result os_pwm_update_duty(os_pwm_session *, uint32_t numerator, uint32_t denominator);
os_result os_pwm_update_group(os_pwm_session *, const os_pwm_duty_update *, uint32_t count);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
