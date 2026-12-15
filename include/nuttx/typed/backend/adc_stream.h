#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STREAM_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STREAM_H

#include <nuttx/typed/adc_stream.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_adc_stream_family_config_t
{
  uint8_t           resolution_bits;
  uint8_t           channel_count;
  uint8_t           dma_master_id;
  os_adc_input_mode input_mode;
  uint32_t          full_scale_code;
  uint32_t          vref_uv;
  uint32_t          actual_sample_hz;
  uint32_t          ring_frames;
} os_adc_stream_family_config_t;

typedef struct os_adc_stream_dev os_adc_stream_dev;
typedef struct os_adc_stream_backend os_adc_stream_backend;

typedef struct os_adc_stream_backend_ops
{
  os_result (*open)(os_adc_stream_backend *hw,
                    uint16_t **out_ring_buf,
                    uint32_t *out_ring_samples);
  os_result (*start)(os_adc_stream_backend *hw);
  /* Thread-context SMP Backend IRQ-Quiesce Contract (see platform.h):
   * close() and shutdown() MUST mask affected hardware/DMA interrupt source(s)
   * and invoke os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*close)(os_adc_stream_backend *hw, os_deadline deadline);
  /* Optional: ISR-safe, non-blocking calibration-status query (called from
   * os_adc_stream_get_state(), which permits ISR context).
   */
  os_result (*get_calibrated)(os_adc_stream_backend *hw,
                              bool *out_calibrated);
  os_result (*shutdown)(os_adc_stream_backend *hw);
} os_adc_stream_backend_ops;

struct os_adc_stream_backend
{
  const os_adc_stream_backend_ops *ops;
  os_adc_stream_dev               *owner;
};

os_result os_adc_stream_register_device(const os_device_desc *dev,
                                        os_adc_stream_backend *hw);
void os_adc_stream_family_reset(void);

void os_adc_stream_backend_notify_half(os_adc_stream_dev *dev,
                                       bool is_second_half);
void os_adc_stream_backend_notify_error(os_adc_stream_dev *dev,
                                        uint32_t flags);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STREAM_H */
