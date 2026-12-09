#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/multi_session.h>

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
 *   msess.lifecycle_lock (pi_lock)
 *     < hw_lock (pi_lock)
 *       < g_rng_registry.reg.lock (spinlock)
 *         < msess.lock (spinlock)
 */
typedef struct rng_sync_priv
{
  os_typed_msess_dev msess;
  os_typed_pi_lock   hw_lock;
} rng_sync_priv;

typedef struct rng_reg_pending
{
  os_typed_msess_reg_ctx base;
  os_rng_dev            *dev;
  os_rng_backend        *backend;
  os_typed_pi_lock       hw_lock;
  bool                   have_hw_lock;
  bool                   hw_lock_consumed;
} rng_reg_pending;

_Static_assert(CONFIG_OS_RNG_SLICE_BYTES > 0u,
               "CONFIG_OS_RNG_SLICE_BYTES must be positive");
_Static_assert(sizeof(os_rng) == 4u,
               "os_rng handle must be 4 bytes");
_Static_assert(sizeof(rng_sync_priv) <=
                 sizeof(((struct os_rng_dev *)0)->sync_storage),
               "os_rng_dev.sync_storage too small for rng_sync_priv");
_Static_assert(_Alignof(rng_sync_priv) <= _Alignof(uint64_t),
               "os_rng_dev.sync_storage alignment mismatch");
_Static_assert(offsetof(rng_sync_priv, msess) == 0u,
               "rng_sync_priv.msess must be first member");

static os_typed_msess_registry g_rng_registry = OS_TYPED_MSESS_REGISTRY_INIT;

/* =========================================================================
 * Container, Result, Telemetry & Cryptographic Zeroize Helpers
 * =========================================================================
 */

static inline os_result rng_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_RNG, 0u, 0u);
}

static inline rng_sync_priv *dev_priv(os_rng_dev *d)
{
  return (rng_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline rng_sync_priv *priv_from_msess(os_typed_msess_dev *msess)
{
  return OS_CONTAINER_OF(msess, rng_sync_priv, msess);
}

static inline os_rng_dev *dev_from_msess(os_typed_msess_dev *msess)
{
  rng_sync_priv *priv = priv_from_msess(msess);
  return (os_rng_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_rng_dev, sync_storage));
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

static void rng_account_error_locked(os_rng_dev *d, uint16_t code)
{
  if (code == OS_TIMEOUT)
    {
      d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
    }
  else if (code == OS_CANCELLED)
    {
      d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
    }
  else if (code != OS_BUSY)
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
}

static void rng_account_slice_locked(os_rng_dev *d,
                                     os_result res,
                                     const os_rng_slice_diag *diag)
{
  uint32_t seed_add = diag->seed_errors;
  uint32_t clock_add = diag->clock_errors;

  d->slice_count++;
  if (res.code != OS_OK)
    {
      os_rng_error_detail det = os_rng_result_detail(res);
      if (seed_add == 0u &&
          (det == OS_RNG_ERR_SEED_ERROR || det == OS_RNG_ERR_RECOVER_FAIL))
        {
          seed_add = 1u;
        }
      if (clock_add == 0u && det == OS_RNG_ERR_CLOCK_ERROR)
        {
          clock_add = 1u;
        }
      rng_account_error_locked(d, res.code);
    }

  if (seed_add > 0u)
    {
      d->seed_error_count = os_typed_sat_add_u32(d->seed_error_count, seed_add);
    }

  if (clock_add > 0u)
    {
      d->clock_error_count =
        os_typed_sat_add_u32(d->clock_error_count, clock_add);
    }
}

static bool rng_check_cancel(os_rng_dev *d,
                             os_typed_msess_dev *msess,
                             const os_typed_msess_node *node,
                             uint32_t start_abort_seq)
{
  irqstate_t flags = spin_lock_irqsave(&msess->lock);
  bool cancelled = !msess->registered ||
                   os_typed_msess_is_aborted_locked(node, start_abort_seq);

  if (cancelled)
    {
      d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
    }

  spin_unlock_irqrestore(&msess->lock, flags);
  return cancelled;
}

/* =========================================================================
 * Multi-Session Lifecycle Callbacks
 * =========================================================================
 */

static os_result rng_on_first_open(os_typed_msess_dev *msess,
                                   os_typed_msess_node *first_node)
{
  os_rng_dev *d = dev_from_msess(msess);

  (void)first_node;
  if (d->hw != NULL && d->hw->ops->session_open != NULL)
    {
      return os_typed_norm_res(d->hw->ops->session_open(d->hw), OS_DOMAIN_RNG);
    }

  return OS_RESULT_OK;
}

static void rng_on_last_close(os_typed_msess_dev *msess)
{
  os_rng_dev *d = dev_from_msess(msess);

  if (d->hw != NULL && d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }
}

static void rng_on_reset_destroy(os_typed_msess_dev *msess)
{
  os_rng_dev *d = dev_from_msess(msess);
  rng_sync_priv *priv = priv_from_msess(msess);

  if (d->hw != NULL)
    {
      __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
      d->hw = NULL;
    }

  os_typed_pi_lock_destroy(&priv->hw_lock);
}

static const os_typed_msess_ops g_rng_msess_ops =
{
  .on_first_open    = rng_on_first_open,
  .on_last_close    = rng_on_last_close,
  .on_reset_destroy = rng_on_reset_destroy,
  .timeout_policy   = OS_TYPED_MSESS_KEEP_CLOSING
};

static os_result rng_apply_register_locked(os_typed_msess_dev *msess,
                                           os_typed_msess_reg_ctx *ctx)
{
  rng_reg_pending *p = OS_CONTAINER_OF(ctx, rng_reg_pending, base);
  os_rng_dev *d = p->dev;
  os_rng_dev *owner = __atomic_load_n(&p->backend->owner, __ATOMIC_ACQUIRE);
  rng_sync_priv *priv = priv_from_msess(msess);
  os_rng_backend *old_hw;

  if (owner != NULL && owner != d)
    {
      return rng_res(OS_BUSY);
    }

  if (!__atomic_load_n(&msess->initialized, __ATOMIC_RELAXED))
    {
      if (!p->have_hw_lock)
        {
          return rng_res(OS_BUSY);
        }

      d->hw = NULL;
      d->total_bytes = 0u;
      d->op_count = 0u;
      d->slice_count = 0u;
      d->seed_error_count = 0u;
      d->clock_error_count = 0u;
      d->error_count = 0u;
      d->cancel_count = 0u;
      d->timeout_count = 0u;
      priv->hw_lock = p->hw_lock;
      p->hw_lock_consumed = true;
    }

  old_hw = d->hw;
  if (old_hw != NULL && old_hw != p->backend)
    {
      __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
    }

  d->hw = p->backend;
  d->info = p->backend->info;
  d->info.slice_bytes = (uint32_t)CONFIG_OS_RNG_SLICE_BYTES;
  p->backend->info.slice_bytes = d->info.slice_bytes;
  __atomic_store_n(&p->backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend Registration & Family Reset
 * =========================================================================
 */

void os_rng_family_reset(void)
{
  os_typed_msess_family_reset(&g_rng_registry);
}

os_result os_rng_register_device(const os_device_desc *dev,
                                 os_rng_backend *backend)
{
  os_rng_dev *d;
  const os_rng_family_config_t *fcfg;
  rng_sync_priv *priv;
  os_rng_dev *owner;
  rng_reg_pending pending;
  os_result res;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_RNG || backend == NULL ||
      backend->ops == NULL || backend->ops->generate == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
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
  owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (owner != NULL && owner != d)
    {
      return rng_res(OS_BUSY);
    }

  priv = dev_priv(d);
  pending.base._tag = 0u;
  pending.dev = d;
  pending.backend = backend;
  pending.have_hw_lock = false;
  pending.hw_lock_consumed = false;
  if (!__atomic_load_n(&priv->msess.initialized, __ATOMIC_ACQUIRE))
    {
      res = os_typed_pi_lock_init(&pending.hw_lock);
      if (res.code != OS_OK)
        {
          return rng_res(res.code);
        }
      pending.have_hw_lock = true;
    }

  res = os_typed_msess_register_or_update(&g_rng_registry, &priv->msess,
                                          &g_rng_msess_ops,
                                          (uint32_t)UINT16_MAX,
                                          OS_DOMAIN_RNG,
                                          rng_apply_register_locked,
                                          &pending.base);

  if (pending.have_hw_lock && !pending.hw_lock_consumed)
    {
      os_typed_pi_lock_destroy(&pending.hw_lock);
    }

  return res;
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_rng_open_device(const struct os_device_desc *dev, os_rng *out)
{
  os_rng_dev *d;
  rng_sync_priv *priv;
  os_typed_msess_node *node;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RNG_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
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
  priv = dev_priv(d);
  if (!__atomic_load_n(&priv->msess.initialized, __ATOMIC_ACQUIRE))
    {
      return rng_res(OS_UNAVAILABLE);
    }

  node = (os_typed_msess_node *)os_typed_zalloc(sizeof(*node));
  if (node == NULL)
    {
      return rng_res(OS_NO_MEMORY);
    }

  res = os_typed_msess_open(&g_rng_registry, &priv->msess, node, &out->v);
  if (res.code != OS_OK)
    {
      os_typed_free(node);
    }

  return res;
}

os_result os_rng_open(const os_rng_alias *alias, os_rng *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_RNG_INVALID;
    }

  if (alias == NULL || out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_RNG, OS_DOMAIN_RNG, &dev));
  return os_rng_open_device(dev, out);
}

os_result os_rng_open_path(const char *path, os_rng *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_RNG_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_RNG,
                                       OS_DOMAIN_RNG, &dev));
  return os_rng_open_device(dev, out);
}

os_result os_rng_abort(os_rng rng)
{
  return os_typed_msess_abort(&g_rng_registry, rng.v, OS_DOMAIN_RNG);
}

os_result os_rng_close(os_rng rng, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  return os_typed_msess_close(&g_rng_registry, rng.v, deadline, OS_DOMAIN_RNG);
}

/* =========================================================================
 * Info & Telemetry Snapshots (Thread-Only)
 * =========================================================================
 */

os_result os_rng_get_info(os_rng rng, os_rng_info *out)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rng_dev *d;
  irqstate_t flags;

  if (out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_msess_acquire_op(&g_rng_registry, rng.v, OS_DOMAIN_RNG,
                                   false, false, NULL, &msess, &node));
  d = dev_from_msess(msess);
  flags = spin_lock_irqsave(&msess->lock);
  *out = d->info;
  spin_unlock_irqrestore(&msess->lock, flags);
  os_typed_msess_release_op(msess, node);
  return OS_RESULT_OK;
}

os_result os_rng_get_state(os_rng rng, os_rng_state *out)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rng_dev *d;
  irqstate_t flags;

  if (out == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_msess_acquire_op(&g_rng_registry, rng.v, OS_DOMAIN_RNG,
                                   false, false, NULL, &msess, &node));
  d = dev_from_msess(msess);
  flags = spin_lock_irqsave(&msess->lock);
  out->total_bytes       = d->total_bytes;
  out->op_count          = d->op_count;
  out->slice_count       = d->slice_count;
  out->open_sessions     = msess->open_count;
  out->seed_error_count  = d->seed_error_count;
  out->clock_error_count = d->clock_error_count;
  out->error_count       = d->error_count;
  out->cancel_count      = d->cancel_count;
  out->timeout_count     = d->timeout_count;
  spin_unlock_irqrestore(&msess->lock, flags);
  os_typed_msess_release_op(msess, node);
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
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rng_dev *d;
  rng_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  size_t off = 0u;
  size_t slice_cap;
  os_result res;
  irqstate_t flags;

  /* Context check runs FIRST: ISR must NEVER touch buf. */
  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (len > 0u && buf == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  res = os_typed_msess_acquire_op(&g_rng_registry, rng.v, OS_DOMAIN_RNG,
                                  false, false, &start_abort_seq,
                                  &msess, &node);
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
      os_typed_msess_release_op(msess, node);
      return OS_RESULT_OK;
    }

  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);
  slice_cap = (size_t)d->info.slice_bytes;
  res = OS_RESULT_OK;

  while (off < len)
    {
      size_t rem = len - off;
      size_t slice_len = (rem > slice_cap) ? slice_cap : rem;
      os_rng_slice_diag diag = { 0u, 0u };

      if (rng_check_cancel(d, msess, node, start_abort_seq))
        {
          res = rng_res(OS_CANCELLED);
          break;
        }

      if (deadline.monotonic_ns != 0u && os_typed_deadline_expired(deadline))
        {
          flags = spin_lock_irqsave(&msess->lock);
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
          spin_unlock_irqrestore(&msess->lock, flags);
          res = rng_res(OS_TIMEOUT);
          break;
        }

      res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RNG);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&msess->lock);
          rng_account_error_locked(d, res.code);
          spin_unlock_irqrestore(&msess->lock, flags);
          break;
        }

      if (rng_check_cancel(d, msess, node, start_abort_seq))
        {
          os_typed_pi_lock_release(&priv->hw_lock);
          res = rng_res(OS_CANCELLED);
          break;
        }

      res = os_typed_norm_res(
        d->hw->ops->generate(d->hw, buf + off, slice_len, deadline, &diag),
        OS_DOMAIN_RNG);
      os_typed_pi_lock_release(&priv->hw_lock);

      flags = spin_lock_irqsave(&msess->lock);
      rng_account_slice_locked(d, res, &diag);
      spin_unlock_irqrestore(&msess->lock, flags);

      if (res.code != OS_OK)
        {
          break;
        }

      off += slice_len;
    }

  /* Strong atomic commit vs unconditional cryptographic zeroize on failure */
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&msess->lock);
      d->total_bytes += (uint64_t)len;
      d->op_count++;
      spin_unlock_irqrestore(&msess->lock, flags);
    }
  else
    {
      rng_zeroize(buf, len);
    }

  os_typed_msess_release_op(msess, node);
  return res;
}

static os_result rng_read_word(os_rng rng,
                               uint8_t *out_bytes,
                               size_t width,
                               os_deadline deadline)
{
  uint8_t raw[8];
  os_result res;

  if (out_bytes != NULL)
    {
      memset(out_bytes, 0, width);
    }

  if (os_typed_in_bad_thread_context())
    {
      return rng_res(OS_INVALID_CONTEXT);
    }

  if (out_bytes == NULL)
    {
      return rng_res(OS_INVALID_ARGUMENT);
    }

  res = os_rng_fill(rng, raw, width, deadline);
  if (res.code == OS_OK)
    {
      memcpy(out_bytes, raw, width);
    }

  rng_zeroize(raw, width);
  return res;
}

os_result os_rng_read_u32(os_rng rng, uint32_t *out, os_deadline deadline)
{
  return rng_read_word(rng, (uint8_t *)out, sizeof(*out), deadline);
}

os_result os_rng_read_u64(os_rng rng, uint64_t *out, os_deadline deadline)
{
  return rng_read_word(rng, (uint8_t *)out, sizeof(*out), deadline);
}
