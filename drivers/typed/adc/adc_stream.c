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
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  uint32_t line = os_dma_cache_line_bytes();
  return line > 4u ? line : 4u;
#else
  return 4u;
#endif
}

typedef struct adc_stream_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} adc_stream_close_waiter;

typedef struct adc_stream_sync_priv
{
  spinlock_t               lock;
  sem_t                    data_sem;
  sem_t                    listener_drain_sem;
  adc_stream_close_waiter *close_waiter;
  os_adc_stream_dev       *next_dev;
} adc_stream_sync_priv;

_Static_assert(sizeof(adc_stream_sync_priv) <=
               sizeof(((struct os_adc_stream_dev *)0)->sync_storage),
               "os_adc_stream_dev.sync_storage too small for adc_stream_sync_priv");
_Static_assert(_Alignof(adc_stream_sync_priv) <= _Alignof(uint64_t),
               "os_adc_stream_dev.sync_storage alignment mismatch");

static spinlock_t g_adc_stream_list_lock = SP_UNLOCKED;
static os_adc_stream_dev *g_adc_stream_devs_head;
static uint16_t g_next_adc_stream_slot;

static inline os_result adc_stream_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_ADC, 0u, 0u);
}

static inline adc_stream_sync_priv *dev_priv(os_adc_stream_dev *st)
{
  return (adc_stream_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline uint32_t sat_add_u32(uint32_t a, uint64_t b)
{
  uint64_t sum = (uint64_t)a + b;
  return sum > (uint64_t)UINT32_MAX ? UINT32_MAX : (uint32_t)sum;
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
  irqstate_t flags = spin_lock_irqsave(&g_adc_stream_list_lock);
  os_adc_stream_dev *cur = g_adc_stream_devs_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          break;
        }
      cur = dev_priv(cur)->next_dev;
    }

  spin_unlock_irqrestore(&g_adc_stream_list_lock, flags);
  return cur;
}

static os_result acquire_session_op(os_adc_stream handle,
                                    os_adc_stream_dev **out_st)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  irqstate_t flags;

  *out_st = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized)
    {
      return adc_stream_res(OS_NOT_FOUND);
    }

  priv = dev_priv(st);
  flags = spin_lock_irqsave(&priv->lock);
  if (!st->open || st->closing || st->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_stream_res(OS_NOT_FOUND);
    }

  st->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  *out_st = st;
  return OS_RESULT_OK;
}

static void release_session_op(os_adc_stream_dev *st)
{
  adc_stream_sync_priv *priv = dev_priv(st);
  adc_stream_close_waiter *wake_cw = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (st->active_ops > 0u)
    {
      st->active_ops--;
    }

  if (st->closing &&
      st->active_ops == 0u &&
      st->active_callbacks == 0u &&
      priv->close_waiter != NULL)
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

static void invoke_listener_unlocked(os_adc_stream_dev *st,
                                     uint32_t raw_events)
{
  adc_stream_sync_priv *priv = dev_priv(st);
  os_adc_stream_listener *cb = NULL;
  uint32_t matched = 0u;
  uint32_t drain_posts = 0u;
  adc_stream_close_waiter *wake_cw = NULL;
  irqstate_t flags;

  if (raw_events == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (st->open && !st->closing &&
      st->listener != NULL && st->listener->on_event != NULL)
    {
      matched = raw_events & st->listener_mask;
      if (matched != 0u)
        {
          cb = st->listener;
          st->active_callbacks++;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, matched);

  flags = spin_lock_irqsave(&priv->lock);
  if (st->active_callbacks > 0u)
    {
      st->active_callbacks--;
    }

  if (st->active_callbacks == 0u)
    {
      drain_posts = st->listener_drain_waiters;
      if (st->closing &&
          st->active_ops == 0u &&
          priv->close_waiter != NULL)
        {
          wake_cw = priv->close_waiter;
          priv->close_waiter = NULL;
          wake_cw->poster_claiming = true;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  while (drain_posts > 0u)
    {
      (void)nxsem_post(&priv->listener_drain_sem);
      drain_posts--;
    }

  if (wake_cw != NULL)
    {
      (void)nxsem_post(&wake_cw->sem);
    }
}

void os_adc_stream_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_adc_stream_list_lock);
  os_adc_stream_dev *cur = g_adc_stream_devs_head;

  g_adc_stream_devs_head = NULL;
  g_next_adc_stream_slot = 0u;
  spin_unlock_irqrestore(&g_adc_stream_list_lock, flags);

  while (cur != NULL)
    {
      adc_stream_sync_priv *priv = dev_priv(cur);
      os_adc_stream_dev *next = priv->next_dev;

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

          (void)nxsem_destroy(&priv->listener_drain_sem);
          (void)nxsem_destroy(&priv->data_sem);
          priv->close_waiter = NULL;
          priv->next_dev = NULL;
          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
          cur->closing = false;
          cur->stream_active = false;
          cur->ring_buf = NULL;
          cur->ring_samples = 0u;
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
  irqstate_t flags;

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
      spin_lock_init(&priv->lock);
      if (nxsem_init(&priv->data_sem, 0, 0) != 0)
        {
          return NULL;
        }
      if (nxsem_init(&priv->listener_drain_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->data_sem);
          return NULL;
        }

      st->generation = 1u;
      st->initialized = true;
    }

  st->dev = dev;
  st->hw = hw;
  st->config = *fcfg;

  flags = spin_lock_irqsave(&g_adc_stream_list_lock);
  if (!st->registered)
    {
      os_adc_stream_dev *it = g_adc_stream_devs_head;
      bool already_linked = false;

      while (it != NULL)
        {
          if (it == st)
            {
              already_linked = true;
              break;
            }
          it = dev_priv(it)->next_dev;
        }

      if (!already_linked)
        {
          st->slot_index = g_next_adc_stream_slot++;
          priv->next_dev = g_adc_stream_devs_head;
          g_adc_stream_devs_head = st;
        }
      st->registered = true;
    }
  spin_unlock_irqrestore(&g_adc_stream_list_lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (!dev->open || dev->closing || !dev->stream_active ||
      dev->ring_samples < 2u || dev->config.channel_count == 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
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
  spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (!dev->open || dev->closing || !dev->stream_active)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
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
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  invoke_listener_unlocked(dev, ev);
}

static os_result adc_stream_open_device(const os_device_desc *dev,
                                        os_adc_stream *out)
{
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  uint16_t *ring_buf = NULL;
  uint32_t ring_samples = 0u;
  uint32_t expected_samples;
  uint64_t half_bytes;
  irqstate_t flags;
  os_result res;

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
  flags = spin_lock_irqsave(&priv->lock);
  if (st->open || st->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_stream_res(OS_BUSY);
    }

  st->open = true;
  st->closing = true;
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
  st->active_ops = 0u;
  st->active_callbacks = 0u;
  st->listener_drain_waiters = 0u;
  st->abort_seq = 0u;
  st->listener = NULL;
  st->listener_mask = 0u;
  st->expected_second_half = false;
  st->reader_busy = false;
  st->reader_waiting = false;
  priv->close_waiter = NULL;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->data_sem);
  os_typed_sem_drain(&priv->listener_drain_sem);

  res = st->hw->ops->open(st->hw, &ring_buf, &ring_samples);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      st->open = false;
      st->closing = false;
      spin_unlock_irqrestore(&priv->lock, flags);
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
      flags = spin_lock_irqsave(&priv->lock);
      st->open = false;
      st->closing = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  half_bytes = (uint64_t)(ring_samples / 2u) * (uint64_t)sizeof(uint16_t);
  {
    uint32_t dma_align = adc_stream_dma_align_bytes();
    if (((uintptr_t)ring_buf % dma_align) != 0u ||
        (half_bytes % dma_align) != 0u)
      {
        (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);
        flags = spin_lock_irqsave(&priv->lock);
        st->open = false;
        st->closing = false;
        spin_unlock_irqrestore(&priv->lock, flags);
        return adc_stream_res(OS_ALIGNMENT_ERROR);
      }
  }

  flags = spin_lock_irqsave(&priv->lock);
  st->ring_buf = ring_buf;
  st->ring_samples = ring_samples;
  st->produced_samples = 0u;
  st->consumed_samples = 0u;
  st->expected_second_half = false;
  st->stream_active = true;
  st->closing = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Stream state is now 100% ready to receive the very first HT interrupt
   * before hardware DMA/TIM trigger starts.
   */
  res = st->hw->ops->start(st->hw);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      st->closing = true;
      st->stream_active = false;
      spin_unlock_irqrestore(&priv->lock, flags);

      (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);

      flags = spin_lock_irqsave(&priv->lock);
      st->open = false;
      st->closing = false;
      st->ring_buf = NULL;
      st->ring_samples = 0u;
      st->produced_samples = 0u;
      st->consumed_samples = 0u;
      st->pending_dropped_frames = 0u;
      st->pending_flags = 0u;
      st->overrun_count = 0u;
      st->error_count = 0u;
      spin_unlock_irqrestore(&priv->lock, flags);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (st->generation == 0u)
    {
      st->generation = 1u;
    }
  out->v = os_handle_pack(st->slot_index, st->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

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

  return adc_stream_open_device(dev, out);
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

  return adc_stream_open_device(dev, out);
}

os_result os_adc_stream_close(os_adc_stream stream, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_adc_stream_dev *st;
  adc_stream_sync_priv *priv;
  adc_stream_close_waiter cw;
  os_adc_stream_listener *saved_listener = NULL;
  uint32_t saved_listener_mask = 0u;
  bool cw_armed = false;
  bool wake_reader = false;
  bool need_wait = false;
  irqstate_t flags;
  os_result close_res = OS_RESULT_OK;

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
  flags = spin_lock_irqsave(&priv->lock);
  if (!st->open || st->closing || st->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_stream_res(OS_NOT_FOUND);
    }

  saved_listener = st->listener;
  saved_listener_mask = st->listener_mask;
  st->closing = true;
  st->stream_active = false;
  st->abort_seq++;
  st->listener = NULL;
  st->listener_mask = 0u;
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  need_wait = (st->active_ops > 0u || st->active_callbacks > 0u);
  if (need_wait)
    {
      memset(&cw, 0, sizeof(cw));
      (void)nxsem_init(&cw.sem, 0, 0);
      priv->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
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
              need_wait = (st->active_ops > 0u || st->active_callbacks > 0u);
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
                  st->closing = false;
                  st->stream_active = true;
                  st->listener = saved_listener;
                  st->listener_mask = saved_listener_mask;
                }
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_destroy(&cw.sem);
              if (need_wait)
                {
                  return adc_stream_res(
                      wres.code != OS_OK ? wres.code : OS_TIMEOUT);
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

  close_res = st->hw->ops->close(st->hw, deadline);

  flags = spin_lock_irqsave(&priv->lock);
  st->open = false;
  st->closing = false;
  st->stream_active = false;
  st->ring_buf = NULL;
  st->ring_samples = 0u;
  st->reader_busy = false;
  st->reader_waiting = false;
  st->generation = os_handle_next_gen(st->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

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
  OS_TRY(acquire_session_op(stream, &st));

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
  OS_TRY(acquire_session_op(stream, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->lock);
  out->total_frames  = st->total_frames;
  out->overrun_count = st->overrun_count;
  out->error_count   = st->error_count;
  spin_unlock_irqrestore(&priv->lock, flags);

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
  const uint32_t known_mask = (uint32_t)(OS_ADC_STREAM_EV_DATA_READY |
                                         OS_ADC_STREAM_EV_OVERRUN |
                                         OS_ADC_STREAM_EV_ERROR);
  os_adc_stream_dev *st = NULL;
  adc_stream_sync_priv *priv;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return adc_stream_res(OS_INVALID_CONTEXT);
    }

  if ((event_mask & ~known_mask) != 0u)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(stream, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->lock);
  st->listener = listener;
  st->listener_mask = (listener != NULL) ? event_mask : 0u;
  while (st->active_callbacks > 0u)
    {
      st->listener_drain_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);

      (void)os_typed_sem_wait_deadline(&priv->listener_drain_sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_ADC);

      flags = spin_lock_irqsave(&priv->lock);
      if (st->listener_drain_waiters > 0u)
        {
          st->listener_drain_waiters--;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(st);
  return OS_RESULT_OK;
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
  uint32_t start_abort_seq;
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

  OS_TRY(acquire_session_op(stream, &st));
  priv = dev_priv(st);
  ch_cnt = (uint32_t)st->config.channel_count;

  if (ch_cnt == 0u || sample_cap < ch_cnt)
    {
      release_session_op(st);
      return adc_stream_res(OS_INVALID_ARGUMENT);
    }

  max_samples_cap = (sample_cap / ch_cnt) * ch_cnt;

  flags = spin_lock_irqsave(&priv->lock);
  if (st->reader_busy)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(st);
      return adc_stream_res(OS_BUSY);
    }
  st->reader_busy = true;
  start_abort_seq = st->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  for (;;)
    {
      uint64_t copy_start;
      uint32_t to_copy;
      uint32_t ring_samples;
      uint16_t *ring_buf;
      uint32_t start_idx;
      uint32_t first_part;

      flags = spin_lock_irqsave(&priv->lock);
      if (st->closing || st->abort_seq != start_abort_seq)
        {
          st->reader_busy = false;
          st->reader_waiting = false;
          spin_unlock_irqrestore(&priv->lock, flags);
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
                spin_unlock_irqrestore(&priv->lock, flags);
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
                spin_unlock_irqrestore(&priv->lock, flags);
                release_session_op(st);
                return adc_stream_res(OS_TIMEOUT);
              }

            st->reader_waiting = true;
            spin_unlock_irqrestore(&priv->lock, flags);

            res = os_typed_sem_wait_deadline(&priv->data_sem,
                                             deadline,
                                             OS_DOMAIN_ADC);

            flags = spin_lock_irqsave(&priv->lock);
            st->reader_waiting = false;
            if (st->closing || st->abort_seq != start_abort_seq)
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->lock, flags);
                release_session_op(st);
                return adc_stream_res(OS_CANCELLED);
              }

            if (res.code != OS_OK &&
                st->produced_samples <= st->consumed_samples &&
                (st->pending_flags & OS_ADC_STREAM_HW_ERROR) == 0u)
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->lock, flags);
                release_session_op(st);
                return res;
              }
            spin_unlock_irqrestore(&priv->lock, flags);
            continue;
          }

        to_copy = avail > (uint64_t)max_samples_cap
                    ? max_samples_cap
                    : (uint32_t)avail;
        copy_start = st->consumed_samples;
        ring_samples = st->ring_samples;
        ring_buf = st->ring_buf;
      }
      spin_unlock_irqrestore(&priv->lock, flags);

      /* Invalidate D-Cache and copy complete frames strictly outside spinlock */
      start_idx = (uint32_t)(copy_start % (uint64_t)ring_samples);
      first_part = ring_samples - start_idx;
      if (first_part >= to_copy)
        {
          if (st->hw->ops->invalidate_ring != NULL)
            {
              st->hw->ops->invalidate_ring(st->hw, start_idx, to_copy);
            }
          memcpy(samples,
                 ring_buf + start_idx,
                 (size_t)to_copy * sizeof(uint16_t));
        }
      else
        {
          uint32_t second_part = to_copy - first_part;
          if (st->hw->ops->invalidate_ring != NULL)
            {
              st->hw->ops->invalidate_ring(st->hw, start_idx, first_part);
            }
          memcpy(samples,
                 ring_buf + start_idx,
                 (size_t)first_part * sizeof(uint16_t));

          if (st->hw->ops->invalidate_ring != NULL)
            {
              st->hw->ops->invalidate_ring(st->hw, 0u, second_part);
            }
          memcpy(samples + first_part,
                 ring_buf,
                 (size_t)second_part * sizeof(uint16_t));
        }

      /* Post-copy DMA lap-around verification: in 2-half ping-pong DMA, any
       * half transition past half_samples means DMA has begun overwriting the
       * half we just copied from. Discard and retry to guarantee untorn frames.
       */
      flags = spin_lock_irqsave(&priv->lock);
      if (st->closing || st->abort_seq != start_abort_seq)
        {
          st->reader_busy = false;
          spin_unlock_irqrestore(&priv->lock, flags);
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
                deadline.monotonic_ns != 0u &&
                deadline.monotonic_ns != UINT64_MAX &&
                os_typed_now_ns() >= deadline.monotonic_ns)
              {
                st->reader_busy = false;
                spin_unlock_irqrestore(&priv->lock, flags);
                release_session_op(st);
                return adc_stream_res(OS_TIMEOUT);
              }

            spin_unlock_irqrestore(&priv->lock, flags);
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
        spin_unlock_irqrestore(&priv->lock, flags);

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
  bool wake_reader = false;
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
  flags = spin_lock_irqsave(&priv->lock);
  if (!st->open || st->closing || st->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return adc_stream_res(OS_NOT_FOUND);
    }

  st->abort_seq++;
  wake_reader = st->reader_waiting;
  st->reader_waiting = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->data_sem);
    }

  return OS_RESULT_OK;
}
