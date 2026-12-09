#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/adc_stream.h>
#include <nuttx/typed/backend/adc_stream.h>
#include <nuttx/typed/backend/adc_stream_storage.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
#include <nuttx/typed/platform.h>
#include <string.h>

#define OS_ADC_STREAM_MAX_RETRY_BEFORE_TIMEOUT_CHECK 16u

/* Lock hierarchy (strictly monotone across all paths):
 *   g_adc_stream_reg.lock (spinlock_t)
 *     < priv->sync.session.lock (spinlock_t)
 */

typedef struct adc_stream_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  sem_t                  data_sem;
  bool                   lock_ready;
} adc_stream_sync_priv;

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

static inline uint64_t align_up_frame(uint64_t sample_idx, uint32_t ch_cnt)
{
  uint64_t rem = sample_idx % (uint64_t)ch_cnt;
  if (rem != 0u)
    {
      sample_idx += ((uint64_t)ch_cnt - rem);
    }
  return sample_idx;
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
  st->reader_waiting = false;
}

static void adc_stream_advance_overrun_locked(os_adc_stream_dev *st,
                                              uint32_t half_samples,
                                              uint32_t ch_cnt,
                                              bool always_count)
{
  uint64_t min_valid = align_up_frame(
    st->produced_samples - (uint64_t)half_samples, ch_cnt);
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
  uint64_t total_samples;
  uint64_t half_bytes;

  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 32u ||
      fcfg->channel_count == 0u ||
      fcfg->full_scale_code == 0u ||
      fcfg->vref_uv == 0u ||
      fcfg->actual_sample_hz == 0u)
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
  os_result res;

  *out_st = NULL;
  res = os_typed_reg_acquire_op(&g_adc_stream_reg, handle.v, OS_DOMAIN_ADC,
                                allow_isr, cancel_on_close, out_abort_seq,
                                &sync);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_st = stream_from_sync(sync);
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_stream_dev *st)
{
  os_typed_session_release_op(&dev_priv(st)->sync.session);
}

/* Snapshot listener + pin a single active_ops ref (plus listener_slot ref if
 * firing) in the SAME session.lock critical section entered by notify_half /
 * notify_error, eliminating the 2nd-lock teardown race on Host/SMP.
 */
static void adc_stream_finish_notify_unlock(os_adc_stream_dev *dev,
                                            uint32_t raw_events,
                                            irqstate_t flags)
{
  adc_stream_sync_priv *priv = dev_priv(dev);
  os_adc_stream_listener *cb = NULL;
  void (*fn)(os_adc_stream_listener *self, uint32_t events) = NULL;
  uint32_t matched = 0u;
  bool wake_reader = false;
  bool pinned_op = false;

  if (os_typed_session_is_active_locked(&priv->sync.session))
    {
      if (raw_events != 0u &&
          dev->listener != NULL &&
          dev->listener->on_event != NULL)
        {
          matched = raw_events & dev->listener_mask;
          if (matched != 0u &&
              os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                         &priv->listener_slot))
            {
              cb = dev->listener;
              fn = cb->on_event;
              pinned_op = true;
            }
        }

      if (dev->reader_waiting &&
          (pinned_op ||
           os_typed_session_try_enter_op_locked(&priv->sync.session)))
        {
          dev->reader_waiting = false;
          wake_reader = true;
          pinned_op = true;
        }
    }

  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  if (cb != NULL)
    {
      fn(cb, matched);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
  else if (pinned_op)
    {
      os_typed_session_release_op(&priv->sync.session);
    }
}

typedef struct adc_stream_listener_ctx
{
  os_typed_listener_update_ctx base;
  os_adc_stream_listener      *listener;
  uint32_t                     event_mask;
} adc_stream_listener_ctx;

static os_typed_listener_slot *adc_stream_get_listener_slot(
  os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, adc_stream_sync_priv, sync)->listener_slot;
}

static os_typed_listener_slot *adc_stream_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);

  st->listener = NULL;
  st->listener_mask = 0u;
  return adc_stream_get_listener_slot(sync);
}

static void adc_stream_install_listener_locked(
  os_typed_dev_sync *sync,
  os_typed_listener_update_ctx *base)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_listener_ctx *ctx =
    OS_CONTAINER_OF(base, adc_stream_listener_ctx, base);

  st->listener = ctx->listener;
  st->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_adc_stream_listener_ops =
{
  .get_slot       = adc_stream_get_listener_slot,
  .check_locked   = NULL,
  .detach_locked  = adc_stream_detach_listener_locked,
  .install_locked = adc_stream_install_listener_locked
};

static os_typed_waiter *adc_stream_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);

  st->listener = NULL;
  st->listener_mask = 0u;
  return NULL;
}

static void adc_stream_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_sync_priv *priv = dev_priv(st);
  bool wake_reader;
  irqstate_t flags;

  if (!__atomic_load_n(&st->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock,
                                      &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static void adc_stream_reset_pass2(os_typed_dev_sync *sync)
{
  os_adc_stream_dev *st = stream_from_sync(sync);
  adc_stream_sync_priv *priv = dev_priv(st);
  os_adc_stream_backend *hw;
  bool was_open;
  irqstate_t flags;

  if (!__atomic_load_n(&st->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&priv->sync.session);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_open = os_typed_session_has_handle_locked(&priv->sync.session);
  hw = st->hw;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (hw != NULL && hw->ops != NULL)
    {
      if (was_open && hw->ops->close != NULL)
        {
          (void)hw->ops->close(hw, OS_DEADLINE_IMMEDIATE);
        }

      if (hw->ops->shutdown != NULL)
        {
          (void)hw->ops->shutdown(hw);
        }
    }

  (void)nxsem_destroy(&priv->data_sem);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &priv->sync.session.lock,
                                                   &flags);
  __atomic_store_n(&st->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_session_destroy(&priv->sync.session);
  memset(st, 0, offsetof(struct os_adc_stream_dev, initialized));
}

void os_adc_stream_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_adc_stream_reg,
                              adc_stream_reset_pass1_locked,
                              adc_stream_reset_pass1_drain,
                              adc_stream_reset_pass2);
}

os_adc_stream_dev *os_adc_stream_backend_register(
  const os_device_desc *dev,
  os_adc_stream_backend *hw)
{
  os_adc_stream_dev *st;
  const os_adc_stream_family_config_t *fcfg;
  const os_adc_stream_backend_ops *ops;
  adc_stream_sync_priv *priv;
  irqstate_t rflags;
  irqstate_t sflags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_ADC_STREAM || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->open == NULL || ops->start == NULL || ops->close == NULL)
    {
      return NULL;
    }

  fcfg = (const os_adc_stream_family_config_t *)(uintptr_t)dev->family_config;
  if (!adc_stream_config_valid(fcfg))
    {
      return NULL;
    }

  st = (os_adc_stream_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);

  /* Atomic re-registration path (strict reg -> session lock order, zero TOCTOU) */
  rflags = spin_lock_irqsave(&g_adc_stream_reg.lock);
  if (g_adc_stream_reg.resetting)
    {
      spin_unlock_irqrestore(&g_adc_stream_reg.lock, rflags);
      return NULL;
    }

  if (__atomic_load_n(&st->initialized, __ATOMIC_ACQUIRE))
    {
      bool in_reg = priv->sync.reg_node.slot != 0u &&
                    os_typed_reg_find_locked(&g_adc_stream_reg,
                                             priv->sync.reg_node.slot) ==
                      &priv->sync.reg_node;
      if (!in_reg)
        {
          spin_unlock_irqrestore(&g_adc_stream_reg.lock, rflags);
          return NULL;
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_adc_stream_reg.lock, rflags);
          return NULL;
        }

      st->hw = hw;
      st->config = *fcfg;
      adc_stream_reset_session_fields_locked(st);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_adc_stream_reg.lock, rflags);
      return st;
    }

  /* First-time (or post-reset) claim serialized inside g_adc_stream_reg.lock */
  memset(st, 0, offsetof(struct os_adc_stream_dev, initialized));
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

  __atomic_store_n(&st->initialized, true, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_adc_stream_reg.lock, rflags);

  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      goto fail_unclaim;
    }

  if (nxsem_init(&priv->data_sem, 0, 0) != 0)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }
  (void)nxsem_set_protocol(&priv->data_sem, SEM_PRIO_NONE);

  st->hw = hw;
  st->config = *fcfg;

  if (os_typed_reg_publish(&g_adc_stream_reg, &priv->sync, NULL,
                           OS_DOMAIN_ADC).code != OS_OK)
    {
      (void)nxsem_destroy(&priv->data_sem);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }

  return st;

fail_unclaim:
  os_typed_session_destroy(&priv->sync.session);
  rflags = spin_lock_irqsave(&g_adc_stream_reg.lock);
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  __atomic_store_n(&st->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_adc_stream_reg.lock, rflags);
  return NULL;
}

void os_adc_stream_backend_notify_half(os_adc_stream_dev *dev,
                                       bool is_second_half)
{
  adc_stream_sync_priv *priv;
  uint32_t half_samples;
  uint32_t ch_cnt;
  uint32_t ev = OS_ADC_STREAM_EV_DATA_READY;
  irqstate_t flags;

  if (dev == NULL || !__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_is_isr_live_locked(&priv->sync.session) ||
      !__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE) ||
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
      /* Phase mismatch: at least one half-transfer IRQ was missed and DMA is
       * already writing the opposite half. Keep produced_samples aligned to
       * DMA hardware phase and expose only the intact just-completed half.
       */
      dev->produced_samples += (uint64_t)dev->ring_samples;
      dev->expected_second_half = !is_second_half;
      adc_stream_advance_overrun_locked(dev, half_samples, ch_cnt, true);
      ev |= OS_ADC_STREAM_EV_OVERRUN;
    }
  else
    {
      dev->produced_samples += (uint64_t)half_samples;
      dev->expected_second_half = !is_second_half;

      /* In 2-half circular DMA, DMA immediately begins writing the opposite
       * half as soon as the current half completes, bounding the quiet window
       * strictly to half_samples.
       */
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

  if (dev == NULL || !__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_is_isr_live_locked(&priv->sync.session) ||
      !__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE) ||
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

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_ADC_STREAM)
    {
      return adc_stream_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return adc_stream_res(OS_UNAVAILABLE);
    }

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

  os_typed_sem_drain(&priv->data_sem);

  res = os_typed_norm_res(st->hw->ops->open(st->hw, &ring_buf, &ring_samples),
                          OS_DOMAIN_ADC);
  if (res.code != OS_OK)
    {
      goto fail_abort;
    }

  /* backend_register already validated even ring_frames >= 2 and half_bytes alignment */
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

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  os_dma_rearm_circular_rx((const uint8_t *)ring_buf,
                           ring_samples * (uint32_t)sizeof(uint16_t));
#endif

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

  /* Session stays OPENING across hw->ops->start(): ISR-live for earliest HT
   * interrupt, while external handle ops still observe OS_NOT_FOUND until commit.
   */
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

  (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);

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

  if (out == NULL)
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
  bool wake_reader;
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

  /* Pause stream delivery and wake any blocked reader without clearing
   * listener/listener_mask yet so OS_TIMEOUT rolls back completely intact.
   */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->stream_active = false;
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  wres = os_typed_session_wait_quiesce_keep_close(&priv->sync.session,
                                                  deadline,
                                                  OS_DOMAIN_ADC);
  if (wres.code != OS_OK)
    {
      os_typed_waiter *wake;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      wake = os_typed_session_cancel_close_locked(&priv->sync.session);
      if (os_typed_session_is_active_locked(&priv->sync.session))
        {
          st->stream_active = true;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      return wres;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->listener = NULL;
  st->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  close_res = os_typed_norm_res(st->hw->ops->close(st->hw, deadline),
                                OS_DOMAIN_ADC);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->stream_active = false;
  st->ring_buf = NULL;
  st->ring_samples = 0u;
  st->reader_busy = false;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_finish_close(&priv->sync.session);
  return close_res;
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
  bool detach_only;

  if (os_typed_in_bad_thread_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if ((event_mask & ~(uint32_t)OS_ADC_STREAM_EV_ALL) != 0u ||
      (listener != NULL && listener->on_event == NULL))
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  detach_only = (listener == NULL || event_mask == 0u);
  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_adc_stream_reg, stream.v, detach_only,
                                   OS_DOMAIN_ADC, &g_adc_stream_listener_ops,
                                   &ctx.base);
}

static void adc_stream_copy_circular(uint16_t *dst,
                                     const uint16_t *ring_buf,
                                     uint32_t ring_samples,
                                     uint32_t start_idx,
                                     uint32_t to_copy)
{
  uint32_t first_part = ring_samples - start_idx;

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  os_dma_invalidate_circular_range(
    (const uint8_t *)ring_buf,
    ring_samples * (uint32_t)sizeof(uint16_t),
    start_idx * (uint32_t)sizeof(uint16_t),
    to_copy * (uint32_t)sizeof(uint16_t));
#endif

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
  uint32_t retries = 0u;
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
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  for (; ; )
    {
      uint64_t avail;
      uint64_t copy_start;
      uint32_t to_copy;
      uint32_t ring_samples;
      uint32_t half_samples;
      uint32_t start_idx;
      const uint16_t *ring_buf;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          res = adc_stream_res(OS_CANCELLED);
          goto out_unlock;
        }

      avail = (st->produced_samples > st->consumed_samples)
                ? (st->produced_samples - st->consumed_samples)
                : 0u;
      avail = (avail / (uint64_t)ch_cnt) * (uint64_t)ch_cnt;

      if (avail == 0u)
        {
          if ((st->pending_flags & OS_ADC_STREAM_HW_ERROR) != 0u)
            {
              local_info.dropped_frames = st->pending_dropped_frames;
              local_info.flags = st->pending_flags;
              st->pending_dropped_frames = 0u;
              st->pending_flags = 0u;
              write_info = true;
              res = adc_stream_res(OS_IO_ERROR);
              goto out_unlock;
            }

          if (deadline.monotonic_ns == 0u)
            {
              res = adc_stream_res(OS_TIMEOUT);
              goto out_unlock;
            }

          st->reader_waiting = true;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          res = os_typed_sem_wait_deadline(&priv->data_sem, deadline,
                                           OS_DOMAIN_ADC);

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          st->reader_waiting = false;
          if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                 start_abort_seq))
            {
              res = adc_stream_res(OS_CANCELLED);
              goto out_unlock;
            }

          if (res.code != OS_OK &&
              st->produced_samples <= st->consumed_samples &&
              (st->pending_flags & OS_ADC_STREAM_HW_ERROR) == 0u)
            {
              goto out_unlock;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          continue;
        }

      to_copy = avail > (uint64_t)max_samples_cap
                  ? max_samples_cap
                  : (uint32_t)avail;
      copy_start = st->consumed_samples;
      ring_samples = st->ring_samples;
      ring_buf = st->ring_buf;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      /* Invalidate D-Cache and copy complete frames strictly outside spinlock */
      start_idx = (uint32_t)(copy_start % (uint64_t)ring_samples);
      adc_stream_copy_circular(samples, ring_buf, ring_samples, start_idx,
                               to_copy);

      /* Post-copy DMA lap-around verification: discard and retry if DMA has
       * crossed past half_samples and started overwriting our copied half.
       */
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          res = adc_stream_res(OS_CANCELLED);
          goto out_unlock;
        }

      half_samples = ring_samples / 2u;
      if ((st->produced_samples - copy_start) > (uint64_t)half_samples ||
          st->consumed_samples > copy_start)
        {
          if ((st->produced_samples - copy_start) > (uint64_t)half_samples)
            {
              adc_stream_advance_overrun_locked(st, half_samples, ch_cnt,
                                                false);
            }

          retries++;
          if (retries >= OS_ADC_STREAM_MAX_RETRY_BEFORE_TIMEOUT_CHECK &&
              os_typed_deadline_expired(deadline))
            {
              res = adc_stream_res(OS_TIMEOUT);
              goto out_unlock;
            }

          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          continue;
        }

      local_info.frames_read = to_copy / ch_cnt;
      local_info.samples_read = to_copy;
      local_info.dropped_frames = st->pending_dropped_frames;
      local_info.flags = st->pending_flags | (uint32_t)OS_ADC_STREAM_ALIGNED;
      st->consumed_samples = copy_start + (uint64_t)to_copy;
      st->total_frames += (uint64_t)local_info.frames_read;
      st->pending_dropped_frames = 0u;
      st->pending_flags = 0u;
      write_info = true;
      res = OS_RESULT_OK;
      goto out_unlock;
    }

out_unlock:
  st->reader_busy = false;
  st->reader_waiting = false;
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
  bool wake_reader;
  irqstate_t flags;

  OS_TRY(acquire_session_op(stream, true, false, NULL, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  release_session_op(st);
  return OS_RESULT_OK;
}
