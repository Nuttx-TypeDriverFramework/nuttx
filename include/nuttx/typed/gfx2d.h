#ifndef __INCLUDE_NUTTX_TYPED_GFX2D_H
#define __INCLUDE_NUTTX_TYPED_GFX2D_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_gfx2d
{
  uint32_t v; /* (generation << 16) | session_id */
} os_gfx2d;

_Static_assert(sizeof(os_gfx2d) == 4u, "os_gfx2d handle must be 4 bytes");
#define OS_GFX2D_INVALID ((os_gfx2d){ 0u })

typedef struct os_gfx2d_alias
{
  const char *name;
  bool        optional;
} os_gfx2d_alias;

typedef enum os_gfx2d_caps
{
  OS_GFX2D_CAP_NONE        = 0u,
  OS_GFX2D_CAP_FILL        = 1u << 0, /* OS_GFX2D_OP_FILL */
  OS_GFX2D_CAP_FILL_BLEND  = 1u << 1, /* OS_GFX2D_OP_FILL_BLEND (zero FG read BW) */
  OS_GFX2D_CAP_BLIT        = 1u << 2, /* OS_GFX2D_OP_BLIT (same-format copy) */
  OS_GFX2D_CAP_PFC         = 1u << 3, /* OS_GFX2D_OP_BLIT (pixel format conversion) */
  OS_GFX2D_CAP_BLEND       = 1u << 4, /* OS_GFX2D_OP_BLEND (straight SrcOver) */
  OS_GFX2D_CAP_BLEND_BG    = 1u << 5, /* OS_GFX2D_OP_BLEND_BG (zero BG read BW) */
  OS_GFX2D_CAP_MASK_BLEND  = 1u << 6, /* OS_GFX2D_OP_MASK_BLEND (tinted A8 mask) */
  OS_GFX2D_CAP_ALPHA_MOD   = 1u << 7, /* REPLACE / MULTIPLY constant alpha */
  OS_GFX2D_CAP_BYTE_STRIDE = 1u << 8  /* Byte-granular line offsets (stride % bpp != 0) */
} os_gfx2d_caps;

/* 2D raster operation tag (0 is invalid for zero-init safety).
 * All blending uses straight (unpremultiplied) Porter-Duff SrcOver with
 * canonical 32-bit color values 0xAARRGGBB (A=[31:24], R=[23:16], G=[15:8],
 * B=[7:0]). When A_out == 0 (A_fg == 0 && A_bg == 0), output alpha is 0x00
 * and RGB channels are hardware-defined (e.g. 0x00 or 0xFF on saturating
 * hardware dividers). Fixed-point 8-bit arithmetic allows up to +/-1 LSB vs
 * ideal rounded reference (up to +/-2 LSB for two-stage ALPHA_MULTIPLY /
 * MASK_BLEND with opacity < 0xFF due to double truncation).
 */
typedef enum os_gfx2d_op
{
  OS_GFX2D_OP_FILL       = 1u, /* dst[rect] = color */
  OS_GFX2D_OP_FILL_BLEND = 2u, /* dst[rect] = color over bg[bg_xy] */
  OS_GFX2D_OP_BLIT       = 3u, /* dst[rect] = cvt(src[src_xy], alpha_mod) */
  OS_GFX2D_OP_BLEND      = 4u, /* dst[rect] = mod(fg[fg_xy]) over bg[bg_xy] */
  OS_GFX2D_OP_BLEND_BG   = 5u, /* dst[rect] = mod(fg[fg_xy]) over bg_color */
  OS_GFX2D_OP_MASK_BLEND = 6u  /* dst[rect] = (color * mask_a8[mask_xy]) over bg[bg_xy] */
} os_gfx2d_op;

typedef enum os_gfx2d_alpha_mode
{
  OS_GFX2D_ALPHA_PASSTHROUGH = 0u, /* Safe zero-init default: preserve source alpha */
  OS_GFX2D_ALPHA_REPLACE     = 1u, /* Replace source alpha with constant alpha */
  OS_GFX2D_ALPHA_MULTIPLY    = 2u  /* Multiply source alpha by alpha / 255 */
} os_gfx2d_alpha_mode;

typedef enum os_gfx2d_error_detail
{
  OS_GFX2D_ERR_NONE             = 0u,
  OS_GFX2D_ERR_INVALID_OP       = 1u,
  OS_GFX2D_ERR_INVALID_GEOMETRY = 2u,
  OS_GFX2D_ERR_FORMAT_MISMATCH  = 3u,
  OS_GFX2D_ERR_STRIDE_OVERFLOW  = 4u,
  OS_GFX2D_ERR_OVERLAP_HAZARD   = 5u,
  OS_GFX2D_ERR_SURFACE_READONLY = 6u,
  OS_GFX2D_ERR_SURFACE_MAPPED   = 7u,
  OS_GFX2D_ERR_BUS_ERROR        = 8u,
  OS_GFX2D_ERR_CONFIG_ERROR     = 9u,
  OS_GFX2D_ERR_ABORT_TIMEOUT    = 10u
} os_gfx2d_error_detail;

static inline os_gfx2d_error_detail os_gfx2d_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_GFX2D
           ? (os_gfx2d_error_detail)res.detail
           : OS_GFX2D_ERR_NONE;
}

typedef struct os_gfx2d_cmd_fill
{
  uint32_t color_argb8888; /* Canonical 0xAARRGGBB */
} os_gfx2d_cmd_fill;

typedef struct os_gfx2d_cmd_fill_blend
{
  os_surface *bg;             /* Non-NULL; pass dst for in-place overlay */
  uint32_t    color_argb8888; /* A=[31:24] opacity, RGB=[23:0] */
  uint16_t    bg_x;
  uint16_t    bg_y;
} os_gfx2d_cmd_fill_blend;

typedef struct os_gfx2d_cmd_blit
{
  os_surface         *src;        /* Non-NULL color surface (not A8) */
  uint16_t            src_x;
  uint16_t            src_y;
  os_gfx2d_alpha_mode alpha_mode; /* 0 = PASSTHROUGH */
  uint8_t             alpha;      /* 0..255 */
} os_gfx2d_cmd_blit;

typedef struct os_gfx2d_cmd_blend
{
  os_surface         *fg;            /* Non-NULL foreground color surface (not A8) */
  os_surface         *bg;            /* Non-NULL background color surface (pass dst for in-place) */
  uint16_t            fg_x;
  uint16_t            fg_y;
  uint16_t            bg_x;
  uint16_t            bg_y;
  os_gfx2d_alpha_mode fg_alpha_mode; /* 0 = PASSTHROUGH */
  uint8_t             fg_alpha;      /* 0..255 */
} os_gfx2d_cmd_blend;

typedef struct os_gfx2d_cmd_blend_bg
{
  os_surface         *fg;                /* Non-NULL foreground color surface (not A8) */
  uint32_t            bg_color_argb8888; /* Canonical 0xAARRGGBB */
  uint16_t            fg_x;
  uint16_t            fg_y;
  os_gfx2d_alpha_mode fg_alpha_mode;     /* 0 = PASSTHROUGH */
  uint8_t             fg_alpha;          /* 0..255 */
} os_gfx2d_cmd_blend_bg;

typedef struct os_gfx2d_cmd_mask_blend
{
  os_surface *mask;           /* Non-NULL OS_PIXEL_FMT_A8 coverage mask */
  os_surface *bg;             /* Non-NULL background color surface (pass dst for in-place) */
  uint32_t    color_argb8888; /* RGB = ink color, A = global opacity multiplier */
  uint16_t    mask_x;
  uint16_t    mask_y;
  uint16_t    bg_x;
  uint16_t    bg_y;
} os_gfx2d_cmd_mask_blend;

/* Flat algebraic tagged command union (40 B on 32-bit, 56 B on 64-bit targets) */
typedef struct os_gfx2d_cmd
{
  os_gfx2d_op op;
  os_surface *dst;  /* Non-NULL writable destination surface */
  os_rect     rect; /* Destination rectangle (width >= 1, height >= 1) */
  union
  {
    os_gfx2d_cmd_fill       fill;
    os_gfx2d_cmd_fill_blend fill_blend;
    os_gfx2d_cmd_blit       blit;
    os_gfx2d_cmd_blend      blend;
    os_gfx2d_cmd_blend_bg   blend_bg;
    os_gfx2d_cmd_mask_blend mask_blend;
  } u;
} os_gfx2d_cmd;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_gfx2d_cmd) <= 40u,
               "os_gfx2d_cmd must fit within 40 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_gfx2d_cmd) <= 56u,
               "os_gfx2d_cmd must fit within 56 bytes on 64-bit targets");

/* Immutable hardware capability snapshot */
typedef struct os_gfx2d_info
{
  uint32_t caps;                  /* Bitmask of os_gfx2d_caps */
  uint32_t supported_src_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t supported_dst_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t clock_hz;              /* Live accelerator clock in Hz */
  uint32_t max_line_offset_bytes; /* Max (stride - width * bpp); 0 = unlimited */
  uint16_t max_width;             /* Max rect width in pixels */
  uint16_t max_height;            /* Max rect height in lines */
  uint16_t surface_align_bytes;   /* Effective base & stride alignment for writable surfaces */
  uint16_t src_align_bytes;       /* Minimum hardware alignment for source pixels */
  uint8_t  batch_chunk_size;      /* Configured CONFIG_OS_GFX2D_BATCH_CHUNK */
} os_gfx2d_info;

/* Dynamic runtime counters and status snapshot */
typedef struct os_gfx2d_state
{
  uint64_t op_count;
  uint64_t batch_count;
  uint64_t pixel_count;
  uint32_t error_count;
  uint32_t abort_count;
  uint32_t timeout_count;
  uint16_t open_sessions;
  bool     busy;
  bool     faulted;
} os_gfx2d_state;

/* Shared multi-session lifecycle (open/close thread-only; abort ISR-safe) */
os_result os_gfx2d_open(const os_gfx2d_alias *alias, os_gfx2d *out);
os_result os_gfx2d_open_path(const char *path, os_gfx2d *out);
os_result os_gfx2d_open_device(const struct os_device_desc *dev,
                               os_gfx2d *out);
os_result os_gfx2d_close(os_gfx2d gfx, os_deadline deadline);
os_result os_gfx2d_abort(os_gfx2d gfx);

/* Capability & runtime telemetry snapshots (ISR-safe) */
os_result os_gfx2d_get_info(os_gfx2d gfx, os_gfx2d_info *out);
os_result os_gfx2d_get_state(os_gfx2d gfx, os_gfx2d_state *out);

/* Offscreen writable surface alloc/wrap (release via os_surface_free()).
 * Accepts any format in (supported_src_formats | supported_dst_formats) so
 * callers can allocate dynamic RAM alpha-mask atlases (e.g. OS_PIXEL_FMT_A8
 * with OS_DMA_ALLOC_FAST); using a format outside supported_dst_formats as a
 * hardware dst in os_gfx2d_submit_batch() fails with OS_UNSUPPORTED.
 * Surfaces allocated here are plain owned buffers (not OS_SURFACE_DEVICE_MANAGED);
 * device-managed scanout surfaces must be allocated via their owning family.
 */
os_result os_gfx2d_surface_alloc(os_gfx2d gfx,
                                 const os_surface_spec *spec,
                                 os_dma_alloc_policy policy,
                                 os_surface *out_surf);
os_result os_gfx2d_surface_wrap(os_gfx2d gfx,
                                uint8_t *cpu_addr,
                                uint32_t size_bytes,
                                uint32_t stride_bytes,
                                const os_surface_spec *spec,
                                os_surface *out_surf);

/* Single execution engine: atomic upfront validation + ISR-chained sync batch.
 * Callers MUST NOT mutate cmds[0..count-1] while os_gfx2d_submit_batch() is in
 * flight. Passing count == 0 with a valid handle succeeds immediately and
 * stores 0 into *out_completed when non-NULL.
 */
os_result os_gfx2d_submit_batch(os_gfx2d gfx,
                                const os_gfx2d_cmd *cmds,
                                uint32_t count,
                                uint32_t *out_completed,
                                os_deadline deadline);

static inline os_result os_gfx2d_submit(os_gfx2d gfx,
                                        const os_gfx2d_cmd *cmd,
                                        os_deadline deadline)
{
  return os_gfx2d_submit_batch(gfx, cmd, 1u, NULL, deadline);
}

/* 6 static-inline convenience helpers: 1:1 symmetric with os_gfx2d_op */
static inline os_result os_gfx2d_fill(os_gfx2d gfx,
                                      os_surface *dst,
                                      os_rect rect,
                                      uint32_t color_argb8888,
                                      os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_FILL;
  cmd.dst = dst;
  cmd.rect = rect;
  cmd.u.fill.color_argb8888 = color_argb8888;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_fill_blend(os_gfx2d gfx,
                                            os_surface *dst,
                                            os_rect rect,
                                            uint32_t color_argb8888,
                                            os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_FILL_BLEND;
  cmd.dst = dst;
  cmd.rect = rect;
  cmd.u.fill_blend.bg = dst;
  cmd.u.fill_blend.color_argb8888 = color_argb8888;
  cmd.u.fill_blend.bg_x = rect.x;
  cmd.u.fill_blend.bg_y = rect.y;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_blit(os_gfx2d gfx,
                                      os_surface *dst,
                                      uint16_t dst_x,
                                      uint16_t dst_y,
                                      os_surface *src,
                                      os_rect src_rect,
                                      os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_BLIT;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, src_rect.width, src_rect.height };
  cmd.u.blit.src = src;
  cmd.u.blit.src_x = src_rect.x;
  cmd.u.blit.src_y = src_rect.y;
  cmd.u.blit.alpha_mode = OS_GFX2D_ALPHA_PASSTHROUGH;
  cmd.u.blit.alpha = 0xFFu;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_blend(os_gfx2d gfx,
                                       os_surface *dst,
                                       uint16_t dst_x,
                                       uint16_t dst_y,
                                       os_surface *fg,
                                       os_rect fg_rect,
                                       uint8_t opacity,
                                       os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_BLEND;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, fg_rect.width, fg_rect.height };
  cmd.u.blend.fg = fg;
  cmd.u.blend.bg = dst;
  cmd.u.blend.fg_x = fg_rect.x;
  cmd.u.blend.fg_y = fg_rect.y;
  cmd.u.blend.bg_x = dst_x;
  cmd.u.blend.bg_y = dst_y;
  cmd.u.blend.fg_alpha_mode = (opacity == 0xFFu)
                                ? OS_GFX2D_ALPHA_PASSTHROUGH
                                : OS_GFX2D_ALPHA_MULTIPLY;
  cmd.u.blend.fg_alpha = opacity;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_blend_bg(os_gfx2d gfx,
                                          os_surface *dst,
                                          uint16_t dst_x,
                                          uint16_t dst_y,
                                          os_surface *fg,
                                          os_rect fg_rect,
                                          uint32_t bg_color_argb8888,
                                          uint8_t opacity,
                                          os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_BLEND_BG;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, fg_rect.width, fg_rect.height };
  cmd.u.blend_bg.fg = fg;
  cmd.u.blend_bg.bg_color_argb8888 = bg_color_argb8888;
  cmd.u.blend_bg.fg_x = fg_rect.x;
  cmd.u.blend_bg.fg_y = fg_rect.y;
  cmd.u.blend_bg.fg_alpha_mode = (opacity == 0xFFu)
                                   ? OS_GFX2D_ALPHA_PASSTHROUGH
                                   : OS_GFX2D_ALPHA_MULTIPLY;
  cmd.u.blend_bg.fg_alpha = opacity;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

static inline os_result os_gfx2d_draw_mask(os_gfx2d gfx,
                                           os_surface *dst,
                                           uint16_t dst_x,
                                           uint16_t dst_y,
                                           os_surface *mask,
                                           os_rect mask_rect,
                                           uint32_t color_argb8888,
                                           os_deadline deadline)
{
  os_gfx2d_cmd cmd;
  cmd.op = OS_GFX2D_OP_MASK_BLEND;
  cmd.dst = dst;
  cmd.rect = (os_rect){ dst_x, dst_y, mask_rect.width, mask_rect.height };
  cmd.u.mask_blend.mask = mask;
  cmd.u.mask_blend.bg = dst;
  cmd.u.mask_blend.color_argb8888 = color_argb8888;
  cmd.u.mask_blend.mask_x = mask_rect.x;
  cmd.u.mask_blend.mask_y = mask_rect.y;
  cmd.u.mask_blend.bg_x = dst_x;
  cmd.u.mask_blend.bg_y = dst_y;
  return os_gfx2d_submit(gfx, &cmd, deadline);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_GFX2D_H */
