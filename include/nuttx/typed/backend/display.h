#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_H

#include <nuttx/typed/display.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Write-domain states stored in os_display_fb._domain */
#define OS_DISPLAY_FB_DOMAIN_CLEAN     UINT8_C(0)
#define OS_DISPLAY_FB_DOMAIN_CPU_DIRTY UINT8_C(1)
#define OS_DISPLAY_FB_DOMAIN_HW_DIRTY  UINT8_C(2)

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

typedef struct os_display_backend_ops
{
  os_result (*session_open)(os_display_backend *backend);
  void      (*session_close)(os_display_backend *backend);

  /* Control plane: start/stop hardware scanout (initial_fb == NULL => background only).
   * Required for OS_DISPLAY_CAP_HW_SCANOUT backends; optional for non-HW_SCANOUT panels.
   */
  os_result (*start_scanout)(os_display_backend *backend,
                             const os_display_fb *initial_fb,
                             uint32_t default_bg_rgb888);
  os_result (*stop_scanout)(os_display_backend *backend,
                            os_deadline deadline);

  /* Data plane (mutually orthogonal by OS_DISPLAY_CAP_HW_SCANOUT):
   * - submit_scanout: ONLY for OS_DISPLAY_CAP_HW_SCANOUT backends (e.g. LTDC).
   *   Must be non-blocking and ISR-safe (invoked under irq_lock or from reload ISR).
   * - push_frame: ONLY for non-HW_SCANOUT backends (e.g. SPI/I2C command-mode LCD).
   *   Explicitly blocking, thread-context only (invoked under op_mutex).
   */
  os_result (*submit_scanout)(os_display_backend *backend,
                              const os_display_fb *fb);
  os_result (*push_frame)(os_display_backend *backend,
                          const os_display_fb *fb,
                          const os_display_rect *dirty_rects,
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

/* Hardware-writer write-domain handoff helpers (for DMA2D / DCMI / Phase 2 OS_FAMILY_BLIT) */
os_result os_display_fb_begin_hw_write(os_display_fb *fb);
void      os_display_fb_end_hw_write(os_display_fb *fb);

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
