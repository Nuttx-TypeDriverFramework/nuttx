#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <drivers/typed/core/multi_session.h>
#include <drivers/typed/jpeg/jpeg_internal.h>

#include <nuttx/typed/backend/jpeg.h>
#include <nuttx/typed/backend/jpeg_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/surface.h>
#include <string.h>

/* Lock hierarchy (strictly monotone across all paths):
 *   gate.msess.lifecycle_lock < gate.gate
 *     < g_jpeg_reg.reg.lock < gate.msess.lock < backend internal lock
 */

typedef struct jpeg_sync_priv
{
  os_typed_msess_gate gate;
  os_typed_drain_ref  abort_ref;
  uint16_t            hw_surface_align;
  bool                cancel_flag; /* Atomic single source of truth */
} jpeg_sync_priv;

typedef struct jpeg_reg_pending
{
  os_typed_cb_ctx  base;
  os_jpeg_dev     *d;
  os_jpeg_backend *backend;
  uint32_t         caps;
  uint16_t         raw_surf_align;
  uint16_t         raw_src_align;
  uint16_t         eff_align;
} jpeg_reg_pending;

typedef struct jpeg_decode_plan
{
  os_jpeg_parsed_header parsed;
  uintptr_t             dst_pixel_bus_addr;
  uint16_t              dst_x;
  uint16_t              dst_y;
  uint16_t              copy_w;
  uint16_t              copy_h;
  bool                  inject_dht;
} jpeg_decode_plan;

typedef struct jpeg_encode_plan
{
  uintptr_t      src_pixel_bus_addr;
  os_jpeg_chroma chroma;
  uint16_t       sx;
  uint16_t       sy;
  uint16_t       enc_w;
  uint16_t       enc_h;
  uint8_t        quality;
} jpeg_encode_plan;

_Static_assert(sizeof(os_jpeg) == 4u, "os_jpeg handle must be 4 bytes");
_Static_assert(offsetof(jpeg_sync_priv, gate) == 0u,
               "jpeg_sync_priv.gate must sit at offset 0");
_Static_assert(OS_DMA_MASTER_CPU == 0u, "OS_DMA_MASTER_CPU must be 0");
_Static_assert(sizeof(jpeg_sync_priv) <=
                 sizeof(((struct os_jpeg_dev *)0)->sync_storage),
               "os_jpeg_dev.sync_storage too small for jpeg_sync_priv");
_Static_assert(_Alignof(jpeg_sync_priv) <= _Alignof(uint64_t),
               "os_jpeg_dev.sync_storage alignment mismatch");

static os_typed_msess_registry g_jpeg_reg = OS_TYPED_MSESS_REGISTRY_INIT;

/* =========================================================================
 * Container, Alignment & Session Helpers
 * =========================================================================
 */

static inline jpeg_sync_priv *dev_priv(os_jpeg_dev *d)
{
  return (jpeg_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline const jpeg_sync_priv *dev_priv_const(const os_jpeg_dev *d)
{
  return (const jpeg_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_jpeg_dev *dev_from_msess(os_typed_msess_dev *m)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(m, jpeg_sync_priv, gate.msess);
  return (os_jpeg_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_jpeg_dev, sync_storage));
}

static inline void set_cancel_flag(jpeg_sync_priv *priv, bool value)
{
  __atomic_store_n(&priv->cancel_flag, value, __ATOMIC_RELEASE);
}

static os_result acquire_session_op(os_jpeg handle,
                                    bool allow_isr,
                                    os_jpeg_dev **out_dev,
                                    os_typed_msess_node **out_node,
                                    uint32_t *out_abort_seq)
{
  os_typed_msess_dev *mdev = NULL;
  os_result res;

  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return jpeg_res(OS_INVALID_CONTEXT);
    }

  res = os_typed_msess_acquire_op(&g_jpeg_reg, handle.v, OS_DOMAIN_JPEG,
                                  allow_isr, false, out_abort_seq,
                                  &mdev, out_node);
  if (res.code == OS_OK) { *out_dev = dev_from_msess(mdev); }
  return res;
}

static inline void release_session_op(os_jpeg_dev *d,
                                      os_typed_msess_node *node)
{
  os_typed_msess_release_op(&dev_priv(d)->gate.msess, node);
}

/* =========================================================================
 * Multi-Session Lifecycle & FIFO Hardware Gate Callbacks
 * =========================================================================
 */

static os_result jpeg_on_first_open(os_typed_msess_dev *msess,
                                    os_typed_msess_node *first_node)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(msess, jpeg_sync_priv, gate.msess);
  os_jpeg_dev *d = dev_from_msess(msess);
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
                            OS_DOMAIN_JPEG).code != OS_OK)
        {
          return jpeg_res(OS_IO_ERROR);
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
                                        OS_DOMAIN_JPEG);
      if (res.code != OS_OK) { return res; }
    }

  flags = spin_lock_irqsave(&msess->lock);
  os_typed_fifo_gate_init(&priv->gate.gate);
  os_typed_drain_init(&priv->abort_ref);
  d->job_active = false;
  set_cancel_flag(priv, false);
  spin_unlock_irqrestore(&msess->lock, flags);
  return OS_RESULT_OK;
}

static void jpeg_on_last_close(os_typed_msess_dev *msess)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(msess, jpeg_sync_priv, gate.msess);
  os_jpeg_dev *d = dev_from_msess(msess);
  bool need_abort;
  bool abort_ok = true;
  irqstate_t flags;

  flags = spin_lock_irqsave(&msess->lock);
  os_typed_drain_wait_locked(&priv->abort_ref, &msess->lock, &flags);
  need_abort = !msess->registered || d->faulted ||
               os_typed_msess_is_quarantined(msess);
  spin_unlock_irqrestore(&msess->lock, flags);

  if (d->hw != NULL && d->hw->ops != NULL)
    {
      if (need_abort && d->hw->ops->abort_hw != NULL)
        {
          os_result ares = os_typed_norm_res(d->hw->ops->abort_hw(d->hw),
                                             OS_DOMAIN_JPEG);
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
  d->job_active = false;
  set_cancel_flag(priv, false);
  spin_unlock_irqrestore(&msess->lock, flags);
}

static os_typed_waiter *jpeg_on_abort_session_locked(
  os_typed_msess_dev *msess,
  os_typed_msess_node *node,
  bool *out_need_post)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(msess, jpeg_sync_priv, gate.msess);
  os_jpeg_dev *d = dev_from_msess(msess);
  os_typed_waiter *ready;
  bool was_owner = false;

  *out_need_post = false;
  ready = os_typed_msess_gate_abort_session_locked(&priv->gate, node,
                                                   &was_owner);
  if (was_owner && d->job_active &&
      !__atomic_load_n(&priv->cancel_flag, __ATOMIC_RELAXED))
    {
      set_cancel_flag(priv, true);
      if (d->hw != NULL && d->hw->ops != NULL &&
          d->hw->ops->signal_abort != NULL &&
          os_typed_drain_try_enter_locked(&msess->lifecycle_ref))
        {
          if (os_typed_drain_try_enter_locked(&priv->abort_ref))
            {
              *out_need_post = true;
            }
          else
            {
              os_typed_waiter *wake_ref =
                os_typed_drain_leave_locked(&msess->lifecycle_ref);
              if (wake_ref != NULL)
                {
                  os_typed_waiter **tail = &ready;
                  while (*tail != NULL)
                    {
                      tail = &(*tail)->next;
                    }
                  *tail = wake_ref;
                }
            }
        }
    }

  return ready;
}

static void jpeg_on_abort_post(os_typed_msess_dev *msess)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(msess, jpeg_sync_priv, gate.msess);
  os_jpeg_dev *d = dev_from_msess(msess);
  os_jpeg_backend *hw = d->hw;

  if (hw != NULL && hw->ops != NULL && hw->ops->signal_abort != NULL)
    {
      hw->ops->signal_abort(hw);
    }

  os_typed_drain_leave(&priv->abort_ref, &msess->lock);
  os_typed_drain_leave(&msess->lifecycle_ref, &msess->lock);
}

static void jpeg_on_reset_destroy(os_typed_msess_dev *msess)
{
  jpeg_sync_priv *priv = OS_CONTAINER_OF(msess, jpeg_sync_priv, gate.msess);
  os_jpeg_dev *d = dev_from_msess(msess);
  irqstate_t flags = spin_lock_irqsave(&msess->lock);

  os_typed_fifo_gate_init(&priv->gate.gate);
  d->job_active = false;
  set_cancel_flag(priv, false);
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

static bool jpeg_needs_reset_close(os_typed_msess_dev *msess)
{
  os_jpeg_dev *d = dev_from_msess(msess);
  irqstate_t flags = spin_lock_irqsave(&msess->lock);
  bool faulted = d->faulted;

  spin_unlock_irqrestore(&msess->lock, flags);
  return faulted;
}

static const os_typed_msess_ops g_jpeg_msess_ops =
{
  .on_first_open           = jpeg_on_first_open,
  .on_last_close           = jpeg_on_last_close,
  .on_abort_session_locked = jpeg_on_abort_session_locked,
  .on_abort_post           = jpeg_on_abort_post,
  .on_reset_destroy        = jpeg_on_reset_destroy,
  .needs_reset_close       = jpeg_needs_reset_close,
  .timeout_policy          = OS_TYPED_MSESS_KEEP_CLOSING
};

static os_result jpeg_gate_check_locked(os_typed_msess_gate *g,
                                        os_typed_msess_node *node,
                                        bool post_grant)
{
  const os_jpeg_dev *d = dev_from_msess(&g->msess);
  (void)node;
  (void)post_grant;

  if (d->faulted)
    {
      return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
    }
  return OS_RESULT_OK;
}

static os_result acquire_hw_owner(os_jpeg_dev *d,
                                  os_typed_msess_node *node,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  jpeg_sync_priv *priv = dev_priv(d);
  os_result res = os_typed_msess_gate_acquire(&priv->gate, node,
                                              start_abort_seq, deadline,
                                              OS_DOMAIN_JPEG,
                                              jpeg_gate_check_locked);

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

static inline void release_hw_owner(jpeg_sync_priv *priv)
{
  os_typed_msess_gate_release(&priv->gate);
}

/* =========================================================================
 * Backend Registration, Lock-Free Cancellation & Family Reset
 * =========================================================================
 */

bool os_jpeg_backend_is_cancelled(const os_jpeg_backend *backend)
{
  const os_jpeg_dev *d;

  if (backend == NULL) { return false; }
  d = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (d == NULL) { return false; }
  return __atomic_load_n(&dev_priv_const(d)->cancel_flag, __ATOMIC_ACQUIRE);
}

void os_jpeg_family_reset(void)
{
  os_typed_msess_family_reset(&g_jpeg_reg);
}

static os_result jpeg_apply_reg_locked(os_typed_msess_dev *msess,
                                       os_typed_cb_ctx *ctx,
                                       bool is_rereg)
{
  const jpeg_reg_pending *p = OS_CONTAINER_OF(ctx, jpeg_reg_pending, base);
  jpeg_sync_priv *priv = OS_CONTAINER_OF(msess, jpeg_sync_priv, gate.msess);
  os_jpeg_dev *d = p->d;
  os_jpeg_backend *backend = p->backend;
  os_jpeg_backend *old_hw;
  os_jpeg_dev *cur_owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != d)
    {
      return jpeg_res(OS_BUSY);
    }

  if (!is_rereg)
    {
      memset(d, 0, offsetof(struct os_jpeg_dev, sync_storage));
      os_typed_fifo_gate_init(&priv->gate.gate);
      os_typed_drain_init(&priv->abort_ref);
      set_cancel_flag(priv, false);
    }

  old_hw = d->hw;
  if (is_rereg && old_hw != NULL && old_hw != backend)
    {
      __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
    }

  d->hw = backend;
  d->info = backend->info;
  d->info.caps = p->caps;
  d->info.surface_align_bytes = p->eff_align;
  d->info.src_align_bytes = p->raw_src_align;
  if (backend->mode == OS_JPEG_BACKEND_DIRECT_RGB) { d->info.mcu_buf_bytes = 0u; }
  priv->hw_surface_align = p->raw_surf_align;
  __atomic_store_n(&backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static bool jpeg_reg_is_busy_locked(const os_typed_msess_dev *msess,
                                    const os_typed_cb_ctx *ctx)
{
  const os_jpeg_dev *d =
    dev_from_msess((os_typed_msess_dev *)(uintptr_t)msess);

  (void)ctx;
  return d->faulted;
}

static const os_typed_msess_reg_ops g_jpeg_reg_ops =
{
  .is_busy_locked = jpeg_reg_is_busy_locked,
  .apply_locked   = jpeg_apply_reg_locked,
};

os_result os_jpeg_register_device(const os_device_desc *dev,
                                  os_jpeg_backend *backend)
{
  os_jpeg_dev *d;
  const os_jpeg_family_config_t *fcfg;
  jpeg_sync_priv *priv;
  jpeg_reg_pending pending;
  uint32_t caps;
  uint16_t raw_surf_align;
  uint16_t raw_src_align;
  uint32_t eff_align;

  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  if (dev == NULL || backend == NULL || backend->ops == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_JPEG, OS_DOMAIN_JPEG));
  if (backend->ops->abort_hw == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_jpeg_family_config_t *)(uintptr_t)dev->family_config;
  caps = backend->info.caps;
  if (fcfg->flags != 0u ||
      backend->dma_master_id >= OS_DMA_MAX_MASTERS ||
      backend->info.max_width == 0u || backend->info.max_height == 0u ||
      (caps & ~JPEG_KNOWN_CAPS_MASK) != 0u ||
      backend->info.supported_pixel_formats == 0u ||
      (backend->info.supported_pixel_formats & ~JPEG_COLOR_FMT_MASK) != 0u ||
      !os_typed_is_pow2_or_zero_u16(backend->info.surface_align_bytes) ||
      !os_typed_is_pow2_or_zero_u16(backend->info.src_align_bytes))
    {
      return jpeg_res(OS_CONFIG_CONFLICT);
    }

  if (backend->mode == OS_JPEG_BACKEND_MCU_YCBCR)
    {
      if ((caps & OS_JPEG_CAP_DIRECT_RGB_DMA) != 0u ||
          backend->info.mcu_buf_bytes < 768u ||
          (backend->info.mcu_buf_bytes % 768u) != 0u ||
          ((caps & OS_JPEG_CAP_DECODE) != 0u && backend->ops->decode_mcu == NULL) ||
          ((caps & OS_JPEG_CAP_ENCODE) != 0u && backend->ops->encode_mcu == NULL))
        {
          return jpeg_res(OS_CONFIG_CONFLICT);
        }
      caps |= (uint32_t)OS_JPEG_CAP_SUBRECT_CLIP;
      raw_src_align = 1u;
    }
  else if (backend->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      if (((caps & OS_JPEG_CAP_DECODE) != 0u && backend->ops->decode_rgb == NULL) ||
          ((caps & OS_JPEG_CAP_ENCODE) != 0u && backend->ops->encode_rgb == NULL))
        {
          return jpeg_res(OS_CONFIG_CONFLICT);
        }
      caps |= (uint32_t)OS_JPEG_CAP_DIRECT_RGB_DMA;
      raw_src_align = backend->info.src_align_bytes ? backend->info.src_align_bytes : 1u;
    }
  else
    {
      return jpeg_res(OS_CONFIG_CONFLICT);
    }

  raw_surf_align = backend->info.surface_align_bytes ? backend->info.surface_align_bytes : 1u;
  eff_align = os_surface_effective_align((uint32_t)raw_surf_align);
  if (eff_align == 0u || eff_align > UINT16_MAX) { return jpeg_res(OS_CONFIG_CONFLICT); }

  d = (os_jpeg_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);

  pending.base._tag = 0u;
  pending.d = d;
  pending.backend = backend;
  pending.caps = caps;
  pending.raw_surf_align = raw_surf_align;
  pending.raw_src_align = raw_src_align;
  pending.eff_align = (uint16_t)eff_align;

  return os_typed_msess_register_or_update(&g_jpeg_reg, &priv->gate.msess,
                                           &g_jpeg_msess_ops, 0u,
                                           OS_DOMAIN_JPEG, &g_jpeg_reg_ops,
                                           &pending.base);
}

/* =========================================================================
 * Public Multi-Session Lifecycle API
 * =========================================================================
 */

os_result os_jpeg_open_device(const struct os_device_desc *dev, os_jpeg *out)
{
  os_jpeg_dev *d;
  jpeg_sync_priv *priv;
  os_typed_msess_node *node;
  uint32_t raw = 0u;
  os_result res;

  if (out != NULL) { *out = OS_JPEG_INVALID; }
  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_JPEG, OS_DOMAIN_JPEG,
                                      out != NULL ? &raw : NULL));

  d = (os_jpeg_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  if (!os_typed_dev_is_ready_acq(&priv->gate.msess.slot_state))
    {
      return jpeg_res(OS_UNAVAILABLE);
    }

  node = (os_typed_msess_node *)os_typed_zalloc(sizeof(*node));
  if (node == NULL) { return jpeg_res(OS_NO_MEMORY); }

  res = os_typed_msess_open(&g_jpeg_reg, &priv->gate.msess, node, &raw);
  if (res.code != OS_OK)
    {
      os_typed_free(node);
      return os_typed_norm_res(res, OS_DOMAIN_JPEG);
    }

  out->v = raw;
  return OS_RESULT_OK;
}

os_result os_jpeg_open(const os_jpeg_alias *alias, os_jpeg *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL) { *out = OS_JPEG_INVALID; }
  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  if (alias == NULL || out == NULL) { return jpeg_res(OS_INVALID_ARGUMENT); }

  res = os_typed_resolve_alias_checked(alias->name, alias->optional,
                                       OS_FAMILY_JPEG, OS_DOMAIN_JPEG, &dev);
  return (res.code == OS_OK) ? os_jpeg_open_device(dev, out) : res;
}

os_result os_jpeg_open_path(const char *path, os_jpeg *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL) { *out = OS_JPEG_INVALID; }
  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  if (path == NULL || out == NULL) { return jpeg_res(OS_INVALID_ARGUMENT); }

  res = os_typed_resolve_path_checked(path, OS_FAMILY_JPEG,
                                      OS_DOMAIN_JPEG, &dev);
  return (res.code == OS_OK) ? os_jpeg_open_device(dev, out) : res;
}

os_result os_jpeg_abort(os_jpeg jpeg)
{
  return os_typed_msess_abort(&g_jpeg_reg, jpeg.v, OS_DOMAIN_JPEG);
}

os_result os_jpeg_close(os_jpeg jpeg, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  return os_typed_msess_close(&g_jpeg_reg, jpeg.v, deadline, OS_DOMAIN_JPEG);
}

/* =========================================================================
 * ISR-Safe Info, Telemetry Snapshots & Header Probe
 * =========================================================================
 */

os_result os_jpeg_get_info(os_jpeg jpeg, os_jpeg_info *out)
{
  os_jpeg_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  jpeg_sync_priv *priv;
  os_jpeg_info snap;
  uint16_t raw_align;
  uint32_t eff_align;
  irqstate_t flags;
  os_result res;

  if (out == NULL) { return jpeg_res(OS_INVALID_ARGUMENT); }
  memset(out, 0, sizeof(*out));

  res = acquire_session_op(jpeg, true, &d, &node, NULL);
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

os_result os_jpeg_get_state(os_jpeg jpeg, os_jpeg_state *out)
{
  os_jpeg_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  jpeg_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL) { return jpeg_res(OS_INVALID_ARGUMENT); }
  memset(out, 0, sizeof(*out));

  res = acquire_session_op(jpeg, true, &d, &node, NULL);
  if (res.code != OS_OK) { return res; }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  out->decode_count = d->decode_count;
  out->encode_count = d->encode_count;
  out->pixel_count = d->pixel_count;
  out->error_count = d->error_count;
  out->abort_count = d->abort_count;
  out->timeout_count = d->timeout_count;
  out->open_sessions = (uint16_t)priv->gate.msess.open_count;
  out->busy = os_typed_fifo_gate_is_locked(&priv->gate.gate) || d->job_active;
  out->faulted = d->faulted;
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
  release_session_op(d, node);
  return OS_RESULT_OK;
}

os_result os_jpeg_probe(os_jpeg jpeg,
                        const uint8_t *src,
                        size_t src_len,
                        os_jpeg_image_info *out_info)
{
  os_jpeg_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  jpeg_sync_priv *priv;
  os_jpeg_info snap;
  os_jpeg_parsed_header parsed;
  irqstate_t flags;
  os_result res;

  if (out_info != NULL) { memset(out_info, 0, sizeof(*out_info)); }
  if (src == NULL || out_info == NULL) { return jpeg_res(OS_INVALID_ARGUMENT); }

  res = acquire_session_op(jpeg, true, &d, &node, NULL);
  if (res.code != OS_OK) { return res; }

  /* Intentionally succeeds even when d->faulted == true. */
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  snap = d->info;
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
  release_session_op(d, node);

  res = os_jpeg_parse_header(src, src_len, &snap, &parsed);
  if (res.code == OS_OK) { *out_info = parsed.info; }
  return res;
}

/* =========================================================================
 * Standalone Writable Surface Alloc / Wrap
 * =========================================================================
 */

static os_result begin_surface_op(os_jpeg jpeg,
                                  const os_surface_spec *spec,
                                  os_surface *out_surf,
                                  bool extra_arg_ok,
                                  os_jpeg_dev **out_dev,
                                  os_typed_msess_node **out_node)
{
  os_result res;

  if (out_surf != NULL) { memset(out_surf, 0, sizeof(*out_surf)); }
  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  if (spec == NULL || out_surf == NULL || !extra_arg_ok)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(jpeg, false, out_dev, out_node, NULL);
  if (res.code != OS_OK) { return res; }

  if (spec->width == 0u || spec->height == 0u || spec->format == 0u)
    {
      release_session_op(*out_dev, *out_node);
      return jpeg_res(OS_INVALID_ARGUMENT);
    }
  if (os_pixel_format_bpp(spec->format) == 0u ||
      ((*out_dev)->info.supported_pixel_formats &
       OS_PIXEL_FMT_BIT(spec->format)) == 0u)
    {
      release_session_op(*out_dev, *out_node);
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
  os_typed_msess_node *node = NULL;
  bool policy_ok = (policy == OS_DMA_ALLOC_FAST || policy == OS_DMA_ALLOC_LARGE);
  os_result res = begin_surface_op(jpeg, spec, out_surf, policy_ok, &d, &node);

  if (res.code != OS_OK) { return res; }
  res = os_surface_alloc_for_master(d->hw->dma_master_id, policy,
                                    dev_priv(d)->hw_surface_align, spec, 0u,
                                    OS_DOMAIN_JPEG, out_surf);
  release_session_op(d, node);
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
  os_typed_msess_node *node = NULL;
  os_result res = begin_surface_op(jpeg, spec, out_surf, cpu_addr != NULL,
                                   &d, &node);

  if (res.code != OS_OK) { return res; }
  res = os_surface_wrap_for_master(d->hw->dma_master_id,
                                   dev_priv(d)->hw_surface_align, cpu_addr,
                                   size_bytes, stride_bytes, spec, 0u,
                                   OS_DOMAIN_JPEG, out_surf);
  release_session_op(d, node);
  return res;
}

/* =========================================================================
 * DIRECT_RGB Bus Resolution & Pre-Validation Helpers
 * =========================================================================
 */

static uint32_t direct_rgb_req_align(const os_jpeg_dev *d,
                                     os_pixel_format fmt,
                                     bool is_write)
{
  uint32_t nat;

  if (is_write)
    {
      return os_surface_format_align(
        (uint32_t)dev_priv_const(d)->hw_surface_align, fmt);
    }

  nat = os_pixel_format_natural_align(fmt);
  return ((uint32_t)d->info.src_align_bytes > nat)
           ? (uint32_t)d->info.src_align_bytes
           : nat;
}

static os_result validate_decode_plan(const os_jpeg_dev *d,
                                      const uint8_t *src,
                                      size_t src_len,
                                      const os_surface *dst,
                                      const os_jpeg_decode_opts *opts,
                                      jpeg_decode_plan *plan)
{
  bool clip_to_dst;
  bool needs_subrect;
  os_result res;

  memset(plan, 0, sizeof(*plan));
  if (!os_surface_desc_valid(dst, NULL, NULL, NULL))
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }
  if ((dst->flags & OS_SURFACE_READ_ONLY) != 0u)
    {
      return jpeg_err(OS_PERMISSION_DENIED, OS_JPEG_ERR_SURFACE_READONLY);
    }
  if (dst->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
    }
  if ((d->info.supported_pixel_formats & OS_PIXEL_FMT_BIT(dst->format)) == 0u)
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_FORMAT_UNSUPPORTED);
    }

  res = os_jpeg_parse_header(src, src_len, &d->info, &plan->parsed);
  if (res.code != OS_OK) { return res; }

  if (!plan->parsed.info.hw_decodable)
    {
      os_jpeg_error_detail detail = OS_JPEG_ERR_UNSUPPORTED_SOF;
      if (plan->parsed.info.progressive &&
          ((d->info.caps & OS_JPEG_CAP_PROGRESSIVE_DEC) == 0u))
        {
          detail = OS_JPEG_ERR_PROGRESSIVE;
        }
      else if (plan->parsed.info.width > d->info.max_width ||
               plan->parsed.info.height > d->info.max_height)
        {
          detail = OS_JPEG_ERR_DIMENSION_EXCEEDED;
        }
      return jpeg_err(OS_UNSUPPORTED, detail);
    }

  plan->dst_x = (opts != NULL) ? opts->dst_x : 0u;
  plan->dst_y = (opts != NULL) ? opts->dst_y : 0u;
  clip_to_dst = (opts != NULL) ? opts->clip_to_dst : false;
  if ((uint32_t)plan->dst_x >= (uint32_t)dst->width ||
      (uint32_t)plan->dst_y >= (uint32_t)dst->height)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_DIMENSION_EXCEEDED);
    }

  if (!clip_to_dst)
    {
      if ((uint32_t)plan->dst_x + (uint32_t)plan->parsed.info.width > (uint32_t)dst->width ||
          (uint32_t)plan->dst_y + (uint32_t)plan->parsed.info.height > (uint32_t)dst->height)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_DIMENSION_EXCEEDED);
        }
      plan->copy_w = plan->parsed.info.width;
      plan->copy_h = plan->parsed.info.height;
    }
  else
    {
      uint32_t aw = (uint32_t)dst->width - (uint32_t)plan->dst_x;
      uint32_t ah = (uint32_t)dst->height - (uint32_t)plan->dst_y;
      plan->copy_w = (plan->parsed.info.width < aw) ? plan->parsed.info.width : (uint16_t)aw;
      plan->copy_h = (plan->parsed.info.height < ah) ? plan->parsed.info.height : (uint16_t)ah;
    }

  needs_subrect = (plan->dst_x > 0u) || (plan->dst_y > 0u) ||
                  (clip_to_dst && (plan->parsed.info.width > dst->width ||
                                   plan->parsed.info.height > dst->height));
  if (needs_subrect && ((d->info.caps & OS_JPEG_CAP_SUBRECT_CLIP) == 0u))
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_DIMENSION_EXCEEDED);
    }

  if (d->hw->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      os_rect r = { plan->dst_x, plan->dst_y, plan->copy_w, plan->copy_h };
      uint32_t req = direct_rgb_req_align(d, dst->format, true);
      res = os_surface_resolve_bus_region(d->hw->dma_master_id, dst, r, req,
                                          true, OS_DOMAIN_JPEG, NULL,
                                          &plan->dst_pixel_bus_addr);
      if (res.code != OS_OK) { return res; }
    }

  plan->inject_dht = !plan->parsed.info.has_dht &&
                     ((d->info.caps & OS_JPEG_CAP_MJPEG_AUTO_DHT) != 0u);
  return OS_RESULT_OK;
}

static os_result validate_encode_plan(const os_jpeg_dev *d,
                                      const os_surface *src,
                                      const os_jpeg_encode_opts *opts,
                                      jpeg_encode_plan *plan)
{
  memset(plan, 0, sizeof(*plan));
  if ((d->info.caps & OS_JPEG_CAP_ENCODE) == 0u)
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_UNSUPPORTED_SOF);
    }
  if (!os_surface_desc_valid(src, NULL, NULL, NULL))
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }
  if (src->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      return jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
    }
  if ((d->info.supported_pixel_formats & OS_PIXEL_FMT_BIT(src->format)) == 0u)
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_FORMAT_UNSUPPORTED);
    }

  plan->chroma = (opts == NULL || opts->chroma == OS_JPEG_CHROMA_DEFAULT)
                   ? OS_JPEG_CHROMA_420 : opts->chroma;
  if ((unsigned)plan->chroma < (unsigned)OS_JPEG_CHROMA_420 ||
      (unsigned)plan->chroma > (unsigned)OS_JPEG_CHROMA_GRAY)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }
  if (!os_jpeg_chroma_supported_by_caps(plan->chroma, d->info.caps))
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_UNSUPPORTED_SOF);
    }

  plan->quality = (opts == NULL || opts->quality == 0u) ? 85u : opts->quality;
  if (plan->quality > 100u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_INVALID_QUALITY);
    }

  if (opts == NULL ||
      (opts->src_rect.x == 0u && opts->src_rect.y == 0u &&
       opts->src_rect.width == 0u && opts->src_rect.height == 0u))
    {
      plan->enc_w = src->width;
      plan->enc_h = src->height;
    }
  else
    {
      const os_rect *r = &opts->src_rect;
      if (r->width == 0u || r->height == 0u ||
          (uint32_t)r->x + (uint32_t)r->width > (uint32_t)src->width ||
          (uint32_t)r->y + (uint32_t)r->height > (uint32_t)src->height)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_DIMENSION_EXCEEDED);
        }
      plan->sx = r->x;
      plan->sy = r->y;
      plan->enc_w = r->width;
      plan->enc_h = r->height;
    }

  if (plan->enc_w > d->info.max_width || plan->enc_h > d->info.max_height)
    {
      return jpeg_err(OS_UNSUPPORTED, OS_JPEG_ERR_DIMENSION_EXCEEDED);
    }

  if (d->hw->mode == OS_JPEG_BACKEND_DIRECT_RGB)
    {
      os_rect r = { plan->sx, plan->sy, plan->enc_w, plan->enc_h };
      uint32_t req = direct_rgb_req_align(d, src->format, false);
      return os_surface_resolve_bus_region(d->hw->dma_master_id, src, r, req,
                                           false, OS_DOMAIN_JPEG, NULL,
                                           &plan->src_pixel_bus_addr);
    }
  return OS_RESULT_OK;
}

/* =========================================================================
 * Synchronous Decode & Encode Pipeline with Canonical abort_hw() Ownership
 * =========================================================================
 */

static os_result begin_active_job(os_jpeg_dev *d,
                                  const os_typed_msess_node *node,
                                  uint32_t start_abort_seq)
{
  jpeg_sync_priv *priv = dev_priv(d);
  irqstate_t flags = spin_lock_irqsave(&priv->gate.msess.lock);

  if (os_typed_msess_is_aborted_locked(node, start_abort_seq))
    {
      d->abort_count = os_typed_sat_add_u32(d->abort_count, 1u);
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      return jpeg_res(OS_CANCELLED);
    }
  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
      return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
    }

  d->job_active = true;
  set_cancel_flag(priv, false);
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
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

  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  d->job_active = false;
  /* Seal out new signal_abort() entries and drain all racing aborters
   * before calling abort_hw() and clearing cancel_flag.
   */
  os_typed_drain_wait_locked(&priv->abort_ref,
                             &priv->gate.msess.lock,
                             &flags);
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);

  if (job_res.code != OS_OK && hw_invoked)
    {
      if (d->hw->ops->abort_hw(d->hw).code != OS_OK)
        {
          latch_fault = true;
          job_res = jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_ABORT_TIMEOUT);
        }
    }

  flags = spin_lock_irqsave(&priv->gate.msess.lock);
  set_cancel_flag(priv, false);
  if (latch_fault) { d->faulted = true; }

  if (job_res.code == OS_OK)
    {
      if (is_decode) { d->decode_count++; } else { d->encode_count++; }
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
  spin_unlock_irqrestore(&priv->gate.msess.lock, flags);
  return job_res;
}

static bool jpeg_normalize_encoded_eoi(const uint8_t *dst,
                                       size_t dst_cap,
                                       size_t *io_len)
{
  size_t len = *io_len;

  if (len > dst_cap)
    {
      return false;
    }

  while (len >= 2u && (dst[len - 1u] == 0x00u || dst[len - 1u] == 0xFFu))
    {
      len--;
    }

  if (len < 2u || dst[len - 2u] != 0xFFu || dst[len - 1u] != 0xD9u)
    {
      return false;
    }

  *io_len = len;
  return true;
}

static noinline_function os_result jpeg_exec_decode_mcu(
  os_jpeg_dev *d,
  const uint8_t *src,
  size_t src_len,
  os_surface *dst,
  const jpeg_decode_plan *plan,
  os_deadline deadline,
  bool *out_mapped,
  bool *out_hw_invoked)
{
  uint8_t *dst_ptr = NULL;
  bool full = (plan->dst_x == 0u && plan->dst_y == 0u &&
               plan->copy_w == dst->width && plan->copy_h == dst->height);
  os_jpeg_mcu_decode_ctx decode_ctx;
  os_jpeg_decode_mcu_req req;
  os_result res;

  if (full && dst->_hw_dirty_y0 < dst->_hw_dirty_y1)
    {
      res = os_surface_map_cpu(dst, OS_SURFACE_MAP_WRITE_DISCARD, &dst_ptr);
    }
  else
    {
      os_rect rect = { plan->dst_x, plan->dst_y, plan->copy_w, plan->copy_h };
      res = os_surface_map_cpu_rect(dst, rect, &dst_ptr);
    }

  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, OS_DOMAIN_JPEG, res.flags, res.detail);
    }

  *out_mapped = true;
  if (!os_jpeg_mcu_decode_ctx_init(&decode_ctx, dst_ptr, dst->stride_bytes,
                                   dst->format, plan->parsed.info.chroma,
                                   plan->parsed.info.width,
                                   plan->parsed.info.height,
                                   plan->dst_x, plan->dst_y,
                                   plan->copy_w, plan->copy_h))
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (os_jpeg_backend_is_cancelled(d->hw))
    {
      return jpeg_res(OS_CANCELLED);
    }

  req.src = src;
  req.src_len = src_len;
  req.sos_offset = plan->parsed.sos_offset;
  req.chroma = plan->parsed.info.chroma;
  req.width = plan->parsed.info.width;
  req.height = plan->parsed.info.height;
  req.inject_dht = plan->inject_dht;

  *out_hw_invoked = true;
  res = d->hw->ops->decode_mcu(d->hw, &req, &decode_ctx.base, deadline);
  if (res.code == OS_OK && decode_ctx.mcus_decoded < decode_ctx.total_mcus)
    {
      res = jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_TRUNCATED);
    }
  return res;
}

static noinline_function os_result jpeg_exec_decode_rgb(
  os_jpeg_dev *d,
  const uint8_t *src,
  size_t src_len,
  os_surface *dst,
  const jpeg_decode_plan *plan,
  os_deadline deadline,
  bool *out_hw_invoked)
{
  os_jpeg_decode_rgb_req req;
  os_result res;

  res = os_surface_prepare_hw_write(dst, plan->dst_y,
                                    (uint16_t)(plan->dst_y + plan->copy_h),
                                    OS_DOMAIN_JPEG);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (os_jpeg_backend_is_cancelled(d->hw))
    {
      return jpeg_res(OS_CANCELLED);
    }

  req.src = src;
  req.src_len = src_len;
  req.sos_offset = plan->parsed.sos_offset;
  req.dst_bus_addr = plan->dst_pixel_bus_addr;
  req.dst_stride_bytes = dst->stride_bytes;
  req.dst_format = dst->format;
  req.chroma = plan->parsed.info.chroma;
  req.img_width = plan->parsed.info.width;
  req.img_height = plan->parsed.info.height;
  req.copy_width = plan->copy_w;
  req.copy_height = plan->copy_h;
  req.inject_dht = plan->inject_dht;

  *out_hw_invoked = true;
  return d->hw->ops->decode_rgb(d->hw, &req, deadline);
}

static noinline_function os_result jpeg_exec_encode_mcu(
  os_jpeg_dev *d,
  os_surface *src,
  uint8_t *dst,
  size_t dst_cap,
  const jpeg_encode_plan *plan,
  size_t *out_len,
  os_deadline deadline,
  bool *out_hw_invoked)
{
  const uint8_t *src_ptr;
  os_jpeg_mcu_encode_ctx encode_ctx;
  os_jpeg_encode_mcu_req req;
  os_result res;

  res = os_surface_sync_for_cpu_read(src, plan->sy,
                                     (uint16_t)(plan->sy + plan->enc_h),
                                     OS_DOMAIN_JPEG);
  if (res.code != OS_OK)
    {
      return res;
    }

  src_ptr = ((src->flags & OS_SURFACE_READ_ONLY) != 0u)
              ? src->_addr.ro : src->_addr.rw;
  if (!os_jpeg_mcu_encode_ctx_init(&encode_ctx, src_ptr, src->stride_bytes,
                                   src->format, plan->chroma, plan->sx,
                                   plan->sy, plan->enc_w, plan->enc_h))
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (os_jpeg_backend_is_cancelled(d->hw))
    {
      return jpeg_res(OS_CANCELLED);
    }

  req.dst = dst;
  req.dst_cap = dst_cap;
  req.chroma = plan->chroma;
  req.width = plan->enc_w;
  req.height = plan->enc_h;
  req.quality = plan->quality;

  *out_hw_invoked = true;
  return d->hw->ops->encode_mcu(d->hw, &req, &encode_ctx.base,
                                out_len, deadline);
}

static noinline_function os_result jpeg_exec_encode_rgb(
  os_jpeg_dev *d,
  os_surface *src,
  uint8_t *dst,
  size_t dst_cap,
  const jpeg_encode_plan *plan,
  size_t *out_len,
  os_deadline deadline,
  bool *out_hw_invoked)
{
  os_jpeg_encode_rgb_req req;
  os_result res;

  res = os_surface_prepare_hw_read(src, plan->sy,
                                   (uint16_t)(plan->sy + plan->enc_h),
                                   OS_DOMAIN_JPEG);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (os_jpeg_backend_is_cancelled(d->hw))
    {
      return jpeg_res(OS_CANCELLED);
    }

  req.src_bus_addr = plan->src_pixel_bus_addr;
  req.src_stride_bytes = src->stride_bytes;
  req.src_format = src->format;
  req.dst = dst;
  req.dst_cap = dst_cap;
  req.chroma = plan->chroma;
  req.width = plan->enc_w;
  req.height = plan->enc_h;
  req.quality = plan->quality;

  *out_hw_invoked = true;
  return d->hw->ops->encode_rgb(d->hw, &req, out_len, deadline);
}

os_result os_jpeg_decode(os_jpeg jpeg,
                         const uint8_t *src,
                         size_t src_len,
                         os_surface *dst,
                         const os_jpeg_decode_opts *opts,
                         os_deadline deadline)
{
  os_jpeg_dev *d = NULL;
  os_typed_msess_node *node = NULL;
  jpeg_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  jpeg_decode_plan plan;
  bool mapped = false;
  bool hw_invoked = false;
  os_result res;

  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  if (src == NULL || dst == NULL) { return jpeg_res(OS_INVALID_ARGUMENT); }

  res = acquire_session_op(jpeg, false, &d, &node, &start_abort_seq);
  if (res.code != OS_OK) { return res; }
  priv = dev_priv(d);

  /* Phase 1: Entry pre-validation (before FIFO queue wait) */
  res = validate_decode_plan(d, src, src_len, dst, opts, &plan);
  if (res.code != OS_OK) { goto out_release; }

  /* Phase 2: Acquire serialized hardware ownership + post-queue TOCTOU check */
  res = acquire_hw_owner(d, node, start_abort_seq, deadline);
  if (res.code != OS_OK) { goto out_release; }

  if (dst->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      res = jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
      goto out_hw;
    }

  res = begin_active_job(d, node, start_abort_seq);
  if (res.code != OS_OK) { goto out_hw; }

  /* Phase 3: Surface write-domain gate & backend execution */
  res = (d->hw->mode == OS_JPEG_BACKEND_MCU_YCBCR)
          ? jpeg_exec_decode_mcu(d, src, src_len, dst, &plan, deadline,
                                 &mapped, &hw_invoked)
          : jpeg_exec_decode_rgb(d, src, src_len, dst, &plan, deadline,
                                 &hw_invoked);

  /* Phase 4: Quiesce hardware BEFORE unmapping surface or releasing hw_owner */
  res = finish_active_job(d, true, (uint64_t)plan.copy_w * (uint64_t)plan.copy_h,
                          hw_invoked, res);
  if (mapped) { (void)os_surface_unmap_cpu(dst); }

out_hw:
  release_hw_owner(priv);
out_release:
  release_session_op(d, node);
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
  os_typed_msess_node *node = NULL;
  jpeg_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  jpeg_encode_plan plan;
  size_t produced_len = 0u;
  bool hw_invoked = false;
  os_result res;

  if (out_len != NULL) { *out_len = 0u; }
  if (os_typed_in_bad_thread_context()) { return jpeg_res(OS_INVALID_CONTEXT); }
  if (src == NULL || dst == NULL || out_len == NULL || dst_cap == 0u)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(jpeg, false, &d, &node, &start_abort_seq);
  if (res.code != OS_OK) { return res; }
  priv = dev_priv(d);

  /* Phase 1: Entry pre-validation (before FIFO queue wait) */
  res = validate_encode_plan(d, src, opts, &plan);
  if (res.code != OS_OK) { goto out_release; }

  /* Phase 2: Acquire serialized hardware ownership + post-queue TOCTOU check */
  res = acquire_hw_owner(d, node, start_abort_seq, deadline);
  if (res.code != OS_OK) { goto out_release; }

  if (src->_map_state == OS_SURFACE_MAP_STATE_RW)
    {
      res = jpeg_err(OS_BUSY, OS_JPEG_ERR_SURFACE_MAPPED);
      goto out_hw;
    }

  res = begin_active_job(d, node, start_abort_seq);
  if (res.code != OS_OK) { goto out_hw; }

  /* Phase 3: Surface read-domain sync & backend execution */
  res = (d->hw->mode == OS_JPEG_BACKEND_MCU_YCBCR)
          ? jpeg_exec_encode_mcu(d, src, dst, dst_cap, &plan, &produced_len,
                                 deadline, &hw_invoked)
          : jpeg_exec_encode_rgb(d, src, dst, dst_cap, &plan, &produced_len,
                                 deadline, &hw_invoked);

  if (res.code == OS_OK &&
      !jpeg_normalize_encoded_eoi(dst, dst_cap, &produced_len))
    {
      res = jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_HW_ERROR);
    }

  /* Phase 4: Quiesce hardware BEFORE releasing hw_owner */
  res = finish_active_job(d, false, (uint64_t)plan.enc_w * (uint64_t)plan.enc_h,
                          hw_invoked, res);
  if (res.code == OS_OK) { *out_len = produced_len; }

out_hw:
  release_hw_owner(priv);
out_release:
  release_session_op(d, node);
  return res;
}
