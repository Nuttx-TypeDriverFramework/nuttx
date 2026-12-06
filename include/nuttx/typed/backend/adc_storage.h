#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/adc_storage.h> may only be included by generated firmware code or the kernel ADC family runtime."
#endif

#include <nuttx/typed/backend/adc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_adc_dev
{
  const os_device_desc   *dev;
  os_adc_backend         *hw;
  os_adc_family_config_t  config;
  uint16_t                slot_index;
  uint16_t                generation;
  uint32_t                active_ops;
  uint32_t                abort_seq;
  uint32_t                sample_count;
  uint32_t                error_count;
  bool                    initialized;
  bool                    registered;
  bool                    open;
  bool                    closing;
  _Alignas(uint64_t) uint64_t sync_storage[12];
};

_Static_assert(sizeof(((struct os_adc_dev *)0)->sync_storage) ==
                 12u * sizeof(uint64_t),
               "os_adc_dev.sync_storage must be 96 bytes");
_Static_assert((offsetof(struct os_adc_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_adc_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STORAGE_H */
