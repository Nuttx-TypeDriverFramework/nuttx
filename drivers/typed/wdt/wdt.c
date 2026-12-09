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
  os_typed_dev_sync      sync;
  os_typed_pi_lock       lifecycle_lock;
  os_typed_listener_slot listener_slot;
  bool                   lock_ready;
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

static inline wdt_sync_state *dev_priv(os_wdt_dev *dev)
{
  return (wdt_sync_state *)(uintptr_t)dev->sync_storage;
}

static inline os_wdt_dev *wdt_from_sync(os_typed_dev_sync *sync)
{
  wdt_sync_state *priv = OS_CONTAINER_OF(sync, wdt_sync_state, sync);
  return (os_wdt_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_wdt_dev, sync_storage));
}

static os_result acquire_fast_op(os_wdt handle, os_wdt_dev **out_dev)
{
  os_typed_dev_sync *sync = NULL;

  *out_dev = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_wdt_reg, handle.v, OS_DOMAIN_WDT,
                                 true, false, NULL, &sync));
  *out_dev = wdt_from_sync(sync);
  return OS_RESULT_OK;
}

static void release_session_op(os_wdt_dev *wdev)
{
  os_typed_session_release_op(&dev_priv(wdev)->sync.session);
}

static os_result wdt_can_close_locked(os_typed_dev_sync *sync)
{
  const os_wdt_dev *wdev = wdt_from_sync(sync);

  if ((wdev->info.caps & OS_WDT_CAP_STOPPABLE) != 0u && wdev->running)
    {
      return wdt_err(OS_BUSY, OS_WDT_ERR_ALREADY_RUNNING);
    }

  return OS_RESULT_OK;
}

/* Caller MUST hold priv->lifecycle_lock (and never gate an armed WDT). */
static void wdt_power_down_if_idle(os_wdt_dev *wdev)
{
  os_typed_session *sess = &dev_priv(wdev)->sync.session;
  irqstate_t flags;
  bool do_close;

  flags = spin_lock_irqsave(&sess->lock);
  do_close = !wdev->running &&
             wdev->hw_powered &&
             wdev->hw->ops->session_close != NULL;
  if (do_close)
    {
      wdev->hw_powered = false;
    }
  spin_unlock_irqrestore(&sess->lock, flags);

  if (do_close)
    {
      wdev->hw->ops->session_close(wdev->hw);
    }
}

static os_result wdt_enter_ctrl_op(os_wdt wdt,
                                   os_wdt_dev **out_wdev,
                                   irqstate_t *out_flags)
{
  os_typed_dev_sync *sync = NULL;
  os_wdt_dev *wdev;
  wdt_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_acquire_op(&g_wdt_reg, wdt.v, OS_DOMAIN_WDT,
                                 false, false, NULL, &sync));
  wdev = wdt_from_sync(sync);
  priv = dev_priv(wdev);

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_WDT);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&sync->session);
      return res;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  if (!os_typed_session_is_active_locked(&sync->session))
    {
      spin_unlock_irqrestore(&sync->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      os_typed_session_release_op(&sync->session);
      return wdt_res(OS_NOT_FOUND);
    }

  *out_wdev = wdev;
  *out_flags = flags;
  return OS_RESULT_OK;
}

typedef struct wdt_listener_ctx
{
  os_typed_listener_update_ctx base;
  os_wdt_pretimeout_listener  *listener;
} wdt_listener_ctx;

static os_typed_listener_slot *wdt_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, wdt_sync_state, sync)->listener_slot;
}

static os_result wdt_check_listener_locked(
  os_typed_dev_sync *sync,
  const os_typed_listener_update_ctx *base)
{
  const os_wdt_dev *wdev = wdt_from_sync(sync);
  (void)base;

  if ((wdev->info.caps & OS_WDT_CAP_PRETIMEOUT_IRQ) == 0u)
    {
      return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_PRETIMEOUT_UNSUP);
    }

  return OS_RESULT_OK;
}

static os_typed_listener_slot *wdt_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  wdt_from_sync(sync)->listener = NULL;
  return wdt_get_listener_slot(sync);
}

static void wdt_install_listener_locked(os_typed_dev_sync *sync,
                                        os_typed_listener_update_ctx *base)
{
  wdt_listener_ctx *ctx = OS_CONTAINER_OF(base, wdt_listener_ctx, base);

  wdt_from_sync(sync)->listener = ctx->listener;
}

static const os_typed_listener_update_ops g_wdt_listener_ops =
{
  .get_slot       = wdt_get_listener_slot,
  .check_locked   = wdt_check_listener_locked,
  .detach_locked  = wdt_detach_listener_locked,
  .install_locked = wdt_install_listener_locked
};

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
  irqstate_t rflags;
  irqstate_t sflags;
  bool stoppable;
  os_wdt_dev *owner;
  os_result rres;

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
  priv = dev_priv(wdev);

  rflags = spin_lock_irqsave(&g_wdt_reg.lock);
  owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (g_wdt_reg.resetting || (owner != NULL && owner != wdev))
    {
      spin_unlock_irqrestore(&g_wdt_reg.lock, rflags);
      return wdt_res(OS_BUSY);
    }

  if (__atomic_load_n(&wdev->initialized, __ATOMIC_ACQUIRE))
    {
      bool in_reg = priv->sync.reg_node.slot != 0u &&
                    os_typed_reg_find_locked(&g_wdt_reg,
                                             priv->sync.reg_node.slot) ==
                      &priv->sync.reg_node;
      if (!in_reg)
        {
          spin_unlock_irqrestore(&g_wdt_reg.lock, rflags);
          return wdt_res(OS_BUSY);
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot) ||
          wdev->running)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_wdt_reg.lock, rflags);
          return wdt_res(OS_BUSY);
        }

      if (wdev->hw != NULL && wdev->hw != backend)
        {
          __atomic_store_n(&wdev->hw->owner, NULL, __ATOMIC_RELEASE);
        }
      wdev->hw = backend;
      wdev->info = backend->info;
      __atomic_store_n(&backend->owner, wdev, __ATOMIC_RELEASE);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_wdt_reg.lock, rflags);
      return OS_RESULT_OK;
    }

  memset(wdev, 0, offsetof(struct os_wdt_dev, initialized));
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

  __atomic_store_n(&wdev->initialized, true, __ATOMIC_RELEASE);
  __atomic_store_n(&backend->owner, wdev, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_wdt_reg.lock, rflags);

  if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
    {
      rres = wdt_res(OS_NO_MEMORY);
      goto fail_unclaim;
    }

  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      rres = wdt_res(OS_NO_MEMORY);
      goto fail_unclaim;
    }

  wdev->hw = backend;
  wdev->info = backend->info;

  rres = os_typed_reg_publish(&g_wdt_reg, &priv->sync, NULL, OS_DOMAIN_WDT);
  if (rres.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      goto fail_unclaim;
    }

  return OS_RESULT_OK;

fail_unclaim:
  os_typed_session_destroy(&priv->sync.session);
  rflags = spin_lock_irqsave(&g_wdt_reg.lock);
  __atomic_store_n(&backend->owner, NULL, __ATOMIC_RELEASE);
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  __atomic_store_n(&wdev->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_wdt_reg.lock, rflags);
  return rres;
}

void os_wdt_backend_on_pretimeout(os_wdt_backend *backend)
{
  os_wdt_dev *wdev;
  wdt_sync_state *priv;
  os_wdt_pretimeout_listener *cb;
  os_wdt_pretimeout_event ev;
  irqstate_t flags;

  if (backend == NULL)
    {
      return;
    }

  wdev = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (wdev == NULL || !__atomic_load_n(&wdev->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  priv = dev_priv(wdev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session) ||
      !__atomic_load_n(&wdev->initialized, __ATOMIC_ACQUIRE))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  wdev->pretimeout_count++;

  if (wdev->listener == NULL ||
      wdev->listener->on_pretimeout == NULL ||
      !os_typed_session_is_active_locked(&priv->sync.session) ||
      !os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                  &priv->listener_slot))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  cb = wdev->listener;
  ev.timestamp_ns = os_typed_now_ns();
  ev.remaining_us = wdev->actual_pretimeout_us;
  ev.seq = wdev->pretimeout_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  cb->on_pretimeout(cb, &ev);
  os_typed_session_leave_listener(&priv->sync.session, &priv->listener_slot);
}

static os_typed_waiter *wdt_reset_pass1_locked(os_typed_dev_sync *sync)
{
  wdt_from_sync(sync)->listener = NULL;
  return NULL;
}

static void wdt_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_wdt_dev *wdev = wdt_from_sync(sync);
  wdt_sync_state *priv = dev_priv(wdev);
  irqstate_t flags;

  if (!__atomic_load_n(&wdev->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &sync->session.lock,
                                      &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);
}

static void wdt_reset_pass2(os_typed_dev_sync *sync)
{
  os_wdt_dev *wdev = wdt_from_sync(sync);
  wdt_sync_state *priv = dev_priv(wdev);
  irqstate_t flags;
  bool can_stop;

  if (!__atomic_load_n(&wdev->initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  /* 4-state session pins OPENING, CLOSING, and active_ops (covering all
   * lifecycle_lock holders), so no auxiliary inflight counter is needed.
   */
  os_typed_session_wait_quiesce_force(&sync->session);

  os_typed_pi_lock_acquire_force(&priv->lifecycle_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  can_stop = wdev->running &&
             ((wdev->info.caps & OS_WDT_CAP_STOPPABLE) != 0u);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (can_stop)
    {
      (void)wdev->hw->ops->stop(wdev->hw);
      flags = spin_lock_irqsave(&sync->session.lock);
      wdev->running = false;
      spin_unlock_irqrestore(&sync->session.lock, flags);
    }

  wdt_power_down_if_idle(wdev);
  __atomic_store_n(&wdev->hw->owner, NULL, __ATOMIC_RELEASE);
  os_typed_pi_lock_release(&priv->lifecycle_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &sync->session.lock,
                                                   &flags);
  __atomic_store_n(&wdev->initialized, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_pi_lock_destroy(&priv->lifecycle_lock);
  os_typed_session_destroy(&sync->session);
  memset(wdev, 0, offsetof(struct os_wdt_dev, initialized));
}

void os_wdt_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  /* Pass 1b keeps g_wdt_reg.head visible so concurrent
   * os_wdt_set_pretimeout_listener(h, NULL) / waitset_unbind() can still
   * pin and drain active pretimeout callbacks (zero listener UAF).
   */
  os_typed_reg_reset_two_pass(&g_wdt_reg,
                              wdt_reset_pass1_locked,
                              wdt_reset_pass1_drain,
                              wdt_reset_pass2);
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

  if (os_typed_in_bad_thread_context())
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
  priv = dev_priv(wdev);

  res = os_typed_reg_begin_open(&g_wdt_reg, &priv->sync, OS_DOMAIN_WDT,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? wdt_res(OS_UNAVAILABLE) : res;
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_WDT);
  if (res.code != OS_OK)
    {
      os_typed_session_abort_open(&priv->sync.session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = wdt_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }

  need_power = !wdev->hw_powered && wdev->hw->ops->session_open != NULL;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (need_power)
    {
      res = os_typed_norm_res(wdev->hw->ops->session_open(wdev->hw),
                              OS_DOMAIN_WDT);
      if (res.code != OS_OK)
        {
          goto fail_unlock;
        }
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (need_power)
    {
      wdev->hw_powered = true;
    }
  wdev->listener = NULL;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Release lifecycle_lock BEFORE leaving OPENING so Pass 2 wait_quiesce_force
   * guarantees lifecycle_lock has no holder once commit_open publishes OPEN.
   */
  os_typed_pi_lock_release(&priv->lifecycle_lock);

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      if (need_power)
        {
          os_typed_pi_lock_acquire_force(&priv->lifecycle_lock);
          wdt_power_down_if_idle(wdev);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
        }
      os_typed_session_abort_open(&priv->sync.session);
      return wdt_res(OS_UNAVAILABLE);
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_unlock:
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_wdt_open(const os_wdt_alias *alias, os_wdt *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_WDT_INVALID;
    }

  if (alias == NULL || out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_WDT, OS_DOMAIN_WDT, &dev));
  return os_wdt_open_device(dev, out);
}

os_result os_wdt_open_path(const char *path, os_wdt *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_WDT_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_WDT,
                                       OS_DOMAIN_WDT, &dev));
  return os_wdt_open_device(dev, out);
}

os_result os_wdt_close(os_wdt wdt, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_wdt_dev *wdev;
  wdt_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  /* Enforce stoppable-armed guard atomically before entering CLOSING so
   * concurrent feed() is never disturbed when close() is rejected.
   */
  OS_TRY(os_typed_reg_begin_close(&g_wdt_reg, wdt.v, OS_DOMAIN_WDT,
                                  wdt_can_close_locked, &sync));
  wdev = wdt_from_sync(sync);
  priv = dev_priv(wdev);

  /* Quiesce active_ops strictly OUTSIDE lifecycle_lock (zero AB-BA deadlock). */
  res = os_typed_session_wait_quiesce_keep_close(&sync->session,
                                                 deadline,
                                                 OS_DOMAIN_WDT);
  if (res.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return res;
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_WDT);
  if (res.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return res;
    }

  /* Re-check armed guard in case a concurrent os_wdt_start() armed a stoppable
   * watchdog just before active_ops drained to 0.
   */
  flags = spin_lock_irqsave(&sync->session.lock);
  res = wdt_can_close_locked(sync);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&sync->session.lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      os_typed_session_cancel_close(&sync->session);
      return res;
    }

  wdev->listener = NULL;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  wdt_power_down_if_idle(wdev);
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  os_typed_session_finish_close(&sync->session);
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

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_fast_op(wdt, &wdev));
  *out = wdev->info;
  release_session_op(wdev);
  return OS_RESULT_OK;
}

os_result os_wdt_get_state(os_wdt wdt, os_wdt_state *out)
{
  os_wdt_dev *wdev = NULL;
  os_typed_session *sess;
  irqstate_t flags;

  if (out == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_fast_op(wdt, &wdev));
  sess = &dev_priv(wdev)->sync.session;

  flags = spin_lock_irqsave(&sess->lock);
  out->last_feed_us = wdev->last_feed_us;
  out->feed_count = wdev->feed_count;
  out->pretimeout_count = wdev->pretimeout_count;
  out->running = wdev->running;
  if (wdev->running)
    {
      out->timeout_us = wdev->actual_timeout_us;
      out->window_min_us = wdev->actual_window_min_us;
      out->pretimeout_us = wdev->actual_pretimeout_us;
    }
  spin_unlock_irqrestore(&sess->lock, flags);

  release_session_op(wdev);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Watchdog Control APIs
 * =========================================================================
 */

static os_result wdt_validate_start_cfg_locked(const os_wdt_dev *wdev,
                                               const os_wdt_config *cfg)
{
  if (wdev->running &&
      (wdev->info.caps & OS_WDT_CAP_RECONFIGURE_RUNNING) == 0u)
    {
      return wdt_err(OS_BUSY, OS_WDT_ERR_ALREADY_RUNNING);
    }

  if (cfg->timeout_us == 0u ||
      cfg->timeout_us < wdev->info.min_timeout_us ||
      cfg->timeout_us > wdev->info.max_timeout_us)
    {
      return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_TIMEOUT_RANGE);
    }

  if (cfg->window_min_us > 0u)
    {
      if ((wdev->info.caps & OS_WDT_CAP_WINDOW) == 0u)
        {
          return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_WINDOW_INVALID);
        }
      if (cfg->window_min_us >= cfg->timeout_us)
        {
          return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_WINDOW_INVALID);
        }
    }

  if (cfg->pretimeout_us > 0u)
    {
      if ((wdev->info.caps & OS_WDT_CAP_PRETIMEOUT_IRQ) == 0u)
        {
          return wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_PRETIMEOUT_UNSUP);
        }
      if (cfg->pretimeout_us >= cfg->timeout_us)
        {
          return wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_PRETIMEOUT_UNSUP);
        }
    }

  return OS_RESULT_OK;
}

os_result os_wdt_start(os_wdt wdt, const os_wdt_config *cfg)
{
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  os_wdt_hw_timing timing;
  irqstate_t flags = 0u;
  uint64_t now_us;
  os_result res;

  if (cfg == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(wdt_enter_ctrl_op(wdt, &wdev, &flags));
  priv = dev_priv(wdev);

  res = wdt_validate_start_cfg_locked(wdev, cfg);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  if (wdev->running)
    {
      wdev->reconfiguring = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  timing.actual_timeout_us = 0u;
  timing.actual_window_min_us = 0u;
  timing.actual_pretimeout_us = 0u;
  res = os_typed_norm_res(wdev->hw->ops->start(wdev->hw, cfg, &timing),
                          OS_DOMAIN_WDT);

  now_us = (res.code == OS_OK) ? (os_typed_now_ns() / UINT64_C(1000)) : 0u;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wdev->reconfiguring = false;
  if (res.code == OS_OK)
    {
      wdev->running = true;
      wdev->actual_timeout_us = timing.actual_timeout_us;
      wdev->actual_window_min_us =
        (cfg->window_min_us > 0u) ? timing.actual_window_min_us : 0u;
      wdev->actual_pretimeout_us =
        (cfg->pretimeout_us > 0u) ? timing.actual_pretimeout_us : 0u;
      wdev->last_feed_us = now_us;
    }

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  release_session_op(wdev);
  return res;
}

os_result os_wdt_feed(os_wdt wdt)
{
  os_wdt_dev *wdev = NULL;
  os_typed_session *sess;
  irqstate_t flags;
  os_result res;

  OS_TRY(acquire_fast_op(wdt, &wdev));
  sess = &dev_priv(wdev)->sync.session;

  flags = spin_lock_irqsave(&sess->lock);
  if (os_typed_session_is_resetting_locked(sess))
    {
      res = wdt_res(OS_NOT_FOUND);
    }
  else if (!wdev->running)
    {
      res = wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_NOT_RUNNING);
    }
  else if (wdev->reconfiguring)
    {
      res = wdt_res(OS_BUSY);
    }
  else
    {
      res = os_typed_norm_res(wdev->hw->ops->feed(wdev->hw), OS_DOMAIN_WDT);
      if (res.code == OS_OK)
        {
          wdev->feed_count++;
          wdev->last_feed_us = os_typed_now_ns() / UINT64_C(1000);
        }
    }
  spin_unlock_irqrestore(&sess->lock, flags);

  release_session_op(wdev);
  return res;
}

os_result os_wdt_stop(os_wdt wdt)
{
  os_wdt_dev *wdev = NULL;
  wdt_sync_state *priv;
  irqstate_t flags = 0u;
  os_result res;

  OS_TRY(wdt_enter_ctrl_op(wdt, &wdev, &flags));
  priv = dev_priv(wdev);

  /* Strict order: check CAP_STOPPABLE before checking running state. */
  if ((wdev->info.caps & OS_WDT_CAP_STOPPABLE) == 0u)
    {
      res = wdt_err(OS_UNSUPPORTED, OS_WDT_ERR_NON_STOPPABLE);
      goto out_unlock;
    }

  if (!wdev->running)
    {
      res = wdt_err(OS_INVALID_ARGUMENT, OS_WDT_ERR_NOT_RUNNING);
      goto out_unlock;
    }

  wdev->reconfiguring = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(wdev->hw->ops->stop(wdev->hw), OS_DOMAIN_WDT);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wdev->reconfiguring = false;
  if (res.code == OS_OK)
    {
      wdev->running = false;
      wdev->actual_timeout_us = 0u;
      wdev->actual_window_min_us = 0u;
      wdev->actual_pretimeout_us = 0u;
    }

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  release_session_op(wdev);
  return res;
}

/* =========================================================================
 * Pre-timeout Listener Registration (Detach -> Drain -> Install, lock-free of
 * lifecycle_lock since no HW operations are performed)
 * =========================================================================
 */

os_result os_wdt_set_pretimeout_listener(os_wdt wdt,
                                         os_wdt_pretimeout_listener *listener)
{
  wdt_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return wdt_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_pretimeout == NULL)
    {
      return wdt_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  return os_typed_reg_set_listener(&g_wdt_reg, wdt.v, listener == NULL,
                                   OS_DOMAIN_WDT, &g_wdt_listener_ops,
                                   &ctx.base);
}
