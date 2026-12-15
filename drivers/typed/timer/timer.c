#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/timer_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/timer.h>
#include <string.h>

typedef enum timer_wait_kind
{
  TIMER_WAIT_EXPIRE  = 1u,
  TIMER_WAIT_CAPTURE = 2u
} timer_wait_kind;

typedef struct timer_waiter
{
  os_typed_waiter node; /* tag = (uintptr_t)timer_wait_kind */
  union
  {
    os_timer_event          expire;
    os_timer_capture_sample capture;
  } payload;
  bool has_event;
} timer_waiter;

/* Strict monotone lock hierarchy:
 *   ctrl_lock (os_typed_pi_lock, thread-only, never acquired with spinlock)
 *     < g_timer_reg.lock (registry spinlock)
 *       < sync.session.lock (sole core spinlock)
 *         < backend->lock (leaf spinlock; MUST release before hw_notify_*)
 */
typedef struct timer_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_pi_lock       ctrl_lock;
  os_typed_listener_slot listener_slot;
  os_typed_wait_queue    waiters;
} timer_sync_priv;

typedef struct timer_reg_ctx
{
  os_typed_cb_ctx                 base;
  os_timer_backend               *hw;
  const os_timer_family_config_t *fcfg;
} timer_reg_ctx;

_Static_assert(offsetof(timer_sync_priv, sync) == 0u,
               "timer_sync_priv.sync must be first member");
_Static_assert(sizeof(timer_sync_priv) <=
               sizeof(((struct os_timer_dev *)0)->sync_storage),
               "os_timer_dev.sync_storage too small for timer_sync_priv");
_Static_assert(_Alignof(timer_sync_priv) <= _Alignof(uint64_t),
               "os_timer_dev.sync_storage alignment mismatch");

static os_typed_registry g_timer_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result timer_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_TIMER, 0u, 0u);
}

static inline os_result timer_err(uint16_t code, os_timer_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_TIMER, 0u, (uint32_t)detail);
}

static inline bool timer_is_counter_mode(os_timer_mode mode)
{
  return mode == OS_TIMER_MODE_PERIODIC || mode == OS_TIMER_MODE_ONESHOT;
}

static inline uint32_t timer_valid_event_mask(os_timer_mode default_mode)
{
  switch (default_mode)
    {
      case OS_TIMER_MODE_PERIODIC:
      case OS_TIMER_MODE_ONESHOT:
        return (uint32_t)OS_TIMER_EV_EXPIRE;

      case OS_TIMER_MODE_ENCODER:
        return (uint32_t)OS_TIMER_EV_OVERFLOW;

      case OS_TIMER_MODE_CAPTURE:
        return (uint32_t)OS_TIMER_EV_CAPTURE |
               (uint32_t)OS_TIMER_EV_OVERFLOW |
               (uint32_t)OS_TIMER_EV_OVERCAPTURE;

      default:
        return 0u;
    }
}

static inline timer_sync_priv *dev_priv(os_timer_dev *d)
{
  return (timer_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_timer_dev *timer_from_sync(os_typed_dev_sync *sync)
{
  timer_sync_priv *priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);
  return (os_timer_dev *)(uintptr_t)((uintptr_t)priv -
                                     offsetof(struct os_timer_dev,
                                              sync_storage));
}

static os_result timer_acquire_op(os_timer handle,
                                  bool allow_isr,
                                  bool cancel_on_close,
                                  uint32_t *out_abort_seq,
                                  os_timer_dev **out_dev)
{
  os_typed_dev_sync *sync = NULL;
  os_result res;

  *out_dev = NULL;
  res = os_typed_reg_acquire_op(&g_timer_reg, handle.v, OS_DOMAIN_TIMER,
                                allow_isr, cancel_on_close, out_abort_seq,
                                &sync);
  if (res.code == OS_OK)
    {
      *out_dev = timer_from_sync(sync);
    }

  return res;
}

static inline void timer_release_op(os_timer_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->sync.session);
}

static os_typed_pi_lock *timer_get_ctrl_lock(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, timer_sync_priv, sync)->ctrl_lock;
}

static os_result timer_enter_ctrl_op(os_timer timer,
                                     os_timer_dev **out_dev,
                                     timer_sync_priv **out_priv,
                                     irqstate_t *out_flags)
{
  os_typed_dev_sync *sync = NULL;
  os_timer_dev *d;
  timer_sync_priv *priv;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_timer_reg, timer.v, OS_DOMAIN_TIMER,
                                    timer_get_ctrl_lock, OS_DEADLINE_INFINITE,
                                    NULL, &sync));
  d = timer_from_sync(sync);
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      timer_release_op(d);
      return timer_res(OS_NOT_FOUND);
    }

  *out_dev = d;
  *out_priv = priv;
  *out_flags = flags;
  return OS_RESULT_OK;
}

static inline void timer_leave_ctrl_op(os_timer_dev *d, timer_sync_priv *priv)
{
  os_typed_pi_lock_release(&priv->ctrl_lock);
  timer_release_op(d);
}

static inline os_result timer_record_err_locked(os_timer_dev *d, os_result res)
{
  d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
  return os_typed_norm_res(res, OS_DOMAIN_TIMER);
}

static os_result timer_record_err(os_timer_dev *d, os_result res)
{
  timer_sync_priv *priv = dev_priv(d);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = timer_record_err_locked(d, res);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return res;
}

static void timer_clear_samples_locked(os_timer_dev *d)
{
  d->overflow_count = 0u;
  d->overcapture_count = 0u;
  d->pending_expire_count = 0u;
  d->capture_seq = 0u;
  d->consumed_capture_seq = 0u;
  memset(&d->last_expire, 0, sizeof(d->last_expire));
  memset(&d->last_capture, 0, sizeof(d->last_capture));
}

static void timer_reset_transient_locked(os_timer_dev *d)
{
  d->running = false;
  d->active_mode = d->config.mode;
  d->desired_period_ns = timer_is_counter_mode(d->config.mode)
                           ? d->config.initial_period_ns
                           : 0u;
  d->actual_period_ns = 0u;
  timer_clear_samples_locked(d);
}

static os_typed_waiter *timer_detach_waiters_by_kind_locked(
  timer_sync_priv *priv,
  timer_wait_kind kind,
  const os_timer_event *expire_ev,
  const os_timer_capture_sample *cap_sample,
  bool *out_consumed)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter *it;

  os_typed_wq_harvest_tag_locked(&priv->waiters,
                                 (uintptr_t)kind,
                                 true,
                                 OS_TYPED_WAIT_WOKEN,
                                 &ready);
  for (it = ready; it != NULL; it = it->next)
    {
      timer_waiter *w = OS_CONTAINER_OF(it, timer_waiter, node);
      if (kind == TIMER_WAIT_EXPIRE)
        {
          w->payload.expire = *expire_ev;
        }
      else
        {
          w->payload.capture = *cap_sample;
        }
      w->has_event = true;
    }

  *out_consumed = (ready != NULL);
  return ready;
}

typedef struct timer_listener_ctx
{
  os_typed_cb_ctx    base;
  os_timer_listener *listener;
  uint32_t           event_mask;
} timer_listener_ctx;

static os_typed_listener_slot *timer_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, timer_sync_priv, sync)->listener_slot;
}

static os_result timer_check_listener_locked(os_typed_dev_sync *sync,
                                             const os_typed_cb_ctx *base,
                                             bool detach_only)
{
  const os_timer_dev *d = timer_from_sync(sync);
  const timer_listener_ctx *ctx =
    OS_CONTAINER_OF(base, const timer_listener_ctx, base);

  (void)detach_only;
  if ((ctx->event_mask & ~timer_valid_event_mask(d->info.default_mode)) != 0u)
    {
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  return OS_RESULT_OK;
}

static void timer_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_timer_dev *d = timer_from_sync(sync);

  d->listener = NULL;
  d->listener_mask = 0u;
}

static void timer_install_listener_locked(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *base)
{
  os_timer_dev *d = timer_from_sync(sync);
  timer_listener_ctx *ctx = OS_CONTAINER_OF(base, timer_listener_ctx, base);

  d->listener = ctx->listener;
  d->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_timer_listener_ops =
{
  .get_slot             = timer_get_listener_slot,
  .check_locked         = timer_check_listener_locked,
  .detach_locked        = timer_detach_listener_locked,
  .install_locked       = timer_install_listener_locked,
  .post_change_unlocked = NULL
};

/* =========================================================================
 * Backend Registration, ISR Event Notifications, and Family Reset
 * =========================================================================
 */

static bool validate_register_args(const os_timer_family_config_t *fcfg,
                                   const os_timer_backend *hw)
{
  const os_timer_backend_ops *ops = hw->ops;
  const os_timer_info *info = &hw->info;

  if (ops->open == NULL || ops->close == NULL || ops->start == NULL ||
      ops->stop == NULL || ops->get_counter == NULL)
    {
      return false;
    }

  if ((info->caps & ~OS_TIMER_CAP_ALL_MASK) != 0u ||
      (info->counter_bits != 16u && info->counter_bits != 32u) ||
      ((info->counter_bits == 32u) !=
       ((info->caps & OS_TIMER_CAP_WIDTH_32BIT) != 0u)) ||
      (((info->caps & OS_TIMER_CAP_ENCODER) != 0u) !=
       (ops->encoder_read != NULL)) ||
      (((info->caps & OS_TIMER_CAP_ENCODER) != 0u) !=
       (ops->encoder_reset != NULL)) ||
      info->timer_clk_hz == 0u ||
      fcfg->input_filter > 15u ||
      info->input_filter > 15u)
    {
      return false;
    }

  if (fcfg->mode != info->default_mode ||
      info->period_mutable != fcfg->period_mutable ||
      info->trgo != fcfg->trgo ||
      info->encoder_scale != fcfg->encoder_scale ||
      info->capture_mode != fcfg->capture_mode ||
      info->capture_edge != fcfg->capture_edge ||
      info->input_filter != fcfg->input_filter ||
      info->input_prescaler != fcfg->input_prescaler)
    {
      return false;
    }

  switch (fcfg->mode)
    {
      case OS_TIMER_MODE_PERIODIC:
      case OS_TIMER_MODE_ONESHOT:
        if (fcfg->mode == OS_TIMER_MODE_PERIODIC &&
            (info->caps & OS_TIMER_CAP_PERIODIC) == 0u)
          {
            return false;
          }
        if (fcfg->mode == OS_TIMER_MODE_ONESHOT &&
            (info->caps & OS_TIMER_CAP_ONESHOT) == 0u)
          {
            return false;
          }
        if (fcfg->initial_period_ns == 0u ||
            (fcfg->period_mutable && ops->set_period_ns == NULL))
          {
            return false;
          }
        if (fcfg->trgo != OS_TIMER_TRGO_NONE &&
            fcfg->trgo != OS_TIMER_TRGO_UPDATE &&
            fcfg->trgo != OS_TIMER_TRGO_ENABLE)
          {
            return false;
          }
        return fcfg->trgo == OS_TIMER_TRGO_NONE ||
               (info->caps & OS_TIMER_CAP_TRGO) != 0u;

      case OS_TIMER_MODE_ENCODER:
        return (info->caps & OS_TIMER_CAP_ENCODER) != 0u &&
               ops->encoder_read != NULL &&
               ops->encoder_reset != NULL &&
               (fcfg->encoder_scale == OS_TIMER_ENCODER_X1 ||
                fcfg->encoder_scale == OS_TIMER_ENCODER_X2 ||
                fcfg->encoder_scale == OS_TIMER_ENCODER_X4);

      case OS_TIMER_MODE_CAPTURE:
        if ((info->caps & OS_TIMER_CAP_CAPTURE) == 0u ||
            fcfg->capture_tick_hz == 0u ||
            info->capture_channel < 1u ||
            info->capture_channel > 4u)
          {
            return false;
          }
        if (fcfg->capture_mode != OS_TIMER_CAPTURE_EDGE &&
            fcfg->capture_mode != OS_TIMER_CAPTURE_PULSE_WIDTH &&
            fcfg->capture_mode != OS_TIMER_CAPTURE_PWM_INPUT)
          {
            return false;
          }
        if (fcfg->capture_mode == OS_TIMER_CAPTURE_PWM_INPUT &&
            (info->caps & OS_TIMER_CAP_CAPTURE_PWM_IN) == 0u)
          {
            return false;
          }
        if (fcfg->capture_edge != OS_TIMER_EDGE_RISING &&
            fcfg->capture_edge != OS_TIMER_EDGE_FALLING &&
            fcfg->capture_edge != OS_TIMER_EDGE_BOTH)
          {
            return false;
          }
        if (fcfg->capture_edge == OS_TIMER_EDGE_BOTH &&
            fcfg->capture_mode != OS_TIMER_CAPTURE_EDGE)
          {
            return false;
          }
        if (fcfg->capture_mode == OS_TIMER_CAPTURE_EDGE)
          {
            return fcfg->input_prescaler == 1u ||
                   fcfg->input_prescaler == 2u ||
                   fcfg->input_prescaler == 4u ||
                   fcfg->input_prescaler == 8u;
          }
        return fcfg->input_prescaler == 0u || fcfg->input_prescaler == 1u;

      default:
        return false;
    }
}

static os_result timer_reg_init_inplace(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *ctx)
{
  timer_sync_priv *priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);

  (void)ctx;
  OS_TRY(os_typed_pi_lock_init(&priv->ctrl_lock));
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->ctrl_lock);
      return timer_res(OS_NO_MEMORY);
    }

  os_typed_wq_init(&priv->waiters);
  return OS_RESULT_OK;
}

static void timer_reg_destroy_inplace(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *ctx)
{
  timer_sync_priv *priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);

  (void)ctx;
  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_pi_lock_destroy(&priv->ctrl_lock);
}

static bool timer_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                     const os_typed_cb_ctx *ctx)
{
  const timer_sync_priv *priv =
    OS_CONTAINER_OF(sync, const timer_sync_priv, sync);

  (void)ctx;
  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot) ||
         !os_typed_wq_empty_locked(&priv->waiters);
}

static os_result timer_reg_apply_locked(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *base,
                                        bool is_rereg)
{
  os_timer_dev *d = timer_from_sync(sync);
  timer_reg_ctx *ctx = OS_CONTAINER_OF(base, timer_reg_ctx, base);
  os_timer_dev *cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != d)
    {
      return timer_res(OS_BUSY);
    }

  if (is_rereg)
    {
      os_timer_backend *old_hw = d->hw;
      if (old_hw != NULL && old_hw != ctx->hw)
        {
          __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }

  memset(d, 0, offsetof(struct os_timer_dev, sync_storage));
  d->hw = ctx->hw;
  d->config = *ctx->fcfg;
  d->info = ctx->hw->info;
  timer_reset_transient_locked(d);
  __atomic_store_n(&ctx->hw->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_timer_reg_ops =
{
  .init_inplace    = timer_reg_init_inplace,
  .destroy_inplace = timer_reg_destroy_inplace,
  .is_busy_locked  = timer_reg_is_busy_locked,
  .apply_locked    = timer_reg_apply_locked
};

os_result os_timer_register_device(const os_device_desc *dev,
                                   os_timer_backend *hw)
{
  const os_timer_family_config_t *fcfg;
  os_timer_dev *d;
  timer_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_TIMER, OS_DOMAIN_TIMER));

  fcfg = (const os_timer_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_register_args(fcfg, hw))
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  d = (os_timer_dev *)(uintptr_t)dev->runtime;
  ctx.base._tag = 0u;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_timer_reg, &dev_priv(d)->sync,
                                         OS_DOMAIN_TIMER, &g_timer_reg_ops,
                                         &ctx.base);
}

static void timer_try_arm_listener_locked(
  os_timer_dev *d,
  timer_sync_priv *priv,
  uint32_t ev_mask,
  os_timer_listener **out_cb,
  void (**out_fn)(os_timer_listener *self, const os_timer_event *event))
{
  *out_cb = NULL;
  *out_fn = NULL;

  if (d->listener == NULL ||
      d->listener->on_event == NULL ||
      (d->listener_mask & ev_mask) == 0u ||
      !os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      return;
    }

  if (os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                 &priv->listener_slot))
    {
      OS_TYPED_LISTENER_SNAPSHOT(*out_cb, *out_fn, d->listener, on_event);
    }
}

static void timer_invoke_listener_after_unlock(
  timer_sync_priv *priv,
  os_typed_waiter *ready,
  os_timer_listener *cb,
  void (*fn)(os_timer_listener *self, const os_timer_event *event),
  const os_timer_event *ev)
{
  os_typed_wq_post(ready);

  if (cb != NULL)
    {
      if (fn != NULL)
        {
          fn(cb, ev);
        }
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

static bool timer_isr_lock_running(os_timer_backend *hw,
                                   os_timer_dev **out_dev,
                                   timer_sync_priv **out_priv,
                                   irqstate_t *out_flags)
{
  os_timer_dev *d;
  timer_sync_priv *priv;
  irqstate_t flags;

  if (hw == NULL)
    {
      return false;
    }

  d = __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
  if (d == NULL)
    {
      return false;
    }

  priv = dev_priv(d);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return false;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      d->hw != hw ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      !d->running)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return false;
    }

  *out_dev = d;
  *out_priv = priv;
  *out_flags = flags;
  return true;
}

void os_timer_hw_notify_expire(os_timer_backend *hw, bool oneshot_stopped)
{
  os_timer_dev *d;
  timer_sync_priv *priv;
  os_typed_waiter *ready;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  bool consumed = false;
  irqstate_t flags;

  if (!timer_isr_lock_running(hw, &d, &priv, &flags))
    {
      return;
    }

  if (oneshot_stopped)
    {
      d->running = false;
    }

  d->event_count++;
  d->event_seq++;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = d->event_count;
  ev.events = (uint32_t)OS_TIMER_EV_EXPIRE;
  ev.seq = d->event_seq;

  ready = timer_detach_waiters_by_kind_locked(priv, TIMER_WAIT_EXPIRE,
                                              &ev, NULL, &consumed);
  if (!consumed)
    {
      d->last_expire = ev;
      d->pending_expire_count =
        os_typed_sat_add_u32(d->pending_expire_count, 1u);
    }

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_invoke_listener_after_unlock(priv, ready, cb, fn, &ev);
}

void os_timer_hw_notify_overflow(os_timer_backend *hw, uint64_t raw_cnt)
{
  os_timer_dev *d;
  timer_sync_priv *priv;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  irqstate_t flags;

  if (!timer_isr_lock_running(hw, &d, &priv, &flags))
    {
      return;
    }

  d->overflow_count = os_typed_sat_add_u32(d->overflow_count, 1u);
  if (d->info.default_mode == OS_TIMER_MODE_ENCODER)
    {
      d->event_count++;
    }
  d->event_seq++;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = raw_cnt;
  ev.events = (uint32_t)OS_TIMER_EV_OVERFLOW;
  ev.seq = d->event_seq;

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_invoke_listener_after_unlock(priv, NULL, cb, fn, &ev);
}

void os_timer_hw_notify_capture(os_timer_backend *hw,
                                const os_timer_capture_sample *sample,
                                bool overcaptured)
{
  os_timer_dev *d;
  timer_sync_priv *priv;
  os_typed_waiter *ready;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  bool consumed = false;
  irqstate_t flags;

  if (sample == NULL || !timer_isr_lock_running(hw, &d, &priv, &flags))
    {
      return;
    }

  d->event_count++;
  d->event_seq++;
  if (++d->capture_seq == 0u)
    {
      d->capture_seq = 1u;
    }

  if (overcaptured)
    {
      d->overcapture_count = os_typed_sat_add_u32(d->overcapture_count, 1u);
    }

  d->last_capture = *sample;
  d->last_capture.seq = d->capture_seq;
  d->last_capture.overflow_count = d->overflow_count;
  d->last_capture.overcapture_count = d->overcapture_count;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = (d->last_capture.period_ns != 0u)
               ? d->last_capture.period_ns
               : d->last_capture.timestamp_ns;
  ev.events = (uint32_t)OS_TIMER_EV_CAPTURE |
              (overcaptured ? (uint32_t)OS_TIMER_EV_OVERCAPTURE : 0u);
  ev.seq = d->event_seq;

  ready = timer_detach_waiters_by_kind_locked(priv, TIMER_WAIT_CAPTURE,
                                              NULL, &d->last_capture,
                                              &consumed);
  if (consumed)
    {
      d->consumed_capture_seq = d->capture_seq;
    }

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_invoke_listener_after_unlock(priv, ready, cb, fn, &ev);
}

void os_timer_hw_notify_overcapture(os_timer_backend *hw)
{
  os_timer_dev *d;
  timer_sync_priv *priv;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  irqstate_t flags;

  if (!timer_isr_lock_running(hw, &d, &priv, &flags))
    {
      return;
    }

  d->overcapture_count = os_typed_sat_add_u32(d->overcapture_count, 1u);
  d->event_seq++;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = (uint64_t)d->overcapture_count;
  ev.events = (uint32_t)OS_TIMER_EV_OVERCAPTURE;
  ev.seq = d->event_seq;

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_invoke_listener_after_unlock(priv, NULL, cb, fn, &ev);
}

static os_typed_waiter *timer_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_timer_dev *d = timer_from_sync(sync);
  timer_sync_priv *priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);

  d->listener = NULL;
  d->listener_mask = 0u;
  return os_typed_wq_harvest_all_locked(&priv->waiters,
                                        OS_TYPED_WAIT_CANCELLED);
}

static void timer_reset_pass1_drain(os_typed_dev_sync *sync)
{
  timer_sync_priv *priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void timer_reset_pass2(os_typed_dev_sync *sync)
{
  os_timer_dev *d = timer_from_sync(sync);
  timer_sync_priv *priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);
  os_timer_backend *hw;
  irqstate_t flags;
  bool was_open;
  bool was_running;
  bool was_quarantined;
  bool teardown_ok = true;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);
  os_typed_pi_lock_acquire_force(&priv->ctrl_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_state_locked(&sync->session) !=
             OS_TYPED_SESS_CLOSED;
  was_running = d->running;
  was_quarantined = os_typed_sync_is_quarantined(sync);
  hw = d->hw;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (hw != NULL && hw->ops != NULL)
    {
      if (was_running && hw->ops->stop != NULL)
        {
          if (os_typed_norm_res(hw->ops->stop(hw),
                                OS_DOMAIN_TIMER).code != OS_OK)
            {
              teardown_ok = false;
            }
        }
      if ((was_open || was_quarantined) && teardown_ok &&
          hw->ops->close != NULL)
        {
          if (os_typed_norm_res(hw->ops->close(hw),
                                OS_DOMAIN_TIMER).code != OS_OK)
            {
              teardown_ok = false;
            }
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  if (hw != NULL && teardown_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);

  os_typed_reg_reset_pass2_destroy_listener(&priv->sync, &priv->listener_slot);
  os_typed_pi_lock_destroy(&priv->ctrl_lock);
  os_typed_session_destroy(&sync->session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(d, 0, offsetof(struct os_timer_dev, sync_storage));
}

void os_timer_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_timer_reg,
                              timer_reset_pass1_locked,
                              timer_reset_pass1_drain,
                              timer_reset_pass2,
                              NULL);
}

/* =========================================================================
 * Public Lifecycle APIs
 * =========================================================================
 */

os_result os_timer_open_device(const struct os_device_desc *dev, os_timer *out)
{
  os_timer_dev *d;
  timer_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_TIMER_INVALID;
    }

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_TIMER, OS_DOMAIN_TIMER,
                                      out != NULL ? &handle_u32 : NULL));

  d = (os_timer_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  res = os_typed_reg_begin_open(&g_timer_reg, &priv->sync,
                                OS_DOMAIN_TIMER, &handle_u32);
  if (res.code != OS_OK)
    {
      return (res.code == OS_NOT_FOUND) ? timer_res(OS_UNAVAILABLE) : res;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_TIMER);
  if (res.code != OS_OK)
    {
      goto fail_abort;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = timer_res(OS_UNAVAILABLE);
      goto fail_unlock_ctrl;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = d->hw->ops->open(d->hw);
  if (res.code != OS_OK)
    {
      res = timer_record_err(d, res);
      goto fail_unlock_ctrl;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (os_typed_norm_res(d->hw->ops->close(d->hw),
                            OS_DOMAIN_TIMER).code != OS_OK)
        {
          os_typed_sync_set_quarantined(&priv->sync, true);
        }
      res = timer_res(OS_UNAVAILABLE);
      goto fail_unlock_ctrl;
    }
  d->listener = NULL;
  d->listener_mask = 0u;
  timer_reset_transient_locked(d);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Release ctrl_lock BEFORE leaving OPENING so Pass 2 wait_quiesce_force
   * guarantees ctrl_lock has no active holder when commit_open publishes OPEN.
   */
  os_typed_pi_lock_release(&priv->ctrl_lock);

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      os_typed_pi_lock_acquire_force(&priv->ctrl_lock);
      if (os_typed_norm_res(d->hw->ops->close(d->hw),
                            OS_DOMAIN_TIMER).code != OS_OK)
        {
          os_typed_sync_set_quarantined(&priv->sync, true);
        }
      os_typed_pi_lock_release(&priv->ctrl_lock);
      res = timer_res(OS_UNAVAILABLE);
      goto fail_abort;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_unlock_ctrl:
  os_typed_pi_lock_release(&priv->ctrl_lock);
fail_abort:
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_timer_open(const os_timer_alias *alias, os_timer *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_TIMER_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_TIMER, OS_DOMAIN_TIMER,
                                        &dev));
  return os_timer_open_device(dev, out);
}

os_result os_timer_open_path(const char *path, os_timer *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_TIMER_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_TIMER,
                                       OS_DOMAIN_TIMER, &dev));
  return os_timer_open_device(dev, out);
}

os_result os_timer_close(os_timer timer, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_timer_dev *d;
  timer_sync_priv *priv;
  os_typed_waiter *ready;
  bool was_running;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  /* Enter CLOSING strictly BEFORE ctrl_lock (zero AB-BA with ops that pin
   * active_ops before acquiring ctrl_lock). Keep d->listener intact until
   * quiesce succeeds so timeout rollback never resurrects a listener detached
   * by a concurrent os_timer_set_listener(NULL).
   */
  OS_TRY(os_typed_reg_begin_close(&g_timer_reg, timer.v, OS_DOMAIN_TIMER,
                                  NULL, &sync));
  d = timer_from_sync(sync);
  priv = OS_CONTAINER_OF(sync, timer_sync_priv, sync);

  flags = spin_lock_irqsave(&sync->session.lock);
  ready = os_typed_wq_harvest_all_locked(&priv->waiters,
                                         OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(ready);

  res = os_typed_session_wait_quiesce_keep_close(&sync->session,
                                                 deadline,
                                                 OS_DOMAIN_TIMER);
  if (res.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return res;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_TIMER);
  if (res.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return res;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  was_running = d->running;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (was_running)
    {
      res = d->hw->ops->stop(d->hw);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&sync->session.lock);
          res = timer_record_err_locked(d, res);
          spin_unlock_irqrestore(&sync->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          os_typed_session_cancel_close(&sync->session);
          return res;
        }

      flags = spin_lock_irqsave(&sync->session.lock);
      d->running = false;
      spin_unlock_irqrestore(&sync->session.lock, flags);
    }

  res = d->hw->ops->close(d->hw);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&sync->session.lock);
      res = timer_record_err_locked(d, res);
      spin_unlock_irqrestore(&sync->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_cancel_close(&sync->session);
      return res;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  d->listener = NULL;
  d->listener_mask = 0u;
  timer_reset_transient_locked(d);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  /* Release ctrl_lock BEFORE finish_close lets family_reset destroy storage. */
  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

os_result os_timer_abort(os_timer timer)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv;
  os_typed_waiter *ready;
  irqstate_t flags;

  OS_TRY(timer_acquire_op(timer, true, false, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  ready = os_typed_wq_harvest_all_locked(&priv->waiters,
                                         OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(ready);
  timer_release_op(d);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Static Info, Dynamic State & Intrusive ISR Listener
 * =========================================================================
 */

os_result os_timer_get_info(os_timer timer, os_timer_info *out)
{
  os_timer_dev *d = NULL;

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(timer_acquire_op(timer, true, false, NULL, &d));
  *out = d->info;
  timer_release_op(d);
  return OS_RESULT_OK;
}

os_result os_timer_get_state(os_timer timer, os_timer_state *out)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(timer_acquire_op(timer, true, false, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->desired_period_ns = d->desired_period_ns;
  out->actual_period_ns = d->actual_period_ns;
  out->event_count = d->event_count;
  out->overflow_count = d->overflow_count;
  out->overcapture_count = d->overcapture_count;
  out->error_count = d->error_count;
  out->event_seq = d->event_seq;
  out->active_mode = d->active_mode;
  out->cancel_count = d->cancel_count;
  out->timeout_count = d->timeout_count;
  out->running = d->running;
  out->listener_bound = (d->listener != NULL);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_release_op(d);
  return OS_RESULT_OK;
}

os_result os_timer_set_listener(os_timer timer,
                                os_timer_listener *listener,
                                uint32_t event_mask)
{
  timer_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_timer_reg, timer.v, OS_DOMAIN_TIMER,
                                   event_mask, (uint32_t)OS_TIMER_EV_ALL,
                                   listener != NULL, &g_timer_listener_ops,
                                   &ctx.base);
}

/* =========================================================================
 * Common Start / Stop / Live Counter
 * =========================================================================
 */

static os_result timer_start_common(os_timer timer,
                                    bool explicit_counter_call,
                                    os_timer_mode explicit_mode,
                                    uint64_t explicit_period_ns)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv = NULL;
  os_timer_mode target_mode;
  uint64_t req_period_ns;
  os_timer_mode prev_mode;
  uint64_t prev_desired;
  uint64_t prev_actual;
  uint32_t prev_overflow;
  uint32_t prev_overcapture;
  uint32_t prev_pending_expire;
  uint32_t prev_capture_seq;
  uint32_t prev_consumed_capture_seq;
  os_timer_event prev_last_expire;
  os_timer_capture_sample prev_last_capture;
  uint64_t actual_ns = 0u;
  irqstate_t flags = 0u;
  os_result res;

  OS_TRY(timer_enter_ctrl_op(timer, &d, &priv, &flags));

  if (explicit_counter_call)
    {
      uint32_t req_cap = (explicit_mode == OS_TIMER_MODE_PERIODIC)
                           ? (uint32_t)OS_TIMER_CAP_PERIODIC
                           : (uint32_t)OS_TIMER_CAP_ONESHOT;

      if (!timer_is_counter_mode(d->info.default_mode) ||
          (d->info.caps & req_cap) == 0u)
        {
          res = timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
          goto out_unlock;
        }
      if (!d->info.period_mutable)
        {
          res = timer_err(OS_PERMISSION_DENIED, OS_TIMER_ERR_IMMUTABLE);
          goto out_unlock;
        }
      if (explicit_period_ns == 0u)
        {
          res = timer_err(OS_INVALID_ARGUMENT, OS_TIMER_ERR_PERIOD_RANGE);
          goto out_unlock;
        }
      target_mode = explicit_mode;
      req_period_ns = explicit_period_ns;
    }
  else
    {
      bool is_cnt = timer_is_counter_mode(d->info.default_mode);
      target_mode = is_cnt ? d->active_mode : d->info.default_mode;
      req_period_ns = is_cnt ? d->desired_period_ns : 0u;
    }

  if (d->running)
    {
      res = timer_res(OS_BUSY);
      goto out_unlock;
    }

  /* Save rollback snapshot and pre-arm running state BEFORE hw->ops->start()
   * so ultra-short One-Shot expiry ISRs observe running == true.
   */
  prev_mode = d->active_mode;
  prev_desired = d->desired_period_ns;
  prev_actual = d->actual_period_ns;
  prev_overflow = d->overflow_count;
  prev_overcapture = d->overcapture_count;
  prev_pending_expire = d->pending_expire_count;
  prev_capture_seq = d->capture_seq;
  prev_consumed_capture_seq = d->consumed_capture_seq;
  prev_last_expire = d->last_expire;
  prev_last_capture = d->last_capture;

  d->running = true;
  d->active_mode = target_mode;
  d->desired_period_ns = req_period_ns;
  d->actual_period_ns = 0u;
  timer_clear_samples_locked(d);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = d->hw->ops->start(d->hw, target_mode, req_period_ns, &actual_ns);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK)
    {
      d->running = false;
      d->active_mode = prev_mode;
      d->desired_period_ns = prev_desired;
      d->actual_period_ns = prev_actual;
      d->overflow_count = prev_overflow;
      d->overcapture_count = prev_overcapture;
      d->pending_expire_count = prev_pending_expire;
      d->capture_seq = prev_capture_seq;
      d->consumed_capture_seq = prev_consumed_capture_seq;
      d->last_expire = prev_last_expire;
      d->last_capture = prev_last_capture;
      res = timer_record_err_locked(d, res);
      goto out_unlock;
    }

  /* Preserve d->running: a fast One-Shot may have already fired in ISR. */
  d->actual_period_ns = actual_ns;
  res = OS_RESULT_OK;

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  timer_leave_ctrl_op(d, priv);
  return res;
}

os_result os_timer_start(os_timer timer)
{
  return timer_start_common(timer, false, OS_TIMER_MODE_PERIODIC, 0u);
}

os_result os_timer_start_periodic(os_timer timer, uint64_t period_ns)
{
  return timer_start_common(timer, true, OS_TIMER_MODE_PERIODIC, period_ns);
}

os_result os_timer_start_oneshot(os_timer timer, uint64_t delay_ns)
{
  return timer_start_common(timer, true, OS_TIMER_MODE_ONESHOT, delay_ns);
}

os_result os_timer_stop(os_timer timer)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv = NULL;
  os_typed_waiter *ready = NULL;
  irqstate_t flags = 0u;
  os_result res = OS_RESULT_OK;

  OS_TRY(timer_enter_ctrl_op(timer, &d, &priv, &flags));

  if (!d->running)
    {
      os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                          &priv->sync.session.lock,
                                          &flags);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = d->hw->ops->stop(d->hw);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK)
    {
      res = timer_record_err_locked(d, res);
      goto out_unlock;
    }

  d->running = false;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock,
                                      &flags);
  priv->sync.session.abort_seq++;
  ready = os_typed_wq_harvest_all_locked(&priv->waiters,
                                         OS_TYPED_WAIT_CANCELLED);
  res = OS_RESULT_OK;

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(ready);
  timer_leave_ctrl_op(d, priv);
  return res;
}

os_result os_timer_get_counter(os_timer timer,
                               uint64_t *out_ticks,
                               uint64_t *out_ns)
{
  os_timer_dev *d = NULL;
  uint64_t ticks = 0u;
  uint64_t ns = 0u;
  os_result res;

  if (out_ticks != NULL)
    {
      *out_ticks = 0u;
    }

  if (out_ns != NULL)
    {
      *out_ns = 0u;
    }

  if (out_ticks == NULL && out_ns == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(timer_acquire_op(timer, true, false, NULL, &d));
  res = d->hw->ops->get_counter(d->hw, &ticks, &ns);
  if (res.code != OS_OK)
    {
      res = timer_record_err(d, res);
    }
  else
    {
      if (out_ticks != NULL)
        {
          *out_ticks = ticks;
        }
      if (out_ns != NULL)
        {
          *out_ns = ns;
        }
    }

  timer_release_op(d);
  return res;
}

/* =========================================================================
 * Mode 1: Counter Period Reconfiguration & Blocking Wait
 * =========================================================================
 */

os_result os_timer_set_period_ns(os_timer timer, uint64_t period_ns)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv = NULL;
  uint64_t actual_ns = 0u;
  irqstate_t flags = 0u;
  os_result res;

  OS_TRY(timer_enter_ctrl_op(timer, &d, &priv, &flags));

  if (!timer_is_counter_mode(d->info.default_mode))
    {
      res = timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
      goto out_unlock;
    }
  if (!d->info.period_mutable)
    {
      res = timer_err(OS_PERMISSION_DENIED, OS_TIMER_ERR_IMMUTABLE);
      goto out_unlock;
    }
  if (period_ns == 0u)
    {
      res = timer_err(OS_INVALID_ARGUMENT, OS_TIMER_ERR_PERIOD_RANGE);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = d->hw->ops->set_period_ns(d->hw, period_ns, &actual_ns);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK)
    {
      res = timer_record_err_locked(d, res);
      goto out_unlock;
    }

  d->desired_period_ns = period_ns;
  d->actual_period_ns = actual_ns;
  res = OS_RESULT_OK;

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  timer_leave_ctrl_op(d, priv);
  return res;
}

static bool timer_try_consume_pending_locked(os_timer_dev *d,
                                             timer_wait_kind kind,
                                             os_timer_event *out_expire,
                                             os_timer_capture_sample *out_cap)
{
  if (kind == TIMER_WAIT_EXPIRE)
    {
      if (d->pending_expire_count > 0u)
        {
          d->pending_expire_count--;
          *out_expire = d->last_expire;
          return true;
        }
      return false;
    }

  if (d->last_capture.seq != 0u &&
      d->last_capture.seq != d->consumed_capture_seq)
    {
      d->consumed_capture_seq = d->last_capture.seq;
      *out_cap = d->last_capture;
      return true;
    }

  return false;
}

static bool timer_try_finish_wait_locked(os_timer_dev *d,
                                         timer_sync_priv *priv,
                                         timer_wait_kind kind,
                                         uint32_t start_abort_seq,
                                         os_timer_event *out_expire,
                                         os_timer_capture_sample *out_cap,
                                         os_result *out_res)
{
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
      *out_res = timer_res(OS_CANCELLED);
      return true;
    }

  if (timer_try_consume_pending_locked(d, kind, out_expire, out_cap))
    {
      *out_res = OS_RESULT_OK;
      return true;
    }

  return false;
}

static os_result timer_wait_common(os_timer timer,
                                   timer_wait_kind kind,
                                   os_timer_event *out_expire,
                                   os_timer_capture_sample *out_cap,
                                   os_deadline deadline)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  timer_waiter w;
  irqstate_t flags;
  os_result wait_res;
  os_result res;
  bool mode_ok;
  bool waiter_ready = false;

  OS_TRY(timer_acquire_op(timer, false, false, &start_abort_seq, &d));
  priv = dev_priv(d);

  mode_ok = (kind == TIMER_WAIT_EXPIRE)
              ? timer_is_counter_mode(d->info.default_mode)
              : (d->info.default_mode == OS_TIMER_MODE_CAPTURE);
  if (!mode_ok)
    {
      timer_release_op(d);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  /* Stage 1: Fast check under session.lock (zero sem_t overhead) */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (timer_try_finish_wait_locked(d, priv, kind, start_abort_seq,
                                   out_expire, out_cap, &res))
    {
      goto out_unlock;
    }

  if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
    {
      d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
      res = timer_res(OS_TIMEOUT);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Stage 2: Init stack-local waiter outside spinlock, then re-verify */
  w.has_event = false;
  if (!os_typed_waiter_init(&w.node, (uintptr_t)kind))
    {
      timer_release_op(d);
      return timer_res(OS_NO_MEMORY);
    }
  waiter_ready = true;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (timer_try_finish_wait_locked(d, priv, kind, start_abort_seq,
                                   out_expire, out_cap, &res))
    {
      goto out_unlock;
    }

  os_typed_wq_push_head_locked(&priv->waiters, &w.node);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  wait_res = os_typed_sem_wait_deadline(&w.node.sem, deadline, OS_DOMAIN_TIMER);

  /* Stage 3: Reconcile completion vs timeout/abort with zero stack UAF */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_wq_wait_finish_locked(&priv->waiters, &w.node,
                                      &priv->sync.session.lock,
                                      &flags, wait_res))
    {
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
          res = timer_res(OS_CANCELLED);
        }
      else
        {
          res = (wait_res.code != OS_OK) ? wait_res : timer_res(OS_TIMEOUT);
          if (res.code == OS_TIMEOUT)
            {
              d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
            }
        }
      goto out_unlock;
    }

  if (w.has_event)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_waiter_destroy(&w.node);
      if (kind == TIMER_WAIT_EXPIRE)
        {
          *out_expire = w.payload.expire;
        }
      else
        {
          *out_cap = w.payload.capture;
        }
      timer_release_op(d);
      return OS_RESULT_OK;
    }

  d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
  res = timer_res(OS_CANCELLED);

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (waiter_ready)
    {
      os_typed_waiter_destroy(&w.node);
    }
  timer_release_op(d);
  return res;
}

os_result os_timer_wait(os_timer timer,
                        os_timer_event *out_event,
                        os_deadline deadline)
{
  if (out_event != NULL)
    {
      memset(out_event, 0, sizeof(*out_event));
    }

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (out_event == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  return timer_wait_common(timer, TIMER_WAIT_EXPIRE, out_event, NULL, deadline);
}

/* =========================================================================
 * Mode 2: Quadrature Encoder APIs
 * =========================================================================
 */

os_result os_timer_encoder_read(os_timer timer, os_timer_encoder_sample *out)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(timer_acquire_op(timer, true, false, NULL, &d));
  if (d->info.default_mode != OS_TIMER_MODE_ENCODER)
    {
      timer_release_op(d);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  priv = dev_priv(d);
  res = d->hw->ops->encoder_read(d->hw, out);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK)
    {
      memset(out, 0, sizeof(*out));
      res = timer_record_err_locked(d, res);
    }
  else
    {
      out->overflow_irqs = d->overflow_count;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_release_op(d);
  return res;
}

os_result os_timer_encoder_reset(os_timer timer, int64_t initial_position)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv = NULL;
  irqstate_t flags = 0u;
  os_result res;

  OS_TRY(timer_enter_ctrl_op(timer, &d, &priv, &flags));

  if (d->info.default_mode != OS_TIMER_MODE_ENCODER)
    {
      res = timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
      goto out_unlock;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = d->hw->ops->encoder_reset(d->hw, initial_position);
  if (res.code != OS_OK)
    {
      res = timer_record_err(d, res);
    }

  timer_leave_ctrl_op(d, priv);
  return res;

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  timer_leave_ctrl_op(d, priv);
  return res;
}

/* =========================================================================
 * Mode 3: Input Capture APIs
 * =========================================================================
 */

os_result os_timer_capture_read(os_timer timer, os_timer_capture_sample *out)
{
  os_timer_dev *d = NULL;
  timer_sync_priv *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(timer_acquire_op(timer, true, false, NULL, &d));
  if (d->info.default_mode != OS_TIMER_MODE_CAPTURE)
    {
      timer_release_op(d);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (d->last_capture.seq == 0u)
    {
      res = timer_err(OS_UNAVAILABLE, OS_TIMER_ERR_NO_CAPTURE);
    }
  else
    {
      *out = d->last_capture;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timer_release_op(d);
  return res;
}

os_result os_timer_capture_wait(os_timer timer,
                                os_timer_capture_sample *out,
                                os_deadline deadline)
{
  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (os_typed_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  return timer_wait_common(timer, TIMER_WAIT_CAPTURE, NULL, out, deadline);
}
