#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/gfx2d.h>
#include <nuttx/typed/backend/gfx2d_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/gfx2d.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/surface.h>
#include <string.h>

#define GFX2D_KNOWN_FMT_MASK \
  (OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB1555) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB4444) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_A8) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_BGR888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XBGR8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ABGR8888))

/* Lock hierarchy (strictly monotone across all paths):
 *   lifecycle_lock (pi_lock)
 *     < hw_owner (FIFO waiter queue)
 *       < g_gfx2d_registry.lock
 *         < priv->lock
 *           < backend internal lock
 */

typedef struct gfx2d_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} gfx2d_close_waiter;

struct os_gfx2d_session
{
  struct os_gfx2d_session *next;
  gfx2d_close_waiter      *close_waiter;
  uint32_t                 active_ops;
  uint32_t                 abort_seq;
  uint16_t                 session_id;
  uint16_t                 generation;
  bool                     open;
  bool                     closing;
  bool                     close_in_progress;
};

typedef struct gfx2d_hw_waiter
{
  struct gfx2d_hw_waiter  *next;
  struct gfx2d_hw_waiter  *wake_next;
  sem_t                    sem;
  struct os_gfx2d_session *session;
  bool                     granted;
  bool                     poster_claiming;
} gfx2d_hw_waiter;

typedef struct gfx2d_sync_priv
{
  spinlock_t               lock;
  os_typed_pi_lock         lifecycle_lock;
  sem_t                    batch_done_sem;
  os_typed_reg_node        reg_node;
  gfx2d_hw_waiter         *wait_head;
  struct os_gfx2d_session *hw_owner;
  uint16_t                 hw_surface_align;
} gfx2d_sync_priv;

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

_Static_assert(sizeof(os_gfx2d) == 4u,
               "os_gfx2d handle must be 4 bytes");
_Static_assert(sizeof(gfx2d_sync_priv) <=
                 sizeof(((struct os_gfx2d_dev *)0)->sync_storage),
               "os_gfx2d_dev.sync_storage too small for gfx2d_sync_priv");
_Static_assert(_Alignof(gfx2d_sync_priv) <= _Alignof(uint64_t),
               "os_gfx2d_dev.sync_storage alignment mismatch");

static os_typed_registry g_gfx2d_registry = OS_TYPED_REGISTRY_INIT;
static uint16_t g_gfx2d_next_session_id;
static uint16_t g_gfx2d_next_session_gen;

/* =========================================================================
 * Result, Container & Session Lookup Helpers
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

static inline bool is_pow2_or_zero_u16(uint16_t v)
{
  return v == 0u || (v & (uint16_t)(v - 1u)) == 0u;
}

static inline gfx2d_sync_priv *dev_priv(os_gfx2d_dev *d)
{
  return (gfx2d_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_gfx2d_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  gfx2d_sync_priv *priv = OS_CONTAINER_OF(node, gfx2d_sync_priv, reg_node);
  return (os_gfx2d_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_gfx2d_dev, sync_storage));
}

static struct os_gfx2d_session *find_session_locked(uint16_t session_id,
                                                    uint16_t gen,
                                                    os_gfx2d_dev **out_dev)
{
  os_typed_reg_node *node = g_gfx2d_registry.head;

  while (node != NULL)
    {
      os_gfx2d_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_gfx2d_session *s = d->sessions_head;
          while (s != NULL)
            {
              if (s->session_id == session_id && s->generation == gen)
                {
                  if (out_dev != NULL)
                    {
                      *out_dev = d;
                    }
                  return s;
                }
              s = s->next;
            }
        }
      node = node->next;
    }

  return NULL;
}

static bool session_id_in_use_locked(uint16_t session_id)
{
  os_typed_reg_node *node = g_gfx2d_registry.head;

  while (node != NULL)
    {
      os_gfx2d_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_gfx2d_session *s = d->sessions_head;
          while (s != NULL)
            {
              if (s->session_id == session_id)
                {
                  return true;
                }
              s = s->next;
            }
        }
      node = node->next;
    }

  return false;
}

static os_result acquire_session_op(os_gfx2d handle,
                                    os_gfx2d_dev **out_dev,
                                    struct os_gfx2d_session **out_sess,
                                    uint32_t *out_abort_seq)
{
  uint16_t session_id;
  uint16_t gen;
  os_gfx2d_dev *d = NULL;
  gfx2d_sync_priv *priv;
  struct os_gfx2d_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(handle.v, &session_id, &gen))
    {
      return gfx2d_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  sess->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = sess->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);

  *out_dev = d;
  *out_sess = sess;
  return OS_RESULT_OK;
}

static void release_session_op(os_gfx2d_dev *d, struct os_gfx2d_session *sess)
{
  gfx2d_sync_priv *priv = dev_priv(d);
  gfx2d_close_waiter *wake_cw = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (sess->active_ops > 0u)
    {
      sess->active_ops--;
    }

  if (sess->closing && sess->active_ops == 0u && sess->close_waiter != NULL)
    {
      wake_cw = sess->close_waiter;
      sess->close_waiter = NULL;
      wake_cw->poster_claiming = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_cw != NULL)
    {
      (void)nxsem_post(&wake_cw->sem);
    }
}

/* =========================================================================
 * FIFO Hardware Ownership Waiter Queue (poster_claiming UAF-proof fence)
 * =========================================================================
 */

static gfx2d_hw_waiter *detach_session_waiters_locked(
    gfx2d_sync_priv *priv,
    const struct os_gfx2d_session *sess)
{
  gfx2d_hw_waiter **pp = &priv->wait_head;
  gfx2d_hw_waiter *wake_head = NULL;
  gfx2d_hw_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      gfx2d_hw_waiter *cur = *pp;
      if (sess == NULL || cur->session == sess)
        {
          *pp = cur->next;
          cur->next = NULL;
          cur->poster_claiming = true;
          cur->wake_next = NULL;
          *wake_tail = cur;
          wake_tail = &cur->wake_next;
        }
      else
        {
          pp = &cur->next;
        }
    }

  return wake_head;
}

static void post_detached_waiters(gfx2d_hw_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      gfx2d_hw_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static void release_hw_owner(gfx2d_sync_priv *priv)
{
  gfx2d_hw_waiter *next_owner = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (priv->wait_head != NULL)
    {
      next_owner = priv->wait_head;
      priv->wait_head = next_owner->next;
      next_owner->next = NULL;
      next_owner->granted = true;
      next_owner->poster_claiming = true;
      priv->hw_owner = next_owner->session;
    }
  else
    {
      priv->hw_owner = NULL;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (next_owner != NULL)
    {
      (void)nxsem_post(&next_owner->sem);
    }
}

static os_result acquire_hw_owner(os_gfx2d_dev *d,
                                  struct os_gfx2d_session *sess,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  gfx2d_sync_priv *priv = dev_priv(d);
  gfx2d_hw_waiter w;
  gfx2d_hw_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (sess->closing || sess->abort_seq != start_abort_seq)
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
      return gfx2d_res(OS_CANCELLED);
    }

  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return gfx2d_err(OS_IO_ERROR, OS_GFX2D_ERR_ABORT_TIMEOUT);
    }

  if (priv->hw_owner == NULL)
    {
      priv->hw_owner = sess;
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }

  memset(&w, 0, sizeof(w));
  if (nxsem_init(&w.sem, 0, 0) != 0)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return gfx2d_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
  w.session = sess;
  tail = &priv->wait_head;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = &w;
  spin_unlock_irqrestore(&priv->lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_GFX2D);

  flags = spin_lock_irqsave(&priv->lock);
  if (!w.poster_claiming)
    {
      gfx2d_hw_waiter **pp = &priv->wait_head;
      uint16_t code = (wres.code != OS_OK) ? wres.code : OS_TIMEOUT;

      while (*pp != NULL)
        {
          if (*pp == &w)
            {
              *pp = w.next;
              w.next = NULL;
              break;
            }
          pp = &(*pp)->next;
        }
      if (code == OS_TIMEOUT)
        {
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      return gfx2d_res(code);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wres.code != OS_OK)
    {
      (void)os_typed_sem_wait_deadline(&w.sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_GFX2D);
    }
  (void)nxsem_destroy(&w.sem);

  if (w.granted)
    {
      bool cancelled;
      bool faulted;

      flags = spin_lock_irqsave(&priv->lock);
      cancelled = sess->closing || (sess->abort_seq != start_abort_seq);
      faulted = d->faulted;
      if (cancelled)
        {
          d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (cancelled)
        {
          release_hw_owner(priv);
          return gfx2d_res(OS_CANCELLED);
        }
      if (faulted)
        {
          release_hw_owner(priv);
          return gfx2d_err(OS_IO_ERROR, OS_GFX2D_ERR_ABORT_TIMEOUT);
        }
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->lock);
  d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
  spin_unlock_irqrestore(&priv->lock, flags);
  return gfx2d_res(OS_CANCELLED);
}

/* =========================================================================
 * Phase 1 Validation, Physical Overlap Proof & Resolution
 * =========================================================================
 */

static inline bool band_canonical(uint16_t row0, uint16_t row1, uint16_t h)
{
  return (row0 == 0u && row1 == 0u) || (row0 < row1 && row1 <= h);
}

static inline bool band_overlaps(uint16_t a0, uint16_t a1,
                                 uint16_t b0, uint16_t b1)
{
  return a0 < a1 && b0 < b1 && a0 < b1 && b0 < a1;
}

static bool surface_desc_valid(const os_surface *s,
                               uintptr_t *out_cpu_base,
                               uint32_t *out_bpp,
                               uint32_t *out_used_bytes)
{
  uintptr_t base;
  uint32_t bpp;
  uint32_t used;

  if (s == NULL || (s->flags & ~OS_SURFACE_VALID_FLAGS) != 0u ||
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
      s->stride_bytes > (UINT32_MAX / (uint32_t)s->height))
    {
      return false;
    }

  used = s->stride_bytes * (uint32_t)s->height;
  if (s->size_bytes < used ||
      base > UINTPTR_MAX - ((size_t)s->size_bytes - 1u))
    {
      return false;
    }

  if (!band_canonical(s->_cpu_dirty_y0, s->_cpu_dirty_y1, s->height) ||
      !band_canonical(s->_hw_dirty_y0, s->_hw_dirty_y1, s->height) ||
      band_overlaps(s->_cpu_dirty_y0, s->_cpu_dirty_y1,
                    s->_hw_dirty_y0, s->_hw_dirty_y1))
    {
      return false;
    }

  *out_cpu_base = base;
  *out_bpp = bpp;
  *out_used_bytes = used;
  return true;
}

static inline bool fill_blend_is_opaque_fastpath(const os_gfx2d_dev *d,
                                                 uint32_t color_argb8888)
{
  return ((color_argb8888 >> 24) == 0xFFu) &&
         ((d->info.caps & OS_GFX2D_CAP_FILL) != 0u);
}

static os_result check_alpha_mode(const os_gfx2d_dev *d,
                                  os_gfx2d_alpha_mode mode)
{
  if (mode > OS_GFX2D_ALPHA_MULTIPLY)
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
 * addresses. Permits:
 *   1. Disjoint closed linear physical ranges:
 *        a_s + (L_s - 1) < a_d  ||  a_d + (L_d - 1) < a_s
 *   2. Exact in-place operation: same (pixel_addr, stride, bpp)
 *   3. Same physical surface (bus_base, stride, bpp) with 2D-disjoint rects
 * Rejects cross-bpp in-place and all offset / shifted-alias overlaps.
 */
static bool src_dst_overlap_safe(const gfx2d_resolved_src *src,
                                 uintptr_t dst_base,
                                 uintptr_t dst_addr,
                                 uint32_t dst_stride,
                                 uint32_t dst_bpp,
                                 os_rect dst_rect)
{
  size_t len_s = (size_t)(dst_rect.height - 1u) * (size_t)src->stride_bytes +
                 (size_t)dst_rect.width * (size_t)src->bpp;
  size_t len_d = (size_t)(dst_rect.height - 1u) * (size_t)dst_stride +
                 (size_t)dst_rect.width * (size_t)dst_bpp;
  uintptr_t end_s = src->pixel_addr + (len_s - 1u);
  uintptr_t end_d = dst_addr + (len_d - 1u);

  if (end_s < dst_addr || end_d < src->pixel_addr)
    {
      return true;
    }

  if (src->pixel_addr == dst_addr &&
      src->stride_bytes == dst_stride &&
      src->bpp == dst_bpp)
    {
      return true;
    }

  if (src->bus_base == dst_base &&
      src->stride_bytes == dst_stride &&
      src->bpp == dst_bpp)
    {
      uint32_t w = dst_rect.width;
      uint32_t h = dst_rect.height;
      if ((uint32_t)src->sx + w <= (uint32_t)dst_rect.x ||
          (uint32_t)dst_rect.x + w <= (uint32_t)src->sx ||
          (uint32_t)src->sy + h <= (uint32_t)dst_rect.y ||
          (uint32_t)dst_rect.y + h <= (uint32_t)src->sy)
        {
          return true;
        }
    }

  return false;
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
  uintptr_t cpu_base = 0u;
  uintptr_t bus_base = 0u;
  uintptr_t pixel_addr;
  uint32_t bpp = 0u;
  uint32_t used = 0u;
  uint32_t nat_align;
  uint32_t req_align;
  size_t off;
  os_result res;

  if (!surface_desc_valid(src, &cpu_base, &bpp, &used))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  /* RO CPU mapping is permitted for source reads; RW mapping is forbidden. */
  if (src->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      return gfx2d_err(OS_BUSY, OS_GFX2D_ERR_SURFACE_MAPPED);
    }

  if (expect_a8)
    {
      if (src->format != OS_PIXEL_FMT_A8)
        {
          return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_FORMAT_MISMATCH);
        }
      if ((d->info.supported_src_formats &
           OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_A8)) == 0u)
        {
          return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
        }
    }
  else
    {
      if (os_pixel_format_is_alpha_only(src->format))
        {
          return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_FORMAT_MISMATCH);
        }
      if ((d->info.supported_src_formats &
           OS_PIXEL_FMT_BIT(src->format)) == 0u)
        {
          return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
        }
    }

  if ((uint32_t)sx + (uint32_t)width > (uint32_t)src->width ||
      (uint32_t)sy + (uint32_t)height > (uint32_t)src->height)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  res = check_stride_caps(d, src->stride_bytes, width, bpp);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_dma_resolve_range(d->hw->dma_master_id, cpu_base, (size_t)used,
                             OS_MEMORY_ACCESS_READ, &bus_base);
  if (res.code != OS_OK)
    {
      return os_typed_norm_res(res, OS_DOMAIN_GFX2D);
    }

  if (bus_base > UINTPTR_MAX - ((size_t)used - 1u))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  off = (size_t)sy * (size_t)src->stride_bytes + (size_t)sx * (size_t)bpp;
  pixel_addr = bus_base + off;

  nat_align = os_pixel_format_natural_align(src->format);
  req_align = ((uint32_t)d->info.src_align_bytes > nat_align)
                ? (uint32_t)d->info.src_align_bytes
                : nat_align;
  if (req_align == 0u ||
      (pixel_addr % (uintptr_t)req_align) != 0u ||
      (height > 1u && (src->stride_bytes % req_align) != 0u))
    {
      return gfx2d_err(OS_ALIGNMENT_ERROR, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  out_src->bus_base = bus_base;
  out_src->pixel_addr = pixel_addr;
  out_src->stride_bytes = src->stride_bytes;
  out_src->bpp = bpp;
  out_src->sx = sx;
  out_src->sy = sy;
  out_src->format = (uint8_t)src->format;
  return OS_RESULT_OK;
}

static os_result validate_and_resolve_cmd(os_gfx2d_dev *d,
                                          const os_gfx2d_cmd *cmd,
                                          os_gfx2d_hw_op *out_hw_op)
{
  const gfx2d_sync_priv *priv = dev_priv(d);
  const os_surface *dst = cmd->dst;
  uintptr_t dst_cpu_base = 0u;
  uintptr_t dst_bus_base = 0u;
  uintptr_t dst_pixel_addr;
  uint32_t dst_bpp = 0u;
  uint32_t dst_used = 0u;
  uint32_t dst_eff;
  uint32_t dst_nat;
  uint32_t dst_req;
  size_t dst_off;
  gfx2d_resolved_src fg;
  gfx2d_resolved_src bg;
  bool has_fg = false;
  bool has_bg = false;
  uint32_t color = 0u;
  uint8_t hw_op_code;
  uint8_t alpha_mode = (uint8_t)OS_GFX2D_ALPHA_PASSTHROUGH;
  uint8_t alpha_val = 0xFFu;
  os_result res;

  if (cmd->op < OS_GFX2D_OP_FILL || cmd->op > OS_GFX2D_OP_MASK_BLEND)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_OP);
    }

  if (!surface_desc_valid(dst, &dst_cpu_base, &dst_bpp, &dst_used))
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

  if (cmd->rect.width == 0u || cmd->rect.height == 0u ||
      cmd->rect.width > d->info.max_width ||
      cmd->rect.height > d->info.max_height ||
      (uint32_t)cmd->rect.x + (uint32_t)cmd->rect.width > (uint32_t)dst->width ||
      (uint32_t)cmd->rect.y + (uint32_t)cmd->rect.height > (uint32_t)dst->height)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  res = check_stride_caps(d, dst->stride_bytes, cmd->rect.width, dst_bpp);
  if (res.code != OS_OK)
    {
      return res;
    }

  dst_eff = os_surface_effective_align((uint32_t)priv->hw_surface_align);
  dst_nat = os_pixel_format_natural_align(dst->format);
  if (dst_eff == 0u || dst_nat == 0u)
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  dst_req = (dst_nat > dst_eff) ? dst_nat : dst_eff;
  if ((dst_cpu_base % (uintptr_t)dst_req) != 0u ||
      (dst->stride_bytes % dst_req) != 0u)
    {
      return gfx2d_err(OS_ALIGNMENT_ERROR, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  res = os_dma_resolve_range(d->hw->dma_master_id, dst_cpu_base,
                             (size_t)dst_used, OS_MEMORY_ACCESS_WRITE,
                             &dst_bus_base);
  if (res.code != OS_OK)
    {
      return os_typed_norm_res(res, OS_DOMAIN_GFX2D);
    }

  if ((dst_bus_base % (uintptr_t)dst_req) != 0u)
    {
      return gfx2d_err(OS_ALIGNMENT_ERROR, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  if (dst_bus_base > UINTPTR_MAX - ((size_t)dst_used - 1u))
    {
      return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_GEOMETRY);
    }

  dst_off = (size_t)cmd->rect.y * (size_t)dst->stride_bytes +
            (size_t)cmd->rect.x * (size_t)dst_bpp;
  dst_pixel_addr = dst_bus_base + dst_off;

  hw_op_code = (uint8_t)cmd->op;
  memset(&fg, 0, sizeof(fg));
  memset(&bg, 0, sizeof(bg));

  switch (cmd->op)
    {
      case OS_GFX2D_OP_FILL:
        if ((d->info.caps & OS_GFX2D_CAP_FILL) == 0u)
          {
            return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
          }
        color = cmd->u.fill.color_argb8888;
        break;

      case OS_GFX2D_OP_FILL_BLEND:
        if ((d->info.caps & OS_GFX2D_CAP_FILL_BLEND) == 0u)
          {
            return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
          }
        res = validate_and_resolve_src(d, cmd->u.fill_blend.bg,
                                       cmd->u.fill_blend.bg_x,
                                       cmd->u.fill_blend.bg_y,
                                       cmd->rect.width, cmd->rect.height,
                                       false, &bg);
        if (res.code != OS_OK)
          {
            return res;
          }
        if (!src_dst_overlap_safe(&bg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect))
          {
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
          }
        color = cmd->u.fill_blend.color_argb8888;
        if (fill_blend_is_opaque_fastpath(d, color))
          {
            hw_op_code = (uint8_t)OS_GFX2D_OP_FILL;
          }
        else
          {
            has_bg = true;
          }
        break;

      case OS_GFX2D_OP_BLIT:
        res = check_alpha_mode(d, cmd->u.blit.alpha_mode);
        if (res.code != OS_OK)
          {
            return res;
          }
        res = validate_and_resolve_src(d, cmd->u.blit.src,
                                       cmd->u.blit.src_x, cmd->u.blit.src_y,
                                       cmd->rect.width, cmd->rect.height,
                                       false, &fg);
        if (res.code != OS_OK)
          {
            return res;
          }
        if (cmd->u.blit.src->format == dst->format)
          {
            if ((d->info.caps & OS_GFX2D_CAP_BLIT) == 0u)
              {
                return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
              }
          }
        else
          {
            if ((d->info.caps & OS_GFX2D_CAP_PFC) == 0u)
              {
                return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
              }
          }
        if (!src_dst_overlap_safe(&fg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect))
          {
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
          }
        has_fg = true;
        alpha_mode = (uint8_t)cmd->u.blit.alpha_mode;
        alpha_val = cmd->u.blit.alpha;
        break;

      case OS_GFX2D_OP_BLEND:
        if ((d->info.caps & OS_GFX2D_CAP_BLEND) == 0u)
          {
            return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
          }
        res = check_alpha_mode(d, cmd->u.blend.fg_alpha_mode);
        if (res.code != OS_OK)
          {
            return res;
          }
        res = validate_and_resolve_src(d, cmd->u.blend.fg,
                                       cmd->u.blend.fg_x, cmd->u.blend.fg_y,
                                       cmd->rect.width, cmd->rect.height,
                                       false, &fg);
        if (res.code != OS_OK)
          {
            return res;
          }
        res = validate_and_resolve_src(d, cmd->u.blend.bg,
                                       cmd->u.blend.bg_x, cmd->u.blend.bg_y,
                                       cmd->rect.width, cmd->rect.height,
                                       false, &bg);
        if (res.code != OS_OK)
          {
            return res;
          }
        if (!src_dst_overlap_safe(&fg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect) ||
            !src_dst_overlap_safe(&bg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect))
          {
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
          }
        has_fg = true;
        has_bg = true;
        alpha_mode = (uint8_t)cmd->u.blend.fg_alpha_mode;
        alpha_val = cmd->u.blend.fg_alpha;
        break;

      case OS_GFX2D_OP_BLEND_BG:
        if ((d->info.caps & OS_GFX2D_CAP_BLEND_BG) == 0u)
          {
            return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
          }
        res = check_alpha_mode(d, cmd->u.blend_bg.fg_alpha_mode);
        if (res.code != OS_OK)
          {
            return res;
          }
        res = validate_and_resolve_src(d, cmd->u.blend_bg.fg,
                                       cmd->u.blend_bg.fg_x,
                                       cmd->u.blend_bg.fg_y,
                                       cmd->rect.width, cmd->rect.height,
                                       false, &fg);
        if (res.code != OS_OK)
          {
            return res;
          }
        if (!src_dst_overlap_safe(&fg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect))
          {
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
          }
        has_fg = true;
        color = cmd->u.blend_bg.bg_color_argb8888;
        alpha_mode = (uint8_t)cmd->u.blend_bg.fg_alpha_mode;
        alpha_val = cmd->u.blend_bg.fg_alpha;
        break;

      case OS_GFX2D_OP_MASK_BLEND:
        if ((d->info.caps & OS_GFX2D_CAP_MASK_BLEND) == 0u)
          {
            return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_INVALID_OP);
          }
        res = validate_and_resolve_src(d, cmd->u.mask_blend.mask,
                                       cmd->u.mask_blend.mask_x,
                                       cmd->u.mask_blend.mask_y,
                                       cmd->rect.width, cmd->rect.height,
                                       true, &fg);
        if (res.code != OS_OK)
          {
            return res;
          }
        res = validate_and_resolve_src(d, cmd->u.mask_blend.bg,
                                       cmd->u.mask_blend.bg_x,
                                       cmd->u.mask_blend.bg_y,
                                       cmd->rect.width, cmd->rect.height,
                                       false, &bg);
        if (res.code != OS_OK)
          {
            return res;
          }
        if (!src_dst_overlap_safe(&fg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect) ||
            !src_dst_overlap_safe(&bg, dst_bus_base, dst_pixel_addr,
                                  dst->stride_bytes, dst_bpp, cmd->rect))
          {
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_OVERLAP_HAZARD);
          }
        has_fg = true;
        has_bg = true;
        color = cmd->u.mask_blend.color_argb8888;
        break;

      default:
        return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_OP);
    }

  if (out_hw_op != NULL)
    {
      out_hw_op->dst_addr = dst_pixel_addr;
      out_hw_op->fg_addr = has_fg ? fg.pixel_addr : (uintptr_t)0u;
      out_hw_op->bg_addr = has_bg ? bg.pixel_addr : (uintptr_t)0u;
      out_hw_op->color_argb8888 = color;
      out_hw_op->dst_stride_bytes = dst->stride_bytes;
      out_hw_op->fg_stride_bytes = has_fg ? fg.stride_bytes : 0u;
      out_hw_op->bg_stride_bytes = has_bg ? bg.stride_bytes : 0u;
      out_hw_op->width = cmd->rect.width;
      out_hw_op->height = cmd->rect.height;
      out_hw_op->op = hw_op_code;
      out_hw_op->dst_format = (uint8_t)dst->format;
      out_hw_op->fg_format = has_fg ? fg.format : 0u;
      out_hw_op->bg_format = has_bg ? bg.format : 0u;
      out_hw_op->fg_alpha_mode = alpha_mode;
      out_hw_op->fg_alpha = alpha_val;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Phase 2 Two-Pass Cache Coherency (Pass A: dst write, Pass B: src read)
 * =========================================================================
 */

static os_result sync_batch_surfaces(const os_gfx2d_dev *d,
                                     const os_gfx2d_cmd *cmds,
                                     uint32_t count)
{
  uint32_t idx;
  os_result res;

  /* Pass A: clean+invalidate any overlapping CPU dirty bands on destinations */
  for (idx = 0u; idx < count; idx++)
    {
      const os_gfx2d_cmd *cmd = &cmds[idx];
      uint16_t row0 = cmd->rect.y;
      uint16_t row1 = (uint16_t)(row0 + cmd->rect.height);

      res = os_surface_prepare_hw_write(cmd->dst, row0, row1, OS_DOMAIN_GFX2D);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  /* Pass B: clean any remaining overlapping CPU dirty bands on read sources */
  for (idx = 0u; idx < count; idx++)
    {
      const os_gfx2d_cmd *cmd = &cmds[idx];
      uint16_t h = cmd->rect.height;

      switch (cmd->op)
        {
          case OS_GFX2D_OP_FILL:
            break;

          case OS_GFX2D_OP_FILL_BLEND:
            if (!fill_blend_is_opaque_fastpath(
                    d, cmd->u.fill_blend.color_argb8888))
              {
                res = os_surface_prepare_hw_read(
                    cmd->u.fill_blend.bg,
                    cmd->u.fill_blend.bg_y,
                    (uint16_t)(cmd->u.fill_blend.bg_y + h),
                    OS_DOMAIN_GFX2D);
                if (res.code != OS_OK)
                  {
                    return res;
                  }
              }
            break;

          case OS_GFX2D_OP_BLIT:
            res = os_surface_prepare_hw_read(
                cmd->u.blit.src,
                cmd->u.blit.src_y,
                (uint16_t)(cmd->u.blit.src_y + h),
                OS_DOMAIN_GFX2D);
            if (res.code != OS_OK)
              {
                return res;
              }
            break;

          case OS_GFX2D_OP_BLEND:
            res = os_surface_prepare_hw_read(
                cmd->u.blend.fg,
                cmd->u.blend.fg_y,
                (uint16_t)(cmd->u.blend.fg_y + h),
                OS_DOMAIN_GFX2D);
            if (res.code != OS_OK)
              {
                return res;
              }
            res = os_surface_prepare_hw_read(
                cmd->u.blend.bg,
                cmd->u.blend.bg_y,
                (uint16_t)(cmd->u.blend.bg_y + h),
                OS_DOMAIN_GFX2D);
            if (res.code != OS_OK)
              {
                return res;
              }
            break;

          case OS_GFX2D_OP_BLEND_BG:
            res = os_surface_prepare_hw_read(
                cmd->u.blend_bg.fg,
                cmd->u.blend_bg.fg_y,
                (uint16_t)(cmd->u.blend_bg.fg_y + h),
                OS_DOMAIN_GFX2D);
            if (res.code != OS_OK)
              {
                return res;
              }
            break;

          case OS_GFX2D_OP_MASK_BLEND:
            res = os_surface_prepare_hw_read(
                cmd->u.mask_blend.mask,
                cmd->u.mask_blend.mask_y,
                (uint16_t)(cmd->u.mask_blend.mask_y + h),
                OS_DOMAIN_GFX2D);
            if (res.code != OS_OK)
              {
                return res;
              }
            res = os_surface_prepare_hw_read(
                cmd->u.mask_blend.bg,
                cmd->u.mask_blend.bg_y,
                (uint16_t)(cmd->u.mask_blend.bg_y + h),
                OS_DOMAIN_GFX2D);
            if (res.code != OS_OK)
              {
                return res;
              }
            break;

          default:
            return gfx2d_err(OS_INVALID_ARGUMENT, OS_GFX2D_ERR_INVALID_OP);
        }
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Phase 3 Iterative OS_PENDING / OS_OK Execution & ISR Chaining
 * =========================================================================
 */

/* Caller holds priv->lock. Returns true when the current chunk is finished
 * (all ops done, cancelled, or error latched) and false when an async op is
 * in flight awaiting os_gfx2d_backend_on_done().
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
                               const struct os_gfx2d_session *sess,
                               uint32_t start_abort_seq,
                               uint32_t chunk_len,
                               bool has_more_chunks,
                               os_deadline deadline,
                               uint32_t *out_chunk_done)
{
  gfx2d_sync_priv *priv = dev_priv(d);
  irqstate_t flags;
  bool done_now;
  bool need_abort_hw;
  bool was_cancelled;
  os_result wait_res = OS_RESULT_OK;
  os_result abort_res = OS_RESULT_OK;
  os_result err;
  uint32_t chunk_done;

  os_typed_sem_drain(&priv->batch_done_sem);

  flags = spin_lock_irqsave(&priv->lock);
  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      *out_chunk_done = 0u;
      return gfx2d_err(OS_IO_ERROR, OS_GFX2D_ERR_ABORT_TIMEOUT);
    }

  if (sess->closing || sess->abort_seq != start_abort_seq)
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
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

  done_now = launch_ops_locked(d);
  if (done_now)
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
      spin_unlock_irqrestore(&priv->lock, flags);
      *out_chunk_done = chunk_done;
      return err;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  for (;;)
    {
      wait_res = os_typed_sem_wait_deadline(&priv->batch_done_sem,
                                            deadline,
                                            OS_DOMAIN_GFX2D);
      flags = spin_lock_irqsave(&priv->lock);
      if (!d->batch_hw_running || d->batch_cancel_req ||
          wait_res.code != OS_OK)
        {
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  need_abort_hw = d->batch_hw_running;
  was_cancelled = d->batch_cancel_req || sess->closing ||
                  (sess->abort_seq != start_abort_seq);
  if (need_abort_hw)
    {
      d->batch_cancel_req = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      abort_res = os_typed_norm_res(d->hw->ops->abort_hw(d->hw),
                                    OS_DOMAIN_GFX2D);

      flags = spin_lock_irqsave(&priv->lock);
    }

  /* Re-read final chunk_completed AFTER abort_hw() returns so any completion
   * IRQ that retired an op immediately before abort_hw() is counted honestly.
   */
  chunk_done = d->chunk_completed;
  err = d->batch_err;
  was_cancelled = was_cancelled || sess->closing ||
                  (sess->abort_seq != start_abort_seq);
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
      if (was_cancelled)
        {
          d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
          err = gfx2d_res(OS_CANCELLED);
        }
      else
        {
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
          err = (wait_res.code != OS_OK)
                  ? gfx2d_res(wait_res.code)
                  : gfx2d_res(OS_TIMEOUT);
        }
    }
  else if (err.code == OS_OK && has_more_chunks)
    {
      if (was_cancelled)
        {
          d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
          err = gfx2d_res(OS_CANCELLED);
        }
      else if (wait_res.code != OS_OK)
        {
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
          err = gfx2d_res(wait_res.code);
        }
    }

  spin_unlock_irqrestore(&priv->lock, flags);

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
  irqstate_t flags;
  bool wake = false;

  if (backend == NULL || backend->owner == NULL)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!d->initialized || !d->batch_active || !d->batch_hw_running)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  if (status.code == OS_OK)
    {
      const os_gfx2d_hw_op *done_op = &d->chunk_ops[d->chunk_index];
      d->chunk_completed++;
      d->chunk_index++;
      d->op_count++;
      d->pixel_count += (uint64_t)done_op->width * (uint64_t)done_op->height;
      wake = launch_ops_locked(d);
    }
  else
    {
      d->batch_err = os_typed_norm_res(status, OS_DOMAIN_GFX2D);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      d->batch_hw_running = false;
      wake = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->batch_done_sem);
    }
}

void os_gfx2d_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_gfx2d_registry);
  irqstate_t gflags = spin_lock_irqsave(&g_gfx2d_registry.lock);

  g_gfx2d_next_session_id = 0u;
  g_gfx2d_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, gflags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_gfx2d_dev *d = dev_from_reg_node(cur);
      gfx2d_sync_priv *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          bool was_open;
          bool lc_locked;
          bool wake_batch;
          struct os_gfx2d_session *s;
          gfx2d_hw_waiter *wake_waiters;
          irqstate_t flags;

          /* Phase A: Serialize with open/close via lifecycle_lock to block new
           * opens, mark all existing sessions closing + abort_seq++, and wake
           * all blocked HW-owner waiters and active batch waiters.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_GFX2D).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          d->initialized = false;
          d->registered = false;
          for (s = d->sessions_head; s != NULL; s = s->next)
            {
              s->closing = true;
              s->abort_seq++;
            }
          d->batch_cancel_req = true;
          wake_batch = (d->batch_active || d->batch_hw_running);
          wake_waiters = detach_session_waiters_locked(priv, NULL);
          spin_unlock_irqrestore(&priv->lock, flags);

          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          post_detached_waiters(wake_waiters);
          if (wake_batch)
            {
              (void)nxsem_post(&priv->batch_done_sem);
            }

          /* Phase B: Wait OUTSIDE lifecycle_lock until all session active_ops
           * and any concurrent close_in_progress complete cleanly.
           */
          for (;;)
            {
              bool has_close_in_progress = false;
              bool has_active_ops = false;
              gfx2d_close_waiter cw;
              bool cw_inited = false;
              bool armed_cw = false;

              flags = spin_lock_irqsave(&priv->lock);
              for (s = d->sessions_head; s != NULL; s = s->next)
                {
                  if (s->close_in_progress)
                    {
                      has_close_in_progress = true;
                    }
                  if (s->active_ops > 0u)
                    {
                      has_active_ops = true;
                    }
                }
              spin_unlock_irqrestore(&priv->lock, flags);

              if (!has_close_in_progress && !has_active_ops)
                {
                  break;
                }

              if (has_active_ops)
                {
                  memset(&cw, 0, sizeof(cw));
                  if (nxsem_init(&cw.sem, 0, 0) == 0)
                    {
                      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
                      cw_inited = true;
                    }

                  flags = spin_lock_irqsave(&priv->lock);
                  for (s = d->sessions_head; s != NULL; s = s->next)
                    {
                      if (s->active_ops > 0u && s->close_waiter == NULL &&
                          cw_inited)
                        {
                          s->close_waiter = &cw;
                          armed_cw = true;
                          break;
                        }
                    }
                  spin_unlock_irqrestore(&priv->lock, flags);

                  if (armed_cw)
                    {
                      (void)os_typed_sem_wait_deadline(&cw.sem,
                                                       OS_DEADLINE_INFINITE,
                                                       OS_DOMAIN_GFX2D);
                    }
                  else
                    {
                      os_typed_sleep_us(1000u);
                    }

                  if (cw_inited)
                    {
                      (void)nxsem_destroy(&cw.sem);
                    }
                }
              else
                {
                  os_typed_sleep_us(1000u);
                }
            }

          /* Phase C: Re-acquire lifecycle_lock, detach sessions, tear down HW,
           * free dynamic sessions, and destroy sync primitives.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_GFX2D).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          was_open = (d->open_count > 0u);
          d->batch_active = false;
          d->batch_hw_running = false;
          d->open_count = 0u;
          s = d->sessions_head;
          d->sessions_head = NULL;
          priv->hw_owner = NULL;
          priv->wait_head = NULL;
          spin_unlock_irqrestore(&priv->lock, flags);

          if (was_open && d->hw != NULL && d->hw->ops != NULL)
            {
              if (d->hw->ops->abort_hw != NULL)
                {
                  (void)d->hw->ops->abort_hw(d->hw);
                }
              if (d->hw->ops->session_close != NULL)
                {
                  d->hw->ops->session_close(d->hw);
                }
            }

          if (d->hw != NULL)
            {
              d->hw->owner = NULL;
            }

          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          while (s != NULL)
            {
              struct os_gfx2d_session *s_next = s->next;
              os_typed_free(s);
              s = s_next;
            }

          (void)nxsem_destroy(&priv->batch_done_sem);
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          d->registered = false;
          d->faulted = false;
        }

      cur = next;
    }
}

os_result os_gfx2d_register_device(const os_device_desc *dev,
                                   os_gfx2d_backend *backend)
{
  os_gfx2d_dev *d;
  const os_gfx2d_family_config_t *fcfg;
  gfx2d_sync_priv *priv;
  uint16_t raw_surf_align;
  uint16_t raw_src_align;
  uint32_t eff_align;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_GFX2D || backend == NULL ||
      backend->ops == NULL || backend->ops->start == NULL ||
      backend->ops->abort_hw == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_gfx2d_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u ||
      backend->dma_master_id >= 64u ||
      backend->info.max_width == 0u ||
      backend->info.max_height == 0u ||
      backend->info.supported_dst_formats == 0u ||
      (backend->info.supported_dst_formats & ~GFX2D_KNOWN_FMT_MASK) != 0u ||
      (backend->info.supported_src_formats & ~GFX2D_KNOWN_FMT_MASK) != 0u ||
      !is_pow2_or_zero_u16(backend->info.surface_align_bytes) ||
      !is_pow2_or_zero_u16(backend->info.src_align_bytes))
    {
      return gfx2d_res(OS_CONFIG_CONFLICT);
    }

  raw_surf_align = (backend->info.surface_align_bytes == 0u)
                     ? 1u
                     : backend->info.surface_align_bytes;
  raw_src_align = (backend->info.src_align_bytes == 0u)
                    ? 1u
                    : backend->info.src_align_bytes;
  eff_align = os_surface_effective_align((uint32_t)raw_surf_align);
  if (eff_align == 0u || eff_align > UINT16_MAX)
    {
      return gfx2d_res(OS_CONFIG_CONFLICT);
    }

  d = (os_gfx2d_dev *)(uintptr_t)dev->runtime;
  if (backend->owner != NULL && backend->owner != d)
    {
      return gfx2d_res(OS_BUSY);
    }

  priv = dev_priv(d);
  if (d->initialized && d->open_count > 0u)
    {
      return gfx2d_res(OS_BUSY);
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      priv = dev_priv(d);
      spin_lock_init(&priv->lock);
      if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
        {
          return gfx2d_res(OS_NO_MEMORY);
        }
      if (nxsem_init(&priv->batch_done_sem, 0, 0) != 0)
        {
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          return gfx2d_res(OS_NO_MEMORY);
        }
      (void)nxsem_set_protocol(&priv->batch_done_sem, SEM_PRIO_NONE);
      d->initialized = true;
      newly_init = true;
    }

  d->dev = dev;
  d->hw = backend;
  d->config = *fcfg;
  d->info = backend->info;
  d->info.surface_align_bytes = (uint16_t)eff_align;
  d->info.src_align_bytes = raw_src_align;
  d->info.batch_chunk_size = (uint8_t)CONFIG_OS_GFX2D_BATCH_CHUNK;
  backend->info.surface_align_bytes = d->info.surface_align_bytes;
  backend->info.src_align_bytes = d->info.src_align_bytes;
  backend->info.batch_chunk_size = d->info.batch_chunk_size;
  priv->hw_surface_align = raw_surf_align;
  backend->owner = d;

  if (!d->registered)
    {
      if (os_typed_reg_add(&g_gfx2d_registry, &priv->reg_node).code != OS_OK)
        {
          backend->owner = NULL;
          if (newly_init)
            {
              (void)nxsem_destroy(&priv->batch_done_sem);
              os_typed_pi_lock_destroy(&priv->lifecycle_lock);
              d->initialized = false;
            }
          return gfx2d_res(OS_NO_MEMORY);
        }
      d->registered = true;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_gfx2d_open_device(const struct os_device_desc *dev,
                               os_gfx2d *out)
{
  os_gfx2d_dev *d;
  gfx2d_sync_priv *priv;
  struct os_gfx2d_session *sess;
  uint16_t session_id = 0u;
  uint16_t gen;
  uint32_t tries;
  bool first_open;
  bool found_id = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (dev == NULL || out == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return gfx2d_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_GFX2D)
    {
      return gfx2d_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return gfx2d_res(OS_UNAVAILABLE);
    }

  d = (os_gfx2d_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      return gfx2d_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_GFX2D);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return gfx2d_res(OS_UNAVAILABLE);
    }
  if (d->open_count == UINT16_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return gfx2d_res(OS_NO_MEMORY);
    }
  first_open = (d->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  sess = (struct os_gfx2d_session *)os_typed_zalloc(sizeof(*sess));
  if (sess == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return gfx2d_res(OS_NO_MEMORY);
    }

  if (first_open)
    {
      if (d->hw->ops->session_open != NULL)
        {
          res = os_typed_norm_res(d->hw->ops->session_open(d->hw),
                                  OS_DOMAIN_GFX2D);
          if (res.code != OS_OK)
            {
              os_typed_free(sess);
              os_typed_pi_lock_release(&priv->lifecycle_lock);
              return res;
            }
        }

      os_typed_sem_drain(&priv->batch_done_sem);
      flags = spin_lock_irqsave(&priv->lock);
      priv->wait_head = NULL;
      priv->hw_owner = NULL;
      d->chunk_index = 0u;
      d->chunk_len = 0u;
      d->chunk_completed = 0u;
      d->batch_active = false;
      d->batch_hw_running = false;
      d->batch_cancel_req = false;
      d->batch_err = OS_RESULT_OK;
      d->faulted = false;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  for (tries = 0u; tries <= (uint32_t)UINT16_MAX; tries++)
    {
      uint16_t cand = g_gfx2d_next_session_id++;
      if (!session_id_in_use_locked(cand))
        {
          session_id = cand;
          found_id = true;
          break;
        }
    }

  if (!found_id)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      if (first_open && d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }
      os_typed_free(sess);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return gfx2d_res(OS_NO_MEMORY);
    }

  g_gfx2d_next_session_gen = os_handle_next_gen(g_gfx2d_next_session_gen);
  gen = g_gfx2d_next_session_gen;

  sess->session_id = session_id;
  sess->generation = gen;
  sess->open = true;
  sess->next = d->sessions_head;
  d->sessions_head = sess;
  d->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = os_handle_pack(session_id, gen);
  return OS_RESULT_OK;
}

os_result os_gfx2d_open(const os_gfx2d_alias *alias, os_gfx2d *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_GFX2D, &dev);
  if (res.code != OS_OK)
    {
      return gfx2d_res(res.code);
    }

  return os_gfx2d_open_device(dev, out);
}

os_result os_gfx2d_open_path(const char *path, os_gfx2d *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (path == NULL || out == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_GFX2D, &dev);
  if (res.code != OS_OK)
    {
      return gfx2d_res(res.code);
    }

  return os_gfx2d_open_device(dev, out);
}

os_result os_gfx2d_abort(os_gfx2d gfx)
{
  uint16_t session_id;
  uint16_t gen;
  os_gfx2d_dev *d = NULL;
  gfx2d_sync_priv *priv;
  struct os_gfx2d_session *sess;
  gfx2d_hw_waiter *wake_waiters;
  bool wake_batch = false;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(gfx.v, &session_id, &gen))
    {
      return gfx2d_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  sess->abort_seq++;
  wake_waiters = detach_session_waiters_locked(priv, sess);
  if (priv->hw_owner == sess && d->batch_active && !d->batch_cancel_req)
    {
      d->batch_cancel_req = true;
      wake_batch = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);

  post_detached_waiters(wake_waiters);
  if (wake_batch)
    {
      (void)nxsem_post(&priv->batch_done_sem);
    }

  return OS_RESULT_OK;
}

os_result os_gfx2d_close(os_gfx2d gfx, os_deadline deadline)
{
  uint16_t session_id;
  uint16_t gen;
  os_gfx2d_dev *d = NULL;
  gfx2d_sync_priv *priv;
  struct os_gfx2d_session *sess;
  struct os_gfx2d_session **pp;
  gfx2d_hw_waiter *wake_waiters;
  gfx2d_close_waiter cw;
  bool cw_armed = false;
  bool wake_batch = false;
  bool last_close = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return gfx2d_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(gfx.v, &session_id, &gen))
    {
      return gfx2d_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  if (sess->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_BUSY);
    }

  sess->close_in_progress = true;
  sess->closing = true;
  sess->abort_seq++;
  wake_waiters = detach_session_waiters_locked(priv, sess);
  if (priv->hw_owner == sess && d->batch_active && !d->batch_cancel_req)
    {
      d->batch_cancel_req = true;
      wake_batch = true;
    }

  if (sess->active_ops > 0u)
    {
      memset(&cw, 0, sizeof(cw));
      if (nxsem_init(&cw.sem, 0, 0) != 0)
        {
          sess->close_in_progress = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
          post_detached_waiters(wake_waiters);
          if (wake_batch)
            {
              (void)nxsem_post(&priv->batch_done_sem);
            }
          return gfx2d_res(OS_NO_MEMORY);
        }
      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
      sess->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);

  post_detached_waiters(wake_waiters);
  if (wake_batch)
    {
      (void)nxsem_post(&priv->batch_done_sem);
    }

  /* Drain active_ops OUTSIDE lifecycle_lock so sibling sessions never stall. */
  if (cw_armed)
    {
      for (;;)
        {
          os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                      deadline,
                                                      OS_DOMAIN_GFX2D);
          bool claimed;
          bool still_busy;

          flags = spin_lock_irqsave(&priv->lock);
          claimed = cw.poster_claiming;
          if (!claimed)
            {
              still_busy = (sess->active_ops > 0u);
              if (still_busy && wres.code == OS_OK)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
                  continue;
                }
              if (sess->close_waiter == &cw)
                {
                  sess->close_waiter = NULL;
                }
              if (still_busy)
                {
                  /* Keep sess->closing = true so retries drain cleanly. */
                  sess->close_in_progress = false;
                }
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_destroy(&cw.sem);
              if (still_busy)
                {
                  return gfx2d_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_GFX2D);
            }
          (void)nxsem_destroy(&cw.sem);
          break;
        }
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 deadline,
                                 OS_DOMAIN_GFX2D);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      sess->close_in_progress = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return gfx2d_res(res.code);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  pp = &d->sessions_head;
  while (*pp != NULL)
    {
      if (*pp == sess)
        {
          *pp = sess->next;
          sess->next = NULL;
          break;
        }
      pp = &(*pp)->next;
    }
  sess->open = false;
  sess->close_in_progress = false;
  if (d->open_count > 0u)
    {
      d->open_count--;
    }
  last_close = (d->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);

  os_typed_free(sess);

  if (last_close)
    {
      if (d->hw != NULL && d->hw->ops != NULL &&
          d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }

      flags = spin_lock_irqsave(&priv->lock);
      d->faulted = false;
      d->batch_active = false;
      d->batch_hw_running = false;
      d->batch_cancel_req = false;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * ISR-Safe Info & Telemetry Snapshots
 * =========================================================================
 */

os_result os_gfx2d_get_info(os_gfx2d gfx, os_gfx2d_info *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_gfx2d_dev *d = NULL;
  gfx2d_sync_priv *priv;
  struct os_gfx2d_session *sess;
  os_gfx2d_info snap;
  uint16_t raw_align;
  uint32_t eff_align;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (!os_handle_unpack(gfx.v, &session_id, &gen))
    {
      return gfx2d_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }
  snap = d->info;
  raw_align = priv->hw_surface_align;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);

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
  uint16_t session_id;
  uint16_t gen;
  os_gfx2d_dev *d = NULL;
  gfx2d_sync_priv *priv;
  struct os_gfx2d_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (!os_handle_unpack(gfx.v, &session_id, &gen))
    {
      return gfx2d_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_gfx2d_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
      return gfx2d_res(OS_NOT_FOUND);
    }

  out->op_count = d->op_count;
  out->batch_count = d->batch_count;
  out->pixel_count = d->pixel_count;
  out->error_count = d->error_count;
  out->abort_count = d->abort_count;
  out->timeout_count = d->timeout_count;
  out->open_sessions = d->open_count;
  out->busy = (priv->hw_owner != NULL || d->batch_active || d->batch_hw_running);
  out->faulted = d->faulted;

  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_gfx2d_registry.lock, list_flags);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Offscreen Writable Surface Alloc / Wrap
 * =========================================================================
 */

static os_result check_surface_spec_format(const os_gfx2d_dev *d,
                                           const os_surface_spec *spec)
{
  uint32_t allowed;

  if (spec == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  if (os_pixel_format_bpp(spec->format) == 0u)
    {
      return gfx2d_err(OS_UNSUPPORTED, OS_GFX2D_ERR_FORMAT_MISMATCH);
    }

  allowed = d->info.supported_src_formats | d->info.supported_dst_formats;
  if ((allowed & OS_PIXEL_FMT_BIT(spec->format)) == 0u)
    {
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
  struct os_gfx2d_session *sess = NULL;
  gfx2d_sync_priv *priv;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (up_interrupt_context())
    {
      return gfx2d_res(OS_INVALID_CONTEXT);
    }

  if (spec == NULL || out_surf == NULL ||
      (policy != OS_DMA_ALLOC_FAST && policy != OS_DMA_ALLOC_LARGE))
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(gfx, &d, &sess, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = check_surface_spec_format(d, spec);
  if (res.code == OS_OK)
    {
      priv = dev_priv(d);
      res = os_surface_alloc_for_master(d->hw->dma_master_id,
                                        policy,
                                        priv->hw_surface_align,
                                        spec,
                                        0u,
                                        OS_DOMAIN_GFX2D,
                                        out_surf);
    }

  release_session_op(d, sess);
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
  struct os_gfx2d_session *sess = NULL;
  gfx2d_sync_priv *priv;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (up_interrupt_context())
    {
      return gfx2d_res(OS_INVALID_CONTEXT);
    }

  if (cpu_addr == NULL || spec == NULL || out_surf == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(gfx, &d, &sess, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = check_surface_spec_format(d, spec);
  if (res.code == OS_OK)
    {
      priv = dev_priv(d);
      res = os_surface_wrap_for_master(d->hw->dma_master_id,
                                       priv->hw_surface_align,
                                       cpu_addr,
                                       size_bytes,
                                       stride_bytes,
                                       spec,
                                       0u,
                                       OS_DOMAIN_GFX2D,
                                       out_surf);
    }

  release_session_op(d, sess);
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
  struct os_gfx2d_session *sess = NULL;
  gfx2d_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint32_t total_completed = 0u;
  uint32_t idx;
  uint32_t offset;
  os_result res;

  if (out_completed != NULL)
    {
      *out_completed = 0u;
    }

  if (up_interrupt_context())
    {
      return gfx2d_res(OS_INVALID_CONTEXT);
    }

  if (count > 0u && cmds == NULL)
    {
      return gfx2d_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(gfx, &d, &sess, &start_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (count == 0u)
    {
      release_session_op(d, sess);
      return OS_RESULT_OK;
    }

  priv = dev_priv(d);
  res = acquire_hw_owner(d, sess, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(d, sess);
      return res;
    }

  /* Phase 1: atomic full-batch validation; fill chunk 0 in place (zero second
   * os_dma_resolve_range() on single-chunk batches where count <= BATCH_CHUNK).
   */
  for (idx = 0u; idx < count; idx++)
    {
      os_gfx2d_hw_op *slot = (idx < (uint32_t)CONFIG_OS_GFX2D_BATCH_CHUNK)
                               ? &d->chunk_ops[idx]
                               : NULL;
      res = validate_and_resolve_cmd(d, &cmds[idx], slot);
      if (res.code != OS_OK)
        {
          release_hw_owner(priv);
          release_session_op(d, sess);
          return res;
        }
    }

  /* Phase 2: two-pass dual row-band cache sync (dst write before src read) */
  res = sync_batch_surfaces(d, cmds, count);
  if (res.code != OS_OK)
    {
      release_hw_owner(priv);
      release_session_op(d, sess);
      return res;
    }

  /* Phase 3: chunked execution */
  res = OS_RESULT_OK;
  for (offset = 0u; offset < count; )
    {
      uint32_t remain = count - offset;
      uint32_t chunk_len = (remain > (uint32_t)CONFIG_OS_GFX2D_BATCH_CHUNK)
                             ? (uint32_t)CONFIG_OS_GFX2D_BATCH_CHUNK
                             : remain;
      uint32_t chunk_done = 0u;

      if (offset > 0u)
        {
          for (idx = 0u; idx < chunk_len; idx++)
            {
              res = validate_and_resolve_cmd(d, &cmds[offset + idx],
                                             &d->chunk_ops[idx]);
              if (res.code != OS_OK)
                {
                  break;
                }
            }
          if (res.code != OS_OK)
            {
              break;
            }
        }

      res = execute_chunk(d, sess, start_abort_seq, chunk_len,
                          (offset + chunk_len) < count,
                          deadline, &chunk_done);
      total_completed += chunk_done;
      offset += chunk_len;
      if (res.code != OS_OK)
        {
          break;
        }
    }

  if (res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->lock);
      d->batch_count++;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  if (out_completed != NULL)
    {
      *out_completed = total_completed;
    }

  release_hw_owner(priv);
  release_session_op(d, sess);
  return res;
}
