#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_timer_dev     os_timer_dev;
typedef struct os_timer_backend os_timer_backend;

/* Cross-SoC DTB family configuration (emitted by TimerFamily.cs; exact 12 fields) */
typedef struct os_timer_family_config_t
{
  _Alignas(8) uint64_t   initial_period_ns; /* Counter mode initial period/delay (0 for Enc/Cap) */
  uint32_t               capture_tick_hz;   /* Capture mode tick rate in Hz (0 for Counter/Enc) */
  os_timer_mode          mode;              /* PERIODIC / ONESHOT / ENCODER / CAPTURE */
  os_timer_trgo          trgo;              /* Master TRGO output (Counter mode only) */
  os_timer_encoder_scale encoder_scale;     /* X1 / X2 / X4 (Encoder mode only) */
  os_timer_capture_mode  capture_mode;      /* EDGE / PULSE_WIDTH / PWM_INPUT */
  os_timer_capture_edge  capture_edge;      /* RISING / FALLING / BOTH */
  uint8_t                input_filter;      /* 0..15 digital input filter (Encoder/Capture) */
  uint8_t                input_prescaler;   /* 1 / 2 / 4 / 8 (Capture EDGE only; else 1 or 0) */
  bool                   period_mutable;    /* Counter mode: allow period reconfiguration */
  bool                   ch_a_inverted;     /* Encoder channel A polarity inversion */
  bool                   ch_b_inverted;     /* Encoder channel B polarity inversion */
} os_timer_family_config_t;

_Static_assert(sizeof(os_timer_family_config_t) == 40u,
               "os_timer_family_config_t must be 40 bytes");
_Static_assert(_Alignof(os_timer_family_config_t) == 8u,
               "os_timer_family_config_t must be 8-byte aligned");

typedef struct os_timer_backend_ops
{
  /* Required lifecycle: open enables clock + hardware init + IRQ attach/enable;
   * close stops hardware + disables/synchronizes/detaches IRQ + hardware deinit
   * + disables clock. Called in THREAD context under ctrl_lock, NO spinlock held.
   * SMP Backend IRQ-Quiesce Contract (see platform.h): both stop() and close()
   * MUST mask affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*open)(os_timer_backend *hw);
  os_result (*close)(os_timer_backend *hw);

  /* Required common control (THREAD context under ctrl_lock, NO spinlock held): */
  os_result (*start)(os_timer_backend *hw,
                     os_timer_mode active_mode,
                     uint64_t period_ns,
                     uint64_t *out_actual_period_ns);
  os_result (*stop)(os_timer_backend *hw);

  /* ISR-safe live counter read (atomic under backend spinlock) */
  os_result (*get_counter)(os_timer_backend *hw,
                           uint64_t *out_ticks,
                           uint64_t *out_ns);

  /* Optional: required iff Counter mode & period_mutable == true */
  os_result (*set_period_ns)(os_timer_backend *hw,
                             uint64_t period_ns,
                             uint64_t *out_actual_period_ns);

  /* Optional: required iff OS_TIMER_CAP_ENCODER is set.
   * encoder_read MUST be ISR-safe (atomic under backend spinlock).
   * Note: backend populates position/raw_counter/direction/wraps; timer.c stamps overflow_irqs.
   */
  os_result (*encoder_read)(os_timer_backend *hw,
                            os_timer_encoder_sample *out);
  os_result (*encoder_reset)(os_timer_backend *hw,
                             int64_t initial_position);
} os_timer_backend_ops;

struct os_timer_backend
{
  const os_timer_backend_ops *ops;
  os_timer_info               info;  /* Populated by backend before register */
  os_timer_dev               *owner; /* Bound by os_timer_register_device() */
};

os_result os_timer_register_device(const os_device_desc *dev,
                                   os_timer_backend *hw);
void      os_timer_family_reset(void);

/* ===== ISR-safe backend -> core raw event notifications =====
 * Backend MUST release its own spinlock BEFORE calling these functions!
 * timer.c is the SINGLE OWNER of capture_seq, overflow_count, overcapture_count,
 * and overflow_irqs: backend passes raw measurements (leaving seq/overflow_count/
 * overcapture_count as 0 in sample), and timer.c stamps them under session.lock.
 */
void os_timer_hw_notify_expire(os_timer_backend *hw, bool oneshot_stopped);
void os_timer_hw_notify_overflow(os_timer_backend *hw, uint64_t raw_cnt);
void os_timer_hw_notify_capture(os_timer_backend *hw,
                                const os_timer_capture_sample *sample,
                                bool overcaptured);
void os_timer_hw_notify_overcapture(os_timer_backend *hw);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_H */
