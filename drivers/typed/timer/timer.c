#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#if defined(CONFIG_OS_TIMER) && \
    ((defined(CONFIG_TIMER) && !defined(CONFIG_TIMER_ARCH)) || \
     defined(CONFIG_ONESHOT) || defined(CONFIG_CAPTURE) || \
     defined(CONFIG_SENSORS_QENCODER))
#  error "CONFIG_OS_TIMER (OS_FAMILY_TIMER) cannot coexist with legacy CONFIG_TIMER/CONFIG_ONESHOT/CONFIG_CAPTURE/CONFIG_SENSORS_QENCODER"
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/timer_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/timer.h>
#include <string.h>

typedef enum timer_wait_kind
{
  TIMER_WAIT_EXPIRE  = 1u,
  TIMER_WAIT_CAPTURE = 2u
} timer_wait_kind;

typedef struct timer_waiter
{
  struct timer_waiter *next;
  struct timer_waiter *wake_next;
  sem_t                sem;
  timer_wait_kind      kind;
  union
  {
    os_timer_event          expire;
    os_timer_capture_sample capture;
  } payload;
  bool                 linked;
  bool                 has_event;
  bool                 aborted;
} timer_waiter;

/* Strict monotone lock hierarchy:
 *   g_timer_reg.lock (only inside os_typed_reg_*, never nested with others)
 *   ctrl_lock (os_typed_pi_lock, thread-only, never acquired with spinlock)
 *     < session.lock (sole core spinlock)
 *       < backend->lock (leaf spinlock; MUST release before hw_notify_*)
 */
typedef struct timer_sync_state
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_pi_lock       ctrl_lock;
  os_typed_listener_slot listener_slot;
  timer_waiter          *waiters_head;
} timer_sync_state;

_Static_assert(sizeof(timer_sync_state) <=
               sizeof(((struct os_timer_dev *)0)->sync_storage),
               "os_timer_dev.sync_storage too small for timer_sync_state");
_Static_assert(_Alignof(timer_sync_state) <= _Alignof(uint64_t),
               "os_timer_dev.sync_storage alignment mismatch");

static os_typed_registry g_timer_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result timer_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_TIMER, 0u, 0u);
}

static inline os_result timer_err(uint16_t code, os_timer_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_TIMER, 0u, (uint32_t)detail);
}

static inline bool timer_in_bad_thread_context(void)
{
  return up_interrupt_context() || os_typed_irqs_disabled();
}

static inline bool timer_is_counter_mode(os_timer_mode mode)
{
  return mode == OS_TIMER_MODE_PERIODIC || mode == OS_TIMER_MODE_ONESHOT;
}

static inline uint32_t timer_valid_event_mask(os_timer_mode default_mode)
{
  switch (default_mode)
    {
      case OS_TIMER_MODE_PERIODIC:
      case OS_TIMER_MODE_ONESHOT:
        return (uint32_t)OS_TIMER_EV_EXPIRE;

      case OS_TIMER_MODE_ENCODER:
        return (uint32_t)OS_TIMER_EV_OVERFLOW;

      case OS_TIMER_MODE_CAPTURE:
        return (uint32_t)OS_TIMER_EV_CAPTURE |
               (uint32_t)OS_TIMER_EV_OVERFLOW |
               (uint32_t)OS_TIMER_EV_OVERCAPTURE;

      default:
        return 0u;
    }
}

static inline timer_sync_state *dev_priv(os_timer_dev *d)
{
  return (timer_sync_state *)(uintptr_t)d->sync_storage;
}

static inline os_timer_dev *timer_from_reg_node(os_typed_reg_node *node)
{
  timer_sync_state *priv = OS_CONTAINER_OF(node, timer_sync_state, reg_node);
  return (os_timer_dev *)(uintptr_t)((uintptr_t)priv -
                                     offsetof(struct os_timer_dev,
                                              sync_storage));
}

static os_timer_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_timer_reg, slot);
  return node != NULL ? timer_from_reg_node(node) : NULL;
}

static os_result resolve_handle_dev(os_timer handle,
                                    uint16_t *out_slot,
                                    uint16_t *out_gen,
                                    os_timer_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d;

  *out_dev = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return timer_res(OS_NOT_FOUND);
    }

  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return timer_res(OS_NOT_FOUND);
    }

  *out_slot = slot;
  *out_gen = gen;
  *out_dev = d;
  return OS_RESULT_OK;
}

static inline bool session_matches_handle_locked(const os_timer_dev *d,
                                                 const timer_sync_state *priv,
                                                 uint16_t slot,
                                                 uint16_t gen)
{
  return priv->session.slot == slot &&
         priv->session.open &&
         !priv->session.closing &&
         !d->resetting &&
         priv->session.generation == gen;
}

static os_result acquire_fast_op(os_timer handle,
                                 bool allow_isr,
                                 uint32_t *out_abort_seq,
                                 os_timer_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  os_result res;

  *out_dev = NULL;
  OS_TRY(resolve_handle_dev(handle, &slot, &gen, &d));

  res = os_typed_session_acquire_op(&dev_priv(d)->session,
                                    handle.v,
                                    OS_DOMAIN_TIMER,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_dev = d;
  return OS_RESULT_OK;
}

static void release_fast_op(os_timer_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->session);
}

static timer_waiter *detach_all_waiters_locked(timer_sync_state *priv)
{
  timer_waiter *wake_head = NULL;
  timer_waiter **wake_tail = &wake_head;

  while (priv->waiters_head != NULL)
    {
      timer_waiter *w = priv->waiters_head;
      priv->waiters_head = w->next;
      w->next = NULL;
      w->linked = false;
      w->aborted = true;
      w->wake_next = NULL;
      *wake_tail = w;
      wake_tail = &w->wake_next;
    }

  return wake_head;
}

static void unlink_waiter_locked(timer_sync_state *priv, timer_waiter *target)
{
  timer_waiter **pp = &priv->waiters_head;

  while (*pp != NULL)
    {
      if (*pp == target)
        {
          *pp = target->next;
          target->next = NULL;
          target->linked = false;
          return;
        }
      pp = &(*pp)->next;
    }
}

static void post_detached_waiters(timer_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      /* MUST save wake_next BEFORE nxsem_post to prevent stack-waiter UAF. */
      timer_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

/* =========================================================================
 * Backend Registration, ISR Event Notifications, and Family Reset
 * =========================================================================
 */

static bool validate_register_args(const os_timer_family_config_t *fcfg,
                                   const os_timer_backend *hw)
{
  const os_timer_backend_ops *ops = hw->ops;
  const os_timer_info *info = &hw->info;

  if (ops->open == NULL || ops->close == NULL || ops->start == NULL ||
      ops->stop == NULL || ops->get_counter == NULL)
    {
      return false;
    }

  if ((info->caps & ~OS_TIMER_CAP_ALL_MASK) != 0u)
    {
      return false;
    }

  if ((info->counter_bits != 16u && info->counter_bits != 32u) ||
      info->timer_clk_hz == 0u ||
      fcfg->input_filter > 15u ||
      info->input_filter > 15u)
    {
      return false;
    }

  if (fcfg->mode != info->default_mode ||
      info->period_mutable != fcfg->period_mutable ||
      info->trgo != fcfg->trgo ||
      info->encoder_scale != fcfg->encoder_scale ||
      info->capture_mode != fcfg->capture_mode ||
      info->capture_edge != fcfg->capture_edge ||
      info->input_filter != fcfg->input_filter ||
      info->input_prescaler != fcfg->input_prescaler)
    {
      return false;
    }

  switch (fcfg->mode)
    {
      case OS_TIMER_MODE_PERIODIC:
      case OS_TIMER_MODE_ONESHOT:
        if (fcfg->mode == OS_TIMER_MODE_PERIODIC &&
            (info->caps & OS_TIMER_CAP_PERIODIC) == 0u)
          {
            return false;
          }
        if (fcfg->mode == OS_TIMER_MODE_ONESHOT &&
            (info->caps & OS_TIMER_CAP_ONESHOT) == 0u)
          {
            return false;
          }
        if (fcfg->initial_period_ns == 0u)
          {
            return false;
          }
        if (fcfg->period_mutable && ops->set_period_ns == NULL)
          {
            return false;
          }
        if (fcfg->trgo != OS_TIMER_TRGO_NONE &&
            fcfg->trgo != OS_TIMER_TRGO_UPDATE &&
            fcfg->trgo != OS_TIMER_TRGO_ENABLE)
          {
            return false;
          }
        if (fcfg->trgo != OS_TIMER_TRGO_NONE &&
            (info->caps & OS_TIMER_CAP_TRGO) == 0u)
          {
            return false;
          }
        return true;

      case OS_TIMER_MODE_ENCODER:
        if ((info->caps & OS_TIMER_CAP_ENCODER) == 0u ||
            ops->encoder_read == NULL ||
            ops->encoder_reset == NULL)
          {
            return false;
          }
        if (fcfg->encoder_scale != OS_TIMER_ENCODER_X1 &&
            fcfg->encoder_scale != OS_TIMER_ENCODER_X2 &&
            fcfg->encoder_scale != OS_TIMER_ENCODER_X4)
          {
            return false;
          }
        return true;

      case OS_TIMER_MODE_CAPTURE:
        if ((info->caps & OS_TIMER_CAP_CAPTURE) == 0u ||
            fcfg->capture_tick_hz == 0u ||
            info->capture_channel < 1u ||
            info->capture_channel > 4u)
          {
            return false;
          }
        if (fcfg->capture_mode != OS_TIMER_CAPTURE_EDGE &&
            fcfg->capture_mode != OS_TIMER_CAPTURE_PULSE_WIDTH &&
            fcfg->capture_mode != OS_TIMER_CAPTURE_PWM_INPUT)
          {
            return false;
          }
        if (fcfg->capture_mode == OS_TIMER_CAPTURE_PWM_INPUT &&
            (info->caps & OS_TIMER_CAP_CAPTURE_PWM_IN) == 0u)
          {
            return false;
          }
        if (fcfg->capture_edge != OS_TIMER_EDGE_RISING &&
            fcfg->capture_edge != OS_TIMER_EDGE_FALLING &&
            fcfg->capture_edge != OS_TIMER_EDGE_BOTH)
          {
            return false;
          }
        if (fcfg->capture_edge == OS_TIMER_EDGE_BOTH &&
            fcfg->capture_mode != OS_TIMER_CAPTURE_EDGE)
          {
            return false;
          }
        if (fcfg->capture_mode == OS_TIMER_CAPTURE_EDGE)
          {
            if (fcfg->input_prescaler != 1u &&
                fcfg->input_prescaler != 2u &&
                fcfg->input_prescaler != 4u &&
                fcfg->input_prescaler != 8u)
              {
                return false;
              }
          }
        else
          {
            if (fcfg->input_prescaler != 0u &&
                fcfg->input_prescaler != 1u)
              {
                return false;
              }
          }
        return true;

      default:
        return false;
    }
}

os_result os_timer_register_device(const os_device_desc *dev,
                                   os_timer_backend *hw)
{
  os_timer_dev *d;
  const os_timer_family_config_t *fcfg;
  timer_sync_state *priv;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_TIMER || hw == NULL || hw->ops == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_timer_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_register_args(fcfg, hw))
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  d = (os_timer_dev *)(uintptr_t)dev->runtime;
  if (hw->owner != NULL && hw->owner != d)
    {
      return timer_res(OS_BUSY);
    }

  priv = dev_priv(d);
  if (d->initialized)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->session.lock);
      bool busy = priv->session.open || priv->session.closing ||
                  d->running || d->registered;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (busy)
        {
          return timer_res(OS_BUSY);
        }
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return timer_res(OS_NO_MEMORY);
        }

      if (os_typed_pi_lock_init(&priv->ctrl_lock).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return timer_res(OS_NO_MEMORY);
        }

      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_pi_lock_destroy(&priv->ctrl_lock);
          os_typed_session_destroy(&priv->session);
          return timer_res(OS_NO_MEMORY);
        }

      priv->waiters_head = NULL;
      d->initialized = true;
      newly_init = true;
    }

  d->dev = dev;
  d->hw = hw;
  d->config = *fcfg;
  d->info = hw->info;
  d->active_mode = fcfg->mode;
  d->desired_period_ns = timer_is_counter_mode(fcfg->mode)
                           ? fcfg->initial_period_ns
                           : 0u;
  d->actual_period_ns = 0u;
  hw->owner = d;

  if (!d->registered)
    {
      irqstate_t flags;
      os_result rres = os_typed_reg_add(&g_timer_reg, &priv->reg_node);

      if (rres.code != OS_OK)
        {
          hw->owner = NULL;
          if (newly_init)
            {
              os_typed_listener_slot_destroy(&priv->listener_slot);
              os_typed_pi_lock_destroy(&priv->ctrl_lock);
              os_typed_session_destroy(&priv->session);
              d->initialized = false;
            }
          return os_typed_norm_res(rres, OS_DOMAIN_TIMER);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      d->registered = true;
    }

  return OS_RESULT_OK;
}

static void timer_invoke_listener_after_unlock(
  os_timer_dev *d,
  timer_sync_state *priv,
  timer_waiter *wake_head,
  os_timer_listener *cb,
  void (*fn)(os_timer_listener *self, const os_timer_event *event),
  const os_timer_event *ev,
  uint32_t rollback_wake_s)
{
  if (rollback_wake_s != 0u)
    {
      os_typed_session_notify_quiesce(&priv->session, rollback_wake_s);
    }

  post_detached_waiters(wake_head);

  if (cb != NULL && fn != NULL)
    {
      irqstate_t flags;
      uint32_t wake_l;
      uint32_t wake_s;

      fn(cb, ev);

      flags = spin_lock_irqsave(&priv->session.lock);
      wake_l = os_typed_listener_slot_leave_locked(&priv->listener_slot);
      wake_s = os_typed_session_leave_op_locked(&priv->session);
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_typed_listener_slot_notify_quiesce(&priv->listener_slot, wake_l);
      os_typed_session_notify_quiesce(&priv->session, wake_s);
    }

  (void)d;
}

static void timer_try_arm_listener_locked(
  os_timer_dev *d,
  timer_sync_state *priv,
  uint32_t ev_mask,
  os_timer_listener **out_cb,
  void (**out_fn)(os_timer_listener *self, const os_timer_event *event),
  uint32_t *out_rollback_wake_s)
{
  *out_cb = NULL;
  *out_fn = NULL;
  *out_rollback_wake_s = 0u;

  if (d->listener == NULL ||
      d->listener->on_event == NULL ||
      (d->listener_mask & ev_mask) == 0u ||
      !priv->session.open ||
      priv->session.closing)
    {
      return;
    }

  if (!os_typed_session_try_enter_op_locked(&priv->session))
    {
      return;
    }

  if (!os_typed_listener_slot_enter_locked(&priv->listener_slot))
    {
      *out_rollback_wake_s = os_typed_session_leave_op_locked(&priv->session);
      return;
    }

  *out_cb = d->listener;
  *out_fn = d->listener->on_event;
}

void os_timer_hw_notify_expire(os_timer_backend *hw, bool oneshot_stopped)
{
  os_timer_dev *d;
  timer_sync_state *priv;
  timer_waiter **pp;
  timer_waiter *wake_head = NULL;
  timer_waiter **wake_tail = &wake_head;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  uint32_t rollback_wake_s = 0u;
  bool consumed_by_waiter = false;
  irqstate_t flags;

  if (hw == NULL || hw->owner == NULL)
    {
      return;
    }

  d = hw->owner;
  if (!d->initialized)
    {
      return;
    }

  priv = dev_priv(d);
  memset(&ev, 0, sizeof(ev));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!d->initialized || d->resetting || !d->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (oneshot_stopped)
    {
      d->running = false;
    }

  d->event_count++;
  d->event_seq++;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = d->event_count;
  ev.events = (uint32_t)OS_TIMER_EV_EXPIRE;
  ev.seq = d->event_seq;

  pp = &priv->waiters_head;
  while (*pp != NULL)
    {
      timer_waiter *w = *pp;
      if (w->kind == TIMER_WAIT_EXPIRE)
        {
          *pp = w->next;
          w->next = NULL;
          w->linked = false;
          w->payload.expire = ev;
          w->has_event = true;
          w->wake_next = NULL;
          *wake_tail = w;
          wake_tail = &w->wake_next;
          consumed_by_waiter = true;
        }
      else
        {
          pp = &w->next;
        }
    }

  if (!consumed_by_waiter)
    {
      d->last_expire = ev;
      d->pending_expire_count =
        os_typed_sat_add_u32(d->pending_expire_count, 1u);
    }

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn, &rollback_wake_s);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  timer_invoke_listener_after_unlock(d, priv, wake_head, cb, fn, &ev,
                                     rollback_wake_s);
}

void os_timer_hw_notify_overflow(os_timer_backend *hw, uint64_t raw_cnt)
{
  os_timer_dev *d;
  timer_sync_state *priv;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  uint32_t rollback_wake_s = 0u;
  irqstate_t flags;

  if (hw == NULL || hw->owner == NULL)
    {
      return;
    }

  d = hw->owner;
  if (!d->initialized)
    {
      return;
    }

  priv = dev_priv(d);
  memset(&ev, 0, sizeof(ev));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!d->initialized || d->resetting || !d->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  d->overflow_count = os_typed_sat_add_u32(d->overflow_count, 1u);
  if (d->info.default_mode == OS_TIMER_MODE_ENCODER)
    {
      d->event_count++;
    }
  d->event_seq++;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = raw_cnt;
  ev.events = (uint32_t)OS_TIMER_EV_OVERFLOW;
  ev.seq = d->event_seq;

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn, &rollback_wake_s);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  timer_invoke_listener_after_unlock(d, priv, NULL, cb, fn, &ev,
                                     rollback_wake_s);
}

void os_timer_hw_notify_capture(os_timer_backend *hw,
                                const os_timer_capture_sample *sample,
                                bool overcaptured)
{
  os_timer_dev *d;
  timer_sync_state *priv;
  timer_waiter **pp;
  timer_waiter *wake_head = NULL;
  timer_waiter **wake_tail = &wake_head;
  os_timer_event ev;
  os_timer_listener *cb = NULL;
  void (*fn)(os_timer_listener *self, const os_timer_event *event) = NULL;
  uint32_t rollback_wake_s = 0u;
  bool consumed_by_waiter = false;
  irqstate_t flags;

  if (hw == NULL || hw->owner == NULL || sample == NULL)
    {
      return;
    }

  d = hw->owner;
  if (!d->initialized)
    {
      return;
    }

  priv = dev_priv(d);
  memset(&ev, 0, sizeof(ev));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!d->initialized || d->resetting || !d->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  d->event_count++;
  d->event_seq++;
  d->capture_seq++;
  if (d->capture_seq == 0u)
    {
      d->capture_seq = 1u;
    }

  if (overcaptured)
    {
      d->overcapture_count = os_typed_sat_add_u32(d->overcapture_count, 1u);
    }

  d->last_capture = *sample;
  d->last_capture.seq = d->capture_seq;
  d->last_capture.overflow_count = d->overflow_count;
  d->last_capture.overcapture_count = d->overcapture_count;

  ev.monotonic_ns = os_typed_now_ns();
  ev.value = (d->last_capture.period_ns != 0u)
               ? d->last_capture.period_ns
               : d->last_capture.timestamp_ns;
  ev.events = (uint32_t)OS_TIMER_EV_CAPTURE |
              (overcaptured ? (uint32_t)OS_TIMER_EV_OVERCAPTURE : 0u);
  ev.seq = d->event_seq;

  pp = &priv->waiters_head;
  while (*pp != NULL)
    {
      timer_waiter *w = *pp;
      if (w->kind == TIMER_WAIT_CAPTURE)
        {
          *pp = w->next;
          w->next = NULL;
          w->linked = false;
          w->payload.capture = d->last_capture;
          w->has_event = true;
          w->wake_next = NULL;
          *wake_tail = w;
          wake_tail = &w->wake_next;
          consumed_by_waiter = true;
        }
      else
        {
          pp = &w->next;
        }
    }

  if (consumed_by_waiter)
    {
      d->consumed_capture_seq = d->capture_seq;
    }

  timer_try_arm_listener_locked(d, priv, ev.events, &cb, &fn, &rollback_wake_s);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  timer_invoke_listener_after_unlock(d, priv, wake_head, cb, fn, &ev,
                                     rollback_wake_s);
}

void os_timer_family_reset(void)
{
  /* Step 1: Detach all registered devices to block all future handle lookups */
  os_typed_reg_node *cur = os_typed_reg_reset(&g_timer_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_timer_dev *d = timer_from_reg_node(cur);
      timer_sync_state *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          irqstate_t flags;
          timer_waiter *wake_head;
          bool was_open;
          bool was_running;
          bool ctrl_locked;

          /* Step 2: Mark resetting/closing, detach listener & waiters */
          flags = spin_lock_irqsave(&priv->session.lock);
          d->resetting = true;
          priv->session.closing = true;
          priv->session.abort_seq++;
          d->listener = NULL;
          d->listener_mask = 0u;
          wake_head = detach_all_waiters_locked(priv);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          /* Step 3: Wake all blocked waiters outside spinlock */
          post_detached_waiters(wake_head);

          /* Step 4: Quiesce all active_ops (waiters & ISR callbacks) and drain listener slot */
          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_TIMER);
          flags = spin_lock_irqsave(&priv->session.lock);
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          /* Step 5: Serialize against ctrl_lock, then stop and close backend hardware */
          ctrl_locked =
            os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_TIMER).code == OS_OK;

          flags = spin_lock_irqsave(&priv->session.lock);
          was_open = priv->session.open;
          was_running = d->running;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (d->hw != NULL && d->hw->ops != NULL)
            {
              if (was_running && d->hw->ops->stop != NULL)
                {
                  (void)d->hw->ops->stop(d->hw);
                }
              if (was_open && d->hw->ops->close != NULL)
                {
                  (void)d->hw->ops->close(d->hw);
                }
            }

          if (ctrl_locked)
            {
              os_typed_pi_lock_release(&priv->ctrl_lock);
            }

          /* Step 6: Destroy sync primitives in reverse init order */
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_pi_lock_destroy(&priv->ctrl_lock);
          os_typed_session_destroy(&priv->session);

          /* Step 7: Unbind backend owner and zero device state */
          if (d->hw != NULL)
            {
              d->hw->owner = NULL;
            }

          memset(d, 0, sizeof(*d));
        }

      cur = next;
    }
}

/* =========================================================================
 * Public Lifecycle APIs
 * =========================================================================
 */

os_result os_timer_open_device(const struct os_device_desc *dev, os_timer *out)
{
  os_timer_dev *d;
  timer_sync_state *priv;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_TIMER_INVALID;
    }

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_TIMER)
    {
      return timer_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return timer_res(OS_UNAVAILABLE);
    }

  d = (os_timer_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered ||
      d->hw == NULL || d->hw->ops == NULL)
    {
      return timer_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_TIMER));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (d->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_UNAVAILABLE);
    }

  if (priv->session.open || priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = d->hw->ops->open(d->hw);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  res = os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_TIMER);
  if (res.code != OS_OK)
    {
      (void)d->hw->ops->close(d->hw);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  d->listener = NULL;
  d->listener_mask = 0u;
  d->running = false;
  d->active_mode = d->config.mode;
  d->desired_period_ns = timer_is_counter_mode(d->config.mode)
                           ? d->config.initial_period_ns
                           : 0u;
  d->actual_period_ns = 0u;
  d->pending_expire_count = 0u;
  d->capture_seq = 0u;
  d->consumed_capture_seq = 0u;
  memset(&d->last_expire, 0, sizeof(d->last_expire));
  memset(&d->last_capture, 0, sizeof(d->last_capture));
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_timer_open(const os_timer_alias *alias, os_timer *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_TIMER_INVALID;
    }

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_TIMER, &dev);
  if (res.code != OS_OK)
    {
      return timer_res(res.code);
    }

  return os_timer_open_device(dev, out);
}

os_result os_timer_open_path(const char *path, os_timer *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_TIMER_INVALID;
    }

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_TIMER, &dev);
  if (res.code != OS_OK)
    {
      return timer_res(res.code);
    }

  return os_timer_open_device(dev, out);
}

os_result os_timer_close(os_timer timer, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  os_timer_listener *saved_listener;
  uint32_t saved_mask;
  timer_waiter *wake_head;
  bool was_running;
  irqstate_t flags;
  os_result first_err = OS_RESULT_OK;
  os_result res;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  /* Step 1: Acquire ctrl_lock with caller deadline */
  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock, deadline, OS_DOMAIN_TIMER));

  /* Step 2: Validate handle, enter closing, detach listener & waiters */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  priv->session.closing = true;
  priv->session.abort_seq++;
  saved_listener = d->listener;
  saved_mask = d->listener_mask;
  d->listener = NULL;
  d->listener_mask = 0u;
  wake_head = detach_all_waiters_locked(priv);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Step 3: Wake detached waiters & drain stale quiesce tokens */
  post_detached_waiters(wake_head);
  os_typed_sem_drain(&priv->session.quiesce_sem);

  /* Step 4: Quiesce all active_ops (incl. in-flight ISR callbacks via double-count) */
  res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_TIMER);
  if (res.code != OS_OK)
    {
      /* wait_quiesce already restored closing = false; restore listener under ctrl_lock */
      flags = spin_lock_irqsave(&priv->session.lock);
      if (!d->resetting && priv->session.open)
        {
          d->listener = saved_listener;
          d->listener_mask = saved_mask;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return res;
    }

  /* Step 5: Stop hardware if running, close backend, reset transient state */
  flags = spin_lock_irqsave(&priv->session.lock);
  was_running = d->running;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (was_running)
    {
      res = os_typed_norm_res(d->hw->ops->stop(d->hw), OS_DOMAIN_TIMER);
      if (res.code != OS_OK)
        {
          first_err = res;
          flags = spin_lock_irqsave(&priv->session.lock);
          d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
      flags = spin_lock_irqsave(&priv->session.lock);
      d->running = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  res = os_typed_norm_res(d->hw->ops->close(d->hw), OS_DOMAIN_TIMER);
  if (res.code != OS_OK)
    {
      if (first_err.code == OS_OK)
        {
          first_err = res;
        }
      flags = spin_lock_irqsave(&priv->session.lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  d->running = false;
  d->active_mode = d->config.mode;
  d->desired_period_ns = timer_is_counter_mode(d->config.mode)
                           ? d->config.initial_period_ns
                           : 0u;
  d->actual_period_ns = 0u;
  d->pending_expire_count = 0u;
  d->capture_seq = 0u;
  d->consumed_capture_seq = 0u;
  memset(&d->last_expire, 0, sizeof(d->last_expire));
  memset(&d->last_capture, 0, sizeof(d->last_capture));
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  return first_err;
}

os_result os_timer_abort(os_timer timer)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  timer_waiter *wake_head;
  irqstate_t flags;

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return timer_res(OS_NOT_FOUND);
    }

  priv->session.abort_seq++;
  wake_head = detach_all_waiters_locked(priv);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_detached_waiters(wake_head);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Static Info, Dynamic State & Intrusive ISR Listener
 * =========================================================================
 */

os_result os_timer_get_info(os_timer timer, os_timer_info *out)
{
  os_timer_dev *d = NULL;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(timer, true, NULL, &d));
  *out = d->info;
  release_fast_op(d);
  return OS_RESULT_OK;
}

os_result os_timer_get_state(os_timer timer, os_timer_state *out)
{
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  os_timer_state snap;
  irqstate_t flags;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(timer, true, NULL, &d));
  priv = dev_priv(d);
  memset(&snap, 0, sizeof(snap));

  flags = spin_lock_irqsave(&priv->session.lock);
  snap.desired_period_ns = d->desired_period_ns;
  snap.actual_period_ns = d->actual_period_ns;
  snap.event_count = d->event_count;
  snap.overflow_count = d->overflow_count;
  snap.overcapture_count = d->overcapture_count;
  snap.error_count = d->error_count;
  snap.event_seq = d->event_seq;
  snap.active_mode = d->active_mode;
  snap.cancel_count = d->cancel_count;
  snap.timeout_count = d->timeout_count;
  snap.running = d->running;
  snap.listener_bound = (d->listener != NULL);
  snap.reserved[0] = 0u;
  snap.reserved[1] = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  *out = snap;
  release_fast_op(d);
  return OS_RESULT_OK;
}

os_result os_timer_set_listener(os_timer timer,
                                os_timer_listener *listener,
                                uint32_t event_mask)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  irqstate_t flags = 0u;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL)
    {
      if (listener->on_event == NULL ||
          event_mask == 0u ||
          (event_mask & ~OS_TIMER_EV_ALL) != 0u)
        {
          return timer_res(OS_INVALID_ARGUMENT);
        }
    }

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_TIMER));

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &d->resetting,
                                           &flags))
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      os_typed_listener_slot_end_update(&priv->listener_slot,
                                        &priv->session.lock,
                                        flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  if (listener != NULL &&
      (event_mask & ~timer_valid_event_mask(d->info.default_mode)) != 0u)
    {
      os_typed_listener_slot_end_update(&priv->listener_slot,
                                        &priv->session.lock,
                                        flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  /* Detach -> Drain -> Install */
  d->listener = NULL;
  d->listener_mask = 0u;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      os_typed_listener_slot_end_update(&priv->listener_slot,
                                        &priv->session.lock,
                                        flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  d->listener = listener;
  d->listener_mask = (listener != NULL) ? event_mask : 0u;

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Common Start / Stop / Live Counter
 * =========================================================================
 */

static os_result timer_start_common(os_timer timer,
                                    bool explicit_counter_call,
                                    os_timer_mode explicit_mode,
                                    uint64_t explicit_period_ns)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  os_timer_mode target_mode;
  uint64_t req_period_ns;
  os_timer_mode prev_mode;
  uint64_t prev_desired;
  uint64_t prev_actual;
  uint64_t actual_ns = 0u;
  irqstate_t flags;
  os_result res;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_TIMER));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  if (explicit_counter_call)
    {
      if (!timer_is_counter_mode(d->info.default_mode))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
        }

      if (explicit_mode == OS_TIMER_MODE_PERIODIC &&
          (d->info.caps & OS_TIMER_CAP_PERIODIC) == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
        }

      if (explicit_mode == OS_TIMER_MODE_ONESHOT &&
          (d->info.caps & OS_TIMER_CAP_ONESHOT) == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
        }

      if (!d->info.period_mutable)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          return timer_err(OS_PERMISSION_DENIED, OS_TIMER_ERR_IMMUTABLE);
        }

      if (explicit_period_ns == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_pi_lock_release(&priv->ctrl_lock);
          return timer_err(OS_INVALID_ARGUMENT, OS_TIMER_ERR_PERIOD_RANGE);
        }

      target_mode = explicit_mode;
      req_period_ns = explicit_period_ns;
    }
  else
    {
      target_mode = timer_is_counter_mode(d->info.default_mode)
                      ? d->active_mode
                      : d->info.default_mode;
      req_period_ns = timer_is_counter_mode(d->info.default_mode)
                        ? d->desired_period_ns
                        : 0u;
    }

  if (d->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_BUSY);
    }

  /* Save rollback snapshot and pre-arm running state BEFORE hw->ops->start()
   * so ultra-short One-Shot expiry ISRs observe running == true.
   */
  prev_mode = d->active_mode;
  prev_desired = d->desired_period_ns;
  prev_actual = d->actual_period_ns;

  if (++d->run_gen == 0u)
    {
      d->run_gen = 1u;
    }
  d->running = true;
  d->active_mode = target_mode;
  d->desired_period_ns = req_period_ns;
  d->actual_period_ns = 0u;
  d->pending_expire_count = 0u;
  memset(&d->last_expire, 0, sizeof(d->last_expire));
  memset(&d->last_capture, 0, sizeof(d->last_capture));
  d->capture_seq = 0u;
  d->consumed_capture_seq = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = d->hw->ops->start(d->hw, target_mode, req_period_ns, &actual_ns);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (res.code != OS_OK)
    {
      d->running = false;
      d->active_mode = prev_mode;
      d->desired_period_ns = prev_desired;
      d->actual_period_ns = prev_actual;
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  /* Do NOT unconditionally set d->running = true: a fast One-Shot may have
   * already fired and legitimately cleared d->running = false in ISR.
   */
  d->actual_period_ns = actual_ns;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  return OS_RESULT_OK;
}

os_result os_timer_start(os_timer timer)
{
  return timer_start_common(timer, false, OS_TIMER_MODE_PERIODIC, 0u);
}

os_result os_timer_start_periodic(os_timer timer, uint64_t period_ns)
{
  return timer_start_common(timer, true, OS_TIMER_MODE_PERIODIC, period_ns);
}

os_result os_timer_start_oneshot(os_timer timer, uint64_t delay_ns)
{
  return timer_start_common(timer, true, OS_TIMER_MODE_ONESHOT, delay_ns);
}

os_result os_timer_stop(os_timer timer)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  timer_waiter *wake_head;
  irqstate_t flags;
  os_result res;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_TIMER));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  /* Idempotent stop: if already stopped (including auto-stopped One-Shot),
   * return OS_OK without touching hardware or incrementing error_count.
   */
  if (!d->running)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = d->hw->ops->stop(d->hw);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (res.code != OS_OK)
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  d->running = false;
  priv->session.abort_seq++;
  wake_head = detach_all_waiters_locked(priv);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_detached_waiters(wake_head);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  return OS_RESULT_OK;
}

os_result os_timer_get_counter(os_timer timer,
                               uint64_t *out_ticks,
                               uint64_t *out_ns)
{
  os_timer_dev *d = NULL;
  uint64_t ticks = 0u;
  uint64_t ns = 0u;
  os_result res;

  if (out_ticks != NULL)
    {
      *out_ticks = 0u;
    }

  if (out_ns != NULL)
    {
      *out_ns = 0u;
    }

  if (out_ticks == NULL && out_ns == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(timer, true, NULL, &d));
  res = d->hw->ops->get_counter(d->hw, &ticks, &ns);
  if (res.code != OS_OK)
    {
      timer_sync_state *priv = dev_priv(d);
      irqstate_t flags = spin_lock_irqsave(&priv->session.lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(d);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  if (out_ticks != NULL)
    {
      *out_ticks = ticks;
    }

  if (out_ns != NULL)
    {
      *out_ns = ns;
    }

  release_fast_op(d);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Mode 1: Counter Period Reconfiguration & Blocking Wait
 * =========================================================================
 */

os_result os_timer_set_period_ns(os_timer timer, uint64_t period_ns)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  uint64_t actual_ns = 0u;
  irqstate_t flags;
  os_result res;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_TIMER));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  if (!timer_is_counter_mode(d->info.default_mode))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  if (!d->info.period_mutable || d->hw->ops->set_period_ns == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_err(OS_PERMISSION_DENIED, OS_TIMER_ERR_IMMUTABLE);
    }

  if (period_ns == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_err(OS_INVALID_ARGUMENT, OS_TIMER_ERR_PERIOD_RANGE);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = d->hw->ops->set_period_ns(d->hw, period_ns, &actual_ns);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (res.code != OS_OK)
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  d->desired_period_ns = period_ns;
  d->actual_period_ns = actual_ns;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  return OS_RESULT_OK;
}

static bool timer_try_consume_pending_locked(os_timer_dev *d,
                                             timer_wait_kind kind,
                                             os_timer_event *out_expire,
                                             os_timer_capture_sample *out_cap)
{
  if (kind == TIMER_WAIT_EXPIRE)
    {
      if (d->pending_expire_count > 0u)
        {
          d->pending_expire_count--;
          *out_expire = d->last_expire;
          return true;
        }
      return false;
    }

  if (d->last_capture.seq != 0u &&
      d->last_capture.seq != d->consumed_capture_seq)
    {
      d->consumed_capture_seq = d->last_capture.seq;
      *out_cap = d->last_capture;
      return true;
    }

  return false;
}

static os_result timer_wait_common(os_timer timer,
                                   timer_wait_kind kind,
                                   os_timer_event *out_expire,
                                   os_timer_capture_sample *out_cap,
                                   os_deadline deadline)
{
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  uint32_t start_abort_seq = 0u;
  timer_waiter w;
  irqstate_t flags;
  os_result wait_res;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_fast_op(timer, false, &start_abort_seq, &d));
  priv = dev_priv(d);

  if (kind == TIMER_WAIT_EXPIRE)
    {
      if (!timer_is_counter_mode(d->info.default_mode))
        {
          release_fast_op(d);
          return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
        }
    }
  else
    {
      if (d->info.default_mode != OS_TIMER_MODE_CAPTURE)
        {
          release_fast_op(d);
          return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
        }
    }

  /* Stage 1: Fast check under session.lock (zero sem_t overhead) */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (d->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(d);
      return timer_res(OS_CANCELLED);
    }

  if (timer_try_consume_pending_locked(d, kind, out_expire, out_cap))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(d);
      return OS_RESULT_OK;
    }

  if (deadline.monotonic_ns == 0u)
    {
      d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(d);
      return timer_res(OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Stage 2: Init stack-local waiter outside spinlock, then re-verify */
  memset(&w, 0, sizeof(w));
  w.kind = kind;
  if (nxsem_init(&w.sem, 0, 0) != 0)
    {
      release_fast_op(d);
      return timer_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (d->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)nxsem_destroy(&w.sem);
      release_fast_op(d);
      return timer_res(OS_CANCELLED);
    }

  if (timer_try_consume_pending_locked(d, kind, out_expire, out_cap))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)nxsem_destroy(&w.sem);
      release_fast_op(d);
      return OS_RESULT_OK;
    }

  w.next = priv->waiters_head;
  priv->waiters_head = &w;
  w.linked = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  wait_res = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_TIMER);

  /* Stage 3: Reconcile completion vs timeout/abort with zero stack UAF */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (w.linked)
    {
      bool cancelled;

      unlink_waiter_locked(priv, &w);
      cancelled = d->resetting ||
                  os_typed_session_is_aborted_locked(&priv->session,
                                                     start_abort_seq);
      if (cancelled)
        {
          d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
        }
      else
        {
          d->timeout_count = os_typed_sat_add_u32(d->timeout_count, 1u);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      (void)nxsem_destroy(&w.sem);
      release_fast_op(d);
      return timer_res(cancelled ? OS_CANCELLED : OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Waker already detached w and is guaranteed to call nxsem_post(&w.sem).
   * Drain the in-flight post if our timed wait returned non-OK before
   * destroying w.sem on our stack frame.
   */
  if (wait_res.code != OS_OK)
    {
      (void)nxsem_wait_uninterruptible(&w.sem);
    }

  (void)nxsem_destroy(&w.sem);

  if (w.has_event)
    {
      if (kind == TIMER_WAIT_EXPIRE)
        {
          *out_expire = w.payload.expire;
        }
      else
        {
          *out_cap = w.payload.capture;
        }
      release_fast_op(d);
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  d->cancel_count = os_typed_sat_add_u32(d->cancel_count, 1u);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_fast_op(d);
  return timer_res(OS_CANCELLED);
}

os_result os_timer_wait(os_timer timer,
                        os_timer_event *out_event,
                        os_deadline deadline)
{
  if (out_event != NULL)
    {
      memset(out_event, 0, sizeof(*out_event));
    }

  if (out_event == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  return timer_wait_common(timer, TIMER_WAIT_EXPIRE, out_event, NULL, deadline);
}

/* =========================================================================
 * Mode 2: Quadrature Encoder APIs
 * =========================================================================
 */

os_result os_timer_encoder_read(os_timer timer, os_timer_encoder_sample *out)
{
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(timer, true, NULL, &d));
  if (d->info.default_mode != OS_TIMER_MODE_ENCODER ||
      d->hw->ops->encoder_read == NULL)
    {
      release_fast_op(d);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  priv = dev_priv(d);
  res = d->hw->ops->encoder_read(d->hw, out);
  if (res.code != OS_OK)
    {
      memset(out, 0, sizeof(*out));
      flags = spin_lock_irqsave(&priv->session.lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(d);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  out->overflow_irqs = d->overflow_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_fast_op(d);
  return OS_RESULT_OK;
}

os_result os_timer_encoder_reset(os_timer timer, int64_t initial_position)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (timer_in_bad_thread_context())
    {
      return timer_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(resolve_handle_dev(timer, &slot, &gen, &d));
  priv = dev_priv(d);

  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_TIMER));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!session_matches_handle_locked(d, priv, slot, gen))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_res(OS_NOT_FOUND);
    }

  if (d->info.default_mode != OS_TIMER_MODE_ENCODER ||
      d->hw->ops->encoder_reset == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = d->hw->ops->encoder_reset(d->hw, initial_position);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return os_typed_norm_res(res, OS_DOMAIN_TIMER);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Mode 3: Input Capture APIs
 * =========================================================================
 */

os_result os_timer_capture_read(os_timer timer, os_timer_capture_sample *out)
{
  os_timer_dev *d = NULL;
  timer_sync_state *priv;
  irqstate_t flags;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_fast_op(timer, true, NULL, &d));
  if (d->info.default_mode != OS_TIMER_MODE_CAPTURE)
    {
      release_fast_op(d);
      return timer_err(OS_UNSUPPORTED, OS_TIMER_ERR_MODE_MISMATCH);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (d->last_capture.seq == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_fast_op(d);
      return timer_err(OS_UNAVAILABLE, OS_TIMER_ERR_NO_CAPTURE);
    }

  *out = d->last_capture;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_fast_op(d);
  return OS_RESULT_OK;
}

os_result os_timer_capture_wait(os_timer timer,
                                os_timer_capture_sample *out,
                                os_deadline deadline)
{
  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL)
    {
      return timer_res(OS_INVALID_ARGUMENT);
    }

  return timer_wait_common(timer, TIMER_WAIT_CAPTURE, NULL, out, deadline);
}
