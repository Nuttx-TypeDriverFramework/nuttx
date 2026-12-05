#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <limits.h>
#include <nuttx/typed/adc.h>
#include <nuttx/typed/backend/adc.h>
#include <nuttx/typed/backend/adc_storage.h>
#include <nuttx/typed/platform.h>
#include <string.h>

typedef struct adc_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} adc_close_waiter;

typedef struct adc_sync_priv
{
  spinlock_t        lock;
  adc_close_waiter *close_waiter;
  os_adc_dev       *next_dev;
} adc_sync_priv;

_Static_assert(sizeof(adc_sync_priv) <=
               sizeof(((struct os_adc_dev *)0)->sync_storage),
               "os_adc_dev.sync_storage too small for adc_sync_priv");
_Static_assert(_Alignof(adc_sync_priv) <= _Alignof(uint64_t),
               "os_adc_dev.sync_storage alignment mismatch");

static spinlock_t g_adc_list_lock = SP_UNLOCKED;
static os_adc_dev *g_adc_devs_head;
static uint16_t g_next_adc_slot;

static inline os_result adc_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_ADC, 0u, 0u);
}

static inline adc_sync_priv *dev_priv(os_adc_dev *ch)
{
  return (adc_sync_priv *)(uintptr_t)ch->sync_storage;
}

static os_adc_dev *find_dev_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_adc_list_lock);
  os_adc_dev *cur = g_adc_devs_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          break;
        }
      cur = dev_priv(cur)->next_dev;
    }

  spin_unlock_irqrestore(&g_adc_list_lock, flags);
  return cur;
}

static os_result acquire_session_op(os_adc handle, os_adc_dev **out_ch)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_dev *ch;
  adc_sync_priv *priv;
  irqstate_t flags;

  *out_ch = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return adc_res(OS_NOT_FOUND);
    }

  ch = find_dev_by_slot(slot);
  if (ch == NULL || !ch->initialized)
    {
      return adc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(ch);
  flags = spin_lock_irqsave(&priv->lock);
  if (!ch->open || ch->closing || ch->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_res(OS_NOT_FOUND);
    }

  ch->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  *out_ch = ch;
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_dev *ch)
{
  adc_sync_priv *priv = dev_priv(ch);
  adc_close_waiter *wake_cw = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (ch->active_ops > 0u)
    {
      ch->active_ops--;
    }

  if (ch->closing && ch->active_ops == 0u && priv->close_waiter != NULL)
    {
      wake_cw = priv->close_waiter;
      priv->close_waiter = NULL;
      wake_cw->poster_claiming = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_cw != NULL)
    {
      (void)nxsem_post(&wake_cw->sem);
    }
}

void os_adc_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_adc_list_lock);
  os_adc_dev *cur = g_adc_devs_head;

  g_adc_devs_head = NULL;
  g_next_adc_slot = 0u;
  spin_unlock_irqrestore(&g_adc_list_lock, flags);

  while (cur != NULL)
    {
      adc_sync_priv *priv = dev_priv(cur);
      os_adc_dev *next = priv->next_dev;

      if (cur->initialized)
        {
          if (cur->hw != NULL && cur->hw->ops != NULL)
            {
              if (cur->open && cur->hw->ops->close != NULL)
                {
                  (void)cur->hw->ops->close(cur->hw, OS_DEADLINE_IMMEDIATE);
                }

              if (cur->hw->ops->shutdown != NULL)
                {
                  (void)cur->hw->ops->shutdown(cur->hw);
                }
            }

          priv->close_waiter = NULL;
          priv->next_dev = NULL;
          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
          cur->closing = false;
          cur->active_ops = 0u;
          cur->abort_seq = 0u;
          cur->sample_count = 0u;
          cur->error_count = 0u;
        }

      cur = next;
    }
}

os_adc_dev *os_adc_backend_register(const os_device_desc *dev,
                                    os_adc_backend *hw)
{
  os_adc_dev *ch;
  const os_adc_family_config_t *fcfg;
  const os_adc_backend_ops *ops;
  adc_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_ADC || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->sample == NULL)
    {
      return NULL;
    }

  fcfg = (const os_adc_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 32u ||
      fcfg->group_channel_count == 0u ||
      fcfg->full_scale_code == 0u ||
      fcfg->vref_uv == 0u)
    {
      return NULL;
    }

  if (fcfg->input_mode != OS_ADC_INPUT_SINGLE_ENDED &&
      fcfg->input_mode != OS_ADC_INPUT_DIFFERENTIAL)
    {
      return NULL;
    }

  if (fcfg->internal_kind > OS_ADC_INTERNAL_VBAT_DIV4)
    {
      return NULL;
    }

  ch = (os_adc_dev *)(uintptr_t)dev->runtime;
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

  flags = spin_lock_irqsave(&g_adc_list_lock);
  if (!ch->registered)
    {
      os_adc_dev *it = g_adc_devs_head;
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
          ch->slot_index = g_next_adc_slot++;
          priv->next_dev = g_adc_devs_head;
          g_adc_devs_head = ch;
        }
      ch->registered = true;
    }
  spin_unlock_irqrestore(&g_adc_list_lock, flags);

  return ch;
}

static os_result adc_open_device(const os_device_desc *dev, os_adc *out)
{
  os_adc_dev *ch;
  adc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (dev == NULL || out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_ADC)
    {
      return adc_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return adc_res(OS_UNAVAILABLE);
    }

  ch = (os_adc_dev *)(uintptr_t)dev->runtime;
  if (!ch->initialized || !ch->registered ||
      ch->hw == NULL || ch->hw->ops == NULL)
    {
      return adc_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(ch);
  flags = spin_lock_irqsave(&priv->lock);
  if (ch->open || ch->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_res(OS_BUSY);
    }

  ch->open = true;
  ch->closing = true;
  ch->active_ops = 0u;
  ch->abort_seq = 0u;
  ch->sample_count = 0u;
  ch->error_count = 0u;
  priv->close_waiter = NULL;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (ch->hw->ops->open != NULL)
    {
      res = ch->hw->ops->open(ch->hw);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          ch->open = false;
          ch->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  ch->closing = false;
  if (ch->generation == 0u)
    {
      ch->generation = 1u;
    }
  out->v = os_handle_pack(ch->slot_index, ch->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_adc_open(const os_adc_alias *alias, os_adc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_ADC, &dev);
  if (res.code != OS_OK)
    {
      return adc_res(res.code);
    }

  return adc_open_device(dev, out);
}

os_result os_adc_open_path(const char *path, os_adc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_ADC, &dev);
  if (res.code != OS_OK)
    {
      return adc_res(res.code);
    }

  return adc_open_device(dev, out);
}

os_result os_adc_close(os_adc adc, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_dev *ch;
  adc_sync_priv *priv;
  adc_close_waiter cw;
  bool cw_armed = false;
  bool need_wait = false;
  irqstate_t flags;
  os_result close_res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(adc.v, &slot, &gen))
    {
      return adc_res(OS_NOT_FOUND);
    }

  ch = find_dev_by_slot(slot);
  if (ch == NULL || !ch->initialized)
    {
      return adc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(ch);
  flags = spin_lock_irqsave(&priv->lock);
  if (!ch->open || ch->closing || ch->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_res(OS_NOT_FOUND);
    }

  ch->closing = true;
  ch->abort_seq++;
  need_wait = (ch->active_ops > 0u);
  if (need_wait)
    {
      memset(&cw, 0, sizeof(cw));
      (void)nxsem_init(&cw.sem, 0, 0);
      priv->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (need_wait && ch->hw->ops->abort != NULL)
    {
      (void)ch->hw->ops->abort(ch->hw);
    }

  if (cw_armed)
    {
      for (;;)
        {
          os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                      deadline,
                                                      OS_DOMAIN_ADC);
          bool claimed;

          flags = spin_lock_irqsave(&priv->lock);
          claimed = cw.poster_claiming;
          if (!claimed)
            {
              need_wait = (ch->active_ops > 0u);
              if (need_wait && wres.code == OS_OK)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
                  continue;
                }
              if (priv->close_waiter == &cw)
                {
                  priv->close_waiter = NULL;
                }
              if (need_wait)
                {
                  ch->closing = false;
                }
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_destroy(&cw.sem);
              if (need_wait)
                {
                  return adc_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          /* Poster already detached cw and will post cw.sem outside the lock:
           * drain that post before destroying stack-resident cw.sem.
           */
          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_ADC);
            }
          (void)nxsem_destroy(&cw.sem);
          break;
        }
    }

  if (ch->hw->ops->close != NULL)
    {
      close_res = ch->hw->ops->close(ch->hw, deadline);
    }

  flags = spin_lock_irqsave(&priv->lock);
  ch->open = false;
  ch->closing = false;
  ch->generation = os_handle_next_gen(ch->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return close_res;
}

os_result os_adc_get_info(os_adc adc, os_adc_info *out)
{
  os_adc_dev *ch = NULL;

  if (out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(adc, &ch));

  out->resolution_bits     = ch->config.resolution_bits;
  out->group_channel_count = ch->config.group_channel_count;
  out->input_mode          = ch->config.input_mode;
  out->internal_kind       = ch->config.internal_kind;
  out->full_scale_code     = ch->config.full_scale_code;
  out->vref_uv             = ch->config.vref_uv;

  release_session_op(ch);
  return OS_RESULT_OK;
}

os_result os_adc_get_state(os_adc adc, os_adc_state *out)
{
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  irqstate_t flags;
  bool calibrated = false;
  os_result res = OS_RESULT_OK;

  if (out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(adc, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->lock);
  out->sample_count = ch->sample_count;
  out->error_count  = ch->error_count;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (ch->hw->ops->get_calibrated != NULL)
    {
      res = ch->hw->ops->get_calibrated(ch->hw, &calibrated);
      if (res.code == OS_OK)
        {
          out->calibrated = calibrated;
        }
    }

  release_session_op(ch);
  return res;
}

os_result os_adc_abort(os_adc adc)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_dev *ch;
  adc_sync_priv *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (!os_handle_unpack(adc.v, &slot, &gen))
    {
      return adc_res(OS_NOT_FOUND);
    }

  ch = find_dev_by_slot(slot);
  if (ch == NULL || !ch->initialized)
    {
      return adc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(ch);
  flags = spin_lock_irqsave(&priv->lock);
  if (!ch->open || ch->closing || ch->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_res(OS_NOT_FOUND);
    }

  ch->abort_seq++;
  ch->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (ch->hw->ops->abort != NULL)
    {
      res = ch->hw->ops->abort(ch->hw);
    }

  release_session_op(ch);
  return res;
}

static os_result adc_do_sample(os_adc_dev *ch,
                               int32_t *out_raw,
                               uint32_t count,
                               os_deadline deadline)
{
  adc_sync_priv *priv = dev_priv(ch);
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->lock);
  if (ch->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_res(OS_CANCELLED);
    }
  start_abort_seq = ch->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = ch->hw->ops->sample(ch->hw, out_raw, count, deadline);

  flags = spin_lock_irqsave(&priv->lock);
  if (res.code == OS_OK)
    {
      ch->sample_count++;
    }
  else
    {
      if (ch->closing || ch->abort_seq != start_abort_seq)
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  return res;
}

os_result os_adc_read_raw(os_adc adc, int32_t *out_raw, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_raw == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, &ch));
  if (ch->config.group_channel_count != 1u)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  res = adc_do_sample(ch, out_raw, 1u, deadline);
  release_session_op(ch);
  return res;
}

os_result os_adc_read_uv(os_adc adc, int32_t *out_uv, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  int32_t raw = 0;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_uv == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, &ch));
  if (ch->config.group_channel_count != 1u)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  if (ch->config.full_scale_code == 0u)
    {
      release_session_op(ch);
      return adc_res(OS_CONFIG_CONFLICT);
    }

  res = adc_do_sample(ch, &raw, 1u, deadline);
  if (res.code == OS_OK)
    {
      int64_t num = (int64_t)raw * (int64_t)ch->config.vref_uv;
      int64_t uv;

      if (ch->config.input_mode == OS_ADC_INPUT_DIFFERENTIAL)
        {
          num *= INT64_C(2);
        }

      uv = num / (int64_t)ch->config.full_scale_code;
      if (uv > (int64_t)INT32_MAX)
        {
          uv = (int64_t)INT32_MAX;
        }
      else if (uv < (int64_t)INT32_MIN)
        {
          uv = (int64_t)INT32_MIN;
        }

      *out_uv = (int32_t)uv;
    }

  release_session_op(ch);
  return res;
}

os_result os_adc_sample_group_raw(os_adc adc,
                                  int32_t *out_raw,
                                  uint32_t count,
                                  os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_raw == NULL || count == 0u)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, &ch));
  if (count != (uint32_t)ch->config.group_channel_count)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  res = adc_do_sample(ch, out_raw, count, deadline);
  release_session_op(ch);
  return res;
}

os_result os_adc_read_vref_uv(os_adc vrefint_adc,
                              uint32_t *out_vref_uv,
                              os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  int32_t raw = 0;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_vref_uv == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(vrefint_adc, &ch));
  if (ch->config.internal_kind != OS_ADC_INTERNAL_VREFINT ||
      ch->hw->ops->calc_vref_uv == NULL)
    {
      release_session_op(ch);
      return adc_res(OS_UNSUPPORTED);
    }

  if (ch->config.group_channel_count != 1u)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  res = adc_do_sample(ch, &raw, 1u, deadline);
  if (res.code == OS_OK)
    {
      res = ch->hw->ops->calc_vref_uv(ch->hw, raw, out_vref_uv);
      if (res.code != OS_OK)
        {
          irqstate_t flags;
          priv = dev_priv(ch);
          flags = spin_lock_irqsave(&priv->lock);
          ch->error_count++;
          spin_unlock_irqrestore(&priv->lock, flags);
        }
    }

  release_session_op(ch);
  return res;
}

os_result os_adc_read_temp_mc(os_adc temp_adc,
                              uint32_t vref_uv,
                              int32_t *out_mc,
                              os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  int32_t raw = 0;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_mc == NULL || vref_uv == 0u)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(temp_adc, &ch));
  if (ch->config.internal_kind != OS_ADC_INTERNAL_TEMP_SENSOR ||
      ch->hw->ops->calc_temp_mc == NULL)
    {
      release_session_op(ch);
      return adc_res(OS_UNSUPPORTED);
    }

  if (ch->config.group_channel_count != 1u)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  res = adc_do_sample(ch, &raw, 1u, deadline);
  if (res.code == OS_OK)
    {
      res = ch->hw->ops->calc_temp_mc(ch->hw, raw, vref_uv, out_mc);
      if (res.code != OS_OK)
        {
          irqstate_t flags;
          priv = dev_priv(ch);
          flags = spin_lock_irqsave(&priv->lock);
          ch->error_count++;
          spin_unlock_irqrestore(&priv->lock, flags);
        }
    }

  release_session_op(ch);
  return res;
}

os_result os_adc_calibrate(os_adc adc, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(adc, &ch));
  if (ch->hw->ops->calibrate == NULL)
    {
      release_session_op(ch);
      return adc_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(ch);
  flags = spin_lock_irqsave(&priv->lock);
  if (ch->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(ch);
      return adc_res(OS_CANCELLED);
    }
  start_abort_seq = ch->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = ch->hw->ops->calibrate(ch->hw, deadline);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (ch->closing || ch->abort_seq != start_abort_seq)
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  release_session_op(ch);
  return res;
}
