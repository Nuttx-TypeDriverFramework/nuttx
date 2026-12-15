#include <nuttx/config.h>

#include <nuttx/clock.h>
#include <nuttx/irq.h>
#include <nuttx/wdog.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <string.h>

/* Lock hierarchy (strictly monotone across all paths):
 *   priv->irq_cfg_lock (Level 1: os_typed_pi_lock, thread context only)
 *     < enter_critical_section() (Level 2: NuttX wdog_s / g_cpu_irqlock)
 *       < g_gpio_reg.lock (Level 3: spinlock_t)
 *         < priv->sync.session.lock (Level 4: spinlock_t)
 *   priv->io_lock (Level 4: spinlock_t, leaf lock for write/toggle RMW only)
 */

typedef struct gpio_sync_state
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       irq_cfg_lock;
  spinlock_t             io_lock;
  os_typed_wait_queue    wait_q;
  struct wdog_s          debounce_wdog;
  uint32_t               debounce_seq; /* Strictly monotonic; never reset to 0 */
} gpio_sync_state;

typedef struct gpio_reg_ctx
{
  os_typed_cb_ctx                base;
  os_gpio_backend               *hw;
  const os_gpio_family_config_t *fcfg;
} gpio_reg_ctx;

typedef struct gpio_listener_ctx
{
  os_typed_cb_ctx   base;
  os_gpio_listener *listener;
  uint32_t          edge_mask;
} gpio_listener_ctx;

typedef struct gpio_wait_ctx
{
  os_gpio_dev *line;
  uint32_t     start_abort_seq;
} gpio_wait_ctx;

_Static_assert(offsetof(gpio_sync_state, sync) == 0u,
               "gpio_sync_state.sync must sit at offset 0");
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

static inline const os_gpio_dev *gpio_from_sync_const(
  const os_typed_dev_sync *sync)
{
  const gpio_sync_state *priv =
    OS_CONTAINER_OF(sync, const gpio_sync_state, sync);
  return (const os_gpio_dev *)(uintptr_t)(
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

  if (!os_typed_session_accepts_user_io_locked(&priv->sync.session) ||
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
  priv->debounce_seq++;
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
      ((fcfg->caps & OS_GPIO_CAP_OUTPUT) != 0u ||
       fcfg->caps == OS_GPIO_CAP_NONE))
    {
      return false;
    }

  return true;
}

static void cancel_debounce_timer(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  irqstate_t cflags;
  irqstate_t sflags;

  cflags = enter_critical_section();
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  line->debounce_pending = false;
  priv->debounce_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  (void)wd_cancel(&priv->debounce_wdog);
  leave_critical_section(cflags);
}

static os_result sync_hw_irq_edge(os_gpio_dev *line, os_deadline deadline)
{
  gpio_sync_state *priv = dev_priv(line);
  uint32_t last_seq = 0u;
  bool have_first_res = false;
  os_result first_res = OS_RESULT_OK;
  os_result lock_res;

  if ((line->config.caps & OS_GPIO_CAP_IRQ) == 0u ||
      line->hw == NULL || line->hw->ops == NULL ||
      line->hw->ops->set_irq_edge == NULL)
    {
      return OS_RESULT_OK;
    }

  lock_res = os_typed_pi_lock_acquire(&priv->irq_cfg_lock,
                                      deadline,
                                      OS_DOMAIN_GPIO);
  if (lock_res.code != OS_OK)
    {
      return lock_res;
    }

  for (; ; )
    {
      os_result res = OS_RESULT_OK;

      for (; ; )
        {
          irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
          uint32_t desired_phys = compute_desired_phys_edge_locked(line);
          uint32_t prev_phys = line->hw_phys_edge_mask;
          uint32_t seq = line->irq_cfg_seq;
          bool is_teardown =
            os_typed_session_is_teardown_locked(&priv->sync.session);

          if (desired_phys == prev_phys)
            {
              last_seq = seq;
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
            line->hw->ops->set_irq_edge(line->hw, desired_phys),
            OS_DOMAIN_GPIO);
          if (res.code != OS_OK)
            {
              if (!have_first_res)
                {
                  first_res = res;
                  have_first_res = true;
                }
              flags = spin_lock_irqsave(&priv->sync.session.lock);
              if (line->irq_cfg_seq == seq)
                {
                  last_seq = seq;
                  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
                  break;
                }
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              continue;
            }

          if (desired_phys == OS_GPIO_PHYS_EDGE_NONE && !is_teardown)
            {
              cancel_debounce_timer(line);
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          line->hw_phys_edge_mask = desired_phys;
          if (line->irq_cfg_seq == seq)
            {
              last_seq = seq;
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              break;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }

      if (!have_first_res)
        {
          first_res = res;
          have_first_res = true;
        }

      os_typed_pi_lock_release(&priv->irq_cfg_lock);

      {
        irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
        bool retry =
          line->irq_cfg_seq != last_seq &&
          compute_desired_phys_edge_locked(line) != line->hw_phys_edge_mask &&
          os_typed_session_tracks_hw_locked(&priv->sync.session);
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        if (!retry)
          {
            break;
          }
      }

      if (os_typed_pi_lock_acquire(&priv->irq_cfg_lock,
                                   OS_DEADLINE_IMMEDIATE,
                                   OS_DOMAIN_GPIO).code != OS_OK)
        {
          break;
        }
    }

  return first_res;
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

/* Called with priv->sync.session.lock held; snapshots any listener callback
 * and harvests any edge waiter before releasing session.lock.
 */
static void dispatch_confirmed_edge_unlock(os_gpio_dev *line,
                                           bool edge_phys_high,
                                           bool stable_phys_high,
                                           uint64_t timestamp_ns,
                                           irqstate_t flags)
{
  gpio_sync_state *priv = dev_priv(line);
  os_gpio_level level = phys_to_logical(edge_phys_high, line->config.active_low);
  os_gpio_edge edge = level_to_edge(level);
  os_gpio_event ev;
  os_gpio_listener *cb = NULL;
  void (*fn)(os_gpio_listener *self, const os_gpio_event *event) = NULL;
  os_typed_waiter *wake = NULL;

  if (!os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  line->stable_phys_high = stable_phys_high;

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
      OS_TYPED_LISTENER_SNAPSHOT(cb, fn, line->listener, on_edge);
    }

  if (line->wait_busy && !line->wait_event_ready &&
      (line->wait_mask & (uint32_t)edge) != 0u)
    {
      line->pending_wait_event = ev;
      line->wait_event_ready = true;
      wake = os_typed_wq_harvest_all_locked(&priv->wait_q,
                                            OS_TYPED_WAIT_WOKEN);
    }

  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);

  if (cb != NULL && fn != NULL)
    {
      fn(cb, &ev);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

static void gpio_debounce_wdog_cb(wdparm_t arg)
{
  os_gpio_dev *line = (os_gpio_dev *)(uintptr_t)arg;
  gpio_sync_state *priv;
  uint32_t expected_seq;
  bool cur_high = false;
  bool read_ok;
  irqstate_t flags;

  if (line == NULL ||
      !os_typed_dev_is_ready_acq(&dev_priv_const(line)->sync.slot_state))
    {
      return;
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      !line->debounce_pending ||
      line->hw == NULL || line->hw->ops == NULL ||
      line->hw->ops->read_phys == NULL ||
      !os_typed_session_try_enter_op_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  expected_seq = priv->debounce_seq;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  read_ok = (line->hw->ops->read_phys(line->hw, &cur_high).code == OS_OK);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (line->debounce_pending && priv->debounce_seq == expected_seq)
    {
      line->debounce_pending = false;
      if (read_ok &&
          os_typed_dev_is_ready_acq(&priv->sync.slot_state) &&
          os_typed_session_tracks_hw_locked(&priv->sync.session) &&
          cur_high != line->stable_phys_high)
        {
          dispatch_confirmed_edge_unlock(line, cur_high, cur_high,
                                         os_typed_now_ns(), flags);
        }
      else
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }
    }
  else
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  os_typed_session_release_op(&priv->sync.session);
}

static os_typed_listener_slot *gpio_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, gpio_sync_state, sync)->listener_slot;
}

static os_result gpio_check_listener_locked(os_typed_dev_sync *sync,
                                            const os_typed_cb_ctx *ctx,
                                            bool detach_only)
{
  const os_gpio_dev *line = gpio_from_sync_const(sync);
  (void)ctx;
  (void)detach_only;
  return (line->config.caps & OS_GPIO_CAP_IRQ) == 0u
           ? gpio_res(OS_UNSUPPORTED)
           : OS_RESULT_OK;
}

static void gpio_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);

  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->irq_cfg_seq++;
}

static void gpio_install_listener_locked(os_typed_dev_sync *sync,
                                         os_typed_cb_ctx *base)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_listener_ctx *ctx = OS_CONTAINER_OF(base, gpio_listener_ctx, base);

  line->listener = ctx->listener;
  line->listener_mask = ctx->edge_mask;
  line->irq_cfg_seq++;
}

static os_result gpio_post_listener_unlocked(os_typed_dev_sync *sync,
                                             os_typed_cb_ctx *base)
{
  (void)base;
  return sync_hw_irq_edge(gpio_from_sync(sync), OS_DEADLINE_INFINITE);
}

static const os_typed_listener_update_ops g_gpio_listener_ops =
{
  .get_slot             = gpio_get_listener_slot,
  .check_locked         = gpio_check_listener_locked,
  .detach_locked        = gpio_detach_listener_locked,
  .install_locked       = gpio_install_listener_locked,
  .post_change_unlocked = gpio_post_listener_unlocked
};

static os_typed_waiter *gpio_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_sync_state *priv = OS_CONTAINER_OF(sync, gpio_sync_state, sync);

  line->listener = NULL;
  line->listener_mask = OS_GPIO_EDGE_NONE;
  line->debounce_pending = false;
  priv->debounce_seq++;
  line->irq_cfg_seq++;
  return os_typed_wq_harvest_all_locked(&priv->wait_q,
                                        OS_TYPED_WAIT_CANCELLED);
}

static void gpio_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_sync_state *priv = OS_CONTAINER_OF(sync, gpio_sync_state, sync);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  /* Cancel debounce watchdog in Pass 1 before wait_quiesce_force so no
   * delayed timer callback can arm or enter after quiesce completes.
   */
  cancel_debounce_timer(line);
  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void gpio_reset_pass2(os_typed_dev_sync *sync)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_sync_state *priv = OS_CONTAINER_OF(sync, gpio_sync_state, sync);
  os_gpio_backend *hw;
  uint32_t caps;
  bool was_open;
  bool was_quarantined;
  bool teardown_ok = true;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&priv->sync.session);
  os_typed_pi_lock_acquire_force(&priv->irq_cfg_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_open = os_typed_session_state_locked(&priv->sync.session) !=
             OS_TYPED_SESS_CLOSED;
  was_quarantined = os_typed_sync_is_quarantined(sync);
  hw = line->hw;
  caps = line->config.caps;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if ((caps & OS_GPIO_CAP_IRQ) != 0u &&
      hw != NULL && hw->ops != NULL && hw->ops->set_irq_edge != NULL)
    {
      if (os_typed_norm_res(
            hw->ops->set_irq_edge(hw, OS_GPIO_PHYS_EDGE_NONE),
            OS_DOMAIN_GPIO).code != OS_OK)
        {
          teardown_ok = false;
        }
    }

  if ((was_open || was_quarantined) && teardown_ok &&
      hw != NULL && hw->ops != NULL && hw->ops->shutdown != NULL)
    {
      if (os_typed_norm_res(hw->ops->shutdown(hw),
                            OS_DOMAIN_GPIO).code != OS_OK)
        {
          teardown_ok = false;
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  if (hw != NULL && teardown_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_pi_lock_release(&priv->irq_cfg_lock);
  os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
  os_typed_reg_reset_pass2_destroy_listener(&priv->sync, &priv->listener_slot);
  os_typed_session_destroy(&priv->sync.session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(line, 0, offsetof(struct os_gpio_dev, sync_storage));
}

void os_gpio_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_gpio_reg,
                              gpio_reset_pass1_locked,
                              gpio_reset_pass1_drain,
                              gpio_reset_pass2,
                              NULL);
}

static os_result gpio_reg_init_inplace(os_typed_dev_sync *sync,
                                       os_typed_cb_ctx *base)
{
  gpio_sync_state *priv = OS_CONTAINER_OF(sync, gpio_sync_state, sync);
  os_result res;
  (void)base;

  res = os_typed_listener_slot_init(&priv->listener_slot);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_pi_lock_init(&priv->irq_cfg_lock);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return res;
    }

  spin_lock_init(&priv->io_lock);
  os_typed_wq_init(&priv->wait_q);
  memset(&priv->debounce_wdog, 0, sizeof(priv->debounce_wdog));
  return OS_RESULT_OK;
}

static void gpio_reg_destroy_inplace(os_typed_dev_sync *sync,
                                     os_typed_cb_ctx *base)
{
  gpio_sync_state *priv = OS_CONTAINER_OF(sync, gpio_sync_state, sync);
  (void)base;

  os_typed_pi_lock_destroy(&priv->irq_cfg_lock);
  os_typed_listener_slot_destroy(&priv->listener_slot);
}

static bool gpio_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                    const os_typed_cb_ctx *base)
{
  const gpio_sync_state *priv =
    OS_CONTAINER_OF(sync, const gpio_sync_state, sync);
  const os_gpio_dev *line = gpio_from_sync_const(sync);
  (void)base;

  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot) ||
         line->wait_busy ||
         !os_typed_wq_empty_locked(&priv->wait_q);
}

static os_result gpio_reg_apply_locked(os_typed_dev_sync *sync,
                                       os_typed_cb_ctx *base,
                                       bool is_rereg)
{
  os_gpio_dev *line = gpio_from_sync(sync);
  gpio_reg_ctx *ctx = OS_CONTAINER_OF(base, gpio_reg_ctx, base);
  os_gpio_dev *cur_owner;

  cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != line)
    {
      return gpio_res(OS_BUSY);
    }

  if (is_rereg)
    {
      os_gpio_backend *old_hw = line->hw;
      if (old_hw != NULL && old_hw != ctx->hw)
        {
          __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(line, 0, offsetof(struct os_gpio_dev, sync_storage));
    }

  line->hw = ctx->hw;
  line->config = *ctx->fcfg;
  line->stable_phys_high = logical_to_phys(ctx->fcfg->initial_level,
                                           ctx->fcfg->active_low);
  if (is_rereg)
    {
      gpio_reset_transient_locked(line, true);
    }

  __atomic_store_n(&ctx->hw->owner, line, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_gpio_reg_ops =
{
  .init_inplace    = gpio_reg_init_inplace,
  .destroy_inplace = gpio_reg_destroy_inplace,
  .is_busy_locked  = gpio_reg_is_busy_locked,
  .apply_locked    = gpio_reg_apply_locked
};

os_result os_gpio_register_device(const os_device_desc *dev,
                                  os_gpio_backend *hw)
{
  const os_gpio_family_config_t *fcfg;
  const os_gpio_backend_ops *ops;
  os_gpio_dev *line;
  gpio_sync_state *priv;
  gpio_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_GPIO, OS_DOMAIN_GPIO));

  ops = hw->ops;
  if (ops->read_phys == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_gpio_family_config_t *)(uintptr_t)dev->family_config;
  if (!gpio_config_valid(fcfg, ops))
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  line = (os_gpio_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(line);
  ctx.base._tag = 0u;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_gpio_reg, &priv->sync,
                                         OS_DOMAIN_GPIO, &g_gpio_reg_ops,
                                         &ctx.base);
}

void os_gpio_backend_irq_event(os_gpio_dev *line,
                               os_gpio_phys_edge latched_edge,
                               bool current_phys_high)
{
  gpio_sync_state *priv;
  uint32_t debounce_ms;
  irqstate_t flags;

  if (line == NULL ||
      !os_typed_dev_is_ready_acq(&dev_priv_const(line)->sync.slot_state))
    {
      return;
    }

  priv = dev_priv(line);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  debounce_ms = line->config.debounce_ms;
  if (debounce_ms == 0u)
    {
      bool edge_high = (latched_edge == OS_GPIO_PHYS_EDGE_RISING)
                         ? true
                         : ((latched_edge == OS_GPIO_PHYS_EDGE_FALLING)
                              ? false
                              : current_phys_high);
      dispatch_confirmed_edge_unlock(line, edge_high, current_phys_high,
                                     os_typed_now_ns(), flags);
      return;
    }

  /* Release Level-4 session.lock before acquiring Level-2 critical section
   * so lock order remains strictly Level-2 -> Level-4.
   */
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  {
    irqstate_t cflags = enter_critical_section();
    irqstate_t sflags = spin_lock_irqsave(&priv->sync.session.lock);
    uint32_t armed_seq = 0u;
    bool pinned = false;

    if (os_typed_dev_is_ready_acq(&priv->sync.slot_state) &&
        os_typed_session_accepts_user_io_locked(&priv->sync.session) &&
        line->config.debounce_ms > 0u &&
        (line->listener_mask | line->wait_mask) != 0u &&
        os_typed_session_try_enter_op_locked(&priv->sync.session))
      {
        debounce_ms = line->config.debounce_ms;
        armed_seq = ++priv->debounce_seq;
        line->debounce_pending = true;
        pinned = true;
      }
    spin_unlock_irqrestore(&priv->sync.session.lock, sflags);

    if (pinned)
      {
        clock_t ticks = MSEC2TICK((clock_t)debounce_ms);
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
        if (wd_ret < 0)
          {
            sflags = spin_lock_irqsave(&priv->sync.session.lock);
            if (priv->debounce_seq == armed_seq)
              {
                line->debounce_pending = false;
                priv->debounce_seq++;
              }
            spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          }
      }

    leave_critical_section(cflags);

    if (pinned)
      {
        os_typed_session_release_op(&priv->sync.session);
      }
  }
}

os_result os_gpio_open_device(const struct os_device_desc *dev, os_gpio *out)
{
  os_gpio_dev *line;
  gpio_sync_state *priv;
  uint32_t handle_u32 = 0u;
  bool init_high;
  irqstate_t flags;
  os_result res;

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_GPIO, OS_DOMAIN_GPIO,
                                      out != NULL ? &out->v : NULL));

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
  os_typed_wq_init(&priv->wait_q);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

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

static void gpio_cancel_close_resync(os_gpio_dev *line)
{
  gpio_sync_state *priv = dev_priv(line);
  os_typed_waiter *cancel_wake;
  bool resync;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  cancel_wake = os_typed_session_cancel_close_locked(&priv->sync.session);
  line->irq_cfg_seq++;
  resync = os_typed_session_try_enter_op_locked(&priv->sync.session);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(cancel_wake);
  if (resync)
    {
      (void)sync_hw_irq_edge(line, OS_DEADLINE_IMMEDIATE);
      os_typed_session_release_op(&priv->sync.session);
    }
}

os_result os_gpio_close(os_gpio gpio, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_gpio_dev *line;
  gpio_sync_state *priv;
  os_typed_waiter *wake;
  bool need_disarm;
  irqstate_t flags;
  os_result sres;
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
  wake = os_typed_wq_harvest_all_locked(&priv->wait_q,
                                        OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);

  /* Temporarily mask pin IRQ while draining in-flight ops/callbacks without
   * clearing listener/listener_mask or cancelling debounce watchdog yet, so
   * OS_TIMEOUT atomically cancels close and re-arms pin IRQ intact.
   */
  sres = sync_hw_irq_edge(line, deadline);
  if (sres.code == OS_BUSY && deadline.monotonic_ns == 0u)
    {
      wres = gpio_res(OS_TIMEOUT);
    }
  else if (sres.code != OS_OK)
    {
      wres = sres;
    }
  else
    {
      wres = os_typed_session_wait_quiesce_keep_close(&priv->sync.session,
                                                      deadline,
                                                      OS_DOMAIN_GPIO);
    }

  if (wres.code != OS_OK)
    {
      gpio_cancel_close_resync(line);
      return wres;
    }

  /* Quiesced with _state == CLOSING: family_reset waits until finish_close. */
  os_typed_pi_lock_acquire_force(&priv->irq_cfg_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  need_disarm = (line->hw_phys_edge_mask != OS_GPIO_PHYS_EDGE_NONE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (need_disarm &&
      (line->config.caps & OS_GPIO_CAP_IRQ) != 0u &&
      line->hw->ops->set_irq_edge != NULL)
    {
      sres = os_typed_norm_res(
        line->hw->ops->set_irq_edge(line->hw, OS_GPIO_PHYS_EDGE_NONE),
        OS_DOMAIN_GPIO);
      if (sres.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->irq_cfg_lock);
          gpio_cancel_close_resync(line);
          return sres;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      line->hw_phys_edge_mask = OS_GPIO_PHYS_EDGE_NONE;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  if (line->hw->ops->shutdown != NULL)
    {
      sres = os_typed_norm_res(line->hw->ops->shutdown(line->hw),
                               OS_DOMAIN_GPIO);
      if (sres.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->irq_cfg_lock);
          gpio_cancel_close_resync(line);
          return sres;
        }
    }

  cancel_debounce_timer(line);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  line->irq_cfg_seq++;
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

static bool gpio_wait_edge_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const gpio_wait_ctx *ctx = (const gpio_wait_ctx *)arg;
  (void)q;
  return !ctx->line->wait_event_ready &&
         !os_typed_session_is_aborted_locked(
           &dev_priv(ctx->line)->sync.session, ctx->start_abort_seq);
}

os_result os_gpio_set_listener(os_gpio gpio,
                               os_gpio_listener *listener,
                               uint32_t edge_mask)
{
  gpio_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return gpio_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_edge == NULL)
    {
      return gpio_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.edge_mask = edge_mask;
  return os_typed_reg_set_listener(&g_gpio_reg, gpio.v, OS_DOMAIN_GPIO,
                                   edge_mask, (uint32_t)OS_GPIO_EV_ALL,
                                   listener != NULL, &g_gpio_listener_ops,
                                   &ctx.base);
}

os_result os_gpio_wait_edge(os_gpio gpio,
                            uint32_t edge_mask,
                            os_gpio_event *out_event,
                            os_deadline deadline)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  gpio_wait_ctx wctx;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result wres = OS_RESULT_OK;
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
  line->wait_mask = edge_mask;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = sync_hw_irq_edge(line, OS_DEADLINE_INFINITE);
  if (res.code != OS_OK)
    {
      goto out_disarm;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!line->wait_event_ready)
    {
      wctx.line = line;
      wctx.start_abort_seq = start_abort_seq;
      wres = os_typed_wq_wait_deadline_locked(&priv->wait_q,
                                              &priv->sync.session.lock,
                                              &flags, 0u,
                                              gpio_wait_edge_busy_locked,
                                              (uintptr_t)&wctx,
                                              deadline, OS_DOMAIN_GPIO);
    }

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
  else
    {
      res = (wres.code != OS_OK) ? wres : gpio_res(OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

out_disarm:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  line->wait_mask = OS_GPIO_EDGE_NONE;
  line->wait_busy = false;
  line->wait_event_ready = false;
  line->irq_cfg_seq++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  (void)sync_hw_irq_edge(line, OS_DEADLINE_INFINITE);

out_release:
  release_session_op(line);
  return res;
}

os_result os_gpio_abort(os_gpio gpio)
{
  os_gpio_dev *line = NULL;
  gpio_sync_state *priv;
  os_typed_waiter *wake;
  irqstate_t flags;

  OS_TRY(acquire_session_op(gpio, true, false, NULL, &line));
  priv = dev_priv(line);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  wake = os_typed_wq_harvest_all_locked(&priv->wait_q,
                                        OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  release_session_op(line);
  return OS_RESULT_OK;
}
