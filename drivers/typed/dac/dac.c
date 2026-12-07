#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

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
 *       < priv->session.lock (spinlock_t)
 */

typedef struct dac_sync_priv
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_pi_lock       ctrl_lock;
  os_typed_listener_slot listener_slot;
} dac_sync_priv;

_Static_assert(sizeof(dac_sync_priv) <=
                 sizeof(((struct os_dac_dev *)0)->sync_storage),
               "os_dac_dev.sync_storage too small for dac_sync_priv");
_Static_assert(_Alignof(dac_sync_priv) <= _Alignof(uint64_t),
               "os_dac_dev.sync_storage alignment mismatch");
_Static_assert(sizeof(uintptr_t) != 4u || sizeof(struct os_dac_dev) == 320u,
               "os_dac_dev size mismatch on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(struct os_dac_dev) == 336u,
               "os_dac_dev size mismatch on 64-bit targets");

static os_typed_registry g_dac_reg = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Result, Context & Container Helpers
 * =========================================================================
 */

static inline os_result dac_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_DAC, 0u, 0u);
}

static inline bool dac_in_bad_thread_context(void)
{
  return up_interrupt_context() || os_typed_irqs_disabled();
}

static inline dac_sync_priv *dev_priv(os_dac_dev *st)
{
  return (dac_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline os_dac_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  dac_sync_priv *priv = OS_CONTAINER_OF(node, dac_sync_priv, reg_node);
  return (os_dac_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_dac_dev, sync_storage));
}

static os_dac_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_dac_reg, slot);
  return node != NULL ? dev_from_reg_node(node) : NULL;
}

static os_result resolve_handle_dev(os_dac handle, os_dac_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_dac_dev *st;

  *out_dev = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return dac_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized || st->resetting)
    {
      return dac_res(OS_NOT_FOUND);
    }

  *out_dev = st;
  return OS_RESULT_OK;
}

static os_result acquire_op(os_dac handle,
                            bool allow_isr,
                            os_dac_dev **out_dev,
                            uint32_t *out_abort_seq)
{
  os_dac_dev *st = NULL;
  os_result res;

  *out_dev = NULL;
  OS_TRY(resolve_handle_dev(handle, &st));

  res = os_typed_session_acquire_op(&dev_priv(st)->session,
                                    handle.v,
                                    OS_DOMAIN_DAC,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_dev = st;
  return OS_RESULT_OK;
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

/* =========================================================================
 * Backend Registration, ISR Event Notification & Family Reset
 * =========================================================================
 */

os_dac_dev *os_dac_backend_register(const os_device_desc *dev,
                                    os_dac_backend *hw)
{
  const os_dac_family_config_t *fcfg;
  const os_dac_backend_ops *ops;
  os_dac_dev *st;
  dac_sync_priv *priv;
  uint64_t max_code;
  uint8_t ch_mask;
  uint8_t i;
  bool has_buffered = false;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_DAC || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->open == NULL || ops->close == NULL || ops->write_raw == NULL)
    {
      return NULL;
    }

  fcfg = (const os_dac_family_config_t *)(uintptr_t)dev->family_config;
  if ((fcfg->caps & ~DAC_KNOWN_CAPS_MASK) != 0u)
    {
      return NULL;
    }

  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 24u ||
      fcfg->channel_count == 0u || fcfg->channel_count > OS_DAC_MAX_CHANNELS ||
      fcfg->vref_mv == 0u)
    {
      return NULL;
    }

  max_code = (UINT64_C(1) << fcfg->resolution_bits) - 1u;
  if (fcfg->full_scale_code == 0u || (uint64_t)fcfg->full_scale_code > max_code)
    {
      return NULL;
    }

  ch_mask = (uint8_t)((1u << fcfg->channel_count) - 1u);
  if ((fcfg->stream_channel_mask & (uint8_t)~ch_mask) != 0u)
    {
      return NULL;
    }

  for (i = 0u; i < fcfg->channel_count; i++)
    {
      uint8_t mode = os_dac_unpack_output_mode(fcfg->output_modes_packed, i);
      if (mode > (uint8_t)OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD)
        {
          return NULL;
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
          return NULL;
        }
    }

  if ((fcfg->caps & OS_DAC_CAP_DUAL_SYNC) != 0u &&
      (fcfg->channel_count < 2u || ops->write_dual_raw == NULL))
    {
      return NULL;
    }

  if ((fcfg->caps & OS_DAC_CAP_READBACK) != 0u && ops->read_output_raw == NULL)
    {
      return NULL;
    }

  if ((fcfg->caps & OS_DAC_CAP_SELF_CALIBRATE) != 0u &&
      (ops->calibrate_channel == NULL || !has_buffered))
    {
      return NULL;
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
          fcfg->dma_master_id >= 64u ||
          (fcfg->stream_channel_mask == 0u &&
           (fcfg->caps & OS_DAC_CAP_DUAL_STREAM) == 0u))
        {
          return NULL;
        }
    }
  else
    {
      if (fcfg->stream_channel_mask != 0u ||
          (fcfg->caps & OS_DAC_CAP_DUAL_STREAM) != 0u)
        {
          return NULL;
        }
    }

  if ((fcfg->caps & OS_DAC_CAP_DUAL_STREAM) != 0u && fcfg->channel_count < 2u)
    {
      return NULL;
    }

  st = (os_dac_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);

  if (st->initialized)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->session.lock);
      bool busy = priv->session.open || priv->session.closing;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (busy)
        {
          return NULL;
        }
    }

  if (!st->initialized)
    {
      memset(st, 0, sizeof(*st));
      priv = dev_priv(st);
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      if (os_typed_pi_lock_init(&priv->ctrl_lock).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_pi_lock_destroy(&priv->ctrl_lock);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      st->initialized = true;
      newly_init = true;
    }

  st->dev = dev;
  st->hw = hw;
  st->config = *fcfg;
  st->listener = NULL;
  st->listener_mask = 0u;
  st->active_buf_cpu = 0u;
  st->active_count = 0u;
  st->active_elem_bytes = 0u;
  st->calibrated_mask = 0u;
  st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
  st->stream_circular = false;
  st->stream_dual = false;
  st->resetting = false;

  if (!st->registered)
    {
      irqstate_t flags;
      if (os_typed_reg_add(&g_dac_reg, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              os_typed_listener_slot_destroy(&priv->listener_slot);
              os_typed_pi_lock_destroy(&priv->ctrl_lock);
              os_typed_session_destroy(&priv->session);
              st->initialized = false;
            }
          return NULL;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      st->registered = true;
    }

  return st;
}

void os_dac_backend_notify_stream_event(os_dac_dev *dev, uint32_t events)
{
  dac_sync_priv *priv;
  os_dac_listener *cb;
  void (*fn)(os_dac_listener *self, uint32_t events);
  uint32_t masked;
  uint32_t wake_l;
  uint32_t wake_s;
  irqstate_t flags;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  events &= OS_DAC_EV_ALL;
  if (events == 0u)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);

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
  if (dev->listener == NULL ||
      dev->listener->on_event == NULL ||
      masked == 0u ||
      !priv->session.open ||
      priv->session.closing ||
      dev->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (!os_typed_session_try_enter_op_locked(&priv->session))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (!os_typed_listener_slot_enter_locked(&priv->listener_slot))
    {
      wake_s = os_typed_session_leave_op_locked(&priv->session);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_notify_quiesce(&priv->session, wake_s);
      return;
    }

  cb = dev->listener;
  fn = cb->on_event;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  fn(cb, masked);

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_l = os_typed_listener_slot_leave_locked(&priv->listener_slot);
  wake_s = os_typed_session_leave_op_locked(&priv->session);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_listener_slot_notify_quiesce(&priv->listener_slot, wake_l);
  os_typed_session_notify_quiesce(&priv->session, wake_s);
}

void os_dac_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_dac_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_dac_dev *st = dev_from_reg_node(cur);
      dac_sync_priv *priv = dev_priv(st);

      cur->next = NULL;
      cur->slot = 0u;

      if (st->initialized)
        {
          irqstate_t flags;
          bool was_open;
          bool was_streaming;
          os_dac_backend *hw;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          st->resetting = true;
          st->listener = NULL;
          st->listener_mask = 0u;
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          was_open = priv->session.open;
          was_streaming = (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE);
          st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
          st->stream_circular = false;
          st->stream_dual = false;
          st->active_buf_cpu = 0u;
          st->active_count = 0u;
          st->active_elem_bytes = 0u;
          hw = st->hw;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_DAC);

          if (was_streaming && hw != NULL && hw->ops != NULL &&
              hw->ops->stream_stop != NULL)
            {
              (void)hw->ops->stream_stop(hw, OS_DEADLINE_IMMEDIATE);
            }

          if (was_open && hw != NULL && hw->ops != NULL &&
              hw->ops->close != NULL)
            {
              (void)hw->ops->close(hw, OS_DEADLINE_IMMEDIATE);
            }

          if (hw != NULL && hw->ops != NULL && hw->ops->shutdown != NULL)
            {
              (void)hw->ops->shutdown(hw);
            }

          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_pi_lock_destroy(&priv->ctrl_lock);
          os_typed_session_destroy(&priv->session);

          st->dev = NULL;
          st->hw = NULL;
          st->listener = NULL;
          st->listener_mask = 0u;
          st->active_buf_cpu = 0u;
          st->active_count = 0u;
          st->active_elem_bytes = 0u;
          st->single_write_count = 0u;
          st->stream_half_count = 0u;
          st->stream_full_count = 0u;
          st->underrun_count = 0u;
          st->dma_error_count = 0u;
          st->calibration_count = 0u;
          st->calibrated_mask = 0u;
          st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
          st->stream_circular = false;
          st->stream_dual = false;
          st->initialized = false;
          st->registered = false;
          st->resetting = false;
        }

      cur = next;
    }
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

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out != NULL)
    {
      *out = OS_DAC_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_DAC)
    {
      return dac_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return dac_res(OS_UNAVAILABLE);
    }

  st = (os_dac_dev *)(uintptr_t)dev->runtime;
  if (!st->initialized || !st->registered || st->resetting ||
      st->hw == NULL || st->hw->ops == NULL)
    {
      return dac_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(st);
  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DAC));

  if (!st->initialized || !st->registered || st->resetting ||
      st->hw == NULL || st->hw->ops == NULL)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return dac_res(OS_UNAVAILABLE);
    }

  res = os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  st->single_write_count = 0u;
  st->stream_half_count = 0u;
  st->stream_full_count = 0u;
  st->underrun_count = 0u;
  st->dma_error_count = 0u;
  st->calibration_count = 0u;
  st->listener = NULL;
  st->listener_mask = 0u;
  st->active_buf_cpu = 0u;
  st->active_count = 0u;
  st->active_elem_bytes = 0u;
  st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
  st->stream_circular = false;
  st->stream_dual = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_typed_norm_res(st->hw->ops->open(st->hw, &cal_mask), OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_finish_close(&priv->session);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return res;
    }

  ch_mask = (uint8_t)((1u << st->config.channel_count) - 1u);
  flags = spin_lock_irqsave(&priv->session.lock);
  st->calibrated_mask = (uint8_t)(cal_mask & ch_mask);
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_dac_open(const os_dac_alias *alias, os_dac *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out != NULL)
    {
      *out = OS_DAC_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_DAC, &dev);
  if (res.code != OS_OK)
    {
      return dac_res(res.code);
    }

  return os_dac_open_device(dev, out);
}

os_result os_dac_open_path(const char *path, os_dac *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out != NULL)
    {
      *out = OS_DAC_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_DAC, &dev);
  if (res.code != OS_OK)
    {
      return dac_res(res.code);
    }

  return os_dac_open_device(dev, out);
}

os_result os_dac_close(os_dac dac, os_deadline deadline)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  os_result first_err = OS_RESULT_OK;
  os_result res;
  bool have_lock;
  bool was_streaming;
  irqstate_t flags;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(dac, &st));
  priv = dev_priv(st);

  /* Stage 1: block new operations & new ISR listener callbacks */
  OS_TRY(os_typed_session_begin_close(&priv->session, dac.v, OS_DOMAIN_DAC));

  /* Stage 2: drain in-flight thread ops and double-counted ISR callbacks
   * (wait_quiesce already atomically rolls back closing = false on non-OK).
   */
  res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Stage 3: unconditionally tear down stream, drain listener, close HW & finish */
  have_lock = (os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                        OS_DEADLINE_INFINITE,
                                        OS_DOMAIN_DAC).code == OS_OK);

  flags = spin_lock_irqsave(&priv->session.lock);
  was_streaming = (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (was_streaming && st->hw != NULL && st->hw->ops != NULL &&
      st->hw->ops->stream_stop != NULL)
    {
      res = os_typed_norm_res(st->hw->ops->stream_stop(st->hw, deadline),
                              OS_DOMAIN_DAC);
      if (res.code != OS_OK)
        {
          first_err = res;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  st->active_buf_cpu = 0u;
  st->active_count = 0u;
  st->active_elem_bytes = 0u;
  st->stream_circular = false;
  st->stream_dual = false;
  st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
  st->listener = NULL;
  st->listener_mask = 0u;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (st->hw != NULL && st->hw->ops != NULL && st->hw->ops->close != NULL)
    {
      res = os_typed_norm_res(st->hw->ops->close(st->hw, deadline),
                              OS_DOMAIN_DAC);
      if (first_err.code == OS_OK && res.code != OS_OK)
        {
          first_err = res;
        }
    }

  os_typed_session_finish_close(&priv->session);

  if (have_lock)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
    }

  return first_err;
}

os_result os_dac_abort(os_dac dac)
{
  os_dac_dev *st = NULL;

  OS_TRY(resolve_handle_dev(dac, &st));
  return os_typed_session_abort(&dev_priv(st)->session, dac.v, OS_DOMAIN_DAC);
}

os_result os_dac_get_info(os_dac dac, os_dac_info *out)
{
  os_dac_dev *st = NULL;
  uint8_t i;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, true, &st, NULL));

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

  os_typed_session_release_op(&dev_priv(st)->session);
  return OS_RESULT_OK;
}

os_result os_dac_get_state(os_dac dac, os_dac_state *out)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  irqstate_t flags;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, true, &st, NULL));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->session.lock);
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
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_release_op(&priv->session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Single-Shot, Dual-Sync, Readback & Calibration API (Thread-Only)
 * =========================================================================
 */

static os_result dac_write_single_locked(os_dac_dev *st,
                                         uint8_t channel,
                                         uint32_t raw_code)
{
  dac_sync_priv *priv = dev_priv(st);
  irqstate_t flags;
  os_result res;

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DAC));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return dac_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_typed_norm_res(st->hw->ops->write_raw(st->hw, channel, raw_code),
                          OS_DOMAIN_DAC);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      st->single_write_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  return res;
}

os_result os_dac_write_raw(os_dac dac, uint8_t channel, uint32_t raw_code)
{
  os_dac_dev *st = NULL;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));

  if (channel >= st->config.channel_count ||
      raw_code > st->config.full_scale_code)
    {
      os_typed_session_release_op(&dev_priv(st)->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = dac_write_single_locked(st, channel, raw_code);
  os_typed_session_release_op(&dev_priv(st)->session);
  return res;
}

os_result os_dac_write_mv(os_dac dac, uint8_t channel, uint32_t millivolts)
{
  os_dac_dev *st = NULL;
  uint32_t raw_code;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));

  if (channel >= st->config.channel_count || millivolts > st->config.vref_mv)
    {
      os_typed_session_release_op(&dev_priv(st)->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  raw_code = dac_mv_to_raw(millivolts,
                           st->config.full_scale_code,
                           st->config.vref_mv);
  res = dac_write_single_locked(st, channel, raw_code);
  os_typed_session_release_op(&dev_priv(st)->session);
  return res;
}

static os_result dac_write_dual_locked(os_dac_dev *st,
                                       uint32_t raw0,
                                       uint32_t raw1)
{
  dac_sync_priv *priv = dev_priv(st);
  irqstate_t flags;
  os_result res;

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DAC));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return dac_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_typed_norm_res(st->hw->ops->write_dual_raw(st->hw, raw0, raw1),
                          OS_DOMAIN_DAC);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      st->single_write_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  return res;
}

os_result os_dac_write_dual_raw(os_dac dac, uint32_t raw0, uint32_t raw1)
{
  os_dac_dev *st = NULL;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));

  if ((st->config.caps & OS_DAC_CAP_DUAL_SYNC) == 0u ||
      st->config.channel_count < 2u ||
      st->hw->ops->write_dual_raw == NULL)
    {
      os_typed_session_release_op(&dev_priv(st)->session);
      return dac_res(OS_UNSUPPORTED);
    }

  if (raw0 > st->config.full_scale_code || raw1 > st->config.full_scale_code)
    {
      os_typed_session_release_op(&dev_priv(st)->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = dac_write_dual_locked(st, raw0, raw1);
  os_typed_session_release_op(&dev_priv(st)->session);
  return res;
}

os_result os_dac_write_dual_mv(os_dac dac, uint32_t mv0, uint32_t mv1)
{
  os_dac_dev *st = NULL;
  uint32_t raw0;
  uint32_t raw1;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));

  if ((st->config.caps & OS_DAC_CAP_DUAL_SYNC) == 0u ||
      st->config.channel_count < 2u ||
      st->hw->ops->write_dual_raw == NULL)
    {
      os_typed_session_release_op(&dev_priv(st)->session);
      return dac_res(OS_UNSUPPORTED);
    }

  if (mv0 > st->config.vref_mv || mv1 > st->config.vref_mv)
    {
      os_typed_session_release_op(&dev_priv(st)->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  raw0 = dac_mv_to_raw(mv0, st->config.full_scale_code, st->config.vref_mv);
  raw1 = dac_mv_to_raw(mv1, st->config.full_scale_code, st->config.vref_mv);
  res = dac_write_dual_locked(st, raw0, raw1);
  os_typed_session_release_op(&dev_priv(st)->session);
  return res;
}

os_result os_dac_read_output_raw(os_dac dac, uint8_t channel, uint32_t *out_raw)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  uint32_t val = 0u;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out_raw != NULL)
    {
      *out_raw = 0u;
    }

  if (out_raw == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_READBACK) == 0u ||
      st->hw->ops->read_output_raw == NULL)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_UNSUPPORTED);
    }

  if (channel >= st->config.channel_count)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&priv->session);
      return res;
    }

  res = os_typed_norm_res(st->hw->ops->read_output_raw(st->hw, channel, &val),
                          OS_DOMAIN_DAC);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);

  if (res.code == OS_OK)
    {
      *out_raw = val;
    }

  return res;
}

os_result os_dac_calibrate(os_dac dac, os_deadline deadline)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint8_t ch;
  bool calibrated_any = false;
  irqstate_t flags;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, &start_abort_seq));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_SELF_CALIBRATE) == 0u ||
      st->hw->ops->calibrate_channel == NULL)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_UNSUPPORTED);
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock, deadline, OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&priv->session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_CANCELLED);
    }
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  for (ch = 0u; ch < st->config.channel_count; ch++)
    {
      if (os_dac_unpack_output_mode(st->config.output_modes_packed, ch) !=
          (uint8_t)OS_DAC_OUTPUT_BUFFERED)
        {
          continue;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          os_typed_session_release_op(&priv->session);
          return dac_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = os_typed_norm_res(
              st->hw->ops->calibrate_channel(st->hw, ch, deadline),
              OS_DOMAIN_DAC);
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->ctrl_lock);
          os_typed_session_release_op(&priv->session);
          return res;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      st->calibrated_mask |= (uint8_t)(1u << ch);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      calibrated_any = true;
    }

  if (!calibrated_any)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  st->calibration_count = os_typed_sat_add_u32(st->calibration_count, 1u);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Hardware-Triggered DMA Waveform Streaming API (Thread-Only)
 * =========================================================================
 */

os_result os_dac_stream_set_listener(os_dac dac,
                                     os_dac_listener *listener,
                                     uint32_t event_mask)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  bool install;
  irqstate_t flags;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if ((event_mask & ~OS_DAC_EV_ALL) != 0u)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));
  priv = dev_priv(st);

  install = (listener != NULL && event_mask != 0u);
  if (install && (st->config.caps & OS_DAC_CAP_DMA_STREAM) == 0u)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_UNSUPPORTED);
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&priv->session);
      return res;
    }

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &st->resetting,
                                           &flags))
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_NOT_FOUND);
    }

  /* Detach -> Drain -> Optional Install */
  st->listener = NULL;
  st->listener_mask = 0u;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (install)
    {
      st->listener = listener;
      st->listener_mask = event_mask;
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);
  return OS_RESULT_OK;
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
  uintptr_t bus_addr = 0u;
  size_t total_bytes;
  irqstate_t flags;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_DMA_STREAM) == 0u ||
      st->hw->ops->stream_start == NULL ||
      st->hw->ops->stream_stop == NULL)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_UNSUPPORTED);
    }

  if (dual)
    {
      if ((st->config.caps & OS_DAC_CAP_DUAL_STREAM) == 0u ||
          st->config.channel_count < 2u)
        {
          os_typed_session_release_op(&priv->session);
          return dac_res(OS_UNSUPPORTED);
        }
    }
  else
    {
      if (channel >= st->config.channel_count)
        {
          os_typed_session_release_op(&priv->session);
          return dac_res(OS_INVALID_ARGUMENT);
        }
      if ((st->config.stream_channel_mask & (uint8_t)(1u << channel)) == 0u)
        {
          os_typed_session_release_op(&priv->session);
          return dac_res(OS_UNSUPPORTED);
        }
    }

  if (buf_cpu == 0u ||
      count == 0u ||
      count > st->config.max_stream_samples ||
      (mode != OS_DAC_STREAM_ONESHOT && mode != OS_DAC_STREAM_CIRCULAR))
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  if (mode == OS_DAC_STREAM_CIRCULAR && (count < 2u || (count % 2u) != 0u))
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  if ((buf_cpu % (uintptr_t)elem_bytes) != 0u)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_ALIGNMENT_ERROR);
    }

  total_bytes = (size_t)count * (size_t)elem_bytes;

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&priv->session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  res = os_dma_resolve_range(st->config.dma_master_id,
                             buf_cpu,
                             total_bytes,
                             OS_MEMORY_ACCESS_READ,
                             &bus_addr);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return os_typed_norm_res(res, OS_DOMAIN_DAC);
    }

  res = os_dma_sync_range(buf_cpu, total_bytes, OS_DMA_SYNC_CLEAN);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return os_typed_norm_res(res, OS_DOMAIN_DAC);
    }
#else
  (void)bus_addr;
  (void)total_bytes;
  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);
  return dac_res(OS_UNSUPPORTED);
#endif

  /* Publish RUNNING state before arming HW so the earliest HT/TC ISR observes it */
  flags = spin_lock_irqsave(&priv->session.lock);
  st->active_buf_cpu = buf_cpu;
  st->active_count = count;
  st->active_elem_bytes = elem_bytes;
  st->stream_circular = (mode == OS_DAC_STREAM_CIRCULAR);
  st->stream_dual = dual;
  st->stream_state = (uint8_t)OS_DAC_STREAM_RUNNING;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_typed_norm_res(
          st->hw->ops->stream_start(st->hw,
                                    dual ? 0u : channel,
                                    dual,
                                    bus_addr,
                                    count,
                                    mode),
          OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      st->active_buf_cpu = 0u;
      st->active_count = 0u;
      st->active_elem_bytes = 0u;
      st->stream_circular = false;
      st->stream_dual = false;
      st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);
  return res;
}

os_result os_dac_stream_start_u16(os_dac dac,
                                  uint8_t channel,
                                  const uint16_t *samples,
                                  uint32_t sample_count,
                                  os_dac_stream_mode mode)
{
  return dac_stream_start_common(dac,
                                 channel,
                                 false,
                                 (uintptr_t)samples,
                                 sample_count,
                                 (uint8_t)sizeof(uint16_t),
                                 mode);
}

os_result os_dac_stream_start_dual(os_dac dac,
                                   const uint32_t *packed_samples,
                                   uint32_t frame_count,
                                   os_dac_stream_mode mode)
{
  return dac_stream_start_common(dac,
                                 0u,
                                 true,
                                 (uintptr_t)packed_samples,
                                 frame_count,
                                 (uint8_t)sizeof(uint32_t),
                                 mode);
}

os_result os_dac_stream_commit_region(os_dac dac,
                                      uint32_t sample_offset,
                                      uint32_t sample_count)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  uintptr_t base;
  size_t bytes;
  irqstate_t flags;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));
  priv = dev_priv(st);

  /* Hold ctrl_lock across os_dma_sync_range() so stream_stop() + stream_free_*()
   * cannot race and free the active buffer while D-Cache Clean is executing.
   */
  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&priv->session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->stream_state != (uint8_t)OS_DAC_STREAM_RUNNING)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (sample_count == 0u ||
      sample_offset > st->active_count ||
      sample_count > st->active_count - sample_offset)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  base = st->active_buf_cpu +
         (uintptr_t)sample_offset * (uintptr_t)st->active_elem_bytes;
  bytes = (size_t)sample_count * (size_t)st->active_elem_bytes;
  spin_unlock_irqrestore(&priv->session.lock, flags);

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  res = os_typed_norm_res(os_dma_sync_range(base, bytes, OS_DMA_SYNC_CLEAN),
                          OS_DOMAIN_DAC);
#else
  (void)base;
  (void)bytes;
  res = dac_res(OS_UNSUPPORTED);
#endif

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);
  return res;
}

os_result os_dac_stream_stop(os_dac dac, os_deadline deadline)
{
  os_dac_dev *st = NULL;
  dac_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));
  priv = dev_priv(st);

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock, deadline, OS_DOMAIN_DAC);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&priv->session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->stream_state == (uint8_t)OS_DAC_STREAM_IDLE)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      os_typed_session_release_op(&priv->session);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (st->hw->ops->stream_stop != NULL)
    {
      res = os_typed_norm_res(st->hw->ops->stream_stop(st->hw, deadline),
                              OS_DOMAIN_DAC);
    }
  else
    {
      res = dac_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  st->active_buf_cpu = 0u;
  st->active_count = 0u;
  st->active_elem_bytes = 0u;
  st->stream_circular = false;
  st->stream_dual = false;
  st->stream_state = (uint8_t)OS_DAC_STREAM_IDLE;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_release_op(&priv->session);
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
  dac_sync_priv *priv;
  uint64_t bytes64;
  uint64_t line;
  uint64_t align;
  uint64_t aligned64;
  uint8_t *cpu_ptr = NULL;
  uintptr_t dma_addr = 0u;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out_ptr != NULL)
    {
      *out_ptr = NULL;
    }

  if (out_ptr == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_op(dac, false, &st, NULL));
  priv = dev_priv(st);

  if ((st->config.caps & OS_DAC_CAP_DMA_STREAM) == 0u ||
      (dual && (st->config.caps & OS_DAC_CAP_DUAL_STREAM) == 0u))
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_UNSUPPORTED);
    }

  if (count == 0u || count > st->config.max_stream_samples)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  bytes64 = (uint64_t)count * (uint64_t)elem_bytes;
  line = (uint64_t)os_dma_cache_line_bytes();
  align = (line > (uint64_t)elem_bytes) ? line : (uint64_t)elem_bytes;
  if (bytes64 > UINT64_MAX - (align - 1u))
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  aligned64 = ((bytes64 + align - 1u) / align) * align;
  if (aligned64 == 0u ||
      aligned64 > (uint64_t)SIZE_MAX ||
      align > (uint64_t)SIZE_MAX)
    {
      os_typed_session_release_op(&priv->session);
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = os_dma_alloc(st->config.dma_master_id,
                     OS_DMA_ALLOC_FAST,
                     (size_t)aligned64,
                     (size_t)align,
                     &cpu_ptr,
                     &dma_addr);
  (void)dma_addr;
  os_typed_session_release_op(&priv->session);

  if (res.code != OS_OK)
    {
      return os_typed_norm_res(res, OS_DOMAIN_DAC);
    }

  *out_ptr = cpu_ptr;
  return OS_RESULT_OK;
#else
  (void)bytes64;
  (void)line;
  (void)align;
  (void)aligned64;
  (void)cpu_ptr;
  (void)dma_addr;
  (void)res;
  os_typed_session_release_op(&priv->session);
  return dac_res(OS_UNSUPPORTED);
#endif
}

os_result os_dac_stream_alloc_u16(os_dac dac,
                                  uint32_t sample_count,
                                  uint16_t **out_buf)
{
  uint8_t *raw = NULL;
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out_buf != NULL)
    {
      *out_buf = NULL;
    }

  if (out_buf == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = dac_stream_alloc_common(dac,
                                sample_count,
                                (uint8_t)sizeof(uint16_t),
                                false,
                                &raw);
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

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (out_buf != NULL)
    {
      *out_buf = NULL;
    }

  if (out_buf == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

  res = dac_stream_alloc_common(dac,
                                frame_count,
                                (uint8_t)sizeof(uint32_t),
                                true,
                                &raw);
  if (res.code == OS_OK)
    {
      *out_buf = (uint32_t *)(uintptr_t)raw;
    }

  return res;
}

static os_result dac_stream_free_common(uint8_t *buf)
{
  os_result res;

  if (dac_in_bad_thread_context())
    {
      return dac_res(OS_INVALID_CONTEXT);
    }

  if (buf == NULL)
    {
      return dac_res(OS_INVALID_ARGUMENT);
    }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  res = os_dma_free(buf);
  if (res.code != OS_OK)
    {
      res.domain = OS_DOMAIN_DAC;
    }
  return res;
#else
  (void)res;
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
