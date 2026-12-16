#ifndef __INCLUDE_NUTTX_TYPED_DRIVER_H
#define __INCLUDE_NUTTX_TYPED_DRIVER_H

#include <nuttx/typed/types.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

#define OS_DRIVER_FLAG_NO_OVERLAY UINT8_C(1u << 0)

typedef struct os_driver
{
  const char *name;
  os_result (*probe)(const struct os_device_desc *dev, const uint8_t *hw_config);
  size_t hw_config_size;
  size_t hw_config_align;
  size_t priv_size;
  size_t priv_align;
  uintptr_t (*exclusive_mmio_base)(const uint8_t *hw_config);
  uint8_t flags;
  uint8_t max_irqs;
} os_driver;

#define OS_DRIVER_CONFIG_TYPE(sym, cfg_type) \
  typedef cfg_type sym##_config_t

#define OS_DRIVER_DECLARE(sym, cfg_type) \
  OS_DRIVER_CONFIG_TYPE(sym, cfg_type); \
  extern const os_driver sym

#define OS_DRIVER_DECLARE_NO_CONFIG(sym) \
  extern const os_driver sym

#define _OS_DRIVER_PROBE_THUNK(fn_name, cfg_type, probe_fn) \
  static os_result fn_name(const struct os_device_desc *dev, \
                           const uint8_t *raw_cfg) \
  { \
    const cfg_type *typed_cfg = (const cfg_type *)(uintptr_t)raw_cfg; \
    return probe_fn(dev, typed_cfg); \
  }

#define _OS_DRIVER_MMIO_THUNK(fn_name, cfg_type, mmio_fn) \
  static uintptr_t fn_name(const uint8_t *raw_cfg) \
  { \
    const cfg_type *typed_cfg = (const cfg_type *)(uintptr_t)raw_cfg; \
    return typed_cfg != NULL ? mmio_fn(typed_cfg) : 0u; \
  }

#define _OS_DRIVER_DEF(sym, name_str, probe_ptr, cfg_sz, cfg_al, prv_sz, prv_al, \
                       mmio_ptr, flags_val, max_irqs_val) \
  const os_driver sym = \
  { \
    .name = (name_str), \
    .probe = (probe_ptr), \
    .hw_config_size = (cfg_sz), \
    .hw_config_align = (cfg_al), \
    .priv_size = (prv_sz), \
    .priv_align = (prv_al), \
    .exclusive_mmio_base = (mmio_ptr), \
    .flags = (uint8_t)(flags_val), \
    .max_irqs = (uint8_t)(max_irqs_val) \
  }

#define OS_DRIVER(sym, cfg_type, probe_fn) \
  _OS_DRIVER_PROBE_THUNK(_os_drv_probe_##sym, cfg_type, probe_fn) \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, \
                 sizeof(cfg_type), _Alignof(cfg_type), 0u, 0u, NULL, 0u, 0u)

#define OS_DRIVER_NO_CONFIG(sym, probe_fn) \
  static os_result _os_drv_probe_##sym(const struct os_device_desc *dev, \
                                       const uint8_t *raw_cfg) \
  { \
    (void)raw_cfg; \
    return probe_fn(dev); \
  } \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, 0u, 0u, 0u, 0u, NULL, 0u, 0u)

#define OS_DRIVER_WITH_PRIV(sym, cfg_type, priv_type, probe_fn) \
  _OS_DRIVER_PROBE_THUNK(_os_drv_probe_##sym, cfg_type, probe_fn) \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, \
                 sizeof(cfg_type), _Alignof(cfg_type), \
                 sizeof(priv_type), _Alignof(priv_type), NULL, 0u, 0u)

#define OS_DRIVER_NO_MMIO_EX(sym, cfg_type, probe_fn, flags_val, max_irqs_val) \
  _OS_DRIVER_PROBE_THUNK(_os_drv_probe_##sym, cfg_type, probe_fn) \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, \
                 sizeof(cfg_type), _Alignof(cfg_type), 0u, 0u, \
                 NULL, flags_val, max_irqs_val)

#define OS_DRIVER_EX(sym, cfg_type, probe_fn, flags_val, max_irqs_val, mmio_fn) \
  _OS_DRIVER_PROBE_THUNK(_os_drv_probe_##sym, cfg_type, probe_fn) \
  _OS_DRIVER_MMIO_THUNK(_os_drv_mmio_##sym, cfg_type, mmio_fn) \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, \
                 sizeof(cfg_type), _Alignof(cfg_type), 0u, 0u, \
                 _os_drv_mmio_##sym, flags_val, max_irqs_val)

#define OS_DRIVER_WITH_PRIV_NO_MMIO_EX(sym, cfg_type, priv_type, probe_fn, \
                                       flags_val, max_irqs_val) \
  _OS_DRIVER_PROBE_THUNK(_os_drv_probe_##sym, cfg_type, probe_fn) \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, \
                 sizeof(cfg_type), _Alignof(cfg_type), \
                 sizeof(priv_type), _Alignof(priv_type), \
                 NULL, flags_val, max_irqs_val)

#define OS_DRIVER_WITH_PRIV_EX(sym, cfg_type, priv_type, probe_fn, \
                               flags_val, max_irqs_val, mmio_fn) \
  _OS_DRIVER_PROBE_THUNK(_os_drv_probe_##sym, cfg_type, probe_fn) \
  _OS_DRIVER_MMIO_THUNK(_os_drv_mmio_##sym, cfg_type, mmio_fn) \
  _OS_DRIVER_DEF(sym, #sym, _os_drv_probe_##sym, \
                 sizeof(cfg_type), _Alignof(cfg_type), \
                 sizeof(priv_type), _Alignof(priv_type), \
                 _os_drv_mmio_##sym, flags_val, max_irqs_val)

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DRIVER_H */
