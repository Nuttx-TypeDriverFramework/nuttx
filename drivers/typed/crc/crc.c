#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/crc.h>
#include <nuttx/typed/backend/crc_storage.h>
#include <nuttx/typed/crc.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#define CRC_KNOWN_CAPS_MASK \
  (OS_CRC_CAP_CUSTOM_POLY | \
   OS_CRC_CAP_CUSTOM_INIT | \
   OS_CRC_CAP_REFLECT_IN)

#define CRC_STREAM_MAGIC UINT32_C(0x43524353) /* "CRCS" */

/* Lock hierarchy (strictly monotone across all paths):
 *   lifecycle_lock (pi_lock)
 *     < hw_lock (pi_lock)
 *       < g_crc_registry.lock (spinlock)
 *         < priv->lock (spinlock)
 */

typedef struct crc_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} crc_close_waiter;

struct os_crc_session
{
  struct os_crc_session *next;
  crc_close_waiter      *close_waiter;
  uint32_t               active_ops;
  uint32_t               abort_seq;
  uint16_t               session_id;
  uint16_t               generation;
  bool                   open;
  bool                   closing;
  bool                   close_in_progress;
};

typedef struct crc_sync_priv
{
  spinlock_t        lock;
  os_typed_pi_lock  lifecycle_lock;
  os_typed_pi_lock  hw_lock;
  os_typed_reg_node reg_node;
} crc_sync_priv;

_Static_assert(sizeof(os_crc) == 4u,
               "os_crc handle must be 4 bytes");
_Static_assert(sizeof(crc_sync_priv) <=
                 sizeof(((struct os_crc_dev *)0)->sync_storage),
               "os_crc_dev.sync_storage too small for crc_sync_priv");
_Static_assert(_Alignof(crc_sync_priv) <= _Alignof(uint64_t),
               "os_crc_dev.sync_storage alignment mismatch");
_Static_assert(sizeof(uintptr_t) != 4u || sizeof(struct os_crc_dev) == 272u,
               "os_crc_dev size mismatch on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(struct os_crc_dev) == 288u,
               "os_crc_dev size mismatch on 64-bit targets");

static os_typed_registry g_crc_registry = OS_TYPED_REGISTRY_INIT;
static uint16_t g_crc_next_session_id;
static uint16_t g_crc_next_session_gen;

/* =========================================================================
 * Result, Bit-Math & Configuration Validation Helpers
 * =========================================================================
 */

static inline os_result crc_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_CRC, 0u, 0u);
}

static inline os_result crc_err(uint16_t code, os_crc_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_CRC, 0u, (uint32_t)detail);
}

static inline uint32_t crc_width_mask(uint8_t width_bits)
{
  return (width_bits == 32u)
           ? UINT32_MAX
           : ((UINT32_C(1) << (uint32_t)width_bits) - 1u);
}

static uint32_t crc_bitrev32(uint32_t x)
{
  x = ((x & UINT32_C(0x55555555)) << 1u) | ((x >> 1u) & UINT32_C(0x55555555));
  x = ((x & UINT32_C(0x33333333)) << 2u) | ((x >> 2u) & UINT32_C(0x33333333));
  x = ((x & UINT32_C(0x0F0F0F0F)) << 4u) | ((x >> 4u) & UINT32_C(0x0F0F0F0F));
  x = ((x & UINT32_C(0x00FF00FF)) << 8u) | ((x >> 8u) & UINT32_C(0x00FF00FF));
  return (x << 16u) | (x >> 16u);
}

static uint32_t crc_bitrev_w(uint32_t x, uint8_t width_bits)
{
  return crc_bitrev32(x) >> (32u - (uint32_t)width_bits);
}

static os_result validate_crc_config(const os_crc_config *cfg,
                                     uint32_t *out_mask)
{
  uint32_t mask;

  if (cfg == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->width_bits < 1u || cfg->width_bits > 32u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_INVALID_WIDTH);
    }

  mask = crc_width_mask(cfg->width_bits);
  if ((cfg->poly & 1u) == 0u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_EVEN_POLY);
    }

  if ((cfg->poly & ~mask) != 0u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_POLY_RANGE);
    }

  if ((cfg->init & ~mask) != 0u || (cfg->xor_out & ~mask) != 0u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_VALUE_RANGE);
    }

  if (out_mask != NULL)
    {
      *out_mask = mask;
    }

  return OS_RESULT_OK;
}

static bool default_poly_fits_width_mask(uint32_t width_mask, uint32_t poly)
{
  uint8_t w;

  if ((poly & 1u) == 0u)
    {
      return false;
    }

  for (w = 1u; w <= 32u; w++)
    {
      if ((width_mask & OS_CRC_WIDTH_BIT(w)) != 0u &&
          (poly & ~crc_width_mask(w)) == 0u)
        {
          return true;
        }
    }

  return false;
}

/* =========================================================================
 * Container & Session Lookup Helpers
 * =========================================================================
 */

static inline crc_sync_priv *dev_priv(os_crc_dev *d)
{
  return (crc_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_crc_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  crc_sync_priv *priv = OS_CONTAINER_OF(node, crc_sync_priv, reg_node);
  return (os_crc_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_crc_dev, sync_storage));
}

static struct os_crc_session *find_session_locked(uint16_t session_id,
                                                  uint16_t gen,
                                                  os_crc_dev **out_dev)
{
  os_typed_reg_node *node = g_crc_registry.head;

  while (node != NULL)
    {
      os_crc_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_crc_session *s = d->sessions_head;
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
  os_typed_reg_node *node = g_crc_registry.head;

  while (node != NULL)
    {
      os_crc_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_crc_session *s = d->sessions_head;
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

static os_result acquire_session_op(os_crc handle,
                                    os_crc_dev **out_dev,
                                    struct os_crc_session **out_sess,
                                    uint32_t *out_abort_seq)
{
  uint16_t session_id;
  uint16_t gen;
  os_crc_dev *d = NULL;
  crc_sync_priv *priv;
  struct os_crc_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(handle.v, &session_id, &gen))
    {
      return crc_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }

  sess->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = sess->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);

  *out_dev = d;
  *out_sess = sess;
  return OS_RESULT_OK;
}

static void release_session_op(os_crc_dev *d, struct os_crc_session *sess)
{
  crc_sync_priv *priv = dev_priv(d);
  crc_close_waiter *wake_cw = NULL;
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
 * Backend Registration & Family Reset
 * =========================================================================
 */

void os_crc_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_crc_registry);
  irqstate_t gflags = spin_lock_irqsave(&g_crc_registry.lock);

  g_crc_next_session_id = 0u;
  g_crc_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_crc_registry.lock, gflags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_crc_dev *d = dev_from_reg_node(cur);
      crc_sync_priv *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          bool was_open;
          bool lc_locked;
          bool hw_locked;
          struct os_crc_session *s;
          irqstate_t flags;

          /* Phase A: Serialize via lifecycle_lock to block new opens and mark
           * all active sessions closing + abort_seq++.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_CRC).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          d->initialized = false;
          d->registered = false;
          for (s = d->sessions_head; s != NULL; s = s->next)
            {
              s->closing = true;
              s->abort_seq++;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          /* Phase B: Wait OUTSIDE lifecycle_lock until all session active_ops
           * and any concurrent close_in_progress complete cleanly.
           */
          for (;;)
            {
              bool has_close_in_progress = false;
              bool has_active_ops = false;
              crc_close_waiter cw;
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
                                                       OS_DOMAIN_CRC);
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

          /* Phase C: Serialize against lifecycle_lock < hw_lock, tear down HW,
           * free sessions, and destroy sync primitives.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_CRC).code == OS_OK;
          hw_locked =
            os_typed_pi_lock_acquire(&priv->hw_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_CRC).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          was_open = (d->open_count > 0u);
          d->open_count = 0u;
          s = d->sessions_head;
          d->sessions_head = NULL;
          spin_unlock_irqrestore(&priv->lock, flags);

          if (was_open && d->hw != NULL && d->hw->ops != NULL &&
              d->hw->ops->session_close != NULL)
            {
              d->hw->ops->session_close(d->hw);
            }

          if (d->hw != NULL)
            {
              d->hw->owner = NULL;
            }

          if (hw_locked)
            {
              os_typed_pi_lock_release(&priv->hw_lock);
            }
          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          while (s != NULL)
            {
              struct os_crc_session *s_next = s->next;
              os_typed_free(s);
              s = s_next;
            }

          os_typed_pi_lock_destroy(&priv->hw_lock);
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          d->registered = false;
        }

      cur = next;
    }
}

os_result os_crc_register_device(const os_device_desc *dev,
                                 os_crc_backend *backend)
{
  os_crc_dev *d;
  const os_crc_family_config_t *fcfg;
  crc_sync_priv *priv;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_CRC || backend == NULL ||
      backend->ops == NULL || backend->ops->accumulate == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_crc_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u ||
      backend->info.width_mask == 0u ||
      (backend->info.caps & ~CRC_KNOWN_CAPS_MASK) != 0u)
    {
      return crc_res(OS_CONFIG_CONFLICT);
    }

  if ((backend->info.caps & OS_CRC_CAP_CUSTOM_POLY) == 0u &&
      !default_poly_fits_width_mask(backend->info.width_mask,
                                    backend->info.default_poly))
    {
      return crc_res(OS_CONFIG_CONFLICT);
    }

  d = (os_crc_dev *)(uintptr_t)dev->runtime;
  if (backend->owner != NULL && backend->owner != d)
    {
      return crc_res(OS_BUSY);
    }

  priv = dev_priv(d);
  if (d->initialized && d->open_count > 0u)
    {
      return crc_res(OS_BUSY);
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      priv = dev_priv(d);
      spin_lock_init(&priv->lock);
      if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
        {
          return crc_res(OS_NO_MEMORY);
        }
      if (os_typed_pi_lock_init(&priv->hw_lock).code != OS_OK)
        {
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          return crc_res(OS_NO_MEMORY);
        }
      d->initialized = true;
      newly_init = true;
    }

  d->dev = dev;
  d->hw = backend;
  d->config = *fcfg;
  d->info = backend->info;
  d->info.slice_bytes = (uint32_t)CONFIG_OS_CRC_SLICE_BYTES;
  backend->info.slice_bytes = d->info.slice_bytes;
  backend->owner = d;

  if (!d->registered)
    {
      if (os_typed_reg_add(&g_crc_registry, &priv->reg_node).code != OS_OK)
        {
          backend->owner = NULL;
          if (newly_init)
            {
              os_typed_pi_lock_destroy(&priv->hw_lock);
              os_typed_pi_lock_destroy(&priv->lifecycle_lock);
              d->initialized = false;
            }
          return crc_res(OS_NO_MEMORY);
        }
      d->registered = true;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_crc_open_device(const struct os_device_desc *dev, os_crc *out)
{
  os_crc_dev *d;
  crc_sync_priv *priv;
  struct os_crc_session *sess;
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
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_CRC)
    {
      return crc_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return crc_res(OS_UNAVAILABLE);
    }

  d = (os_crc_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      return crc_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_CRC);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return crc_res(OS_UNAVAILABLE);
    }
  if (d->open_count == UINT16_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return crc_res(OS_NO_MEMORY);
    }
  first_open = (d->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  sess = (struct os_crc_session *)os_typed_zalloc(sizeof(*sess));
  if (sess == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return crc_res(OS_NO_MEMORY);
    }

  if (first_open && d->hw->ops->session_open != NULL)
    {
      res = os_typed_norm_res(d->hw->ops->session_open(d->hw),
                              OS_DOMAIN_CRC);
      if (res.code != OS_OK)
        {
          os_typed_free(sess);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return res;
        }
    }

  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  for (tries = 0u; tries <= (uint32_t)UINT16_MAX; tries++)
    {
      uint16_t cand = g_crc_next_session_id++;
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
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      if (first_open && d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }
      os_typed_free(sess);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return crc_res(OS_NO_MEMORY);
    }

  g_crc_next_session_gen = os_handle_next_gen(g_crc_next_session_gen);
  gen = g_crc_next_session_gen;

  sess->session_id = session_id;
  sess->generation = gen;
  sess->open = true;
  sess->next = d->sessions_head;
  d->sessions_head = sess;
  d->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = os_handle_pack(session_id, gen);
  return OS_RESULT_OK;
}

os_result os_crc_open(const os_crc_alias *alias, os_crc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_CRC, &dev);
  if (res.code != OS_OK)
    {
      return crc_res(res.code);
    }

  return os_crc_open_device(dev, out);
}

os_result os_crc_open_path(const char *path, os_crc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (path == NULL || out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_CRC, &dev);
  if (res.code != OS_OK)
    {
      return crc_res(res.code);
    }

  return os_crc_open_device(dev, out);
}

os_result os_crc_abort(os_crc crc)
{
  uint16_t session_id;
  uint16_t gen;
  os_crc_dev *d = NULL;
  crc_sync_priv *priv;
  struct os_crc_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(crc.v, &session_id, &gen))
    {
      return crc_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }

  sess->abort_seq++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
  return OS_RESULT_OK;
}

os_result os_crc_close(os_crc crc, os_deadline deadline)
{
  uint16_t session_id;
  uint16_t gen;
  os_crc_dev *d = NULL;
  crc_sync_priv *priv;
  struct os_crc_session *sess;
  struct os_crc_session **pp;
  crc_close_waiter cw;
  bool cw_inited = false;
  bool cw_armed = false;
  bool last_close = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(crc.v, &session_id, &gen))
    {
      return crc_res(OS_NOT_FOUND);
    }

  /* Pre-initialize close waiter semaphore before acquiring spinlocks */
  memset(&cw, 0, sizeof(cw));
  if (nxsem_init(&cw.sem, 0, 0) == 0)
    {
      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
      cw_inited = true;
    }

  /* Phase 1: mark closing & arm waiter under g_crc_registry.lock < priv->lock */
  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      return crc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      return crc_res(OS_NOT_FOUND);
    }

  if (sess->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      return crc_res(OS_BUSY);
    }

  if (sess->active_ops > 0u && !cw_inited)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NO_MEMORY);
    }

  sess->close_in_progress = true;
  sess->closing = true;
  sess->abort_seq++;

  if (sess->active_ops > 0u)
    {
      sess->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);

  /* Phase 2: drain active_ops OUTSIDE lifecycle_lock so sibling sessions
   * never stall on open()/update().
   */
  if (cw_armed)
    {
      for (;;)
        {
          os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                      deadline,
                                                      OS_DOMAIN_CRC);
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
              cw_inited = false;
              if (still_busy)
                {
                  return crc_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_CRC);
            }
          (void)nxsem_destroy(&cw.sem);
          cw_inited = false;
          break;
        }
    }
  else if (cw_inited)
    {
      (void)nxsem_destroy(&cw.sem);
      cw_inited = false;
    }

  /* Phase 3: unlink session & tear down hardware on 1->0 under lifecycle_lock */
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 deadline,
                                 OS_DOMAIN_CRC);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      sess->close_in_progress = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return crc_res(res.code);
    }

  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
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
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);

  os_typed_free(sess);

  if (last_close && d->hw != NULL && d->hw->ops != NULL &&
      d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Info & Telemetry Snapshots (Thread-Only)
 * =========================================================================
 */

os_result os_crc_get_info(os_crc crc, os_crc_info *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_crc_dev *d = NULL;
  crc_sync_priv *priv;
  struct os_crc_session *sess;
  os_crc_info snap;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(crc.v, &session_id, &gen))
    {
      return crc_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }
  snap = d->info;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);

  *out = snap;
  return OS_RESULT_OK;
}

os_result os_crc_get_state(os_crc crc, os_crc_state *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_crc_dev *d = NULL;
  crc_sync_priv *priv;
  struct os_crc_session *sess;
  os_crc_state snap;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(crc.v, &session_id, &gen))
    {
      return crc_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_crc_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);
      return crc_res(OS_NOT_FOUND);
    }
  snap.total_bytes   = d->total_bytes;
  snap.op_count      = d->op_count;
  snap.slice_count   = d->slice_count;
  snap.open_sessions = (uint32_t)d->open_count;
  snap.error_count   = d->error_count;
  snap.cancel_count  = d->cancel_count;
  snap.timeout_count = d->timeout_count;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_crc_registry.lock, list_flags);

  *out = snap;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Preset Lookup & Pure Lock-Free Stream Init / Finish (ISR-Safe)
 * =========================================================================
 */

os_result os_crc_config_from_preset(os_crc_preset preset,
                                    os_crc_config *out_cfg)
{
  if (out_cfg == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  memset(out_cfg, 0, sizeof(*out_cfg));
  switch (preset)
    {
      case OS_CRC_PRESET_CRC32_IEEE:
        out_cfg->width_bits  = 32u;
        out_cfg->poly        = UINT32_C(0x04C11DB7);
        out_cfg->init        = UINT32_C(0xFFFFFFFF);
        out_cfg->xor_out     = UINT32_C(0xFFFFFFFF);
        out_cfg->reflect_in  = true;
        out_cfg->reflect_out = true;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC32C_CASTAGNOLI:
        out_cfg->width_bits  = 32u;
        out_cfg->poly        = UINT32_C(0x1EDC6F41);
        out_cfg->init        = UINT32_C(0xFFFFFFFF);
        out_cfg->xor_out     = UINT32_C(0xFFFFFFFF);
        out_cfg->reflect_in  = true;
        out_cfg->reflect_out = true;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC32_MPEG2:
        out_cfg->width_bits  = 32u;
        out_cfg->poly        = UINT32_C(0x04C11DB7);
        out_cfg->init        = UINT32_C(0xFFFFFFFF);
        out_cfg->xor_out     = UINT32_C(0x00000000);
        out_cfg->reflect_in  = false;
        out_cfg->reflect_out = false;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC16_MODBUS:
        out_cfg->width_bits  = 16u;
        out_cfg->poly        = UINT32_C(0x8005);
        out_cfg->init        = UINT32_C(0xFFFF);
        out_cfg->xor_out     = UINT32_C(0x0000);
        out_cfg->reflect_in  = true;
        out_cfg->reflect_out = true;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC16_CCITT_FALSE:
        out_cfg->width_bits  = 16u;
        out_cfg->poly        = UINT32_C(0x1021);
        out_cfg->init        = UINT32_C(0xFFFF);
        out_cfg->xor_out     = UINT32_C(0x0000);
        out_cfg->reflect_in  = false;
        out_cfg->reflect_out = false;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC16_XMODEM:
        out_cfg->width_bits  = 16u;
        out_cfg->poly        = UINT32_C(0x1021);
        out_cfg->init        = UINT32_C(0x0000);
        out_cfg->xor_out     = UINT32_C(0x0000);
        out_cfg->reflect_in  = false;
        out_cfg->reflect_out = false;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC8_SMBUS:
        out_cfg->width_bits  = 8u;
        out_cfg->poly        = UINT32_C(0x07);
        out_cfg->init        = UINT32_C(0x00);
        out_cfg->xor_out     = UINT32_C(0x00);
        out_cfg->reflect_in  = false;
        out_cfg->reflect_out = false;
        return OS_RESULT_OK;

      case OS_CRC_PRESET_CRC7_MMC:
        out_cfg->width_bits  = 7u;
        out_cfg->poly        = UINT32_C(0x09);
        out_cfg->init        = UINT32_C(0x00);
        out_cfg->xor_out     = UINT32_C(0x00);
        out_cfg->reflect_in  = false;
        out_cfg->reflect_out = false;
        return OS_RESULT_OK;

      default:
        return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_INVALID_PRESET);
    }
}

os_result os_crc_stream_init(os_crc_stream *stream,
                             const os_crc_config *cfg)
{
  uint32_t mask = 0u;
  os_result res;

  if (stream != NULL)
    {
      /* Always clear prior magic even if validation fails. */
      memset(stream, 0, sizeof(*stream));
    }

  if (stream == NULL || cfg == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  res = validate_crc_config(cfg, &mask);
  if (res.code != OS_OK)
    {
      return res;
    }

  stream->bytes           = 0u;
  stream->cfg.poly        = cfg->poly;
  stream->cfg.init        = cfg->init;
  stream->cfg.xor_out     = cfg->xor_out;
  stream->cfg.width_bits  = cfg->width_bits;
  stream->cfg.reflect_in  = cfg->reflect_in;
  stream->cfg.reflect_out = cfg->reflect_out;
  stream->state           = cfg->init & mask;
  stream->magic           = CRC_STREAM_MAGIC;
  return OS_RESULT_OK;
}

os_result os_crc_stream_finish(const os_crc_stream *stream,
                               uint32_t *out_crc)
{
  uint32_t mask = 0u;
  uint32_t digest;
  os_result res;

  if (out_crc != NULL)
    {
      *out_crc = 0u;
    }

  if (stream == NULL || out_crc == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (stream->magic != CRC_STREAM_MAGIC)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_UNINITIALIZED_STREAM);
    }

  res = validate_crc_config(&stream->cfg, &mask);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((stream->state & ~mask) != 0u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_VALUE_RANGE);
    }

  digest = stream->cfg.reflect_out
             ? crc_bitrev_w(stream->state, stream->cfg.width_bits)
             : stream->state;
  *out_crc = (digest ^ stream->cfg.xor_out) & mask;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Preemption-Sliced Hardware Accumulation & One-Shot Compute (Thread-Only)
 * =========================================================================
 */

os_result os_crc_stream_update_timed(os_crc crc,
                                     os_crc_stream *stream,
                                     const uint8_t *data,
                                     size_t len,
                                     os_deadline deadline)
{
  os_crc_dev *d = NULL;
  crc_sync_priv *priv;
  struct os_crc_session *sess = NULL;
  os_crc_info info;
  uint32_t start_abort_seq = 0u;
  uint32_t mask = 0u;
  uint32_t cur_state;
  size_t off = 0u;
  size_t slice_cap;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (stream == NULL || (len > 0u && data == NULL))
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (stream->magic != CRC_STREAM_MAGIC)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_UNINITIALIZED_STREAM);
    }

  res = validate_crc_config(&stream->cfg, &mask);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((stream->state & ~mask) != 0u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_VALUE_RANGE);
    }

  res = acquire_session_op(crc, &d, &sess, &start_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  info = d->info;
  slice_cap = (size_t)info.slice_bytes;

  /* Hardware capability pre-check BEFORE len == 0 short-circuit */
  if ((info.width_mask & OS_CRC_WIDTH_BIT(stream->cfg.width_bits)) == 0u ||
      ((info.caps & OS_CRC_CAP_CUSTOM_POLY) == 0u &&
       stream->cfg.poly != info.default_poly) ||
      ((info.caps & OS_CRC_CAP_REFLECT_IN) == 0u &&
       stream->cfg.reflect_in) ||
      ((info.caps & OS_CRC_CAP_CUSTOM_INIT) == 0u &&
       (stream->cfg.init != info.default_init ||
        stream->bytes != 0u ||
        len > slice_cap)))
    {
      release_session_op(d, sess);
      return crc_err(OS_UNSUPPORTED, OS_CRC_ERR_UNSUPPORTED_FEATURE);
    }

  if (len == 0u)
    {
      release_session_op(d, sess);
      return OS_RESULT_OK;
    }

  cur_state = stream->state;
  res = OS_RESULT_OK;

  while (off < len)
    {
      size_t rem = len - off;
      size_t slice_len = (rem > slice_cap) ? slice_cap : rem;
      uint32_t next_state = 0u;
      bool cancelled = false;

      /* 1. Pre-lock cancellation check */
      flags = spin_lock_irqsave(&priv->lock);
      if (!d->initialized || sess->closing ||
          sess->abort_seq != start_abort_seq)
        {
          d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
          cancelled = true;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      if (cancelled)
        {
          res = crc_res(OS_CANCELLED);
          break;
        }

      /* 2. Per-slice finite deadline check (including slice 0) */
      if (deadline.monotonic_ns != 0u &&
          deadline.monotonic_ns != UINT64_MAX &&
          os_typed_now_ns() >= deadline.monotonic_ns)
        {
          flags = spin_lock_irqsave(&priv->lock);
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
          spin_unlock_irqrestore(&priv->lock, flags);
          res = crc_res(OS_TIMEOUT);
          break;
        }

      /* 3. Acquire hw_lock (OS_DEADLINE_IMMEDIATE -> non-blocking OS_BUSY) */
      res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_CRC);
      if (res.code != OS_OK)
        {
          if (res.code == OS_TIMEOUT)
            {
              flags = spin_lock_irqsave(&priv->lock);
              d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
              spin_unlock_irqrestore(&priv->lock, flags);
            }
          else if (res.code != OS_BUSY)
            {
              flags = spin_lock_irqsave(&priv->lock);
              d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
              spin_unlock_irqrestore(&priv->lock, flags);
            }
          break;
        }

      /* 4. Post-lock cancellation re-check */
      flags = spin_lock_irqsave(&priv->lock);
      if (!d->initialized || sess->closing ||
          sess->abort_seq != start_abort_seq)
        {
          d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
          cancelled = true;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      if (cancelled)
        {
          os_typed_pi_lock_release(&priv->hw_lock);
          res = crc_res(OS_CANCELLED);
          break;
        }

      /* 5. Accumulate one slice on backend under hw_lock */
      res = os_typed_norm_res(
          d->hw->ops->accumulate(d->hw,
                                 &stream->cfg,
                                 cur_state,
                                 data + off,
                                 slice_len,
                                 &next_state),
          OS_DOMAIN_CRC);
      os_typed_pi_lock_release(&priv->hw_lock);

      flags = spin_lock_irqsave(&priv->lock);
      d->slice_count++;
      if (res.code != OS_OK)
        {
          if (res.code == OS_TIMEOUT)
            {
              d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
            }
          else if (res.code == OS_CANCELLED)
            {
              d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
            }
          else if (res.code != OS_BUSY)
            {
              d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
            }
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (res.code != OS_OK)
        {
          break;
        }

      cur_state = next_state & mask;
      off += slice_len;
    }

  /* Strong atomic commit: only update stream on complete success */
  if (res.code == OS_OK)
    {
      stream->state = cur_state;
      stream->bytes += (uint64_t)len;
      flags = spin_lock_irqsave(&priv->lock);
      d->total_bytes += (uint64_t)len;
      d->op_count++;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  release_session_op(d, sess);
  return res;
}

os_result os_crc_compute_timed(os_crc crc,
                               const os_crc_config *cfg,
                               const uint8_t *data,
                               size_t len,
                               uint32_t *out_crc,
                               os_deadline deadline)
{
  os_crc_stream st;

  if (out_crc != NULL)
    {
      *out_crc = 0u;
    }

  if (up_interrupt_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (cfg == NULL || out_crc == NULL || (len > 0u && data == NULL))
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_crc_stream_init(&st, cfg));
  OS_TRY(os_crc_stream_update_timed(crc, &st, data, len, deadline));
  return os_crc_stream_finish(&st, out_crc);
}
