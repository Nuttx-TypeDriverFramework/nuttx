#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_PWM_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_PWM_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_pwm_family_config_t
{
  uint64_t          initial_period_ns;
  uint32_t          initial_duty_ppm;
  os_pwm_polarity   polarity;
  os_pwm_idle_level idle_level;
  bool              period_mutable;
} os_pwm_family_config_t;

typedef struct os_pwm_dev os_pwm_dev;
typedef struct os_pwm_backend os_pwm_backend;

typedef struct os_pwm_backend_ops
{
  /* Optional lifecycle hooks invoked unlocked in thread context. */
  os_result (*open)(os_pwm_backend *hw);
  os_result (*close)(os_pwm_backend *hw);

  /* Operational callbacks invoked under IRQ-disabled core hw_lock; all 8
   * callbacks MUST be atomic, bounded O(1), and strictly non-blocking.
   */
  os_result (*start)(os_pwm_backend *hw);
  os_result (*stop)(os_pwm_backend *hw);
  os_result (*set_duty_ppm)(os_pwm_backend *hw, uint32_t duty_ppm);
  os_result (*set_pulse_ns)(os_pwm_backend *hw, uint64_t pulse_ns);
  os_result (*set_period_duty)(os_pwm_backend *hw,
                               uint64_t period_ns,
                               uint32_t duty_ppm);
  os_result (*set_period_pulse)(os_pwm_backend *hw,
                                uint64_t period_ns,
                                uint64_t pulse_ns);
  os_result (*get_info)(os_pwm_backend *hw, os_pwm_info *out);
  os_result (*get_state)(os_pwm_backend *hw, os_pwm_state *out);

  /* Optional reset teardown hook invoked unlocked in thread context. */
  os_result (*shutdown)(os_pwm_backend *hw);
} os_pwm_backend_ops;

struct os_pwm_backend
{
  const os_pwm_backend_ops *ops;
  os_pwm_dev               *owner;
};

os_result os_pwm_register_device(const os_device_desc *dev,
                                 os_pwm_backend *hw);
void os_pwm_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_PWM_H */
