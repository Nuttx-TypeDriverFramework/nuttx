#ifndef __INCLUDE_NUTTX_TYPED_ADC_H
#define __INCLUDE_NUTTX_TYPED_ADC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_adc
{
  uint32_t v;
} os_adc;

_Static_assert(sizeof(os_adc) == 4u, "os_adc handle must be 4 bytes");
#define OS_ADC_INVALID ((os_adc){ 0u })

typedef struct os_adc_alias
{
  const char *name;
  bool        optional;
} os_adc_alias;

typedef enum os_adc_input_mode
{
  OS_ADC_INPUT_SINGLE_ENDED = 0u,
  OS_ADC_INPUT_DIFFERENTIAL = 1u
} os_adc_input_mode;

typedef enum os_adc_internal_kind
{
  OS_ADC_INTERNAL_NONE        = 0u,
  OS_ADC_INTERNAL_VREFINT     = 1u,
  OS_ADC_INTERNAL_TEMP_SENSOR = 2u,
  OS_ADC_INTERNAL_VBAT_DIV4   = 3u
} os_adc_internal_kind;

/* Static channel capability and configuration snapshot */
typedef struct os_adc_info
{
  uint8_t              resolution_bits;
  uint8_t              group_channel_count;
  os_adc_input_mode    input_mode;
  os_adc_internal_kind internal_kind;
  uint32_t             full_scale_code;
  uint32_t             vref_uv;
} os_adc_info;

/* Dynamic runtime state and statistics */
typedef struct os_adc_state
{
  uint32_t sample_count;
  uint32_t error_count;
  bool     calibrated;
} os_adc_state;

/* Lifecycle and control */
os_result os_adc_open(const os_adc_alias *alias, os_adc *out);
os_result os_adc_open_path(const char *path, os_adc *out);
os_result os_adc_open_device(const struct os_device_desc *dev, os_adc *out);
os_result os_adc_close(os_adc adc, os_deadline deadline);
os_result os_adc_get_info(os_adc adc, os_adc_info *out);
os_result os_adc_get_state(os_adc adc, os_adc_state *out);
os_result os_adc_abort(os_adc adc);

/* Synchronous on-demand sampling */
os_result os_adc_read_raw(os_adc adc, int32_t *out_raw, os_deadline deadline);
os_result os_adc_read_uv(os_adc adc, int32_t *out_uv, os_deadline deadline);
os_result os_adc_sample_group_raw(os_adc adc,
                                  int32_t *out_raw,
                                  uint32_t count,
                                  os_deadline deadline);

/* Internal reference, junction temperature conversion, and self-calibration */
os_result os_adc_read_vref_uv(os_adc vrefint_adc,
                              uint32_t *out_vref_uv,
                              os_deadline deadline);
os_result os_adc_read_temp_mc(os_adc temp_adc,
                              uint32_t vref_uv,
                              int32_t *out_mc,
                              os_deadline deadline);
os_result os_adc_calibrate(os_adc adc, os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_ADC_H */
