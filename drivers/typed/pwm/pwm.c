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
  uint64_t    current_period_ns;
  os_pwm_dev *next_dev;
  spinlock_t  lock;
} pwm_sync_state;

_Static_assert(sizeof(pwm_sync_state) <=
               sizeof(((struct os_pwm_dev *)0)->sync_storage),
               "os_pwm_dev.sync_storage too small for pwm_sync_state");
_Static_assert(_Alignof(pwm_sync_state) <= _Alignof(uint64_t),
               "os_pwm_dev.sync_storage alignment mismatch");

static spinlock_t g_pwm_list_lock = SP_UNLOCKED;
static os_pwm_dev *g_pwm_devs_head;
static uint16_t g_next_pwm_slot;

static inline os_result pwm_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_PWM, 0u, 0u);
}

static inline pwm_sync_state *dev_priv(os_pwm_dev *ch)
{
  return (pwm_sync_state *)(uintptr_t)ch->sync_storage;
}

static os_pwm_dev *find_dev_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_pwm_list_lock);
  os_pwm_dev *cur = g_pwm_devs_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          break;
        }
      cur = dev_priv(cur)->next_dev;
    }

  spin_unlock_irqrestore(&g_pwm_list_lock, flags);
  return cur;
}

static os_result lock_active_session(os_pwm handle,
                                     os_pwm_dev **out_ch,
                                     irqstate_t *out_flags)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_pwm_dev *ch;
  pwm_sync_state *priv;
  irqstate_t flags;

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

  priv = dev_priv(ch);
  flags = spin_lock_irqsave(&priv->lock);
  if (!ch->open || ch->closing || ch->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_NOT_FOUND);
    }

  *out_ch = ch;
  *out_flags = flags;
  return OS_RESULT_OK;
}

void os_pwm_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_pwm_list_lock);
  os_pwm_dev *cur = g_pwm_devs_head;

  g_pwm_devs_head = NULL;
  g_next_pwm_slot = 0u;
  spin_unlock_irqrestore(&g_pwm_list_lock, flags);

  while (cur != NULL)
    {
      pwm_sync_state *priv = dev_priv(cur);
      os_pwm_dev *next = priv->next_dev;

      if (cur->initialized)
        {
          if (cur->hw != NULL && cur->hw->ops != NULL)
            {
              if (cur->running && cur->hw->ops->stop != NULL)
                {
                  (void)cur->hw->ops->stop(cur->hw);
                }

              if (cur->open && cur->hw->ops->close != NULL)
                {
                  (void)cur->hw->ops->close(cur->hw);
                }

              if (cur->hw->ops->shutdown != NULL)
                {
                  (void)cur->hw->ops->shutdown(cur->hw);
                }
            }

          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
          cur->closing = false;
          cur->running = false;
          priv->current_period_ns = 0u;
          priv->next_dev = NULL;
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
  irqstate_t flags;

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
      spin_lock_init(&priv->lock);
      ch->generation = 1u;
      ch->initialized = true;
    }

  ch->dev = dev;
  ch->hw = hw;
  ch->config = *fcfg;
  priv->current_period_ns = fcfg->initial_period_ns;

  flags = spin_lock_irqsave(&g_pwm_list_lock);
  if (!ch->registered)
    {
      os_pwm_dev *it = g_pwm_devs_head;
      bool already_linked = false;

      while (it != NULL)
        {
          if (it == ch)
            {
              already_linked = true;
              break;
            }
          it = dev_priv(it)->next_dev;
        }

      if (!already_linked)
        {
          ch->slot_index = g_next_pwm_slot++;
          priv->next_dev = g_pwm_devs_head;
          g_pwm_devs_head = ch;
        }
      ch->registered = true;
    }
  spin_unlock_irqrestore(&g_pwm_list_lock, flags);

  return ch;
}

static os_result pwm_open_device(const os_device_desc *dev, os_pwm *out)
{
  os_pwm_dev *ch;
  pwm_sync_state *priv;
  irqstate_t flags;
  os_result res;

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
  flags = spin_lock_irqsave(&priv->lock);
  if (ch->open || ch->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_BUSY);
    }

  ch->open = true;
  ch->closing = true;
  ch->running = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (ch->hw->ops->open != NULL)
    {
      res = ch->hw->ops->open(ch->hw);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          ch->open = false;
          ch->closing = false;
          ch->running = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  priv->current_period_ns = ch->config.initial_period_ns;
  ch->closing = false;
  if (ch->generation == 0u)
    {
      ch->generation = 1u;
    }
  out->v = os_handle_pack(ch->slot_index, ch->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_pwm_open(const os_pwm_alias *alias, os_pwm *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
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

  return pwm_open_device(dev, out);
}

os_result os_pwm_open_path(const char *path, os_pwm *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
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

  return pwm_open_device(dev, out);
}

os_result os_pwm_open_device(const struct os_device_desc *dev, os_pwm *out)
{
  if (out != NULL)
    {
      out->v = 0u;
    }

  return pwm_open_device(dev, out);
}

os_result os_pwm_close(os_pwm pwm)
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
  flags = spin_lock_irqsave(&priv->lock);
  if (!ch->open || ch->closing || ch->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_NOT_FOUND);
    }

  ch->closing = true;
  if (ch->running)
    {
      stop_res = ch->hw->ops->stop(ch->hw);
      ch->running = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (ch->hw->ops->close != NULL)
    {
      close_res = ch->hw->ops->close(ch->hw);
    }

  flags = spin_lock_irqsave(&priv->lock);
  ch->open = false;
  ch->closing = false;
  ch->running = false;
  ch->generation = os_handle_next_gen(ch->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return stop_res.code != OS_OK ? stop_res : close_res;
}

os_result os_pwm_start(os_pwm pwm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  if (ch->running)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }

  res = ch->hw->ops->start(ch->hw);
  if (res.code == OS_OK)
    {
      ch->running = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_stop(os_pwm pwm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  if (!ch->running)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }

  res = ch->hw->ops->stop(ch->hw);
  if (res.code == OS_OK)
    {
      ch->running = false;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_set_duty_ppm(os_pwm pwm, uint32_t duty_ppm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  if (duty_ppm > OS_PWM_DUTY_PPM_MAX)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  res = ch->hw->ops->set_duty_ppm(ch->hw, duty_ppm);
  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_set_pulse_ns(os_pwm pwm, uint64_t pulse_ns)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  if (priv->current_period_ns > 0u && pulse_ns > priv->current_period_ns)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  res = ch->hw->ops->set_pulse_ns(ch->hw, pulse_ns);
  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_set_period_duty(os_pwm pwm,
                                 uint64_t period_ns,
                                 uint32_t duty_ppm)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  if (period_ns == 0u || duty_ppm > OS_PWM_DUTY_PPM_MAX)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  if (!ch->config.period_mutable)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_PERMISSION_DENIED);
    }

  if (ch->hw->ops->set_period_duty == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_UNSUPPORTED);
    }

  res = ch->hw->ops->set_period_duty(ch->hw, period_ns, duty_ppm);
  if (res.code == OS_OK)
    {
      priv->current_period_ns = period_ns;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_set_period_pulse(os_pwm pwm,
                                  uint64_t period_ns,
                                  uint64_t pulse_ns)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  if (period_ns == 0u || pulse_ns > period_ns)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  if (!ch->config.period_mutable)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_PERMISSION_DENIED);
    }

  if (ch->hw->ops->set_period_pulse == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return pwm_res(OS_UNSUPPORTED);
    }

  res = ch->hw->ops->set_period_pulse(ch->hw, period_ns, pulse_ns);
  if (res.code == OS_OK)
    {
      priv->current_period_ns = period_ns;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_get_info(os_pwm pwm, os_pwm_info *out)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  if (out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  res = ch->hw->ops->get_info(ch->hw, out);
  if (res.code == OS_OK)
    {
      out->polarity       = ch->config.polarity;
      out->idle_level     = ch->config.idle_level;
      out->period_mutable = ch->config.period_mutable;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_pwm_get_state(os_pwm pwm, os_pwm_state *out)
{
  os_pwm_dev *ch = NULL;
  pwm_sync_state *priv;
  irqstate_t flags = 0;
  os_result res;

  if (out == NULL)
    {
      return pwm_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(lock_active_session(pwm, &ch, &flags));
  priv = dev_priv(ch);

  res = ch->hw->ops->get_state(ch->hw, out);
  if (res.code == OS_OK)
    {
      out->running = ch->running;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}
