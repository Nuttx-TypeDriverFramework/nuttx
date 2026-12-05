#ifdef __NuttX__
#  include <nuttx/clock.h>
#  include <nuttx/config.h>
#  include <nuttx/wdog.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <string.h>

typedef struct gpio_sync_state
{
#ifdef __NuttX__
  struct wdog_s debounce_wdog;
#endif
  sem_t wait_sem;
  sem_t quiesce_sem;
  mutex_t irq_cfg_lock;
  mutex_t listener_lock;
  os_gpio_dev *next_dev;
  spinlock_t lock;
} gpio_sync_state;

_Static_assert(sizeof(gpio_sync_state) <=
               sizeof(((struct os_gpio_dev *)0)->sync_storage),
               "os_gpio_dev.sync_storage too small for gpio_sync_state");
_Static_assert(_Alignof(gpio_sync_state) <= _Alignof(uint64_t),
               "os_gpio_dev.sync_storage alignment mismatch");

static spinlock_t g_gpio_list_lock = SP_UNLOCKED;
static os_gpio_dev *g_gpio_devs_head;
static uint16_t g_next_gpio_slot;

static inline os_result gpio_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_GPIO, 0u, 0u);
}

static inline gpio_sync_state *dev_priv(os_gpio_dev *line)
{
  return (gpio_sync_state *)(uintptr_t)line->sync_storage;
}

static inline os_gpio_level phys_to_logical(bool phys_high, bool active_low)
{
  bool active = active_low ? !phys_high : phys_high;
  return active ? OS_GPIO_ACTIVE : OS_GPIO_INACTIVE;
}

static inline bool logical_to_phys(os_gpio_level level, bool active_low)
{
  bool active = (level == OS_GPIO_ACTIVE);
  return active_low ? !active : active;
}

static inline os_gpio_edge level_to_edge(os_gpio_level level)
{
  return (level == OS_GPIO_ACTIVE)
           ? OS_GPIO_EDGE_ACTIVATE
           : OS_GPIO_EDGE_DEACTIVATE;
}

static uint32_t logical_edge_mask_to_phys(uint32_t logical_mask,
                                          bool active_low)
{
  uint32_t phys = OS_GPIO_PHYS_EDGE_NONE;

  if ((logical_mask & OS_GPIO_EDGE_ACTIVATE) != 0u)
    {
      phys |= active_low ? OS_GPIO_PHYS_EDGE_FALLING
                         : OS_GPIO_PHYS_EDGE_RISING;
    }

  if ((logical_mask & OS_GPIO_EDGE_DEACTIVATE) != 0u)
    {
      phys |= active_low ? OS_GPIO_PHYS_EDGE_RISING
                         : OS_GPIO_PHYS_EDGE_FALLING;
    }

  return phys;
}

static uint32_t compute_desired_phys_edge_locked(const os_gpio_dev *line)
{
  uint32_t effective_logical;

  if (!line->open || line->closing ||
      (line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      return OS_GPIO_PHYS_EDGE_NONE;
    }

  effective_logical = line->listener_mask | line->wait_mask;
  if (effective_logical == OS_GPIO_EDGE_NONE)
    {
      return OS_GPIO_PHYS_EDGE_NONE;
    }

  /* Software debounce tracks transitions in both directions so press-release
   * cycles and short EMI glitches are accurately resolved on stable readback.
   */
  if (line->config.debounce_ms > 0u)
    {
      return OS_GPIO_PHYS_EDGE_BOTH;
    }

  return logical_edge_mask_to_phys(effective_logical, line->config.active_low);
}

static void cancel_debounce_timer(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  irqstate_t flags;

#ifdef __NuttX__
  (void)wd_cancel(&priv->debounce_wdog);
#endif

  flags = spin_lock_irqsave(&priv->lock);
  line->debounce_pending = false;
  spin_unlock_irqrestore(&priv->lock, flags);
}

static os_result sync_hw_irq_edge(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  os_result res = OS_RESULT_OK;

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u ||
      line->hw == NULL || line->hw->ops == NULL ||
      line->hw->ops->set_irq_edge == NULL)
    {
      return OS_RESULT_OK;
    }

  if (nxmutex_lock(&priv->irq_cfg_lock) != 0)
    {
      return gpio_res(OS_IO_ERROR);
    }

  for (; ; )
    {
      irqstate_t flags = spin_lock_irqsave(&priv->lock);
      uint32_t desired_phys = compute_desired_phys_edge_locked(line);
      uint32_t prev_phys = line->hw_phys_edge_mask;
      uint32_t seq = line->irq_cfg_seq;

      if (desired_phys == prev_phys)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (prev_phys == OS_GPIO_PHYS_EDGE_NONE &&
          desired_phys != OS_GPIO_PHYS_EDGE_NONE &&
          line->hw->ops->read_phys != NULL)
        {
          bool cur_high = false;
          if (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK)
            {
              flags = spin_lock_irqsave(&priv->lock);
              line->stable_phys_high = cur_high;
              spin_unlock_irqrestore(&priv->lock, flags);
            }
        }

      res = line->hw->ops->set_irq_edge(line->hw, desired_phys);
      if (res.code != OS_OK)
        {
          break;
        }

      if (desired_phys == OS_GPIO_PHYS_EDGE_NONE)
        {
          cancel_debounce_timer(line);
        }

      flags = spin_lock_irqsave(&priv->lock);
      line->hw_phys_edge_mask = desired_phys;
      if (line->irq_cfg_seq == seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  (void)nxmutex_unlock(&priv->irq_cfg_lock);
  return res;
}

static os_gpio_dev *find_dev_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_gpio_list_lock);
  os_gpio_dev *cur = g_gpio_devs_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          break;
        }
      cur = dev_priv(cur)->next_dev;
    }

  spin_unlock_irqrestore(&g_gpio_list_lock, flags);
  return cur;
}

static os_result acquire_session_op(os_gpio handle, os_gpio_dev **out_line)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_gpio_dev *line;
  gpio_sync_state *priv;
  irqstate_t flags;

  *out_line = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return gpio_res(OS_NOT_FOUND);
    }

  line = find_dev_by_slot(slot);
  if (line == NULL || !line->initialized)
    {
      return gpio_res(OS_NOT_FOUND);
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->lock);
  if (!line->open || line->closing || line->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return gpio_res(OS_NOT_FOUND);
    }

  line->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  *out_line = line;
  return OS_RESULT_OK;
}

static void release_session_op(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  bool notify_close = false;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (line->active_ops > 0u)
    {
      line->active_ops--;
    }
  if (line->closing && line->active_ops == 0u && line->active_callbacks == 0u)
    {
      notify_close = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (notify_close)
    {
      (void)nxsem_post(&priv->quiesce_sem);
    }
}

static void notify_callback_done(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  uint32_t posts = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (line->active_callbacks > 0u)
    {
      line->active_callbacks--;
    }
  if (line->active_callbacks == 0u)
    {
      posts = line->listener_drain_waiters;
      if (line->closing && line->active_ops == 0u)
        {
          posts++;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  while (posts > 0u)
    {
      (void)nxsem_post(&priv->quiesce_sem);
      posts--;
    }
}

static void dispatch_confirmed_edge(os_gpio_dev *line,
                                    bool phys_high,
                                    uint64_t timestamp_ns)
{
  gpio_sync_state *priv = dev_priv(line);
  os_gpio_level level;
  os_gpio_edge edge;
  os_gpio_event ev;
  os_gpio_listener *cb = NULL;
  bool wake_waiter = false;
  irqstate_t flags;

  level = phys_to_logical(phys_high, line->config.active_low);
  edge = level_to_edge(level);

  flags = spin_lock_irqsave(&priv->lock);
  if (!line->open || line->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  line->stable_phys_high = phys_high;

  if (((line->listener_mask | line->wait_mask) & (uint32_t)edge) == 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  line->edge_count++;
  line->event_seq++;

  ev.timestamp_ns = timestamp_ns;
  ev.edge = edge;
  ev.level = level;
  ev.seq = line->event_seq;

  if (line->wait_busy && !line->wait_event_ready &&
      (line->wait_mask & (uint32_t)edge) != 0u)
    {
      line->pending_wait_event = ev;
      line->wait_event_ready = true;
      wake_waiter = true;
    }

  if (line->listener != NULL &&
      line->listener->on_edge != NULL &&
      (line->listener_mask & (uint32_t)edge) != 0u)
    {
      cb = line->listener;
      line->active_callbacks++;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  if (cb != NULL)
    {
      cb->on_edge(cb, &ev);
      notify_callback_done(line);
    }
}

#ifdef __NuttX__
static void gpio_debounce_wdog_cb(wdparm_t arg)
{
  os_gpio_dev *line = (os_gpio_dev *)(uintptr_t)arg;
  gpio_sync_state *priv;
  bool prev_stable;
  bool cur_high = false;
  irqstate_t flags;

  if (line == NULL || !line->initialized ||
      line->hw == NULL || line->hw->ops == NULL ||
      line->hw->ops->read_phys == NULL)
    {
      return;
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->lock);
  if (!line->open || line->closing || !line->debounce_pending)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }
  line->debounce_pending = false;
  prev_stable = line->stable_phys_high;
  line->active_callbacks++;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK &&
      cur_high != prev_stable)
    {
      dispatch_confirmed_edge(line, cur_high, os_typed_now_ns());
    }

  notify_callback_done(line);
}
#endif

void os_gpio_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_gpio_list_lock);
  os_gpio_dev *cur = g_gpio_devs_head;

  g_gpio_devs_head = NULL;
  g_next_gpio_slot = 0u;
  spin_unlock_irqrestore(&g_gpio_list_lock, flags);

  while (cur != NULL)
    {
      gpio_sync_state *priv = dev_priv(cur);
      os_gpio_dev *next = priv->next_dev;

      if (cur->initialized)
        {
          if ((cur->config.caps & OS_GPIO_CAP_IRQ) != 0u &&
              cur->hw != NULL && cur->hw->ops != NULL &&
              cur->hw->ops->set_irq_edge != NULL)
            {
              (void)cur->hw->ops->set_irq_edge(cur->hw, OS_GPIO_PHYS_EDGE_NONE);
            }

#ifdef __NuttX__
          (void)wd_cancel(&priv->debounce_wdog);
#endif

          if (cur->open && cur->hw != NULL && cur->hw->ops != NULL &&
              cur->hw->ops->shutdown != NULL)
            {
              (void)cur->hw->ops->shutdown(cur->hw);
            }

          (void)nxmutex_destroy(&priv->listener_lock);
          (void)nxmutex_destroy(&priv->irq_cfg_lock);
          (void)nxsem_destroy(&priv->wait_sem);
          (void)nxsem_destroy(&priv->quiesce_sem);

          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
          cur->closing = false;
          cur->listener = NULL;
          cur->listener_mask = 0u;
          cur->wait_mask = 0u;
          cur->wait_busy = false;
          cur->wait_event_ready = false;
          cur->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
          cur->debounce_pending = false;
          cur->has_last_debounce = false;
        }

      cur = next;
    }
}

os_gpio_dev *os_gpio_backend_register(const os_device_desc *dev,
                                      os_gpio_backend *hw)
{
  os_gpio_dev *line;
  const os_gpio_family_config_t *fcfg;
  const os_gpio_backend_ops *ops;
  gpio_sync_state *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_GPIO || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->read_phys == NULL)
    {
      return NULL;
    }

  fcfg = (const os_gpio_family_config_t *)(uintptr_t)dev->family_config;
  if ((fcfg->caps & ~(OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT | OS_GPIO_CAP_IRQ)) != 0u)
    {
      return NULL;
    }
  if (fcfg->initial_direction > OS_GPIO_DIR_OUTPUT ||
      fcfg->initial_drive > OS_GPIO_DRIVE_OPEN_DRAIN ||
      fcfg->initial_pull > OS_GPIO_PULL_DOWN ||
      fcfg->initial_level > OS_GPIO_ACTIVE)
    {
      return NULL;
    }
  if ((fcfg->caps & OS_GPIO_CAP_OUTPUT) != 0u && ops->write_phys == NULL)
    {
      return NULL;
    }
  if ((fcfg->caps & OS_GPIO_CAP_IRQ) != 0u && ops->set_irq_edge == NULL)
    {
      return NULL;
    }
  if ((fcfg->caps & OS_GPIO_CAP_IRQ) == 0u && fcfg->debounce_ms > 0u)
    {
      return NULL;
    }
  if (fcfg->debounce_ms > 60000u)
    {
      return NULL;
    }
  if (fcfg->initial_direction == OS_GPIO_DIR_OUTPUT &&
      (fcfg->caps & OS_GPIO_CAP_IRQ) != 0u)
    {
      return NULL;
    }
  if (fcfg->initial_direction == OS_GPIO_DIR_INPUT &&
      (fcfg->caps & OS_GPIO_CAP_OUTPUT) != 0u)
    {
      return NULL;
    }

  line = (os_gpio_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(line);

  if (!line->initialized)
    {
      memset(line, 0, sizeof(*line));
      spin_lock_init(&priv->lock);
      if (nxsem_init(&priv->wait_sem, 0, 0) != 0)
        {
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->wait_sem, SEM_PRIO_NONE);

      if (nxsem_init(&priv->quiesce_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->wait_sem);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->quiesce_sem, SEM_PRIO_NONE);

      if (nxmutex_init(&priv->irq_cfg_lock) != 0)
        {
          (void)nxsem_destroy(&priv->quiesce_sem);
          (void)nxsem_destroy(&priv->wait_sem);
          return NULL;
        }

      if (nxmutex_init(&priv->listener_lock) != 0)
        {
          (void)nxmutex_destroy(&priv->irq_cfg_lock);
          (void)nxsem_destroy(&priv->quiesce_sem);
          (void)nxsem_destroy(&priv->wait_sem);
          return NULL;
        }

      line->generation = 1u;
      line->initialized = true;
    }

  line->dev = dev;
  line->hw = hw;
  line->config = *fcfg;
  line->stable_phys_high = logical_to_phys(fcfg->initial_level, fcfg->active_low);

  flags = spin_lock_irqsave(&g_gpio_list_lock);
  if (!line->registered)
    {
      os_gpio_dev *it = g_gpio_devs_head;
      bool already_linked = false;

      while (it != NULL)
        {
          if (it == line)
            {
              already_linked = true;
              break;
            }
          it = dev_priv(it)->next_dev;
        }

      if (!already_linked)
        {
          line->slot_index = g_next_gpio_slot++;
          priv->next_dev = g_gpio_devs_head;
          g_gpio_devs_head = line;
        }
      line->registered = true;
    }
  spin_unlock_irqrestore(&g_gpio_list_lock, flags);

  return line;
}

void os_gpio_backend_irq_event(os_gpio_dev *line, bool current_phys_high)
{
  gpio_sync_state *priv;

  if (line == NULL || !line->initialized)
    {
      return;
    }

  if (line->config.debounce_ms == 0u)
    {
      dispatch_confirmed_edge(line, current_phys_high, os_typed_now_ns());
      return;
    }

  priv = dev_priv(line);

#ifdef __NuttX__
  {
    irqstate_t flags;
    bool start_wdog = false;

    flags = spin_lock_irqsave(&priv->lock);
    if (line->open && !line->closing &&
        (line->listener_mask | line->wait_mask) != 0u)
      {
        line->debounce_pending = true;
        line->active_callbacks++;
        start_wdog = true;
      }
    spin_unlock_irqrestore(&priv->lock, flags);

    if (start_wdog)
      {
        clock_t ticks = MSEC2TICK((clock_t)line->config.debounce_ms);
        bool need_cancel = false;
        int wd_ret;

        if (ticks <= 0)
          {
            ticks = 1;
          }
        else if (ticks > (clock_t)WDOG_MAX_DELAY)
          {
            ticks = (clock_t)WDOG_MAX_DELAY;
          }

        wd_ret = wd_start(&priv->debounce_wdog, ticks,
                          gpio_debounce_wdog_cb, (wdparm_t)(uintptr_t)line);

        flags = spin_lock_irqsave(&priv->lock);
        if (wd_ret < 0 || line->closing || !line->debounce_pending)
          {
            line->debounce_pending = false;
            need_cancel = true;
          }
        spin_unlock_irqrestore(&priv->lock, flags);

        if (need_cancel)
          {
            (void)wd_cancel(&priv->debounce_wdog);
          }

        notify_callback_done(line);
      }

    (void)current_phys_high;
  }
#else
  /* Host environment (no kernel tick wdog): monotonic timestamp debounce window
   * with zero background threads.
   */
  {
    uint64_t now_ns = os_typed_now_ns();
    uint64_t debounce_ns = (uint64_t)line->config.debounce_ms * UINT64_C(1000000);
    irqstate_t flags = spin_lock_irqsave(&priv->lock);

    if (!line->open || line->closing ||
        (line->listener_mask | line->wait_mask) == 0u)
      {
        spin_unlock_irqrestore(&priv->lock, flags);
        return;
      }

    if (line->has_last_debounce &&
        now_ns >= line->last_debounce_ns &&
        (now_ns - line->last_debounce_ns) < debounce_ns)
      {
        spin_unlock_irqrestore(&priv->lock, flags);
        return;
      }

    if (current_phys_high == line->stable_phys_high)
      {
        spin_unlock_irqrestore(&priv->lock, flags);
        return;
      }

    line->last_debounce_ns = now_ns;
    line->has_last_debounce = true;
    spin_unlock_irqrestore(&priv->lock, flags);

    dispatch_confirmed_edge(line, current_phys_high, now_ns);
  }
#endif
}

os_result os_gpio_open_device(const struct os_device_desc *dev, os_gpio *out)
{
  os_gpio_dev *line;
  gpio_sync_state *priv;
  bool init_high;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (dev == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_GPIO)
    {
      return gpio_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return gpio_res(OS_UNAVAILABLE);
    }

  line = (os_gpio_dev *)(uintptr_t)dev->runtime;
  if (!line->initialized || !line->registered ||
      line->hw == NULL || line->hw->ops == NULL)
    {
      return gpio_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->lock);
  if (line->open || line->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return gpio_res(OS_BUSY);
    }

  line->open = true;
  line->closing = false;
  line->listener = NULL;
  line->listener_mask = 0u;
  line->wait_mask = 0u;
  line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
  line->irq_cfg_seq = 0u;
  line->edge_count = 0u;
  line->event_seq = 0u;
  line->abort_seq = 0u;
  line->active_ops = 0u;
  line->active_callbacks = 0u;
  line->listener_drain_waiters = 0u;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->debounce_pending = false;
  line->has_last_debounce = false;
  line->last_debounce_ns = 0u;
  memset(&line->pending_wait_event, 0, sizeof(line->pending_wait_event));
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->wait_sem);
  os_typed_sem_drain(&priv->quiesce_sem);

  init_high = logical_to_phys(line->config.initial_level, line->config.active_low);
  if (line->hw->ops->read_phys != NULL)
    {
      bool hw_high = init_high;
      if (line->hw->ops->read_phys(line->hw, &hw_high).code == OS_OK)
        {
          init_high = hw_high;
        }
    }

  if ((line->config.caps & OS_GPIO_CAP_IRQ) != 0u &&
      line->hw->ops->set_irq_edge != NULL)
    {
      res = line->hw->ops->set_irq_edge(line->hw, OS_GPIO_PHYS_EDGE_NONE);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          line->open = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  line->stable_phys_high = init_high;
  if (line->generation == 0u)
    {
      line->generation = 1u;
    }
  out->v = os_handle_pack(line->slot_index, line->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_gpio_open(const os_gpio_alias *alias, os_gpio *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_GPIO, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, OS_DOMAIN_GPIO, 0u, 0u);
    }

  return os_gpio_open_device(dev, out);
}

os_result os_gpio_open_path(const char *path, os_gpio *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (path == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_GPIO, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, OS_DOMAIN_GPIO, 0u, 0u);
    }

  return os_gpio_open_device(dev, out);
}

os_result os_gpio_close(os_gpio gpio, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_gpio_dev *line;
  gpio_sync_state *priv;
  bool wake_waiter;
  bool need_wait;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(gpio.v, &slot, &gen))
    {
      return gpio_res(OS_NOT_FOUND);
    }

  line = find_dev_by_slot(slot);
  if (line == NULL || !line->initialized)
    {
      return gpio_res(OS_NOT_FOUND);
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->lock);
  if (!line->open || line->closing || line->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return gpio_res(OS_NOT_FOUND);
    }

  line->closing = true;
  line->abort_seq++;
  line->listener = NULL;
  line->listener_mask = 0u;
  line->irq_cfg_seq++;
  wake_waiter = line->wait_busy;
  need_wait = (line->active_ops > 0u || line->active_callbacks > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Disarm hardware EXTI and cancel debounce timer first so no new callbacks start */
  (void)sync_hw_irq_edge(line);
  cancel_debounce_timer(line);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  while (need_wait)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (line->active_ops > 0u || line->active_callbacks > 0u);
      if (!need_wait)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      if (line->listener_drain_waiters > 0u && line->active_callbacks == 0u)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          if (deadline.monotonic_ns == 0u ||
              (deadline.monotonic_ns != UINT64_MAX &&
               os_typed_now_ns() >= deadline.monotonic_ns))
            {
              flags = spin_lock_irqsave(&priv->lock);
              need_wait = (line->active_ops > 0u || line->active_callbacks > 0u);
              if (need_wait)
                {
                  line->closing = false;
                  spin_unlock_irqrestore(&priv->lock, flags);
                  return gpio_res(OS_TIMEOUT);
                }
              spin_unlock_irqrestore(&priv->lock, flags);
              break;
            }
          (void)nxsem_post(&priv->quiesce_sem);
          os_typed_sleep_us(100u);
          continue;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->quiesce_sem,
                                        deadline,
                                        OS_DOMAIN_GPIO);
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (line->active_ops > 0u || line->active_callbacks > 0u);
      if (need_wait && wres.code != OS_OK)
        {
          line->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return wres;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  if (line->hw != NULL && line->hw->ops != NULL &&
      line->hw->ops->shutdown != NULL)
    {
      (void)line->hw->ops->shutdown(line->hw);
    }

  flags = spin_lock_irqsave(&priv->lock);
  line->listener = NULL;
  line->listener_mask = 0u;
  line->wait_mask = 0u;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
  line->debounce_pending = false;
  line->has_last_debounce = false;
  line->open = false;
  line->closing = false;
  line->generation = os_handle_next_gen(line->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_gpio_read(os_gpio gpio, os_gpio_level *out_level)
{
  os_gpio_dev *line = NULL;
  bool phys_high = false;
  os_result res;

  if (out_level == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  *out_level = OS_GPIO_INACTIVE;
  OS_TRY(acquire_session_op(gpio, &line));

  res = line->hw->ops->read_phys(line->hw, &phys_high);
  if (res.code == OS_OK)
    {
      *out_level = phys_to_logical(phys_high, line->config.active_low);
    }

  release_session_op(line);
  return res;
}

os_result os_gpio_write(os_gpio gpio, os_gpio_level level)
{
  os_gpio_dev *line = NULL;
  bool phys_high;
  os_result res;

  if (level != OS_GPIO_INACTIVE && level != OS_GPIO_ACTIVE)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(gpio, &line));

  if ((line->config.caps & OS_GPIO_CAP_OUTPUT) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_PERMISSION_DENIED);
    }

  phys_high = logical_to_phys(level, line->config.active_low);
  res = line->hw->ops->write_phys(line->hw, phys_high);

  release_session_op(line);
  return res;
}

os_result os_gpio_toggle(os_gpio gpio)
{
  os_gpio_dev *line = NULL;
  os_result res;

  OS_TRY(acquire_session_op(gpio, &line));

  if ((line->config.caps & OS_GPIO_CAP_OUTPUT) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_PERMISSION_DENIED);
    }

  if (line->hw->ops->toggle_phys != NULL)
    {
      res = line->hw->ops->toggle_phys(line->hw);
    }
  else
    {
      bool cur_high = false;
      res = line->hw->ops->read_phys(line->hw, &cur_high);
      if (res.code == OS_OK)
        {
          res = line->hw->ops->write_phys(line->hw, !cur_high);
        }
    }

  release_session_op(line);
  return res;
}

os_result os_gpio_get_info(os_gpio gpio, os_gpio_info *out)
{
  os_gpio_dev *line = NULL;

  if (out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(gpio, &line));

  out->direction   = line->config.initial_direction;
  out->drive       = line->config.initial_drive;
  out->pull        = line->config.initial_pull;
  out->caps        = line->config.caps;
  out->debounce_ms = line->config.debounce_ms;
  out->active_low  = line->config.active_low;

  release_session_op(line);
  return OS_RESULT_OK;
}

os_result os_gpio_get_state(os_gpio gpio, os_gpio_state *out)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(gpio, &line));
  priv = dev_priv(line);

  flags = spin_lock_irqsave(&priv->lock);
  out->edge_count = line->edge_count;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(line);
  return OS_RESULT_OK;
}

os_result os_gpio_set_listener(os_gpio gpio,
                               os_gpio_listener *listener,
                               uint32_t edge_mask)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  os_gpio_listener *old_listener;
  uint32_t new_mask;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_edge == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  if ((edge_mask & ~OS_GPIO_EDGE_BOTH) != 0u)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(gpio, &line));

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(line);
  new_mask = (listener != NULL) ? edge_mask : OS_GPIO_EDGE_NONE;

  if (nxmutex_lock(&priv->listener_lock) != 0)
    {
      release_session_op(line);
      return gpio_res(OS_IO_ERROR);
    }

  /* Step 1: Detach old listener so no new callbacks can enter, disarm HW if idle */
  flags = spin_lock_irqsave(&priv->lock);
  if (line->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxmutex_unlock(&priv->listener_lock);
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }
  old_listener = line->listener;
  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)sync_hw_irq_edge(line);

  /* Step 2: Drain any in-flight callback referencing the old listener (zero UAF) */
  if (old_listener != NULL)
    {
      for (; ; )
        {
          flags = spin_lock_irqsave(&priv->lock);
          if (line->active_callbacks == 0u)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              break;
            }
          line->listener_drain_waiters++;
          spin_unlock_irqrestore(&priv->lock, flags);

          (void)os_typed_sem_wait_deadline(&priv->quiesce_sem,
                                           OS_DEADLINE_INFINITE,
                                           OS_DOMAIN_GPIO);

          flags = spin_lock_irqsave(&priv->lock);
          if (line->listener_drain_waiters > 0u)
            {
              line->listener_drain_waiters--;
            }
          spin_unlock_irqrestore(&priv->lock, flags);
        }
    }

  /* Step 3: Install new listener (if not closing) and synchronize HW EXTI */
  flags = spin_lock_irqsave(&priv->lock);
  if (line->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxmutex_unlock(&priv->listener_lock);
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }
  line->listener = listener;
  line->listener_mask = new_mask;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = sync_hw_irq_edge(line);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      line->listener = NULL;
      line->listener_mask = OS_GPIO_EDGE_NONE;
      line->irq_cfg_seq++;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)sync_hw_irq_edge(line);
    }

  (void)nxmutex_unlock(&priv->listener_lock);
  release_session_op(line);
  return res;
}

os_result os_gpio_wait_edge(os_gpio gpio,
                            uint32_t edge_mask,
                            os_gpio_event *out_event,
                            os_deadline deadline)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  if (out_event != NULL)
    {
      memset(out_event, 0, sizeof(*out_event));
    }

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (out_event == NULL ||
      edge_mask == OS_GPIO_EDGE_NONE ||
      (edge_mask & ~OS_GPIO_EDGE_BOTH) != 0u)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(gpio, &line));

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->lock);
  if (line->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }
  if (line->wait_busy)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(line);
      return gpio_res(OS_BUSY);
    }
  start_abort_seq = line->abort_seq;
  line->wait_busy = true;
  line->wait_event_ready = false;
  line->wait_mask = OS_GPIO_EDGE_NONE;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Drain stale semaphore tokens before arming wait_mask */
  os_typed_sem_drain(&priv->wait_sem);

  flags = spin_lock_irqsave(&priv->lock);
  if (line->closing || line->abort_seq != start_abort_seq)
    {
      line->wait_busy = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }
  line->wait_mask = edge_mask;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = sync_hw_irq_edge(line);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      line->wait_mask = OS_GPIO_EDGE_NONE;
      line->wait_busy = false;
      line->wait_event_ready = false;
      line->irq_cfg_seq++;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)sync_hw_irq_edge(line);
      release_session_op(line);
      return res;
    }

  for (; ; )
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (line->wait_event_ready)
        {
          *out_event = line->pending_wait_event;
          line->wait_event_ready = false;
          res = OS_RESULT_OK;
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      if (line->closing || line->abort_seq != start_abort_seq)
        {
          res = gpio_res(OS_CANCELLED);
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      res = os_typed_sem_wait_deadline(&priv->wait_sem, deadline,
                                       OS_DOMAIN_GPIO);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          if (line->wait_event_ready)
            {
              *out_event = line->pending_wait_event;
              line->wait_event_ready = false;
              res = OS_RESULT_OK;
            }
          else if (line->closing || line->abort_seq != start_abort_seq)
            {
              res = gpio_res(OS_CANCELLED);
            }
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  line->wait_mask = OS_GPIO_EDGE_NONE;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)sync_hw_irq_edge(line);
  release_session_op(line);
  return res;
}

os_result os_gpio_abort(os_gpio gpio)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_gpio_dev *line;
  gpio_sync_state *priv;
  bool wake_waiter;
  irqstate_t flags;

  if (!os_handle_unpack(gpio.v, &slot, &gen))
    {
      return gpio_res(OS_NOT_FOUND);
    }

  line = find_dev_by_slot(slot);
  if (line == NULL || !line->initialized)
    {
      return gpio_res(OS_NOT_FOUND);
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->lock);
  if (!line->open || line->closing || line->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return gpio_res(OS_NOT_FOUND);
    }

  line->abort_seq++;
  wake_waiter = line->wait_busy;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  return OS_RESULT_OK;
}
