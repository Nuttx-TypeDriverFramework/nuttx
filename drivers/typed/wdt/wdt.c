#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/wdt.h>
#include <nuttx/typed/backend/wdt_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/wdt.h>
#include <string.h>

typedef struct wdt_sync_state
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_pi_lock       lifecycle_lock;
  os_typed_listener_slot listener_slot;
} wdt_sync_state;

_Static_assert(sizeof(wdt_sync_state) <=
               sizeof(((struct os_wdt_dev *)0)->sync_storage),
               "os_wdt_dev.sync_storage too small for wdt_sync_state");
_Static_assert(_Alignof(wdt_sync_state) <= _Alignof(uint64_t),
               "os_wdt_dev.sync_storage alignment mismatch");

static os_typed_registry g_wdt_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result wdt_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_WDT, 0u, 0u);
}

static inline os_result wdt_err(uint16_t code, os_wdt_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_WDT, 0u, (uint32_t)detail);
}

static inline bool wdt_in_bad_thread_context(void)
{
  return up_interrupt_context() || os_typed_irqs_disabled();
}

static inline wdt_sync_state *dev_priv(os_wdt_dev *dev)
{
  return (wdt_sync_state *)(uintptr_t)dev->sync_storage;
}

static inline os_wdt_dev *wdt_from_reg_node(os_typed_reg_node *node)
{
  wdt_sync_state *priv = OS_CONTAINER_OF(node, wdt_sync_state, reg_node);
  return (os_wdt_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_wdt_dev, sync_storage));
}

static os_wdt_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_wdt_reg, slot);
  return node != NULL ? wdt_from_reg_node(node) : NULL;
}

static os_result resolve_handle_dev(os_wdt handle,
                                    uint16_t *out_slot,
                                    uint16_t *out_gen,
                                    os_wdt_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_wdt_dev *wdev;

  *out_dev = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return wdt_res(OS_NOT_FOUND);
    }

  wdev = find_dev_by_slot(slot);
  if (wdev == NULL || !wdev->initialized)
    {
      return wdt_res(OS_NOT_FOUND);
    }

  *out_slot = slot;
  *out_gen = gen;
  *out_dev = wdev;
  return OS_RESULT_OK;
}

static inline bool session_matches_handle_locked(const os_wdt_dev *wdev,
                                                 const wdt_sync_state *priv,
                                                 uint16_t slot,
                                                 uint16_t gen)
{
  return priv->session.slot == slot &&
         priv->session.open &&
         !priv->session.closing &&
         !wdev->resetting &&
         priv->session.generation == gen;
}

static os_result acquire_fast_op(os_wdt handle, os_wdt_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_wdt_dev *wdev = NULL;
  os_result res;

  *out_dev = NULL;
  OS_TRY(resolve_handle_dev(handle, &slot, &gen, &wdev));

  res = os_typed_session_acquire_op(&dev_priv(wdev)->session,
                                    handle.v,
                                    OS_DOMAIN_WDT,
                                    true,
                                    NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_dev = wdev;
  return OS_RESULT_OK;
}

static void release_fast_op(os_wdt_dev *wdev)
{
  os_typed_session_release_op(&dev_priv(wdev)->session);
}

/* =========================================================================
 * Backend Registration, Pre-timeout Dispatch, and Family Reset
 * =========================================================================
 */

os_result os_wdt_register_device(const os_device_desc *dev,
                                 os_wdt_backend *backend)
{
  os_wdt_dev *wdev;
  const os_wdt_family_config_t *fcfg;
  const os_wdt_backend_ops *ops;
  wdt_sync_state *priv;
  bool stoppable;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_WDT || backend == NULL || backend->ops == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_wdt_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  ops = backend->ops;
  if (ops->start == NULL || ops->feed == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if ((backend->info.caps & ~OS_WDT_CAP_ALL_MASK) != 0u)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  stoppable = (backend->info.caps & OS_WDT_CAP_STOPPABLE) != 0u;
  if (stoppable != (ops->stop != NULL))
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (backend->info.min_timeout_us == 0u ||
      backend->info.min_timeout_us > backend->info.max_timeout_us ||
      backend->info.clock_hz == 0u ||
      backend->info.reserved[0] != 0u ||
      backend->info.reserved[1] != 0u)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  wdev = (os_wdt_dev *)(uintptr_t)dev->runtime;
  if (backend->owner != NULL && backend->owner != wdev)
    {
      return wdt_res(OS_BUSY);
    }

  priv = dev_priv(wdev);
  if (wdev->initialized)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->session.lock);
      bool busy = priv->session.open || wdev->running;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (busy)
        {
          return wdt_res(OS_BUSY);
        }
    }

  if (!wdev->initialized)
    {
      memset(wdev, 0, sizeof(*wdev));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return wdt_res(OS_NO_MEMORY);
        }

      if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return wdt_res(OS_NO_MEMORY);
        }

      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          os_typed_session_destroy(&priv->session);
          return wdt_res(OS_NO_MEMORY);
        }

      wdev->initialized = true;
      newly_init = true;
    }

  wdev->dev = dev;
  wdev->hw = backend;
  wdev->info = backend->info;
  wdev->config = *fcfg;
  backend->owner = wdev;

  if (!wdev->registered)
    {
      irqstate_t flags;
      os_result rres = os_typed_reg_add(&g_wdt_reg, &priv->reg_node);

      if (rres.code != OS_OK)
        {
          backend->owner = NULL;
          if (newly_init)
            {
              os_typed_listener_slot_destroy(&priv->listener_slot);
              os_typed_pi_lock_destroy(&priv->lifecycle_lock);
              os_typed_session_destroy(&priv->session);
              wdev->initialized = false;
            }
          return os_typed_norm_res(rres, OS_DOMAIN_WDT);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      wdev->registered = true;
    }

  return OS_RESULT_OK;
}

void os_wdt_backend_on_pretimeout(os_wdt_backend *backend)
{
  os_wdt_dev *wdev;
  wdt_sync_state *priv;
  os_wdt_pretimeout_listener *cb;
  os_wdt_pretimeout_event ev;
  irqstate_t flags;
  uint32_t wake_l;
  uint32_t wake_s;

  if (backend == NULL || backend->owner == NULL)
    {
      return;
    }

  wdev = backend->owner;
  if (!wdev->initialized)
    {
      return;
    }

  priv = dev_priv(wdev);
  flags = spin_lock_irqsave(&priv->session.lock);

  wdev->pretimeout_count++;

  if (wdev->listener == NULL ||
      wdev->listener->on_pretimeout == NULL ||
      !priv->session.open ||
      priv->session.closing ||
      wdev->resetting)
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

  cb = wdev->listener;
  ev.timestamp_ns = os_typed_now_ns();
  ev.remaining_us = wdev->actual_pretimeout_us;
  ev.seq = wdev->pretimeout_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  cb->on_pretimeout(cb, &ev);

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_l = os_typed_listener_slot_leave_locked(&priv->listener_slot);
  wake_s = os_typed_session_leave_op_locked(&priv->session);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_listener_slot_notify_quiesce(&priv->listener_slot, wake_l);
  os_typed_session_notify_quiesce(&priv->session, wake_s);
}

void os_wdt_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_wdt_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_wdt_dev *wdev = wdt_from_reg_node(cur);
      wdt_sync_state *priv = dev_priv(wdev);

      cur->next = NULL;
      cur->slot = 0u;

      if (wdev->initialized)
        {
          irqstate_t flags;
          bool can_stop;
          bool call_close;
          bool lc_locked;

          flags = spin_lock_irqsave(&priv->session.lock);
          wdev->resetting = true;
          priv->session.closing = true;
          priv->session.abort_seq++;
          wdev->listener = NULL;
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_WDT);

          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_WDT).code == OS_OK;

          flags = spin_lock_irqsave(&priv->session.lock);
          can_stop = wdev->running &&
                     ((wdev->info.caps & OS_WDT_CAP_STOPPABLE) != 0u) &&
                     wdev->hw != NULL &&
                     wdev->hw->ops != NULL &&
                     wdev->hw->ops->stop != NULL;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (can_stop)
            {
              (void)wdev->hw->ops->stop(wdev->hw);
              flags = spin_lock_irqsave(&priv->session.lock);
              wdev->running = false;
              spin_unlock_irqrestore(&priv->session.lock, flags);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          call_close = !wdev->running &&
                       wdev->hw_powered &&
                       wdev->hw != NULL &&
                       wdev->hw->ops != NULL &&
                       wdev->hw->ops->session_close != NULL;
          if (call_close)
            {
              wdev->hw_powered = false;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (call_close)
            {
              wdev->hw->ops->session_close(wdev->hw);
            }

          if (wdev->hw != NULL)
            {
              wdev->hw->owner = NULL;
            }

          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          os_typed_session_destroy(&priv->session);

          wdev->initialized = false;
          wdev->registered = false;
          wdev->running = false;
          wdev->hw_powered = false;
          wdev->reconfiguring = false;
          wdev->resetting = false;
          wdev->listener = NULL;
          wdev->actual_timeout_us = 0u;
          wdev->actual_window_min_us = 0u;
          wdev->actual_pretimeout_us = 0u;
          wdev->last_feed_us = 0u;
          wdev->feed_count = 0u;
          wdev->pretimeout_count = 0u;
        }

      cur = next;
    }
}

/* =========================================================================
 * Public Session Lifecycle APIs (Thread Context Only)
 * =========================================================================
 */

os_result os_wdt_open_device(const struct os_device_desc *dev, os_wdt *out)
{
  os_wdt_dev *wdev;
  wdt_sync_state *priv;
  uint32_t handle_u32 = 0u;
  bool need_power;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_WDT_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_WDT)
    {
      return wdt_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return wdt_res(OS_UNAVAILABLE);
    }

  wdev = (os_wdt_dev *)(uintptr_t)dev->runtime;
  if (!wdev->initialized || !wdev->registered ||
      wdev->hw == NULL || wdev->hw->ops == NULL)
    {
      return wdt_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(wdev);
  OS_TRY(os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_WDT));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (wdev->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_UNAVAILABLE);
    }

  if (priv->session.open || priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_BUSY);
    }

  need_power = !wdev->hw_powered && wdev->hw->ops->session_open != NULL;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (need_power)
    {
      res = wdev->hw->ops->session_open(wdev->hw);
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return os_typed_norm_res(res, OS_DOMAIN_WDT);
        }
    }

  res = os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_WDT);
  if (res.code != OS_OK)
    {
      if (need_power && !wdev->running &&
          wdev->hw->ops->session_close != NULL)
        {
          wdev->hw->ops->session_close(wdev->hw);
        }
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (need_power)
    {
      wdev->hw_powered = true;
    }
  wdev->listener = NULL;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_wdt_open(const os_wdt_alias *alias, os_wdt *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_WDT_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_WDT, &dev);
  if (res.code != OS_OK)
    {
      return wdt_res(res.code);
    }

  return os_wdt_open_device(dev, out);
}

os_result os_wdt_open_path(const char *path, os_wdt *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_WDT_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_WDT, &dev);
  if (res.code != OS_OK)
    {
      return wdt_res(res.code);
    }

  return os_wdt_open_device(dev, out);
}

os_result os_wdt_close(os_wdt wdt, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  irqstate_t flags;
  bool call_session_close;
  os_result res;

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(wdt, &slot, &gen, &wdev));
  priv = dev_priv(wdev);

  /* Step 1: Acquire lifecycle lock with caller deadline */

  OS_TRY(os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                  deadline,
                                  OS_DOMAIN_WDT));

  /* Step 2: Validate handle and enforce stoppable armed guard without
   * touching session.closing so concurrent feed() is never disturbed.
   */

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(wdev, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_NOT_FOUND);
    }

  if ((wdev->info.caps & OS_WDT_CAP_STOPPABLE) != 0u && wdev->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_err(OS_BUSY, OS_WDT_ERR_ALREADY_RUNNING);
    }

  /* Step 3: Enter closing state (preserving listener during wait) and quiesce */

  priv->session.closing = true;
  priv->session.abort_seq++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->session.quiesce_sem);
  res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_WDT);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return res;
    }

  /* Step 4: active_ops == 0 (and listener callbacks == 0 via double-count).
   * Detach listener, park clock/IRQ only when disarmed, and release session.
   */

  flags = spin_lock_irqsave(&priv->session.lock);
  wdev->listener = NULL;
  call_session_close = !wdev->running &&
                       wdev->hw_powered &&
                       wdev->hw != NULL &&
                       wdev->hw->ops != NULL &&
                       wdev->hw->ops->session_close != NULL;
  if (call_session_close)
    {
      wdev->hw_powered = false;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (call_session_close)
    {
      wdev->hw->ops->session_close(wdev->hw);
    }

  os_typed_session_finish_close(&priv->session);
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Immutable Capability & Live Telemetry Snapshots (O(1), ISR-Safe)
 * =========================================================================
 */

os_result os_wdt_get_info(os_wdt wdt, os_wdt_info *out)
{
  os_wdt_dev *wdev = NULL;

  if (out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(wdt, &wdev));
  *out = wdev->info;
  release_fast_op(wdev);
  return OS_RESULT_OK;
}

os_result os_wdt_get_state(os_wdt wdt, os_wdt_state *out)
{
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  os_wdt_state snap;
  irqstate_t flags;

  if (out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(wdt, &wdev));
  priv = dev_priv(wdev);
  memset(&snap, 0, sizeof(snap));

  flags = spin_lock_irqsave(&priv->session.lock);
  snap.last_feed_us = wdev->last_feed_us;
  snap.feed_count = wdev->feed_count;
  snap.pretimeout_count = wdev->pretimeout_count;
  snap.running = wdev->running;
  if (wdev->running)
    {
      snap.timeout_us = wdev->actual_timeout_us;
      snap.window_min_us = wdev->actual_window_min_us;
      snap.pretimeout_us = wdev->actual_pretimeout_us;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  *out = snap;
  release_fast_op(wdev);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Watchdog Control APIs
 * =========================================================================
 */

os_result os_wdt_start(os_wdt wdt, const os_wdt_config *cfg)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  os_wdt_hw_timing timing;
  irqstate_t flags;
  uint64_t now_us;
  os_result res;

  if (cfg == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(wdt, &slot, &gen, &wdev));
  priv = dev_priv(wdev);

  OS_TRY(os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_WDT));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(wdev, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_NOT_FOUND);
    }

  if (wdev->running &&
      (wdev->info.caps & OS_WDT_CAP_RECONFIGURE_RUNNING) == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_err(OS_BUSY, OS_WDT_ERR_ALREADY_RUNNING);
    }

  if (cfg->timeout_us == 0u ||
      cfg->timeout_us < wdev->info.min_timeout_us ||
      cfg->timeout_us > wdev->info.max_timeout_us)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_TIMEOUT_RANGE);
    }

  if (cfg->window_min_us > 0u)
    {
      if ((wdev->info.caps & OS_WDT_CAP_WINDOW) == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_WINDOW_INVALID);
        }

      if (cfg->window_min_us >= cfg->timeout_us)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_WINDOW_INVALID);
        }
    }

  if (cfg->pretimeout_us > 0u)
    {
      if ((wdev->info.caps & OS_WDT_CAP_PRETIMEOUT_IRQ) == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_PRETIMEOUT_UNSUP);
        }

      if (cfg->pretimeout_us >= cfg->timeout_us)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_PRETIMEOUT_UNSUP);
        }
    }

  if (wdev->running)
    {
      wdev->reconfiguring = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  memset(&timing, 0, sizeof(timing));
  res = wdev->hw->ops->start(wdev->hw, cfg, &timing);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      wdev->reconfiguring = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return os_typed_norm_res(res, OS_DOMAIN_WDT);
    }

  now_us = os_typed_now_ns() / UINT64_C(1000);
  flags = spin_lock_irqsave(&priv->session.lock);
  wdev->running = true;
  wdev->reconfiguring = false;
  wdev->actual_timeout_us = timing.actual_timeout_us;
  wdev->actual_window_min_us =
    (cfg->window_min_us > 0u) ? timing.actual_window_min_us : 0u;
  wdev->actual_pretimeout_us =
    (cfg->pretimeout_us > 0u) ? timing.actual_pretimeout_us : 0u;
  wdev->last_feed_us = now_us;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

os_result os_wdt_feed(os_wdt wdt)
{
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  irqstate_t flags;
  os_result res;

  OS_TRY(acquire_fast_op(wdt, &wdev));
  priv = dev_priv(wdev);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (wdev->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(wdev);
      return wdt_res(OS_NOT_FOUND);
    }

  if (!wdev->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(wdev);
      return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_NOT_RUNNING);
    }

  if (wdev->reconfiguring)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(wdev);
      return wdt_res(OS_BUSY);
    }

  res = wdev->hw->ops->feed(wdev->hw);
  if (res.code == OS_OK)
    {
      wdev->feed_count++;
      wdev->last_feed_us = os_typed_now_ns() / UINT64_C(1000);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_fast_op(wdev);
  return os_typed_norm_res(res, OS_DOMAIN_WDT);
}

os_result os_wdt_stop(os_wdt wdt)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(wdt, &slot, &gen, &wdev));
  priv = dev_priv(wdev);

  OS_TRY(os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_WDT));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(wdev, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_NOT_FOUND);
    }

  /* Strict order: check CAP_STOPPABLE before checking running state */

  if ((wdev->info.caps & OS_WDT_CAP_STOPPABLE) == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_NON_STOPPABLE);
    }

  if (!wdev->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_NOT_RUNNING);
    }

  wdev->reconfiguring = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = wdev->hw->ops->stop(wdev->hw);

  flags = spin_lock_irqsave(&priv->session.lock);
  wdev->reconfiguring = false;
  if (res.code == OS_OK)
    {
      wdev->running = false;
      wdev->actual_timeout_us = 0u;
      wdev->actual_window_min_us = 0u;
      wdev->actual_pretimeout_us = 0u;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return os_typed_norm_res(res, OS_DOMAIN_WDT);
}

/* =========================================================================
 * Pre-timeout Listener Registration (Detach -> Drain -> Install)
 * =========================================================================
 */

os_result os_wdt_set_pretimeout_listener(os_wdt wdt,
                                         os_wdt_pretimeout_listener *listener)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  irqstate_t flags;

  if (wdt_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_pretimeout == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(resolve_handle_dev(wdt, &slot, &gen, &wdev));
  priv = dev_priv(wdev);

  OS_TRY(os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_WDT));

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &wdev->resetting,
                                           &flags))
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_NOT_FOUND);
    }

  if (!session_matches_handle_locked(wdev, priv, slot, gen))
    {
      os_typed_listener_slot_end_update(&priv->listener_slot,
                                        &priv->session.lock,
                                        flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_NOT_FOUND);
    }

  if (listener != NULL &&
      (wdev->info.caps & OS_WDT_CAP_PRETIMEOUT_IRQ) == 0u)
    {
      os_typed_listener_slot_end_update(&priv->listener_slot,
                                        &priv->session.lock,
                                        flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_PRETIMEOUT_UNSUP);
    }

  /* Detach -> Drain -> Install */

  wdev->listener = NULL;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);
  if (!session_matches_handle_locked(wdev, priv, slot, gen))
    {
      os_typed_listener_slot_end_update(&priv->listener_slot,
                                        &priv->session.lock,
                                        flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return wdt_res(OS_NOT_FOUND);
    }
  wdev->listener = listener;

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}
