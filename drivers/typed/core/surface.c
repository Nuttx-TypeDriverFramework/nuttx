#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <string.h>

/* =========================================================================
 * Row-Band Invariant Helpers (half-open [y0, y1), canonical empty = (0, 0))
 * =========================================================================
 */

static inline bool band_nonempty(uint16_t y0, uint16_t y1)
{
  return y0 < y1;
}

static inline bool band_is_canonical(uint16_t y0, uint16_t y1, uint16_t height)
{
  return (y0 == 0u && y1 == 0u) || (y0 < y1 && y1 <= height);
}

static inline bool bands_overlap(uint16_t a0, uint16_t a1,
                                 uint16_t b0, uint16_t b1)
{
  return a0 < a1 && b0 < b1 && a0 < b1 && b0 < a1;
}

static inline void band_union(uint16_t a0, uint16_t a1,
                              uint16_t b0, uint16_t b1,
                              uint16_t *out0, uint16_t *out1)
{
  if (a0 >= a1)
    {
      *out0 = b0;
      *out1 = b1;
    }
  else if (b0 >= b1)
    {
      *out0 = a0;
      *out1 = a1;
    }
  else
    {
      *out0 = a0 < b0 ? a0 : b0;
      *out1 = a1 > b1 ? a1 : b1;
    }
}

static bool surface_descriptor_valid(const os_surface *s)
{
  uintptr_t base;
  uint32_t bpp;

  if (s == NULL)
    {
      return false;
    }

  if ((s->flags & ~OS_SURFACE_VALID_FLAGS) != 0u ||
      s->_map_state > OS_SURFACE_MAP_STATE_RO)
    {
      return false;
    }

  base = os_surface_cpu_addr_uptr(s);
  bpp = os_pixel_format_bpp(s->format);
  if (base == 0u || bpp == 0u || s->width == 0u || s->height == 0u ||
      s->stride_bytes == 0u || s->size_bytes == 0u)
    {
      return false;
    }

  if (s->stride_bytes < (uint32_t)s->width * bpp ||
      s->stride_bytes > (UINT32_MAX / (uint32_t)s->height) ||
      s->size_bytes < s->stride_bytes * (uint32_t)s->height)
    {
      return false;
    }

  if (!band_is_canonical(s->_cpu_dirty_y0, s->_cpu_dirty_y1, s->height) ||
      !band_is_canonical(s->_hw_dirty_y0, s->_hw_dirty_y1, s->height) ||
      bands_overlap(s->_cpu_dirty_y0, s->_cpu_dirty_y1,
                    s->_hw_dirty_y0, s->_hw_dirty_y1))
    {
      return false;
    }

  return true;
}

static os_result sync_row_band(const os_surface *s,
                               uint16_t y0,
                               uint16_t y1,
                               os_dma_sync_op op,
                               uint8_t domain)
{
  uintptr_t base = os_surface_cpu_addr_uptr(s);
  size_t off;
  size_t len;

  if (y0 >= y1 || y1 > s->height)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  off = (size_t)y0 * (size_t)s->stride_bytes;
  len = (size_t)(y1 - y0) * (size_t)s->stride_bytes;
  if (len == 0u || base > UINTPTR_MAX - off ||
      (base + off) > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  return os_typed_norm_res(os_dma_sync_range(base + off, len, op), domain);
}

static uint32_t surface_align_for_format(uint32_t hw_align_bytes,
                                         os_pixel_format fmt)
{
  uint32_t eff_align = os_surface_effective_align(hw_align_bytes);
  uint32_t nat_align = os_pixel_format_natural_align(fmt);

  if (eff_align == 0u || nat_align == 0u)
    {
      return 0u;
    }

  return nat_align > eff_align ? nat_align : eff_align;
}

/* =========================================================================
 * Backend Alignment, Allocation, Wrapping, and Internal Release
 * =========================================================================
 */

uint32_t os_surface_effective_align(uint32_t hw_align_bytes)
{
  uint32_t align = hw_align_bytes > 1u ? hw_align_bytes : 1u;
  uint32_t cache_line = os_dma_cache_line_bytes();
  uint32_t p = 1u;

  if (cache_line > align)
    {
      align = cache_line;
    }

  if (align <= 1u || (align & (align - 1u)) == 0u)
    {
      return align;
    }

  while (p < align && p <= (UINT32_MAX / 2u))
    {
      p <<= 1u;
    }

  return p >= align ? p : 0u;
}

os_result os_surface_alloc_for_master(uint8_t master_id,
                                      os_dma_alloc_policy policy,
                                      uint16_t hw_align_bytes,
                                      const os_surface_spec *spec,
                                      uint8_t extra_flags,
                                      uint8_t domain,
                                      os_surface *out_surf)
{
  uint32_t bpp;
  uint32_t eff_align;
  uint32_t row_bytes;
  uint32_t stride_bytes;
  uint32_t size_bytes;
  uint8_t *cpu_addr = NULL;
  uintptr_t dma_addr = 0u;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (spec == NULL || out_surf == NULL || master_id >= 64u ||
      spec->width == 0u || spec->height == 0u ||
      (extra_flags & ~(uint8_t)OS_SURFACE_DEVICE_MANAGED) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  bpp = os_pixel_format_bpp(spec->format);
  if (bpp == 0u)
    {
      return os_typed_res(OS_UNSUPPORTED, domain, 0u, 0u);
    }

  eff_align = surface_align_for_format((uint32_t)hw_align_bytes, spec->format);
  row_bytes = (uint32_t)spec->width * bpp;
  if (eff_align == 0u || row_bytes > UINT32_MAX - (eff_align - 1u))
    {
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  stride_bytes = (row_bytes + (eff_align - 1u)) & ~(eff_align - 1u);
  if (stride_bytes > (UINT32_MAX / (uint32_t)spec->height))
    {
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  size_bytes = stride_bytes * (uint32_t)spec->height;

  /* os_dma_alloc() already zero-fills and cleans write-back allocations. */
  res = os_typed_norm_res(
      os_dma_alloc(master_id, policy, (size_t)size_bytes, (size_t)eff_align,
                   &cpu_addr, &dma_addr),
      domain);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (cpu_addr == NULL ||
      ((uintptr_t)cpu_addr % (uintptr_t)eff_align) != 0u ||
      (dma_addr % (uintptr_t)eff_align) != 0u)
    {
      if (cpu_addr != NULL)
        {
          (void)os_dma_free(cpu_addr);
        }

      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  out_surf->_addr.rw = cpu_addr;
  out_surf->size_bytes = size_bytes;
  out_surf->stride_bytes = stride_bytes;
  out_surf->format = spec->format;
  out_surf->width = spec->width;
  out_surf->height = spec->height;
  out_surf->_cpu_dirty_y0 = 0u;
  out_surf->_cpu_dirty_y1 = 0u;
  out_surf->_hw_dirty_y0 = 0u;
  out_surf->_hw_dirty_y1 = 0u;
  out_surf->flags = extra_flags;
  out_surf->_map_state = OS_SURFACE_MAP_STATE_NONE;
  out_surf->_cpu_band_croppable = false;
  return OS_RESULT_OK;
}

os_result os_surface_wrap_for_master(uint8_t master_id,
                                     uint16_t hw_align_bytes,
                                     uint8_t *cpu_addr,
                                     uint32_t size_bytes,
                                     uint32_t stride_bytes,
                                     const os_surface_spec *spec,
                                     uint8_t extra_flags,
                                     uint8_t domain,
                                     os_surface *out_surf)
{
  uint32_t bpp;
  uint32_t eff_align;
  uint32_t used_bytes;
  uintptr_t dma_addr = 0u;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (cpu_addr == NULL || spec == NULL || out_surf == NULL ||
      master_id >= 64u || size_bytes == 0u || stride_bytes == 0u ||
      spec->width == 0u || spec->height == 0u ||
      (extra_flags &
       ~(uint8_t)(OS_SURFACE_EXTERNAL | OS_SURFACE_DEVICE_MANAGED)) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  bpp = os_pixel_format_bpp(spec->format);
  if (bpp == 0u)
    {
      return os_typed_res(OS_UNSUPPORTED, domain, 0u, 0u);
    }

  if (stride_bytes < (uint32_t)spec->width * bpp ||
      stride_bytes > (UINT32_MAX / (uint32_t)spec->height))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  used_bytes = stride_bytes * (uint32_t)spec->height;
  if (size_bytes < used_bytes ||
      (uintptr_t)cpu_addr > UINTPTR_MAX - ((size_t)size_bytes - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  eff_align = surface_align_for_format((uint32_t)hw_align_bytes, spec->format);
  if (eff_align == 0u)
    {
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  if (((uintptr_t)cpu_addr % (uintptr_t)eff_align) != 0u ||
      (stride_bytes % eff_align) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  res = os_typed_norm_res(
      os_dma_resolve_range(master_id, (uintptr_t)cpu_addr, (size_t)size_bytes,
                           OS_MEMORY_ACCESS_RW, &dma_addr),
      domain);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((dma_addr % (uintptr_t)eff_align) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  out_surf->_addr.rw = cpu_addr;
  out_surf->size_bytes = size_bytes;
  out_surf->stride_bytes = stride_bytes;
  out_surf->format = spec->format;
  out_surf->width = spec->width;
  out_surf->height = spec->height;
  out_surf->_cpu_dirty_y0 = 0u;
  out_surf->_cpu_dirty_y1 = spec->height;
  out_surf->_hw_dirty_y0 = 0u;
  out_surf->_hw_dirty_y1 = 0u;
  out_surf->flags = (uint8_t)(OS_SURFACE_EXTERNAL | extra_flags);
  out_surf->_map_state = OS_SURFACE_MAP_STATE_NONE;
  out_surf->_cpu_band_croppable = false;
  return OS_RESULT_OK;
}

os_result os_surface_free_internal(os_surface *s, uint8_t domain)
{
  if (s == NULL || os_surface_cpu_addr_uptr(s) == 0u ||
      (s->flags & ~OS_SURFACE_VALID_FLAGS) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (s->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if ((s->flags & OS_SURFACE_EXTERNAL) == 0u)
    {
      os_result res;

      if ((s->flags & OS_SURFACE_READ_ONLY) != 0u)
        {
          return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
        }

      res = os_dma_free(s->_addr.rw);
      if (res.code != OS_OK)
        {
          return os_typed_norm_res(res, domain);
        }
    }

  memset(s, 0, sizeof(*s));
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend Dual Row-Band Synchronization Primitives
 * =========================================================================
 */

os_result os_surface_prepare_hw_write(os_surface *s,
                                      uint16_t y0,
                                      uint16_t y1,
                                      uint8_t domain)
{
  uint16_t new_h0 = 0u;
  uint16_t new_h1 = 0u;

  if (!surface_descriptor_valid(s) || y0 >= y1 || y1 > s->height)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if ((s->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      return os_typed_res(OS_PERMISSION_DENIED, domain, 0u, 0u);
    }

  if (s->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  band_union(s->_hw_dirty_y0, s->_hw_dirty_y1, y0, y1, &new_h0, &new_h1);
  if (bands_overlap(new_h0, new_h1, s->_cpu_dirty_y0, s->_cpu_dirty_y1))
    {
      os_result res = sync_row_band(s, s->_cpu_dirty_y0, s->_cpu_dirty_y1,
                                    OS_DMA_SYNC_CLEAN_INVALIDATE, domain);
      if (res.code != OS_OK)
        {
          return res;
        }

      s->_cpu_dirty_y0 = 0u;
      s->_cpu_dirty_y1 = 0u;
      s->_cpu_band_croppable = false;
    }

  s->_hw_dirty_y0 = new_h0;
  s->_hw_dirty_y1 = new_h1;
  return OS_RESULT_OK;
}

os_result os_surface_prepare_hw_read(os_surface *s,
                                     uint16_t y0,
                                     uint16_t y1,
                                     uint8_t domain)
{
  if (!surface_descriptor_valid(s) || y0 >= y1 || y1 > s->height)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (s->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (bands_overlap(y0, y1, s->_cpu_dirty_y0, s->_cpu_dirty_y1))
    {
      os_result res = sync_row_band(s, s->_cpu_dirty_y0, s->_cpu_dirty_y1,
                                    OS_DMA_SYNC_CLEAN, domain);
      if (res.code != OS_OK)
        {
          return res;
        }

      s->_cpu_dirty_y0 = 0u;
      s->_cpu_dirty_y1 = 0u;
      s->_cpu_band_croppable = false;
    }

  return OS_RESULT_OK;
}

os_result os_surface_sync_for_cpu_read(os_surface *s,
                                       uint16_t y0,
                                       uint16_t y1,
                                       uint8_t domain)
{
  if (!surface_descriptor_valid(s) || y0 >= y1 || y1 > s->height)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  /* Invalidate full H whenever [y0, y1) overlaps H, even if _map_state == RW. */
  if (bands_overlap(y0, y1, s->_hw_dirty_y0, s->_hw_dirty_y1))
    {
      os_result res = sync_row_band(s, s->_hw_dirty_y0, s->_hw_dirty_y1,
                                    OS_DMA_SYNC_INVALIDATE, domain);
      if (res.code != OS_OK)
        {
          return res;
        }

      s->_hw_dirty_y0 = 0u;
      s->_hw_dirty_y1 = 0u;
    }

  return OS_RESULT_OK;
}

os_result os_surface_clean_cpu_band(os_surface *s,
                                    const os_rect *dirty_rects,
                                    uint32_t dirty_count,
                                    uint32_t coalesce_threshold,
                                    uint8_t domain)
{
  bool c_nonempty;
  os_result res;

  if (!surface_descriptor_valid(s) ||
      (dirty_count > 0u && dirty_rects == NULL))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  c_nonempty = band_nonempty(s->_cpu_dirty_y0, s->_cpu_dirty_y1);
  if (s->_map_state != OS_SURFACE_MAP_STATE_RW && !c_nonempty)
    {
      return OS_RESULT_OK;
    }

  if (s->_cpu_band_croppable && dirty_rects != NULL &&
      dirty_count > 0u && dirty_count <= coalesce_threshold)
    {
      uint32_t i;

      for (i = 0u; i < dirty_count; i++)
        {
          const os_rect *r = &dirty_rects[i];
          if (r->width == 0u || r->height == 0u ||
              (uint32_t)r->x + (uint32_t)r->width > (uint32_t)s->width ||
              (uint32_t)r->y + (uint32_t)r->height > (uint32_t)s->height)
            {
              return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
            }
        }

      for (i = 0u; i < dirty_count; i++)
        {
          uint16_t ry0 = dirty_rects[i].y;
          uint16_t ry1 = (uint16_t)(dirty_rects[i].y + dirty_rects[i].height);
          res = sync_row_band(s, ry0, ry1, OS_DMA_SYNC_CLEAN, domain);
          if (res.code != OS_OK)
            {
              return res;
            }
        }
    }
  else
    {
      uint16_t cy0 = c_nonempty ? s->_cpu_dirty_y0 : 0u;
      uint16_t cy1 = c_nonempty ? s->_cpu_dirty_y1 : s->height;

      res = sync_row_band(s, cy0, cy1, OS_DMA_SYNC_CLEAN, domain);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  if (s->_map_state != OS_SURFACE_MAP_STATE_RW)
    {
      s->_cpu_dirty_y0 = 0u;
      s->_cpu_dirty_y1 = 0u;
      s->_cpu_band_croppable = false;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Standalone Public Surface APIs (OS_DOMAIN_CORE)
 * =========================================================================
 */

os_result os_surface_wrap_ro(const uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_surf)
{
  uint32_t bpp;
  uint32_t used_bytes;
  bool is_writable;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (cpu_addr == NULL || spec == NULL || out_surf == NULL ||
      size_bytes == 0u || stride_bytes == 0u ||
      spec->width == 0u || spec->height == 0u)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  bpp = os_pixel_format_bpp(spec->format);
  if (bpp == 0u)
    {
      return os_core_res(OS_UNSUPPORTED);
    }

  if (stride_bytes < (uint32_t)spec->width * bpp ||
      stride_bytes > (UINT32_MAX / (uint32_t)spec->height))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  used_bytes = stride_bytes * (uint32_t)spec->height;
  if (size_bytes < used_bytes ||
      (uintptr_t)cpu_addr > UINTPTR_MAX - ((size_t)size_bytes - 1u))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  /* Step 1: Hard-gate unmapped pointers, NONE windows, and overflow. */
  res = os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)cpu_addr,
                             (size_t)size_bytes, OS_MEMORY_ACCESS_READ, NULL);
  if (res.code != OS_OK)
    {
      return os_typed_norm_res(res, OS_DOMAIN_CORE);
    }

  /* Step 2: Classify immutable ROM/XIP (permanent CLEAN) vs. writable RAM
   * (lazy CPU_DIRTY [0, height) cleaned once on first hardware read).
   */
  is_writable = (os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)cpu_addr,
                                      (size_t)size_bytes,
                                      OS_MEMORY_ACCESS_WRITE,
                                      NULL).code == OS_OK);

  out_surf->_addr.ro = cpu_addr;
  out_surf->size_bytes = size_bytes;
  out_surf->stride_bytes = stride_bytes;
  out_surf->format = spec->format;
  out_surf->width = spec->width;
  out_surf->height = spec->height;
  out_surf->_cpu_dirty_y0 = 0u;
  out_surf->_cpu_dirty_y1 = is_writable ? spec->height : 0u;
  out_surf->_hw_dirty_y0 = 0u;
  out_surf->_hw_dirty_y1 = 0u;
  out_surf->flags = (uint8_t)(OS_SURFACE_EXTERNAL | OS_SURFACE_READ_ONLY);
  out_surf->_map_state = OS_SURFACE_MAP_STATE_NONE;
  out_surf->_cpu_band_croppable = false;
  return OS_RESULT_OK;
}

os_result os_surface_free(os_surface *surf)
{
  if (surf == NULL || os_surface_cpu_addr_uptr(surf) == 0u ||
      (surf->flags & ~OS_SURFACE_VALID_FLAGS) != 0u)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if ((surf->flags & OS_SURFACE_DEVICE_MANAGED) != 0u)
    {
      return os_core_res(OS_BUSY);
    }

  return os_surface_free_internal(surf, OS_DOMAIN_CORE);
}

os_result os_surface_map_cpu(os_surface *surf,
                             os_surface_map_mode mode,
                             uint8_t **out_ptr)
{
  bool c_empty;

  if (out_ptr != NULL)
    {
      *out_ptr = NULL;
    }

  if (!surface_descriptor_valid(surf) || out_ptr == NULL ||
      (mode != OS_SURFACE_MAP_READ_WRITE &&
       mode != OS_SURFACE_MAP_WRITE_DISCARD))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if ((surf->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      return os_core_res(OS_PERMISSION_DENIED);
    }

  if (surf->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return os_core_res(OS_BUSY);
    }

  if (mode == OS_SURFACE_MAP_READ_WRITE &&
      band_nonempty(surf->_hw_dirty_y0, surf->_hw_dirty_y1))
    {
      os_result res = sync_row_band(surf, surf->_hw_dirty_y0,
                                    surf->_hw_dirty_y1,
                                    OS_DMA_SYNC_INVALIDATE, OS_DOMAIN_CORE);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  c_empty = !band_nonempty(surf->_cpu_dirty_y0, surf->_cpu_dirty_y1);
  surf->_hw_dirty_y0 = 0u;
  surf->_hw_dirty_y1 = 0u;
  surf->_cpu_band_croppable = c_empty || surf->_cpu_band_croppable;
  surf->_cpu_dirty_y0 = 0u;
  surf->_cpu_dirty_y1 = surf->height;
  surf->_map_state = OS_SURFACE_MAP_STATE_RW;
  *out_ptr = surf->_addr.rw;
  return OS_RESULT_OK;
}

os_result os_surface_map_cpu_rect(os_surface *surf,
                                  os_rect rect,
                                  uint8_t **out_base_ptr)
{
  uint16_t ry0;
  uint16_t ry1;
  uint16_t new_c0 = 0u;
  uint16_t new_c1 = 0u;

  if (out_base_ptr != NULL)
    {
      *out_base_ptr = NULL;
    }

  if (!surface_descriptor_valid(surf) || out_base_ptr == NULL ||
      rect.width == 0u || rect.height == 0u ||
      (uint32_t)rect.x + (uint32_t)rect.width > (uint32_t)surf->width ||
      (uint32_t)rect.y + (uint32_t)rect.height > (uint32_t)surf->height)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if ((surf->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      return os_core_res(OS_PERMISSION_DENIED);
    }

  if (surf->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return os_core_res(OS_BUSY);
    }

  ry0 = rect.y;
  ry1 = (uint16_t)(rect.y + rect.height);
  band_union(surf->_cpu_dirty_y0, surf->_cpu_dirty_y1,
             ry0, ry1, &new_c0, &new_c1);

  if (bands_overlap(new_c0, new_c1, surf->_hw_dirty_y0, surf->_hw_dirty_y1))
    {
      os_result res = sync_row_band(surf, surf->_hw_dirty_y0,
                                    surf->_hw_dirty_y1,
                                    OS_DMA_SYNC_INVALIDATE, OS_DOMAIN_CORE);
      if (res.code != OS_OK)
        {
          return res;
        }

      surf->_hw_dirty_y0 = 0u;
      surf->_hw_dirty_y1 = 0u;
    }

  surf->_cpu_dirty_y0 = new_c0;
  surf->_cpu_dirty_y1 = new_c1;
  surf->_cpu_band_croppable = false;
  surf->_map_state = OS_SURFACE_MAP_STATE_RW;
  *out_base_ptr = surf->_addr.rw;
  return OS_RESULT_OK;
}

os_result os_surface_map_cpu_ro(os_surface *surf,
                                const uint8_t **out_ptr)
{
  if (out_ptr != NULL)
    {
      *out_ptr = NULL;
    }

  if (!surface_descriptor_valid(surf) || out_ptr == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (surf->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return os_core_res(OS_BUSY);
    }

  if (band_nonempty(surf->_hw_dirty_y0, surf->_hw_dirty_y1))
    {
      os_result res = sync_row_band(surf, surf->_hw_dirty_y0,
                                    surf->_hw_dirty_y1,
                                    OS_DMA_SYNC_INVALIDATE, OS_DOMAIN_CORE);
      if (res.code != OS_OK)
        {
          return res;
        }

      surf->_hw_dirty_y0 = 0u;
      surf->_hw_dirty_y1 = 0u;
    }

  surf->_map_state = OS_SURFACE_MAP_STATE_RO;
  *out_ptr = (surf->flags & OS_SURFACE_READ_ONLY) != 0u
               ? surf->_addr.ro
               : surf->_addr.rw;
  return OS_RESULT_OK;
}

os_result os_surface_unmap_cpu(os_surface *surf)
{
  if (!surface_descriptor_valid(surf))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (surf->_map_state == OS_SURFACE_MAP_STATE_NONE)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  surf->_map_state = OS_SURFACE_MAP_STATE_NONE;
  return OS_RESULT_OK;
}
