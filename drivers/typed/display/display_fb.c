#include <nuttx/config.h>

#include "display_internal.h"

/* =========================================================================
 * Framebuffer Span Matching & Geometry Validation
 * =========================================================================
 */

static inline const os_surface *active_latched_l0(const os_display_dev *d)
{
  if (d->layers == NULL || d->layer_count == 0u)
    {
      return NULL;
    }
  if (fb_slot_valid(&d->layers[0].front))
    {
      return &d->layers[0].front.surf;
    }
  return fb_slot_valid(&d->layers[0].pending) ? &d->layers[0].pending.surf
                                              : NULL;
}

bool display_fb_matches_latched_l0(const os_display_dev *d,
                                   const os_surface *fb)
{
  const os_surface *latched = active_latched_l0(d);

  return latched == NULL ||
         (fb->width == latched->width &&
          fb->height == latched->height &&
          fb->stride_bytes == latched->stride_bytes &&
          fb->format == latched->format);
}

static size_t surface_used_len(const os_surface *s)
{
  if (s == NULL || s->stride_bytes == 0u || s->height == 0u ||
      s->stride_bytes > (UINT32_MAX / (uint32_t)s->height))
    {
      return 0u;
    }

  return (size_t)s->stride_bytes * (size_t)s->height;
}

static size_t surface_span_len(const os_surface *s)
{
  size_t used = surface_used_len(s);

  if (s == NULL)
    {
      return 0u;
    }

  return (size_t)s->size_bytes >= used ? (size_t)s->size_bytes : used;
}

static void try_resolve_fb_dma_span(uint8_t master_id,
                                    const os_surface *fb,
                                    uintptr_t *out_dma_addr,
                                    size_t *out_dma_len)
{
  uintptr_t cpu_addr;
  uintptr_t dma_addr = 0u;
  size_t span_len;
  size_t used_len;

  *out_dma_addr = 0u;
  *out_dma_len = 0u;
  if (fb == NULL || master_id >= OS_DMA_MAX_MASTERS)
    {
      return;
    }

  cpu_addr = os_surface_cpu_addr_uptr(fb);
  span_len = surface_span_len(fb);
  if (cpu_addr == 0u || span_len == 0u)
    {
      return;
    }

  if (os_dma_resolve_range(master_id, cpu_addr, span_len,
                           OS_MEMORY_ACCESS_READ, &dma_addr).code == OS_OK)
    {
      *out_dma_addr = dma_addr;
      *out_dma_len = span_len;
      return;
    }

  used_len = surface_used_len(fb);
  if (used_len != 0u && used_len != span_len &&
      os_dma_resolve_range(master_id, cpu_addr, used_len,
                           OS_MEMORY_ACCESS_READ, &dma_addr).code == OS_OK)
    {
      *out_dma_addr = dma_addr;
      *out_dma_len = used_len;
    }
}

static bool fb_slot_matches(const os_display_layer_slot *slot,
                            const os_surface *fb,
                            uintptr_t fb_dma_addr,
                            size_t fb_dma_len)
{
  uintptr_t slot_cpu;
  uintptr_t fb_cpu;
  size_t slot_len;
  size_t fb_len;

  if (!fb_slot_valid(slot) || fb == NULL)
    {
      return false;
    }

  slot_cpu = os_surface_cpu_addr_uptr(&slot->surf);
  fb_cpu = os_surface_cpu_addr_uptr(fb);
  if (fb_cpu == 0u)
    {
      return false;
    }

  slot_len = surface_span_len(&slot->surf);
  fb_len = surface_span_len(fb);
  if (slot_cpu == fb_cpu ||
      os_typed_spans_overlap(slot_cpu, slot_len, fb_cpu, fb_len))
    {
      return true;
    }

  return fb_dma_addr != 0u && slot->dma_addr != 0u &&
         os_typed_spans_overlap(slot->dma_addr, slot_len,
                                fb_dma_addr, fb_dma_len);
}

static bool fb_in_use_locked(const os_display_dev *d,
                             const os_surface *fb,
                             uintptr_t fb_dma_addr,
                             size_t fb_dma_len)
{
  uint8_t i;

  if (d->layers == NULL)
    {
      return false;
    }

  for (i = 0u; i < d->layer_count; i++)
    {
      if (fb_slot_matches(&d->layers[i].front, fb, fb_dma_addr, fb_dma_len) ||
          fb_slot_matches(&d->layers[i].pending, fb, fb_dma_addr, fb_dma_len) ||
          fb_slot_matches(&d->layers[i].queued, fb, fb_dma_addr, fb_dma_len))
        {
          return true;
        }
    }

  return false;
}

static os_result validate_fb_geometry(const os_display_dev *d,
                                      const os_surface *fb,
                                      uint32_t *out_eff_align)
{
  uintptr_t cpu_addr = 0u;
  uint32_t eff_align;

  if (!fb_is_display_eligible(fb))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if (!os_surface_desc_valid(fb, &cpu_addr, NULL, NULL))
    {
      /* Preserve error-code precedence: cpu_addr == 0, zero geometry,
       * _map_state > RO, or RO without EXTERNAL return OS_INVALID_ARGUMENT;
       * unknown pixel format on an otherwise non-zero descriptor returns
       * OS_UNSUPPORTED.
       */
      if (os_surface_cpu_addr_uptr(fb) != 0u && fb->size_bytes != 0u &&
          fb->stride_bytes != 0u && fb->width != 0u && fb->height != 0u &&
          fb->_map_state <= OS_SURFACE_MAP_STATE_RO &&
          !((fb->flags & OS_SURFACE_READ_ONLY) != 0u &&
            (fb->flags & OS_SURFACE_EXTERNAL) == 0u) &&
          os_pixel_format_bpp(fb->format) == 0u)
        {
          return disp_res(OS_UNSUPPORTED);
        }
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if ((d->info.supported_formats & OS_PIXEL_FMT_BIT(fb->format)) == 0u)
    {
      return disp_res(OS_UNSUPPORTED);
    }
  if (fb->width > d->info.width || fb->height > d->info.height)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  eff_align = os_surface_format_align((uint32_t)d->info.fb_align_bytes,
                                      fb->format);
  if (eff_align == 0u)
    {
      return disp_res(OS_NO_MEMORY);
    }
  if ((cpu_addr % (uintptr_t)eff_align) != 0u ||
      (fb->stride_bytes % eff_align) != 0u)
    {
      return disp_res(OS_ALIGNMENT_ERROR);
    }

  *out_eff_align = eff_align;
  return OS_RESULT_OK;
}

static os_result validate_dirty_rects(const os_surface *fb,
                                      const os_rect *dirty_rects,
                                      uint32_t dirty_count)
{
  uint32_t i;

  if (dirty_count == 0u)
    {
      return OS_RESULT_OK;
    }
  if (dirty_rects == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  for (i = 0u; i < dirty_count; i++)
    {
      const os_rect *r = &dirty_rects[i];
      if (r->width == 0u || r->height == 0u ||
          (uint32_t)r->x + (uint32_t)r->width > (uint32_t)fb->width ||
          (uint32_t)r->y + (uint32_t)r->height > (uint32_t)fb->height)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
    }

  return OS_RESULT_OK;
}

static os_result display_stage_one_layer(os_display_dev *d,
                                         const os_display_layer_cfg *cfg)
{
  os_display_layer_slot *st;
  uint32_t eff_align = 1u;
  uintptr_t dma_addr = 0u;
  uintptr_t pixel_addr = 0u;
  os_rect full_src;
  os_rect resolved_dst;

  if (cfg->layer_index >= 1u &&
      (d->layer_count <= 1u ||
       (d->info.caps & OS_DISPLAY_CAP_OVERLAY) == 0u))
    {
      return disp_res(OS_UNSUPPORTED);
    }
  if (cfg->layer_index >= d->layer_count)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  st = &d->layers[cfg->layer_index].stage;
  if (st->op != (uint8_t)OS_DISPLAY_SLOT_NONE)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->surface == NULL)
    {
      if (cfg->layer_index == 0u || cfg->dirty_count > 0u)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
      st->op = (uint8_t)OS_DISPLAY_SLOT_DISABLE;
      return OS_RESULT_OK;
    }

  if (cfg->blend != OS_DISPLAY_BLEND_PIXEL_ALPHA &&
      cfg->blend != OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA &&
      cfg->blend != OS_DISPLAY_BLEND_CONST_ALPHA)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->layer_index == 0u &&
      (cfg->dst.x != 0u || cfg->dst.y != 0u ||
       cfg->blend != OS_DISPLAY_BLEND_PIXEL_ALPHA ||
       cfg->color_key_enable))
    {
      return disp_res(OS_UNSUPPORTED);
    }

  if (cfg->color_key_enable)
    {
      if (cfg->color_key_rgb888 > 0x00FFFFFFu)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
      if ((d->info.caps & OS_DISPLAY_CAP_COLOR_KEY) == 0u)
        {
          return disp_res(OS_UNSUPPORTED);
        }
    }

  OS_TRY(validate_fb_geometry(d, cfg->surface, &eff_align));
  OS_TRY(validate_dirty_rects(cfg->surface, cfg->dirty_rects,
                              cfg->dirty_count));

  if ((cfg->dst.width == 0u) != (cfg->dst.height == 0u))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  resolved_dst.x = cfg->dst.x;
  resolved_dst.y = cfg->dst.y;
  if (cfg->dst.width == 0u)
    {
      resolved_dst.width = cfg->surface->width;
      resolved_dst.height = cfg->surface->height;
    }
  else
    {
      if (cfg->dst.width != cfg->surface->width ||
          cfg->dst.height != cfg->surface->height)
        {
          return disp_res(OS_UNSUPPORTED);
        }
      resolved_dst.width = cfg->dst.width;
      resolved_dst.height = cfg->dst.height;
    }

  if ((uint32_t)resolved_dst.x + (uint32_t)resolved_dst.width >
        (uint32_t)d->info.width ||
      (uint32_t)resolved_dst.y + (uint32_t)resolved_dst.height >
        (uint32_t)d->info.height)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  full_src.x = 0u;
  full_src.y = 0u;
  full_src.width = cfg->surface->width;
  full_src.height = cfg->surface->height;
  OS_TRY(os_surface_resolve_bus_region(d->hw->dma_master_id,
                                       cfg->surface,
                                       full_src,
                                       eff_align,
                                       false,
                                       OS_DOMAIN_DISPLAY,
                                       &dma_addr,
                                       &pixel_addr));
  (void)pixel_addr;

  st->surf = *cfg->surface;
  st->dma_addr = dma_addr;
  st->dst = resolved_dst;
  st->color_key_rgb888 = cfg->color_key_enable ? cfg->color_key_rgb888 : 0u;
  st->blend = cfg->blend;
  st->op = (uint8_t)OS_DISPLAY_SLOT_ENABLE;
  st->opacity = cfg->opacity;
  st->color_key_enable = cfg->color_key_enable;

  if (d->hw->ops->validate_layer != NULL)
    {
      os_display_layer_hw hw_check;
      display_slot_to_hw(cfg->layer_index, st, &hw_check);
      return disp_norm_res(d->hw->ops->validate_layer(d->hw, &hw_check));
    }

  return OS_RESULT_OK;
}

noinline_function os_result display_stage_and_validate(
  os_display_dev *d,
  const os_display_layer_cfg *layers,
  uint32_t layer_count)
{
  uint32_t i;

  for (i = 0u; i < layer_count; i++)
    {
      OS_TRY(display_stage_one_layer(d, &layers[i]));
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Public Framebuffer Allocation, Wrapping, Free & In-Use Queries
 * =========================================================================
 */

os_result os_display_fb_alloc(os_display disp,
                              const os_surface_spec *spec,
                              os_surface *out_fb)
{
  os_display_dev *d = NULL;
  os_surface_spec resolved;
  os_result res;

  if (out_fb != NULL)
    {
      memset(out_fb, 0, sizeof(*out_fb));
    }
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (out_fb == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(display_acquire_active_op(disp, false, false, NULL, &d));

  resolved.width = (spec != NULL && spec->width != 0u)
                     ? spec->width
                     : d->info.width;
  resolved.height = (spec != NULL && spec->height != 0u)
                      ? spec->height
                      : d->info.height;
  resolved.format = (spec != NULL && (uint32_t)spec->format != 0u)
                      ? spec->format
                      : d->info.default_format;

  if (os_pixel_format_bpp(resolved.format) == 0u ||
      (d->info.supported_formats & OS_PIXEL_FMT_BIT(resolved.format)) == 0u)
    {
      res = disp_res(OS_UNSUPPORTED);
    }
  else if (resolved.width == 0u || resolved.height == 0u ||
           resolved.width > d->info.width || resolved.height > d->info.height)
    {
      res = disp_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      res = os_surface_alloc_for_master(d->hw->dma_master_id,
                                        OS_DMA_ALLOC_LARGE,
                                        d->info.fb_align_bytes,
                                        &resolved,
                                        (uint8_t)OS_SURFACE_DEVICE_MANAGED,
                                        OS_DOMAIN_DISPLAY,
                                        out_fb);
    }

  display_release_active_op(d);
  return res;
}

os_result os_display_fb_wrap(os_display disp,
                             uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_fb)
{
  os_display_dev *d = NULL;
  os_result res;

  if (out_fb != NULL)
    {
      memset(out_fb, 0, sizeof(*out_fb));
    }
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (cpu_addr == NULL || size_bytes == 0u || stride_bytes == 0u ||
      spec == NULL || out_fb == NULL ||
      spec->width == 0u || spec->height == 0u)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(display_acquire_active_op(disp, false, false, NULL, &d));

  if (os_pixel_format_bpp(spec->format) == 0u ||
      (d->info.supported_formats & OS_PIXEL_FMT_BIT(spec->format)) == 0u)
    {
      res = disp_res(OS_UNSUPPORTED);
    }
  else if (spec->width > d->info.width || spec->height > d->info.height)
    {
      res = disp_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      res = os_surface_wrap_for_master(d->hw->dma_master_id,
                                       d->info.fb_align_bytes,
                                       cpu_addr,
                                       size_bytes,
                                       stride_bytes,
                                       spec,
                                       0u,
                                       OS_DOMAIN_DISPLAY,
                                       out_fb);
    }

  display_release_active_op(d);
  return res;
}

bool os_display_fb_in_use(os_display disp, const os_surface *fb)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_dev_sync *sync = NULL;
  os_display_dev *d;
  display_sync_priv *priv;
  irqstate_t rflags = 0u;
  irqstate_t sflags = 0u;
  uint8_t master_id = OS_DMA_MASTER_CPU;
  uintptr_t fb_dma_addr = 0u;
  size_t fb_dma_len = 0u;
  os_typed_waiter *wake;
  bool in_use = false;

  if (fb == NULL || os_surface_cpu_addr_uptr(fb) == 0u)
    {
      return false;
    }

  if (!os_typed_reg_lookup_and_lock(&g_display_reg, disp.v, &slot, &gen,
                                    &sync, &rflags, &sflags))
    {
      return false;
    }

  d = display_from_sync(sync);
  priv = dev_priv(d);
  if (!disp_is_live_locked(priv) ||
      os_typed_session_state_locked(&priv->sync.session) ==
        OS_TYPED_SESS_CLOSED ||
      priv->sync.session.slot != slot ||
      priv->sync.session.generation != gen ||
      d->hw == NULL ||
      priv->sync.session.active_ops == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_display_reg.lock, rflags);
      return false;
    }

  priv->sync.session.active_ops++;
  master_id = d->hw->dma_master_id;
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_display_reg.lock, rflags);

  try_resolve_fb_dma_span(master_id, fb, &fb_dma_addr, &fb_dma_len);

  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  if (disp_is_ready_acq(d) &&
      os_typed_session_state_locked(&priv->sync.session) !=
        OS_TYPED_SESS_CLOSED &&
      priv->sync.session.generation == gen)
    {
      in_use = fb_in_use_locked(d, fb, fb_dma_addr, fb_dma_len);
    }
  wake = os_typed_session_leave_op_locked(&priv->sync.session);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  os_typed_wq_post(wake);
  return in_use;
}

os_result os_display_fb_free(os_display disp, os_surface *fb)
{
  os_typed_dev_sync *sync = NULL;
  os_display_dev *d;
  display_sync_priv *priv;
  irqstate_t flags;
  uintptr_t fb_dma_addr = 0u;
  size_t fb_dma_len = 0u;
  bool in_use;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (!fb_is_display_eligible(fb) || os_surface_cpu_addr_uptr(fb) == 0u)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (fb->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return disp_res(OS_BUSY);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                    display_get_op_lock, OS_DEADLINE_INFINITE,
                                    NULL, &sync));
  d = display_from_sync(sync);
  priv = dev_priv(d);

  if (fb->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      res = disp_res(OS_BUSY);
      goto out_unlock;
    }

  try_resolve_fb_dma_span(d->hw->dma_master_id, fb, &fb_dma_addr, &fb_dma_len);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  in_use = fb_in_use_locked(d, fb, fb_dma_addr, fb_dma_len);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = in_use ? disp_res(OS_BUSY)
               : os_surface_free_internal(fb, OS_DOMAIN_DISPLAY);

out_unlock:
  os_typed_pi_lock_release(&priv->op_lock);
  display_release_active_op(d);
  return res;
}
