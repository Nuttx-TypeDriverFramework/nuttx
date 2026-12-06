#ifndef __INCLUDE_NUTTX_TYPED_PWM_H
#define __INCLUDE_NUTTX_TYPED_PWM_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

#define OS_PWM_DUTY_PPM_MAX  UINT32_C(1000000)
#define OS_PWM_FREQ_HZ(hz)   (UINT64_C(1000000000) / (uint64_t)(hz))

typedef struct os_pwm
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_pwm;

_Static_assert(sizeof(os_pwm) == 4u, "os_pwm handle must be 4 bytes");
#define OS_PWM_INVALID ((os_pwm){ 0u })

typedef struct os_pwm_alias
{
  const char *name;
  bool        optional;
} os_pwm_alias;

typedef enum os_pwm_polarity
{
  OS_PWM_POLARITY_ACTIVE_HIGH = 0u,
  OS_PWM_POLARITY_ACTIVE_LOW  = 1u
} os_pwm_polarity;

typedef enum os_pwm_idle_level
{
  OS_PWM_IDLE_LOW  = 0u,
  OS_PWM_IDLE_HIGH = 1u
} os_pwm_idle_level;

/* Static channel capability and configuration snapshot */
typedef struct os_pwm_info
{
  uint32_t          timer_clk_hz;
  os_pwm_polarity   polarity;
  os_pwm_idle_level idle_level;
  bool              period_mutable;
} os_pwm_info;

/* Dynamic runtime state snapshot */
typedef struct os_pwm_state
{
  uint64_t actual_period_ns;
  uint64_t actual_pulse_ns;
  uint32_t actual_duty_ppm;
  uint32_t resolution_steps;
  bool     running;
} os_pwm_state;

/* Lifecycle (exclusive single session; close takes deadline for safe op drain) */
os_result os_pwm_open(const os_pwm_alias *alias, os_pwm *out);
os_result os_pwm_open_path(const char *path, os_pwm *out);
os_result os_pwm_open_device(const struct os_device_desc *dev, os_pwm *out);
os_result os_pwm_close(os_pwm pwm, os_deadline deadline);

/* Start/stop and duty control */
os_result os_pwm_start(os_pwm pwm);
os_result os_pwm_stop(os_pwm pwm);
os_result os_pwm_set_duty_ppm(os_pwm pwm, uint32_t duty_ppm);
os_result os_pwm_set_pulse_ns(os_pwm pwm, uint64_t pulse_ns);

/* Atomic period + duty update (only when period_mutable == true) */
os_result os_pwm_set_period_duty(os_pwm pwm,
                                 uint64_t period_ns,
                                 uint32_t duty_ppm);
os_result os_pwm_set_period_pulse(os_pwm pwm,
                                  uint64_t period_ns,
                                  uint64_t pulse_ns);

/* Static info and dynamic runtime state queries */
os_result os_pwm_get_info(os_pwm pwm, os_pwm_info *out);
os_result os_pwm_get_state(os_pwm pwm, os_pwm_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_PWM_H */
