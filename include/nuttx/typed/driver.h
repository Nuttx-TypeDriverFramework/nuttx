#ifndef __INCLUDE_NUTTX_TYPED_DRIVER_H
#define __INCLUDE_NUTTX_TYPED_DRIVER_H

#include <nuttx/typed/types.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_driver
{
  const char *name;
  os_result (*probe)(const struct os_device_desc *dev, const uint8_t *hw_config);
  size_t hw_config_size;
  size_t hw_config_align;
  size_t priv_size;
  size_t priv_align;
} os_driver;

#define OS_DRIVER_CONFIG_TYPE(sym, cfg_type) \
  typedef cfg_type sym##_config_t

#define OS_DRIVER_DECLARE(sym, cfg_type) \
  OS_DRIVER_CONFIG_TYPE(sym, cfg_type); \
  extern const os_driver sym

#define OS_DRIVER_DECLARE_NO_CONFIG(sym) \
  extern const os_driver sym

#define OS_DRIVER(sym, cfg_type, probe_fn) \
  static os_result _os_drv_probe_##sym(const struct os_device_desc *dev, \
                                       const uint8_t *raw_cfg) \
  { \
    const cfg_type *typed_cfg = (const cfg_type *)(uintptr_t)raw_cfg; \
    return probe_fn(dev, typed_cfg); \
  } \
  const os_driver sym = \
  { \
    .name = #sym, \
    .probe = _os_drv_probe_##sym, \
    .hw_config_size = sizeof(cfg_type), \
    .hw_config_align = _Alignof(cfg_type), \
    .priv_size = 0u, \
    .priv_align = 0u \
  }

#define OS_DRIVER_NO_CONFIG(sym, probe_fn) \
  static os_result _os_drv_probe_##sym(const struct os_device_desc *dev, \
                                       const uint8_t *raw_cfg) \
  { \
    (void)raw_cfg; \
    return probe_fn(dev); \
  } \
  const os_driver sym = \
  { \
    .name = #sym, \
    .probe = _os_drv_probe_##sym, \
    .hw_config_size = 0u, \
    .hw_config_align = 0u, \
    .priv_size = 0u, \
    .priv_align = 0u \
  }

#define OS_DRIVER_WITH_PRIV(sym, cfg_type, priv_type, probe_fn) \
  static os_result _os_drv_probe_##sym(const struct os_device_desc *dev, \
                                       const uint8_t *raw_cfg) \
  { \
    const cfg_type *typed_cfg = (const cfg_type *)(uintptr_t)raw_cfg; \
    return probe_fn(dev, typed_cfg); \
  } \
  const os_driver sym = \
  { \
    .name = #sym, \
    .probe = _os_drv_probe_##sym, \
    .hw_config_size = sizeof(cfg_type), \
    .hw_config_align = _Alignof(cfg_type), \
    .priv_size = sizeof(priv_type), \
    .priv_align = _Alignof(priv_type) \
  }

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DRIVER_H */
