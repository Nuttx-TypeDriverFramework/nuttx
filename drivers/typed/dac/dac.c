#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/dac.h>
#include <nuttx/typed/backend/dac_storage.h>
#include <nuttx/typed/dac.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#define DAC_KNOWN_CAPS_MASK \
  (OS_DAC_CAP_READBACK | \
   OS_DAC_CAP_DUAL_SYNC | \
   OS_DAC_CAP_SELF_CALIBRATE | \
   OS_DAC_CAP_DMA_STREAM | \
   OS_DAC_CAP_DUAL_STREAM | \
   OS_DAC_CAP_UNDERRUN_DETECT)

/* Lock hierarchy (strictly monotone across all paths):
 *   priv->ctrl_lock (os_typed_pi_lock, thread context only)
 *     < g_dac_reg.lock (spinlock_t)
 *       < priv->sync.session.lock (spinlock_t)
 */

typedef struct dac_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_pi_lock       ctrl_lock;
  os_typed_listener_slot listener_slot;
} dac_sync_priv;

typedef struct dac_reg_ctx
{
  os_typed_cb_ctx               base;
  os_dac_backend               *hw;
  const os_dac_family_config_t *fcfg;
} dac_reg_ctx;

_Static_assert(sizeof(dac_sync_priv) <=
                 sizeof(((struct os_dac_dev *)0)->sync_storage),
               "os_dac_dev.sync_storage too small for dac_sync_priv");
_Static_assert(_Alignof(dac_sync_priv) <= _Alignof(uint64_t),
               "os_dac_dev.sync_storage alignment mismatch");

static os_typed_registry g_dac_reg = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Result, Container & State Helpers
 * =========================================================================
 */

static inline os_result dac_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_DAC, 0u, 0u);
}

static inline dac_sync_priv *dev_priv(os_dac_dev *st)
{
  return (dac_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline os_dac_dev *dev_from_sync(os_typed_dev_sync *sync)
{
  dac_sync_priv *priv = OS_CONTAINER_OF(sync, dac_sync_priv, sync);
  return (os_dac_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_dac_dev, sync_storage));
}

static void dac_clear_stream_state_locked(os_dac_dev *st)
{
  st->active_buf_cpu = 0u;
  st->active_count = 0u;
  st->active_elem_bytes = 0u;
  st->stream_circular = false;
  st->stream_dual = false;
  st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
}

static void dac_reset_session_state_locked(os_dac_dev *st, bool reset_cal)
{
  st->single_write_count = 0u;
  st->stream_half_count = 0u;
  st->stream_full_count = 0u;
  st->underrun_count = 0u;
  st->dma_error_count = 0u;
  st->calibration_count = 0u;
  st->listener = NULL;
  st->listener_mask = 0u;
  if (reset_cal)
    {
      st->calibrated_mask = 0u;
    }
  dac_clear_stream_state_locked(st);
}

static os_result acquire_op(os_dac handle,
                            bool allow_isr,
                            bool cancel_on_close,
                            os_dac_dev **out_dev,
                            uint32_t *out_abort_seq)
{
  os_typed_dev_sync *sync = NULL;
  os_result res;

  *out_dev = NULL;
  res = os_typed_reg_acquire_op(&g_dac_reg, handle.v, OS_DOMAIN_DAC,
                                allow_isr, cancel_on_close, out_abort_seq,
                                &sync);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_dev = dev_from_sync(sync);
  return OS_RESULT_OK;
}

static inline void release_op(os_dac_dev *st)
{
  os_typed_session_release_op(&dev_priv(st)->sync.session);
}

static os_typed_pi_lock *dac_get_ctrl_lock(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, dac_sync_priv, sync)->ctrl_lock;
}

static inline uint32_t dac_mv_to_raw(uint32_t millivolts,
                                     uint32_t full_scale_code,
                                     uint32_t vref_mv)
{
  return (uint32_t)(((uint64_t)millivolts * (uint64_t)full_scale_code +
                     (uint64_t)(vref_mv / 2u)) / (uint64_t)vref_mv);
}

static uint8_t dac_effective_dma_align(uint32_t caps)
{
  uint32_t align;

  if ((caps & OS_DAC_CAP_DMA_STREAM) == 0u)
    {
      return 0u;
    }

  align = os_typed_dma_align_bytes();
  return align > 255u ? 255u : (uint8_t)align;
}

static bool dac_config_valid(const os_dac_family_config_t *fcfg,
                             const os_dac_backend_ops *ops)
{
  uint64_t max_code;
  uint8_t ch_mask;
  uint8_t i;
  bool has_buffered = false;

  if ((fcfg->caps & ~DAC_KNOWN_CAPS_MASK) != 0u)
    {
      return false;
    }

  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 24u ||
      fcfg->channel_count == 0u || fcfg->channel_count > OS_DAC_MAX_CHANNELS ||
      fcfg->vref_mv == 0u)
    {
      return false;
    }

  max_code = (UINT64_C(1) << fcfg->resolution_bits) - 1u;
  if (fcfg->full_scale_code == 0u || (uint64_t)fcfg->full_scale_code > max_code)
    {
      return false;
    }

  ch_mask = (uint8_t)((1u << fcfg->channel_count) - 1u);
  if ((fcfg->stream_channel_mask & (uint8_t)~ch_mask) != 0u)
    {
      return false;
    }

  for (i = 0u; i < fcfg->channel_count; i++)
    {
      uint8_t mode = os_dac_unpack_output_mode(fcfg->output_modes_packed, i);
      if (mode > (uint8_t)OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD)
        {
          return false;
        }
      if (mode == (uint8_t)OS_DAC_OUTPUT_BUFFERED)
        {
          has_buffered = true;
        }
    }

  for (i = fcfg->channel_count; i < OS_DAC_MAX_CHANNELS; i++)
    {
      if (os_dac_unpack_output_mode(fcfg->output_modes_packed, i) != 0u)
        {
          return false;
        }
    }

  if ((fcfg->caps & OS_DAC_CAP_DUAL_SYNC) != 0u &&
      (fcfg->channel_count < 2u || ops->write_dual_raw == NULL))
    {
      return false;
    }

  if ((fcfg->caps & OS_DAC_CAP_READBACK) != 0u && ops->read_output_raw == NULL)
    {
      return false;
    }

  if ((fcfg->caps & OS_DAC_CAP_SELF_CALIBRATE) != 0u &&
      (ops->calibrate_channel == NULL || !has_buffered))
    {
      return false;
    }

  if ((fcfg->caps & OS_DAC_CAP_DMA_STREAM) != 0u)
    {
      if (ops->stream_start == NULL ||
          ops->stream_stop == NULL ||
          fcfg->resolution_bits > 16u ||
          fcfg->stream_sample_hz == 0u ||
          fcfg->max_stream_samples == 0u ||
          fcfg->max_stream_samples > (UINT32_MAX / (uint32_t)sizeof(uint32_t)) ||
          fcfg->dma_master_id == 0u ||
          fcfg->dma_master_id >= OS_DMA_MAX_MASTERS ||
          (fcfg->stream_channel_mask == 0u &&
           (fcfg->caps & OS_DAC_CAP_DUAL_STREAM) == 0u))
        {
          return false;
        }
    }
  else if (fcfg->stream_channel_mask != 0u ||
           (fcfg->caps & OS_DAC_CAP_DUAL_STREAM) != 0u)
    {
      return false;
    }

  if ((fcfg->caps & OS_DAC_CAP_DUAL_STREAM) != 0u && fcfg->channel_count < 2u)
    {
      return false;
    }

  return true;
}

/* =========================================================================
 * Backend Registration, ISR Event Notification & Family Reset
 * =========================================================================
 */

static os_result dac_reg_init_inplace(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *ctx)
{
  dac_sync_priv *priv = OS_CONTAINER_OF(sync, dac_sync_priv, sync);

  (void)ctx;
  OS_TRY(os_typed_pi_lock_init(&priv->ctrl_lock));
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->ctrl_lock);
      return dac_res(OS_NO_MEMORY);
    }

  return OS_RESULT_OK;
}

static void dac_reg_destroy_inplace(os_typed_dev_sync *sync,
                                    os_typed_cb_ctx *ctx)
{
  dac_sync_priv *priv = OS_CONTAINER_OF(sync, dac_sync_priv, sync);

  (void)ctx;
  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_pi_lock_destroy(&priv->ctrl_lock);
}

static bool dac_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                   const os_typed_cb_ctx *ctx)
{
  const dac_sync_priv *priv = OS_CONTAINER_OF(sync, const dac_sync_priv, sync);

  (void)ctx;
  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot);
}

static os_result dac_reg_apply_locked(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *base,
                                      bool is_rereg)
{
  os_dac_dev *st = dev_from_sync(sync);
  dac_reg_ctx *ctx = OS_CONTAINER_OF(base, dac_reg_ctx, base);
  os_dac_dev *cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != st)
    {
      return dac_res(OS_BUSY);
    }

  if (is_rereg)
    {
      os_dac_backend *old_hw = st->hw;
      if (old_hw != NULL && old_hw != ctx->hw)
        {
          __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(st, 0, offsetof(struct os_dac_dev, sync_storage));
    }

  st->hw = ctx->hw;
  st->config = *ctx->fcfg;
  dac_reset_session_state_locked(st, true);
  __atomic_store_n(&ctx->hw->owner, st, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_dac_reg_ops =
{
  .init_inplace    = dac_reg_init_inplace,
  .destroy_inplace = dac_reg_destroy_inplace,
  .is_busy_locked  = dac_reg_is_busy_locked,
  .apply_locked    = dac_reg_apply_locked
};

os_result os_dac_register_device(const os_device_desc *dev,
                                 os_dac_backend *hw)
{
  const os_dac_family_config_t *fcfg;
  const os_dac_backend_ops *ops;
  os_dac_dev *st;
  dac_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_DAC, OS_DOMAIN_DAC));

  ops = hw->ops;
  if (ops->open == NULL || ops->close == NULL || ops->write_raw == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_dac_family_config_t *)(uintptr_t)dev->family_config;
  if (!dac_config_valid(fcfg, ops))
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  st = (os_dac_dev *)(uintptr_t)dev->runtime;
  ctx.base._tag = 0u;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_dac_reg, &dev_priv(st)->sync,
                                         OS_DOMAIN_DAC, &g_dac_reg_ops,
                                         &ctx.base);
}

void os_dac_backend_notify_stream_event(os_dac_dev *dev, uint32_t events)
{
  dac_sync_priv *priv;
  os_dac_listener *cb = NULL;
  void (*fn)(os_dac_listener *self, uint32_t events) = NULL;
  uint32_t masked;
  irqstate_t flags;

  if (dev == NULL)
    {
      return;
    }

  priv = dev_priv(dev);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return;
    }

  events &= OS_DAC_EV_ALL;
  if (events == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      dev->stream_state == (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  if ((events & OS_DAC_EV_HALF_COMPLETE) != 0u)
    {
      dev->stream_half_count++;
    }

  if ((events & OS_DAC_EV_COMPLETE) != 0u)
    {
      dev->stream_full_count++;
    }

  if ((events & OS_DAC_EV_UNDERRUN) != 0u)
    {
      dev->underrun_count = os_typed_sat_add_u32(dev->underrun_count, 1u);
    }

  if ((events & OS_DAC_EV_DMA_ERROR) != 0u)
    {
      dev->dma_error_count = os_typed_sat_add_u32(dev->dma_error_count, 1u);
    }

  if (dev->stream_state == (uint8_t)OS_DAC_STREAM_RUNNING &&
      ((events & (OS_DAC_EV_UNDERRUN | OS_DAC_EV_DMA_ERROR)) != 0u ||
       (!dev->stream_circular && (events & OS_DAC_EV_COMPLETE) != 0u)))
    {
      dev->stream_state = (uint8_t)OS_DAC_STREAM_HALTED;
    }

  masked = events & dev->listener_mask;
  if (os_typed_session_accepts_user_io_locked(&priv->sync.session) &&
      dev->listener != NULL &&
      dev->listener->on_event != NULL &&
      masked != 0u &&
      os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                 &priv->listener_slot))
    {
      OS_TYPED_LISTENER_SNAPSHOT(cb, fn, dev->listener, on_event);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (cb != NULL)
    {
      if (fn != NULL)
        {
          fn(cb, masked);
        }
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

typedef struct dac_listener_ctx
{
  os_typed_cb_ctx  base;
  os_dac_listener *listener;
  uint32_t         event_mask;
} dac_listener_ctx;

static os_typed_listener_slot *dac_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, dac_sync_priv, sync)->listener_slot;
}

static os_result dac_check_listener_locked(os_typed_dev_sync *sync,
                                           const os_typed_cb_ctx *base,
                                           bool detach_only)
{
  const os_dac_dev *st = dev_from_sync(sync);
  (void)base;

  return (!detach_only && (st->config.caps & OS_DAC_CAP_DMA_STREAM) == 0u)
           ? dac_res(OS_UNSUPPORTED)
           : OS_RESULT_OK;
}

static void dac_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_dac_dev *st = dev_from_sync(sync);

  st->listener = NULL;
  st->listener_mask = 0u;
}

static void dac_install_listener_locked(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *base)
{
  os_dac_dev *st = dev_from_sync(sync);
  dac_listener_ctx *ctx = OS_CONTAINER_OF(base, dac_listener_ctx, base);

  st->listener = ctx->listener;
  st->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_dac_listener_ops =
{
  .get_slot             = dac_get_listener_slot,
  .check_locked         = dac_check_listener_locked,
  .detach_locked        = dac_detach_listener_locked,
  .install_locked       = dac_install_listener_locked,
  .post_change_unlocked = NULL
};

static os_typed_waiter *dac_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_dac_dev *st = dev_from_sync(sync);

  st->listener = NULL;
  st->listener_mask = 0u;
  return NULL;
}

static void dac_reset_pass1_drain(os_typed_dev_sync *sync)
{
  dac_sync_priv *priv = OS_CONTAINER_OF(sync, dac_sync_priv, sync);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void dac_reset_pass2(os_typed_dev_sync *sync)
{
  os_dac_dev *st = dev_from_sync(sync);
  dac_sync_priv *priv = dev_priv(st);
  os_dac_backend *hw;
  bool was_open;
  bool was_streaming;
  bool was_quarantined;
  bool teardown_ok = true;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&priv->sync.session);
  os_typed_pi_lock_acquire_force(&priv->ctrl_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_open = os_typed_session_state_locked(&priv->sync.session) !=
             OS_TYPED_SESS_CLOSED;
  was_streaming = (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE);
  was_quarantined = os_typed_sync_is_quarantined(sync);
  dac_clear_stream_state_locked(st);
  hw = st->hw;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (hw != NULL && hw->ops != NULL)
    {
      if (was_streaming && hw->ops->stream_stop != NULL)
        {
          if (os_typed_norm_res(
                hw->ops->stream_stop(hw, OS_DEADLINE_IMMEDIATE),
                OS_DOMAIN_DAC).code != OS_OK)
            {
              teardown_ok = false;
            }
        }

      if ((was_open || was_quarantined) && teardown_ok &&
          hw->ops->close != NULL)
        {
          if (os_typed_norm_res(hw->ops->close(hw, OS_DEADLINE_IMMEDIATE),
                                OS_DOMAIN_DAC).code != OS_OK)
            {
              teardown_ok = false;
            }
        }

      if (teardown_ok && hw->ops->shutdown != NULL)
        {
          if (os_typed_norm_res(hw->ops->shutdown(hw),
                                OS_DOMAIN_DAC).code != OS_OK)
            {
              teardown_ok = false;
            }
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  os_typed_pi_lock_release(&priv->ctrl_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (hw != NULL && teardown_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_reg_reset_pass2_destroy_listener(&priv->sync, &priv->listener_slot);
  os_typed_pi_lock_destroy(&priv->ctrl_lock);
  os_typed_session_destroy(&priv->sync.session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(st, 0, offsetof(struct os_dac_dev, sync_storage));
}

void os_dac_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_dac_reg,
                              dac_reset_pass1_locked,
                              dac_reset_pass1_drain,
                              dac_reset_pass2,
                              NULL);
}

/* =========================================================================
 * Exclusive Session Lifecycle & Inspection API
 * =========================================================================
 */

os_result os_dac_open_device(const struct os_device_desc *dev, os_dac *out)
{
  os_dac_dev *st;
  dac_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  uint8_t cal_mask = 0u;
  uint8_t ch_mask;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_DAC_INVALID;
    }

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_DAC, OS_DOMAIN_DAC,
                                      out != NULL ? &handle_u32 : NULL));

  st = (os_dac_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);

  res = os_typed_reg_begin_open(&g_dac_reg, &priv->sync, OS_DOMAIN_DAC,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? dac_res(OS_UNAVAILABLE) : res;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      goto fail_abort;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }
  dac_reset_session_state_locked(st, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(st->hw->ops->open(st->hw, &cal_mask), OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      goto fail_unlock;
    }

  ch_mask = (uint8_t)((1u << st->config.channel_count) - 1u);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->calibrated_mask = (uint8_t)(cal_mask & ch_mask);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Release ctrl_lock BEFORE leaving OPENING so Pass 2 wait_quiesce_force
   * guarantees ctrl_lock has no holder once commit_open publishes OPEN.
   */
  os_typed_pi_lock_release(&priv->ctrl_lock);

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      os_typed_pi_lock_acquire_force(&priv->ctrl_lock);
      if (os_typed_norm_res(st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE),
                            OS_DOMAIN_DAC).code != OS_OK)
        {
          os_typed_sync_set_quarantined(&priv->sync, true);
        }
      os_typed_pi_lock_release(&priv->ctrl_lock);
      res = dac_res(OS_UNAVAILABLE);
      goto fail_abort;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_unlock:
  os_typed_pi_lock_release(&priv->ctrl_lock);

fail_abort:
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_dac_open(const os_dac_alias *alias, os_dac *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_DAC_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_DAC, OS_DOMAIN_DAC, &dev));
  return os_dac_open_device(dev, out);
}

os_result os_dac_open_path(const char *path, os_dac *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_DAC_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_DAC, OS_DOMAIN_DAC,
                                       &dev));
  return os_dac_open_device(dev, out);
}

os_result os_dac_close(os_dac dac, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_dac_dev *st;
  dac_sync_priv *priv;
  os_result res;
  bool was_streaming;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_dac_reg, dac.v, OS_DOMAIN_DAC,
                                  NULL, &sync));
  st = dev_from_sync(sync);
  priv = dev_priv(st);

  res = os_typed_session_wait_quiesce(&priv->sync.session, deadline,
                                      OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Quiesced with _state == CLOSING: family_reset waits until finish_close. */
  os_typed_pi_lock_acquire_force(&priv->ctrl_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_streaming = (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (was_streaming && st->hw->ops->stream_stop != NULL)
    {
      res = os_typed_norm_res(st->hw->ops->stream_stop(st->hw, deadline),
                              OS_DOMAIN_DAC);
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->ctrl_lock);
          os_typed_session_cancel_close(&priv->sync.session);
          return res;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      dac_clear_stream_state_locked(st);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  res = os_typed_norm_res(st->hw->ops->close(st->hw, deadline), OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_cancel_close(&priv->sync.session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  dac_clear_stream_state_locked(st);
  st->listener = NULL;
  st->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_finish_close(&priv->sync.session);
  return OS_RESULT_OK;
}

os_result os_dac_abort(os_dac dac)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  irqstate_t flags;

  OS_TRY(acquire_op(dac, true, false, &st, NULL));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_op(st);
  return OS_RESULT_OK;
}

os_result os_dac_get_info(os_dac dac, os_dac_info *out)
{
  os_dac_dev *st = NULL;
  uint8_t i;

  if (out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_op(dac, true, false, &st, NULL));

  out->caps = st->config.caps;
  out->full_scale_code = st->config.full_scale_code;
  out->vref_mv = st->config.vref_mv;
  out->stream_sample_hz = st->config.stream_sample_hz;
  out->max_stream_samples = st->config.max_stream_samples;
  out->resolution_bits = st->config.resolution_bits;
  out->channel_count = st->config.channel_count;
  out->stream_channel_mask = st->config.stream_channel_mask;
  out->dma_align_bytes = dac_effective_dma_align(st->config.caps);
  for (i = 0u; i < OS_DAC_MAX_CHANNELS; i++)
    {
      out->output_modes[i] =
        os_dac_unpack_output_mode(st->config.output_modes_packed, i);
    }

  release_op(st);
  return OS_RESULT_OK;
}

os_result os_dac_get_state(os_dac dac, os_dac_state *out)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_op(dac, true, false, &st, NULL));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->single_write_count = st->single_write_count;
  out->stream_half_count = st->stream_half_count;
  out->stream_full_count = st->stream_full_count;
  out->underrun_count = st->underrun_count;
  out->dma_error_count = st->dma_error_count;
  out->calibration_count = st->calibration_count;
  out->calibrated_mask = st->calibrated_mask;
  out->stream_state = st->stream_state;
  out->stream_circular = st->stream_circular;
  out->stream_dual = st->stream_dual;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_op(st);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Single-Shot, Dual-Sync, Readback & Calibration API (Thread-Only)
 * =========================================================================
 */

static inline os_result dac_check_session_locked(const dac_sync_priv *priv)
{
  if (os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      return OS_RESULT_OK;
    }

  return dac_res(os_typed_session_is_resetting_locked(&priv->sync.session)
                   ? OS_UNAVAILABLE
                   : OS_CANCELLED);
}

static os_result dac_write_hw(os_dac_dev *st,
                              bool dual,
                              uint8_t channel,
                              uint32_t v0,
                              uint32_t v1)
{
  dac_sync_priv *priv = dev_priv(st);
  irqstate_t flags;
  os_result res;

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DAC));

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = dac_check_session_locked(priv);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      goto out_unlock;
    }
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_BUSY);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = dual ? st->hw->ops->write_dual_raw(st->hw, v0, v1)
             : st->hw->ops->write_raw(st->hw, channel, v0);
  res = os_typed_norm_res(res, OS_DOMAIN_DAC);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      st->single_write_count++;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

out_unlock:
  os_typed_pi_lock_release(&priv->ctrl_lock);
  return res;
}

static os_result dac_write_common(os_dac dac,
                                  bool dual,
                                  bool is_mv,
                                  uint8_t channel,
                                  uint32_t v0,
                                  uint32_t v1)
{
  os_dac_dev *st = NULL;
  uint32_t limit;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, false, &st, NULL));
  limit = is_mv ? st->config.vref_mv : st->config.full_scale_code;

  if (dual)
    {
      if ((st->config.caps & OS_DAC_CAP_DUAL_SYNC) == 0u)
        {
          res = dac_res(OS_UNSUPPORTED);
          goto out_release;
        }
      if (v0 > limit || v1 > limit)
        {
          res = dac_res(OS_INVALID_ARGUMENT);
          goto out_release;
        }
      if (is_mv)
        {
          v0 = dac_mv_to_raw(v0, st->config.full_scale_code,
                             st->config.vref_mv);
          v1 = dac_mv_to_raw(v1, st->config.full_scale_code,
                             st->config.vref_mv);
        }
    }
  else
    {
      if (channel >= st->config.channel_count || v0 > limit)
        {
          res = dac_res(OS_INVALID_ARGUMENT);
          goto out_release;
        }
      if (is_mv)
        {
          v0 = dac_mv_to_raw(v0, st->config.full_scale_code,
                             st->config.vref_mv);
        }
    }

  res = dac_write_hw(st, dual, channel, v0, v1);

out_release:
  release_op(st);
  return res;
}

os_result os_dac_write_raw(os_dac dac, uint8_t channel, uint32_t raw_code)
{
  return dac_write_common(dac, false, false, channel, raw_code, 0u);
}

os_result os_dac_write_mv(os_dac dac, uint8_t channel, uint32_t millivolts)
{
  return dac_write_common(dac, false, true, channel, millivolts, 0u);
}

os_result os_dac_write_dual_raw(os_dac dac, uint32_t raw0, uint32_t raw1)
{
  return dac_write_common(dac, true, false, 0u, raw0, raw1);
}

os_result os_dac_write_dual_mv(os_dac dac, uint32_t mv0, uint32_t mv1)
{
  return dac_write_common(dac, true, true, 0u, mv0, mv1);
}

os_result os_dac_read_output_raw(os_dac dac, uint8_t channel, uint32_t *out_raw)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  uint32_t val = 0u;
  os_result res;

  if (out_raw != NULL)
    {
      *out_raw = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out_raw == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, false, false, &st, NULL));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_READBACK) == 0u)
    {
      res = dac_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if (channel >= st->config.channel_count)
    {
      res = dac_res(OS_INVALID_ARGUMENT);
      goto out_release;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  {
    irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
    res = dac_check_session_locked(priv);
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  }
  if (res.code == OS_OK)
    {
      res = os_typed_norm_res(
        st->hw->ops->read_output_raw(st->hw, channel, &val),
        OS_DOMAIN_DAC);
    }
  os_typed_pi_lock_release(&priv->ctrl_lock);

  if (res.code == OS_OK)
    {
      *out_raw = val;
    }

out_release:
  release_op(st);
  return res;
}

static bool dac_check_aborted(dac_sync_priv *priv, uint32_t start_abort_seq)
{
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
  bool aborted =
    os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return aborted;
}

os_result os_dac_calibrate(os_dac dac, os_deadline deadline)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint8_t ch;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, false, &st, &start_abort_seq));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_SELF_CALIBRATE) == 0u)
    {
      res = dac_res(OS_UNSUPPORTED);
      goto out_release;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock, deadline, OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      if (dac_check_aborted(priv, start_abort_seq))
        {
          res = dac_res(OS_CANCELLED);
        }
      goto out_release;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_CANCELLED);
      goto out_unlock;
    }
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_BUSY);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  for (ch = 0u; ch < st->config.channel_count; ch++)
    {
      if (os_dac_unpack_output_mode(st->config.output_modes_packed, ch) !=
          (uint8_t)OS_DAC_OUTPUT_BUFFERED)
        {
          continue;
        }

      if (dac_check_aborted(priv, start_abort_seq))
        {
          res = dac_res(OS_CANCELLED);
          goto out_unlock;
        }

      res = os_typed_norm_res(
        st->hw->ops->calibrate_channel(st->hw, ch, deadline),
        OS_DOMAIN_DAC);
      if (res.code != OS_OK)
        {
          if (dac_check_aborted(priv, start_abort_seq))
            {
              res = dac_res(OS_CANCELLED);
            }
          goto out_unlock;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      st->calibrated_mask |= (uint8_t)(1u << ch);
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          res = dac_res(OS_CANCELLED);
          goto out_unlock;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->calibration_count = os_typed_sat_add_u32(st->calibration_count, 1u);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  res = OS_RESULT_OK;

out_unlock:
  os_typed_pi_lock_release(&priv->ctrl_lock);

out_release:
  release_op(st);
  return res;
}

/* =========================================================================
 * Hardware-Triggered DMA Waveform Streaming API (Thread-Only)
 * =========================================================================
 */

os_result os_dac_stream_set_listener(os_dac dac,
                                     os_dac_listener *listener,
                                     uint32_t event_mask)
{
  dac_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_dac_reg, dac.v, OS_DOMAIN_DAC,
                                   event_mask, (uint32_t)OS_DAC_EV_ALL,
                                   listener != NULL, &g_dac_listener_ops,
                                   &ctx.base);
}

static os_result dac_stream_start_common(os_dac dac,
                                         uint8_t channel,
                                         bool dual,
                                         uintptr_t buf_cpu,
                                         uint32_t count,
                                         uint8_t elem_bytes,
                                         os_dac_stream_mode mode)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, false, &st, NULL));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_DMA_STREAM) == 0u)
    {
      res = dac_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if (dual)
    {
      if ((st->config.caps & OS_DAC_CAP_DUAL_STREAM) == 0u)
        {
          res = dac_res(OS_UNSUPPORTED);
          goto out_release;
        }
    }
  else
    {
      if (channel >= st->config.channel_count)
        {
          res = dac_res(OS_INVALID_ARGUMENT);
          goto out_release;
        }
      if ((st->config.stream_channel_mask & (uint8_t)(1u << channel)) == 0u)
        {
          res = dac_res(OS_UNSUPPORTED);
          goto out_release;
        }
    }

  if (buf_cpu == 0u ||
      count == 0u ||
      count > st->config.max_stream_samples ||
      (mode != OS_DAC_STREAM_ONESHOT && mode != OS_DAC_STREAM_CIRCULAR) ||
      (mode == OS_DAC_STREAM_CIRCULAR && (count < 2u || (count % 2u) != 0u)))
    {
      res = dac_res(OS_INVALID_ARGUMENT);
      goto out_release;
    }

  if ((buf_cpu % (uintptr_t)elem_bytes) != 0u)
    {
      res = dac_res(OS_ALIGNMENT_ERROR);
      goto out_release;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = dac_check_session_locked(priv);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      goto out_unlock;
    }
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_BUSY);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

#ifdef CONFIG_OS_DMA
  {
    uintptr_t bus_addr = 0u;
    size_t total_bytes = (size_t)count * (size_t)elem_bytes;

    res = os_typed_norm_res(
      os_dma_resolve_range(st->config.dma_master_id, buf_cpu, total_bytes,
                           OS_MEMORY_ACCESS_READ, &bus_addr),
      OS_DOMAIN_DAC);
    if (res.code != OS_OK)
      {
        goto out_unlock;
      }

    if ((bus_addr % (uintptr_t)elem_bytes) != 0u)
      {
        res = dac_res(OS_ALIGNMENT_ERROR);
        goto out_unlock;
      }

    res = os_typed_norm_res(
      os_dma_sync_range(buf_cpu, total_bytes, OS_DMA_SYNC_CLEAN),
      OS_DOMAIN_DAC);
    if (res.code != OS_OK)
      {
        goto out_unlock;
      }

    /* Publish RUNNING state before arming HW so earliest HT/TC ISR observes it */
    flags = spin_lock_irqsave(&priv->sync.session.lock);
    res = dac_check_session_locked(priv);
    if (res.code != OS_OK)
      {
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        goto out_unlock;
      }
    st->active_buf_cpu = buf_cpu;
    st->active_count = count;
    st->active_elem_bytes = elem_bytes;
    st->stream_circular = (mode == OS_DAC_STREAM_CIRCULAR);
    st->stream_dual = dual;
    st->stream_state = (uint8_t)OS_DAC_STREAM_RUNNING;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);

    res = os_typed_norm_res(
      st->hw->ops->stream_start(st->hw, dual ? 0u : channel, dual,
                                bus_addr, count, mode),
      OS_DOMAIN_DAC);
    if (res.code != OS_OK)
      {
        flags = spin_lock_irqsave(&priv->sync.session.lock);
        dac_clear_stream_state_locked(st);
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      }
  }
#else
  res = dac_res(OS_UNSUPPORTED);
#endif

out_unlock:
  os_typed_pi_lock_release(&priv->ctrl_lock);

out_release:
  release_op(st);
  return res;
}

os_result os_dac_stream_start_u16(os_dac dac,
                                  uint8_t channel,
                                  const uint16_t *samples,
                                  uint32_t sample_count,
                                  os_dac_stream_mode mode)
{
  return dac_stream_start_common(dac, channel, false, (uintptr_t)samples,
                                 sample_count, (uint8_t)sizeof(uint16_t), mode);
}

os_result os_dac_stream_start_dual(os_dac dac,
                                   const uint32_t *packed_samples,
                                   uint32_t frame_count,
                                   os_dac_stream_mode mode)
{
  return dac_stream_start_common(dac, 0u, true, (uintptr_t)packed_samples,
                                 frame_count, (uint8_t)sizeof(uint32_t), mode);
}

os_result os_dac_stream_commit_region(os_dac dac,
                                      uint32_t sample_offset,
                                      uint32_t sample_count)
{
  os_typed_dev_sync *sync = NULL;
  os_dac_dev *st;
  dac_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  /* Hold ctrl_lock across os_dma_sync_range() so stream_stop() + free cannot
   * race with D-Cache Clean.
   */
  OS_TRY(os_typed_reg_enter_ctrl_op(&g_dac_reg, dac.v, OS_DOMAIN_DAC,
                                    dac_get_ctrl_lock, OS_DEADLINE_INFINITE,
                                    NULL, &sync));
  st = dev_from_sync(sync);
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_RUNNING)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_BUSY);
      goto out_unlock;
    }

  if (sample_count == 0u ||
      sample_offset > st->active_count ||
      sample_count > st->active_count - sample_offset)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = dac_res(OS_INVALID_ARGUMENT);
      goto out_unlock;
    }

#ifdef CONFIG_OS_DMA
  {
    uintptr_t base = st->active_buf_cpu +
                     (uintptr_t)sample_offset * (uintptr_t)st->active_elem_bytes;
    size_t bytes = (size_t)sample_count * (size_t)st->active_elem_bytes;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);

    res = os_typed_norm_res(os_dma_sync_range(base, bytes, OS_DMA_SYNC_CLEAN),
                            OS_DOMAIN_DAC);
  }
#else
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  res = dac_res(OS_UNSUPPORTED);
#endif

out_unlock:
  os_typed_pi_lock_release(&priv->ctrl_lock);
  release_op(st);
  return res;
}

os_result os_dac_stream_stop(os_dac dac, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_dac_dev *st;
  dac_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_dac_reg, dac.v, OS_DOMAIN_DAC,
                                    dac_get_ctrl_lock, deadline, NULL, &sync));
  st = dev_from_sync(sync);
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (st->stream_state == (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = OS_RESULT_OK;
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = (st->hw->ops->stream_stop != NULL)
          ? os_typed_norm_res(st->hw->ops->stream_stop(st->hw, deadline),
                              OS_DOMAIN_DAC)
          : dac_res(OS_UNSUPPORTED);

  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      dac_clear_stream_state_locked(st);
      os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                          &priv->sync.session.lock,
                                          &flags);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

out_unlock:
  os_typed_pi_lock_release(&priv->ctrl_lock);
  release_op(st);
  return res;
}

/* =========================================================================
 * Typed DMA-Reachable Cache-Line-Aligned Buffer Allocation Helpers
 * =========================================================================
 */

static os_result dac_stream_alloc_common(os_dac dac,
                                         uint32_t count,
                                         uint8_t elem_bytes,
                                         bool dual,
                                         uint8_t **out_ptr)
{
  os_dac_dev *st = NULL;
  os_result res;

  if (out_ptr != NULL)
    {
      *out_ptr = NULL;
    }

  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out_ptr == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, false, false, &st, NULL));

  if ((st->config.caps & OS_DAC_CAP_DMA_STREAM) == 0u ||
      (dual && (st->config.caps & OS_DAC_CAP_DUAL_STREAM) == 0u))
    {
      res = dac_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if (count == 0u || count > st->config.max_stream_samples)
    {
      res = dac_res(OS_INVALID_ARGUMENT);
      goto out_release;
    }

#ifdef CONFIG_OS_DMA
  {
    uint64_t bytes64 = (uint64_t)count * (uint64_t)elem_bytes;
    uint64_t line = (uint64_t)os_dma_cache_line_bytes();
    uint64_t align = (line > (uint64_t)elem_bytes) ? line : (uint64_t)elem_bytes;
    uint64_t aligned64;
    uint8_t *cpu_ptr = NULL;
    uintptr_t dma_addr = 0u;

    if (bytes64 > UINT64_MAX - (align - 1u))
      {
        res = dac_res(OS_INVALID_ARGUMENT);
        goto out_release;
      }

    aligned64 = ((bytes64 + align - 1u) / align) * align;
    if (aligned64 == 0u ||
        aligned64 > (uint64_t)SIZE_MAX ||
        align > (uint64_t)SIZE_MAX)
      {
        res = dac_res(OS_INVALID_ARGUMENT);
        goto out_release;
      }

    res = os_typed_norm_res(
      os_dma_alloc(st->config.dma_master_id, OS_DMA_ALLOC_FAST,
                   (size_t)aligned64, (size_t)align, &cpu_ptr, &dma_addr),
      OS_DOMAIN_DAC);
    if (res.code == OS_OK)
      {
        *out_ptr = cpu_ptr;
      }
  }
#else
  (void)elem_bytes;
  res = dac_res(OS_UNSUPPORTED);
#endif

out_release:
  release_op(st);
  return res;
}

os_result os_dac_stream_alloc_u16(os_dac dac,
                                  uint32_t sample_count,
                                  uint16_t **out_buf)
{
  uint8_t *raw = NULL;
  os_result res;

  if (out_buf != NULL)
    {
      *out_buf = NULL;
    }

  res = dac_stream_alloc_common(dac, sample_count, (uint8_t)sizeof(uint16_t),
                                false, out_buf != NULL ? &raw : NULL);
  if (res.code == OS_OK)
    {
      *out_buf = (uint16_t *)(uintptr_t)raw;
    }

  return res;
}

os_result os_dac_stream_alloc_dual(os_dac dac,
                                   uint32_t frame_count,
                                   uint32_t **out_buf)
{
  uint8_t *raw = NULL;
  os_result res;

  if (out_buf != NULL)
    {
      *out_buf = NULL;
    }

  res = dac_stream_alloc_common(dac, frame_count, (uint8_t)sizeof(uint32_t),
                                true, out_buf != NULL ? &raw : NULL);
  if (res.code == OS_OK)
    {
      *out_buf = (uint32_t *)(uintptr_t)raw;
    }

  return res;
}

static os_result dac_stream_free_common(uint8_t *buf)
{
  if (os_typed_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (buf == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

#ifdef CONFIG_OS_DMA
  return os_typed_norm_res(os_dma_free(buf), OS_DOMAIN_DAC);
#else
  return dac_res(OS_UNSUPPORTED);
#endif
}

os_result os_dac_stream_free_u16(uint16_t *buf)
{
  return dac_stream_free_common((uint8_t *)buf);
}

os_result os_dac_stream_free_dual(uint32_t *buf)
{
  return dac_stream_free_common((uint8_t *)buf);
}
