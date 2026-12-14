#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/pwm.h>
#include <nuttx/typed/backend/pwm_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <string.h>

/* Lock order (strict acyclic): g_pwm_reg.lock -> sync.session.lock -> hw_lock.
 * hw_lock exclusively protects ch->running, priv->current_period_ns, and HW ops.
 */
typedef struct pwm_sync_state
{
  os_typed_dev_sync sync;
  spinlock_t        hw_lock;
  uint64_t          current_period_ns;
} pwm_sync_state;

typedef struct pwm_reg_ctx
{
  os_typed_cb_ctx               base;
  os_pwm_backend               *hw;
  const os_pwm_family_config_t *fcfg;
} pwm_reg_ctx;

_Static_assert(sizeof(pwm_sync_state) <=
               sizeof(((struct os_pwm_dev *)0)->sync_storage),
               "os_pwm_dev.sync_storage too small for pwm_sync_state");
_Static_assert(_Alignof(pwm_sync_state) <= _Alignof(uint64_t),
               "os_pwm_dev.sync_storage alignment mismatch");

static os_typed_registry g_pwm_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result pwm_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_PWM, 0u, 0u);
}

static inline pwm_sync_state *dev_priv(os_pwm_dev *ch)
{
  return (pwm_sync_state *)(uintptr_t)ch->sync_storage;
}

static inline os_pwm_dev *pwm_from_sync(os_typed_dev_sync *sync)
{
  pwm_sync_state *priv = OS_CONTAINER_OF(sync, pwm_sync_state, sync);
  return (os_pwm_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_pwm_dev, sync_storage));
}

static os_result acquire_session_op(os_pwm handle, os_pwm_dev **out_ch)
{
  os_typed_dev_sync *sync = NULL;

  *out_ch = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_pwm_reg, handle.v, OS_DOMAIN_PWM,
                                 true, false, NULL, &sync));
  *out_ch = pwm_from_sync(sync);
  return OS_RESULT_OK;
}

static os_result acquire_mutable_op(os_pwm handle, os_pwm_dev **out_ch)
{
  OS_TRY(acquire_session_op(handle, out_ch));
  if (!(*out_ch)->config.period_mutable)
    {
      os_typed_session_release_op(&dev_priv(*out_ch)->sync.session);
      *out_ch = NULL;
      return pwm_res(OS_PERMISSION_DENIED);
    }

  return OS_RESULT_OK;
}

static void release_session_op(os_pwm_dev *ch)
{
  os_typed_session_release_op(&dev_priv(ch)->sync.session);
}

static bool pwm_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                   const os_typed_cb_ctx *ctx)
{
  os_pwm_dev *ch = pwm_from_sync((os_typed_dev_sync *)(uintptr_t)sync);
  pwm_sync_state *priv = dev_priv(ch);
  irqstate_t hflags;
  bool running;

  (void)ctx;
  hflags = spin_lock_irqsave(&priv->hw_lock);
  running = ch->running;
  spin_unlock_irqrestore(&priv->hw_lock, hflags);
  return running;
}

static os_result pwm_reg_apply_locked(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *base,
                                      bool is_rereg)
{
  os_pwm_dev *ch = pwm_from_sync(sync);
  pwm_sync_state *priv = dev_priv(ch);
  pwm_reg_ctx *ctx = OS_CONTAINER_OF(base, pwm_reg_ctx, base);
  os_pwm_dev *cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != ch)
    {
      return pwm_res(OS_BUSY);
    }

  if (is_rereg)
    {
      irqstate_t hflags = spin_lock_irqsave(&priv->hw_lock);
      os_pwm_backend *old_hw = ch->hw;

      if (old_hw != NULL && old_hw != ctx->hw)
        {
          __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
        }

      ch->hw = ctx->hw;
      ch->config = *ctx->fcfg;
      priv->current_period_ns = ctx->fcfg->initial_period_ns;
      __atomic_store_n(&ctx->hw->owner, ch, __ATOMIC_RELEASE);
      spin_unlock_irqrestore(&priv->hw_lock, hflags);
      return OS_RESULT_OK;
    }

  memset(ch, 0, offsetof(struct os_pwm_dev, sync_storage));
  spin_lock_init(&priv->hw_lock);
  ch->hw = ctx->hw;
  ch->config = *ctx->fcfg;
  priv->current_period_ns = ctx->fcfg->initial_period_ns;
  __atomic_store_n(&ctx->hw->owner, ch, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_pwm_reg_ops =
{
  .init_inplace    = NULL,
  .destroy_inplace = NULL,
  .is_busy_locked  = pwm_reg_is_busy_locked,
  .apply_locked    = pwm_reg_apply_locked
};

static void pwm_reset_pass2(os_typed_dev_sync *sync)
{
  os_pwm_dev *ch = pwm_from_sync(sync);
  pwm_sync_state *priv = dev_priv(ch);
  os_pwm_backend *hw;
  irqstate_t flags;
  bool was_open;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_state_locked(&sync->session) !=
             OS_TYPED_SESS_CLOSED;
  hw = ch->hw;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  {
    bool was_quarantined = os_typed_sync_is_quarantined(sync);
    bool teardown_ok = true;

    flags = spin_lock_irqsave(&priv->hw_lock);
    if (ch->running && hw != NULL && hw->ops != NULL)
      {
        if (os_typed_norm_res(hw->ops->stop(hw), OS_DOMAIN_PWM).code != OS_OK)
          {
            teardown_ok = false;
          }
      }
    ch->running = false;
    priv->current_period_ns = 0u;
    spin_unlock_irqrestore(&priv->hw_lock, flags);

    if (hw != NULL && hw->ops != NULL && teardown_ok)
      {
        if ((was_open || was_quarantined) && hw->ops->close != NULL)
          {
            if (os_typed_norm_res(hw->ops->close(hw),
                                  OS_DOMAIN_PWM).code != OS_OK)
              {
                teardown_ok = false;
              }
          }

        if (teardown_ok && hw->ops->shutdown != NULL)
          {
            if (os_typed_norm_res(hw->ops->shutdown(hw),
                                  OS_DOMAIN_PWM).code != OS_OK)
              {
                teardown_ok = false;
              }
          }
      }

    os_typed_sync_set_quarantined(sync, !teardown_ok);
    flags = spin_lock_irqsave(&sync->session.lock);
    if (hw != NULL && teardown_ok)
      {
        __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
      }
    spin_unlock_irqrestore(&sync->session.lock, flags);
  }

  os_typed_session_destroy(&sync->session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(ch, 0, offsetof(struct os_pwm_dev, sync_storage));
}

void os_pwm_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_pwm_reg, NULL, NULL, pwm_reset_pass2, NULL);
}

os_result os_pwm_register_device(const os_device_desc *dev,
                                 os_pwm_backend *hw)
{
  os_pwm_dev *ch;
  const os_pwm_family_config_t *fcfg;
  const os_pwm_backend_ops *ops;
  pwm_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_PWM, OS_DOMAIN_PWM));

  ops = hw->ops;
  if (ops->start == NULL || ops->stop == NULL ||
      ops->set_duty_ppm == NULL || ops->set_pulse_ns == NULL ||
      ops->get_info == NULL || ops->get_state == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_pwm_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->initial_period_ns == 0u ||
      fcfg->initial_duty_ppm > OS_PWM_DUTY_PPM_MAX ||
      (fcfg->polarity != OS_PWM_POLARITY_ACTIVE_HIGH &&
       fcfg->polarity != OS_PWM_POLARITY_ACTIVE_LOW) ||
      (fcfg->idle_level != OS_PWM_IDLE_LOW &&
       fcfg->idle_level != OS_PWM_IDLE_HIGH))
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  if (fcfg->period_mutable &&
      (ops->set_period_duty == NULL || ops->set_period_pulse == NULL))
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  ch = (os_pwm_dev *)(uintptr_t)dev->runtime;
  ctx.base._tag = 0u;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_pwm_reg, &dev_priv(ch)->sync,
                                         OS_DOMAIN_PWM, &g_pwm_reg_ops,
                                         &ctx.base);
}

os_result os_pwm_open_device(const struct os_device_desc *dev, os_pwm *out)
{
  os_pwm_dev *ch;
  pwm_sync_state *priv;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_PWM_INVALID;
    }

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_PWM, OS_DOMAIN_PWM,
                                      out != NULL ? &handle_u32 : NULL));

  ch = (os_pwm_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(ch);

  res = os_typed_reg_begin_open(&g_pwm_reg, &priv->sync, OS_DOMAIN_PWM,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? pwm_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->hw_lock);
  ch->running = false;
  priv->current_period_ns = ch->config.initial_period_ns;
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  if (ch->hw->ops->open != NULL)
    {
      res = os_typed_norm_res(ch->hw->ops->open(ch->hw), OS_DOMAIN_PWM);
      if (res.code != OS_OK)
        {
          os_typed_session_abort_open(&priv->sync.session);
          return res;
        }
    }

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      if (ch->hw->ops->close != NULL &&
          os_typed_norm_res(ch->hw->ops->close(ch->hw),
                            OS_DOMAIN_PWM).code != OS_OK)
        {
          os_typed_sync_set_quarantined(&priv->sync, true);
        }

      os_typed_session_abort_open(&priv->sync.session);
      return pwm_res(OS_UNAVAILABLE);
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_pwm_open(const os_pwm_alias *alias, os_pwm *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_PWM_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_PWM, OS_DOMAIN_PWM, &dev));
  return os_pwm_open_device(dev, out);
}

os_result os_pwm_open_path(const char *path, os_pwm *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_PWM_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_PWM,
                                       OS_DOMAIN_PWM, &dev));
  return os_pwm_open_device(dev, out);
}

os_result os_pwm_close(os_pwm pwm, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_pwm_dev *ch;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result stop_res = OS_RESULT_OK;
  os_result close_res = OS_RESULT_OK;

  if (os_typed_in_bad_thread_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_pwm_reg, pwm.v, OS_DOMAIN_PWM,
                                  NULL, &sync));
  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_PWM));

  ch = pwm_from_sync(sync);
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  if (ch->running)
    {
      stop_res = os_typed_norm_res(ch->hw->ops->stop(ch->hw), OS_DOMAIN_PWM);
      if (stop_res.code == OS_OK)
        {
          ch->running = false;
        }
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  if (stop_res.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return stop_res;
    }

  if (ch->hw->ops->close != NULL)
    {
      close_res = os_typed_norm_res(ch->hw->ops->close(ch->hw), OS_DOMAIN_PWM);
      if (close_res.code != OS_OK)
        {
          os_typed_session_cancel_close(&sync->session);
          return close_res;
        }
    }

  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

static os_result pwm_set_running(os_pwm pwm, bool want_run)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  if (ch->running != want_run)
    {
      res = want_run ? ch->hw->ops->start(ch->hw) : ch->hw->ops->stop(ch->hw);
      res = os_typed_norm_res(res, OS_DOMAIN_PWM);
      if (res.code == OS_OK)
        {
          ch->running = want_run;
        }
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_start(os_pwm pwm)
{
  return pwm_set_running(pwm, true);
}

os_result os_pwm_stop(os_pwm pwm)
{
  return pwm_set_running(pwm, false);
}

os_result os_pwm_set_duty_ppm(os_pwm pwm, uint32_t duty_ppm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (duty_ppm > OS_PWM_DUTY_PPM_MAX)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = os_typed_norm_res(ch->hw->ops->set_duty_ppm(ch->hw, duty_ppm),
                          OS_DOMAIN_PWM);
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_set_pulse_ns(os_pwm pwm, uint64_t pulse_ns)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  if (pulse_ns > priv->current_period_ns)
    {
      res = pwm_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      res = os_typed_norm_res(ch->hw->ops->set_pulse_ns(ch->hw, pulse_ns),
                              OS_DOMAIN_PWM);
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_set_period_duty(os_pwm pwm,
                                 uint64_t period_ns,
                                 uint32_t duty_ppm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (period_ns == 0u || duty_ppm > OS_PWM_DUTY_PPM_MAX)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mutable_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = os_typed_norm_res(
    ch->hw->ops->set_period_duty(ch->hw, period_ns, duty_ppm), OS_DOMAIN_PWM);
  if (res.code == OS_OK)
    {
      priv->current_period_ns = period_ns;
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_set_period_pulse(os_pwm pwm,
                                  uint64_t period_ns,
                                  uint64_t pulse_ns)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (period_ns == 0u || pulse_ns > period_ns)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mutable_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = os_typed_norm_res(
    ch->hw->ops->set_period_pulse(ch->hw, period_ns, pulse_ns), OS_DOMAIN_PWM);
  if (res.code == OS_OK)
    {
      priv->current_period_ns = period_ns;
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_get_info(os_pwm pwm, os_pwm_info *out)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = os_typed_norm_res(ch->hw->ops->get_info(ch->hw, out), OS_DOMAIN_PWM);
  if (res.code == OS_OK)
    {
      out->polarity       = ch->config.polarity;
      out->idle_level     = ch->config.idle_level;
      out->period_mutable = ch->config.period_mutable;
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_get_state(os_pwm pwm, os_pwm_state *out)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = os_typed_norm_res(ch->hw->ops->get_state(ch->hw, out), OS_DOMAIN_PWM);
  if (res.code == OS_OK)
    {
      out->running = ch->running;
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}
