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

typedef struct adc_sync_priv
{
  os_typed_reg_node reg_node;
  os_typed_session  session;
  os_typed_pi_lock  op_lock;
} adc_sync_priv;

_Static_assert(sizeof(adc_sync_priv) <=
               sizeof(((struct os_adc_dev *)0)->sync_storage),
               "os_adc_dev.sync_storage too small for adc_sync_priv");
_Static_assert(_Alignof(adc_sync_priv) <= _Alignof(uint64_t),
               "os_adc_dev.sync_storage alignment mismatch");

static os_typed_registry g_adc_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result adc_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_ADC, 0u, 0u);
}

static inline adc_sync_priv *dev_priv(os_adc_dev *ch)
{
  return (adc_sync_priv *)(uintptr_t)ch->sync_storage;
}

static inline os_adc_dev *adc_from_reg_node(os_typed_reg_node *node)
{
  adc_sync_priv *priv = OS_CONTAINER_OF(node, adc_sync_priv, reg_node);
  return (os_adc_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_adc_dev, sync_storage));
}

static os_adc_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_adc_reg, slot);
  return node != NULL ? adc_from_reg_node(node) : NULL;
}

static os_result acquire_session_op(os_adc handle,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_adc_dev **out_ch)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_dev *ch;
  os_result res;

  *out_ch = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return adc_res(OS_NOT_FOUND);
    }

  ch = find_dev_by_slot(slot);
  if (ch == NULL || !ch->initialized)
    {
      return adc_res(OS_NOT_FOUND);
    }

  res = os_typed_session_acquire_op(&dev_priv(ch)->session,
                                    handle.v,
                                    OS_DOMAIN_ADC,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_ch = ch;
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_dev *ch)
{
  os_typed_session_release_op(&dev_priv(ch)->session);
}

void os_adc_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_adc_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_adc_dev *ch = adc_from_reg_node(cur);
      adc_sync_priv *priv = dev_priv(ch);

      cur->next = NULL;
      cur->slot = 0u;

      if (ch->initialized)
        {
          irqstate_t flags;
          bool has_active_ops;
          bool was_open;
          bool op_locked;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          has_active_ops = (priv->session.active_ops > 0u);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (has_active_ops && ch->hw != NULL && ch->hw->ops != NULL &&
              ch->hw->ops->abort != NULL)
            {
              (void)ch->hw->ops->abort(ch->hw);
            }

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_ADC);

          op_locked =
            os_typed_pi_lock_acquire(&priv->op_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_ADC).code == OS_OK;

          flags = spin_lock_irqsave(&priv->session.lock);
          was_open = priv->session.open;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (ch->hw != NULL && ch->hw->ops != NULL)
            {
              if (was_open && ch->hw->ops->close != NULL)
                {
                  (void)ch->hw->ops->close(ch->hw, OS_DEADLINE_IMMEDIATE);
                }

              if (ch->hw->ops->shutdown != NULL)
                {
                  (void)ch->hw->ops->shutdown(ch->hw);
                }
            }

          if (op_locked)
            {
              os_typed_pi_lock_release(&priv->op_lock);
            }

          os_typed_pi_lock_destroy(&priv->op_lock);
          os_typed_session_destroy(&priv->session);
          ch->initialized = false;
          ch->registered = false;
          ch->sample_count = 0u;
          ch->error_count = 0u;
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
  bool newly_init = false;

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
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      if (os_typed_pi_lock_init(&priv->op_lock).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      ch->initialized = true;
      newly_init = true;
    }

  ch->dev = dev;
  ch->hw = hw;
  ch->config = *fcfg;

  if (!ch->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_adc_reg, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              os_typed_pi_lock_destroy(&priv->op_lock);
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

os_result os_adc_open_device(const struct os_device_desc *dev, os_adc *out)
{
  os_adc_dev *ch;
  adc_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_INVALID;
    }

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
  OS_TRY(os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_ADC));

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  ch->sample_count = 0u;
  ch->error_count = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (ch->hw->ops->open != NULL)
    {
      res = ch->hw->ops->open(ch->hw);
      if (res.code != OS_OK)
        {
          os_typed_session_finish_close(&priv->session);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  out->v = handle_u32;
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

  return os_adc_open_device(dev, out);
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

  return os_adc_open_device(dev, out);
}

os_result os_adc_close(os_adc adc, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_dev *ch;
  adc_sync_priv *priv;
  bool has_active_ops;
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
  OS_TRY(os_typed_session_begin_close(&priv->session, adc.v, OS_DOMAIN_ADC));

  flags = spin_lock_irqsave(&priv->session.lock);
  has_active_ops = (priv->session.active_ops > 0u);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (has_active_ops && ch->hw->ops->abort != NULL)
    {
      (void)ch->hw->ops->abort(ch->hw);
    }

  OS_TRY(os_typed_session_wait_quiesce(&priv->session, deadline,
                                       OS_DOMAIN_ADC));

  if (ch->hw->ops->close != NULL)
    {
      close_res = ch->hw->ops->close(ch->hw, deadline);
    }

  os_typed_session_finish_close(&priv->session);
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
  OS_TRY(acquire_session_op(adc, true, NULL, &ch));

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
  OS_TRY(acquire_session_op(adc, true, NULL, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->session.lock);
  out->sample_count = ch->sample_count;
  out->error_count  = ch->error_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  OS_TRY(acquire_session_op(adc, true, NULL, &ch));
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.abort_seq++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
                               uint32_t start_abort_seq,
                               os_deadline deadline)
{
  adc_sync_priv *priv = dev_priv(ch);
  irqstate_t flags;
  os_result res;

  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_ADC);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->op_lock);
      return adc_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = ch->hw->ops->sample(ch->hw, out_raw, count, deadline);
  os_typed_pi_lock_release(&priv->op_lock);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (res.code == OS_OK)
    {
      ch->sample_count++;
    }
  else
    {
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return res;
}

os_result os_adc_read_raw(os_adc adc, int32_t *out_raw, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_raw == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
  if (ch->config.group_channel_count != 1u)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  res = adc_do_sample(ch, out_raw, 1u, start_abort_seq, deadline);
  release_session_op(ch);
  return res;
}

os_result os_adc_read_uv(os_adc adc, int32_t *out_uv, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  uint32_t start_abort_seq = 0u;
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

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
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

  res = adc_do_sample(ch, &raw, 1u, start_abort_seq, deadline);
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
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_raw == NULL || count == 0u)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
  if (count != (uint32_t)ch->config.group_channel_count)
    {
      release_session_op(ch);
      return adc_res(OS_INVALID_ARGUMENT);
    }

  res = adc_do_sample(ch, out_raw, count, start_abort_seq, deadline);
  release_session_op(ch);
  return res;
}

os_result os_adc_read_vref_uv(os_adc vrefint_adc,
                              uint32_t *out_vref_uv,
                              os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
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

  OS_TRY(acquire_session_op(vrefint_adc, false, &start_abort_seq, &ch));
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

  res = adc_do_sample(ch, &raw, 1u, start_abort_seq, deadline);
  if (res.code == OS_OK)
    {
      res = ch->hw->ops->calc_vref_uv(ch->hw, raw, out_vref_uv);
      if (res.code != OS_OK)
        {
          irqstate_t flags;
          priv = dev_priv(ch);
          flags = spin_lock_irqsave(&priv->session.lock);
          ch->error_count++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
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
  uint32_t start_abort_seq = 0u;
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

  OS_TRY(acquire_session_op(temp_adc, false, &start_abort_seq, &ch));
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

  res = adc_do_sample(ch, &raw, 1u, start_abort_seq, deadline);
  if (res.code == OS_OK)
    {
      res = ch->hw->ops->calc_temp_mc(ch->hw, raw, vref_uv, out_mc);
      if (res.code != OS_OK)
        {
          irqstate_t flags;
          priv = dev_priv(ch);
          flags = spin_lock_irqsave(&priv->session.lock);
          ch->error_count++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
    }

  release_session_op(ch);
  return res;
}

os_result os_adc_calibrate(os_adc adc, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  adc_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
  if (ch->hw->ops->calibrate == NULL)
    {
      release_session_op(ch);
      return adc_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(ch);
  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_ADC);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(ch);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->op_lock);
      release_session_op(ch);
      return adc_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = ch->hw->ops->calibrate(ch->hw, deadline);
  os_typed_pi_lock_release(&priv->op_lock);

  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  release_session_op(ch);
  return res;
}
