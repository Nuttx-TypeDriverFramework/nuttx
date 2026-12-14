#include <nuttx/config.h>

#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <string.h>

/* =========================================================================
 * Row-Band & Descriptor Invariant Helpers (half-open [y0, y1), empty=(0,0))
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

static inline bool surface_rect_in_bounds(const os_surface *s, const os_rect *r)
{
  return r->width > 0u && r->height > 0u &&
         (uint32_t)r->x + (uint32_t)r->width <= (uint32_t)s->width &&
         (uint32_t)r->y + (uint32_t)r->height <= (uint32_t)s->height;
}

static inline void surface_clear_cpu_dirty(os_surface *s)
{
  s->_cpu_dirty_y0 = 0u;
  s->_cpu_dirty_y1 = 0u;
  s->_cpu_band_croppable = false;
}

static inline bool band_req_valid(const os_surface *s, uint16_t y0, uint16_t y1)
{
  return os_surface_desc_valid(s, NULL, NULL, NULL) &&
         y0 < y1 && y1 <= s->height;
}

static void surface_init_desc(os_surface *out_surf,
                              uint8_t *rw_addr,
                              const uint8_t *ro_addr,
                              uint32_t size_bytes,
                              uint32_t stride_bytes,
                              const os_surface_spec *spec,
                              uint16_t cpu_dirty_y1,
                              uint8_t flags)
{
  if ((flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      out_surf->_addr.ro = ro_addr;
    }
  else
    {
      out_surf->_addr.rw = rw_addr;
    }

  out_surf->size_bytes = size_bytes;
  out_surf->stride_bytes = stride_bytes;
  out_surf->format = spec->format;
  out_surf->width = spec->width;
  out_surf->height = spec->height;
  out_surf->_cpu_dirty_y0 = 0u;
  out_surf->_cpu_dirty_y1 = cpu_dirty_y1;
  out_surf->_hw_dirty_y0 = 0u;
  out_surf->_hw_dirty_y1 = 0u;
  out_surf->flags = flags;
  out_surf->_map_state = OS_SURFACE_MAP_STATE_NONE;
  out_surf->_cpu_band_croppable = false;
}

static os_result surface_validate_geom(uintptr_t cpu_addr,
                                       uint32_t size_bytes,
                                       uint32_t stride_bytes,
                                       os_pixel_format format,
                                       uint16_t width,
                                       uint16_t height,
                                       uint8_t domain,
                                       uint32_t *out_bpp,
                                       uint32_t *out_used_bytes)
{
  uint32_t bpp;
  uint32_t used_bytes;

  if (cpu_addr == 0u || size_bytes == 0u || stride_bytes == 0u ||
      width == 0u || height == 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  bpp = os_pixel_format_bpp(format);
  if (bpp == 0u)
    {
      return os_typed_res(OS_UNSUPPORTED, domain, 0u, 0u);
    }

  if (stride_bytes < (uint32_t)width * bpp ||
      stride_bytes > (UINT32_MAX / (uint32_t)height))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  used_bytes = stride_bytes * (uint32_t)height;
  if (size_bytes < used_bytes ||
      cpu_addr > UINTPTR_MAX - (uintptr_t)(size_bytes - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (out_bpp != NULL)
    {
      *out_bpp = bpp;
    }

  if (out_used_bytes != NULL)
    {
      *out_used_bytes = used_bytes;
    }

  return OS_RESULT_OK;
}

static os_result surface_validate_wrap_geom(uintptr_t cpu_addr,
                                            uint32_t size_bytes,
                                            uint32_t stride_bytes,
                                            const os_surface_spec *spec,
                                            uint8_t domain)
{
  if (spec == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  return surface_validate_geom(cpu_addr, size_bytes, stride_bytes,
                               spec->format, spec->width, spec->height,
                               domain, NULL, NULL);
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

static os_result surface_invalidate_hw_band(os_surface *s, uint8_t domain)
{
  os_result res = sync_row_band(s, s->_hw_dirty_y0, s->_hw_dirty_y1,
                                OS_DMA_SYNC_INVALIDATE, domain);
  if (res.code == OS_OK)
    {
      s->_hw_dirty_y0 = 0u;
      s->_hw_dirty_y1 = 0u;
    }

  return res;
}

uint32_t os_surface_format_align(uint32_t hw_align_bytes,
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

static os_result surface_check_map_gate(const os_surface *surf,
                                        bool require_writable)
{
  if (os_typed_in_bad_thread_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }
  if (require_writable && (surf->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      return os_core_res(OS_PERMISSION_DENIED);
    }
  if (surf->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return os_core_res(OS_BUSY);
    }
  return OS_RESULT_OK;
}

static os_result surface_free_impl(os_surface *s,
                                   bool allow_dev_managed,
                                   uint8_t domain)
{
  if (s == NULL || os_surface_cpu_addr_uptr(s) == 0u ||
      (s->flags & ~OS_SURFACE_VALID_FLAGS) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }
  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }
  if ((!allow_dev_managed && (s->flags & OS_SURFACE_DEVICE_MANAGED) != 0u) ||
      s->_map_state != OS_SURFACE_MAP_STATE_NONE)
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
      if (res.code != OS_OK) { return os_typed_norm_res(res, domain); }
    }

  memset(s, 0, sizeof(*s));
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend Descriptor Validation, Alignment, Allocation, Wrapping & Release
 * =========================================================================
 */

bool os_surface_desc_valid(const os_surface *s,
                           uintptr_t *out_cpu_base,
                           uint32_t *out_bpp,
                           uint32_t *out_used_bytes)
{
  uintptr_t base;
  uint32_t bpp;
  uint32_t used;

  if (out_cpu_base != NULL) { *out_cpu_base = 0u; }
  if (out_bpp != NULL) { *out_bpp = 0u; }
  if (out_used_bytes != NULL) { *out_used_bytes = 0u; }

  if (s == NULL || (s->flags & ~OS_SURFACE_VALID_FLAGS) != 0u ||
      s->_map_state > OS_SURFACE_MAP_STATE_RO ||
      ((s->flags & OS_SURFACE_READ_ONLY) != 0u &&
       ((s->flags & OS_SURFACE_EXTERNAL) == 0u ||
        s->_map_state == OS_SURFACE_MAP_STATE_RW)))
    {
      return false;
    }

  base = os_surface_cpu_addr_uptr(s);
  if (surface_validate_geom(base, s->size_bytes, s->stride_bytes, s->format,
                            s->width, s->height, OS_DOMAIN_CORE,
                            &bpp, &used).code != OS_OK)
    {
      return false;
    }

  if (!band_is_canonical(s->_cpu_dirty_y0, s->_cpu_dirty_y1, s->height) ||
      !band_is_canonical(s->_hw_dirty_y0, s->_hw_dirty_y1, s->height) ||
      bands_overlap(s->_cpu_dirty_y0, s->_cpu_dirty_y1,
                    s->_hw_dirty_y0, s->_hw_dirty_y1) ||
      (s->_map_state == OS_SURFACE_MAP_STATE_RW &&
       !band_nonempty(s->_cpu_dirty_y0, s->_cpu_dirty_y1)) ||
      (s->_cpu_band_croppable &&
       (s->_cpu_dirty_y0 != 0u || s->_cpu_dirty_y1 != s->height ||
        band_nonempty(s->_hw_dirty_y0, s->_hw_dirty_y1))))
    {
      return false;
    }

  if (out_cpu_base != NULL) { *out_cpu_base = base; }
  if (out_bpp != NULL) { *out_bpp = bpp; }
  if (out_used_bytes != NULL) { *out_used_bytes = used; }
  return true;
}

os_result os_surface_resolve_bus_region(uint8_t master_id,
                                        const os_surface *s,
                                        os_rect region,
                                        uint32_t req_align,
                                        bool is_write,
                                        uint8_t domain,
                                        uintptr_t *out_bus_base,
                                        uintptr_t *out_pixel_addr)
{
  uintptr_t cpu_base = 0u;
  uint32_t bpp = 0u;
  uint32_t used_bytes = 0u;
  uintptr_t bus_base = 0u;
  uintptr_t pixel_addr;
  os_result res;

  if (out_bus_base != NULL) { *out_bus_base = 0u; }
  if (out_pixel_addr != NULL) { *out_pixel_addr = 0u; }
  if (master_id >= OS_DMA_MAX_MASTERS ||
      !os_surface_desc_valid(s, &cpu_base, &bpp, &used_bytes) ||
      !surface_rect_in_bounds(s, &region) ||
      req_align == 0u || out_pixel_addr == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (is_write)
    {
      if ((s->flags & OS_SURFACE_READ_ONLY) != 0u)
        {
          return os_typed_res(OS_PERMISSION_DENIED, domain, 0u, 0u);
        }
      if ((cpu_base % (uintptr_t)req_align) != 0u ||
          (s->stride_bytes % req_align) != 0u)
        {
          return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
        }
    }

  res = os_dma_resolve_range(master_id, cpu_base, (size_t)used_bytes,
                             is_write ? OS_MEMORY_ACCESS_WRITE
                                      : OS_MEMORY_ACCESS_READ,
                             &bus_base);
  if (res.code != OS_OK) { return os_typed_norm_res(res, domain); }

  if (bus_base > UINTPTR_MAX - (uintptr_t)(used_bytes - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }
  if (is_write && (bus_base % (uintptr_t)req_align) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  pixel_addr = bus_base +
               (uintptr_t)region.y * (uintptr_t)s->stride_bytes +
               (uintptr_t)region.x * (uintptr_t)bpp;
  if (!is_write &&
      ((pixel_addr % (uintptr_t)req_align) != 0u ||
       (region.height > 1u && (s->stride_bytes % req_align) != 0u)))
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  if (out_bus_base != NULL) { *out_bus_base = bus_base; }
  *out_pixel_addr = pixel_addr;
  return OS_RESULT_OK;
}

uint32_t os_surface_effective_align(uint32_t hw_align_bytes)
{
  uint32_t align = hw_align_bytes > 1u ? hw_align_bytes : 1u;
  uint32_t cache_line = os_dma_cache_line_bytes();

  return os_typed_next_pow2_u32(cache_line > align ? cache_line : align);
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

  if (out_surf != NULL) { memset(out_surf, 0, sizeof(*out_surf)); }
  if (spec == NULL || out_surf == NULL || master_id >= OS_DMA_MAX_MASTERS ||
      spec->width == 0u || spec->height == 0u ||
      (extra_flags & ~(uint8_t)OS_SURFACE_DEVICE_MANAGED) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  bpp = os_pixel_format_bpp(spec->format);
  if (bpp == 0u) { return os_typed_res(OS_UNSUPPORTED, domain, 0u, 0u); }

  eff_align = os_surface_format_align((uint32_t)hw_align_bytes, spec->format);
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
  if (res.code != OS_OK) { return res; }

  if (cpu_addr == NULL ||
      ((uintptr_t)cpu_addr % (uintptr_t)eff_align) != 0u ||
      (dma_addr % (uintptr_t)eff_align) != 0u)
    {
      if (cpu_addr != NULL) { (void)os_dma_free(cpu_addr); }
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  surface_init_desc(out_surf, cpu_addr, NULL, size_bytes, stride_bytes, spec,
                    0u, extra_flags);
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
  uint32_t eff_align;
  uintptr_t dma_addr = 0u;
  os_result res;

  if (out_surf != NULL) { memset(out_surf, 0, sizeof(*out_surf)); }
  if (out_surf == NULL || master_id >= OS_DMA_MAX_MASTERS ||
      (extra_flags &
       ~(uint8_t)(OS_SURFACE_EXTERNAL | OS_SURFACE_DEVICE_MANAGED)) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = surface_validate_wrap_geom((uintptr_t)cpu_addr, size_bytes,
                                   stride_bytes, spec, domain);
  if (res.code != OS_OK) { return res; }

  eff_align = os_surface_format_align((uint32_t)hw_align_bytes, spec->format);
  if (eff_align == 0u) { return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u); }
  if (((uintptr_t)cpu_addr % (uintptr_t)eff_align) != 0u ||
      (stride_bytes % eff_align) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  res = os_typed_norm_res(
      os_dma_resolve_range(master_id, (uintptr_t)cpu_addr, (size_t)size_bytes,
                           OS_MEMORY_ACCESS_RW, &dma_addr),
      domain);
  if (res.code != OS_OK) { return res; }
  if ((dma_addr % (uintptr_t)eff_align) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  surface_init_desc(out_surf, cpu_addr, NULL, size_bytes, stride_bytes, spec,
                    spec->height, (uint8_t)(OS_SURFACE_EXTERNAL | extra_flags));
  return OS_RESULT_OK;
}

os_result os_surface_free_internal(os_surface *s, uint8_t domain)
{
  return surface_free_impl(s, true, domain);
}

/* =========================================================================
 * Backend Dual Row-Band Synchronization Primitives
 * =========================================================================
 */

os_result os_surface_prepare_hw_write(os_surface *s, uint16_t y0,
                                      uint16_t y1, uint8_t domain)
{
  uint16_t new_h0 = 0u;
  uint16_t new_h1 = 0u;

  if (!band_req_valid(s, y0, y1))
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
      if (res.code != OS_OK) { return res; }
      surface_clear_cpu_dirty(s);
    }

  s->_hw_dirty_y0 = new_h0;
  s->_hw_dirty_y1 = new_h1;
  return OS_RESULT_OK;
}

os_result os_surface_prepare_hw_read(os_surface *s, uint16_t y0,
                                     uint16_t y1, uint8_t domain)
{
  if (!band_req_valid(s, y0, y1))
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
      if (res.code != OS_OK) { return res; }
      surface_clear_cpu_dirty(s);
    }

  return OS_RESULT_OK;
}

os_result os_surface_sync_for_cpu_read(os_surface *s, uint16_t y0,
                                       uint16_t y1, uint8_t domain)
{
  if (!band_req_valid(s, y0, y1))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  /* Invalidate full H whenever [y0, y1) overlaps H, even if _map_state == RW. */
  if (bands_overlap(y0, y1, s->_hw_dirty_y0, s->_hw_dirty_y1))
    {
      return surface_invalidate_hw_band(s, domain);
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

  if (!os_surface_desc_valid(s, NULL, NULL, NULL) ||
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
          if (!surface_rect_in_bounds(s, &dirty_rects[i]))
            {
              return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
            }
        }
      for (i = 0u; i < dirty_count; i++)
        {
          uint16_t ry0 = dirty_rects[i].y;
          uint16_t ry1 = (uint16_t)(dirty_rects[i].y + dirty_rects[i].height);
          res = sync_row_band(s, ry0, ry1, OS_DMA_SYNC_CLEAN, domain);
          if (res.code != OS_OK) { return res; }
        }
    }
  else
    {
      uint16_t cy0 = c_nonempty ? s->_cpu_dirty_y0 : 0u;
      uint16_t cy1 = c_nonempty ? s->_cpu_dirty_y1 : s->height;
      res = sync_row_band(s, cy0, cy1, OS_DMA_SYNC_CLEAN, domain);
      if (res.code != OS_OK) { return res; }
    }

  if (s->_map_state != OS_SURFACE_MAP_STATE_RW) { surface_clear_cpu_dirty(s); }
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
  bool is_writable;
  os_result res;

  if (out_surf != NULL) { memset(out_surf, 0, sizeof(*out_surf)); }
  if (out_surf == NULL) { return os_core_res(OS_INVALID_ARGUMENT); }

  res = surface_validate_wrap_geom((uintptr_t)cpu_addr, size_bytes,
                                   stride_bytes, spec, OS_DOMAIN_CORE);
  if (res.code != OS_OK) { return res; }

  /* Single-lock fast path for writable RAM (lazy CPU_DIRTY [0, height)).
   * Probe READ only on OS_PERMISSION_DENIED to classify immutable ROM/XIP;
   * short-circuit immediately on OS_DMA_UNREACHABLE / OS_UNAVAILABLE / etc.
   */
  res = os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)cpu_addr,
                             (size_t)size_bytes, OS_MEMORY_ACCESS_RW, NULL);
  if (res.code == OS_OK)
    {
      is_writable = true;
    }
  else if (res.code == OS_PERMISSION_DENIED)
    {
      res = os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)cpu_addr,
                                 (size_t)size_bytes, OS_MEMORY_ACCESS_READ,
                                 NULL);
      if (res.code != OS_OK) { return os_typed_norm_res(res, OS_DOMAIN_CORE); }
      is_writable = false;
    }
  else
    {
      return os_typed_norm_res(res, OS_DOMAIN_CORE);
    }

  surface_init_desc(out_surf, NULL, cpu_addr, size_bytes, stride_bytes, spec,
                    is_writable ? spec->height : 0u,
                    (uint8_t)(OS_SURFACE_EXTERNAL | OS_SURFACE_READ_ONLY));
  return OS_RESULT_OK;
}

os_result os_surface_free(os_surface *surf)
{
  return surface_free_impl(surf, false, OS_DOMAIN_CORE);
}

os_result os_surface_map_cpu(os_surface *surf,
                             os_surface_map_mode mode,
                             uint8_t **out_ptr)
{
  bool h_nonempty;
  bool skipped_inv;
  bool c_empty;
  os_result res;

  if (out_ptr != NULL) { *out_ptr = NULL; }
  if (!os_surface_desc_valid(surf, NULL, NULL, NULL) || out_ptr == NULL ||
      (mode != OS_SURFACE_MAP_READ_WRITE &&
       mode != OS_SURFACE_MAP_WRITE_DISCARD))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  res = surface_check_map_gate(surf, true);
  if (res.code != OS_OK) { return res; }

  h_nonempty = band_nonempty(surf->_hw_dirty_y0, surf->_hw_dirty_y1);
  if (mode == OS_SURFACE_MAP_READ_WRITE && h_nonempty)
    {
      res = surface_invalidate_hw_band(surf, OS_DOMAIN_CORE);
      if (res.code != OS_OK) { return res; }
    }

  skipped_inv = (mode == OS_SURFACE_MAP_WRITE_DISCARD) && h_nonempty;
  c_empty = !band_nonempty(surf->_cpu_dirty_y0, surf->_cpu_dirty_y1);
  surf->_hw_dirty_y0 = 0u;
  surf->_hw_dirty_y1 = 0u;
  surf->_cpu_band_croppable =
    !skipped_inv && (c_empty || surf->_cpu_band_croppable);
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
  uint16_t new_c0 = 0u;
  uint16_t new_c1 = 0u;
  os_result res;

  if (out_base_ptr != NULL) { *out_base_ptr = NULL; }
  if (!os_surface_desc_valid(surf, NULL, NULL, NULL) ||
      out_base_ptr == NULL || !surface_rect_in_bounds(surf, &rect))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  res = surface_check_map_gate(surf, true);
  if (res.code != OS_OK) { return res; }

  band_union(surf->_cpu_dirty_y0, surf->_cpu_dirty_y1,
             rect.y, (uint16_t)(rect.y + rect.height), &new_c0, &new_c1);
  if (bands_overlap(new_c0, new_c1, surf->_hw_dirty_y0, surf->_hw_dirty_y1))
    {
      res = surface_invalidate_hw_band(surf, OS_DOMAIN_CORE);
      if (res.code != OS_OK) { return res; }
    }

  surf->_cpu_dirty_y0 = new_c0;
  surf->_cpu_dirty_y1 = new_c1;
  surf->_cpu_band_croppable = false;
  surf->_map_state = OS_SURFACE_MAP_STATE_RW;
  *out_base_ptr = surf->_addr.rw;
  return OS_RESULT_OK;
}

os_result os_surface_map_cpu_ro(os_surface *surf, const uint8_t **out_ptr)
{
  os_result res;

  if (out_ptr != NULL) { *out_ptr = NULL; }
  if (!os_surface_desc_valid(surf, NULL, NULL, NULL) || out_ptr == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  res = surface_check_map_gate(surf, false);
  if (res.code != OS_OK) { return res; }

  if (band_nonempty(surf->_hw_dirty_y0, surf->_hw_dirty_y1))
    {
      res = surface_invalidate_hw_band(surf, OS_DOMAIN_CORE);
      if (res.code != OS_OK) { return res; }
    }

  surf->_map_state = OS_SURFACE_MAP_STATE_RO;
  *out_ptr = (surf->flags & OS_SURFACE_READ_ONLY) != 0u
               ? surf->_addr.ro
               : surf->_addr.rw;
  return OS_RESULT_OK;
}

os_result os_surface_unmap_cpu(os_surface *surf)
{
  if (!os_surface_desc_valid(surf, NULL, NULL, NULL))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }
  if (os_typed_in_bad_thread_context())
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
