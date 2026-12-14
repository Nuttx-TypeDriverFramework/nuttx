#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/multi_session.h>
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/gfx2d.h>
#include <nuttx/typed/backend/gfx2d_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/gfx2d.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/surface.h>
#include <string.h>

/* Lock hierarchy (strictly monotone across all paths):
 *   gate.msess.lifecycle_lock < gate.gate
 *     < g_gfx2d_reg.reg.lock < gate.msess.lock < backend internal lock
 */

typedef struct gfx2d_sync_priv
{
  os_typed_msess_gate gate;
  os_typed_wait_queue batch_waiters;
  uint16_t            hw_surface_align;
} gfx2d_sync_priv;

typedef struct gfx2d_reg_pending
{
  os_typed_cb_ctx   base;
  os_gfx2d_dev     *d;
  os_gfx2d_backend *backend;
  uint16_t          raw_surf_align;
  uint16_t          raw_src_align;
  uint16_t          eff_align;
} gfx2d_reg_pending;

typedef struct gfx2d_resolved_dst
{
  uintptr_t bus_base;
  uintptr_t pixel_addr;
  uint32_t  stride_bytes;
  uint32_t  bpp;
  uint8_t   format;
} gfx2d_resolved_dst;

typedef struct gfx2d_resolved_src
{
  uintptr_t bus_base;
  uintptr_t pixel_addr;
  uint32_t  stride_bytes;
  uint32_t  bpp;
  uint16_t  sx;
  uint16_t  sy;
  uint8_t   format;
} gfx2d_resolved_src;

typedef struct gfx2d_resolved_cmd
{
  gfx2d_resolved_src fg;
  gfx2d_resolved_src bg;
  uint32_t           color;
  uint8_t            hw_op_code;
  uint8_t            alpha_mode;
  uint8_t            alpha_val;
  bool               has_fg;
  bool               has_bg;
} gfx2d_resolved_cmd;

_Static_assert(sizeof(os_gfx2d) == 4u, "os_gfx2d handle must be 4 bytes");
_Static_assert(offsetof(gfx2d_sync_priv, gate) == 0u,
               "gfx2d_sync_priv.gate must sit at offset 0");
_Static_assert(sizeof(gfx2d_sync_priv) <=
                 sizeof(((struct os_gfx2d_dev *)0)->sync_storage),
               "os_gfx2d_dev.sync_storage too small for gfx2d_sync_priv");
_Static_assert(_Alignof(gfx2d_sync_priv) <= _Alignof(uint64_t),
               "os_gfx2d_dev.sync_storage alignment mismatch");

static os_typed_msess_registry g_gfx2d_reg = OS_TYPED_MSESS_REGISTRY_INIT;

/* =========================================================================
 * Result, Container & Session Helpers
 * =========================================================================
 */

static inline os_result gfx2d_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_GFX2D, 0u, 0u);
}

static inline os_result gfx2d_err(uint16_t code, os_gfx2d_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_GFX2D, 0u, (uint32_t)detail);
}

static inline gfx2d_sync_priv *dev_priv(os_gfx2d_dev *d)
{
  return (gfx2d_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline const gfx2d_sync_priv *dev_priv_const(const os_gfx2d_dev *d)
{
  return (const gfx2d_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_gfx2d_dev *dev_from_msess(os_typed_msess_dev *m)
{
  gfx2d_sync_priv *priv = OS_CONTAINER_OF(m, gfx2d_sync_priv, gate.msess);
  return (os_gfx2d_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_gfx2d_dev, sync_storage));
}

static os_result acquire_session_op(os_gfx2d handle,
                                    bool allow_isr,
                                    os_gfx2d_dev **out_dev,
                                    os_typed_msess_node **out_node,
                                    uint32_t *out_abort_seq)
{
  os_typed_msess_dev *mdev = NULL;
  os_result res;

  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return gfx2d_res(OS_INVALID_CONTEXT);
    }

  res = os_typed_msess_acquire_op(&g_gfx2d_reg, handle.v, OS_DOMAIN_GFX2D,
                                  allow_isr, false, out_abort_seq,
                                  &mdev, out_node);
  if (res.code == OS_OK) { *out_dev = dev_from_msess(mdev); }
  return res;
}

static inline void release_session_op(os_gfx2d_dev *d,
                                      os_typed_msess_node *node)
{
  os_typed_msess_release_op(&dev_priv(d)->gate.msess, node);
}

/* =========================================================================
 * Multi-Session Lifecycle & FIFO Hardware Gate Callbacks
 * =========================================================================
 */

static os_result gfx2d_on_first_open(os_typed_msess_dev *msess,
                                     os_typed_msess_node *first_node)
{
  gfx2d_sync_priv *priv = OS_CONTAINER_OF(msess, gfx2d_sync_priv, gate.msess);
  os_gfx2d_dev *d = dev_from_msess(msess);
  bool faulted;
  irqstate_t flags;
  (void)first_node;

  flags = spin_lock_irqsave(&msess->lock);
  faulted = d->faulted;
  spin_unlock_irqrestore(&msess->lock, flags);

  if (faulted)
    {
      if (d->hw->ops->abort_hw == NULL ||
          os_typed_norm_res(d->hw->ops->abort_hw(d->hw),
                            OS_DOMAIN_GFX2D).code != OS_OK)
        {
          return gfx2d_res(OS_IO_ERROR);
        }
      if (d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }
      flags = spin_lock_irqsave(&msess->lock);
      d->faulted = false;
      spin_unlock_irqrestore(&msess->lock, flags);
    }

  if (d->hw->ops->session_open != NULL)
    {
      os_result res = os_typed_norm_res(d->hw->ops->session_open(d->hw),
                                        OS_DOMAIN_GFX2D);
      if (res.code != OS_OK) { return res; }
    }

  flags = spin_lock_irqsave(&msess->lock);
  os_typed_fifo_gate_init(&priv->gate.gate);
  os_typed_wq_init(&priv->batch_waiters);
  d->chunk_index = 0u;
  d->chunk_len = 0u;
  d->chunk_completed = 0u;
  d->batch_active = false;
  d->batch_hw_running = false;
  d->batch_cancel_req = false;
  d->batch_err = OS_RESULT_OK;
  spin_unlock_irqrestore(&msess->lock, flags);
  return OS_RESULT_OK;
}

static void gfx2d_on_last_close(os_typed_msess_dev *msess)
{
  os_gfx2d_dev *d = dev_from_msess(msess);
  bool need_abort;
  bool abort_ok = true;
  irqstate_t flags;

  flags = spin_lock_irqsave(&msess->lock);
  need_abort = !msess->registered || d->faulted ||
               os_typed_msess_is_quarantined(msess);
  spin_unlock_irqrestore(&msess->lock, flags);

  /* Run abort_hw() (during family reset or faulted state) and fail closed
   * if abort_hw() fails so session_close() does not gate clocks under live
   * hardware DMA and d->faulted / quarantine remain latched.
   */
  if (d->hw != NULL && d->hw->ops != NULL)
    {
      if (need_abort && d->hw->ops->abort_hw != NULL)
        {
          os_result ares = os_typed_norm_res(d->hw->ops->abort_hw(d->hw),
                                             OS_DOMAIN_GFX2D);
          abort_ok = (ares.code == OS_OK);
        }
      if ((!need_abort || abort_ok) && d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }
    }

  flags = spin_lock_irqsave(&msess->lock);
  if (!need_abort || abort_ok)
    {
      d->faulted = false;
      os_typed_msess_set_quarantined(msess, false);
    }
  else
    {
      d->faulted = true;
      if (!msess->registered)
        {
          os_typed_msess_set_quarantined(msess, true);
        }
    }
  d->batch_active = false;
  d->batch_hw_running = false;
  d->batch_cancel_req = false;
  spin_unlock_irqrestore(&msess->lock, flags);
}

static os_typed_waiter *gfx2d_on_abort_session_locked(
  os_typed_msess_dev *msess,
  os_typed_msess_node *node,
  bool *out_need_post)
{
  gfx2d_sync_priv *priv = OS_CONTAINER_OF(msess, gfx2d_sync_priv, gate.msess);
  os_gfx2d_dev *d = dev_from_msess(msess);
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;
  bool was_owner = false;

  *out_need_post = false;
  os_typed_wq_splice(&tail,
                     os_typed_msess_gate_abort_session_locked(&priv->gate,
                                                              node,
                                                              &was_owner));

  if (was_owner && d->batch_active && !d->batch_cancel_req)
    {
      d->batch_cancel_req = true;
      os_typed_wq_splice(&tail,
                         os_typed_wq_harvest_all_locked(
                           &priv->batch_waiters, OS_TYPED_WAIT_CANCELLED));
    }

  return ready;
}

static void gfx2d_on_reset_destroy(os_typed_msess_dev *msess)
{
  gfx2d_sync_priv *priv = OS_CONTAINER_OF(msess, gfx2d_sync_priv, gate.msess);
  os_gfx2d_dev *d = dev_from_msess(msess);
  irqstate_t flags = spin_lock_irqsave(&msess->lock);

  os_typed_fifo_gate_init(&priv->gate.gate);
  os_typed_wq_init(&priv->batch_waiters);
  d->batch_active = false;
  d->batch_hw_running = false;
  d->batch_cancel_req = false;
  if (!os_typed_msess_is_quarantined(msess))
    {
      d->faulted = false;
      if (d->hw != NULL)
        {
          __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
          d->hw = NULL;
        }
    }
  spin_unlock_irqrestore(&msess->lock, flags);
}

static bool gfx2d_needs_reset_close(os_typed_msess_dev *msess)
{
  os_gfx2d_dev *d = dev_from_msess(msess);
  irqstate_t flags = spin_lock_irqsave(&msess->lock);
  bool faulted = d->faulted;

  spin_unlock_irqrestore(&msess->lock, flags);
  return faulted;
}

static const os_typed_msess_ops g_gfx2d_msess_ops =
{
  .on_first_open           = gfx2d_on_first_open,
  .on_last_close           = gfx2d_on_last_close,
  .on_abort_session_locked = gfx2d_on_abort_session_locked,
  .on_reset_destroy        = gfx2d_on_reset_destroy,
  .needs_reset_close       = gfx2d_needs_reset_close,
  .timeout_policy          = OS_TYPED_MSESS_KEEP_CLOSING
};

static os_result gfx2d_gate_check_locked(os_typed_msess_gate *g,
                                         os_typed_msess_node *node,
                                         bool post_grant)
{
  const os_gfx2d_dev *d = dev_from_msess(&g->msess);
  (void)node;
  (void)post_grant;

  if (d->faulted)
    {
      return gfx2d_err(OS_IO_ERROR, OS_GFX2D_ERR_ABORT_TIMEOUT);
    }
  return OS_RESULT_OK;
}

static os_result acquire_hw_owner(os_gfx2d_dev *d,
                                  os_typed_msess_node *node,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  gfx2d_sync_priv *priv = dev_priv(d);
  os_result res = os_typed_msess_gate_acquire(&priv->gate, node,
                                              start_abort_seq, deadline,
                                              OS_DOMAIN_GFX2D,
                                              gfx2d_gate_check_locked);

  if (res.code == OS_CANCELLED || res.code == OS_TIMEOUT)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->gate.msess.lock);
      if (res.code == OS_CANCELLED)
        {
          d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
        }
      else
        {
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
        }
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
    }

  return res;
}

static inline void release_hw_owner(gfx2d_sync_priv *priv)
{
  os_typed_msess_gate_release(&priv->gate);
}

/* =========================================================================
 * Phase 1 Validation, Physical Overlap Proof & Bus Address Resolution
 * =========================================================================
 */

static inline bool fill_blend_is_opaque_fastpath(const os_gfx2d_dev *d,
                                                 uint32_t color_argb8888)
{
  return ((color_argb8888 >> 24) == 0xFFu) &&
         ((d->info.caps & OS_GFX2D_CAP_FILL) != 0u);
}

static os_result check_alpha_mode(const os_gfx2d_dev *d,
                                  os_gfx2d_alpha_mode mode)
{
  if ((unsigned)mode > (unsigned)OS_GFX2D_ALPHA_MULTIPLY)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_CONFIG_ERROR);
    }
  if (mode != OS_GFX2D_ALPHA_PASSTHROUGH &&
      (d->info.caps & OS_GFX2D_CAP_ALPHA_MOD) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_CONFIG_ERROR);
    }
  return OS_RESULT_OK;
}

static os_result check_stride_caps(const os_gfx2d_dev *d,
                                   uint32_t stride_bytes,
                                   uint16_t width,
                                   uint32_t bpp)
{
  uint32_t line_off;

  if ((d->info.caps & OS_GFX2D_CAP_BYTE_STRIDE) == 0u &&
      (stride_bytes % bpp) != 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_STRIDE_OVERFLOW);
    }

  line_off = stride_bytes - (uint32_t)width * bpp;
  if (d->info.max_line_offset_bytes > 0u &&
      line_off > d->info.max_line_offset_bytes)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_STRIDE_OVERFLOW);
    }
  return OS_RESULT_OK;
}

/* Overflow-safe closed-interval physical overlap check on resolved bus
 * addresses. Permits: (1) disjoint linear physical ranges, (2) exact in-place
 * same (pixel_addr, stride, bpp), (3) same surface with 2D-disjoint rects.
 */
static bool src_dst_overlap_safe(const gfx2d_resolved_src *src,
                                 const gfx2d_resolved_dst *dst,
                                 os_rect dst_rect)
{
  size_t len_s = (size_t)(dst_rect.height - 1u) * (size_t)src->stride_bytes +
                 (size_t)dst_rect.width * (size_t)src->bpp;
  size_t len_d = (size_t)(dst_rect.height - 1u) * (size_t)dst->stride_bytes +
                 (size_t)dst_rect.width * (size_t)dst->bpp;
  if (!os_typed_spans_overlap(src->pixel_addr, len_s, dst->pixel_addr, len_d))
    {
      return true;
    }

  if (src->pixel_addr == dst->pixel_addr &&
      src->stride_bytes == dst->stride_bytes && src->bpp == dst->bpp)
    {
      return true;
    }

  if (src->bus_base == dst->bus_base &&
      src->stride_bytes == dst->stride_bytes && src->bpp == dst->bpp)
    {
      uint32_t w = dst_rect.width;
      uint32_t h = dst_rect.height;
      return (uint32_t)src->sx + w <= (uint32_t)dst_rect.x ||
             (uint32_t)dst_rect.x + w <= (uint32_t)src->sx ||
             (uint32_t)src->sy + h <= (uint32_t)dst_rect.y ||
             (uint32_t)dst_rect.y + h <= (uint32_t)src->sy;
    }

  return false;
}

static os_result validate_and_resolve_dst(const os_gfx2d_dev *d,
                                          const os_surface *dst,
                                          os_rect rect,
                                          gfx2d_resolved_dst *out_dst)
{
  uint32_t bpp = 0u;
  uint32_t req;
  os_result res;

  if (!os_surface_desc_valid(dst, NULL, &bpp, NULL))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }
  if ((dst->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      return gfx2d_err(OS_PERMISSION_DENIED, OS_GFX2D_ERR_SURFACE_READONLY);
    }
  if (dst->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return gfx2d_err(OS_BUSY, OS_GFX2D_ERR_SURFACE_MAPPED);
    }
  if ((d->info.supported_dst_formats & OS_PIXEL_FMT_BIT(dst->format)) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
    }
  if (rect.width == 0u || rect.height == 0u ||
      rect.width > d->info.max_width || rect.height > d->info.max_height ||
      (uint32_t)rect.x + (uint32_t)rect.width > (uint32_t)dst->width ||
      (uint32_t)rect.y + (uint32_t)rect.height > (uint32_t)dst->height)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  res = check_stride_caps(d, dst->stride_bytes, rect.width, bpp);
  if (res.code != OS_OK) { return res; }

  req = os_surface_format_align((uint32_t)dev_priv_const(d)->hw_surface_align,
                                dst->format);

  res = os_surface_resolve_bus_region(d->hw->dma_master_id, dst, rect, req,
                                      true, OS_DOMAIN_GFX2D,
                                      &out_dst->bus_base, &out_dst->pixel_addr);
  if (res.code != OS_OK) { return res; }

  out_dst->stride_bytes = dst->stride_bytes;
  out_dst->bpp = bpp;
  out_dst->format = (uint8_t)dst->format;
  return OS_RESULT_OK;
}

static os_result validate_and_resolve_src(const os_gfx2d_dev *d,
                                          const os_surface *src,
                                          uint16_t sx,
                                          uint16_t sy,
                                          uint16_t width,
                                          uint16_t height,
                                          bool expect_a8,
                                          gfx2d_resolved_src *out_src)
{
  uint32_t bpp = 0u;
  uint32_t nat;
  uint32_t req;
  os_rect region = { sx, sy, width, height };
  os_result res;

  if (!os_surface_desc_valid(src, NULL, &bpp, NULL))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }
  /* RO CPU mapping is permitted for source reads; RW mapping is forbidden. */
  if (src->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      return gfx2d_err(OS_BUSY, OS_GFX2D_ERR_SURFACE_MAPPED);
    }
  if (expect_a8 ? (src->format != OS_PIXEL_FMT_A8)
                : os_pixel_format_is_alpha_only(src->format))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_FORMAT_MISMATCH);
    }
  if ((d->info.supported_src_formats & OS_PIXEL_FMT_BIT(src->format)) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
    }
  if ((uint32_t)sx + (uint32_t)width > (uint32_t)src->width ||
      (uint32_t)sy + (uint32_t)height > (uint32_t)src->height)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  res = check_stride_caps(d, src->stride_bytes, width, bpp);
  if (res.code != OS_OK) { return res; }

  nat = os_pixel_format_natural_align(src->format);
  req = ((uint32_t)d->info.src_align_bytes > nat)
          ? (uint32_t)d->info.src_align_bytes : nat;

  res = os_surface_resolve_bus_region(d->hw->dma_master_id, src, region, req,
                                      false, OS_DOMAIN_GFX2D,
                                      &out_src->bus_base, &out_src->pixel_addr);
  if (res.code != OS_OK) { return res; }

  out_src->stride_bytes = src->stride_bytes;
  out_src->bpp = bpp;
  out_src->sx = sx;
  out_src->sy = sy;
  out_src->format = (uint8_t)src->format;
  return OS_RESULT_OK;
}

static os_result resolve_fill_family(const os_gfx2d_dev *d,
                                     const os_gfx2d_cmd *cmd,
                                     const gfx2d_resolved_dst *dst,
                                     gfx2d_resolved_cmd *rc)
{
  os_result res;

  if (cmd->op == OS_GFX2D_OP_FILL)
    {
      if ((d->info.caps & OS_GFX2D_CAP_FILL) == 0u)
        {
          return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
        }
      rc->color = cmd->u.fill.color_argb8888;
      return OS_RESULT_OK;
    }

  if ((d->info.caps & OS_GFX2D_CAP_FILL_BLEND) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
    }

  res = validate_and_resolve_src(d, cmd->u.fill_blend.bg,
                                 cmd->u.fill_blend.bg_x, cmd->u.fill_blend.bg_y,
                                 cmd->rect.width, cmd->rect.height,
                                 false, &rc->bg);
  if (res.code != OS_OK) { return res; }
  if (!src_dst_overlap_safe(&rc->bg, dst, cmd->rect))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
    }

  rc->color = cmd->u.fill_blend.color_argb8888;
  if (fill_blend_is_opaque_fastpath(d, rc->color))
    {
      rc->hw_op_code = (uint8_t)OS_GFX2D_OP_FILL;
    }
  else
    {
      rc->has_bg = true;
    }
  return OS_RESULT_OK;
}

static os_result resolve_blit_op(const os_gfx2d_dev *d,
                                 const os_gfx2d_cmd *cmd,
                                 const gfx2d_resolved_dst *dst,
                                 gfx2d_resolved_cmd *rc)
{
  os_result res = check_alpha_mode(d, cmd->u.blit.alpha_mode);
  if (res.code != OS_OK) { return res; }

  res = validate_and_resolve_src(d, cmd->u.blit.src,
                                 cmd->u.blit.src_x, cmd->u.blit.src_y,
                                 cmd->rect.width, cmd->rect.height,
                                 false, &rc->fg);
  if (res.code != OS_OK) { return res; }

  if (cmd->u.blit.src->format == cmd->dst->format)
    {
      if ((d->info.caps & OS_GFX2D_CAP_BLIT) == 0u)
        {
          return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
        }
    }
  else if ((d->info.caps & OS_GFX2D_CAP_PFC) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
    }

  if (!src_dst_overlap_safe(&rc->fg, dst, cmd->rect))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
    }

  rc->has_fg = true;
  rc->alpha_mode = (uint8_t)cmd->u.blit.alpha_mode;
  rc->alpha_val = cmd->u.blit.alpha;
  return OS_RESULT_OK;
}

static os_result resolve_blend_family(const os_gfx2d_dev *d,
                                      const os_gfx2d_cmd *cmd,
                                      const gfx2d_resolved_dst *dst,
                                      gfx2d_resolved_cmd *rc)
{
  const os_surface *fg_surf;
  const os_surface *bg_surf = NULL;
  uint16_t fg_x;
  uint16_t fg_y;
  uint16_t bg_x = 0u;
  uint16_t bg_y = 0u;
  uint32_t req_cap;
  os_gfx2d_alpha_mode raw_alpha = OS_GFX2D_ALPHA_PASSTHROUGH;
  bool expect_a8 = false;
  os_result res;

  if (cmd->op == OS_GFX2D_OP_BLEND)
    {
      req_cap = OS_GFX2D_CAP_BLEND;
      fg_surf = cmd->u.blend.fg; fg_x = cmd->u.blend.fg_x; fg_y = cmd->u.blend.fg_y;
      bg_surf = cmd->u.blend.bg; bg_x = cmd->u.blend.bg_x; bg_y = cmd->u.blend.bg_y;
      raw_alpha = cmd->u.blend.fg_alpha_mode;
      rc->alpha_val = cmd->u.blend.fg_alpha;
    }
  else if (cmd->op == OS_GFX2D_OP_BLEND_BG)
    {
      req_cap = OS_GFX2D_CAP_BLEND_BG;
      fg_surf = cmd->u.blend_bg.fg; fg_x = cmd->u.blend_bg.fg_x; fg_y = cmd->u.blend_bg.fg_y;
      rc->color = cmd->u.blend_bg.bg_color_argb8888;
      raw_alpha = cmd->u.blend_bg.fg_alpha_mode;
      rc->alpha_val = cmd->u.blend_bg.fg_alpha;
    }
  else
    {
      req_cap = OS_GFX2D_CAP_MASK_BLEND;
      expect_a8 = true;
      fg_surf = cmd->u.mask_blend.mask; fg_x = cmd->u.mask_blend.mask_x; fg_y = cmd->u.mask_blend.mask_y;
      bg_surf = cmd->u.mask_blend.bg; bg_x = cmd->u.mask_blend.bg_x; bg_y = cmd->u.mask_blend.bg_y;
      rc->color = cmd->u.mask_blend.color_argb8888;
    }

  if ((d->info.caps & req_cap) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
    }
  if (!expect_a8)
    {
      res = check_alpha_mode(d, raw_alpha);
      if (res.code != OS_OK) { return res; }
      rc->alpha_mode = (uint8_t)raw_alpha;
    }

  res = validate_and_resolve_src(d, fg_surf, fg_x, fg_y,
                                 cmd->rect.width, cmd->rect.height,
                                 expect_a8, &rc->fg);
  if (res.code != OS_OK) { return res; }

  if (cmd->op != OS_GFX2D_OP_BLEND_BG)
    {
      res = validate_and_resolve_src(d, bg_surf, bg_x, bg_y,
                                     cmd->rect.width, cmd->rect.height,
                                     false, &rc->bg);
      if (res.code != OS_OK) { return res; }
      rc->has_bg = true;
    }

  if (!src_dst_overlap_safe(&rc->fg, dst, cmd->rect) ||
      (rc->has_bg && !src_dst_overlap_safe(&rc->bg, dst, cmd->rect)))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
    }

  rc->has_fg = true;
  return OS_RESULT_OK;
}

static os_result validate_and_resolve_cmd(const os_gfx2d_dev *d,
                                          const os_gfx2d_cmd *cmd,
                                          os_gfx2d_hw_op *out_hw_op)
{
  gfx2d_resolved_dst dst;
  gfx2d_resolved_cmd rc;
  os_result res;

  if (cmd->op < OS_GFX2D_OP_FILL || cmd->op > OS_GFX2D_OP_MASK_BLEND)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_OP);
    }

  res = validate_and_resolve_dst(d, cmd->dst, cmd->rect, &dst);
  if (res.code != OS_OK) { return res; }

  memset(&rc, 0, sizeof(rc));
  rc.hw_op_code = (uint8_t)cmd->op;
  rc.alpha_mode = (uint8_t)OS_GFX2D_ALPHA_PASSTHROUGH;
  rc.alpha_val = 0xFFu;

  if (cmd->op == OS_GFX2D_OP_FILL || cmd->op == OS_GFX2D_OP_FILL_BLEND)
    {
      res = resolve_fill_family(d, cmd, &dst, &rc);
    }
  else if (cmd->op == OS_GFX2D_OP_BLIT)
    {
      res = resolve_blit_op(d, cmd, &dst, &rc);
    }
  else
    {
      res = resolve_blend_family(d, cmd, &dst, &rc);
    }

  if (res.code != OS_OK) { return res; }

  if (out_hw_op != NULL)
    {
      out_hw_op->dst_addr = dst.pixel_addr;
      out_hw_op->fg_addr = rc.has_fg ? rc.fg.pixel_addr : (uintptr_t)0u;
      out_hw_op->bg_addr = rc.has_bg ? rc.bg.pixel_addr : (uintptr_t)0u;
      out_hw_op->color_argb8888 = rc.color;
      out_hw_op->dst_stride_bytes = dst.stride_bytes;
      out_hw_op->fg_stride_bytes = rc.has_fg ? rc.fg.stride_bytes : 0u;
      out_hw_op->bg_stride_bytes = rc.has_bg ? rc.bg.stride_bytes : 0u;
      out_hw_op->width = cmd->rect.width;
      out_hw_op->height = cmd->rect.height;
      out_hw_op->op = rc.hw_op_code;
      out_hw_op->dst_format = dst.format;
      out_hw_op->fg_format = rc.has_fg ? rc.fg.format : 0u;
      out_hw_op->bg_format = rc.has_bg ? rc.bg.format : 0u;
      out_hw_op->fg_alpha_mode = rc.alpha_mode;
      out_hw_op->fg_alpha = rc.alpha_val;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Phase 2 Two-Pass Cache Coherency (Pass A: dst write, Pass B: src read)
 * =========================================================================
 */

static os_result prepare_src_pair_read(os_surface *s0, uint16_t y0,
                                       os_surface *s1, uint16_t y1,
                                       uint16_t h)
{
  os_result res;

  if (s0 != NULL)
    {
      res = os_surface_prepare_hw_read(s0, y0, (uint16_t)(y0 + h), OS_DOMAIN_GFX2D);
      if (res.code != OS_OK) { return res; }
    }
  if (s1 != NULL)
    {
      res = os_surface_prepare_hw_read(s1, y1, (uint16_t)(y1 + h), OS_DOMAIN_GFX2D);
      if (res.code != OS_OK) { return res; }
    }
  return OS_RESULT_OK;
}

static os_result sync_batch_surfaces(const os_gfx2d_dev *d,
                                     const os_gfx2d_cmd *cmds,
                                     uint32_t count)
{
  uint32_t idx;
  os_result res;

  /* Pass A: clean+invalidate any overlapping CPU dirty bands on destinations */
  for (idx = 0u; idx < count; idx++)
    {
      uint16_t row0 = cmds[idx].rect.y;
      res = os_surface_prepare_hw_write(cmds[idx].dst, row0,
                                        (uint16_t)(row0 + cmds[idx].rect.height),
                                        OS_DOMAIN_GFX2D);
      if (res.code != OS_OK) { return res; }
    }

  /* Pass B: clean any remaining overlapping CPU dirty bands on read sources */
  for (idx = 0u; idx < count; idx++)
    {
      const os_gfx2d_cmd *cmd = &cmds[idx];
      uint16_t h = cmd->rect.height;

      switch (cmd->op)
        {
          case OS_GFX2D_OP_FILL:
            res = OS_RESULT_OK;
            break;
          case OS_GFX2D_OP_FILL_BLEND:
            res = fill_blend_is_opaque_fastpath(d, cmd->u.fill_blend.color_argb8888)
                    ? OS_RESULT_OK
                    : prepare_src_pair_read(cmd->u.fill_blend.bg,
                                            cmd->u.fill_blend.bg_y, NULL, 0u, h);
            break;
          case OS_GFX2D_OP_BLIT:
            res = prepare_src_pair_read(cmd->u.blit.src, cmd->u.blit.src_y,
                                        NULL, 0u, h);
            break;
          case OS_GFX2D_OP_BLEND:
            res = prepare_src_pair_read(cmd->u.blend.fg, cmd->u.blend.fg_y,
                                        cmd->u.blend.bg, cmd->u.blend.bg_y, h);
            break;
          case OS_GFX2D_OP_BLEND_BG:
            res = prepare_src_pair_read(cmd->u.blend_bg.fg, cmd->u.blend_bg.fg_y,
                                        NULL, 0u, h);
            break;
          case OS_GFX2D_OP_MASK_BLEND:
            res = prepare_src_pair_read(cmd->u.mask_blend.mask,
                                        cmd->u.mask_blend.mask_y,
                                        cmd->u.mask_blend.bg,
                                        cmd->u.mask_blend.bg_y, h);
            break;
          default:
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_OP);
        }
      if (res.code != OS_OK) { return res; }
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Phase 3 Iterative OS_PENDING / OS_OK Execution & ISR Chaining
 * =========================================================================
 */

static bool batch_still_running_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_gfx2d_dev *d = (const os_gfx2d_dev *)arg;
  (void)q;
  return d->batch_hw_running && !d->batch_cancel_req;
}

static void account_wait_failure_locked(os_gfx2d_dev *d, os_result err)
{
  if (err.code == OS_CANCELLED)
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
    }
  else if (err.code == OS_TIMEOUT)
    {
      d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
    }
  else
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
}

/* Caller holds msess.lock. Returns true when chunk finished (done, cancelled,
 * or error latched); false when async op awaits os_gfx2d_backend_on_done().
 */
static bool launch_ops_locked(os_gfx2d_dev *d)
{
  while (d->chunk_index < d->chunk_len && !d->batch_cancel_req)
    {
      const os_gfx2d_hw_op *op = &d->chunk_ops[d->chunk_index];
      os_result sres = d->hw->ops->start(d->hw, op);

      if (sres.code == OS_PENDING)
        {
          d->batch_hw_running = true;
          return false;
        }
      if (sres.code == OS_OK)
        {
          d->chunk_completed++;
          d->chunk_index++;
          d->op_count++;
          d->pixel_count += (uint64_t)op->width * (uint64_t)op->height;
          continue;
        }

      d->batch_err = os_typed_norm_res(sres, OS_DOMAIN_GFX2D);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      d->batch_hw_running = false;
      return true;
    }

  d->batch_hw_running = false;
  return true;
}

static os_result execute_chunk(os_gfx2d_dev *d,
                               const os_typed_msess_node *node,
                               uint32_t start_abort_seq,
                               uint32_t chunk_len,
                               bool has_more_chunks,
                               os_deadline deadline,
                               uint32_t *out_chunk_done)
{
  gfx2d_sync_priv *priv = dev_priv(d);
  irqstate_t flags;
  bool need_abort_hw;
  bool was_cancelled;
  os_result wait_res = OS_RESULT_OK;
  os_result abort_res = OS_RESULT_OK;
  os_result err;
  uint32_t chunk_done;

  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      *out_chunk_done = 0u;
      return gfx2d_err(OS_IO_ERROR, OS_GFX2D_ERR_ABORT_TIMEOUT);
    }
  if (os_typed_msess_is_aborted_locked(node, start_abort_seq))
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      *out_chunk_done = 0u;
      return gfx2d_res(OS_CANCELLED);
    }

  d->chunk_index = 0u;
  d->chunk_len = chunk_len;
  d->chunk_completed = 0u;
  d->batch_err = OS_RESULT_OK;
  d->batch_cancel_req = false;
  d->batch_hw_running = false;
  d->batch_active = true;

  if (launch_ops_locked(d))
    {
      chunk_done = d->chunk_completed;
      err = d->batch_err;
      d->batch_active = false;
      d->batch_hw_running = false;
      d->batch_cancel_req = false;
      if (err.code == OS_OK && chunk_done < chunk_len)
        {
          d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
          err = gfx2d_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      *out_chunk_done = chunk_done;
      return err;
    }

  wait_res = os_typed_wq_wait_deadline_locked(&priv->batch_waiters,
                                              &priv->gate.msess.lock, &flags,
                                              0u, batch_still_running_locked,
                                              (uintptr_t)d, deadline,
                                              OS_DOMAIN_GFX2D);

  need_abort_hw = d->batch_hw_running;
  was_cancelled = d->batch_cancel_req ||
                  os_typed_msess_is_aborted_locked(node, start_abort_seq);
  if (need_abort_hw)
    {
      d->batch_cancel_req = true;
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      abort_res = os_typed_norm_res(d->hw->ops->abort_hw(d->hw),
                                    OS_DOMAIN_GFX2D);
      flags = spin_lock_irqsave(&priv->gate.msess.lock);
    }

  /* Re-read chunk_completed AFTER abort_hw() returns so any completion IRQ
   * that retired an op immediately before abort_hw() is counted honestly.
   */
  chunk_done = d->chunk_completed;
  err = d->batch_err;
  was_cancelled = was_cancelled ||
                  os_typed_msess_is_aborted_locked(node, start_abort_seq);
  d->batch_hw_running = false;
  d->batch_active = false;
  d->batch_cancel_req = false;

  if (need_abort_hw && abort_res.code != OS_OK)
    {
      d->faulted = true;
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      err = (abort_res.code == OS_TIMEOUT)
              ? gfx2d_err(OS_IO_ERROR, OS_GFX2D_ERR_ABORT_TIMEOUT)
              : abort_res;
    }
  else if (err.code == OS_OK && chunk_done < chunk_len)
    {
      err = was_cancelled ? gfx2d_res(OS_CANCELLED)
                          : gfx2d_res(wait_res.code != OS_OK
                                        ? wait_res.code : OS_TIMEOUT);
      account_wait_failure_locked(d, err);
    }
  else if (err.code == OS_OK && has_more_chunks &&
           (was_cancelled || wait_res.code != OS_OK))
    {
      err = was_cancelled ? gfx2d_res(OS_CANCELLED) : gfx2d_res(wait_res.code);
      account_wait_failure_locked(d, err);
    }

  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
  *out_chunk_done = chunk_done;
  return err;
}

/* =========================================================================
 * Backend Registration, ISR Callback & Family Reset
 * =========================================================================
 */

void os_gfx2d_backend_on_done(os_gfx2d_backend *backend, os_result status)
{
  os_gfx2d_dev *d;
  gfx2d_sync_priv *priv;
  os_typed_waiter *wake = NULL;
  irqstate_t flags;

  if (backend == NULL) { return; }
  d = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (d == NULL) { return; }

  priv = dev_priv(d);
  if (!os_typed_dev_is_ready_acq(&priv->gate.msess.slot_state)) { return; }

  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  if (!os_typed_dev_is_ready_acq(&priv->gate.msess.slot_state) ||
      d->hw != backend ||
      !d->batch_active || !d->batch_hw_running)
    {
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      return;
    }

  if (status.code == OS_OK)
    {
      const os_gfx2d_hw_op *done_op = &d->chunk_ops[d->chunk_index];
      d->chunk_completed++;
      d->chunk_index++;
      d->op_count++;
      d->pixel_count += (uint64_t)done_op->width * (uint64_t)done_op->height;
      if (launch_ops_locked(d))
        {
          wake = os_typed_wq_harvest_all_locked(&priv->batch_waiters,
                                                OS_TYPED_WAIT_WOKEN);
        }
    }
  else
    {
      d->batch_err = os_typed_norm_res(status, OS_DOMAIN_GFX2D);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      d->batch_hw_running = false;
      wake = os_typed_wq_harvest_all_locked(&priv->batch_waiters,
                                            OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);

  os_typed_wq_post(wake);
}

void os_gfx2d_family_reset(void)
{
  os_typed_msess_family_reset(&g_gfx2d_reg);
}

static os_result gfx2d_apply_reg_locked(os_typed_msess_dev *msess,
                                        os_typed_cb_ctx *ctx,
                                        bool is_rereg)
{
  const gfx2d_reg_pending *p = OS_CONTAINER_OF(ctx, gfx2d_reg_pending, base);
  gfx2d_sync_priv *priv = OS_CONTAINER_OF(msess, gfx2d_sync_priv, gate.msess);
  os_gfx2d_dev *d = p->d;
  os_gfx2d_backend *backend = p->backend;
  os_gfx2d_backend *old_hw;
  os_gfx2d_dev *cur_owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != d)
    {
      return gfx2d_res(OS_BUSY);
    }

  if (!is_rereg)
    {
      memset(d, 0, offsetof(struct os_gfx2d_dev, sync_storage));
      os_typed_fifo_gate_init(&priv->gate.gate);
      os_typed_wq_init(&priv->batch_waiters);
    }

  old_hw = d->hw;
  if (is_rereg && old_hw != NULL && old_hw != backend)
    {
      __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
    }

  d->hw = backend;
  d->info = backend->info;
  d->info.surface_align_bytes = p->eff_align;
  d->info.src_align_bytes = p->raw_src_align;
  d->info.batch_chunk_size = (uint8_t)CONFIG_OS_GFX2D_BATCH_CHUNK;
  priv->hw_surface_align = p->raw_surf_align;
  __atomic_store_n(&backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static bool gfx2d_reg_is_busy_locked(const os_typed_msess_dev *msess,
                                     const os_typed_cb_ctx *ctx)
{
  const os_gfx2d_dev *d =
    dev_from_msess((os_typed_msess_dev *)(uintptr_t)msess);

  (void)ctx;
  return d->faulted;
}

static const os_typed_msess_reg_ops g_gfx2d_reg_ops =
{
  .is_busy_locked = gfx2d_reg_is_busy_locked,
  .apply_locked   = gfx2d_apply_reg_locked,
};

os_result os_gfx2d_register_device(const os_device_desc *dev,
                                   os_gfx2d_backend *backend)
{
  os_gfx2d_dev *d;
  const os_gfx2d_family_config_t *fcfg;
  gfx2d_sync_priv *priv;
  gfx2d_reg_pending pending;
  uint16_t raw_surf_align;
  uint16_t raw_src_align;
  uint32_t eff_align;

  if (os_typed_in_bad_thread_context()) { return gfx2d_res(OS_INVALID_CONTEXT); }
  if (dev == NULL || backend == NULL || backend->ops == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_GFX2D, OS_DOMAIN_GFX2D));
  if (backend->ops->start == NULL || backend->ops->abort_hw == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_gfx2d_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u ||
      backend->dma_master_id >= OS_DMA_MAX_MASTERS ||
      backend->info.max_width == 0u || backend->info.max_height == 0u ||
      backend->info.supported_dst_formats == 0u ||
      (backend->info.supported_dst_formats & ~OS_PIXEL_FMT_KNOWN_MASK) != 0u ||
      (backend->info.supported_src_formats & ~OS_PIXEL_FMT_KNOWN_MASK) != 0u ||
      !os_typed_is_pow2_or_zero_u16(backend->info.surface_align_bytes) ||
      !os_typed_is_pow2_or_zero_u16(backend->info.src_align_bytes))
    {
      return gfx2d_res(OS_CONFIG_CONFLICT);
    }

  raw_surf_align = backend->info.surface_align_bytes ? backend->info.surface_align_bytes : 1u;
  raw_src_align = backend->info.src_align_bytes ? backend->info.src_align_bytes : 1u;
  eff_align = os_surface_effective_align((uint32_t)raw_surf_align);
  if (eff_align == 0u || eff_align > UINT16_MAX) { return gfx2d_res(OS_CONFIG_CONFLICT); }

  d = (os_gfx2d_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);

  pending.base._tag = 0u;
  pending.d = d;
  pending.backend = backend;
  pending.raw_surf_align = raw_surf_align;
  pending.raw_src_align = raw_src_align;
  pending.eff_align = (uint16_t)eff_align;

  return os_typed_msess_register_or_update(&g_gfx2d_reg, &priv->gate.msess,
                                           &g_gfx2d_msess_ops, 0u,
                                           OS_DOMAIN_GFX2D, &g_gfx2d_reg_ops,
                                           &pending.base);
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_gfx2d_open_device(const struct os_device_desc *dev, os_gfx2d *out)
{
  os_gfx2d_dev *d;
  gfx2d_sync_priv *priv;
  os_typed_msess_node *node;
  uint32_t raw = 0u;
  os_result res;

  if (out != NULL) { *out = OS_GFX2D_INVALID; }
  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_GFX2D, OS_DOMAIN_GFX2D,
                                      out != NULL ? &raw : NULL));

  d = (os_gfx2d_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  if (!os_typed_dev_is_ready_acq(&priv->gate.msess.slot_state))
    {
      return gfx2d_res(OS_UNAVAILABLE);
    }

  node = (os_typed_msess_node *)os_typed_zalloc(sizeof(*node));
  if (node == NULL) { return gfx2d_res(OS_NO_MEMORY); }

  res = os_typed_msess_open(&g_gfx2d_reg, &priv->gate.msess, node, &raw);
  if (res.code != OS_OK)
    {
      os_typed_free(node);
      return os_typed_norm_res(res, OS_DOMAIN_GFX2D);
    }

  out->v = raw;
  return OS_RESULT_OK;
}

os_result os_gfx2d_open(const os_gfx2d_alias *alias, os_gfx2d *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL) { *out = OS_GFX2D_INVALID; }
  if (os_typed_in_bad_thread_context()) { return gfx2d_res(OS_INVALID_CONTEXT); }
  if (alias == NULL || out == NULL) { return gfx2d_res(OS_INVALID_ARGUMENT); }

  res = os_typed_resolve_alias_checked(alias->name, alias->optional,
                                       OS_FAMILY_GFX2D, OS_DOMAIN_GFX2D, &dev);
  return (res.code == OS_OK) ? os_gfx2d_open_device(dev, out) : res;
}

os_result os_gfx2d_open_path(const char *path, os_gfx2d *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL) { *out = OS_GFX2D_INVALID; }
  if (os_typed_in_bad_thread_context()) { return gfx2d_res(OS_INVALID_CONTEXT); }
  if (path == NULL || out == NULL) { return gfx2d_res(OS_INVALID_ARGUMENT); }

  res = os_typed_resolve_path_checked(path, OS_FAMILY_GFX2D,
                                      OS_DOMAIN_GFX2D, &dev);
  return (res.code == OS_OK) ? os_gfx2d_open_device(dev, out) : res;
}

os_result os_gfx2d_abort(os_gfx2d gfx)
{
  return os_typed_msess_abort(&g_gfx2d_reg, gfx.v, OS_DOMAIN_GFX2D);
}

os_result os_gfx2d_close(os_gfx2d gfx, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context()) { return gfx2d_res(OS_INVALID_CONTEXT); }
  return os_typed_msess_close(&g_gfx2d_reg, gfx.v, deadline, OS_DOMAIN_GFX2D);
}

/* =========================================================================
 * ISR-Safe Info & Telemetry Snapshots
 * =========================================================================
 */

os_result os_gfx2d_get_info(os_gfx2d gfx, os_gfx2d_info *out)
{
  os_gfx2d_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  gfx2d_sync_priv *priv;
  os_gfx2d_info snap;
  uint16_t raw_align;
  uint32_t eff_align;
  irqstate_t flags;
  os_result res;

  if (out == NULL) { return gfx2d_res(OS_INVALID_ARGUMENT); }
  memset(out, 0, sizeof(*out));

  res = acquire_session_op(gfx, true, &d, &node, NULL);
  if (res.code != OS_OK) { return res; }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  snap = d->info;
  raw_align = priv->hw_surface_align;
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
  release_session_op(d, node);

  eff_align = os_surface_effective_align((uint32_t)raw_align);
  if (eff_align > 0u && eff_align <= UINT16_MAX)
    {
      snap.surface_align_bytes = (uint16_t)eff_align;
    }

  *out = snap;
  return OS_RESULT_OK;
}

os_result os_gfx2d_get_state(os_gfx2d gfx, os_gfx2d_state *out)
{
  os_gfx2d_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  gfx2d_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL) { return gfx2d_res(OS_INVALID_ARGUMENT); }
  memset(out, 0, sizeof(*out));

  res = acquire_session_op(gfx, true, &d, &node, NULL);
  if (res.code != OS_OK) { return res; }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  out->op_count = d->op_count;
  out->batch_count = d->batch_count;
  out->pixel_count = d->pixel_count;
  out->error_count = d->error_count;
  out->abort_count = d->abort_count;
  out->timeout_count = d->timeout_count;
  out->open_sessions = (uint16_t)priv->gate.msess.open_count;
  out->busy = os_typed_fifo_gate_is_locked(&priv->gate.gate) ||
              d->batch_active || d->batch_hw_running;
  out->faulted = d->faulted;
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
  release_session_op(d, node);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Offscreen Writable Surface Alloc / Wrap
 * =========================================================================
 */

static os_result begin_surface_op(os_gfx2d gfx,
                                  const os_surface_spec *spec,
                                  os_surface *out_surf,
                                  bool extra_arg_ok,
                                  os_gfx2d_dev **out_dev,
                                  os_typed_msess_node **out_node)
{
  uint32_t allowed;
  os_result res;

  if (out_surf != NULL) { memset(out_surf, 0, sizeof(*out_surf)); }
  if (os_typed_in_bad_thread_context()) { return gfx2d_res(OS_INVALID_CONTEXT); }
  if (spec == NULL || out_surf == NULL || !extra_arg_ok)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(gfx, false, out_dev, out_node, NULL);
  if (res.code != OS_OK) { return res; }

  if (spec->width == 0u || spec->height == 0u || (uint32_t)spec->format == 0u)
    {
      release_session_op(*out_dev, *out_node);
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  allowed = (*out_dev)->info.supported_src_formats |
            (*out_dev)->info.supported_dst_formats;
  if (os_pixel_format_bpp(spec->format) == 0u ||
      (allowed & OS_PIXEL_FMT_BIT(spec->format)) == 0u)
    {
      release_session_op(*out_dev, *out_node);
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
    }

  return OS_RESULT_OK;
}

os_result os_gfx2d_surface_alloc(os_gfx2d gfx,
                                 const os_surface_spec *spec,
                                 os_dma_alloc_policy policy,
                                 os_surface *out_surf)
{
  os_gfx2d_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  bool policy_ok = (policy == OS_DMA_ALLOC_FAST || policy == OS_DMA_ALLOC_LARGE);
  os_result res = begin_surface_op(gfx, spec, out_surf, policy_ok, &d, &node);

  if (res.code != OS_OK) { return res; }
  res = os_surface_alloc_for_master(d->hw->dma_master_id, policy,
                                    dev_priv(d)->hw_surface_align, spec, 0u,
                                    OS_DOMAIN_GFX2D, out_surf);
  release_session_op(d, node);
  return res;
}

os_result os_gfx2d_surface_wrap(os_gfx2d gfx,
                                uint8_t *cpu_addr,
                                uint32_t size_bytes,
                                uint32_t stride_bytes,
                                const os_surface_spec *spec,
                                os_surface *out_surf)
{
  os_gfx2d_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  os_result res = begin_surface_op(gfx, spec, out_surf, cpu_addr != NULL,
                                   &d, &node);

  if (res.code != OS_OK) { return res; }
  res = os_surface_wrap_for_master(d->hw->dma_master_id,
                                   dev_priv(d)->hw_surface_align, cpu_addr,
                                   size_bytes, stride_bytes, spec, 0u,
                                   OS_DOMAIN_GFX2D, out_surf);
  release_session_op(d, node);
  return res;
}

/* =========================================================================
 * Synchronous ISR-Chained Batch Submission Engine
 * =========================================================================
 */

os_result os_gfx2d_submit_batch(os_gfx2d gfx,
                                const os_gfx2d_cmd *cmds,
                                uint32_t count,
                                uint32_t *out_completed,
                                os_deadline deadline)
{
  os_gfx2d_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  gfx2d_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint32_t total_completed = 0u;
  uint32_t idx;
  uint32_t offset;
  os_result res;

  if (out_completed != NULL) { *out_completed = 0u; }
  if (os_typed_in_bad_thread_context()) { return gfx2d_res(OS_INVALID_CONTEXT); }
  if (count > 0u && cmds == NULL) { return gfx2d_res(OS_INVALID_ARGUMENT); }

  res = acquire_session_op(gfx, false, &d, &node, &start_abort_seq);
  if (res.code != OS_OK) { return res; }
  if (count == 0u) { goto out_sess; }

  priv = dev_priv(d);
  res = acquire_hw_owner(d, node, start_abort_seq, deadline);
  if (res.code != OS_OK) { goto out_sess; }

  /* Phase 1: atomic full-batch validation; fill chunk 0 in place */
  for (idx = 0u; idx < count; idx++)
    {
      os_gfx2d_hw_op *slot = (idx < (uint32_t)CONFIG_OS_GFX2D_BATCH_CHUNK)
                               ? &d->chunk_ops[idx] : NULL;
      res = validate_and_resolve_cmd(d, &cmds[idx], slot);
      if (res.code != OS_OK) { goto out_hw; }
    }

  /* Phase 2: two-pass dual row-band cache sync (dst write before src read) */
  res = sync_batch_surfaces(d, cmds, count);
  if (res.code != OS_OK) { goto out_hw; }

  /* Phase 3: chunked execution */
  for (offset = 0u; offset < count; )
    {
      uint32_t remain = count - offset;
      uint32_t chunk_len = (remain > (uint32_t)CONFIG_OS_GFX2D_BATCH_CHUNK)
                             ? (uint32_t)CONFIG_OS_GFX2D_BATCH_CHUNK : remain;
      uint32_t chunk_done = 0u;

      if (offset > 0u)
        {
          for (idx = 0u; idx < chunk_len; idx++)
            {
              res = validate_and_resolve_cmd(d, &cmds[offset + idx],
                                             &d->chunk_ops[idx]);
              if (res.code != OS_OK) { break; }
            }
          if (res.code != OS_OK) { break; }
        }

      res = execute_chunk(d, node, start_abort_seq, chunk_len,
                          (offset + chunk_len) < count, deadline, &chunk_done);
      total_completed += chunk_done;
      offset += chunk_len;
      if (res.code != OS_OK) { break; }
    }

  if (res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->gate.msess.lock);
      d->batch_count++;
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
    }

  if (out_completed != NULL) { *out_completed = total_completed; }

out_hw:
  release_hw_owner(priv);
out_sess:
  release_session_op(d, node);
  return res;
}
