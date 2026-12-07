#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <drivers/typed/jpeg/jpeg_internal.h>

#include <nuttx/typed/backend/jpeg.h>
#include <nuttx/typed/backend/jpeg_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/surface.h>
#include <stdatomic.h>
#include <string.h>

/* Lock hierarchy (strictly monotone across all paths):
 *   lifecycle_lock (os_typed_pi_lock)
 *     < hw_owner (FIFO waiter queue: multi-session serialization)
 *       < g_jpeg_registry.lock
 *         < priv->lock
 *           < backend internal lock
 */

typedef struct jpeg_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} jpeg_close_waiter;

struct os_jpeg_session
{
  struct os_jpeg_session *next;
  jpeg_close_waiter      *close_waiter;
  uint32_t                active_ops;
  uint32_t                abort_seq;
  uint16_t                session_id;
  uint16_t                generation;
  bool                    open;
  bool                    closing;
  bool                    close_in_progress;
};

typedef struct jpeg_hw_waiter
{
  struct jpeg_hw_waiter  *next;
  struct jpeg_hw_waiter  *wake_next;
  sem_t                   sem;
  struct os_jpeg_session *session;
  bool                    granted;
  bool                    poster_claiming;
} jpeg_hw_waiter;

typedef struct jpeg_sync_priv
{
  spinlock_t              lock;
  os_typed_pi_lock        lifecycle_lock;
  os_typed_reg_node       reg_node;
  jpeg_hw_waiter         *wait_head;
  struct os_jpeg_session *hw_owner;
  atomic_bool             cancel_flag;
  uint16_t                hw_surface_align;
} jpeg_sync_priv;

_Static_assert(sizeof(os_jpeg) == 4u, "os_jpeg handle must be 4 bytes");
_Static_assert(sizeof(jpeg_sync_priv) <=
                 sizeof(((struct os_jpeg_dev *)0)->sync_storage),
               "os_jpeg_dev.sync_storage too small for jpeg_sync_priv");
_Static_assert(_Alignof(jpeg_sync_priv) <= _Alignof(uint64_t),
               "os_jpeg_dev.sync_storage alignment mismatch");

static os_typed_registry g_jpeg_registry = OS_TYPED_REGISTRY_INIT;
static uint16_t g_jpeg_next_session_id;
static uint16_t g_jpeg_next_session_gen;

/* =========================================================================
 * Container, Alignment & Session Lookup Helpers
 * =========================================================================
 */

static inline bool is_pow2_or_zero_u16(uint16_t v)
{
  return v == 0u || (v & (uint16_t)(v - 1u)) == 0u;
}

static inline jpeg_sync_priv *dev_priv(os_jpeg_dev *d)
{
  return (jpeg_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline const jpeg_sync_priv *dev_priv_const(const os_jpeg_dev *d)
{
  return (const jpeg_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_jpeg_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(node, jpeg_sync_priv, reg_node);
  return (os_jpeg_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_jpeg_dev, sync_storage));
}

static inline void set_cancel_locked(os_jpeg_dev *d,
                                     jpeg_sync_priv *priv,
                                     bool value)
{
  d->job_cancel_req = value;
  atomic_store_explicit(&priv->cancel_flag, value, memory_order_release);
}

static struct os_jpeg_session *find_session_locked(uint16_t session_id,
                                                   uint16_t gen,
                                                   os_jpeg_dev **out_dev)
{
  os_typed_reg_node *node = g_jpeg_registry.head;

  while (node != NULL)
    {
      os_jpeg_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_jpeg_session *s = d->sessions_head;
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
  os_typed_reg_node *node = g_jpeg_registry.head;

  while (node != NULL)
    {
      os_jpeg_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_jpeg_session *s = d->sessions_head;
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

static os_result acquire_session_op(os_jpeg handle,
                                    os_jpeg_dev **out_dev,
                                    struct os_jpeg_session **out_sess,
                                    uint32_t *out_abort_seq)
{
  uint16_t session_id;
  uint16_t gen;
  os_jpeg_dev *d = NULL;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(handle.v, &session_id, &gen))
    {
      return jpeg_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  sess->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = sess->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

  *out_dev = d;
  *out_sess = sess;
  return OS_RESULT_OK;
}

static void release_session_op(os_jpeg_dev *d, struct os_jpeg_session *sess)
{
  jpeg_sync_priv *priv = dev_priv(d);
  jpeg_close_waiter *wake_cw = NULL;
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

static jpeg_hw_waiter *detach_session_waiters_locked(
    jpeg_sync_priv *priv,
    const struct os_jpeg_session *sess)
{
  jpeg_hw_waiter **pp = &priv->wait_head;
  jpeg_hw_waiter *wake_head = NULL;
  jpeg_hw_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      jpeg_hw_waiter *cur = *pp;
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

static void post_detached_waiters(jpeg_hw_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      jpeg_hw_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static void release_hw_owner(jpeg_sync_priv *priv)
{
  jpeg_hw_waiter *next_owner = NULL;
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

static os_result acquire_hw_owner(os_jpeg_dev *d,
                                  struct os_jpeg_session *sess,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  jpeg_sync_priv *priv = dev_priv(d);
  jpeg_hw_waiter w;
  jpeg_hw_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (sess->closing || sess->abort_seq != start_abort_seq)
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
      return jpeg_res(OS_CANCELLED);
    }

  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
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
      return jpeg_res(OS_NO_MEMORY);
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

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_JPEG);

  flags = spin_lock_irqsave(&priv->lock);
  if (!w.poster_claiming)
    {
      jpeg_hw_waiter **pp = &priv->wait_head;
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
      return jpeg_res(code);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wres.code != OS_OK)
    {
      (void)os_typed_sem_wait_deadline(&w.sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_JPEG);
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
          return jpeg_res(OS_CANCELLED);
        }
      if (faulted)
        {
          release_hw_owner(priv);
          return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
        }
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->lock);
  d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
  spin_unlock_irqrestore(&priv->lock, flags);
  return jpeg_res(OS_CANCELLED);
}

/* =========================================================================
 * Surface Descriptor Validation Helpers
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

static bool encode_chroma_supported(os_jpeg_chroma chroma, uint32_t caps)
{
  switch (chroma)
    {
      case OS_JPEG_CHROMA_420:
        return (caps & OS_JPEG_CAP_CHROMA_420) != 0u;
      case OS_JPEG_CHROMA_422:
        return (caps & OS_JPEG_CAP_CHROMA_422) != 0u;
      case OS_JPEG_CHROMA_444:
        return (caps & OS_JPEG_CAP_CHROMA_444) != 0u;
      case OS_JPEG_CHROMA_GRAY:
        return (caps & OS_JPEG_CAP_CHROMA_GRAY) != 0u;
      default:
        return false;
    }
}

/* =========================================================================
 * Backend Registration, Lock-Free Cancellation & Family Reset
 * =========================================================================
 */

bool os_jpeg_backend_is_cancelled(const os_jpeg_backend *backend)
{
  const os_jpeg_dev *d;
  const jpeg_sync_priv *priv;

  if (backend == NULL || backend->owner == NULL)
    {
      return false;
    }

  d = backend->owner;
  priv = dev_priv_const(d);
  return atomic_load_explicit(&priv->cancel_flag, memory_order_acquire);
}

void os_jpeg_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_jpeg_registry);
  irqstate_t gflags = spin_lock_irqsave(&g_jpeg_registry.lock);

  g_jpeg_next_session_id = 0u;
  g_jpeg_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_jpeg_registry.lock, gflags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_jpeg_dev *d = dev_from_reg_node(cur);
      jpeg_sync_priv *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          bool was_open;
          bool lc_locked;
          struct os_jpeg_session *s;
          jpeg_hw_waiter *wake_waiters;
          irqstate_t flags;

          /* Phase A: Serialize with open/close via lifecycle_lock to block new
           * opens, mark all existing sessions closing + abort_seq++, signal
           * abort to any running HW job, and wake all blocked HW-owner waiters.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_JPEG).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          d->initialized = false;
          d->registered = false;
          for (s = d->sessions_head; s != NULL; s = s->next)
            {
              s->closing = true;
              s->abort_seq++;
            }
          set_cancel_locked(d, priv, true);
          if (d->job_active && d->hw != NULL && d->hw->ops != NULL &&
              d->hw->ops->signal_abort != NULL)
            {
              d->hw->ops->signal_abort(d->hw);
            }
          wake_waiters = detach_session_waiters_locked(priv, NULL);
          spin_unlock_irqrestore(&priv->lock, flags);

          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          post_detached_waiters(wake_waiters);

          /* Phase B: Wait OUTSIDE lifecycle_lock until all session active_ops
           * and any concurrent close_in_progress complete cleanly.
           */
          for (;;)
            {
              bool has_close_in_progress = false;
              bool has_active_ops = false;
              jpeg_close_waiter cw;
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
                                                       OS_DOMAIN_JPEG);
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
                                     OS_DOMAIN_JPEG).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          was_open = (d->open_count > 0u);
          d->job_active = false;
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
              struct os_jpeg_session *s_next = s->next;
              os_typed_free(s);
              s = s_next;
            }

          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          d->registered = false;
          d->faulted = false;
        }

      cur = next;
    }
}

os_result os_jpeg_register_device(const os_device_desc *dev,
                                  os_jpeg_backend *backend)
{
  os_jpeg_dev *d;
  const os_jpeg_family_config_t *fcfg;
  jpeg_sync_priv *priv;
  uint32_t caps;
  uint16_t raw_surf_align;
  uint16_t raw_src_align;
  uint32_t eff_align;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_JPEG || backend == NULL ||
      backend->ops == NULL || backend->ops->abort_hw == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_jpeg_family_config_t *)(uintptr_t)dev->family_config;
  caps = backend->info.caps;

  if (fcfg->flags != 0u ||
      backend->dma_master_id >= 64u ||
      backend->info.max_width == 0u ||
      backend->info.max_height == 0u ||
      (caps & ~JPEG_KNOWN_CAPS_MASK) != 0u ||
      backend->info.supported_pixel_formats == 0u ||
      (backend->info.supported_pixel_formats & ~JPEG_COLOR_FMT_MASK) != 0u ||
      !is_pow2_or_zero_u16(backend->info.surface_align_bytes) ||
      !is_pow2_or_zero_u16(backend->info.src_align_bytes))
    {
      return jpeg_res(OS_CONFIG_CONFLICT);
    }

  if (backend->mode == OS_JPEG_BACKEND_MCU_YCBCR)
    {
      if ((caps & OS_JPEG_CAP_DIRECT_RGB_DMA) != 0u ||
          backend->info.mcu_buf_bytes < 768u ||
          (backend->info.mcu_buf_bytes % 768u) != 0u)
        {
          return jpeg_res(OS_CONFIG_CONFLICT);
        }

      if (((caps & OS_JPEG_CAP_DECODE) != 0u &&
           backend->ops->decode_mcu == NULL) ||
          ((caps & OS_JPEG_CAP_ENCODE) != 0u &&
           backend->ops->encode_mcu == NULL))
        {
          return jpeg_res(OS_CONFIG_CONFLICT);
        }

      caps |= (uint32_t)OS_JPEG_CAP_SUBRECT_CLIP;
      raw_src_align = 1u;
    }
  else if (backend->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      if (((caps & OS_JPEG_CAP_DECODE) != 0u &&
           backend->ops->decode_rgb == NULL) ||
          ((caps & OS_JPEG_CAP_ENCODE) != 0u &&
           backend->ops->encode_rgb == NULL))
        {
          return jpeg_res(OS_CONFIG_CONFLICT);
        }

      caps |= (uint32_t)OS_JPEG_CAP_DIRECT_RGB_DMA;
      raw_src_align = (backend->info.src_align_bytes == 0u)
                        ? 1u
                        : backend->info.src_align_bytes;
    }
  else
    {
      return jpeg_res(OS_CONFIG_CONFLICT);
    }

  raw_surf_align = (backend->info.surface_align_bytes == 0u)
                     ? 1u
                     : backend->info.surface_align_bytes;
  eff_align = os_surface_effective_align((uint32_t)raw_surf_align);
  if (eff_align == 0u || eff_align > UINT16_MAX)
    {
      return jpeg_res(OS_CONFIG_CONFLICT);
    }

  d = (os_jpeg_dev *)(uintptr_t)dev->runtime;
  if (backend->owner != NULL && backend->owner != d)
    {
      return jpeg_res(OS_BUSY);
    }

  priv = dev_priv(d);
  if (d->initialized && d->open_count > 0u)
    {
      return jpeg_res(OS_BUSY);
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      priv = dev_priv(d);
      spin_lock_init(&priv->lock);
      atomic_init(&priv->cancel_flag, false);
      if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
        {
          return jpeg_res(OS_NO_MEMORY);
        }
      d->initialized = true;
      newly_init = true;
    }

  d->dev = dev;
  d->hw = backend;
  d->config = *fcfg;
  d->info = backend->info;
  d->info.caps = caps;
  d->info.surface_align_bytes = (uint16_t)eff_align;
  d->info.src_align_bytes = raw_src_align;
  if (backend->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      d->info.mcu_buf_bytes = 0u;
    }
  backend->info = d->info;
  priv->hw_surface_align = raw_surf_align;
  backend->owner = d;

  if (!d->registered)
    {
      if (os_typed_reg_add(&g_jpeg_registry, &priv->reg_node).code != OS_OK)
        {
          backend->owner = NULL;
          if (newly_init)
            {
              os_typed_pi_lock_destroy(&priv->lifecycle_lock);
              d->initialized = false;
            }
          return jpeg_res(OS_NO_MEMORY);
        }
      d->registered = true;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_jpeg_open_device(const struct os_device_desc *dev, os_jpeg *out)
{
  os_jpeg_dev *d;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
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
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_JPEG)
    {
      return jpeg_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return jpeg_res(OS_UNAVAILABLE);
    }

  d = (os_jpeg_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      return jpeg_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_JPEG);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return jpeg_res(OS_UNAVAILABLE);
    }

  if (d->open_count == UINT16_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return jpeg_res(OS_NO_MEMORY);
    }

  first_open = (d->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  sess = (struct os_jpeg_session *)os_typed_zalloc(sizeof(*sess));
  if (sess == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return jpeg_res(OS_NO_MEMORY);
    }

  if (first_open)
    {
      if (d->hw->ops->session_open != NULL)
        {
          res = os_typed_norm_res(d->hw->ops->session_open(d->hw),
                                  OS_DOMAIN_JPEG);
          if (res.code != OS_OK)
            {
              os_typed_free(sess);
              os_typed_pi_lock_release(&priv->lifecycle_lock);
              return res;
            }
        }

      flags = spin_lock_irqsave(&priv->lock);
      priv->wait_head = NULL;
      priv->hw_owner = NULL;
      d->job_active = false;
      set_cancel_locked(d, priv, false);
      d->faulted = false;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  for (tries = 0u; tries <= (uint32_t)UINT16_MAX; tries++)
    {
      uint16_t cand = g_jpeg_next_session_id++;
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
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      if (first_open && d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }
      os_typed_free(sess);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return jpeg_res(OS_NO_MEMORY);
    }

  g_jpeg_next_session_gen = os_handle_next_gen(g_jpeg_next_session_gen);
  gen = g_jpeg_next_session_gen;

  sess->session_id = session_id;
  sess->generation = gen;
  sess->open = true;
  sess->next = d->sessions_head;
  d->sessions_head = sess;
  d->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = os_handle_pack(session_id, gen);
  return OS_RESULT_OK;
}

os_result os_jpeg_open(const os_jpeg_alias *alias, os_jpeg *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_JPEG, &dev);
  if (res.code != OS_OK)
    {
      return jpeg_res(res.code);
    }

  return os_jpeg_open_device(dev, out);
}

os_result os_jpeg_open_path(const char *path, os_jpeg *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (path == NULL || out == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_JPEG, &dev);
  if (res.code != OS_OK)
    {
      return jpeg_res(res.code);
    }

  return os_jpeg_open_device(dev, out);
}

os_result os_jpeg_abort(os_jpeg jpeg)
{
  uint16_t session_id;
  uint16_t gen;
  os_jpeg_dev *d = NULL;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
  jpeg_hw_waiter *wake_waiters;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(jpeg.v, &session_id, &gen))
    {
      return jpeg_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  sess->abort_seq++;
  wake_waiters = detach_session_waiters_locked(priv, sess);
  if (priv->hw_owner == sess && d->job_active && !d->job_cancel_req)
    {
      set_cancel_locked(d, priv, true);
      if (d->hw != NULL && d->hw->ops != NULL &&
          d->hw->ops->signal_abort != NULL)
        {
          d->hw->ops->signal_abort(d->hw);
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

  post_detached_waiters(wake_waiters);
  return OS_RESULT_OK;
}

os_result os_jpeg_close(os_jpeg jpeg, os_deadline deadline)
{
  uint16_t session_id;
  uint16_t gen;
  os_jpeg_dev *d = NULL;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
  struct os_jpeg_session **pp;
  jpeg_hw_waiter *wake_waiters;
  jpeg_close_waiter cw;
  bool cw_armed = false;
  bool last_close = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(jpeg.v, &session_id, &gen))
    {
      return jpeg_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  if (sess->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_BUSY);
    }

  sess->close_in_progress = true;
  sess->closing = true;
  sess->abort_seq++;
  wake_waiters = detach_session_waiters_locked(priv, sess);
  if (priv->hw_owner == sess && d->job_active && !d->job_cancel_req)
    {
      set_cancel_locked(d, priv, true);
      if (d->hw != NULL && d->hw->ops != NULL &&
          d->hw->ops->signal_abort != NULL)
        {
          d->hw->ops->signal_abort(d->hw);
        }
    }

  if (sess->active_ops > 0u)
    {
      memset(&cw, 0, sizeof(cw));
      if (nxsem_init(&cw.sem, 0, 0) != 0)
        {
          sess->close_in_progress = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
          post_detached_waiters(wake_waiters);
          return jpeg_res(OS_NO_MEMORY);
        }
      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
      sess->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

  post_detached_waiters(wake_waiters);

  /* Drain active_ops OUTSIDE lifecycle_lock so sibling sessions never stall. */
  if (cw_armed)
    {
      for (;;)
        {
          os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                      deadline,
                                                      OS_DOMAIN_JPEG);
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
                  sess->close_in_progress = false;
                }
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_destroy(&cw.sem);
              if (still_busy)
                {
                  return jpeg_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_JPEG);
            }
          (void)nxsem_destroy(&cw.sem);
          break;
        }
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 deadline,
                                 OS_DOMAIN_JPEG);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      sess->close_in_progress = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return jpeg_res(res.code);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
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
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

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
      d->job_active = false;
      set_cancel_locked(d, priv, false);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * ISR-Safe Info, Telemetry Snapshots & Header Probe
 * =========================================================================
 */

os_result os_jpeg_get_info(os_jpeg jpeg, os_jpeg_info *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_jpeg_dev *d = NULL;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
  os_jpeg_info snap;
  uint16_t raw_align;
  uint32_t eff_align;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (!os_handle_unpack(jpeg.v, &session_id, &gen))
    {
      return jpeg_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }
  snap = d->info;
  raw_align = priv->hw_surface_align;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

  eff_align = os_surface_effective_align((uint32_t)raw_align);
  if (eff_align > 0u && eff_align <= UINT16_MAX)
    {
      snap.surface_align_bytes = (uint16_t)eff_align;
    }

  *out = snap;
  return OS_RESULT_OK;
}

os_result os_jpeg_get_state(os_jpeg jpeg, os_jpeg_state *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_jpeg_dev *d = NULL;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (!os_handle_unpack(jpeg.v, &session_id, &gen))
    {
      return jpeg_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  out->decode_count = d->decode_count;
  out->encode_count = d->encode_count;
  out->pixel_count = d->pixel_count;
  out->error_count = d->error_count;
  out->abort_count = d->abort_count;
  out->timeout_count = d->timeout_count;
  out->open_sessions = d->open_count;
  out->busy = (priv->hw_owner != NULL || d->job_active);
  out->faulted = d->faulted;

  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
  return OS_RESULT_OK;
}

os_result os_jpeg_probe(os_jpeg jpeg,
                        const uint8_t *src,
                        size_t src_len,
                        os_jpeg_image_info *out_info)
{
  uint16_t session_id;
  uint16_t gen;
  os_jpeg_dev *d = NULL;
  jpeg_sync_priv *priv;
  struct os_jpeg_session *sess;
  os_jpeg_info snap;
  os_jpeg_parsed_header parsed;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (out_info != NULL)
    {
      memset(out_info, 0, sizeof(*out_info));
    }

  if (src == NULL || out_info == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (!os_handle_unpack(jpeg.v, &session_id, &gen))
    {
      return jpeg_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_jpeg_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);
      return jpeg_res(OS_NOT_FOUND);
    }
  /* Note: intentionally succeeds even when d->faulted == true. */
  snap = d->info;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_jpeg_registry.lock, list_flags);

  res = os_jpeg_parse_header(src, src_len, &snap, &parsed);
  if (res.code == OS_OK)
    {
      *out_info = parsed.info;
    }

  return res;
}

/* =========================================================================
 * Standalone Writable Surface Alloc / Wrap
 * =========================================================================
 */

static os_result check_surface_spec_format(const os_jpeg_dev *d,
                                           const os_surface_spec *spec)
{
  if (spec == NULL || spec->width == 0u || spec->height == 0u ||
      spec->format == 0u)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (os_pixel_format_bpp(spec->format) == 0u ||
      (d->info.supported_pixel_formats & OS_PIXEL_FMT_BIT(spec->format)) == 0u)
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_FORMAT_UNSUPPORTED);
    }

  return OS_RESULT_OK;
}

os_result os_jpeg_surface_alloc(os_jpeg jpeg,
                                const os_surface_spec *spec,
                                os_dma_alloc_policy policy,
                                os_surface *out_surf)
{
  os_jpeg_dev *d = NULL;
  struct os_jpeg_session *sess = NULL;
  jpeg_sync_priv *priv;
  uint8_t master_id;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (up_interrupt_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  if (spec == NULL || out_surf == NULL ||
      (policy != OS_DMA_ALLOC_FAST && policy != OS_DMA_ALLOC_LARGE))
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(jpeg, &d, &sess, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = check_surface_spec_format(d, spec);
  if (res.code == OS_OK)
    {
      priv = dev_priv(d);
      master_id = (d->hw->dma_master_id != 0u)
                    ? d->hw->dma_master_id
                    : OS_DMA_MASTER_CPU;
      res = os_surface_alloc_for_master(master_id,
                                        policy,
                                        priv->hw_surface_align,
                                        spec,
                                        0u,
                                        OS_DOMAIN_JPEG,
                                        out_surf);
    }

  release_session_op(d, sess);
  return res;
}

os_result os_jpeg_surface_wrap(os_jpeg jpeg,
                               uint8_t *cpu_addr,
                               uint32_t size_bytes,
                               uint32_t stride_bytes,
                               const os_surface_spec *spec,
                               os_surface *out_surf)
{
  os_jpeg_dev *d = NULL;
  struct os_jpeg_session *sess = NULL;
  jpeg_sync_priv *priv;
  uint8_t master_id;
  os_result res;

  if (out_surf != NULL)
    {
      memset(out_surf, 0, sizeof(*out_surf));
    }

  if (up_interrupt_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  if (cpu_addr == NULL || spec == NULL || out_surf == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(jpeg, &d, &sess, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = check_surface_spec_format(d, spec);
  if (res.code == OS_OK)
    {
      priv = dev_priv(d);
      master_id = (d->hw->dma_master_id != 0u)
                    ? d->hw->dma_master_id
                    : OS_DMA_MASTER_CPU;
      res = os_surface_wrap_for_master(master_id,
                                       priv->hw_surface_align,
                                       cpu_addr,
                                       size_bytes,
                                       stride_bytes,
                                       spec,
                                       0u,
                                       OS_DOMAIN_JPEG,
                                       out_surf);
    }

  release_session_op(d, sess);
  return res;
}

/* =========================================================================
 * Synchronous Decode & Encode Pipeline with Canonical abort_hw() Ownership
 * =========================================================================
 */

static os_result begin_active_job(os_jpeg_dev *d,
                                  struct os_jpeg_session *sess,
                                  uint32_t start_abort_seq)
{
  jpeg_sync_priv *priv = dev_priv(d);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (sess->closing || sess->abort_seq != start_abort_seq)
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
      return jpeg_res(OS_CANCELLED);
    }

  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
    }

  d->job_active = true;
  set_cancel_locked(d, priv, false);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

static os_result finish_active_job(os_jpeg_dev *d,
                                   bool is_decode,
                                   uint64_t pixels,
                                   bool hw_invoked,
                                   os_result job_res)
{
  jpeg_sync_priv *priv = dev_priv(d);
  bool latch_fault = false;
  irqstate_t flags;

  job_res = os_typed_norm_res(job_res, OS_DOMAIN_JPEG);

  if (job_res.code != OS_OK && hw_invoked)
    {
      os_result ares = d->hw->ops->abort_hw(d->hw);
      if (ares.code != OS_OK)
        {
          latch_fault = true;
          job_res = jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  d->job_active = false;
  set_cancel_locked(d, priv, false);
  if (latch_fault)
    {
      d->faulted = true;
    }

  if (job_res.code == OS_OK)
    {
      if (is_decode)
        {
          d->decode_count++;
        }
      else
        {
          d->encode_count++;
        }
      d->pixel_count += pixels;
    }
  else if (job_res.code == OS_CANCELLED)
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
    }
  else if (job_res.code == OS_TIMEOUT)
    {
      d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
    }
  else
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  return job_res;
}

os_result os_jpeg_decode(os_jpeg jpeg,
                         const uint8_t *src,
                         size_t src_len,
                         os_surface *dst,
                         const os_jpeg_decode_opts *opts,
                         os_deadline deadline)
{
  os_jpeg_dev *d = NULL;
  struct os_jpeg_session *sess = NULL;
  jpeg_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uintptr_t dst_cpu_base = 0u;
  uintptr_t dst_bus_base = 0u;
  uintptr_t dst_pixel_bus_addr = 0u;
  uint32_t dst_bpp = 0u;
  uint32_t dst_used = 0u;
  os_jpeg_parsed_header parsed;
  uint16_t dst_x;
  uint16_t dst_y;
  bool clip_to_dst;
  uint16_t copy_w;
  uint16_t copy_h;
  bool needs_subrect_clip;
  bool inject_dht;
  bool mapped = false;
  bool hw_invoked = false;
  os_result res;

  if (up_interrupt_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  if (src == NULL || dst == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(jpeg, &d, &sess, &start_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);

  /* Phase 1: Entry pre-validation (before FIFO queue wait) */
  if (!surface_desc_valid(dst, &dst_cpu_base, &dst_bpp, &dst_used))
    {
      release_session_op(d, sess);
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if ((dst->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_PERMISSION_DENIED, OS_JPEG_ERR_SURFACE_READONLY);
    }

  if (dst->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
    }

  if ((d->info.supported_pixel_formats & OS_PIXEL_FMT_BIT(dst->format)) == 0u)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_FORMAT_UNSUPPORTED);
    }

  res = os_jpeg_parse_header(src, src_len, &d->info, &parsed);
  if (res.code != OS_OK)
    {
      release_session_op(d, sess);
      return res;
    }

  if (!parsed.info.hw_decodable)
    {
      os_jpeg_error_detail detail;

      if (parsed.info.progressive &&
          ((d->info.caps & OS_JPEG_CAP_PROGRESSIVE_DEC) == 0u))
        {
          detail = OS_JPEG_ERR_PROGRESSIVE;
        }
      else if (parsed.info.width > d->info.max_width ||
               parsed.info.height > d->info.max_height)
        {
          detail = OS_JPEG_ERR_DIMENSION_EXCEEDED;
        }
      else
        {
          detail = OS_JPEG_ERR_UNSUPPORTED_SOF;
        }

      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, detail);
    }

  dst_x = (opts != NULL) ? opts->dst_x : 0u;
  dst_y = (opts != NULL) ? opts->dst_y : 0u;
  clip_to_dst = (opts != NULL) ? opts->clip_to_dst : false;

  if ((uint32_t)dst_x >= (uint32_t)dst->width ||
      (uint32_t)dst_y >= (uint32_t)dst->height)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_DIMENSION_EXCEEDED);
    }

  if (!clip_to_dst)
    {
      if ((uint32_t)dst_x + (uint32_t)parsed.info.width > (uint32_t)dst->width ||
          (uint32_t)dst_y + (uint32_t)parsed.info.height > (uint32_t)dst->height)
        {
          release_session_op(d, sess);
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_DIMENSION_EXCEEDED);
        }
      copy_w = parsed.info.width;
      copy_h = parsed.info.height;
    }
  else
    {
      uint32_t avail_w = (uint32_t)dst->width - (uint32_t)dst_x;
      uint32_t avail_h = (uint32_t)dst->height - (uint32_t)dst_y;
      copy_w = (parsed.info.width < avail_w)
                 ? parsed.info.width
                 : (uint16_t)avail_w;
      copy_h = (parsed.info.height < avail_h)
                 ? parsed.info.height
                 : (uint16_t)avail_h;
    }

  needs_subrect_clip =
    (dst_x > 0u) || (dst_y > 0u) ||
    (clip_to_dst &&
     (parsed.info.width > dst->width || parsed.info.height > dst->height));
  if (needs_subrect_clip &&
      ((d->info.caps & OS_JPEG_CAP_SUBRECT_CLIP) == 0u))
    {
      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_DIMENSION_EXCEEDED);
    }

  if (d->hw->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      uint32_t eff_align = os_surface_effective_align((uint32_t)priv->hw_surface_align);
      uint32_t nat_align = os_pixel_format_natural_align(dst->format);
      uint32_t req_align = (nat_align > eff_align) ? nat_align : eff_align;
      size_t pixel_off;

      if (req_align == 0u ||
          (dst_cpu_base % (uintptr_t)req_align) != 0u ||
          (dst->stride_bytes % req_align) != 0u)
        {
          release_session_op(d, sess);
          return jpeg_res(OS_ALIGNMENT_ERROR);
        }

      res = os_dma_resolve_range(d->hw->dma_master_id, dst_cpu_base,
                                 (size_t)dst_used, OS_MEMORY_ACCESS_WRITE,
                                 &dst_bus_base);
      if (res.code != OS_OK)
        {
          release_session_op(d, sess);
          return os_typed_norm_res(res, OS_DOMAIN_JPEG);
        }

      if ((dst_bus_base % (uintptr_t)req_align) != 0u ||
          dst_bus_base > UINTPTR_MAX - ((size_t)dst_used - 1u))
        {
          release_session_op(d, sess);
          return jpeg_res(OS_ALIGNMENT_ERROR);
        }

      pixel_off = (size_t)dst_y * (size_t)dst->stride_bytes +
                  (size_t)dst_x * (size_t)dst_bpp;
      dst_pixel_bus_addr = dst_bus_base + pixel_off;
    }

  /* Phase 2: Acquire serialized hardware ownership */
  res = acquire_hw_owner(d, sess, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(d, sess);
      return res;
    }

  /* Post-queue TOCTOU re-validation of surface mapping state */
  if (dst->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      release_hw_owner(priv);
      release_session_op(d, sess);
      return jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
    }

  res = begin_active_job(d, sess, start_abort_seq);
  if (res.code != OS_OK)
    {
      release_hw_owner(priv);
      release_session_op(d, sess);
      return res;
    }

  inject_dht = !parsed.info.has_dht &&
               ((d->info.caps & OS_JPEG_CAP_MJPEG_AUTO_DHT) != 0u);

  /* Phase 3: Surface write-domain gate & backend execution */
  if (d->hw->mode == OS_JPEG_BACKEND_MCU_YCBCR)
    {
      uint8_t *dst_ptr = NULL;
      bool full_frame = (dst_x == 0u && dst_y == 0u &&
                         copy_w == dst->width && copy_h == dst->height);
      bool hw_dirty_nonempty = (dst->_hw_dirty_y0 < dst->_hw_dirty_y1);

      if (full_frame && hw_dirty_nonempty)
        {
          res = os_surface_map_cpu(dst, OS_SURFACE_MAP_WRITE_DISCARD, &dst_ptr);
        }
      else
        {
          os_rect rect;
          rect.x = dst_x;
          rect.y = dst_y;
          rect.width = copy_w;
          rect.height = copy_h;
          res = os_surface_map_cpu_rect(dst, rect, &dst_ptr);
        }

      if (res.code != OS_OK)
        {
          res = os_typed_res(res.code, OS_DOMAIN_JPEG, res.flags, res.detail);
        }
      else
        {
          os_jpeg_mcu_decode_ctx decode_ctx;
          os_jpeg_decode_mcu_req req;

          mapped = true;
          os_jpeg_mcu_decode_ctx_init(&decode_ctx, dst_ptr, dst->stride_bytes,
                                      dst->format, parsed.info.chroma,
                                      parsed.info.width, parsed.info.height,
                                      dst_x, dst_y, copy_w, copy_h);

          req.src = src;
          req.src_len = src_len;
          req.sos_offset = parsed.sos_offset;
          req.chroma = parsed.info.chroma;
          req.width = parsed.info.width;
          req.height = parsed.info.height;
          req.inject_dht = inject_dht;

          if (os_jpeg_backend_is_cancelled(d->hw))
            {
              res = jpeg_res(OS_CANCELLED);
            }
          else
            {
              hw_invoked = true;
              res = d->hw->ops->decode_mcu(d->hw, &req, &decode_ctx.base,
                                           deadline);
              if (res.code == OS_OK &&
                  decode_ctx.mcus_decoded < decode_ctx.total_mcus)
                {
                  res = jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_TRUNCATED);
                }
            }
        }
    }
  else
    {
      res = os_surface_prepare_hw_write(dst, dst_y,
                                        (uint16_t)(dst_y + copy_h),
                                        OS_DOMAIN_JPEG);
      if (res.code == OS_OK)
        {
          os_jpeg_decode_rgb_req req;

          req.src = src;
          req.src_len = src_len;
          req.sos_offset = parsed.sos_offset;
          req.dst_bus_addr = dst_pixel_bus_addr;
          req.dst_stride_bytes = dst->stride_bytes;
          req.dst_format = dst->format;
          req.chroma = parsed.info.chroma;
          req.img_width = parsed.info.width;
          req.img_height = parsed.info.height;
          req.copy_width = copy_w;
          req.copy_height = copy_h;
          req.inject_dht = inject_dht;

          if (os_jpeg_backend_is_cancelled(d->hw))
            {
              res = jpeg_res(OS_CANCELLED);
            }
          else
            {
              hw_invoked = true;
              res = d->hw->ops->decode_rgb(d->hw, &req, deadline);
            }
        }
    }

  /* Phase 4: Quiesce hardware BEFORE unmapping surface or releasing hw_owner */
  res = finish_active_job(d, true, (uint64_t)copy_w * (uint64_t)copy_h,
                          hw_invoked, res);

  if (mapped)
    {
      (void)os_surface_unmap_cpu(dst);
    }

  release_hw_owner(priv);
  release_session_op(d, sess);
  return res;
}

os_result os_jpeg_encode(os_jpeg jpeg,
                         os_surface *src,
                         uint8_t *dst,
                         size_t dst_cap,
                         size_t *out_len,
                         const os_jpeg_encode_opts *opts,
                         os_deadline deadline)
{
  os_jpeg_dev *d = NULL;
  struct os_jpeg_session *sess = NULL;
  jpeg_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uintptr_t src_cpu_base = 0u;
  uintptr_t src_bus_base = 0u;
  uintptr_t src_pixel_bus_addr = 0u;
  uint32_t src_bpp = 0u;
  uint32_t src_used = 0u;
  os_jpeg_chroma chroma;
  uint8_t quality;
  uint16_t sx;
  uint16_t sy;
  uint16_t enc_w;
  uint16_t enc_h;
  size_t produced_len = 0u;
  bool hw_invoked = false;
  os_result res;

  if (out_len != NULL)
    {
      *out_len = 0u;
    }

  if (up_interrupt_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  if (src == NULL || dst == NULL || out_len == NULL || dst_cap == 0u)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(jpeg, &d, &sess, &start_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);

  /* Phase 1: Entry pre-validation (before FIFO queue wait) */
  if ((d->info.caps & OS_JPEG_CAP_ENCODE) == 0u)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_UNSUPPORTED_SOF);
    }

  if (!surface_desc_valid(src, &src_cpu_base, &src_bpp, &src_used))
    {
      release_session_op(d, sess);
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (src->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
    }

  if ((d->info.supported_pixel_formats & OS_PIXEL_FMT_BIT(src->format)) == 0u)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_FORMAT_UNSUPPORTED);
    }

  chroma = (opts == NULL || opts->chroma == OS_JPEG_CHROMA_DEFAULT)
             ? OS_JPEG_CHROMA_420
             : opts->chroma;
  if (chroma < OS_JPEG_CHROMA_420 || chroma > OS_JPEG_CHROMA_GRAY)
    {
      release_session_op(d, sess);
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (!encode_chroma_supported(chroma, d->info.caps))
    {
      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_UNSUPPORTED_SOF);
    }

  quality = (opts == NULL || opts->quality == 0u) ? 85u : opts->quality;
  if (quality > 100u)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_INVALID_QUALITY);
    }

  if (opts == NULL ||
      (opts->src_rect.x == 0u && opts->src_rect.y == 0u &&
       opts->src_rect.width == 0u && opts->src_rect.height == 0u))
    {
      sx = 0u;
      sy = 0u;
      enc_w = src->width;
      enc_h = src->height;
    }
  else
    {
      const os_rect *r = &opts->src_rect;
      if (r->width == 0u || r->height == 0u ||
          (uint32_t)r->x + (uint32_t)r->width > (uint32_t)src->width ||
          (uint32_t)r->y + (uint32_t)r->height > (uint32_t)src->height)
        {
          release_session_op(d, sess);
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_DIMENSION_EXCEEDED);
        }
      sx = r->x;
      sy = r->y;
      enc_w = r->width;
      enc_h = r->height;
    }

  if (enc_w > d->info.max_width || enc_h > d->info.max_height)
    {
      release_session_op(d, sess);
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_DIMENSION_EXCEEDED);
    }

  if (d->hw->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      uint32_t nat_align = os_pixel_format_natural_align(src->format);
      uint32_t req_align = ((uint32_t)d->info.src_align_bytes > nat_align)
                             ? (uint32_t)d->info.src_align_bytes
                             : nat_align;
      size_t pixel_off;

      res = os_dma_resolve_range(d->hw->dma_master_id, src_cpu_base,
                                 (size_t)src_used, OS_MEMORY_ACCESS_READ,
                                 &src_bus_base);
      if (res.code != OS_OK)
        {
          release_session_op(d, sess);
          return os_typed_norm_res(res, OS_DOMAIN_JPEG);
        }

      if (src_bus_base > UINTPTR_MAX - ((size_t)src_used - 1u))
        {
          release_session_op(d, sess);
          return jpeg_res(OS_INVALID_ARGUMENT);
        }

      pixel_off = (size_t)sy * (size_t)src->stride_bytes +
                  (size_t)sx * (size_t)src_bpp;
      src_pixel_bus_addr = src_bus_base + pixel_off;

      if (req_align == 0u ||
          (src_pixel_bus_addr % (uintptr_t)req_align) != 0u ||
          (enc_h > 1u && (src->stride_bytes % req_align) != 0u))
        {
          release_session_op(d, sess);
          return jpeg_res(OS_ALIGNMENT_ERROR);
        }
    }

  /* Phase 2: Acquire serialized hardware ownership */
  res = acquire_hw_owner(d, sess, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(d, sess);
      return res;
    }

  /* Post-queue TOCTOU re-validation of surface mapping state */
  if (src->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      release_hw_owner(priv);
      release_session_op(d, sess);
      return jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
    }

  res = begin_active_job(d, sess, start_abort_seq);
  if (res.code != OS_OK)
    {
      release_hw_owner(priv);
      release_session_op(d, sess);
      return res;
    }

  /* Phase 3: Surface read-domain sync & backend execution */
  if (d->hw->mode == OS_JPEG_BACKEND_MCU_YCBCR)
    {
      res = os_surface_sync_for_cpu_read(src, sy, (uint16_t)(sy + enc_h),
                                         OS_DOMAIN_JPEG);
      if (res.code == OS_OK)
        {
          const uint8_t *src_ptr = ((src->flags & OS_SURFACE_READ_ONLY) != 0u)
                                     ? src->_addr.ro
                                     : src->_addr.rw;
          os_jpeg_mcu_encode_ctx encode_ctx;
          os_jpeg_encode_mcu_req req;

          os_jpeg_mcu_encode_ctx_init(&encode_ctx, src_ptr, src->stride_bytes,
                                      src->format, chroma, sx, sy, enc_w, enc_h);

          req.dst = dst;
          req.dst_cap = dst_cap;
          req.chroma = chroma;
          req.width = enc_w;
          req.height = enc_h;
          req.quality = quality;

          if (os_jpeg_backend_is_cancelled(d->hw))
            {
              res = jpeg_res(OS_CANCELLED);
            }
          else
            {
              hw_invoked = true;
              res = d->hw->ops->encode_mcu(d->hw, &req, &encode_ctx.base,
                                           &produced_len, deadline);
            }
        }
    }
  else
    {
      res = os_surface_prepare_hw_read(src, sy, (uint16_t)(sy + enc_h),
                                       OS_DOMAIN_JPEG);
      if (res.code == OS_OK)
        {
          os_jpeg_encode_rgb_req req;

          req.src_bus_addr = src_pixel_bus_addr;
          req.src_stride_bytes = src->stride_bytes;
          req.src_format = src->format;
          req.dst = dst;
          req.dst_cap = dst_cap;
          req.chroma = chroma;
          req.width = enc_w;
          req.height = enc_h;
          req.quality = quality;

          if (os_jpeg_backend_is_cancelled(d->hw))
            {
              res = jpeg_res(OS_CANCELLED);
            }
          else
            {
              hw_invoked = true;
              res = d->hw->ops->encode_rgb(d->hw, &req, &produced_len, deadline);
            }
        }
    }

  if (res.code == OS_OK && produced_len > dst_cap)
    {
      res = jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_HW_ERROR);
    }

  /* Phase 4: Quiesce hardware BEFORE releasing hw_owner */
  res = finish_active_job(d, false, (uint64_t)enc_w * (uint64_t)enc_h,
                          hw_invoked, res);

  if (res.code == OS_OK)
    {
      *out_len = produced_len;
    }

  release_hw_owner(priv);
  release_session_op(d, sess);
  return res;
}
