#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_H

#include <nuttx/typed/display.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_display_dev os_display_dev;
typedef struct os_display_backend os_display_backend;

typedef struct os_display_family_config_t
{
  const os_device_desc *reset_gpio_dev;         /* Optional CRefNode -> IGpioNode */
  const os_device_desc *backlight_dev;          /* Optional CRefNode -> IPwmChannelNode or IGpioNode */
  uint32_t              default_brightness_ppm; /* Default ON brightness (0..1000000) */
  uint32_t              default_bg_rgb888;      /* Internal blanking background RGB888 */
  uint16_t              reset_pulse_ms;         /* Panel reset pulse duration (ms) */
  uint16_t              reset_settle_ms;        /* Post-reset settle delay (ms) */
  uint8_t               power_on_blank_frames;  /* Blank frames before enabling backlight */
} os_display_family_config_t;

/* Hardware-layer submission view (28 B on ILP32 / 40 B on LP64 & LLP64) */
typedef struct os_display_layer_hw
{
  const os_surface     *surface;          /* NULL => disable layer on next reload */
  uintptr_t             dma_addr;         /* Resolved display-master bus address (0 if NULL) */
  os_rect               dst;              /* Validated panel rect (resolved non-zero w/h if enabled) */
  uint32_t              color_key_rgb888; /* 24-bit 0x00RRGGBB */
  os_display_blend_mode blend;            /* Blend mode enum */
  uint8_t               layer_index;      /* 0 = primary, 1..max_layers-1 = overlay */
  uint8_t               opacity;          /* Constant alpha 0..255 */
  bool                  color_key_enable; /* True to enable hardware RGB color keying */
} os_display_layer_hw;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_display_layer_hw) <= 28u,
               "os_display_layer_hw must fit within 28 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_display_layer_hw) <= 40u,
               "os_display_layer_hw must fit within 40 bytes on 64-bit targets");

typedef struct os_display_backend_ops
{
  /* Thread-context SMP Backend IRQ-Quiesce Contract (see platform.h):
   * session_close() and stop_scanout() MUST mask affected hardware interrupt
   * source(s) and invoke os_device_irq_synchronize_all(dev) before returning
   * (prior to unmapping/releasing framebuffers or parking clocks).
   */
  os_result (*session_open)(os_display_backend *backend);
  void      (*session_close)(os_display_backend *backend);

  /* Control plane: start hardware scanout with optional preloaded
   * initial_layers[0..layer_count-1] (layer_count == 0 => blanking background
   * only, all layers disabled). Required for OS_DISPLAY_CAP_HW_SCANOUT
   * backends; optional for non-HW_SCANOUT panels.
   * Pointer lifetime: initial_layers[] and each entry's surface pointer are
   * borrowed strictly for the duration of this call; backends must not retain
   * them.
   */
  os_result (*start_scanout)(os_display_backend *backend,
                             const os_display_layer_hw *initial_layers,
                             uint32_t layer_count,
                             uint32_t default_bg_rgb888);
  os_result (*stop_scanout)(os_display_backend *backend,
                            os_deadline deadline);

  /* Optional hardware-specific layer validation (thread-context only, invoked
   * BEFORE cache clean and BEFORE queuing/arming so ASYNC never fails silently
   * in ISR).
   * Pointer lifetime: layer and layer->surface are borrowed for this call only.
   */
  os_result (*validate_layer)(os_display_backend *backend,
                              const os_display_layer_hw *layer);

  /* Data plane (mutually orthogonal by OS_DISPLAY_CAP_HW_SCANOUT):
   * - submit_layers: ONLY for OS_DISPLAY_CAP_HW_SCANOUT backends.
   *   Must be non-blocking and ISR-safe (invoked under session.lock or from
   *   the reload-done ISR).
   *   All-or-nothing atomicity: MUST verify controller state and pre-validate
   *   ALL layers[0..layer_count-1] BEFORE mutating any hardware shadow
   *   register, then program all touched layers without immediate reload and
   *   trigger ONE atomic vertical-blanking reload.
   *   Re-entrancy constraint: backends MUST NOT call
   *   os_display_backend_on_error() synchronously from inside submit_layers()
   *   because the display core already holds session.lock. If a mid-batch
   *   write fault occurs and prior shadow state cannot be restored, return
   *   OS_IO_ERROR directly without calling os_display_backend_on_error().
   *   Pointer lifetime: layers[] and each layer->surface are borrowed strictly
   *   for the duration of this call; backends must not retain them.
   * - push_frame: ONLY for non-HW_SCANOUT single-layer backends (e.g.
   *   command-mode serial panels). Explicitly blocking, thread-context only
   *   (invoked under op_lock).
   */
  os_result (*submit_layers)(os_display_backend *backend,
                             const os_display_layer_hw *layers,
                             uint32_t layer_count);
  os_result (*push_frame)(os_display_backend *backend,
                          const os_surface *fb,
                          const os_rect *dirty_rects,
                          uint32_t dirty_count,
                          os_deadline deadline);
} os_display_backend_ops;

struct os_display_backend
{
  const os_display_backend_ops *ops;
  os_display_info               info;
  uint8_t                       dma_master_id; /* Driver-private DMA master ID (OS_DMA_MASTER_CPU if CPU-driven) */
  struct os_display_dev        *owner;         /* Bound by os_display_register_device() */
};

/* Driver registration and boot reset */
os_result os_display_register_device(const os_device_desc *dev,
                                     os_display_backend *backend);
void      os_display_family_reset(void);

/* Zero-blocking ISR completion & fault callbacks */
void      os_display_backend_on_vsync(os_display_backend *backend);
void      os_display_backend_on_reload_done(os_display_backend *backend);
void      os_display_backend_on_error(os_display_backend *backend,
                                      bool underrun,
                                      bool transfer_error);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_H */
