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

static inline uint32_t adc_stream_dma_align_bytes(void)
{
  return os_typed_dma_align_bytes();
}

typedef struct adc_stream_sync_priv
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_listener_slot listener_slot;
  sem_t                  data_sem;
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

static inline os_adc_stream_dev *stream_from_reg_node(os_typed_reg_node *node)
{
  adc_stream_sync_priv *priv =
    OS_CONTAINER_OF(node, adc_stream_sync_priv, reg_node);
  return (os_adc_stream_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(os_adc_stream_dev, sync_storage));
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

static os_adc_stream_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_adc_stream_reg, slot);
  return node != NULL ? stream_from_reg_node(node) : NULL;
}

static os_result acquire_session_op(os_adc_stream handle,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_adc_stream_dev **out_st)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_stream_dev *st;
  os_result res;

  *out_st = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized)
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  res = os_typed_session_acquire_op(&dev_priv(st)->session,
                                    handle.v,
                                    OS_DOMAIN_ADC,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_st = st;
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_stream_dev *st)
{
  os_typed_session_release_op(&dev_priv(st)->session);
}

static void invoke_listener_unlocked(os_adc_stream_dev *st,
                                     uint32_t raw_events)
{
  adc_stream_sync_priv *priv = dev_priv(st);
  os_adc_stream_listener *cb = NULL;
  uint32_t matched = 0u;
  irqstate_t flags;

  if (raw_events == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing &&
      st->listener != NULL && st->listener->on_event != NULL)
    {
      matched = raw_events & st->listener_mask;
      if (matched != 0u &&
          priv->session.active_ops < UINT32_MAX &&
          os_typed_listener_slot_enter_locked(&priv->listener_slot))
        {
          cb = st->listener;
          priv->session.active_ops++;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, matched);
  os_typed_listener_slot_leave(&priv->listener_slot, &priv->session.lock);
  os_typed_session_release_op(&priv->session);
}

void os_adc_stream_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_adc_stream_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_adc_stream_dev *st = stream_from_reg_node(cur);
      adc_stream_sync_priv *priv = dev_priv(st);

      cur->next = NULL;
      cur->slot = 0u;

      if (st->initialized)
        {
          irqstate_t flags;
          bool was_open;
          bool wake_reader;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          was_open = priv->session.open;
          st->listener = NULL;
          st->listener_mask = 0u;
          wake_reader = st->reader_waiting;
          st->reader_waiting = false;
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (wake_reader)
            {
              (void)nxsem_post(&priv->data_sem);
            }

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_ADC);

          if (st->hw != NULL && st->hw->ops != NULL)
            {
              if (was_open && st->hw->ops->close != NULL)
                {
                  (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);
                }

              if (st->hw->ops->shutdown != NULL)
                {
                  (void)st->hw->ops->shutdown(st->hw);
                }
            }

          (void)nxsem_destroy(&priv->data_sem);
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          st->initialized = false;
          st->registered = false;
          st->stream_active = false;
          st->listener = NULL;
          st->listener_mask = 0u;
          st->ring_buf = NULL;
          st->ring_samples = 0u;
        }

      cur = next;
    }
}

os_adc_stream_dev *os_adc_stream_backend_register(
    const os_device_desc *dev,
    os_adc_stream_backend *hw)
{
  os_adc_stream_dev *st;
  const os_adc_stream_family_config_t *fcfg;
  const os_adc_stream_backend_ops *ops;
  adc_stream_sync_priv *priv;
  uint64_t total_samples;
  uint64_t half_bytes;
  bool newly_init = false;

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
  if (fcfg->resolution_bits < 6u || fcfg->resolution_bits > 32u ||
      fcfg->channel_count == 0u ||
      fcfg->full_scale_code == 0u ||
      fcfg->vref_uv == 0u ||
      fcfg->actual_sample_hz == 0u)
    {
      return NULL;
    }

  if (fcfg->input_mode != OS_ADC_INPUT_SINGLE_ENDED &&
      fcfg->input_mode != OS_ADC_INPUT_DIFFERENTIAL)
    {
      return NULL;
    }

  if (fcfg->ring_frames < 2u || (fcfg->ring_frames % 2u) != 0u)
    {
      return NULL;
    }

  total_samples = (uint64_t)fcfg->ring_frames * (uint64_t)fcfg->channel_count;
  if (total_samples == 0u ||
      total_samples > (uint64_t)(UINT32_MAX / (uint32_t)sizeof(uint16_t)))
    {
      return NULL;
    }

  half_bytes = (total_samples / 2u) * (uint64_t)sizeof(uint16_t);
  if (half_bytes == 0u || (half_bytes % adc_stream_dma_align_bytes()) != 0u)
    {
      return NULL;
    }

  st = (os_adc_stream_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);

  if (!st->initialized)
    {
      memset(st, 0, sizeof(*st));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (nxsem_init(&priv->data_sem, 0, 0) != 0)
        {
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->data_sem, SEM_PRIO_NONE);
      st->initialized = true;
      newly_init = true;
    }

  st->dev = dev;
  st->hw = hw;
  st->config = *fcfg;

  if (!st->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_adc_stream_reg, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              (void)nxsem_destroy(&priv->data_sem);
              os_typed_listener_slot_destroy(&priv->listener_slot);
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

void os_adc_stream_backend_notify_half(os_adc_stream_dev *dev,
                                       bool is_second_half)
{
  adc_stream_sync_priv *priv;
  irqstate_t flags;
  uint32_t ev = 0u;
  bool wake_reader = false;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing || !dev->stream_active ||
      dev->ring_samples < 2u || dev->config.channel_count == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  {
    uint32_t half_samples = dev->ring_samples / 2u;
    uint32_t ch_cnt = (uint32_t)dev->config.channel_count;

    if (is_second_half != dev->expected_second_half)
      {
        /* Phase mismatch: at least one half-transfer IRQ was missed and DMA is
         * already writing the opposite half. Keep produced_samples aligned to
         * DMA hardware phase and expose only the intact just-completed half.
         */
        uint64_t min_valid;

        dev->produced_samples += (uint64_t)dev->ring_samples;
        dev->expected_second_half = !is_second_half;

        min_valid = align_up_frame(
            dev->produced_samples - (uint64_t)half_samples, ch_cnt);
        if (dev->consumed_samples < min_valid)
          {
            uint64_t dropped_frames =
              (min_valid - dev->consumed_samples) / (uint64_t)ch_cnt;
            dev->consumed_samples = min_valid;
            dev->pending_dropped_frames =
              sat_add_u32(dev->pending_dropped_frames, dropped_frames);
          }

        dev->overrun_count++;
        dev->pending_flags |= OS_ADC_STREAM_OVERRUN;
        ev |= OS_ADC_STREAM_EV_OVERRUN | OS_ADC_STREAM_EV_DATA_READY;
      }
    else
      {
        dev->produced_samples += (uint64_t)half_samples;
        dev->expected_second_half = !is_second_half;

        /* In 2-half circular DMA, DMA immediately begins writing the opposite
         * half as soon as the current half completes, so the quiet readable
         * window is strictly bounded to half_samples.
         */
        if (dev->produced_samples - dev->consumed_samples >
            (uint64_t)half_samples)
          {
            uint64_t min_valid = align_up_frame(
                dev->produced_samples - (uint64_t)half_samples, ch_cnt);
            uint64_t dropped_frames =
              (min_valid - dev->consumed_samples) / (uint64_t)ch_cnt;
            dev->consumed_samples = min_valid;
            dev->pending_dropped_frames =
              sat_add_u32(dev->pending_dropped_frames, dropped_frames);
            dev->overrun_count++;
            dev->pending_flags |= OS_ADC_STREAM_OVERRUN;
            ev |= OS_ADC_STREAM_EV_OVERRUN;
          }

        ev |= OS_ADC_STREAM_EV_DATA_READY;
      }

    if (dev->reader_waiting)
      {
        dev->reader_waiting = false;
        wake_reader = true;
      }
  }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  invoke_listener_unlocked(dev, ev);
}

void os_adc_stream_backend_notify_error(os_adc_stream_dev *dev,
                                        uint32_t err_flags)
{
  adc_stream_sync_priv *priv;
  irqstate_t flags;
  uint32_t ev = 0u;
  bool wake_reader = false;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing || !dev->stream_active)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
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

  if (dev->reader_waiting)
    {
      dev->reader_waiting = false;
      wake_reader = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  invoke_listener_unlocked(dev, ev);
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
  uint64_t half_bytes;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_STREAM_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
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
  if (!st->initialized || !st->registered ||
      st->hw == NULL || st->hw->ops == NULL)
    {
      return adc_stream_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(st);
  OS_TRY(os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_ADC));

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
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
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->data_sem);

  res = st->hw->ops->open(st->hw, &ring_buf, &ring_samples);
  if (res.code != OS_OK)
    {
      os_typed_session_finish_close(&priv->session);
      return res;
    }

  /* Strict ring geometry and runtime D-Cache line isolation checks:
   * - ring_buf != NULL and cache-line (floor 4B) aligned
   * - ring_frames >= 2 and even
   * - ring_samples == ring_frames * channel_count
   * - half-buffer byte size is a multiple of required alignment (no shared cache line)
   */
  expected_samples = st->config.ring_frames * (uint32_t)st->config.channel_count;
  if (ring_buf == NULL ||
      st->config.ring_frames < 2u ||
      (st->config.ring_frames % 2u) != 0u ||
      ring_samples != expected_samples ||
      (ring_samples % 2u) != 0u)
    {
      (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);
      os_typed_session_finish_close(&priv->session);
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  half_bytes = (uint64_t)(ring_samples / 2u) * (uint64_t)sizeof(uint16_t);
  {
    uint32_t dma_align = adc_stream_dma_align_bytes();
    if (((uintptr_t)ring_buf % dma_align) != 0u ||
        (half_bytes % dma_align) != 0u)
      {
        (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);
        os_typed_session_finish_close(&priv->session);
        return adc_stream_res(OS_ALIGNMENT_ERROR);
      }
  }

  /* Clean/invalidate circular ring cache lines before hardware DMA starts */
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  os_dma_rearm_circular_rx((const uint8_t *)ring_buf,
                           ring_samples * (uint32_t)sizeof(uint16_t));
#endif

  flags = spin_lock_irqsave(&priv->session.lock);
  st->ring_buf = ring_buf;
  st->ring_samples = ring_samples;
  st->produced_samples = 0u;
  st->consumed_samples = 0u;
  st->expected_second_half = false;
  st->stream_active = true;
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Stream state is now 100% ready to receive the very first HT interrupt
   * before hardware DMA/TIM trigger starts.
   */
  res = st->hw->ops->start(st->hw);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.closing = true;
      st->stream_active = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);

      flags = spin_lock_irqsave(&priv->session.lock);
      st->ring_buf = NULL;
      st->ring_samples = 0u;
      st->produced_samples = 0u;
      st->consumed_samples = 0u;
      st->pending_dropped_frames = 0u;
      st->pending_flags = 0u;
      st->overrun_count = 0u;
      st->error_count = 0u;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_typed_session_finish_close(&priv->session);
      return res;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_adc_stream_open(const os_adc_stream_alias *alias,
                             os_adc_stream *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_STREAM_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_ADC_STREAM, &dev);
  if (res.code != OS_OK)
    {
      return adc_stream_res(res.code);
    }

  return os_adc_stream_open_device(dev, out);
}

os_result os_adc_stream_open_path(const char *path, os_adc_stream *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ADC_STREAM_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_ADC_STREAM, &dev);
  if (res.code != OS_OK)
    {
      return adc_stream_res(res.code);
    }

  return os_adc_stream_open_device(dev, out);
}

os_result os_adc_stream_close(os_adc_stream stream, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  bool wake_reader;
  irqstate_t flags;
  os_result wres;
  os_result close_res;

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(stream.v, &slot, &gen))
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized)
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  priv = dev_priv(st);
  OS_TRY(os_typed_session_begin_close(&priv->session, stream.v, OS_DOMAIN_ADC));

  /* Pause stream delivery and wake any blocked reader without clearing
   * listener/listener_mask yet so OS_TIMEOUT rolls back completely intact.
   */
  flags = spin_lock_irqsave(&priv->session.lock);
  st->stream_active = false;
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  wres = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_ADC);
  if (wres.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      st->stream_active = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return wres;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  st->listener = NULL;
  st->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  close_res = st->hw->ops->close(st->hw, deadline);

  flags = spin_lock_irqsave(&priv->session.lock);
  st->stream_active = false;
  st->ring_buf = NULL;
  st->ring_samples = 0u;
  st->reader_busy = false;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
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
  OS_TRY(acquire_session_op(stream, true, NULL, &st));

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
  OS_TRY(acquire_session_op(stream, true, NULL, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->session.lock);
  out->total_frames  = st->total_frames;
  out->overrun_count = st->overrun_count;
  out->error_count   = st->error_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (st->hw->ops->get_calibrated != NULL)
    {
      res = st->hw->ops->get_calibrated(st->hw, &calibrated);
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
  os_adc_stream_dev *st = NULL;
  adc_stream_sync_priv *priv;
  irqstate_t flags = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if ((event_mask & ~(uint32_t)OS_ADC_STREAM_EV_ALL) != 0u)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(stream, false, NULL, &st));
  priv = dev_priv(st);

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           NULL,
                                           &flags))
    {
      release_session_op(st);
      return adc_stream_res(OS_CANCELLED);
    }

  st->listener = NULL;
  st->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing)
    {
      st->listener = listener;
      st->listener_mask = (listener != NULL) ? event_mask : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = adc_stream_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);
  release_session_op(st);
  return res;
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
  irqstate_t flags;
  os_result res;

  if (out_info != NULL)
    {
      memset(out_info, 0, sizeof(*out_info));
    }

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if (samples == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(stream, false, &start_abort_seq, &st));
  priv = dev_priv(st);
  ch_cnt = (uint32_t)st->config.channel_count;

  if (ch_cnt == 0u || sample_cap < ch_cnt)
    {
      release_session_op(st);
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  max_samples_cap = (sample_cap / ch_cnt) * ch_cnt;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->reader_busy)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(st);
      return adc_stream_res(OS_BUSY);
    }
  st->reader_busy = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  for (;;)
    {
      uint64_t copy_start;
      uint32_t to_copy;
      uint32_t ring_samples;
      uint16_t *ring_buf;
      uint32_t start_idx;
      uint32_t first_part;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          st->reader_busy = false;
          st->reader_waiting = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_session_op(st);
          return adc_stream_res(OS_CANCELLED);
        }

      {
        uint64_t avail = (st->produced_samples > st->consumed_samples)
                           ? (st->produced_samples - st->consumed_samples)
                           : 0u;
        avail = (avail / (uint64_t)ch_cnt) * (uint64_t)ch_cnt;

        if (avail == 0u)
          {
            if ((st->pending_flags & OS_ADC_STREAM_HW_ERROR) != 0u)
              {
                uint32_t dropped = st->pending_dropped_frames;
                uint32_t rflags = st->pending_flags;
                st->pending_dropped_frames = 0u;
                st->pending_flags = 0u;
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->session.lock, flags);
                if (out_info != NULL)
                  {
                    out_info->dropped_frames = dropped;
                    out_info->flags = rflags;
                  }
                release_session_op(st);
                return adc_stream_res(OS_IO_ERROR);
              }

            if (deadline.monotonic_ns == 0u)
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->session.lock, flags);
                release_session_op(st);
                return adc_stream_res(OS_TIMEOUT);
              }

            st->reader_waiting = true;
            spin_unlock_irqrestore(&priv->session.lock, flags);

            res = os_typed_sem_wait_deadline(&priv->data_sem,
                                             deadline,
                                             OS_DOMAIN_ADC);

            flags = spin_lock_irqsave(&priv->session.lock);
            st->reader_waiting = false;
            if (os_typed_session_is_aborted_locked(&priv->session,
                                                   start_abort_seq))
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->session.lock, flags);
                release_session_op(st);
                return adc_stream_res(OS_CANCELLED);
              }

            if (res.code != OS_OK &&
                st->produced_samples <= st->consumed_samples &&
                (st->pending_flags & OS_ADC_STREAM_HW_ERROR) == 0u)
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->session.lock, flags);
                release_session_op(st);
                return res;
              }
            spin_unlock_irqrestore(&priv->session.lock, flags);
            continue;
          }

        to_copy = avail > (uint64_t)max_samples_cap
                    ? max_samples_cap
                    : (uint32_t)avail;
        copy_start = st->consumed_samples;
        ring_samples = st->ring_samples;
        ring_buf = st->ring_buf;
      }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      /* Invalidate D-Cache and copy complete frames strictly outside spinlock */
      start_idx = (uint32_t)(copy_start % (uint64_t)ring_samples);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      os_dma_invalidate_circular_range(
        (const uint8_t *)ring_buf,
        ring_samples * (uint32_t)sizeof(uint16_t),
        start_idx * (uint32_t)sizeof(uint16_t),
        to_copy * (uint32_t)sizeof(uint16_t));
#endif
      first_part = ring_samples - start_idx;
      if (first_part >= to_copy)
        {
          memcpy(samples,
                 ring_buf + start_idx,
                 (size_t)to_copy * sizeof(uint16_t));
        }
      else
        {
          uint32_t second_part = to_copy - first_part;
          memcpy(samples,
                 ring_buf + start_idx,
                 (size_t)first_part * sizeof(uint16_t));
          memcpy(samples + first_part,
                 ring_buf,
                 (size_t)second_part * sizeof(uint16_t));
        }

      /* Post-copy DMA lap-around verification: in 2-half ping-pong DMA, any
       * half transition past half_samples means DMA has begun overwriting the
       * half we just copied from. Discard and retry to guarantee untorn frames.
       */
      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          st->reader_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_session_op(st);
          return adc_stream_res(OS_CANCELLED);
        }

      {
        uint32_t half_samples = ring_samples / 2u;

        if ((st->produced_samples - copy_start) > (uint64_t)half_samples ||
            st->consumed_samples > copy_start)
          {
            if ((st->produced_samples - copy_start) > (uint64_t)half_samples)
              {
                uint64_t min_valid = align_up_frame(
                    st->produced_samples - (uint64_t)half_samples, ch_cnt);
                if (st->consumed_samples < min_valid)
                  {
                    uint64_t extra_drop =
                      (min_valid - st->consumed_samples) / (uint64_t)ch_cnt;
                    st->consumed_samples = min_valid;
                    st->pending_dropped_frames =
                      sat_add_u32(st->pending_dropped_frames, extra_drop);
                    st->overrun_count++;
                  }
                st->pending_flags |= OS_ADC_STREAM_OVERRUN;
              }

            retries++;
            if (retries >= OS_ADC_STREAM_MAX_RETRY_BEFORE_TIMEOUT_CHECK &&
                os_typed_deadline_expired(deadline))
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->session.lock, flags);
                release_session_op(st);
                return adc_stream_res(OS_TIMEOUT);
              }

            spin_unlock_irqrestore(&priv->session.lock, flags);
            continue;
          }
      }

      {
        uint32_t frames_read = to_copy / ch_cnt;
        uint32_t dropped = st->pending_dropped_frames;
        uint32_t rflags = st->pending_flags | (uint32_t)OS_ADC_STREAM_ALIGNED;

        st->consumed_samples = copy_start + (uint64_t)to_copy;
        st->total_frames += (uint64_t)frames_read;
        st->pending_dropped_frames = 0u;
        st->pending_flags = 0u;
        st->reader_busy = false;
        spin_unlock_irqrestore(&priv->session.lock, flags);

        if (out_info != NULL)
          {
            out_info->frames_read    = frames_read;
            out_info->samples_read   = to_copy;
            out_info->dropped_frames = dropped;
            out_info->flags          = rflags;
          }

        release_session_op(st);
        return OS_RESULT_OK;
      }
    }
}

os_result os_adc_stream_abort(os_adc_stream stream)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  bool wake_reader;
  irqstate_t flags;

  if (!os_handle_unpack(stream.v, &slot, &gen))
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized)
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  priv = dev_priv(st);
  OS_TRY(os_typed_session_abort(&priv->session, stream.v, OS_DOMAIN_ADC));

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  return OS_RESULT_OK;
}
