#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/rng.h>
#include <nuttx/typed/backend/rng_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/rng.h>
#include <string.h>

#define RNG_KNOWN_CAPS_MASK \
  (OS_RNG_CAP_TRNG | \
   OS_RNG_CAP_HEALTH_MONITOR | \
   OS_RNG_CAP_CLOCK_MONITOR | \
   OS_RNG_CAP_FIPS_CONDITIONED)

/* Lock hierarchy (strictly monotone across all paths):
 *   lifecycle_lock (pi_lock)
 *     < hw_lock (pi_lock)
 *       < g_rng_registry.lock (spinlock)
 *         < priv->lock (spinlock)
 */

typedef struct rng_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} rng_close_waiter;

struct os_rng_session
{
  struct os_rng_session *next;
  rng_close_waiter      *close_waiter;
  uint32_t               active_ops;
  uint32_t               abort_seq;
  uint16_t               session_id;
  uint16_t               generation;
  bool                   open;
  bool                   closing;
  bool                   close_in_progress;
};

typedef struct rng_sync_priv
{
  spinlock_t        lock;
  os_typed_pi_lock  lifecycle_lock;
  os_typed_pi_lock  hw_lock;
  os_typed_reg_node reg_node;
} rng_sync_priv;

_Static_assert(sizeof(os_rng) == 4u,
               "os_rng handle must be 4 bytes");
_Static_assert(sizeof(rng_sync_priv) <=
                 sizeof(((struct os_rng_dev *)0)->sync_storage),
               "os_rng_dev.sync_storage too small for rng_sync_priv");
_Static_assert(_Alignof(rng_sync_priv) <= _Alignof(uint64_t),
               "os_rng_dev.sync_storage alignment mismatch");
_Static_assert(sizeof(uintptr_t) != 4u || sizeof(struct os_rng_dev) == 272u,
               "os_rng_dev size mismatch on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(struct os_rng_dev) == 288u,
               "os_rng_dev size mismatch on 64-bit targets");

static os_typed_registry g_rng_registry = OS_TYPED_REGISTRY_INIT;
static uint16_t g_rng_next_session_id;
static uint16_t g_rng_next_session_gen;

/* =========================================================================
 * Result & Cryptographic Zeroize Helpers
 * =========================================================================
 */

static inline os_result rng_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_RNG, 0u, 0u);
}

static void rng_zeroize(uint8_t *buf, size_t len)
{
  volatile uint8_t *p = (volatile uint8_t *)buf;
  size_t i;

  for (i = 0u; i < len; i++)
    {
      p[i] = 0u;
    }
}

/* =========================================================================
 * Container & Session Lookup Helpers
 * =========================================================================
 */

static inline rng_sync_priv *dev_priv(os_rng_dev *d)
{
  return (rng_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_rng_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  rng_sync_priv *priv = OS_CONTAINER_OF(node, rng_sync_priv, reg_node);
  return (os_rng_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_rng_dev, sync_storage));
}

static struct os_rng_session *find_session_locked(uint16_t session_id,
                                                  uint16_t gen,
                                                  os_rng_dev **out_dev)
{
  os_typed_reg_node *node = g_rng_registry.head;

  while (node != NULL)
    {
      os_rng_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_rng_session *s = d->sessions_head;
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
  os_typed_reg_node *node = g_rng_registry.head;

  while (node != NULL)
    {
      os_rng_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          struct os_rng_session *s = d->sessions_head;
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

static os_result acquire_session_op(os_rng handle,
                                    os_rng_dev **out_dev,
                                    struct os_rng_session **out_sess,
                                    uint32_t *out_abort_seq)
{
  uint16_t session_id;
  uint16_t gen;
  os_rng_dev *d = NULL;
  rng_sync_priv *priv;
  struct os_rng_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(handle.v, &session_id, &gen))
    {
      return rng_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }

  sess->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = sess->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);

  *out_dev = d;
  *out_sess = sess;
  return OS_RESULT_OK;
}

static void release_session_op(os_rng_dev *d, struct os_rng_session *sess)
{
  rng_sync_priv *priv = dev_priv(d);
  rng_close_waiter *wake_cw = NULL;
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

void os_rng_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_rng_registry);
  irqstate_t gflags = spin_lock_irqsave(&g_rng_registry.lock);

  g_rng_next_session_id = 0u;
  g_rng_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_rng_registry.lock, gflags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_rng_dev *d = dev_from_reg_node(cur);
      rng_sync_priv *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          bool was_open;
          bool lc_locked;
          bool hw_locked;
          struct os_rng_session *s;
          irqstate_t flags;

          /* Phase A: Serialize via lifecycle_lock to block new opens and mark
           * all active sessions closing + abort_seq++.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_RNG).code == OS_OK;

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
              rng_close_waiter cw;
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
                                                       OS_DOMAIN_RNG);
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
                                     OS_DOMAIN_RNG).code == OS_OK;
          hw_locked =
            os_typed_pi_lock_acquire(&priv->hw_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_RNG).code == OS_OK;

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
              struct os_rng_session *s_next = s->next;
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

os_result os_rng_register_device(const os_device_desc *dev,
                                 os_rng_backend *backend)
{
  os_rng_dev *d;
  const os_rng_family_config_t *fcfg;
  rng_sync_priv *priv;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_RNG || backend == NULL ||
      backend->ops == NULL || backend->ops->generate == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_rng_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u ||
      (backend->info.caps & ~RNG_KNOWN_CAPS_MASK) != 0u ||
      backend->info.word_bytes == 0u ||
      backend->info.word_bytes > 16u)
    {
      return rng_res(OS_CONFIG_CONFLICT);
    }

  d = (os_rng_dev *)(uintptr_t)dev->runtime;
  if (backend->owner != NULL && backend->owner != d)
    {
      return rng_res(OS_BUSY);
    }

  priv = dev_priv(d);
  if (d->initialized && d->open_count > 0u)
    {
      return rng_res(OS_BUSY);
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      priv = dev_priv(d);
      spin_lock_init(&priv->lock);
      if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
        {
          return rng_res(OS_NO_MEMORY);
        }
      if (os_typed_pi_lock_init(&priv->hw_lock).code != OS_OK)
        {
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          return rng_res(OS_NO_MEMORY);
        }
      d->initialized = true;
      newly_init = true;
    }

  d->dev = dev;
  d->hw = backend;
  d->config = *fcfg;
  d->info = backend->info;
  d->info.slice_bytes = (uint32_t)CONFIG_OS_RNG_SLICE_BYTES;
  backend->info.slice_bytes = d->info.slice_bytes;
  backend->owner = d;

  if (!d->registered)
    {
      if (os_typed_reg_add(&g_rng_registry, &priv->reg_node).code != OS_OK)
        {
          backend->owner = NULL;
          if (newly_init)
            {
              os_typed_pi_lock_destroy(&priv->hw_lock);
              os_typed_pi_lock_destroy(&priv->lifecycle_lock);
              d->initialized = false;
            }
          return rng_res(OS_NO_MEMORY);
        }
      d->registered = true;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_rng_open_device(const struct os_device_desc *dev, os_rng *out)
{
  os_rng_dev *d;
  rng_sync_priv *priv;
  struct os_rng_session *sess;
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
      *out = OS_RNG_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_RNG)
    {
      return rng_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return rng_res(OS_UNAVAILABLE);
    }

  d = (os_rng_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      return rng_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_RNG);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rng_res(OS_UNAVAILABLE);
    }
  if (d->open_count == UINT16_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rng_res(OS_NO_MEMORY);
    }
  first_open = (d->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  sess = (struct os_rng_session *)os_typed_zalloc(sizeof(*sess));
  if (sess == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rng_res(OS_NO_MEMORY);
    }

  if (first_open && d->hw->ops->session_open != NULL)
    {
      res = os_typed_norm_res(d->hw->ops->session_open(d->hw),
                              OS_DOMAIN_RNG);
      if (res.code != OS_OK)
        {
          os_typed_free(sess);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return res;
        }
    }

  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  for (tries = 0u; tries <= (uint32_t)UINT16_MAX; tries++)
    {
      uint16_t cand = g_rng_next_session_id++;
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
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      if (first_open && d->hw->ops->session_close != NULL)
        {
          d->hw->ops->session_close(d->hw);
        }
      os_typed_free(sess);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rng_res(OS_NO_MEMORY);
    }

  g_rng_next_session_gen = os_handle_next_gen(g_rng_next_session_gen);
  gen = g_rng_next_session_gen;

  sess->session_id = session_id;
  sess->generation = gen;
  sess->open = true;
  sess->next = d->sessions_head;
  d->sessions_head = sess;
  d->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = os_handle_pack(session_id, gen);
  return OS_RESULT_OK;
}

os_result os_rng_open(const os_rng_alias *alias, os_rng *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RNG_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_RNG, &dev);
  if (res.code != OS_OK)
    {
      return rng_res(res.code);
    }

  return os_rng_open_device(dev, out);
}

os_result os_rng_open_path(const char *path, os_rng *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RNG_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_RNG, &dev);
  if (res.code != OS_OK)
    {
      return rng_res(res.code);
    }

  return os_rng_open_device(dev, out);
}

os_result os_rng_abort(os_rng rng)
{
  uint16_t session_id;
  uint16_t gen;
  os_rng_dev *d = NULL;
  rng_sync_priv *priv;
  struct os_rng_session *sess;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(rng.v, &session_id, &gen))
    {
      return rng_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }

  sess->abort_seq++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
  return OS_RESULT_OK;
}

os_result os_rng_close(os_rng rng, os_deadline deadline)
{
  uint16_t session_id;
  uint16_t gen;
  os_rng_dev *d = NULL;
  rng_sync_priv *priv;
  struct os_rng_session *sess;
  struct os_rng_session **pp;
  rng_close_waiter cw;
  bool cw_inited = false;
  bool cw_armed = false;
  bool last_close = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(rng.v, &session_id, &gen))
    {
      return rng_res(OS_NOT_FOUND);
    }

  /* Pre-initialize close waiter semaphore before acquiring spinlocks */
  memset(&cw, 0, sizeof(cw));
  if (nxsem_init(&cw.sem, 0, 0) == 0)
    {
      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
      cw_inited = true;
    }

  /* Phase 1: mark closing & arm waiter under g_rng_registry.lock < priv->lock */
  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      return rng_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      return rng_res(OS_NOT_FOUND);
    }

  if (sess->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      return rng_res(OS_BUSY);
    }

  if (sess->active_ops > 0u && !cw_inited)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NO_MEMORY);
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
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);

  /* Phase 2: drain active_ops OUTSIDE lifecycle_lock so sibling sessions
   * never stall on open()/fill().
   */
  if (cw_armed)
    {
      for (;;)
        {
          os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                      deadline,
                                                      OS_DOMAIN_RNG);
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
                  return rng_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_RNG);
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

  /* Phase 3: unlink session & park hardware on 1->0 under lifecycle_lock */
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 deadline,
                                 OS_DOMAIN_RNG);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      sess->close_in_progress = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return rng_res(res.code);
    }

  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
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
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);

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

os_result os_rng_get_info(os_rng rng, os_rng_info *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_rng_dev *d = NULL;
  rng_sync_priv *priv;
  struct os_rng_session *sess;
  os_rng_info snap;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(rng.v, &session_id, &gen))
    {
      return rng_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }
  snap = d->info;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);

  *out = snap;
  return OS_RESULT_OK;
}

os_result os_rng_get_state(os_rng rng, os_rng_state *out)
{
  uint16_t session_id;
  uint16_t gen;
  os_rng_dev *d = NULL;
  rng_sync_priv *priv;
  struct os_rng_session *sess;
  os_rng_state snap;
  irqstate_t list_flags;
  irqstate_t flags;

  if (out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(rng.v, &session_id, &gen))
    {
      return rng_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_rng_registry.lock);
  sess = find_session_locked(session_id, gen, &d);
  if (sess == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!sess->open || sess->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);
      return rng_res(OS_NOT_FOUND);
    }
  snap.total_bytes       = d->total_bytes;
  snap.op_count          = d->op_count;
  snap.slice_count       = d->slice_count;
  snap.open_sessions     = (uint32_t)d->open_count;
  snap.seed_error_count  = d->seed_error_count;
  snap.clock_error_count = d->clock_error_count;
  snap.error_count       = d->error_count;
  snap.cancel_count      = d->cancel_count;
  snap.timeout_count     = d->timeout_count;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rng_registry.lock, list_flags);

  *out = snap;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Preemption-Sliced Cryptographic Entropy Extraction (Thread-Only)
 * =========================================================================
 */

os_result os_rng_fill(os_rng rng,
                      uint8_t *buf,
                      size_t len,
                      os_deadline deadline)
{
  os_rng_dev *d = NULL;
  rng_sync_priv *priv;
  struct os_rng_session *sess = NULL;
  uint32_t start_abort_seq = 0u;
  size_t off = 0u;
  size_t slice_cap;
  os_result res;
  irqstate_t flags;

  /* 1. Thread-context check runs FIRST: ISR must NEVER touch buf. */
  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  /* 2. Argument check */
  if (len > 0u && buf == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  /* 3. Session acquisition (even for len == 0 so invalid handles fail closed) */
  res = acquire_session_op(rng, &d, &sess, &start_abort_seq);
  if (res.code != OS_OK)
    {
      if (buf != NULL && len > 0u)
        {
          rng_zeroize(buf, len);
        }
      return res;
    }

  if (len == 0u)
    {
      release_session_op(d, sess);
      return OS_RESULT_OK;
    }

  priv = dev_priv(d);
  slice_cap = (size_t)d->info.slice_bytes;
  res = OS_RESULT_OK;

  while (off < len)
    {
      size_t rem = len - off;
      size_t slice_len = (rem > slice_cap) ? slice_cap : rem;
      os_rng_slice_diag diag = { 0u, 0u };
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
          res = rng_res(OS_CANCELLED);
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
          res = rng_res(OS_TIMEOUT);
          break;
        }

      /* 3. Acquire hw_lock (OS_DEADLINE_IMMEDIATE -> non-blocking OS_BUSY) */
      res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RNG);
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
          res = rng_res(OS_CANCELLED);
          break;
        }

      /* 5. Extract one slice from hardware backend under hw_lock */
      res = os_typed_norm_res(
          d->hw->ops->generate(d->hw,
                               buf + off,
                               slice_len,
                               deadline,
                               &diag),
          OS_DOMAIN_RNG);
      os_typed_pi_lock_release(&priv->hw_lock);

      /* 6. Account slice telemetry & diagnostics */
      flags = spin_lock_irqsave(&priv->lock);
      d->slice_count++;
      {
        uint32_t seed_add = diag.seed_errors;
        uint32_t clock_add = diag.clock_errors;

        if (res.code != OS_OK)
          {
            os_rng_error_detail det = os_rng_result_detail(res);
            if (seed_add == 0u &&
                (det == OS_RNG_ERR_SEED_ERROR ||
                 det == OS_RNG_ERR_RECOVER_FAIL))
              {
                seed_add = 1u;
              }
            if (clock_add == 0u && det == OS_RNG_ERR_CLOCK_ERROR)
              {
                clock_add = 1u;
              }
          }

        if (seed_add > 0u)
          {
            d->seed_error_count =
                os_typed_sat_add_u32(d->seed_error_count, seed_add);
          }

        if (clock_add > 0u)
          {
            d->clock_error_count =
                os_typed_sat_add_u32(d->clock_error_count, clock_add);
          }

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
      }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (res.code != OS_OK)
        {
          break;
        }

      off += slice_len;
    }

  /* Strong atomic commit vs unconditional cryptographic zeroize on failure */
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->total_bytes += (uint64_t)len;
      d->op_count++;
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  else
    {
      rng_zeroize(buf, len);
    }

  release_session_op(d, sess);
  return res;
}

os_result os_rng_read_u32(os_rng rng,
                          uint32_t *out,
                          os_deadline deadline)
{
  uint8_t raw[4];
  os_result res;

  if (out != NULL)
    {
      *out = 0u;
    }

  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  res = os_rng_fill(rng, raw, sizeof(raw), deadline);
  if (res.code == OS_OK)
    {
      memcpy(out, raw, sizeof(*out));
    }

  rng_zeroize(raw, sizeof(raw));
  return res;
}

os_result os_rng_read_u64(os_rng rng,
                          uint64_t *out,
                          os_deadline deadline)
{
  uint8_t raw[8];
  os_result res;

  if (out != NULL)
    {
      *out = 0u;
    }

  if (up_interrupt_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  res = os_rng_fill(rng, raw, sizeof(raw), deadline);
  if (res.code == OS_OK)
    {
      memcpy(out, raw, sizeof(*out));
    }

  rng_zeroize(raw, sizeof(raw));
  return res;
}
