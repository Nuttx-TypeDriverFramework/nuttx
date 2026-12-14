#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#ifndef CONFIG_OS_DMA
#  error "CONFIG_OS_ADC_STREAM requires CONFIG_OS_DMA"
#endif

#include <nuttx/typed/adc_stream.h>
#include <nuttx/typed/backend/adc_stream.h>
#include <nuttx/typed/backend/adc_stream_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <string.h>

/* Lock hierarchy (strictly monotone across all paths):
 *   g_adc_stream_reg.lock (spinlock_t)
 *     < priv->sync.session.lock (spinlock_t)
 */

typedef struct adc_stream_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_wait_queue    rx_waiters;
} adc_stream_sync_priv;

typedef struct adc_stream_reg_ctx
{
  os_typed_cb_ctx                      base;
  os_adc_stream_backend               *hw;
  const os_adc_stream_family_config_t *fcfg;
} adc_stream_reg_ctx;

typedef struct adc_stream_listener_ctx
{
  os_typed_cb_ctx         base;
  os_adc_stream_listener *listener;
  uint32_t                event_mask;
} adc_stream_listener_ctx;

_Static_assert(sizeof(adc_stream_sync_priv) <=
               sizeof(((struct os_adc_stream_dev *)0)->sync_storage),
               "os_adc_stream_dev.sync_storage too small for adc_stream_sync_priv");
_Static_assert(_Alignof(adc_stream_sync_priv) <= _Alignof(uint64_t),
               "os_adc_stream_dev.sync_storage alignment mismatch");

static os_typed_registry g_adc_stream_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result adc_stream_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_ADC, 0u, 0u);
}

static inline adc_stream_sync_priv *dev_priv(os_adc_stream_dev *st)
{
  return (adc_stream_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline os_adc_stream_dev *stream_from_sync(os_typed_dev_sync *sync)
{
  adc_stream_sync_priv *priv =
    OS_CONTAINER_OF(sync, adc_stream_sync_priv, sync);
  return (os_adc_stream_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_adc_stream_dev, sync_storage));
}

static inline uint32_t sat_add_u32(uint32_t a, uint64_t b)
{
  return os_typed_sat_add_u32(
    a, b > (uint64_t)UINT32_MAX ? UINT32_MAX : (uint32_t)b);
}

static void adc_stream_reset_session_fields_locked(os_adc_stream_dev *st)
{
  st->stream_active = false;
  st->ring_buf = NULL;
  st->ring_samples = 0u;
  st->produced_samples = 0u;
  st->consumed_samples = 0u;
  st->total_frames = 0u;
  st->overrun_count = 0u;
  st->error_count = 0u;
  st->pending_dropped_frames = 0u;
  st->pending_flags = 0u;
  st->listener = NULL;
  st->listener_mask = 0u;
  st->expected_second_half = false;
  st->reader_busy = false;
}

static void adc_stream_advance_overrun_locked(os_adc_stream_dev *st,
                                              uint32_t half_samples,
                                              uint32_t ch_cnt,
                                              bool always_count)
{
  /* ring_frames is even >= 2, so produced_samples and half_samples are always
   * exact multiples of ch_cnt.
   */
  uint64_t min_valid = st->produced_samples - (uint64_t)half_samples;
  bool dropped = false;

  if (st->consumed_samples < min_valid)
    {
      uint64_t dropped_frames =
        (min_valid - st->consumed_samples) / (uint64_t)ch_cnt;
      st->consumed_samples = min_valid;
      st->pending_dropped_frames =
        sat_add_u32(st->pending_dropped_frames, dropped_frames);
      dropped = true;
    }

  if (always_count || dropped)
    {
      st->overrun_count++;
    }

  st->pending_flags |= OS_ADC_STREAM_OVERRUN;
}

static bool adc_stream_config_valid(const os_adc_stream_family_config_t *fcfg)
{
  uint64_t max_code;
  uint64_t total_samples;
  uint64_t half_bytes;

  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 16u ||
      fcfg->channel_count == 0u ||
      fcfg->dma_master_id == OS_DMA_MASTER_CPU ||
      fcfg->dma_master_id >= OS_DMA_MAX_MASTERS ||
      fcfg->full_scale_code == 0u ||
      fcfg->vref_uv == 0u ||
      fcfg->actual_sample_hz == 0u)
    {
      return false;
    }

  max_code = (UINT64_C(1) << fcfg->resolution_bits) - UINT64_C(1);
  if ((uint64_t)fcfg->full_scale_code > max_code)
    {
      return false;
    }

  if (fcfg->input_mode != OS_ADC_INPUT_SINGLE_ENDED &&
      fcfg->input_mode != OS_ADC_INPUT_DIFFERENTIAL)
    {
      return false;
    }

  if (fcfg->ring_frames < 2u || (fcfg->ring_frames % 2u) != 0u)
    {
      return false;
    }

  total_samples = (uint64_t)fcfg->ring_frames * (uint64_t)fcfg->channel_count;
  if (total_samples == 0u ||
      total_samples > (uint64_t)(UINT32_MAX / (uint32_t)sizeof(uint16_t)))
    {
      return false;
    }

  half_bytes = (total_samples / 2u) * (uint64_t)sizeof(uint16_t);
  return half_bytes != 0u &&
         (half_bytes % (uint64_t)os_typed_dma_align_bytes()) == 0u;
}

static os_result acquire_session_op(os_adc_stream handle,
                                    bool allow_isr,
                                    bool cancel_on_close,
                                    uint32_t *out_abort_seq,
                                    os_adc_stream_dev **out_st)
{
  os_typed_dev_sync *sync = NULL;

  *out_st = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_adc_stream_reg, handle.v, OS_DOMAIN_ADC,
                                 allow_isr, cancel_on_close, out_abort_seq,
                                 &sync));
  *out_st = stream_from_sync(sync);
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_stream_dev *st)
{
  os_typed_session_release_op(&dev_priv(st)->sync.session);
}

static void adc_stream_finish_notify_unlock(os_adc_stream_dev *dev,
                                            uint32_t raw_events,
                                            irqstate_t flags)
{
  adc_stream_sync_priv *priv = dev_priv(dev);
  os_adc_stream_listener *cb = NULL;
  void (*fn)(os_adc_stream_listener *self, uint32_t events) = NULL;
  os_typed_waiter *wake_ready = NULL;
  uint32_t matched = 0u;

  if (os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      matched = raw_events & dev->listener_mask;
      if (matched != 0u &&
          dev->listener != NULL &&
          dev->listener->on_event != NULL &&
          os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                     &priv->listener_slot))
        {
          OS_TYPED_LISTENER_SNAPSHOT(cb, fn, dev->listener, on_event);
        }

      wake_ready = os_typed_wq_harvest_all_locked(&priv->rx_waiters,
                                                  OS_TYPED_WAIT_WOKEN);
    }

  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_ready);

  if (fn != NULL)
    {
      fn(cb, matched);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
  else if (cb != NULL)
    {
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

static os_typed_listener_slot *adc_stream_get_listener_slot(
  os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, adc_stream_sync_priv, sync)->listener_slot;
}

static void adc_stream_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);

  st->listener = NULL;
  st->listener_mask = 0u;
}

static void adc_stream_install_listener_locked(os_typed_dev_sync *sync,
                                               os_typed_cb_ctx *base)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_listener_ctx *ctx =
    OS_CONTAINER_OF(base, adc_stream_listener_ctx, base);

  st->listener = ctx->listener;
  st->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_adc_stream_listener_ops =
{
  .get_slot             = adc_stream_get_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = adc_stream_detach_listener_locked,
  .install_locked       = adc_stream_install_listener_locked,
  .post_change_unlocked = NULL
};

static os_result adc_stream_reg_init_inplace(os_typed_dev_sync *sync,
                                             os_typed_cb_ctx *ctx)
{
  adc_stream_sync_priv *priv =
    OS_CONTAINER_OF(sync, adc_stream_sync_priv, sync);

  (void)ctx;
  OS_TRY(os_typed_listener_slot_init(&priv->listener_slot));
  os_typed_wq_init(&priv->rx_waiters);
  return OS_RESULT_OK;
}

static void adc_stream_reg_destroy_inplace(os_typed_dev_sync *sync,
                                           os_typed_cb_ctx *ctx)
{
  adc_stream_sync_priv *priv =
    OS_CONTAINER_OF(sync, adc_stream_sync_priv, sync);

  (void)ctx;
  os_typed_listener_slot_destroy(&priv->listener_slot);
}

static bool adc_stream_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                          const os_typed_cb_ctx *ctx)
{
  const adc_stream_sync_priv *priv =
    OS_CONTAINER_OF(sync, const adc_stream_sync_priv, sync);

  (void)ctx;
  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot);
}

static os_result adc_stream_reg_apply_locked(os_typed_dev_sync *sync,
                                             os_typed_cb_ctx *base,
                                             bool is_rereg)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_reg_ctx *ctx = OS_CONTAINER_OF(base, adc_stream_reg_ctx, base);
  os_adc_stream_dev *cur_owner =
    __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != st)
    {
      return adc_stream_res(OS_BUSY);
    }

  if (is_rereg)
    {
      os_adc_stream_backend *old_hw = st->hw;
      if (old_hw != NULL && old_hw != ctx->hw)
        {
          __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(st, 0, offsetof(struct os_adc_stream_dev, sync_storage));
    }

  st->hw = ctx->hw;
  st->config = *ctx->fcfg;
  adc_stream_reset_session_fields_locked(st);
  __atomic_store_n(&ctx->hw->owner, st, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_adc_stream_reg_ops =
{
  .init_inplace    = adc_stream_reg_init_inplace,
  .destroy_inplace = adc_stream_reg_destroy_inplace,
  .is_busy_locked  = adc_stream_reg_is_busy_locked,
  .apply_locked    = adc_stream_reg_apply_locked
};

static os_typed_waiter *adc_stream_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_sync_priv *priv = dev_priv(st);

  st->listener = NULL;
  st->listener_mask = 0u;
  return os_typed_wq_harvest_all_locked(&priv->rx_waiters,
                                        OS_TYPED_WAIT_CANCELLED);
}

static void adc_stream_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_sync_priv *priv = dev_priv(st);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void adc_stream_reset_pass2(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_sync_priv *priv = dev_priv(st);
  os_adc_stream_backend *hw;
  bool was_open;
  bool was_quarantined;
  bool teardown_ok = true;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&priv->sync.session);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_open = os_typed_session_state_locked(&priv->sync.session) !=
             OS_TYPED_SESS_CLOSED;
  was_quarantined = os_typed_sync_is_quarantined(sync);
  hw = st->hw;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (hw != NULL && hw->ops != NULL)
    {
      if ((was_open || was_quarantined) && hw->ops->close != NULL)
        {
          if (os_typed_norm_res(hw->ops->close(hw, OS_DEADLINE_IMMEDIATE),
                                OS_DOMAIN_ADC).code != OS_OK)
            {
              teardown_ok = false;
            }
        }

      if (teardown_ok && hw->ops->shutdown != NULL)
        {
          if (os_typed_norm_res(hw->ops->shutdown(hw),
                                OS_DOMAIN_ADC).code != OS_OK)
            {
              teardown_ok = false;
            }
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (hw != NULL && teardown_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_reg_reset_pass2_destroy_listener(&priv->sync, &priv->listener_slot);
  os_typed_session_destroy(&priv->sync.session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(st, 0, offsetof(struct os_adc_stream_dev, sync_storage));
}

void os_adc_stream_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_adc_stream_reg,
                              adc_stream_reset_pass1_locked,
                              adc_stream_reset_pass1_drain,
                              adc_stream_reset_pass2,
                              NULL);
}

os_result os_adc_stream_register_device(const os_device_desc *dev,
                                        os_adc_stream_backend *hw)
{
  os_adc_stream_dev *st;
  const os_adc_stream_family_config_t *fcfg;
  const os_adc_stream_backend_ops *ops;
  adc_stream_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_ADC_STREAM, OS_DOMAIN_ADC));

  ops = hw->ops;
  if (ops->open == NULL || ops->start == NULL || ops->close == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_adc_stream_family_config_t *)(uintptr_t)dev->family_config;
  if (!adc_stream_config_valid(fcfg))
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  st = (os_adc_stream_dev *)(uintptr_t)dev->runtime;
  ctx.base._tag = 0u;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_adc_stream_reg,
                                         &dev_priv(st)->sync,
                                         OS_DOMAIN_ADC,
                                         &g_adc_stream_reg_ops,
                                         &ctx.base);
}

void os_adc_stream_backend_notify_half(os_adc_stream_dev *dev,
                                       bool is_second_half)
{
  adc_stream_sync_priv *priv;
  uint32_t half_samples;
  uint32_t ch_cnt;
  uint32_t ev = OS_ADC_STREAM_EV_DATA_READY;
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      !dev->stream_active ||
      dev->ring_samples < 2u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  half_samples = dev->ring_samples / 2u;
  ch_cnt = (uint32_t)dev->config.channel_count;

  if (is_second_half != dev->expected_second_half)
    {
      dev->produced_samples += (uint64_t)dev->ring_samples;
      dev->expected_second_half = !is_second_half;
      adc_stream_advance_overrun_locked(dev, half_samples, ch_cnt, true);
      ev |= OS_ADC_STREAM_EV_OVERRUN;
    }
  else
    {
      dev->produced_samples += (uint64_t)half_samples;
      dev->expected_second_half = !is_second_half;

      if (dev->produced_samples - dev->consumed_samples >
          (uint64_t)half_samples)
        {
          adc_stream_advance_overrun_locked(dev, half_samples, ch_cnt, true);
          ev |= OS_ADC_STREAM_EV_OVERRUN;
        }
    }

  adc_stream_finish_notify_unlock(dev, ev, flags);
}

void os_adc_stream_backend_notify_error(os_adc_stream_dev *dev,
                                        uint32_t err_flags)
{
  adc_stream_sync_priv *priv;
  uint32_t ev = 0u;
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      !dev->stream_active)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  if ((err_flags & OS_ADC_STREAM_OVERRUN) != 0u)
    {
      dev->overrun_count++;
      dev->pending_flags |= OS_ADC_STREAM_OVERRUN;
      ev |= OS_ADC_STREAM_EV_OVERRUN;
    }

  if ((err_flags & OS_ADC_STREAM_HW_ERROR) != 0u || err_flags == 0u)
    {
      dev->error_count++;
      dev->pending_flags |= OS_ADC_STREAM_HW_ERROR;
      ev |= OS_ADC_STREAM_EV_ERROR;
    }

  adc_stream_finish_notify_unlock(dev, ev, flags);
}

os_result os_adc_stream_open_device(const struct os_device_desc *dev,
                                    os_adc_stream *out)
{
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  uint16_t *ring_buf = NULL;
  uint32_t ring_samples = 0u;
  uint32_t expected_samples;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_STREAM_INVALID;
    }

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_ADC_STREAM, OS_DOMAIN_ADC,
                                      out != NULL ? &handle_u32 : NULL));

  st = (os_adc_stream_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);

  res = os_typed_reg_begin_open(&g_adc_stream_reg, &priv->sync, OS_DOMAIN_ADC,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? adc_stream_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  adc_stream_reset_session_fields_locked(st);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(st->hw->ops->open(st->hw, &ring_buf, &ring_samples),
                          OS_DOMAIN_ADC);
  if (res.code != OS_OK)
    {
      goto fail_abort;
    }

  expected_samples = st->config.ring_frames * (uint32_t)st->config.channel_count;
  if (ring_buf == NULL || ring_samples != expected_samples)
    {
      res = adc_stream_res(OS_INVALID_ARGUMENT);
      goto fail_close;
    }

  if (((uintptr_t)ring_buf % (uintptr_t)os_typed_dma_align_bytes()) != 0u)
    {
      res = adc_stream_res(OS_ALIGNMENT_ERROR);
      goto fail_close;
    }

  {
    uint32_t ring_bytes = ring_samples * (uint32_t)sizeof(uint16_t);
    os_dma_range_info rinfo;
    uintptr_t bus_addr = 0u;

    res = os_typed_norm_res(
      os_dma_resolve_range_info(st->config.dma_master_id,
                                (uintptr_t)ring_buf,
                                (size_t)ring_bytes,
                                OS_MEMORY_ACCESS_RW,
                                false,
                                &rinfo),
      OS_DOMAIN_ADC);
    if (res.code != OS_OK)
      {
        goto fail_close;
      }

    if (rinfo.cache_policy != OS_CACHE_POLICY_NONE &&
        (rinfo.cache_line_bytes == 0u ||
         ((uintptr_t)ring_buf % (uintptr_t)rinfo.cache_line_bytes) != 0u ||
         ((ring_bytes / 2u) % rinfo.cache_line_bytes) != 0u))
      {
        res = adc_stream_res(OS_ALIGNMENT_ERROR);
        goto fail_close;
      }

    res = os_typed_norm_res(
      os_dma_prepare_circular_rx(st->config.dma_master_id,
                                 (uint8_t *)ring_buf,
                                 ring_bytes,
                                 (uint16_t)os_typed_dma_align_bytes(),
                                 0u,
                                 &bus_addr),
      OS_DOMAIN_ADC);
    if (res.code != OS_OK)
      {
        goto fail_close;
      }
  }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = adc_stream_res(OS_UNAVAILABLE);
      goto fail_close;
    }

  st->ring_buf = ring_buf;
  st->ring_samples = ring_samples;
  st->stream_active = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(st->hw->ops->start(st->hw), OS_DOMAIN_ADC);
  if (res.code != OS_OK)
    {
      goto fail_close;
    }

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      res = adc_stream_res(OS_UNAVAILABLE);
      goto fail_close;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_close:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->stream_active = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (os_typed_norm_res(st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE),
                        OS_DOMAIN_ADC).code != OS_OK)
    {
      os_typed_sync_set_quarantined(&priv->sync, true);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  adc_stream_reset_session_fields_locked(st);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

fail_abort:
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_adc_stream_open(const os_adc_stream_alias *alias,
                             os_adc_stream *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_ADC_STREAM_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_ADC_STREAM, OS_DOMAIN_ADC,
                                        &dev));
  return os_adc_stream_open_device(dev, out);
}

os_result os_adc_stream_open_path(const char *path, os_adc_stream *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_ADC_STREAM_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_ADC_STREAM,
                                       OS_DOMAIN_ADC, &dev));
  return os_adc_stream_open_device(dev, out);
}

os_result os_adc_stream_close(os_adc_stream stream, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  os_typed_waiter *wake_ready;
  irqstate_t flags;
  os_result wres;
  os_result close_res;

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_adc_stream_reg, stream.v, OS_DOMAIN_ADC,
                                  NULL, &sync));
  st = stream_from_sync(sync);
  priv = dev_priv(st);

  /* Keep stream_active, listener, and ring_buf intact until hw->ops->close()
   * succeeds so failed quiesce or failed close rolls back cleanly for retry.
   */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wake_ready = os_typed_wq_harvest_all_locked(&priv->rx_waiters,
                                              OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(wake_ready);

  wres = os_typed_session_wait_quiesce(&priv->sync.session, deadline,
                                       OS_DOMAIN_ADC);
  if (wres.code != OS_OK)
    {
      return wres;
    }

  close_res = os_typed_norm_res(st->hw->ops->close(st->hw, deadline),
                                OS_DOMAIN_ADC);
  if (close_res.code != OS_OK)
    {
      os_typed_session_cancel_close(&priv->sync.session);
      return close_res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  adc_stream_reset_session_fields_locked(st);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_finish_close(&priv->sync.session);
  return OS_RESULT_OK;
}

os_result os_adc_stream_get_info(os_adc_stream stream,
                                 os_adc_stream_info *out)
{
  os_adc_stream_dev *st = NULL;

  if (out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(stream, true, false, NULL, &st));

  out->resolution_bits  = st->config.resolution_bits;
  out->channel_count    = st->config.channel_count;
  out->input_mode       = st->config.input_mode;
  out->full_scale_code  = st->config.full_scale_code;
  out->vref_uv          = st->config.vref_uv;
  out->actual_sample_hz = st->config.actual_sample_hz;
  out->ring_frames      = st->config.ring_frames;

  release_session_op(st);
  return OS_RESULT_OK;
}

os_result os_adc_stream_get_state(os_adc_stream stream,
                                  os_adc_stream_state *out)
{
  os_adc_stream_dev *st = NULL;
  adc_stream_sync_priv *priv;
  irqstate_t flags;
  bool calibrated = false;
  os_result res = OS_RESULT_OK;

  if (out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(stream, true, false, NULL, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->total_frames  = st->total_frames;
  out->overrun_count = st->overrun_count;
  out->error_count   = st->error_count;
  if (st->produced_samples > st->consumed_samples)
    {
      uint64_t qf = (st->produced_samples - st->consumed_samples) /
                    (uint64_t)st->config.channel_count;
      out->queued_frames = (qf > (uint64_t)UINT32_MAX)
                             ? UINT32_MAX
                             : (uint32_t)qf;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (st->hw->ops->get_calibrated != NULL)
    {
      res = os_typed_norm_res(st->hw->ops->get_calibrated(st->hw, &calibrated),
                              OS_DOMAIN_ADC);
      if (res.code == OS_OK)
        {
          out->calibrated = calibrated;
        }
    }

  release_session_op(st);
  return res;
}

os_result os_adc_stream_set_listener(os_adc_stream stream,
                                     os_adc_stream_listener *listener,
                                     uint32_t event_mask)
{
  adc_stream_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_adc_stream_reg, stream.v, OS_DOMAIN_ADC,
                                   event_mask, (uint32_t)OS_ADC_STREAM_EV_ALL,
                                   listener != NULL,
                                   &g_adc_stream_listener_ops, &ctx.base);
}

static void adc_stream_copy_circular(uint16_t *dst,
                                     const uint16_t *ring_buf,
                                     uint32_t ring_samples,
                                     uint32_t start_idx,
                                     uint32_t to_copy)
{
  uint32_t first_part = ring_samples - start_idx;

  os_dma_invalidate_circular_range(
    (const uint8_t *)ring_buf,
    ring_samples * (uint32_t)sizeof(uint16_t),
    start_idx * (uint32_t)sizeof(uint16_t),
    to_copy * (uint32_t)sizeof(uint16_t));

  if (first_part >= to_copy)
    {
      memcpy(dst, ring_buf + start_idx, (size_t)to_copy * sizeof(uint16_t));
    }
  else
    {
      uint32_t second_part = to_copy - first_part;
      memcpy(dst, ring_buf + start_idx, (size_t)first_part * sizeof(uint16_t));
      memcpy(dst + first_part, ring_buf, (size_t)second_part * sizeof(uint16_t));
    }
}

typedef struct adc_stream_wait_pred_ctx
{
  os_adc_stream_dev    *st;
  adc_stream_sync_priv *priv;
  uint32_t              start_abort_seq;
  uint32_t              ch_cnt;
} adc_stream_wait_pred_ctx;

static bool adc_stream_read_still_waiting_locked(os_typed_wait_queue *q,
                                                 uintptr_t arg)
{
  const adc_stream_wait_pred_ctx *wctx =
    (const adc_stream_wait_pred_ctx *)arg;
  uint64_t avail;

  (void)q;
  if (os_typed_session_is_aborted_locked(&wctx->priv->sync.session,
                                         wctx->start_abort_seq))
    {
      return false;
    }

  if ((wctx->st->pending_flags & OS_ADC_STREAM_HW_ERROR) != 0u)
    {
      return false;
    }

  avail = (wctx->st->produced_samples > wctx->st->consumed_samples)
            ? (wctx->st->produced_samples - wctx->st->consumed_samples)
            : 0u;
  return avail < (uint64_t)wctx->ch_cnt;
}

static os_result adc_stream_wait_ready_locked(os_adc_stream_dev *st,
                                              adc_stream_sync_priv *priv,
                                              uint32_t start_abort_seq,
                                              uint32_t ch_cnt,
                                              os_deadline deadline,
                                              os_adc_stream_rx_info *local_info,
                                              bool *write_info,
                                              uint64_t *out_avail,
                                              irqstate_t *flags_io)
{
  adc_stream_wait_pred_ctx wctx;

  wctx.st = st;
  wctx.priv = priv;
  wctx.start_abort_seq = start_abort_seq;
  wctx.ch_cnt = ch_cnt;

  for (;;)
    {
      uint64_t avail;
      os_result res;

      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          return adc_stream_res(OS_CANCELLED);
        }

      avail = (st->produced_samples > st->consumed_samples)
                ? (st->produced_samples - st->consumed_samples)
                : 0u;
      avail = (avail / (uint64_t)ch_cnt) * (uint64_t)ch_cnt;
      if (avail > 0u)
        {
          *out_avail = avail;
          return OS_RESULT_OK;
        }

      if ((st->pending_flags & OS_ADC_STREAM_HW_ERROR) != 0u)
        {
          local_info->dropped_frames = st->pending_dropped_frames;
          local_info->flags = st->pending_flags;
          st->pending_dropped_frames = 0u;
          st->pending_flags = 0u;
          *write_info = true;
          return adc_stream_res(OS_IO_ERROR);
        }

      if (deadline.monotonic_ns == 0u)
        {
          return adc_stream_res(OS_TIMEOUT);
        }

      res = os_typed_wq_wait_deadline_locked(
        &priv->rx_waiters, &priv->sync.session.lock, flags_io, 0u,
        adc_stream_read_still_waiting_locked, (uintptr_t)&wctx,
        deadline, OS_DOMAIN_ADC);

      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          return adc_stream_res(OS_CANCELLED);
        }

      if (res.code != OS_OK)
        {
          uint64_t post_avail = (st->produced_samples > st->consumed_samples)
                                  ? (st->produced_samples - st->consumed_samples)
                                  : 0u;
          if (post_avail < (uint64_t)ch_cnt &&
              (st->pending_flags & OS_ADC_STREAM_HW_ERROR) == 0u)
            {
              return res;
            }
        }
    }
}

static os_result adc_stream_try_commit_locked(os_adc_stream_dev *st,
                                              adc_stream_sync_priv *priv,
                                              uint32_t start_abort_seq,
                                              uint32_t ch_cnt,
                                              uint32_t ring_samples,
                                              uint64_t copy_start,
                                              uint32_t to_copy,
                                              os_deadline deadline,
                                              os_adc_stream_rx_info *local_info,
                                              bool *write_info,
                                              bool *out_retry)
{
  uint32_t half_samples = ring_samples / 2u;

  *out_retry = false;
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      return adc_stream_res(OS_CANCELLED);
    }

  if ((st->produced_samples - copy_start) > (uint64_t)half_samples ||
      st->consumed_samples > copy_start)
    {
      if ((st->produced_samples - copy_start) > (uint64_t)half_samples)
        {
          adc_stream_advance_overrun_locked(st, half_samples, ch_cnt, false);
        }

      if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
        {
          return adc_stream_res(OS_TIMEOUT);
        }

      *out_retry = true;
      return OS_RESULT_OK;
    }

  local_info->frames_read = to_copy / ch_cnt;
  local_info->samples_read = to_copy;
  local_info->dropped_frames = st->pending_dropped_frames;
  local_info->flags = st->pending_flags | (uint32_t)OS_ADC_STREAM_ALIGNED;
  st->consumed_samples = copy_start + (uint64_t)to_copy;
  st->total_frames += (uint64_t)local_info->frames_read;
  st->pending_dropped_frames = 0u;
  st->pending_flags &= (uint32_t)OS_ADC_STREAM_HW_ERROR;
  *write_info = true;
  return OS_RESULT_OK;
}

os_result os_adc_stream_read(os_adc_stream stream,
                             uint16_t *samples,
                             uint32_t sample_cap,
                             os_deadline deadline,
                             os_adc_stream_rx_info *out_info)
{
  os_adc_stream_dev *st = NULL;
  adc_stream_sync_priv *priv;
  uint32_t ch_cnt;
  uint32_t max_samples_cap;
  uint32_t start_abort_seq = 0u;
  os_adc_stream_rx_info local_info;
  bool write_info = false;
  irqstate_t flags;
  os_result res;

  if (out_info != NULL)
    {
      memset(out_info, 0, sizeof(*out_info));
    }

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (samples == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(stream, false, false, &start_abort_seq, &st));
  priv = dev_priv(st);
  ch_cnt = (uint32_t)st->config.channel_count;
  if (sample_cap < ch_cnt)
    {
      res = adc_stream_res(OS_INVALID_ARGUMENT);
      goto out_release;
    }

  max_samples_cap = (sample_cap / ch_cnt) * ch_cnt;
  memset(&local_info, 0, sizeof(local_info));

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (st->reader_busy)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = adc_stream_res(OS_BUSY);
      goto out_release;
    }
  st->reader_busy = true;

  for (;;)
    {
      uint64_t avail = 0u;
      uint64_t copy_start;
      uint32_t to_copy;
      uint32_t ring_samples;
      const uint16_t *ring_buf;
      bool retry = false;

      res = adc_stream_wait_ready_locked(st, priv, start_abort_seq, ch_cnt,
                                         deadline, &local_info, &write_info,
                                         &avail, &flags);
      if (res.code != OS_OK)
        {
          break;
        }

      to_copy = avail > (uint64_t)max_samples_cap
                  ? max_samples_cap
                  : (uint32_t)avail;
      copy_start = st->consumed_samples;
      ring_samples = st->ring_samples;
      ring_buf = st->ring_buf;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      adc_stream_copy_circular(samples, ring_buf, ring_samples,
                               (uint32_t)(copy_start % (uint64_t)ring_samples),
                               to_copy);

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      res = adc_stream_try_commit_locked(st, priv, start_abort_seq, ch_cnt,
                                         ring_samples, copy_start, to_copy,
                                         deadline, &local_info, &write_info,
                                         &retry);
      if (!retry)
        {
          break;
        }
    }

  st->reader_busy = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (write_info && out_info != NULL)
    {
      *out_info = local_info;
    }

out_release:
  release_session_op(st);
  return res;
}

os_result os_adc_stream_abort(os_adc_stream stream)
{
  os_adc_stream_dev *st = NULL;
  adc_stream_sync_priv *priv;
  os_typed_waiter *wake_ready;
  irqstate_t flags;

  OS_TRY(acquire_session_op(stream, true, false, NULL, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  wake_ready = os_typed_wq_harvest_all_locked(&priv->rx_waiters,
                                              OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_ready);

  release_session_op(st);
  return OS_RESULT_OK;
}
