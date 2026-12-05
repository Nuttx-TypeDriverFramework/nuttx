#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ADC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ADC_H

#include <nuttx/typed/adc.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_adc_family_config_t
{
  uint8_t              resolution_bits;
  uint8_t              group_channel_count;
  os_adc_input_mode    input_mode;
  os_adc_internal_kind internal_kind;
  uint32_t             full_scale_code;
  uint32_t             vref_uv;
} os_adc_family_config_t;

typedef struct os_adc_dev os_adc_dev;
typedef struct os_adc_backend os_adc_backend;

typedef struct os_adc_backend_ops
{
  os_result (*open)(os_adc_backend *hw);
  os_result (*close)(os_adc_backend *hw, os_deadline deadline);
  os_result (*sample)(os_adc_backend *hw,
                      int32_t *out_raw,
                      uint32_t count,
                      os_deadline deadline);
  os_result (*abort)(os_adc_backend *hw);
  os_result (*calc_vref_uv)(os_adc_backend *hw,
                            int32_t raw_code,
                            uint32_t *out_vref_uv);
  os_result (*calc_temp_mc)(os_adc_backend *hw,
                            int32_t raw_code,
                            uint32_t vref_uv,
                            int32_t *out_mc);
  os_result (*calibrate)(os_adc_backend *hw, os_deadline deadline);
  os_result (*get_calibrated)(os_adc_backend *hw, bool *out_calibrated);
  os_result (*shutdown)(os_adc_backend *hw);
} os_adc_backend_ops;

struct os_adc_backend
{
  const os_adc_backend_ops *ops;
};

os_adc_dev *os_adc_backend_register(const os_device_desc *dev,
                                    os_adc_backend *hw);
void os_adc_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ADC_H */
