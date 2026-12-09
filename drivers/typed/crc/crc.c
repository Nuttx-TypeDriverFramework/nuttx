#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/multi_session.h>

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
#define CRC_PRESET_COUNT 8u

/* Lock hierarchy (strictly monotone across all paths):
 *   msess.lifecycle_lock (pi_lock)
 *     < hw_lock (pi_lock)
 *       < g_crc_registry.reg.lock (spinlock)
 *         < msess.lock (spinlock)
 */
typedef struct crc_sync_priv
{
  os_typed_msess_dev msess;
  os_typed_pi_lock   hw_lock;
} crc_sync_priv;

typedef struct crc_reg_pending
{
  os_typed_msess_reg_ctx base;
  os_crc_dev            *dev;
  os_crc_backend        *backend;
  os_typed_pi_lock       hw_lock;
  bool                   have_hw_lock;
  bool                   hw_lock_consumed;
} crc_reg_pending;

_Static_assert(CONFIG_OS_CRC_SLICE_BYTES > 0u,
               "CONFIG_OS_CRC_SLICE_BYTES must be positive");
_Static_assert(sizeof(os_crc) == 4u,
               "os_crc handle must be 4 bytes");
_Static_assert(sizeof(crc_sync_priv) <=
                 sizeof(((struct os_crc_dev *)0)->sync_storage),
               "os_crc_dev.sync_storage too small for crc_sync_priv");
_Static_assert(_Alignof(crc_sync_priv) <= _Alignof(uint64_t),
               "os_crc_dev.sync_storage alignment mismatch");
_Static_assert(offsetof(crc_sync_priv, msess) == 0u,
               "crc_sync_priv.msess must be first member");

static os_typed_msess_registry g_crc_registry = OS_TYPED_MSESS_REGISTRY_INIT;

static const os_crc_config g_crc_presets[CRC_PRESET_COUNT] =
{
  [OS_CRC_PRESET_CRC32_IEEE - 1u] =
    { UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF), UINT32_C(0xFFFFFFFF), 32u, true,  true  },
  [OS_CRC_PRESET_CRC32C_CASTAGNOLI - 1u] =
    { UINT32_C(0x1EDC6F41), UINT32_C(0xFFFFFFFF), UINT32_C(0xFFFFFFFF), 32u, true,  true  },
  [OS_CRC_PRESET_CRC32_MPEG2 - 1u] =
    { UINT32_C(0x04C11DB7), UINT32_C(0xFFFFFFFF), UINT32_C(0x00000000), 32u, false, false },
  [OS_CRC_PRESET_CRC16_MODBUS - 1u] =
    { UINT32_C(0x00008005), UINT32_C(0x0000FFFF), UINT32_C(0x00000000), 16u, true,  true  },
  [OS_CRC_PRESET_CRC16_CCITT_FALSE - 1u] =
    { UINT32_C(0x00001021), UINT32_C(0x0000FFFF), UINT32_C(0x00000000), 16u, false, false },
  [OS_CRC_PRESET_CRC16_XMODEM - 1u] =
    { UINT32_C(0x00001021), UINT32_C(0x00000000), UINT32_C(0x00000000), 16u, false, false },
  [OS_CRC_PRESET_CRC8_SMBUS - 1u] =
    { UINT32_C(0x00000007), UINT32_C(0x00000000), UINT32_C(0x00000000),  8u, false, false },
  [OS_CRC_PRESET_CRC7_MMC - 1u] =
    { UINT32_C(0x00000009), UINT32_C(0x00000000), UINT32_C(0x00000000),  7u, false, false }
};

/* =========================================================================
 * Container, Result, Bit-Math & Configuration Validation Helpers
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

static inline crc_sync_priv *dev_priv(os_crc_dev *d)
{
  return (crc_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline crc_sync_priv *priv_from_msess(os_typed_msess_dev *msess)
{
  return OS_CONTAINER_OF(msess, crc_sync_priv, msess);
}

static inline os_crc_dev *dev_from_msess(os_typed_msess_dev *msess)
{
  crc_sync_priv *priv = priv_from_msess(msess);
  return (os_crc_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_crc_dev, sync_storage));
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

static os_result crc_validate_config(const os_crc_config *cfg,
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

static os_result crc_validate_stream(const os_crc_stream *stream,
                                     uint32_t *out_mask)
{
  uint32_t mask = 0u;

  if (stream->magic != CRC_STREAM_MAGIC)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_UNINITIALIZED_STREAM);
    }

  OS_TRY(crc_validate_config(&stream->cfg, &mask));
  if ((stream->state & ~mask) != 0u)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_VALUE_RANGE);
    }

  if (out_mask != NULL)
    {
      *out_mask = mask;
    }

  return OS_RESULT_OK;
}

static bool crc_default_poly_fits_width_mask(uint32_t width_mask,
                                             uint32_t poly)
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

static void crc_account_error_locked(os_crc_dev *d, uint16_t code)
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

static bool crc_check_cancel(os_crc_dev *d,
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

static os_result crc_on_first_open(os_typed_msess_dev *msess,
                                   os_typed_msess_node *first_node)
{
  os_crc_dev *d = dev_from_msess(msess);

  (void)first_node;
  if (d->hw != NULL && d->hw->ops->session_open != NULL)
    {
      return os_typed_norm_res(d->hw->ops->session_open(d->hw), OS_DOMAIN_CRC);
    }

  return OS_RESULT_OK;
}

static void crc_on_last_close(os_typed_msess_dev *msess)
{
  os_crc_dev *d = dev_from_msess(msess);

  if (d->hw != NULL && d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }
}

static void crc_on_reset_destroy(os_typed_msess_dev *msess)
{
  os_crc_dev *d = dev_from_msess(msess);
  crc_sync_priv *priv = priv_from_msess(msess);

  if (d->hw != NULL)
    {
      __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
      d->hw = NULL;
    }

  os_typed_pi_lock_destroy(&priv->hw_lock);
}

static const os_typed_msess_ops g_crc_msess_ops =
{
  .on_first_open    = crc_on_first_open,
  .on_last_close    = crc_on_last_close,
  .on_reset_destroy = crc_on_reset_destroy,
  .timeout_policy   = OS_TYPED_MSESS_KEEP_CLOSING
};

static os_result crc_apply_register_locked(os_typed_msess_dev *msess,
                                           os_typed_msess_reg_ctx *ctx)
{
  crc_reg_pending *p = OS_CONTAINER_OF(ctx, crc_reg_pending, base);
  os_crc_dev *d = p->dev;
  os_crc_dev *owner = __atomic_load_n(&p->backend->owner, __ATOMIC_ACQUIRE);
  crc_sync_priv *priv = priv_from_msess(msess);
  os_crc_backend *old_hw;

  if (owner != NULL && owner != d)
    {
      return crc_res(OS_BUSY);
    }

  if (!__atomic_load_n(&msess->initialized, __ATOMIC_RELAXED))
    {
      if (!p->have_hw_lock)
        {
          return crc_res(OS_BUSY);
        }

      d->hw = NULL;
      d->total_bytes = 0u;
      d->op_count = 0u;
      d->slice_count = 0u;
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
  d->info.slice_bytes = (uint32_t)CONFIG_OS_CRC_SLICE_BYTES;
  p->backend->info.slice_bytes = d->info.slice_bytes;
  __atomic_store_n(&p->backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend Registration & Family Reset
 * =========================================================================
 */

void os_crc_family_reset(void)
{
  os_typed_msess_family_reset(&g_crc_registry);
}

os_result os_crc_register_device(const os_device_desc *dev,
                                 os_crc_backend *backend)
{
  os_crc_dev *d;
  const os_crc_family_config_t *fcfg;
  crc_sync_priv *priv;
  os_crc_dev *owner;
  crc_reg_pending pending;
  os_result res;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_CRC || backend == NULL ||
      backend->ops == NULL || backend->ops->accumulate == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  fcfg = (const os_crc_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u ||
      backend->info.width_mask == 0u ||
      (backend->info.caps & ~CRC_KNOWN_CAPS_MASK) != 0u)
    {
      return crc_res(OS_CONFIG_CONFLICT);
    }

  if ((backend->info.caps & OS_CRC_CAP_CUSTOM_POLY) == 0u &&
      !crc_default_poly_fits_width_mask(backend->info.width_mask,
                                        backend->info.default_poly))
    {
      return crc_res(OS_CONFIG_CONFLICT);
    }

  d = (os_crc_dev *)(uintptr_t)dev->runtime;
  owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (owner != NULL && owner != d)
    {
      return crc_res(OS_BUSY);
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
          return crc_res(res.code);
        }
      pending.have_hw_lock = true;
    }

  res = os_typed_msess_register_or_update(&g_crc_registry, &priv->msess,
                                          &g_crc_msess_ops,
                                          (uint32_t)UINT16_MAX,
                                          OS_DOMAIN_CRC,
                                          crc_apply_register_locked,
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

os_result os_crc_open_device(const struct os_device_desc *dev, os_crc *out)
{
  os_crc_dev *d;
  crc_sync_priv *priv;
  os_typed_msess_node *node;
  os_result res;

  if (out != NULL)
    {
      *out = OS_CRC_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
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
  priv = dev_priv(d);
  if (!__atomic_load_n(&priv->msess.initialized, __ATOMIC_ACQUIRE))
    {
      return crc_res(OS_UNAVAILABLE);
    }

  node = (os_typed_msess_node *)os_typed_zalloc(sizeof(*node));
  if (node == NULL)
    {
      return crc_res(OS_NO_MEMORY);
    }

  res = os_typed_msess_open(&g_crc_registry, &priv->msess, node, &out->v);
  if (res.code != OS_OK)
    {
      os_typed_free(node);
    }

  return res;
}

os_result os_crc_open(const os_crc_alias *alias, os_crc *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_CRC_INVALID;
    }

  if (alias == NULL || out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_CRC, OS_DOMAIN_CRC, &dev));
  return os_crc_open_device(dev, out);
}

os_result os_crc_open_path(const char *path, os_crc *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_CRC_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_CRC,
                                       OS_DOMAIN_CRC, &dev));
  return os_crc_open_device(dev, out);
}

os_result os_crc_abort(os_crc crc)
{
  return os_typed_msess_abort(&g_crc_registry, crc.v, OS_DOMAIN_CRC);
}

os_result os_crc_close(os_crc crc, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  return os_typed_msess_close(&g_crc_registry, crc.v, deadline, OS_DOMAIN_CRC);
}

/* =========================================================================
 * Info & Telemetry Snapshots (Thread-Only)
 * =========================================================================
 */

os_result os_crc_get_info(os_crc crc, os_crc_info *out)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_crc_dev *d;
  irqstate_t flags;

  if (out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_msess_acquire_op(&g_crc_registry, crc.v, OS_DOMAIN_CRC,
                                   false, false, NULL, &msess, &node));
  d = dev_from_msess(msess);
  flags = spin_lock_irqsave(&msess->lock);
  *out = d->info;
  spin_unlock_irqrestore(&msess->lock, flags);
  os_typed_msess_release_op(msess, node);
  return OS_RESULT_OK;
}

os_result os_crc_get_state(os_crc crc, os_crc_state *out)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_crc_dev *d;
  irqstate_t flags;

  if (out == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_msess_acquire_op(&g_crc_registry, crc.v, OS_DOMAIN_CRC,
                                   false, false, NULL, &msess, &node));
  d = dev_from_msess(msess);
  flags = spin_lock_irqsave(&msess->lock);
  out->total_bytes   = d->total_bytes;
  out->op_count      = d->op_count;
  out->slice_count   = d->slice_count;
  out->open_sessions = msess->open_count;
  out->error_count   = d->error_count;
  out->cancel_count  = d->cancel_count;
  out->timeout_count = d->timeout_count;
  spin_unlock_irqrestore(&msess->lock, flags);
  os_typed_msess_release_op(msess, node);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Preset Lookup & Pure Lock-Free Stream Init / Finish (ISR-Safe)
 * =========================================================================
 */

os_result os_crc_config_from_preset(os_crc_preset preset,
                                    os_crc_config *out_cfg)
{
  uint32_t idx = (uint32_t)preset;

  if (out_cfg == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  memset(out_cfg, 0, sizeof(*out_cfg));
  if (idx < 1u || idx > CRC_PRESET_COUNT)
    {
      return crc_err(OS_INVALID_ARGUMENT, OS_CRC_ERR_INVALID_PRESET);
    }

  *out_cfg = g_crc_presets[idx - 1u];
  return OS_RESULT_OK;
}

os_result os_crc_stream_init(os_crc_stream *stream,
                             const os_crc_config *cfg)
{
  uint32_t mask = 0u;

  if (stream != NULL)
    {
      /* Always clear prior magic even if validation fails. */
      memset(stream, 0, sizeof(*stream));
    }

  if (stream == NULL || cfg == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(crc_validate_config(cfg, &mask));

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

  if (out_crc != NULL)
    {
      *out_crc = 0u;
    }

  if (stream == NULL || out_crc == NULL)
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(crc_validate_stream(stream, &mask));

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
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_crc_dev *d;
  crc_sync_priv *priv;
  os_crc_info info;
  uint32_t start_abort_seq = 0u;
  uint32_t mask = 0u;
  uint32_t cur_state;
  size_t off = 0u;
  size_t slice_cap;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return crc_res(OS_INVALID_CONTEXT);
    }

  if (stream == NULL || (len > 0u && data == NULL))
    {
      return crc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(crc_validate_stream(stream, &mask));
  OS_TRY(os_typed_msess_acquire_op(&g_crc_registry, crc.v, OS_DOMAIN_CRC,
                                   false, false, &start_abort_seq,
                                   &msess, &node));

  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);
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
      res = crc_err(OS_UNSUPPORTED, OS_CRC_ERR_UNSUPPORTED_FEATURE);
      goto out_release;
    }

  if (len == 0u)
    {
      res = OS_RESULT_OK;
      goto out_release;
    }

  cur_state = stream->state;
  res = OS_RESULT_OK;

  while (off < len)
    {
      size_t rem = len - off;
      size_t slice_len = (rem > slice_cap) ? slice_cap : rem;
      uint32_t next_state = 0u;

      if (crc_check_cancel(d, msess, node, start_abort_seq))
        {
          res = crc_res(OS_CANCELLED);
          break;
        }

      if (deadline.monotonic_ns != 0u && os_typed_deadline_expired(deadline))
        {
          flags = spin_lock_irqsave(&msess->lock);
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
          spin_unlock_irqrestore(&msess->lock, flags);
          res = crc_res(OS_TIMEOUT);
          break;
        }

      res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_CRC);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&msess->lock);
          crc_account_error_locked(d, res.code);
          spin_unlock_irqrestore(&msess->lock, flags);
          break;
        }

      if (crc_check_cancel(d, msess, node, start_abort_seq))
        {
          os_typed_pi_lock_release(&priv->hw_lock);
          res = crc_res(OS_CANCELLED);
          break;
        }

      res = os_typed_norm_res(
        d->hw->ops->accumulate(d->hw, &stream->cfg, cur_state,
                               data + off, slice_len, &next_state),
        OS_DOMAIN_CRC);
      os_typed_pi_lock_release(&priv->hw_lock);

      flags = spin_lock_irqsave(&msess->lock);
      d->slice_count++;
      if (res.code != OS_OK)
        {
          crc_account_error_locked(d, res.code);
        }
      spin_unlock_irqrestore(&msess->lock, flags);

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
      flags = spin_lock_irqsave(&msess->lock);
      d->total_bytes += (uint64_t)len;
      d->op_count++;
      spin_unlock_irqrestore(&msess->lock, flags);
    }

out_release:
  os_typed_msess_release_op(msess, node);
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

  if (os_typed_in_bad_thread_context())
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
