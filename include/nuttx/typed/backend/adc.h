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
  /* Optional: thread-context exclusive open/close/shutdown (unlocked).
   * SMP Backend IRQ-Quiesce Contract (see platform.h): close() and shutdown()
   * MUST mask affected hardware/DMA IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*open)(os_adc_backend *hw);
  os_result (*close)(os_adc_backend *hw, os_deadline deadline);

  /* Required: synchronous conversion under op_lock (thread context, unlocked
   * spinlocks). Wait loops MUST poll os_adc_backend_is_cancelled(hw) so a rare
   * delayed signal_abort() wakeup landing on a subsequent op is absorbed.
   */
  os_result (*sample)(os_adc_backend *hw,
                      int32_t *out_raw,
                      uint32_t count,
                      os_deadline deadline);

  /* Optional: stateless, ISR-safe, non-blocking abort wakeup invoked strictly
   * outside all family spinlocks. Pinned only by device registration (may run
   * concurrently with or after close() until family_reset() completes or
   * shutdown() runs). MUST NOT latch sticky cancel state, access clock-gated
   * registers, touch session-scoped primitives destroyed in close(), or invoke
   * os_device_irq_synchronize_all(dev).
   */
  void (*signal_abort)(os_adc_backend *hw);

  os_result (*calc_vref_uv)(os_adc_backend *hw,
                            int32_t raw_code,
                            uint32_t *out_vref_uv);
  os_result (*calc_temp_mc)(os_adc_backend *hw,
                            int32_t raw_code,
                            uint32_t vref_uv,
                            int32_t *out_mc);

  /* Optional: synchronous self-calibration under op_lock; poll
   * os_adc_backend_is_cancelled(hw) across waits.
   */
  os_result (*calibrate)(os_adc_backend *hw, os_deadline deadline);

  /* Optional: ISR-safe, non-blocking calibration-status query (called without
   * op_lock from os_adc_get_state(), which permits ISR context).
   */
  os_result (*get_calibrated)(os_adc_backend *hw, bool *out_calibrated);
  os_result (*shutdown)(os_adc_backend *hw);
} os_adc_backend_ops;

struct os_adc_backend
{
  const os_adc_backend_ops *ops;
  os_adc_dev               *owner;
};

os_result os_adc_register_device(const os_device_desc *dev,
                                 os_adc_backend *hw);
void os_adc_family_reset(void);

/* Lock-free, ISR-safe cancellation predicate for the active sample/calibrate
 * operation owned by hw (paired with signal_abort() using SEQ_CST ordering).
 */
bool os_adc_backend_is_cancelled(const os_adc_backend *hw);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ADC_H */
