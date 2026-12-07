#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/pwm.h>
#include <nuttx/typed/backend/pwm_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <string.h>

typedef struct pwm_sync_state
{
  os_typed_reg_node reg_node;
  os_typed_session  session;
  spinlock_t        hw_lock;
  uint64_t          current_period_ns;
} pwm_sync_state;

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

static inline os_pwm_dev *pwm_from_reg_node(os_typed_reg_node *node)
{
  pwm_sync_state *priv = OS_CONTAINER_OF(node, pwm_sync_state, reg_node);
  return (os_pwm_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_pwm_dev, sync_storage));
}

static os_pwm_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_pwm_reg, slot);
  return node != NULL ? pwm_from_reg_node(node) : NULL;
}

static os_result acquire_session_op(os_pwm handle, os_pwm_dev **out_ch)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_pwm_dev *ch;
  os_result res;

  *out_ch = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return pwm_res(OS_NOT_FOUND);
    }

  ch = find_dev_by_slot(slot);
  if (ch == NULL || !ch->initialized)
    {
      return pwm_res(OS_NOT_FOUND);
    }

  res = os_typed_session_acquire_op(&dev_priv(ch)->session,
                                    handle.v,
                                    OS_DOMAIN_PWM,
                                    true,
                                    NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_ch = ch;
  return OS_RESULT_OK;
}

static void release_session_op(os_pwm_dev *ch)
{
  os_typed_session_release_op(&dev_priv(ch)->session);
}

void os_pwm_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_pwm_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_pwm_dev *ch = pwm_from_reg_node(cur);
      pwm_sync_state *priv = dev_priv(ch);

      cur->next = NULL;
      cur->slot = 0u;

      if (ch->initialized)
        {
          irqstate_t flags;
          bool was_open;
          bool was_running;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_PWM);

          flags = spin_lock_irqsave(&priv->session.lock);
          was_open = priv->session.open;
          was_running = ch->running;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (ch->hw != NULL && ch->hw->ops != NULL)
            {
              if (was_running && ch->hw->ops->stop != NULL)
                {
                  (void)ch->hw->ops->stop(ch->hw);
                }

              if (was_open && ch->hw->ops->close != NULL)
                {
                  (void)ch->hw->ops->close(ch->hw);
                }

              if (ch->hw->ops->shutdown != NULL)
                {
                  (void)ch->hw->ops->shutdown(ch->hw);
                }
            }

          os_typed_session_destroy(&priv->session);
          ch->initialized = false;
          ch->registered = false;
          ch->running = false;
          priv->current_period_ns = 0u;
        }

      cur = next;
    }
}

os_pwm_dev *os_pwm_backend_register(const os_device_desc *dev,
                                    os_pwm_backend *hw)
{
  os_pwm_dev *ch;
  const os_pwm_family_config_t *fcfg;
  const os_pwm_backend_ops *ops;
  pwm_sync_state *priv;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_PWM || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->start == NULL || ops->stop == NULL ||
      ops->set_duty_ppm == NULL || ops->set_pulse_ns == NULL ||
      ops->get_info == NULL || ops->get_state == NULL)
    {
      return NULL;
    }

  fcfg = (const os_pwm_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->initial_period_ns == 0u ||
      fcfg->initial_duty_ppm > OS_PWM_DUTY_PPM_MAX)
    {
      return NULL;
    }

  if (fcfg->polarity != OS_PWM_POLARITY_ACTIVE_HIGH &&
      fcfg->polarity != OS_PWM_POLARITY_ACTIVE_LOW)
    {
      return NULL;
    }

  if (fcfg->idle_level != OS_PWM_IDLE_LOW &&
      fcfg->idle_level != OS_PWM_IDLE_HIGH)
    {
      return NULL;
    }

  if (fcfg->period_mutable &&
      (ops->set_period_duty == NULL || ops->set_period_pulse == NULL))
    {
      return NULL;
    }

  ch = (os_pwm_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(ch);

  if (!ch->initialized)
    {
      memset(ch, 0, sizeof(*ch));
      spin_lock_init(&priv->hw_lock);
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      ch->initialized = true;
      newly_init = true;
    }

  ch->dev = dev;
  ch->hw = hw;
  ch->config = *fcfg;
  priv->current_period_ns = fcfg->initial_period_ns;

  if (!ch->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_pwm_reg, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              os_typed_session_destroy(&priv->session);
              ch->initialized = false;
            }
          return NULL;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      ch->registered = true;
    }

  return ch;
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

  if (dev == NULL || out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_PWM)
    {
      return pwm_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return pwm_res(OS_UNAVAILABLE);
    }

  ch = (os_pwm_dev *)(uintptr_t)dev->runtime;
  if (!ch->initialized || !ch->registered ||
      ch->hw == NULL || ch->hw->ops == NULL)
    {
      return pwm_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(ch);
  OS_TRY(os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_PWM));

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  ch->running = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (ch->hw->ops->open != NULL)
    {
      res = ch->hw->ops->open(ch->hw);
      if (res.code != OS_OK)
        {
          ch->running = false;
          os_typed_session_finish_close(&priv->session);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->current_period_ns = ch->config.initial_period_ns;
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_pwm_open(const os_pwm_alias *alias, os_pwm *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_PWM_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_PWM, &dev);
  if (res.code != OS_OK)
    {
      return pwm_res(res.code);
    }

  return os_pwm_open_device(dev, out);
}

os_result os_pwm_open_path(const char *path, os_pwm *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_PWM_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_PWM, &dev);
  if (res.code != OS_OK)
    {
      return pwm_res(res.code);
    }

  return os_pwm_open_device(dev, out);
}

os_result os_pwm_close(os_pwm pwm, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_pwm_dev *ch;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result stop_res = OS_RESULT_OK;
  os_result close_res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return pwm_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(pwm.v, &slot, &gen))
    {
      return pwm_res(OS_NOT_FOUND);
    }

  ch = find_dev_by_slot(slot);
  if (ch == NULL || !ch->initialized)
    {
      return pwm_res(OS_NOT_FOUND);
    }

  priv = dev_priv(ch);
  OS_TRY(os_typed_session_begin_close(&priv->session, pwm.v, OS_DOMAIN_PWM));
  OS_TRY(os_typed_session_wait_quiesce(&priv->session, deadline,
                                       OS_DOMAIN_PWM));

  flags = spin_lock_irqsave(&priv->hw_lock);
  if (ch->running)
    {
      stop_res = ch->hw->ops->stop(ch->hw);
      ch->running = false;
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  if (ch->hw->ops->close != NULL)
    {
      close_res = ch->hw->ops->close(ch->hw);
    }

  os_typed_session_finish_close(&priv->session);
  return stop_res.code != OS_OK ? stop_res : close_res;
}

os_result os_pwm_start(os_pwm pwm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  if (!ch->running)
    {
      res = ch->hw->ops->start(ch->hw);
      if (res.code == OS_OK)
        {
          ch->running = true;
        }
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}

os_result os_pwm_stop(os_pwm pwm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->hw_lock);
  if (ch->running)
    {
      res = ch->hw->ops->stop(ch->hw);
      if (res.code == OS_OK)
        {
          ch->running = false;
        }
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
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
  res = ch->hw->ops->set_duty_ppm(ch->hw, duty_ppm);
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
  if (priv->current_period_ns > 0u && pulse_ns > priv->current_period_ns)
    {
      spin_unlock_irqrestore(&priv->hw_lock, flags);
      release_session_op(ch);
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  res = ch->hw->ops->set_pulse_ns(ch->hw, pulse_ns);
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

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  if (!ch->config.period_mutable)
    {
      release_session_op(ch);
      return pwm_res(OS_PERMISSION_DENIED);
    }

  if (ch->hw->ops->set_period_duty == NULL)
    {
      release_session_op(ch);
      return pwm_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = ch->hw->ops->set_period_duty(ch->hw, period_ns, duty_ppm);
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

  OS_TRY(acquire_session_op(pwm, &ch));
  priv = dev_priv(ch);

  if (!ch->config.period_mutable)
    {
      release_session_op(ch);
      return pwm_res(OS_PERMISSION_DENIED);
    }

  if (ch->hw->ops->set_period_pulse == NULL)
    {
      release_session_op(ch);
      return pwm_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->hw_lock);
  res = ch->hw->ops->set_period_pulse(ch->hw, period_ns, pulse_ns);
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
  res = ch->hw->ops->get_info(ch->hw, out);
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
  res = ch->hw->ops->get_state(ch->hw, out);
  if (res.code == OS_OK)
    {
      out->running = ch->running;
    }
  spin_unlock_irqrestore(&priv->hw_lock, flags);

  release_session_op(ch);
  return res;
}
