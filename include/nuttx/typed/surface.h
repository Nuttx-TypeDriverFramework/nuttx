#ifndef __INCLUDE_NUTTX_TYPED_SURFACE_H
#define __INCLUDE_NUTTX_TYPED_SURFACE_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Self-describing pixel formats defined in explicit memory byte order from
 * lowest to highest address across both little-endian and big-endian ISAs.
 * Packed 16-bpp formats use little-endian byte order in memory (byte-swap
 * when loading/storing as a 16-bit integer on big-endian CPUs).
 */
typedef enum os_pixel_format
{
  OS_PIXEL_FMT_RGB565   = 1u,  /* 16 bpp: [G2:0|B4:0, R4:0|G5:3] (LE 16-bit word) */
  OS_PIXEL_FMT_RGB888   = 2u,  /* 24 bpp: [B8, G8, R8] in memory */
  OS_PIXEL_FMT_XRGB8888 = 3u,  /* 32 bpp: [B8, G8, R8, X8] in memory (X ignored on read) */
  OS_PIXEL_FMT_ARGB8888 = 4u,  /* 32 bpp: [B8, G8, R8, A8] in memory (straight alpha) */
  OS_PIXEL_FMT_ARGB1555 = 5u,  /* 16 bpp: [G2:0|B4:0, A1|R4:0|G4:3] (LE 16-bit word) */
  OS_PIXEL_FMT_ARGB4444 = 6u,  /* 16 bpp: [G3:0|B3:0, A3:0|R3:0] (LE 16-bit word) */
  OS_PIXEL_FMT_A8       = 7u,  /*  8 bpp: [A8] alpha-only coverage mask */
  OS_PIXEL_FMT_BGR888   = 8u,  /* 24 bpp: [R8, G8, B8] in memory */
  OS_PIXEL_FMT_XBGR8888 = 9u,  /* 32 bpp: [R8, G8, B8, X8] in memory (X ignored on read) */
  OS_PIXEL_FMT_ABGR8888 = 10u  /* 32 bpp: [R8, G8, B8, A8] in memory (straight alpha) */
} os_pixel_format;

#define OS_PIXEL_FMT_BIT(fmt) (UINT32_C(1) << (uint32_t)(fmt))

static inline uint32_t os_pixel_format_bpp(os_pixel_format fmt)
{
  switch (fmt)
    {
      case OS_PIXEL_FMT_A8:
        return 1u;
      case OS_PIXEL_FMT_RGB565:
      case OS_PIXEL_FMT_ARGB1555:
      case OS_PIXEL_FMT_ARGB4444:
        return 2u;
      case OS_PIXEL_FMT_RGB888:
      case OS_PIXEL_FMT_BGR888:
        return 3u;
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        return 4u;
      default:
        return 0u;
    }
}

/* Natural per-pixel alignment in bytes: 1 B for 8/24-bpp, 2 B for 16-bpp,
 * 4 B for 32-bpp, and 0 for unknown formats.
 */
static inline uint32_t os_pixel_format_natural_align(os_pixel_format fmt)
{
  switch (fmt)
    {
      case OS_PIXEL_FMT_A8:
      case OS_PIXEL_FMT_RGB888:
      case OS_PIXEL_FMT_BGR888:
        return 1u;
      case OS_PIXEL_FMT_RGB565:
      case OS_PIXEL_FMT_ARGB1555:
      case OS_PIXEL_FMT_ARGB4444:
        return 2u;
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        return 4u;
      default:
        return 0u;
    }
}

static inline bool os_pixel_format_has_alpha(os_pixel_format fmt)
{
  return fmt == OS_PIXEL_FMT_ARGB8888 || fmt == OS_PIXEL_FMT_ABGR8888 ||
         fmt == OS_PIXEL_FMT_ARGB1555 || fmt == OS_PIXEL_FMT_ARGB4444 ||
         fmt == OS_PIXEL_FMT_A8;
}

static inline bool os_pixel_format_is_alpha_only(os_pixel_format fmt)
{
  return fmt == OS_PIXEL_FMT_A8;
}

static inline bool os_pixel_format_is_bgr(os_pixel_format fmt)
{
  return fmt == OS_PIXEL_FMT_BGR888 ||
         fmt == OS_PIXEL_FMT_XBGR8888 ||
         fmt == OS_PIXEL_FMT_ABGR8888;
}

typedef enum os_surface_flags
{
  OS_SURFACE_OWNED          = 0u,      /* Allocated via os_dma_alloc() */
  OS_SURFACE_EXTERNAL       = 1u << 0, /* Caller-owned buffer (wrap / wrap_ro) */
  OS_SURFACE_READ_ONLY      = 1u << 1, /* Immutable source (ROM/XIP/const asset) */
  OS_SURFACE_DEVICE_MANAGED = 1u << 2  /* Owned by async device lifecycle; free via owning family */
} os_surface_flags;

typedef enum os_surface_map_mode
{
  OS_SURFACE_MAP_READ_WRITE    = 0u, /* CPU RW (invalidates pending hardware dirty band) */
  OS_SURFACE_MAP_WRITE_DISCARD = 1u  /* Full-surface CPU overwrite (skips invalidate) */
} os_surface_map_mode;

typedef enum os_surface_domain
{
  OS_SURFACE_DOMAIN_CLEAN     = 0u,
  OS_SURFACE_DOMAIN_CPU_DIRTY = 1u,
  OS_SURFACE_DOMAIN_HW_DIRTY  = 2u,
  OS_SURFACE_DOMAIN_MIXED     = 3u
} os_surface_domain;

typedef struct os_rect
{
  uint16_t x;
  uint16_t y;
  uint16_t width;
  uint16_t height;
} os_rect;

_Static_assert(sizeof(os_rect) == 8u, "os_rect must be 8 bytes");

typedef struct os_surface_spec
{
  uint16_t        width;  /* Active width in pixels (0 = family native default when supported) */
  uint16_t        height; /* Active height in lines (0 = family native default when supported) */
  os_pixel_format format; /* Pixel format (0 = family native default when supported) */
} os_surface_spec;

/* Value-typed cross-family pixel surface descriptor with automatic dual
 * row-band coherency tracking ([_cpu_dirty_y0, _cpu_dirty_y1) disjoint from
 * [_hw_dirty_y0, _hw_dirty_y1)). Hardware bus addresses are resolved per master
 * at submission time via os_dma_resolve_range().
 *
 * SMP Ownership Contract: mutable value-typed os_surface handles (_map_state,
 * _cpu_dirty_y*, _hw_dirty_y*) are strictly single-owner / caller-serialized
 * across map, unmap, dirty-tracking, sync, and display/gfx2d submission calls.
 */
typedef struct os_surface
{
  union
  {
    uint8_t       *rw;
    const uint8_t *ro;
  } _addr;
  uint32_t        size_bytes;
  uint32_t        stride_bytes;
  os_pixel_format format;
  uint16_t        width;
  uint16_t        height;
  uint16_t        _cpu_dirty_y0;
  uint16_t        _cpu_dirty_y1;
  uint16_t        _hw_dirty_y0;
  uint16_t        _hw_dirty_y1;
  uint8_t         flags;               /* os_surface_flags bitmask */
  uint8_t         _map_state;          /* Private: 0=NONE, 1=RW, 2=RO */
  bool            _cpu_band_croppable; /* Private: true only for whole-surface map_cpu() */
} os_surface;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_surface) <= 32u,
               "os_surface must fit within 32 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_surface) <= 40u,
               "os_surface must fit within 40 bytes on 64-bit targets");

static inline os_surface_domain os_surface_domain_get(const os_surface *s)
{
  bool c;
  bool h;

  if (s == NULL)
    {
      return OS_SURFACE_DOMAIN_CLEAN;
    }

  c = s->_cpu_dirty_y0 < s->_cpu_dirty_y1;
  h = s->_hw_dirty_y0 < s->_hw_dirty_y1;
  return (os_surface_domain)((c ? 1u : 0u) | (h ? 2u : 0u));
}

/* Standalone surface APIs report surface-layer errors in OS_DOMAIN_CORE. */

/* Wrap an immutable ROM/XIP/const asset or tightly packed RAM source without
 * allocation. Validates [cpu_addr, cpu_addr + size_bytes) for CPU read access
 * via os_dma_resolve_range(), and classifies non-writable windows as
 * permanently CLEAN vs. writable RAM windows as lazy CPU_DIRTY ([0, height)).
 */
os_result os_surface_wrap_ro(const uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_surf);

/* Release a non-device-managed surface descriptor:
 * - OS_SURFACE_DEVICE_MANAGED -> OS_BUSY (must free via owning family API)
 * - Active CPU mapping -> OS_BUSY
 * - OS_SURFACE_EXTERNAL -> zeroes *surf without calling os_dma_free()
 * - OS_SURFACE_OWNED -> calls os_dma_free() and zeroes *surf
 */
os_result os_surface_free(os_surface *surf);

/* Self-contained CPU write-domain gates (thread-context; no device handle):
 * - Nested map_cpu / map_cpu_rect / map_cpu_ro -> OS_BUSY
 * - map_cpu / map_cpu_rect on OS_SURFACE_READ_ONLY -> OS_PERMISSION_DENIED
 * - unmap_cpu when unmapped -> OS_INVALID_ARGUMENT
 */
os_result os_surface_map_cpu(os_surface *surf,
                             os_surface_map_mode mode,
                             uint8_t **out_ptr);
os_result os_surface_map_cpu_rect(os_surface *surf,
                                  os_rect rect,
                                  uint8_t **out_base_ptr);
os_result os_surface_map_cpu_ro(os_surface *surf,
                                const uint8_t **out_ptr);
os_result os_surface_unmap_cpu(os_surface *surf);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_SURFACE_H */
