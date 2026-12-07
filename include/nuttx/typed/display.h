#ifndef __INCLUDE_NUTTX_TYPED_DISPLAY_H
#define __INCLUDE_NUTTX_TYPED_DISPLAY_H

#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_display
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_display;

_Static_assert(sizeof(os_display) == 4u, "os_display handle must be 4 bytes");
#define OS_DISPLAY_INVALID ((os_display){ 0u })

typedef struct os_display_alias
{
  const char *name;
  bool        optional;
} os_display_alias;

typedef enum os_display_power_state
{
  OS_DISPLAY_POWER_OFF     = 0u, /* Backlight off + scanout stopped + clocks gated */
  OS_DISPLAY_POWER_STANDBY = 1u, /* Backlight off, framebuffer state preserved */
  OS_DISPLAY_POWER_ON      = 2u  /* Active scanout + backlight at brightness_ppm */
} os_display_power_state;

#define OS_DISPLAY_MAX_LAYERS_ABI UINT8_C(32) /* Matches 32-bit active_layers_mask width */

typedef enum os_display_caps
{
  OS_DISPLAY_CAP_NONE       = 0u,
  OS_DISPLAY_CAP_HW_SCANOUT = 1u << 0, /* Continuous hardware scanout controller */
  OS_DISPLAY_CAP_VSYNC      = 1u << 1, /* Hardware VSYNC / line interrupt */
  OS_DISPLAY_CAP_DIRTY_RECT = 1u << 2, /* Dirty-rect cache band or partial panel transfer */
  OS_DISPLAY_CAP_BACKLIGHT  = 1u << 3, /* Controllable backlight (PWM or GPIO) */
  OS_DISPLAY_CAP_BL_DIMMING = 1u << 4, /* Continuous PWM brightness dimming */
  OS_DISPLAY_CAP_OVERLAY    = 1u << 5, /* Multi-layer hardware overlay planes (max_layers >= 2) */
  OS_DISPLAY_CAP_COLOR_KEY  = 1u << 6  /* Hardware RGB888 color keying on overlay planes */
} os_display_caps;

typedef enum os_display_blend_mode
{
  OS_DISPLAY_BLEND_PIXEL_ALPHA         = 0u, /* Default: pixel alpha only (opacity treated as 255) */
  OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA = 1u, /* Modulate: (pixel_alpha * opacity) / 255 */
  OS_DISPLAY_BLEND_CONST_ALPHA         = 2u  /* Constant opacity (0..255) only, ignoring pixel alpha */
} os_display_blend_mode;

/* Declarative per-layer update descriptor (32 B on ILP32 / 40 B on LP64 & LLP64) */
typedef struct os_display_layer_cfg
{
  os_surface           *surface;          /* NULL disables overlay (layer_index >= 1 only) */
  const os_rect        *dirty_rects;      /* Optional CPU dirty rects for cache clean */
  os_rect               dst;              /* Panel destination rect ({x,y,0,0} => surface w x h) */
  uint32_t              dirty_count;      /* 0 => clean full pending CPU dirty band */
  uint32_t              color_key_rgb888; /* Logical 24-bit 0x00RRGGBB (valid iff color_key_enable) */
  os_display_blend_mode blend;            /* Blend mode (0 = PIXEL_ALPHA, zero-init safe) */
  uint8_t               layer_index;      /* 0 = primary scanout, 1..max_layers-1 = overlay (bottom->top) */
  uint8_t               opacity;          /* Constant alpha 0..255 (used by PIXEL_X_CONST / CONST) */
  bool                  color_key_enable; /* True to key out pixels matching color_key_rgb888 */
} os_display_layer_cfg;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_display_layer_cfg) <= 32u,
               "os_display_layer_cfg must fit within 32 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_display_layer_cfg) <= 40u,
               "os_display_layer_cfg must fit within 40 bytes on 64-bit targets");

typedef enum os_display_present_mode
{
  OS_DISPLAY_PRESENT_SYNC  = 0u, /* Double-buffer sync: block until hardware reload */
  OS_DISPLAY_PRESENT_ASYNC = 1u  /* 3-slot software mailbox: queue and return immediately */
} os_display_present_mode;

typedef enum os_display_event_mask
{
  OS_DISPLAY_EV_VSYNC       = 1u << 0, /* Active-end / VSYNC event */
  OS_DISPLAY_EV_RELOAD_DONE = 1u << 1, /* Shadow register reload committed */
  OS_DISPLAY_EV_UNDERRUN    = 1u << 2, /* Pixel FIFO underrun (frame-throttled) */
  OS_DISPLAY_EV_ERROR       = 1u << 3  /* Bus transfer error / controller fault */
} os_display_event_mask;

#define OS_DISPLAY_EV_ALL \
  (OS_DISPLAY_EV_VSYNC | OS_DISPLAY_EV_RELOAD_DONE | \
   OS_DISPLAY_EV_UNDERRUN | OS_DISPLAY_EV_ERROR)

#define OS_DISPLAY_BRIGHTNESS_MAX_PPM UINT32_C(1000000)

typedef struct os_display_listener
{
  void (*on_event)(struct os_display_listener *self, uint32_t events);
} os_display_listener;

/* Immutable panel geometry & capabilities snapshot */
typedef struct os_display_info
{
  uint16_t        width;
  uint16_t        height;
  uint32_t        refresh_mhz;       /* Millihertz, e.g. 60200 = 60.200 Hz */
  uint32_t        pixel_clock_hz;    /* Actual pixel clock in Hz */
  os_pixel_format default_format;
  uint32_t        supported_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t        caps;              /* Bitmask of os_display_caps */
  uint16_t        fb_align_bytes;    /* Required base & stride alignment */
  uint8_t         max_layers;        /* Total hardware layers (1..OS_DISPLAY_MAX_LAYERS_ABI) */
} os_display_info;

/* Dynamic runtime state & counters snapshot */
typedef struct os_display_state
{
  os_display_power_state power;
  uint32_t               brightness_ppm;     /* 0..OS_DISPLAY_BRIGHTNESS_MAX_PPM */
  uint32_t               active_layers_mask; /* Bit i set iff layer i front slot is actively scanning */
  bool                   flip_pending;       /* Any layer flip awaiting hardware shadow reload */
  uint64_t               frame_count;        /* Completed atomic hardware frame commits */
  uint64_t               vsync_count;        /* Cumulative VSYNC / line interrupts */
  uint32_t               underrun_count;     /* Cumulative FIFO underruns */
  uint32_t               tx_error_count;     /* Cumulative bus transfer errors */
  uint32_t               present_drops;      /* Superseded ASYNC mailbox layer updates */
} os_display_state;

_Static_assert(sizeof(os_display_state) <= 48u,
               "os_display_state must fit within 48 bytes");

/* Lifecycle (exclusive single session; close takes deadline for safe scanout drain) */
os_result os_display_open(const os_display_alias *alias, os_display *out);
os_result os_display_open_path(const char *path, os_display *out);
os_result os_display_open_device(const struct os_device_desc *dev,
                                 os_display *out);
os_result os_display_close(os_display disp, os_deadline deadline);
os_result os_display_abort(os_display disp);

/* Static info and dynamic runtime state */
os_result os_display_get_info(os_display disp, os_display_info *out);
os_result os_display_get_state(os_display disp, os_display_state *out);

/* Power & backlight brightness control */
os_result os_display_set_power(os_display disp,
                               os_display_power_state state,
                               os_deadline deadline);
os_result os_display_set_brightness(os_display disp, uint32_t brightness_ppm);

/* Framebuffer alloc / free / writable external wrap / in-use query.
 * - os_display_fb_alloc() sets OS_SURFACE_DEVICE_MANAGED (free via
 *   os_display_fb_free() before os_display_close(); spec == NULL => native).
 * - os_display_fb_wrap() requires OS_MEMORY_ACCESS_RW and initializes lazy
 *   CPU_DIRTY state; wrap immutable ROM/XIP assets via os_surface_wrap_ro().
 * - CPU access uses os_surface_map_cpu* / os_surface_unmap_cpu().
 */
os_result os_display_fb_alloc(os_display disp,
                              const os_surface_spec *spec,
                              os_surface *out_fb);
os_result os_display_fb_free(os_display disp, os_surface *fb);
os_result os_display_fb_wrap(os_display disp,
                             uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_fb);
bool      os_display_fb_in_use(os_display disp, const os_surface *fb);

/* Atomic multi-layer declarative commit & single-layer present convenience.
 * - os_display_commit() atomically updates layers[0..layer_count-1] on one
 *   VSYNC reload while preserving all unlisted layers unchanged.
 * - os_display_present() updates primary layer 0 while preserving overlays.
 * - Both accept OS_SURFACE_DEVICE_MANAGED and OS_SURFACE_EXTERNAL surfaces
 *   only and execute automatic dual row-band D-Cache synchronization.
 */
os_result os_display_commit(os_display disp,
                            const os_display_layer_cfg *layers,
                            uint32_t layer_count,
                            os_display_present_mode mode,
                            os_deadline deadline);
os_result os_display_present(os_display disp,
                             os_surface *fb,
                             const os_rect *dirty_rects,
                             uint32_t dirty_count,
                             os_display_present_mode mode,
                             os_deadline deadline);
os_result os_display_wait_vsync(os_display disp,
                                uint64_t *out_vsync_seq,
                                os_deadline deadline);

/* Intrusive zero-blocking low-level event listener (pass NULL to unregister) */
os_result os_display_set_listener(os_display disp,
                                  os_display_listener *listener,
                                  uint32_t event_mask);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DISPLAY_H */
