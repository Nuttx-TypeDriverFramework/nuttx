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
  struct wdog_s          debounce_wdog;
#endif
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       irq_cfg_lock;
  sem_t                  wait_sem;
} gpio_sync_state;

_Static_assert(sizeof(gpio_sync_state) <=
               sizeof(((struct os_gpio_dev *)0)->sync_storage),
               "os_gpio_dev.sync_storage too small for gpio_sync_state");
_Static_assert(_Alignof(gpio_sync_state) <= _Alignof(uint64_t),
               "os_gpio_dev.sync_storage alignment mismatch");

static os_typed_registry g_gpio_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result gpio_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_GPIO, 0u, 0u);
}

static inline gpio_sync_state *dev_priv(os_gpio_dev *line)
{
  return (gpio_sync_state *)(uintptr_t)line->sync_storage;
}

static inline const gpio_sync_state *dev_priv_const(const os_gpio_dev *line)
{
  return (const gpio_sync_state *)(uintptr_t)line->sync_storage;
}

static inline os_gpio_dev *gpio_from_reg_node(os_typed_reg_node *node)
{
  gpio_sync_state *priv = OS_CONTAINER_OF(node, gpio_sync_state, reg_node);
  return (os_gpio_dev *)(uintptr_t)((uintptr_t)priv -
                                    offsetof(os_gpio_dev, sync_storage));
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
  const gpio_sync_state *priv = dev_priv_const(line);
  uint32_t effective_logical;

  if (!priv->session.open || priv->session.closing ||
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

  flags = spin_lock_irqsave(&priv->session.lock);
  line->debounce_pending = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);
}

static os_result sync_hw_irq_edge(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  os_result res;

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u ||
      line->hw == NULL || line->hw->ops == NULL ||
      line->hw->ops->set_irq_edge == NULL)
    {
      return OS_RESULT_OK;
    }

  res = os_typed_pi_lock_acquire(&priv->irq_cfg_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_GPIO);
  if (res.code != OS_OK)
    {
      return res;
    }

  for (; ; )
    {
      irqstate_t flags = spin_lock_irqsave(&priv->session.lock);
      uint32_t desired_phys = compute_desired_phys_edge_locked(line);
      uint32_t prev_phys = line->hw_phys_edge_mask;
      uint32_t seq = line->irq_cfg_seq;
      bool is_closing = priv->session.closing;

      if (desired_phys == prev_phys)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (prev_phys == OS_GPIO_PHYS_EDGE_NONE &&
          desired_phys != OS_GPIO_PHYS_EDGE_NONE &&
          line->hw->ops->read_phys != NULL)
        {
          bool cur_high = false;
          if (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              line->stable_phys_high = cur_high;
              spin_unlock_irqrestore(&priv->session.lock, flags);
            }
        }

      res = line->hw->ops->set_irq_edge(line->hw, desired_phys);
      if (res.code != OS_OK)
        {
          break;
        }

      if (desired_phys == OS_GPIO_PHYS_EDGE_NONE && !is_closing)
        {
          cancel_debounce_timer(line);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      line->hw_phys_edge_mask = desired_phys;
      if (line->irq_cfg_seq == seq)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->irq_cfg_lock);
  return res;
}

static os_gpio_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_gpio_reg, slot);
  return node != NULL ? gpio_from_reg_node(node) : NULL;
}

static os_result acquire_session_op(os_gpio handle,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_gpio_dev **out_line)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_gpio_dev *line;
  os_result res;

  *out_line = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return gpio_res(OS_NOT_FOUND);
    }

  line = find_dev_by_slot(slot);
  if (line == NULL || !line->initialized)
    {
      return gpio_res(OS_NOT_FOUND);
    }

  res = os_typed_session_acquire_op(&dev_priv(line)->session,
                                    handle.v,
                                    OS_DOMAIN_GPIO,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_line = line;
  return OS_RESULT_OK;
}

static void release_session_op(os_gpio_dev *line)
{
  os_typed_session_release_op(&dev_priv(line)->session);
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

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  line->stable_phys_high = phys_high;

  if (((line->listener_mask | line->wait_mask) & (uint32_t)edge) == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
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
      (line->listener_mask & (uint32_t)edge) != 0u &&
      priv->session.active_ops < UINT32_MAX &&
      os_typed_listener_slot_enter_locked(&priv->listener_slot))
    {
      cb = line->listener;
      priv->session.active_ops++;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  if (cb != NULL)
    {
      cb->on_edge(cb, &ev);
      os_typed_listener_slot_leave(&priv->listener_slot, &priv->session.lock);
      os_typed_session_release_op(&priv->session);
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
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing || !line->debounce_pending ||
      priv->session.active_ops == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }
  line->debounce_pending = false;
  prev_stable = line->stable_phys_high;
  priv->session.active_ops++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK &&
      cur_high != prev_stable)
    {
      dispatch_confirmed_edge(line, cur_high, os_typed_now_ns());
    }

  os_typed_session_release_op(&priv->session);
}
#endif

void os_gpio_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_gpio_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_gpio_dev *line = gpio_from_reg_node(cur);
      gpio_sync_state *priv = dev_priv(line);

      cur->next = NULL;
      cur->slot = 0u;

      if (line->initialized)
        {
          irqstate_t flags;
          bool was_open;
          bool wake_waiter;
          bool cfg_locked;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          was_open = priv->session.open;
          wake_waiter = line->wait_busy;
          line->listener = NULL;
          line->listener_mask = OS_GPIO_EDGE_NONE;
          line->irq_cfg_seq++;
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (wake_waiter)
            {
              (void)nxsem_post(&priv->wait_sem);
            }

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_GPIO);

          cfg_locked =
            os_typed_pi_lock_acquire(&priv->irq_cfg_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_GPIO).code == OS_OK;

          if ((line->config.caps & OS_GPIO_CAP_IRQ) != 0u &&
              line->hw != NULL && line->hw->ops != NULL &&
              line->hw->ops->set_irq_edge != NULL)
            {
              (void)line->hw->ops->set_irq_edge(line->hw,
                                                OS_GPIO_PHYS_EDGE_NONE);
            }

#ifdef __NuttX__
          (void)wd_cancel(&priv->debounce_wdog);
#endif

          if (was_open && line->hw != NULL &&
              line->hw->ops != NULL && line->hw->ops->shutdown != NULL)
            {
              (void)line->hw->ops->shutdown(line->hw);
            }

          if (cfg_locked)
            {
              os_typed_pi_lock_release(&priv->irq_cfg_lock);
            }

          (void)nxsem_destroy(&priv->wait_sem);
          os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);

          line->initialized = false;
          line->registered = false;
          line->listener = NULL;
          line->listener_mask = 0u;
          line->wait_mask = 0u;
          line->wait_busy = false;
          line->wait_event_ready = false;
          line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
          line->debounce_pending = false;
          line->has_last_debounce = false;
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
  bool newly_init = false;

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
  if ((fcfg->caps & ~(OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT |
                      OS_GPIO_CAP_IRQ)) != 0u)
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
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (os_typed_pi_lock_init(&priv->irq_cfg_lock).code != OS_OK)
        {
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (nxsem_init(&priv->wait_sem, 0, 0) != 0)
        {
          os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->wait_sem, SEM_PRIO_NONE);
      line->initialized = true;
      newly_init = true;
    }

  line->dev = dev;
  line->hw = hw;
  line->config = *fcfg;
  line->stable_phys_high = logical_to_phys(fcfg->initial_level,
                                           fcfg->active_low);

  if (!line->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_gpio_reg, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              (void)nxsem_destroy(&priv->wait_sem);
              os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
              os_typed_listener_slot_destroy(&priv->listener_slot);
              os_typed_session_destroy(&priv->session);
              line->initialized = false;
            }
          return NULL;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      line->registered = true;
    }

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

    flags = spin_lock_irqsave(&priv->session.lock);
    if (priv->session.open && !priv->session.closing &&
        (line->listener_mask | line->wait_mask) != 0u &&
        priv->session.active_ops < UINT32_MAX)
      {
        line->debounce_pending = true;
        priv->session.active_ops++;
        start_wdog = true;
      }
    spin_unlock_irqrestore(&priv->session.lock, flags);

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

        flags = spin_lock_irqsave(&priv->session.lock);
        if (wd_ret < 0 || priv->session.closing || !line->debounce_pending)
          {
            line->debounce_pending = false;
            need_cancel = true;
          }
        spin_unlock_irqrestore(&priv->session.lock, flags);

        if (need_cancel)
          {
            (void)wd_cancel(&priv->debounce_wdog);
          }

        os_typed_session_release_op(&priv->session);
      }

    (void)current_phys_high;
  }
#else
  /* Host environment (no kernel tick wdog): monotonic timestamp debounce window
   * with zero background threads.
   */
  {
    uint64_t now_ns = os_typed_now_ns();
    uint64_t debounce_ns =
      (uint64_t)line->config.debounce_ms * UINT64_C(1000000);
    irqstate_t flags = spin_lock_irqsave(&priv->session.lock);

    if (!priv->session.open || priv->session.closing ||
        (line->listener_mask | line->wait_mask) == 0u)
      {
        spin_unlock_irqrestore(&priv->session.lock, flags);
        return;
      }

    if (line->has_last_debounce &&
        now_ns >= line->last_debounce_ns &&
        (now_ns - line->last_debounce_ns) < debounce_ns)
      {
        spin_unlock_irqrestore(&priv->session.lock, flags);
        return;
      }

    if (current_phys_high == line->stable_phys_high)
      {
        spin_unlock_irqrestore(&priv->session.lock, flags);
        return;
      }

    line->last_debounce_ns = now_ns;
    line->has_last_debounce = true;
    spin_unlock_irqrestore(&priv->session.lock, flags);

    dispatch_confirmed_edge(line, current_phys_high, now_ns);
  }
#endif
}

os_result os_gpio_open_device(const struct os_device_desc *dev, os_gpio *out)
{
  os_gpio_dev *line;
  gpio_sync_state *priv;
  uint32_t handle_u32 = 0u;
  bool init_high;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_GPIO_INVALID;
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
  OS_TRY(os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_GPIO));

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  line->listener = NULL;
  line->listener_mask = 0u;
  line->wait_mask = 0u;
  line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
  line->irq_cfg_seq = 0u;
  line->edge_count = 0u;
  line->event_seq = 0u;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->debounce_pending = false;
  line->has_last_debounce = false;
  line->last_debounce_ns = 0u;
  memset(&line->pending_wait_event, 0, sizeof(line->pending_wait_event));
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->wait_sem);

  init_high = logical_to_phys(line->config.initial_level,
                              line->config.active_low);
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
          os_typed_session_finish_close(&priv->session);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  line->stable_phys_high = init_high;
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_gpio_open(const os_gpio_alias *alias, os_gpio *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_GPIO_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_GPIO, &dev);
  if (res.code != OS_OK)
    {
      return gpio_res(res.code);
    }

  return os_gpio_open_device(dev, out);
}

os_result os_gpio_open_path(const char *path, os_gpio *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_GPIO_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_GPIO, &dev);
  if (res.code != OS_OK)
    {
      return gpio_res(res.code);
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
  irqstate_t flags;
  os_result wres;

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
  OS_TRY(os_typed_session_begin_close(&priv->session, gpio.v, OS_DOMAIN_GPIO));

  flags = spin_lock_irqsave(&priv->session.lock);
  line->irq_cfg_seq++;
  wake_waiter = line->wait_busy;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Temporarily mask EXTI while draining in-flight ops/callbacks without
   * clearing listener/listener_mask or cancelling debounce watchdog yet, so
   * OS_TIMEOUT can cleanly roll back closing=false and re-arm EXTI intact.
   */
  (void)sync_hw_irq_edge(line);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  wres = os_typed_session_wait_quiesce(&priv->session, deadline,
                                       OS_DOMAIN_GPIO);
  if (wres.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      line->irq_cfg_seq++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)sync_hw_irq_edge(line);
      return wres;
    }

  /* Quiesced: now detach listener and cancel debounce watchdog permanently */
  flags = spin_lock_irqsave(&priv->session.lock);
  line->listener = NULL;
  line->listener_mask = 0u;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  (void)sync_hw_irq_edge(line);
  cancel_debounce_timer(line);

  if (line->hw != NULL && line->hw->ops != NULL &&
      line->hw->ops->shutdown != NULL)
    {
      (void)line->hw->ops->shutdown(line->hw);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  line->listener = NULL;
  line->listener_mask = 0u;
  line->wait_mask = 0u;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
  line->debounce_pending = false;
  line->has_last_debounce = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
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
  OS_TRY(acquire_session_op(gpio, true, NULL, &line));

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

  OS_TRY(acquire_session_op(gpio, true, NULL, &line));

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

  OS_TRY(acquire_session_op(gpio, true, NULL, &line));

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
  OS_TRY(acquire_session_op(gpio, true, NULL, &line));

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
  OS_TRY(acquire_session_op(gpio, true, NULL, &line));
  priv = dev_priv(line);

  flags = spin_lock_irqsave(&priv->session.lock);
  out->edge_count = line->edge_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_session_op(line);
  return OS_RESULT_OK;
}

os_result os_gpio_set_listener(os_gpio gpio,
                               os_gpio_listener *listener,
                               uint32_t edge_mask)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  uint32_t new_mask;
  irqstate_t flags = 0u;
  os_result res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_edge == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  if ((edge_mask & ~(uint32_t)OS_GPIO_EV_ALL) != 0u)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(gpio, false, NULL, &line));

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(line);
  new_mask = (listener != NULL) ? edge_mask : OS_GPIO_EDGE_NONE;

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           NULL,
                                           &flags))
    {
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }

  /* Step 1: Detach old listener so no new callbacks can enter, disarm HW if idle */
  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  (void)sync_hw_irq_edge(line);

  /* Step 2: Drain any in-flight callback referencing the old listener (zero UAF) */
  flags = spin_lock_irqsave(&priv->session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  /* Step 3: Install new listener (if not closing) and synchronize HW EXTI */
  if (priv->session.closing)
    {
      res = gpio_res(OS_CANCELLED);
    }
  else
    {
      line->listener = listener;
      line->listener_mask = new_mask;
      line->irq_cfg_seq++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = sync_hw_irq_edge(line);
      flags = spin_lock_irqsave(&priv->session.lock);
      if (res.code != OS_OK)
        {
          line->listener = NULL;
          line->listener_mask = OS_GPIO_EDGE_NONE;
          line->irq_cfg_seq++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)sync_hw_irq_edge(line);
          flags = spin_lock_irqsave(&priv->session.lock);
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
        }
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);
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
  uint32_t start_abort_seq = 0u;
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
      (edge_mask & ~(uint32_t)OS_GPIO_EV_ALL) != 0u)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(gpio, false, &start_abort_seq, &line));

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }
  if (line->wait_busy)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(line);
      return gpio_res(OS_BUSY);
    }
  line->wait_busy = true;
  line->wait_event_ready = false;
  line->wait_mask = OS_GPIO_EDGE_NONE;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Drain stale semaphore tokens before arming wait_mask */
  os_typed_sem_drain(&priv->wait_sem);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      line->wait_busy = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(line);
      return gpio_res(OS_CANCELLED);
    }
  line->wait_mask = edge_mask;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = sync_hw_irq_edge(line);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      line->wait_mask = OS_GPIO_EDGE_NONE;
      line->wait_busy = false;
      line->wait_event_ready = false;
      line->irq_cfg_seq++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)sync_hw_irq_edge(line);
      release_session_op(line);
      return res;
    }

  for (; ; )
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (line->wait_event_ready)
        {
          *out_event = line->pending_wait_event;
          line->wait_event_ready = false;
          res = OS_RESULT_OK;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = gpio_res(OS_CANCELLED);
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = os_typed_sem_wait_deadline(&priv->wait_sem, deadline,
                                       OS_DOMAIN_GPIO);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          if (line->wait_event_ready)
            {
              *out_event = line->pending_wait_event;
              line->wait_event_ready = false;
              res = OS_RESULT_OK;
            }
          else if (os_typed_session_is_aborted_locked(&priv->session,
                                                      start_abort_seq))
            {
              res = gpio_res(OS_CANCELLED);
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  line->wait_mask = OS_GPIO_EDGE_NONE;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
  OS_TRY(os_typed_session_abort(&priv->session, gpio.v, OS_DOMAIN_GPIO));

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_waiter = line->wait_busy;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  return OS_RESULT_OK;
}
