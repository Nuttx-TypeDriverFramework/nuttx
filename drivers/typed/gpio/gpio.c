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

/* Lock hierarchy (strictly monotone across all paths):
 *   priv->irq_cfg_lock (os_typed_pi_lock, thread context only)
 *     < g_gpio_reg.lock (spinlock_t)
 *       < priv->sync.session.lock (spinlock_t)
 *   priv->io_lock (spinlock_t, leaf lock for write/toggle fallback RMW only)
 */

typedef struct gpio_sync_state
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       irq_cfg_lock;
  spinlock_t             io_lock;
  sem_t                  wait_sem;
#ifdef __NuttX__
  struct wdog_s          debounce_wdog;
#else
  uint64_t               last_debounce_ns;
  bool                   has_last_debounce;
#endif
  bool                   lock_ready;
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

static inline os_gpio_dev *gpio_from_sync(os_typed_dev_sync *sync)
{
  gpio_sync_state *priv = OS_CONTAINER_OF(sync, gpio_sync_state, sync);
  return (os_gpio_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_gpio_dev, sync_storage));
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

  if (!os_typed_session_is_active_locked(&priv->sync.session) ||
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

static void gpio_reset_transient_locked(os_gpio_dev *line, bool reset_counters)
{
  gpio_sync_state *priv = dev_priv(line);

  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->wait_mask = OS_GPIO_EDGE_NONE;
  line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->debounce_pending = false;
#ifndef __NuttX__
  priv->last_debounce_ns = 0u;
  priv->has_last_debounce = false;
#else
  (void)priv;
#endif
  if (reset_counters)
    {
      line->irq_cfg_seq = 0u;
      line->edge_count = 0u;
      line->event_seq = 0u;
      memset(&line->pending_wait_event, 0, sizeof(line->pending_wait_event));
    }
}

static bool gpio_config_valid(const os_gpio_family_config_t *fcfg,
                              const os_gpio_backend_ops *ops)
{
  if ((fcfg->caps & ~(OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT |
                      OS_GPIO_CAP_IRQ)) != 0u)
    {
      return false;
    }

  if (fcfg->initial_direction > OS_GPIO_DIR_OUTPUT ||
      fcfg->initial_drive > OS_GPIO_DRIVE_OPEN_DRAIN ||
      fcfg->initial_pull > OS_GPIO_PULL_DOWN ||
      fcfg->initial_level > OS_GPIO_ACTIVE)
    {
      return false;
    }

  if ((fcfg->caps & OS_GPIO_CAP_OUTPUT) != 0u && ops->write_phys == NULL)
    {
      return false;
    }

  if ((fcfg->caps & OS_GPIO_CAP_IRQ) != 0u && ops->set_irq_edge == NULL)
    {
      return false;
    }

  if (((fcfg->caps & OS_GPIO_CAP_IRQ) == 0u && fcfg->debounce_ms > 0u) ||
      fcfg->debounce_ms > 60000u)
    {
      return false;
    }

  if (fcfg->initial_direction == OS_GPIO_DIR_OUTPUT &&
      (fcfg->caps & OS_GPIO_CAP_IRQ) != 0u)
    {
      return false;
    }

  if (fcfg->initial_direction == OS_GPIO_DIR_INPUT &&
      (fcfg->caps & OS_GPIO_CAP_OUTPUT) != 0u)
    {
      return false;
    }

  return true;
}

static void cancel_debounce_timer(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  irqstate_t flags;

#ifdef __NuttX__
  (void)wd_cancel(&priv->debounce_wdog);
#endif

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  line->debounce_pending = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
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
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      uint32_t desired_phys = compute_desired_phys_edge_locked(line);
      uint32_t prev_phys = line->hw_phys_edge_mask;
      uint32_t seq = line->irq_cfg_seq;
      bool is_closing =
        os_typed_session_is_closing_locked(&priv->sync.session);

      if (desired_phys == prev_phys)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (prev_phys == OS_GPIO_PHYS_EDGE_NONE &&
          desired_phys != OS_GPIO_PHYS_EDGE_NONE &&
          line->hw->ops->read_phys != NULL)
        {
          bool cur_high = false;
          if (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK)
            {
              flags = spin_lock_irqsave(&priv->sync.session.lock);
              line->stable_phys_high = cur_high;
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
            }
        }

      res = os_typed_norm_res(
        line->hw->ops->set_irq_edge(line->hw, desired_phys), OS_DOMAIN_GPIO);
      if (res.code != OS_OK)
        {
          break;
        }

      if (desired_phys == OS_GPIO_PHYS_EDGE_NONE && !is_closing)
        {
          cancel_debounce_timer(line);
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      line->hw_phys_edge_mask = desired_phys;
      if (line->irq_cfg_seq == seq)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->irq_cfg_lock);
  return res;
}

static os_result acquire_session_op(os_gpio handle,
                                    bool allow_isr,
                                    bool cancel_on_close,
                                    uint32_t *out_abort_seq,
                                    os_gpio_dev **out_line)
{
  os_typed_dev_sync *sync = NULL;
  os_result res;

  *out_line = NULL;
  res = os_typed_reg_acquire_op(&g_gpio_reg, handle.v, OS_DOMAIN_GPIO,
                                allow_isr, cancel_on_close, out_abort_seq,
                                &sync);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_line = gpio_from_sync(sync);
  return OS_RESULT_OK;
}

static void release_session_op(os_gpio_dev *line)
{
  os_typed_session_release_op(&dev_priv(line)->sync.session);
}

/* Called with priv->sync.session.lock held; pins at most one active_ops ref
 * across both wait_sem post and listener callback invocation, then unlocks.
 */
static void dispatch_confirmed_edge_unlock(os_gpio_dev *line,
                                           bool phys_high,
                                           uint64_t timestamp_ns,
                                           irqstate_t flags)
{
  gpio_sync_state *priv = dev_priv(line);
  os_gpio_level level = phys_to_logical(phys_high, line->config.active_low);
  os_gpio_edge edge = level_to_edge(level);
  os_gpio_event ev;
  os_gpio_listener *cb = NULL;
  void (*fn)(os_gpio_listener *self, const os_gpio_event *event) = NULL;
  bool wake_waiter = false;
  bool pinned_op = false;

  if (!os_typed_session_is_active_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  line->stable_phys_high = phys_high;

  if (((line->listener_mask | line->wait_mask) & (uint32_t)edge) == 0u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  line->edge_count++;
  line->event_seq++;

  ev.timestamp_ns = timestamp_ns;
  ev.edge = edge;
  ev.level = level;
  ev.seq = line->event_seq;

  if (line->listener != NULL &&
      line->listener->on_edge != NULL &&
      (line->listener_mask & (uint32_t)edge) != 0u &&
      os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                 &priv->listener_slot))
    {
      cb = line->listener;
      fn = cb->on_edge;
      pinned_op = true;
    }

  if (line->wait_busy && !line->wait_event_ready &&
      (line->wait_mask & (uint32_t)edge) != 0u &&
      (pinned_op ||
       os_typed_session_try_enter_op_locked(&priv->sync.session)))
    {
      line->pending_wait_event = ev;
      line->wait_event_ready = true;
      wake_waiter = true;
      pinned_op = true;
    }

  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  if (cb != NULL)
    {
      fn(cb, &ev);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
  else if (pinned_op)
    {
      os_typed_session_release_op(&priv->sync.session);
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

  if (line == NULL || !__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_is_active_locked(&priv->sync.session) ||
      !__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE) ||
      !line->debounce_pending ||
      line->hw == NULL || line->hw->ops == NULL ||
      line->hw->ops->read_phys == NULL ||
      !os_typed_session_try_enter_op_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  line->debounce_pending = false;
  prev_stable = line->stable_phys_high;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK &&
      cur_high != prev_stable)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      dispatch_confirmed_edge_unlock(line, cur_high, os_typed_now_ns(), flags);
    }

  os_typed_session_release_op(&priv->sync.session);
}
#endif

static os_typed_listener_slot *gpio_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_sync_state *priv = dev_priv(line);

  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->irq_cfg_seq++;
  return &priv->listener_slot;
}

static os_typed_waiter *gpio_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);

  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->debounce_pending = false;
  line->irq_cfg_seq++;
  return NULL;
}

static void gpio_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_sync_state *priv = dev_priv(line);
  bool wake_waiter;
  irqstate_t flags;

  if (!__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  /* Cancel debounce watchdog in Pass 1 before Pass 2 wait_quiesce_force so no
   * delayed SMP/timer callback can arm or enter after quiesce completes.
   */
  cancel_debounce_timer(line);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wake_waiter = line->wait_busy;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock,
                                      &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static void gpio_reset_pass2(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_sync_state *priv = dev_priv(line);
  os_gpio_backend *hw;
  uint32_t caps;
  bool was_open;
  irqstate_t flags;

  if (!__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&priv->sync.session);
  os_typed_pi_lock_acquire_force(&priv->irq_cfg_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_open = os_typed_session_has_handle_locked(&priv->sync.session);
  hw = line->hw;
  caps = line->config.caps;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if ((caps & OS_GPIO_CAP_IRQ) != 0u &&
      hw != NULL && hw->ops != NULL && hw->ops->set_irq_edge != NULL)
    {
      (void)hw->ops->set_irq_edge(hw, OS_GPIO_PHYS_EDGE_NONE);
    }

  if (was_open && hw != NULL && hw->ops != NULL && hw->ops->shutdown != NULL)
    {
      (void)hw->ops->shutdown(hw);
    }

  os_typed_pi_lock_release(&priv->irq_cfg_lock);

  (void)nxsem_destroy(&priv->wait_sem);
  os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &priv->sync.session.lock,
                                                   &flags);
  __atomic_store_n(&line->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_session_destroy(&priv->sync.session);

#ifndef __NuttX__
  priv->last_debounce_ns = 0u;
  priv->has_last_debounce = false;
#endif
  memset(line, 0, offsetof(struct os_gpio_dev, initialized));
}

void os_gpio_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_gpio_reg,
                              gpio_reset_pass1_locked,
                              gpio_reset_pass1_drain,
                              gpio_reset_pass2);
}

os_gpio_dev *os_gpio_backend_register(const os_device_desc *dev,
                                      os_gpio_backend *hw)
{
  os_gpio_dev *line;
  const os_gpio_family_config_t *fcfg;
  const os_gpio_backend_ops *ops;
  gpio_sync_state *priv;
  irqstate_t rflags;
  irqstate_t sflags;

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
  if (!gpio_config_valid(fcfg, ops))
    {
      return NULL;
    }

  line = (os_gpio_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(line);

  /* Atomic re-registration path (strict reg -> session lock order, zero TOCTOU) */
  rflags = spin_lock_irqsave(&g_gpio_reg.lock);
  if (g_gpio_reg.resetting)
    {
      spin_unlock_irqrestore(&g_gpio_reg.lock, rflags);
      return NULL;
    }

  if (__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE))
    {
      bool in_reg = priv->sync.reg_node.slot != 0u &&
                    os_typed_reg_find_locked(&g_gpio_reg,
                                             priv->sync.reg_node.slot) ==
                      &priv->sync.reg_node;
      if (!in_reg)
        {
          spin_unlock_irqrestore(&g_gpio_reg.lock, rflags);
          return NULL;
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_gpio_reg.lock, rflags);
          return NULL;
        }

      line->hw = hw;
      line->config = *fcfg;
      line->stable_phys_high = logical_to_phys(fcfg->initial_level,
                                               fcfg->active_low);
      gpio_reset_transient_locked(line, true);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_gpio_reg.lock, rflags);
      return line;
    }

  /* First-time (or post-reset) claim serialized inside g_gpio_reg.lock */
  memset(line, 0, offsetof(struct os_gpio_dev, initialized));
  priv->sync.reg_node.next = NULL;
  priv->sync.reg_node.slot = 0u;
  if (!priv->lock_ready)
    {
      (void)os_typed_session_init(&priv->sync.session, 0u);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_lock_init(&priv->io_lock);
      priv->lock_ready = true;
    }
  else
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      os_typed_session_reinit_locked(&priv->sync.session, 0u);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }

#ifdef __NuttX__
  memset(&priv->debounce_wdog, 0, sizeof(priv->debounce_wdog));
#else
  priv->last_debounce_ns = 0u;
  priv->has_last_debounce = false;
#endif
  __atomic_store_n(&line->initialized, true, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_gpio_reg.lock, rflags);

  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      goto fail_unclaim;
    }

  if (os_typed_pi_lock_init(&priv->irq_cfg_lock).code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }

  if (nxsem_init(&priv->wait_sem, 0, 0) != 0)
    {
      os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }
  (void)nxsem_set_protocol(&priv->wait_sem, SEM_PRIO_NONE);

  line->hw = hw;
  line->config = *fcfg;
  line->stable_phys_high = logical_to_phys(fcfg->initial_level,
                                           fcfg->active_low);

  if (os_typed_reg_publish(&g_gpio_reg, &priv->sync, NULL,
                           OS_DOMAIN_GPIO).code != OS_OK)
    {
      (void)nxsem_destroy(&priv->wait_sem);
      os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }

  return line;

fail_unclaim:
  os_typed_session_destroy(&priv->sync.session);
  rflags = spin_lock_irqsave(&g_gpio_reg.lock);
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  __atomic_store_n(&line->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_gpio_reg.lock, rflags);
  return NULL;
}

void os_gpio_backend_irq_event(os_gpio_dev *line, bool current_phys_high)
{
  gpio_sync_state *priv;
  uint32_t debounce_ms;
  irqstate_t flags;

  if (line == NULL || !__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_is_active_locked(&priv->sync.session) ||
      !__atomic_load_n(&line->initialized, __ATOMIC_ACQUIRE))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  debounce_ms = line->config.debounce_ms;
  if (debounce_ms == 0u)
    {
      dispatch_confirmed_edge_unlock(line, current_phys_high,
                                     os_typed_now_ns(), flags);
      return;
    }

#ifdef __NuttX__
  {
    bool start_wdog = false;

    if ((line->listener_mask | line->wait_mask) != 0u &&
        os_typed_session_try_enter_op_locked(&priv->sync.session))
      {
        line->debounce_pending = true;
        start_wdog = true;
      }
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);

    if (start_wdog)
      {
        clock_t ticks = MSEC2TICK((clock_t)debounce_ms);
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

        flags = spin_lock_irqsave(&priv->sync.session.lock);
        if (wd_ret < 0 ||
            os_typed_session_is_closing_locked(&priv->sync.session) ||
            !line->debounce_pending)
          {
            line->debounce_pending = false;
            need_cancel = true;
          }
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);

        if (need_cancel)
          {
            (void)wd_cancel(&priv->debounce_wdog);
          }

        os_typed_session_release_op(&priv->sync.session);
      }

    (void)current_phys_high;
  }
#else
  /* Host environment (no kernel tick wdog): monotonic timestamp debounce window
   * with zero background threads and single session.lock critical section.
   */
  {
    uint64_t now_ns = os_typed_now_ns();
    uint64_t debounce_ns = (uint64_t)debounce_ms * UINT64_C(1000000);

    if ((line->listener_mask | line->wait_mask) == 0u ||
        (priv->has_last_debounce &&
         now_ns >= priv->last_debounce_ns &&
         (now_ns - priv->last_debounce_ns) < debounce_ns) ||
        current_phys_high == line->stable_phys_high)
      {
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        return;
      }

    priv->last_debounce_ns = now_ns;
    priv->has_last_debounce = true;
    dispatch_confirmed_edge_unlock(line, current_phys_high, now_ns, flags);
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

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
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
  priv = dev_priv(line);

  res = os_typed_reg_begin_open(&g_gpio_reg, &priv->sync, OS_DOMAIN_GPIO,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? gpio_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  gpio_reset_transient_locked(line, true);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_sem_drain(&priv->wait_sem);

  init_high = logical_to_phys(line->config.initial_level,
                              line->config.active_low);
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
      res = os_typed_pi_lock_acquire(&priv->irq_cfg_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_GPIO);
      if (res.code == OS_OK)
        {
          res = os_typed_norm_res(
            line->hw->ops->set_irq_edge(line->hw, OS_GPIO_PHYS_EDGE_NONE),
            OS_DOMAIN_GPIO);
          os_typed_pi_lock_release(&priv->irq_cfg_lock);
        }

      if (res.code != OS_OK)
        {
          os_typed_session_abort_open(&priv->sync.session);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  line->stable_phys_high = init_high;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      os_typed_session_abort_open(&priv->sync.session);
      return gpio_res(OS_UNAVAILABLE);
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_gpio_open(const os_gpio_alias *alias, os_gpio *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_GPIO_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_GPIO, OS_DOMAIN_GPIO, &dev));
  return os_gpio_open_device(dev, out);
}

os_result os_gpio_open_path(const char *path, os_gpio *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_GPIO_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_GPIO, OS_DOMAIN_GPIO,
                                       &dev));
  return os_gpio_open_device(dev, out);
}

os_result os_gpio_close(os_gpio gpio, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_gpio_dev *line;
  gpio_sync_state *priv;
  bool wake_waiter;
  bool need_disarm;
  irqstate_t flags;
  os_result wres;

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_gpio_reg, gpio.v, OS_DOMAIN_GPIO,
                                  NULL, &sync));
  line = gpio_from_sync(sync);
  priv = dev_priv(line);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  line->irq_cfg_seq++;
  wake_waiter = line->wait_busy;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Temporarily mask EXTI while draining in-flight ops/callbacks without
   * clearing listener/listener_mask or cancelling debounce watchdog yet, so
   * OS_TIMEOUT atomically cancels close and re-arms EXTI intact.
   */
  (void)sync_hw_irq_edge(line);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  wres = os_typed_session_wait_quiesce_keep_close(&priv->sync.session,
                                                  deadline,
                                                  OS_DOMAIN_GPIO);
  if (wres.code != OS_OK)
    {
      os_typed_waiter *wake;
      bool resync = false;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      wake = os_typed_session_cancel_close_locked(&priv->sync.session);
      if (os_typed_session_try_enter_op_locked(&priv->sync.session))
        {
          line->irq_cfg_seq++;
          resync = true;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      if (resync)
        {
          (void)sync_hw_irq_edge(line);
          os_typed_session_release_op(&priv->sync.session);
        }
      return wres;
    }

  /* Quiesced with _state == CLOSING: family_reset waits until finish_close. */
  os_typed_pi_lock_acquire_force(&priv->irq_cfg_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  need_disarm = (line->hw_phys_edge_mask != OS_GPIO_PHYS_EDGE_NONE);
  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (need_disarm &&
      (line->config.caps & OS_GPIO_CAP_IRQ) != 0u &&
      line->hw->ops->set_irq_edge != NULL)
    {
      (void)line->hw->ops->set_irq_edge(line->hw, OS_GPIO_PHYS_EDGE_NONE);
    }

  cancel_debounce_timer(line);

  if (line->hw->ops->shutdown != NULL)
    {
      (void)line->hw->ops->shutdown(line->hw);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  gpio_reset_transient_locked(line, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_pi_lock_release(&priv->irq_cfg_lock);
  os_typed_session_finish_close(&priv->sync.session);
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
  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));

  res = os_typed_norm_res(line->hw->ops->read_phys(line->hw, &phys_high),
                          OS_DOMAIN_GPIO);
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

  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));

  if ((line->config.caps & OS_GPIO_CAP_OUTPUT) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_PERMISSION_DENIED);
    }

  phys_high = logical_to_phys(level, line->config.active_low);
  if (line->hw->ops->toggle_phys == NULL)
    {
      gpio_sync_state *priv = dev_priv(line);
      irqstate_t flags = spin_lock_irqsave(&priv->io_lock);
      res = line->hw->ops->write_phys(line->hw, phys_high);
      spin_unlock_irqrestore(&priv->io_lock, flags);
    }
  else
    {
      res = line->hw->ops->write_phys(line->hw, phys_high);
    }

  release_session_op(line);
  return os_typed_norm_res(res, OS_DOMAIN_GPIO);
}

os_result os_gpio_toggle(os_gpio gpio)
{
  os_gpio_dev *line = NULL;
  os_result res;

  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));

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
      gpio_sync_state *priv = dev_priv(line);
      irqstate_t flags = spin_lock_irqsave(&priv->io_lock);
      bool cur_high = false;

      res = line->hw->ops->read_phys(line->hw, &cur_high);
      if (res.code == OS_OK)
        {
          res = line->hw->ops->write_phys(line->hw, !cur_high);
        }
      spin_unlock_irqrestore(&priv->io_lock, flags);
    }

  release_session_op(line);
  return os_typed_norm_res(res, OS_DOMAIN_GPIO);
}

os_result os_gpio_get_info(os_gpio gpio, os_gpio_info *out)
{
  os_gpio_dev *line = NULL;

  if (out == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));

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
  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));
  priv = dev_priv(line);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->edge_count = line->edge_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_session_op(line);
  return OS_RESULT_OK;
}

os_result os_gpio_set_listener(os_gpio gpio,
                               os_gpio_listener *listener,
                               uint32_t edge_mask)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  bool install;
  irqstate_t flags = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if ((listener != NULL && listener->on_edge == NULL) ||
      (edge_mask & ~(uint32_t)OS_GPIO_EV_ALL) != 0u)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  install = (listener != NULL && edge_mask != OS_GPIO_EDGE_NONE);
  res = acquire_session_op(gpio, false, true, NULL, &line);
  if (res.code != OS_OK)
    {
      if (!install &&
          (res.code == OS_CANCELLED || res.code == OS_NOT_FOUND))
        {
          return os_typed_reg_drain_listener_on_teardown(
            &g_gpio_reg, gpio.v, OS_DOMAIN_GPIO,
            gpio_detach_listener_locked);
        }

      return res.code == OS_CANCELLED
               ? os_typed_reg_classify_teardown_res(&g_gpio_reg, gpio.v,
                                                    OS_DOMAIN_GPIO, res)
               : res;
    }

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      release_session_op(line);
      return gpio_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(line);
  res = os_typed_listener_slot_begin_update_or_drain_locked(
    &priv->listener_slot, &priv->sync, !install, gpio_detach_listener_locked,
    OS_DOMAIN_GPIO, &flags);
  if (res.code != OS_OK)
    {
      release_session_op(line);
      return res;
    }

  /* Step 1: Detach old listener and disarm HW if idle */
  (void)gpio_detach_listener_locked(&priv->sync);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  (void)sync_hw_irq_edge(line);

  /* Step 2: Drain any in-flight callback referencing the old listener */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock,
                                      &flags);

  /* Step 3: Optionally install new listener and synchronize HW EXTI */
  if (!os_typed_session_is_active_locked(&priv->sync.session))
    {
      res = gpio_res(os_typed_session_is_resetting_locked(&priv->sync.session)
                       ? OS_UNAVAILABLE
                       : OS_CANCELLED);
    }
  else if (install)
    {
      line->listener = listener;
      line->listener_mask = edge_mask;
      line->irq_cfg_seq++;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      res = sync_hw_irq_edge(line);
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (res.code != OS_OK)
        {
          (void)gpio_detach_listener_locked(&priv->sync);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          (void)sync_hw_irq_edge(line);
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->sync.session.lock,
                                              &flags);
        }
    }
  else
    {
      res = OS_RESULT_OK;
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->sync.session.lock,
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

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (out_event == NULL ||
      edge_mask == OS_GPIO_EDGE_NONE ||
      (edge_mask & ~(uint32_t)OS_GPIO_EV_ALL) != 0u)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(gpio, false, false, &start_abort_seq, &line));
  priv = dev_priv(line);

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u)
    {
      res = gpio_res(OS_UNSUPPORTED);
      goto out_release;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = gpio_res(OS_CANCELLED);
      goto out_release;
    }
  if (line->wait_busy)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = gpio_res(OS_BUSY);
      goto out_release;
    }
  line->wait_busy = true;
  line->wait_event_ready = false;
  line->wait_mask = OS_GPIO_EDGE_NONE;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Drain stale semaphore tokens before arming wait_mask */
  os_typed_sem_drain(&priv->wait_sem);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      line->wait_busy = false;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = gpio_res(OS_CANCELLED);
      goto out_release;
    }
  line->wait_mask = edge_mask;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = sync_hw_irq_edge(line);
  if (res.code != OS_OK)
    {
      goto out_disarm;
    }

  for (; ; )
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (line->wait_event_ready)
        {
          *out_event = line->pending_wait_event;
          line->wait_event_ready = false;
          res = OS_RESULT_OK;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          res = gpio_res(OS_CANCELLED);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      res = os_typed_sem_wait_deadline(&priv->wait_sem, deadline,
                                       OS_DOMAIN_GPIO);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (line->wait_event_ready)
            {
              *out_event = line->pending_wait_event;
              line->wait_event_ready = false;
              res = OS_RESULT_OK;
            }
          else if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                      start_abort_seq))
            {
              res = gpio_res(OS_CANCELLED);
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
    }

out_disarm:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  line->wait_mask = OS_GPIO_EDGE_NONE;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  (void)sync_hw_irq_edge(line);

out_release:
  release_session_op(line);
  return res;
}

os_result os_gpio_abort(os_gpio gpio)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  bool wake_waiter;
  irqstate_t flags;

  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));
  priv = dev_priv(line);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  wake_waiter = line->wait_busy;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (wake_waiter)
    {
      (void)nxsem_post(&priv->wait_sem);
    }

  release_session_op(line);
  return OS_RESULT_OK;
}
