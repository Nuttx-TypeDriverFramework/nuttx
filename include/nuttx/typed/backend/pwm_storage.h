#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_PWM_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_PWM_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/pwm_storage.h> may only be included by generated firmware code or the kernel PWM family runtime."
#endif

#include <nuttx/typed/backend/pwm.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_pwm_dev
{
  const os_device_desc   *dev;
  os_pwm_backend         *hw;
  os_pwm_family_config_t  config;
  uint16_t                slot_index;
  uint16_t                generation;
  bool                    initialized;
  bool                    registered;
  bool                    open;
  bool                    closing;
  bool                    running;
  _Alignas(uint64_t) uintptr_t sync_storage[16];
};

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_PWM_STORAGE_H */
