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
  os_typed_dev_sync sync;
  os_typed_pi_lock  op_lock;
  bool              lock_ready;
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

static inline os_adc_dev *adc_from_sync(os_typed_dev_sync *sync)
{
  adc_sync_priv *priv = OS_CONTAINER_OF(sync, adc_sync_priv, sync);
  return (os_adc_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_adc_dev, sync_storage));
}

static os_result acquire_session_op(os_adc handle,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_adc_dev **out_ch)
{
  os_typed_dev_sync *sync = NULL;

  *out_ch = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_acquire_op(&g_adc_reg, handle.v, OS_DOMAIN_ADC,
                                 allow_isr, false, out_abort_seq, &sync));
  *out_ch = adc_from_sync(sync);
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_dev *ch)
{
  os_typed_session_release_op(&dev_priv(ch)->sync.session);
}

static void adc_inc_error(os_adc_dev *ch)
{
  os_typed_session *sess = &dev_priv(ch)->sync.session;
  irqstate_t flags = spin_lock_irqsave(&sess->lock);

  ch->error_count++;
  spin_unlock_irqrestore(&sess->lock, flags);
}

/* Exact truncating conversion raw * vref_uv * (diff ? 2 : 1) / full_scale,
 * clamped to [INT32_MIN, INT32_MAX] without signed overflow or __int128.
 * Max prod = 2^31 * (2^32 - 1) < 2^63; full_scale >= 1 enforced at register.
 */
static int32_t adc_raw_to_uv(int32_t raw,
                             uint32_t vref_uv,
                             uint32_t full_scale,
                             bool differential)
{
  bool neg = (raw < 0);
  uint64_t mag_raw = neg ? (uint64_t)(-(int64_t)raw) : (uint64_t)raw;
  uint64_t prod = mag_raw * (uint64_t)vref_uv;
  uint64_t fs = (uint64_t)full_scale;
  uint64_t mag_uv = prod / fs;

  if (differential)
    {
      uint64_t rem = prod % fs;
      mag_uv = (mag_uv * UINT64_C(2)) + ((rem * UINT64_C(2)) / fs);
    }

  if (neg)
    {
      const uint64_t min_mag = (uint64_t)INT32_MAX + UINT64_C(1);
      if (mag_uv >= min_mag)
        {
          return INT32_MIN;
        }
      return -(int32_t)mag_uv;
    }

  if (mag_uv >= (uint64_t)INT32_MAX)
    {
      return INT32_MAX;
    }

  return (int32_t)mag_uv;
}

static void adc_reset_pass2(os_typed_dev_sync *sync)
{
  os_adc_dev *ch = adc_from_sync(sync);
  adc_sync_priv *priv = dev_priv(ch);
  os_typed_session_state st;
  irqstate_t flags;
  bool should_abort;
  bool was_open;

  if (!__atomic_load_n(&ch->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  /* Never invoke ops->abort() during OPENING (open() in flight) or CLOSING
   * (os_adc_close() already aborted active ops and may enter ops->close()).
   */
  flags = spin_lock_irqsave(&sync->session.lock);
  st = os_typed_session_state_locked(&sync->session);
  should_abort = (st == OS_TYPED_SESS_OPEN) &&
                 (sync->session.active_ops > 0u);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (should_abort && ch->hw->ops->abort != NULL)
    {
      (void)ch->hw->ops->abort(ch->hw);
    }

  os_typed_session_wait_quiesce_force(&sync->session);

  os_typed_pi_lock_acquire_force(&priv->op_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_has_handle_locked(&sync->session);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (was_open && ch->hw->ops->close != NULL)
    {
      (void)ch->hw->ops->close(ch->hw, OS_DEADLINE_IMMEDIATE);
    }

  if (ch->hw->ops->shutdown != NULL)
    {
      (void)ch->hw->ops->shutdown(ch->hw);
    }

  os_typed_pi_lock_release(&priv->op_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  __atomic_store_n(&ch->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_pi_lock_destroy(&priv->op_lock);
  os_typed_session_destroy(&sync->session);
  memset(ch, 0, offsetof(struct os_adc_dev, initialized));
}

void os_adc_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_adc_reg, NULL, NULL, adc_reset_pass2);
}

os_adc_dev *os_adc_backend_register(const os_device_desc *dev,
                                    os_adc_backend *hw)
{
  os_adc_dev *ch;
  const os_adc_family_config_t *fcfg;
  adc_sync_priv *priv;
  irqstate_t rflags;
  irqstate_t sflags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_ADC || hw == NULL || hw->ops == NULL ||
      hw->ops->sample == NULL)
    {
      return NULL;
    }

  fcfg = (const os_adc_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 32u ||
      fcfg->group_channel_count == 0u ||
      fcfg->full_scale_code == 0u ||
      fcfg->vref_uv == 0u ||
      (fcfg->input_mode != OS_ADC_INPUT_SINGLE_ENDED &&
       fcfg->input_mode != OS_ADC_INPUT_DIFFERENTIAL) ||
      fcfg->internal_kind > OS_ADC_INTERNAL_VBAT_DIV4)
    {
      return NULL;
    }

  ch = (os_adc_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(ch);

  rflags = spin_lock_irqsave(&g_adc_reg.lock);
  if (g_adc_reg.resetting)
    {
      spin_unlock_irqrestore(&g_adc_reg.lock, rflags);
      return NULL;
    }

  if (__atomic_load_n(&ch->initialized, __ATOMIC_ACQUIRE))
    {
      bool in_reg = priv->sync.reg_node.slot != 0u &&
                    os_typed_reg_find_locked(&g_adc_reg,
                                             priv->sync.reg_node.slot) ==
                      &priv->sync.reg_node;
      if (!in_reg)
        {
          spin_unlock_irqrestore(&g_adc_reg.lock, rflags);
          return NULL;
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_adc_reg.lock, rflags);
          return NULL;
        }

      ch->hw = hw;
      ch->config = *fcfg;
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_adc_reg.lock, rflags);
      return ch;
    }

  memset(ch, 0, offsetof(struct os_adc_dev, initialized));
  priv->sync.reg_node.next = NULL;
  priv->sync.reg_node.slot = 0u;
  if (!priv->lock_ready)
    {
      (void)os_typed_session_init(&priv->sync.session, 0u);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      priv->lock_ready = true;
    }
  else
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      os_typed_session_reinit_locked(&priv->sync.session, 0u);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }

  __atomic_store_n(&ch->initialized, true, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_adc_reg.lock, rflags);

  if (os_typed_pi_lock_init(&priv->op_lock).code != OS_OK)
    {
      goto fail_unclaim;
    }

  ch->hw = hw;
  ch->config = *fcfg;

  if (os_typed_reg_publish(&g_adc_reg, &priv->sync, NULL,
                           OS_DOMAIN_ADC).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->op_lock);
      goto fail_unclaim;
    }

  return ch;

fail_unclaim:
  os_typed_session_destroy(&priv->sync.session);
  rflags = spin_lock_irqsave(&g_adc_reg.lock);
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  __atomic_store_n(&ch->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_adc_reg.lock, rflags);
  return NULL;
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

  if (os_typed_in_bad_thread_context())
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
  priv = dev_priv(ch);

  res = os_typed_reg_begin_open(&g_adc_reg, &priv->sync, OS_DOMAIN_ADC,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? adc_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  ch->sample_count = 0u;
  ch->error_count = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (ch->hw->ops->open != NULL)
    {
      res = os_typed_norm_res(ch->hw->ops->open(ch->hw), OS_DOMAIN_ADC);
      if (res.code != OS_OK)
        {
          os_typed_session_abort_open(&priv->sync.session);
          return res;
        }
    }

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      if (ch->hw->ops->close != NULL)
        {
          (void)ch->hw->ops->close(ch->hw, OS_DEADLINE_IMMEDIATE);
        }

      os_typed_session_abort_open(&priv->sync.session);
      return adc_res(OS_UNAVAILABLE);
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_adc_open(const os_adc_alias *alias, os_adc *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_ADC_INVALID;
    }

  if (alias == NULL || out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_ADC, OS_DOMAIN_ADC, &dev));
  return os_adc_open_device(dev, out);
}

os_result os_adc_open_path(const char *path, os_adc *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_ADC_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_ADC,
                                       OS_DOMAIN_ADC, &dev));
  return os_adc_open_device(dev, out);
}

os_result os_adc_close(os_adc adc, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_adc_dev *ch;
  adc_sync_priv *priv;
  bool has_active_ops;
  irqstate_t flags;
  os_result close_res = OS_RESULT_OK;

  if (os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_adc_reg, adc.v, OS_DOMAIN_ADC,
                                  NULL, &sync));
  ch = adc_from_sync(sync);
  priv = dev_priv(ch);

  flags = spin_lock_irqsave(&sync->session.lock);
  has_active_ops = (sync->session.active_ops > 0u);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (has_active_ops && ch->hw->ops->abort != NULL)
    {
      (void)ch->hw->ops->abort(ch->hw);
    }

  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_ADC));

  os_typed_pi_lock_acquire_force(&priv->op_lock);
  if (ch->hw->ops->close != NULL)
    {
      close_res = os_typed_norm_res(ch->hw->ops->close(ch->hw, deadline),
                                    OS_DOMAIN_ADC);
    }
  os_typed_pi_lock_release(&priv->op_lock);

  os_typed_session_finish_close(&sync->session);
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->sample_count = ch->sample_count;
  out->error_count  = ch->error_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (ch->hw->ops->get_calibrated != NULL)
    {
      res = os_typed_norm_res(
        ch->hw->ops->get_calibrated(ch->hw, &calibrated), OS_DOMAIN_ADC);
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (ch->hw->ops->abort != NULL)
    {
      res = os_typed_norm_res(ch->hw->ops->abort(ch->hw), OS_DOMAIN_ADC);
    }

  release_session_op(ch);
  return res;
}

static os_result adc_run_op(os_adc_dev *ch,
                            int32_t *out_raw,
                            uint32_t count,
                            uint32_t start_abort_seq,
                            os_deadline deadline,
                            bool is_calibrate)
{
  adc_sync_priv *priv = dev_priv(ch);
  os_typed_session *sess = &priv->sync.session;
  irqstate_t flags;
  os_result res;

  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_ADC);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&sess->lock);
      if (os_typed_session_is_aborted_locked(sess, start_abort_seq))
        {
          ch->error_count++;
          spin_unlock_irqrestore(&sess->lock, flags);
          os_typed_pi_lock_release(&priv->op_lock);
          return adc_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&sess->lock, flags);

      res = is_calibrate
              ? ch->hw->ops->calibrate(ch->hw, deadline)
              : ch->hw->ops->sample(ch->hw, out_raw, count, deadline);
      res = os_typed_norm_res(res, OS_DOMAIN_ADC);
      os_typed_pi_lock_release(&priv->op_lock);
    }

  flags = spin_lock_irqsave(&sess->lock);
  if (res.code == OS_OK)
    {
      if (!is_calibrate)
        {
          ch->sample_count++;
        }
    }
  else
    {
      if (os_typed_session_is_aborted_locked(sess, start_abort_seq))
        {
          res = adc_res(OS_CANCELLED);
        }
      ch->error_count++;
    }
  spin_unlock_irqrestore(&sess->lock, flags);
  return res;
}

static os_result adc_sample_single(os_adc_dev *ch,
                                   uint32_t start_abort_seq,
                                   int32_t *out_raw,
                                   os_deadline deadline)
{
  if (ch->config.group_channel_count != 1u)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  return adc_run_op(ch, out_raw, 1u, start_abort_seq, deadline, false);
}

os_result os_adc_read_raw(os_adc adc, int32_t *out_raw, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_raw == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
  res = adc_sample_single(ch, start_abort_seq, out_raw, deadline);
  release_session_op(ch);
  return res;
}

os_result os_adc_read_uv(os_adc adc, int32_t *out_uv, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  uint32_t start_abort_seq = 0u;
  int32_t raw = 0;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  if (out_uv == NULL)
    {
      return adc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
  res = adc_sample_single(ch, start_abort_seq, &raw, deadline);
  if (res.code == OS_OK)
    {
      *out_uv = adc_raw_to_uv(
        raw, ch->config.vref_uv, ch->config.full_scale_code,
        ch->config.input_mode == OS_ADC_INPUT_DIFFERENTIAL);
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

  if (os_typed_in_bad_thread_context())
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

  res = adc_run_op(ch, out_raw, count, start_abort_seq, deadline, false);
  release_session_op(ch);
  return res;
}

os_result os_adc_read_vref_uv(os_adc vrefint_adc,
                              uint32_t *out_vref_uv,
                              os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  uint32_t start_abort_seq = 0u;
  int32_t raw = 0;
  os_result res;

  if (os_typed_in_bad_thread_context())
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
      res = adc_res(OS_UNSUPPORTED);
    }
  else
    {
      res = adc_sample_single(ch, start_abort_seq, &raw, deadline);
      if (res.code == OS_OK)
        {
          res = os_typed_norm_res(
            ch->hw->ops->calc_vref_uv(ch->hw, raw, out_vref_uv),
            OS_DOMAIN_ADC);
          if (res.code != OS_OK)
            {
              adc_inc_error(ch);
            }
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
  uint32_t start_abort_seq = 0u;
  int32_t raw = 0;
  os_result res;

  if (os_typed_in_bad_thread_context())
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
      res = adc_res(OS_UNSUPPORTED);
    }
  else
    {
      res = adc_sample_single(ch, start_abort_seq, &raw, deadline);
      if (res.code == OS_OK)
        {
          res = os_typed_norm_res(
            ch->hw->ops->calc_temp_mc(ch->hw, raw, vref_uv, out_mc),
            OS_DOMAIN_ADC);
          if (res.code != OS_OK)
            {
              adc_inc_error(ch);
            }
        }
    }

  release_session_op(ch);
  return res;
}

os_result os_adc_calibrate(os_adc adc, os_deadline deadline)
{
  os_adc_dev *ch = NULL;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return adc_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(adc, false, &start_abort_seq, &ch));
  res = (ch->hw->ops->calibrate == NULL)
          ? adc_res(OS_UNSUPPORTED)
          : adc_run_op(ch, NULL, 0u, start_abort_seq, deadline, true);
  release_session_op(ch);
  return res;
}
