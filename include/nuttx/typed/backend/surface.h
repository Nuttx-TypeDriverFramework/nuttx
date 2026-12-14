#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SURFACE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SURFACE_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SURFACE_MAP_STATE_NONE UINT8_C(0)
#define OS_SURFACE_MAP_STATE_RW   UINT8_C(1)
#define OS_SURFACE_MAP_STATE_RO   UINT8_C(2)

#define OS_SURFACE_VALID_FLAGS \
  ((uint8_t)(OS_SURFACE_EXTERNAL | OS_SURFACE_READ_ONLY | \
             OS_SURFACE_DEVICE_MANAGED))

static inline uintptr_t os_surface_cpu_addr_uptr(const os_surface *s)
{
  if (s == NULL)
    {
      return 0u;
    }

  return (s->flags & OS_SURFACE_READ_ONLY) != 0u
           ? (uintptr_t)s->_addr.ro
           : (uintptr_t)s->_addr.rw;
}

#define OS_PIXEL_FMT_KNOWN_MASK \
  ((uint32_t)(OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB8888) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB1555) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB4444) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_A8) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_BGR888) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XBGR8888) | \
              OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ABGR8888)))

/* Compute power-of-two base and stride alignment >= max(hw_align_bytes,
 * os_dma_cache_line_bytes()). Returns 0 on uint32_t overflow.
 */
uint32_t os_surface_effective_align(uint32_t hw_align_bytes);

/* Compute max(os_surface_effective_align(hw_align_bytes),
 * os_pixel_format_natural_align(fmt)). Returns 0 on overflow or unknown fmt.
 */
uint32_t os_surface_format_align(uint32_t hw_align_bytes,
                                 os_pixel_format fmt);

/* Allocate a writable surface for master_id, enforcing
 * max(os_surface_effective_align(hw_align_bytes),
 *     os_pixel_format_natural_align(spec->format))
 * on both base address (CPU & resolved bus address) and stride_bytes.
 * Reuses os_dma_alloc() zero-fill and initial cache clean -> CLEAN state.
 */
os_result os_surface_alloc_for_master(uint8_t master_id,
                                      os_dma_alloc_policy policy,
                                      uint16_t hw_align_bytes,
                                      const os_surface_spec *spec,
                                      uint8_t extra_flags,
                                      uint8_t domain,
                                      os_surface *out_surf);

/* Wrap a caller-owned writable buffer for master_id. Strictly enforces
 * OS_MEMORY_ACCESS_RW and effective + natural pixel alignment on CPU address,
 * resolved bus address, and stride_bytes. Initializes lazy C = [0, height),
 * H = empty, _cpu_band_croppable = false.
 */
os_result os_surface_wrap_for_master(uint8_t master_id,
                                     uint16_t hw_align_bytes,
                                     uint8_t *cpu_addr,
                                     uint32_t size_bytes,
                                     uint32_t stride_bytes,
                                     const os_surface_spec *spec,
                                     uint8_t extra_flags,
                                     uint8_t domain,
                                     os_surface *out_surf);

/* Release surface storage (including OS_SURFACE_DEVICE_MANAGED) after the
 * owning family has verified the surface is idle. Rejects active CPU mappings
 * with OS_BUSY.
 */
os_result os_surface_free_internal(os_surface *s, uint8_t domain);

/* Single source of truth validating os_surface descriptor invariants:
 * flags, _map_state, !(READ_ONLY && !EXTERNAL), non-zero base/format/geometry,
 * stride and size bounds, CPU address wrap-around, and canonical disjoint
 * row bands C and H. Any non-NULL output pointer is cleared on entry and
 * populated on success.
 */
bool os_surface_desc_valid(const os_surface *s,
                           uintptr_t *out_cpu_base,
                           uint32_t *out_bpp,
                           uint32_t *out_used_bytes);

/* Validate surface descriptor and region bounds, enforce alignment against
 * req_align (write: cpu_base, stride_bytes, and bus_base; read: pixel_addr
 * and stride_bytes when region.height > 1), resolve the full surface span for
 * master_id via os_dma_resolve_range(), reject bus_base wrap-around uniformly
 * with OS_INVALID_ARGUMENT, and output optional *out_bus_base and required
 * *out_pixel_addr.
 */
os_result os_surface_resolve_bus_region(uint8_t master_id,
                                        const os_surface *s,
                                        os_rect region,
                                        uint32_t req_align,
                                        bool is_write,
                                        uint8_t domain,
                                        uintptr_t *out_bus_base,
                                        uintptr_t *out_pixel_addr);

/* O(1) dual row-band synchronization helpers. On any os_dma_sync_range()
 * error, neither C, H, nor _cpu_band_croppable is mutated.
 */
os_result os_surface_prepare_hw_write(os_surface *s,
                                      uint16_t y0,
                                      uint16_t y1,
                                      uint8_t domain);
os_result os_surface_prepare_hw_read(os_surface *s,
                                     uint16_t y0,
                                     uint16_t y1,
                                     uint8_t domain);

/* Invalidates the full H band whenever [y0, y1) overlaps H, even when
 * _map_state == OS_SURFACE_MAP_STATE_RW (MIXED state). Leaves C untouched.
 */
os_result os_surface_sync_for_cpu_read(os_surface *s,
                                       uint16_t y0,
                                       uint16_t y1,
                                       uint8_t domain);

/* Cleans pending CPU dirty rows (cropped to dirty_rects only when
 * _cpu_band_croppable is true and 1 <= dirty_count <= coalesce_threshold).
 * Always preserves H; preserves C when _map_state == OS_SURFACE_MAP_STATE_RW.
 */
os_result os_surface_clean_cpu_band(os_surface *s,
                                    const os_rect *dirty_rects,
                                    uint32_t dirty_count,
                                    uint32_t coalesce_threshold,
                                    uint8_t domain);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SURFACE_H */
