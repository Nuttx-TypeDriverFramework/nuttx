#ifndef __INCLUDE_NUTTX_TYPED_DISPLAY_H
#define __INCLUDE_NUTTX_TYPED_DISPLAY_H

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

typedef enum os_display_pixel_format
{
  OS_DISPLAY_FMT_RGB565   = 1u, /* 16 bpp: R5 G6 B5 */
  OS_DISPLAY_FMT_RGB888   = 2u, /* 24 bpp: B8 G8 R8 tightly packed */
  OS_DISPLAY_FMT_XRGB8888 = 3u, /* 32 bpp: B8 G8 R8 X8 */
  OS_DISPLAY_FMT_ARGB8888 = 4u  /* 32 bpp: B8 G8 R8 A8 */
} os_display_pixel_format;

#define OS_DISPLAY_FMT_BIT(fmt) (UINT32_C(1) << (uint32_t)(fmt))

static inline uint32_t os_display_format_bpp(os_display_pixel_format fmt)
{
  switch (fmt)
    {
      case OS_DISPLAY_FMT_RGB565:
        return 2u;
      case OS_DISPLAY_FMT_RGB888:
        return 3u;
      case OS_DISPLAY_FMT_XRGB8888:
      case OS_DISPLAY_FMT_ARGB8888:
        return 4u;
      default:
        return 0u;
    }
}

typedef enum os_display_power_state
{
  OS_DISPLAY_POWER_OFF     = 0u, /* Backlight off + scanout stopped + clocks gated */
  OS_DISPLAY_POWER_STANDBY = 1u, /* Backlight off, framebuffer state preserved */
  OS_DISPLAY_POWER_ON      = 2u  /* Active scanout + backlight at brightness_ppm */
} os_display_power_state;

typedef enum os_display_caps
{
  OS_DISPLAY_CAP_NONE       = 0u,
  OS_DISPLAY_CAP_HW_SCANOUT = 1u << 0, /* Continuous hardware scanout (e.g. LTDC / eLCDIF) */
  OS_DISPLAY_CAP_VSYNC      = 1u << 1, /* Hardware VSYNC / line interrupt */
  OS_DISPLAY_CAP_DIRTY_RECT = 1u << 2, /* Dirty-rect cache band or partial panel transfer */
  OS_DISPLAY_CAP_BACKLIGHT  = 1u << 3, /* Controllable backlight (PWM or GPIO) */
  OS_DISPLAY_CAP_BL_DIMMING = 1u << 4, /* Continuous PWM brightness dimming */
  OS_DISPLAY_CAP_OVERLAY    = 1u << 5  /* Reserved for Phase 2 multi-layer overlay */
} os_display_caps;

typedef enum os_display_present_mode
{
  OS_DISPLAY_PRESENT_SYNC  = 0u, /* Double-buffer sync: block until hardware reload */
  OS_DISPLAY_PRESENT_ASYNC = 1u  /* 3-slot software mailbox: queue and return immediately */
} os_display_present_mode;

typedef enum os_display_map_mode
{
  OS_DISPLAY_MAP_READ_WRITE    = 0u, /* CPU RW (auto-invalidates if domain == HW_DIRTY) */
  OS_DISPLAY_MAP_WRITE_DISCARD = 1u  /* Full CPU overwrite (skips invalidate) */
} os_display_map_mode;

typedef enum os_display_fb_flags
{
  OS_DISPLAY_FB_OWNED    = 0u,      /* Allocated by os_display_fb_alloc() */
  OS_DISPLAY_FB_EXTERNAL = 1u << 0  /* Imported via os_display_fb_wrap() */
} os_display_fb_flags;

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

typedef struct os_display_rect
{
  uint16_t x;
  uint16_t y;
  uint16_t width;
  uint16_t height;
} os_display_rect;

/* Unified 3-field framebuffer specification shared by fb_alloc and fb_wrap */
typedef struct os_display_fb_spec
{
  uint16_t                width;  /* 0 = panel native width (fb_alloc only) */
  uint16_t                height; /* 0 = panel native height (fb_alloc only) */
  os_display_pixel_format format; /* 0 = panel default format (fb_alloc only) */
} os_display_fb_spec;

/* Value-typed framebuffer descriptor (exact 28 bytes on 32-bit ARM;
 * _domain and _cpu_mapped reuse the 2-byte tail padding for +0 B RAM cost).
 */
typedef struct os_display_fb
{
  uint8_t                *_cpu_addr;    /* Private: acquire via os_display_fb_map_cpu() */
  uintptr_t               _dma_addr;    /* Private: resolved hardware bus address */
  uint32_t                size_bytes;   /* Total allocated/mapped byte size */
  uint32_t                stride_bytes; /* Line stride (multiple of max(cache_line, fb_align)) */
  uint16_t                width;        /* Active pixel width */
  uint16_t                height;       /* Active pixel height */
  os_display_pixel_format format;       /* Pixel format */
  uint8_t                 flags;        /* os_display_fb_flags */
  uint8_t                 _domain;      /* Private: 0=CLEAN, 1=CPU_DIRTY, 2=HW_DIRTY */
  bool                    _cpu_mapped;  /* Private: CPU mapping currently active */
} os_display_fb;

_Static_assert(sizeof(void *) != 4u || sizeof(os_display_fb) <= 28u,
               "os_display_fb must fit within 28 bytes on 32-bit ARM");

/* Immutable panel geometry & capabilities snapshot */
typedef struct os_display_info
{
  uint16_t                width;
  uint16_t                height;
  uint32_t                refresh_mhz;       /* Millihertz, e.g. 60200 = 60.200 Hz */
  uint32_t                pixel_clock_hz;    /* Actual pixel clock in Hz */
  os_display_pixel_format default_format;
  uint32_t                supported_formats; /* Bitmask of OS_DISPLAY_FMT_BIT(...) */
  uint32_t                caps;              /* Bitmask of os_display_caps */
  uint16_t                fb_align_bytes;    /* Required base & stride alignment */
  uint8_t                 max_layers;        /* Total hardware layers (1+ supported) */
} os_display_info;

/* Dynamic runtime state & counters snapshot */
typedef struct os_display_state
{
  os_display_power_state power;
  uint32_t               brightness_ppm; /* 0..OS_DISPLAY_BRIGHTNESS_MAX_PPM */
  bool                   flip_pending;   /* Flip awaiting hardware shadow reload */
  uint64_t               frame_count;    /* Completed hardware frame flips */
  uint64_t               vsync_count;    /* Cumulative VSYNC / line interrupts */
  uint32_t               underrun_count; /* Cumulative FIFO underruns */
  uint32_t               tx_error_count; /* Cumulative bus transfer errors */
  uint32_t               present_drops;  /* Overwritten ASYNC mailbox frames */
} os_display_state;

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

/* Framebuffer alloc / free / external wrap / in-use query (spec == NULL => native) */
os_result os_display_fb_alloc(os_display disp,
                              const os_display_fb_spec *spec,
                              os_display_fb *out_fb);
os_result os_display_fb_free(os_display disp, os_display_fb *fb);
os_result os_display_fb_wrap(os_display disp,
                             uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_display_fb_spec *spec,
                             os_display_fb *out_fb);
bool      os_display_fb_in_use(os_display disp, const os_display_fb *fb);

/* Self-contained CPU write-domain gate (no os_display handle required) */
os_result os_display_fb_map_cpu(os_display_fb *fb,
                                os_display_map_mode mode,
                                uint8_t **out_ptr);
os_result os_display_fb_unmap_cpu(os_display_fb *fb);

/* Tear-free frame presentation & VSYNC pacing (automatic write-domain cache sync) */
os_result os_display_present(os_display disp,
                             os_display_fb *fb,
                             const os_display_rect *dirty_rects,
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
