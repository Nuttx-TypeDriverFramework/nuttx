#ifndef __INCLUDE_NUTTX_TYPED_JPEG_H
#define __INCLUDE_NUTTX_TYPED_JPEG_H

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

/* Value-typed generational session handle (4 B) */
typedef struct os_jpeg
{
  uint32_t v; /* (generation << 16) | session_id */
} os_jpeg;

_Static_assert(sizeof(os_jpeg) == 4u, "os_jpeg handle must be 4 bytes");
#define OS_JPEG_INVALID ((os_jpeg){ 0u })

typedef struct os_jpeg_alias
{
  const char *name;
  bool        optional;
} os_jpeg_alias;

/* Chroma subsampling (0 = safe zero-init default 4:2:0 for encode) */
typedef enum os_jpeg_chroma
{
  OS_JPEG_CHROMA_DEFAULT = 0u, /* Encode: 4:2:0; Probe: unknown / non-standard */
  OS_JPEG_CHROMA_420     = 1u, /* YCbCr 4:2:0 (2x2 luma per chroma) */
  OS_JPEG_CHROMA_422     = 2u, /* YCbCr 4:2:2 (2x1 luma per chroma) */
  OS_JPEG_CHROMA_444     = 3u, /* YCbCr 4:4:4 (1x1 luma per chroma) */
  OS_JPEG_CHROMA_GRAY    = 4u  /* Single-component grayscale (Y only) */
} os_jpeg_chroma;

/* Hardware / backend capability flags */
typedef enum os_jpeg_caps
{
  OS_JPEG_CAP_NONE            = 0u,
  OS_JPEG_CAP_DECODE          = 1u << 0,  /* Baseline DCT SOF0 single-scan decode */
  OS_JPEG_CAP_ENCODE          = 1u << 1,  /* Baseline DCT SOF0 encode */
  OS_JPEG_CAP_CHROMA_420      = 1u << 2,
  OS_JPEG_CAP_CHROMA_422      = 1u << 3,
  OS_JPEG_CAP_CHROMA_444      = 1u << 4,
  OS_JPEG_CAP_CHROMA_GRAY     = 1u << 5,
  OS_JPEG_CAP_PROGRESSIVE_DEC = 1u << 6,  /* SOF2 progressive decode */
  OS_JPEG_CAP_MJPEG_AUTO_DHT  = 1u << 7,  /* Auto-inject ISO Annex K DHT */
  OS_JPEG_CAP_RESTART_MARKERS = 1u << 8,  /* DRI / RST0..7 decode */
  OS_JPEG_CAP_DIRECT_RGB_DMA  = 1u << 9,  /* Hardware direct raster RGB DMA */
  OS_JPEG_CAP_SUBRECT_CLIP    = 1u << 10  /* Supports dst_x/dst_y offset & clip_to_dst */
} os_jpeg_caps;

/* Domain-specific diagnostic detail for OS_DOMAIN_JPEG */
typedef enum os_jpeg_error_detail
{
  OS_JPEG_ERR_NONE               = 0u,
  OS_JPEG_ERR_BAD_HEADER         = 1u,  /* Missing SOI or malformed marker/SOS */
  OS_JPEG_ERR_TRUNCATED          = 2u,  /* Premature EOF or missing MCUs */
  OS_JPEG_ERR_PROGRESSIVE        = 3u,  /* SOF2 progressive unsupported by HW */
  OS_JPEG_ERR_UNSUPPORTED_SOF    = 4u,  /* Lossless/arith/12-bit/multi-scan/16b-DQT/CMYK/RGB/4:1:1 */
  OS_JPEG_ERR_DIMENSION_EXCEEDED = 5u,  /* Exceeds hw max or destination/source bounds */
  OS_JPEG_ERR_FORMAT_UNSUPPORTED = 6u,  /* Unsupported os_pixel_format (e.g. A8) */
  OS_JPEG_ERR_SURFACE_READONLY   = 7u,  /* Decode dst is OS_SURFACE_READ_ONLY */
  OS_JPEG_ERR_SURFACE_MAPPED     = 8u,  /* Surface has incompatible CPU mapping */
  OS_JPEG_ERR_OUTPUT_TOO_SMALL   = 9u,  /* Encode dst_cap exhausted */
  OS_JPEG_ERR_INVALID_QUALITY    = 10u, /* Quality > 100 */
  OS_JPEG_ERR_DMA_ERROR          = 11u, /* Bus / DMA transfer error */
  OS_JPEG_ERR_HW_ERROR           = 12u, /* Codec core / table / header-mismatch error */
  OS_JPEG_ERR_ABORT_TIMEOUT      = 13u  /* Engine failed to quiesce; device faulted */
} os_jpeg_error_detail;

static inline os_jpeg_error_detail os_jpeg_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_JPEG
           ? (os_jpeg_error_detail)res.detail
           : OS_JPEG_ERR_NONE;
}

/* Parsed JPEG header metadata from os_jpeg_probe() (20 B) */
typedef struct os_jpeg_image_info
{
  os_jpeg_chroma chroma;           /* 4:2:0/4:2:2/4:4:4/GRAY, or 0 if non-standard */
  uint16_t       width;            /* SOF X pixels (1..65535) */
  uint16_t       height;           /* SOF Y lines  (1..65535) */
  uint16_t       restart_interval; /* DRI MCU interval (0 = disabled) */
  uint8_t        components;       /* SOF Nf (1=Gray, 3=YCbCr, 4=CMYK) */
  uint8_t        precision_bits;   /* SOF sample precision P (8 for baseline) */
  uint8_t        sof_marker;       /* Marker byte (0xC0=SOF0, 0xC2=SOF2, ...) */
  bool           progressive;      /* true for SOF2/SOF6/SOF10/SOF14 */
  bool           has_dht;          /* true if DHT (0xC4) seen before SOS */
  bool           has_dqt;          /* true if DQT (0xDB) seen before SOS */
  bool           has_jfif;         /* true if APP0 "JFIF\0" seen */
  bool           has_exif;         /* true if APP1 "Exif\0\0" seen */
  bool           hw_decodable;     /* true iff target device can decode this image */
} os_jpeg_image_info;

_Static_assert(sizeof(os_jpeg_image_info) <= 20u,
               "os_jpeg_image_info must fit within 20 bytes");

/* Zero-init safe decode options (pass NULL for defaults: (0,0), no clip) */
typedef struct os_jpeg_decode_opts
{
  uint16_t dst_x;       /* Destination X offset in dst surface (must be < dst->width) */
  uint16_t dst_y;       /* Destination Y offset in dst surface (must be < dst->height) */
  bool     clip_to_dst; /* false: require full fit; true: clip right/bottom to dst */
} os_jpeg_decode_opts;

_Static_assert(sizeof(os_jpeg_decode_opts) == 6u,
               "os_jpeg_decode_opts must be 6 bytes");

/* Zero-init safe encode options (pass NULL for defaults: 4:2:0, Q=85, full src).
 * src_rect selects the full src surface ONLY when (x | y | width | height) == 0;
 * partial-zero rectangles (e.g. x=10, width=0) fail with OS_INVALID_ARGUMENT /
 * OS_JPEG_ERR_DIMENSION_EXCEEDED.
 */
typedef struct os_jpeg_encode_opts
{
  os_jpeg_chroma chroma;   /* 0 = OS_JPEG_CHROMA_DEFAULT -> 4:2:0 */
  os_rect        src_rect; /* All zeros = full src surface; else crop sub-rect */
  uint8_t        quality;  /* 0 = default (85); 1..100 valid; > 100 invalid */
} os_jpeg_encode_opts;

_Static_assert(sizeof(os_jpeg_encode_opts) <= 16u,
               "os_jpeg_encode_opts must fit within 16 bytes");

/* Immutable hardware capability snapshot (exact 24 B, zero padding) */
typedef struct os_jpeg_info
{
  uint32_t caps;                    /* Bitmask of os_jpeg_caps */
  uint32_t supported_pixel_formats; /* Bitmask of OS_PIXEL_FMT_BIT(...) */
  uint32_t clock_hz;                /* Live codec core clock in Hz */
  uint32_t mcu_buf_bytes;           /* Diagnostic telemetry: per-slot MCU staging (0 if direct RGB) */
  uint16_t max_width;               /* Max supported image width in pixels */
  uint16_t max_height;              /* Max supported image height in lines */
  uint16_t surface_align_bytes;     /* Effective base & stride alignment for writable surfaces */
  uint16_t src_align_bytes;         /* Minimum hardware alignment for DIRECT_RGB source surfaces (1 if CPU) */
} os_jpeg_info;

_Static_assert(sizeof(os_jpeg_info) == 24u, "os_jpeg_info must be 24 bytes");

/* Dynamic runtime counters and status snapshot (40 B) */
typedef struct os_jpeg_state
{
  uint64_t decode_count;
  uint64_t encode_count;
  uint64_t pixel_count;
  uint32_t error_count;
  uint32_t abort_count;
  uint32_t timeout_count;
  uint16_t open_sessions;
  bool     busy;
  bool     faulted;
} os_jpeg_state;

_Static_assert(sizeof(os_jpeg_state) == 40u, "os_jpeg_state must be 40 bytes");

/* Shared multi-session lifecycle (open/close thread-only; abort ISR-safe) */
os_result os_jpeg_open(const os_jpeg_alias *alias, os_jpeg *out);
os_result os_jpeg_open_path(const char *path, os_jpeg *out);
os_result os_jpeg_open_device(const struct os_device_desc *dev, os_jpeg *out);
os_result os_jpeg_close(os_jpeg jpeg, os_deadline deadline);
os_result os_jpeg_abort(os_jpeg jpeg);

/* Capability & runtime telemetry snapshots (ISR-safe) */
os_result os_jpeg_get_info(os_jpeg jpeg, os_jpeg_info *out);
os_result os_jpeg_get_state(os_jpeg jpeg, os_jpeg_state *out);

/* Standalone writable surface alloc/wrap for headless/no-display boards
 * (release via os_surface_free(); never sets OS_SURFACE_DEVICE_MANAGED).
 * Rejects spec->width == 0, spec->height == 0, spec->format == 0, or any format
 * outside info.supported_pixel_formats (including OS_PIXEL_FMT_A8).
 */
os_result os_jpeg_surface_alloc(os_jpeg jpeg,
                                const os_surface_spec *spec,
                                os_dma_alloc_policy policy,
                                os_surface *out_surf);
os_result os_jpeg_surface_wrap(os_jpeg jpeg,
                               uint8_t *cpu_addr,
                               uint32_t size_bytes,
                               uint32_t stride_bytes,
                               const os_surface_spec *spec,
                               os_surface *out_surf);

/* Pure-C header parser: ISR-safe, zero hardware lock, succeeds even if the
 * device is currently faulted (snapshots d->info under priv->lock and parses
 * src[0..src_len) in < 128 B stack). Succeeds on valid progressive/unsupported
 * SOF headers with hw_decodable=false so callers can inspect dimensions cleanly.
 */
os_result os_jpeg_probe(os_jpeg jpeg,
                        const uint8_t *src,
                        size_t src_len,
                        os_jpeg_image_info *out_info);

/* Decode JPEG bitstream directly into writable os_surface *dst.
 * Automatically maintains dst's dual row-band coherency state:
 *   - MCU_YCBCR backends:
 *     * Full-frame overwrite with H != empty -> os_surface_map_cpu(WRITE_DISCARD)
 *       (skips redundant pre-invalidate; caller's subsequent partial
 *       os_display_present(dirty_rects) MUST cover the decoded frame or pass NULL).
 *     * Full-frame overwrite with H == empty, or any sub-rect -> os_surface_map_cpu_rect()
 *       (0 pre-invalidates when disjoint from H, keeps _cpu_band_croppable = false).
 *   - DIRECT_RGB backends: prepares dst via os_surface_prepare_hw_write() ->
 *     dst transitions to HW_DIRTY, zero CPU cache ops before os_display_present().
 * Alpha channels in ARGB8888/ABGR8888/XRGB8888/XBGR8888/ARGB1555/ARGB4444 are
 * unconditionally written opaque (0xFF / 1 / 0xF).
 */
os_result os_jpeg_decode(os_jpeg jpeg,
                         const uint8_t *src,
                         size_t src_len,
                         os_surface *dst,
                         const os_jpeg_decode_opts *opts,
                         os_deadline deadline);

/* Encode pixel surface os_surface *src into caller bitstream buffer dst[0..dst_cap).
 * Always stores 0 into *out_len on entry (when non-NULL) before validation.
 * NOTE: src is non-const os_surface * (matching os_surface_sync_for_cpu_read()
 * and os_gfx2d_cmd_blit.src) so the framework can lazily synchronize pending
 * HW_DIRTY or CPU_DIRTY row bands on [y0, y1). Rejects _map_state == RW with
 * OS_BUSY / OS_JPEG_ERR_SURFACE_MAPPED; permits _map_state == NONE or RO and
 * immutable OS_SURFACE_READ_ONLY surfaces (os_surface_wrap_ro()).
 * Always trims trailing hardware word-padding so dst[0..*out_len-1] ends cleanly
 * on the exact 0xFF 0xD9 EOI marker.
 */
os_result os_jpeg_encode(os_jpeg jpeg,
                         os_surface *src,
                         uint8_t *dst,
                         size_t dst_cap,
                         size_t *out_len,
                         const os_jpeg_encode_opts *opts,
                         os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_JPEG_H */
