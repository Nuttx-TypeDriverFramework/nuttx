#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>

#define TYPED_LISTENER_RETRY UINT16_C(0xFFFF)
#define WN_LINKED_BIT        UINT32_C(0x80000000)
#define WN_RUNNING_MASK      UINT32_C(0x7FFFFFFF)

/* =========================================================================
 * Self-Contained UAF-Proof Listener Slot
 * =========================================================================
 */

static bool listener_is_updating_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_typed_listener_slot *slot =
    OS_CONTAINER_OF(q, os_typed_listener_slot, update_waiters);
  (void)arg;
  return slot->updating;
}

static inline os_result session_teardown_res_locked(const os_typed_session *s,
                                                    uint8_t domain)
{
  return os_typed_res(os_typed_session_is_resetting_locked(s)
                        ? OS_UNAVAILABLE
                        : OS_CANCELLED,
                      domain, 0u, 0u);
}

static os_result reg_classify_teardown_res(os_typed_registry *reg,
                                           uint32_t handle_u32,
                                           uint8_t domain,
                                           os_result fallback)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_dev_sync *sync = NULL;
  irqstate_t rflags = 0u;
  irqstate_t sflags = 0u;
  os_result res = fallback;

  if (!os_typed_reg_lookup_and_lock(reg, handle_u32, &slot, &gen, &sync,
                                    &rflags, &sflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (sync->session.slot != slot || sync->session.generation != gen ||
      sync->session._state == OS_TYPED_SESS_CLOSED ||
      sync->session._state == OS_TYPED_SESS_OPENING)
    {
      res = os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }
  else if (os_typed_session_is_resetting_locked(&sync->session))
    {
      res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }
  else if (sync->session._state == OS_TYPED_SESS_CLOSING)
    {
      res = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  return res;
}

os_result os_typed_listener_slot_init(os_typed_listener_slot *slot)
{
  if (slot == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  os_typed_drain_init(&slot->callbacks);
  os_typed_drain_init(&slot->drain_pins);
  os_typed_wq_init(&slot->update_waiters);
  slot->updating = false;
  return OS_RESULT_OK;
}

void os_typed_listener_slot_destroy(os_typed_listener_slot *slot)
{
  if (slot == NULL)
    {
      return;
    }

  DEBUGASSERT(!os_typed_listener_slot_is_busy_locked(slot));
  (void)os_typed_listener_slot_init(slot);
}

static bool listener_slot_enter_locked(os_typed_listener_slot *slot)
{
  return slot != NULL && os_typed_drain_try_enter_locked(&slot->callbacks);
}

static os_typed_waiter *listener_slot_leave_locked(
  os_typed_listener_slot *slot)
{
  return slot != NULL ? os_typed_drain_leave_locked(&slot->callbacks) : NULL;
}

os_result os_typed_listener_slot_wait_quiesce_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io,
  os_deadline deadline,
  uint8_t domain)
{
  if (slot == NULL || lock == NULL || flags_io == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  return os_typed_drain_wait_deadline_locked(&slot->callbacks, lock, flags_io,
                                             deadline, domain);
}

static os_result listener_slot_lock_update(os_typed_listener_slot *slot,
                                           spinlock_t *lock,
                                           uint8_t domain,
                                           irqstate_t *out_flags)
{
  irqstate_t flags;

  if (slot == NULL || lock == NULL || out_flags == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(lock);
  if (!os_typed_drain_try_enter_locked(&slot->drain_pins))
    {
      spin_unlock_irqrestore(lock, flags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (!os_typed_wq_wait_force_oom_locked(&slot->update_waiters, lock, &flags,
                                         0u, listener_is_updating_locked, 0u))
    {
      os_typed_waiter *pin_ready =
        os_typed_drain_leave_locked(&slot->drain_pins);
      spin_unlock_irqrestore(lock, flags);
      os_typed_wq_post(pin_ready);
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  slot->updating = true;
  *out_flags = flags;
  return OS_RESULT_OK;
}

void os_typed_listener_slot_drain_locked(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         irqstate_t *io_flags)
{
  if (slot == NULL || lock == NULL || io_flags == NULL ||
      up_interrupt_context())
    {
      return;
    }

  os_typed_drain_wait_locked(&slot->callbacks, lock, io_flags);
}

static bool listener_slot_pin_drain_locked(os_typed_listener_slot *slot)
{
  return slot != NULL && os_typed_drain_try_enter_locked(&slot->drain_pins);
}

static os_typed_waiter *listener_slot_unpin_drain_locked(
  os_typed_listener_slot *slot)
{
  return slot != NULL ? os_typed_drain_leave_locked(&slot->drain_pins) : NULL;
}

static void listener_slot_release_outer_pin(os_typed_listener_slot *slot,
                                            spinlock_t *lock)
{
  irqstate_t flags = spin_lock_irqsave(lock);
  os_typed_waiter *ready = listener_slot_unpin_drain_locked(slot);
  spin_unlock_irqrestore(lock, flags);
  os_typed_wq_post(ready);
}

static void listener_slot_wait_destroy_ready_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io)
{
  if (slot == NULL || lock == NULL || flags_io == NULL ||
      up_interrupt_context())
    {
      return;
    }

  for (;;)
    {
      if (slot->callbacks.count > 0u)
        {
          os_typed_drain_wait_locked(&slot->callbacks, lock, flags_io);
          continue;
        }

      if (slot->updating)
        {
          os_typed_wq_wait_force_locked(&slot->update_waiters, lock, flags_io,
                                        0u, listener_is_updating_locked, 0u);
          continue;
        }

      if (!os_typed_wq_empty_locked(&slot->update_waiters))
        {
          os_typed_waiter *ready =
            os_typed_wq_harvest_all_locked(&slot->update_waiters,
                                           OS_TYPED_WAIT_WOKEN);
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_wq_post(ready);
          *flags_io = spin_lock_irqsave(lock);
          continue;
        }

      if (slot->drain_pins.count > 0u)
        {
          os_typed_drain_wait_locked(&slot->drain_pins, lock, flags_io);
          continue;
        }

      return;
    }
}

static void listener_slot_end_update(os_typed_listener_slot *slot,
                                     spinlock_t *lock,
                                     irqstate_t flags)
{
  os_typed_waiter *upd_ready;
  os_typed_waiter *pin_ready;

  if (lock == NULL)
    {
      return;
    }

  if (slot == NULL)
    {
      spin_unlock_irqrestore(lock, flags);
      return;
    }

  slot->updating = false;
  upd_ready = os_typed_wq_harvest_all_locked(&slot->update_waiters,
                                             OS_TYPED_WAIT_WOKEN);
  pin_ready = os_typed_drain_leave_locked(&slot->drain_pins);
  spin_unlock_irqrestore(lock, flags);

  os_typed_wq_post(upd_ready);
  os_typed_wq_post(pin_ready);
}

bool os_typed_session_try_enter_listener_locked(os_typed_session *s,
                                                os_typed_listener_slot *slot)
{
  if (s == NULL || slot == NULL ||
      !os_typed_session_accepts_user_io_locked(s) ||
      s->active_ops == UINT32_MAX)
    {
      return false;
    }

  if (!listener_slot_enter_locked(slot))
    {
      return false;
    }

  s->active_ops++;
  return true;
}

void os_typed_session_leave_listener(os_typed_session *s,
                                     os_typed_listener_slot *slot)
{
  os_typed_waiter *cb_ready;
  os_typed_waiter *op_ready;
  irqstate_t flags;

  if (s == NULL || slot == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  cb_ready = listener_slot_leave_locked(slot);
  op_ready = os_typed_session_leave_op_locked(s);
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(cb_ready);
  os_typed_wq_post(op_ready);
}

static os_result listener_run_post_change(os_typed_dev_sync *sync,
                                          const os_typed_listener_update_ops *ops,
                                          os_typed_cb_ctx *ctx,
                                          uint8_t domain,
                                          irqstate_t *flags_io)
{
  os_result hw_res = OS_RESULT_OK;

  if (ops->post_change_unlocked != NULL)
    {
      spin_unlock_irqrestore(&sync->session.lock, *flags_io);
      hw_res = os_typed_norm_res(ops->post_change_unlocked(sync, ctx), domain);
      *flags_io = spin_lock_irqsave(&sync->session.lock);
    }

  return hw_res;
}

static os_result reg_drain_listener_on_teardown_impl(
  os_typed_registry *reg,
  uint32_t handle_u32,
  uint8_t domain,
  const os_typed_listener_update_ops *ops,
  os_typed_cb_ctx *ctx)
{
  uint16_t slot_id = 0u;
  uint16_t gen = 0u;
  os_typed_dev_sync *sync = NULL;
  os_typed_listener_slot *slot;
  irqstate_t rflags = 0u;
  irqstate_t sflags = 0u;
  irqstate_t flags = 0u;
  os_result res;
  bool was_resetting;
  bool pinned_op = false;

  if (!os_typed_reg_lookup_and_lock(reg, handle_u32, &slot_id, &gen, &sync,
                                    &rflags, &sflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (sync->session.slot != slot_id || sync->session.generation != gen ||
      sync->session._state == OS_TYPED_SESS_CLOSED ||
      sync->session._state == OS_TYPED_SESS_OPENING)
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (os_typed_session_accepts_user_io_locked(&sync->session))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(TYPED_LISTENER_RETRY, domain, 0u, 0u);
    }

  slot = ops->get_slot(sync);
  if (slot == NULL)
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (!listener_slot_pin_drain_locked(slot))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  /* Strict LIFO unlock: outer drain_pins keeps sync->session.lock alive. */
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);

  res = listener_slot_lock_update(slot, &sync->session.lock, domain, &flags);
  if (res.code != OS_OK)
    {
      listener_slot_release_outer_pin(slot, &sync->session.lock);
      return res;
    }

  if (sync->session.generation == gen &&
      os_typed_session_accepts_user_io_locked(&sync->session))
    {
      listener_slot_end_update(slot, &sync->session.lock, flags);
      listener_slot_release_outer_pin(slot, &sync->session.lock);
      return os_typed_res(TYPED_LISTENER_RETRY, domain, 0u, 0u);
    }

  if (sync->session.generation != gen ||
      sync->session._state == OS_TYPED_SESS_CLOSED ||
      sync->session._state == OS_TYPED_SESS_OPENING)
    {
      res = os_typed_session_is_resetting_locked(&sync->session)
              ? os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u)
              : os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
      listener_slot_end_update(slot, &sync->session.lock, flags);
      listener_slot_release_outer_pin(slot, &sync->session.lock);
      return res;
    }

  if (ops->check_locked != NULL)
    {
      res = os_typed_norm_res(ops->check_locked(sync, ctx, true), domain);
      if (res.code != OS_OK)
        {
          listener_slot_end_update(slot, &sync->session.lock, flags);
          listener_slot_release_outer_pin(slot, &sync->session.lock);
          return res;
        }
    }

  was_resetting = os_typed_session_is_resetting_locked(&sync->session);
  ops->detach_locked(sync);
  os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);
  if (was_resetting ||
      (sync->session.generation == gen &&
       os_typed_session_is_resetting_locked(&sync->session)))
    {
      res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }
  else if (sync->session.generation == gen &&
           os_typed_session_accepts_user_io_locked(&sync->session))
    {
      if (ops->post_change_unlocked == NULL)
        {
          res = OS_RESULT_OK;
        }
      else if (os_typed_session_try_enter_op_locked(&sync->session))
        {
          pinned_op = true;
          res = listener_run_post_change(sync, ops, ctx, domain, &flags);
          if (!os_typed_session_accepts_user_io_locked(&sync->session))
            {
              res = session_teardown_res_locked(&sync->session, domain);
            }
        }
      else
        {
          res = os_typed_res(OS_BUSY, domain, 0u, 0u);
        }
    }
  else
    {
      res = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  listener_slot_end_update(slot, &sync->session.lock, flags);
  listener_slot_release_outer_pin(slot, &sync->session.lock);
  if (pinned_op)
    {
      os_typed_session_release_op(&sync->session);
    }
  return res;
}

os_result os_typed_reg_set_listener(os_typed_registry *reg,
                                    uint32_t handle_u32,
                                    uint8_t domain,
                                    uint32_t event_mask,
                                    uint32_t valid_mask,
                                    bool has_listener,
                                    const os_typed_listener_update_ops *ops,
                                    os_typed_cb_ctx *ctx)
{
  os_typed_dev_sync *sync = NULL;
  os_typed_listener_slot *slot;
  irqstate_t flags = 0u;
  os_result hw_res = OS_RESULT_OK;
  os_result res;
  bool detach_only;

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (reg == NULL || ops == NULL || ops->get_slot == NULL ||
      ops->detach_locked == NULL || (event_mask & ~valid_mask) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  detach_only = (!has_listener || event_mask == 0u);
  if (!detach_only && ops->install_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  for (;;)
    {
      sync = NULL;
      res = os_typed_reg_acquire_op(reg, handle_u32, domain, false, true,
                                    NULL, &sync);
      if (res.code == OS_OK)
        {
          break;
        }

      if (detach_only &&
          (res.code == OS_CANCELLED || res.code == OS_UNAVAILABLE))
        {
          res = reg_drain_listener_on_teardown_impl(reg, handle_u32, domain,
                                                    ops, ctx);
          if (res.code == TYPED_LISTENER_RETRY)
            {
              continue;
            }
          return res;
        }

      return res.code == OS_CANCELLED
               ? reg_classify_teardown_res(reg, handle_u32, domain, res)
               : res;
    }

  slot = ops->get_slot(sync);
  if (slot == NULL)
    {
      os_typed_session_release_op(&sync->session);
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = listener_slot_lock_update(slot, &sync->session.lock, domain, &flags);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&sync->session);
      return res;
    }

  if (!os_typed_session_accepts_user_io_locked(&sync->session))
    {
      if (!detach_only)
        {
          res = session_teardown_res_locked(&sync->session, domain);
          goto out_end_update;
        }

      if (ops->check_locked != NULL)
        {
          res = os_typed_norm_res(ops->check_locked(sync, ctx, true), domain);
          if (res.code != OS_OK)
            {
              goto out_end_update;
            }
        }

      hw_res = OS_RESULT_OK;
      ops->detach_locked(sync);
      hw_res = listener_run_post_change(sync, ops, ctx, domain, &flags);
      os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);
      if (os_typed_session_accepts_user_io_locked(&sync->session))
        {
          res = (hw_res.code != OS_OK) ? hw_res : OS_RESULT_OK;
        }
      else
        {
          res = session_teardown_res_locked(&sync->session, domain);
        }
      goto out_end_update;
    }

  if (ops->check_locked != NULL)
    {
      res = os_typed_norm_res(ops->check_locked(sync, ctx, detach_only),
                              domain);
      if (res.code != OS_OK)
        {
          goto out_end_update;
        }
    }

  hw_res = OS_RESULT_OK;
  ops->detach_locked(sync);
  hw_res = listener_run_post_change(sync, ops, ctx, domain, &flags);
  os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);

  if (!os_typed_session_accepts_user_io_locked(&sync->session))
    {
      res = session_teardown_res_locked(&sync->session, domain);
    }
  else if (!detach_only)
    {
      ops->install_locked(sync, ctx);
      res = listener_run_post_change(sync, ops, ctx, domain, &flags);
      if (res.code != OS_OK)
        {
          ops->detach_locked(sync);
          (void)listener_run_post_change(sync, ops, ctx, domain, &flags);
          os_typed_listener_slot_drain_locked(slot, &sync->session.lock,
                                              &flags);
        }
    }
  else
    {
      res = (hw_res.code != OS_OK) ? hw_res : OS_RESULT_OK;
    }

out_end_update:
  listener_slot_end_update(slot, &sync->session.lock, flags);
  os_typed_session_release_op(&sync->session);
  return res;
}

void os_typed_reg_reset_pass1_drain(os_typed_dev_sync *sync,
                                    os_typed_listener_slot *slot)
{
  irqstate_t flags;

  if (sync == NULL)
    {
      return;
    }

  if (slot != NULL)
    {
      flags = spin_lock_irqsave(&sync->session.lock);
      os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);
      spin_unlock_irqrestore(&sync->session.lock, flags);
    }

  os_typed_session_wait_quiesce_force(&sync->session);
}

void os_typed_reg_reset_pass2_destroy_listener(os_typed_dev_sync *sync,
                                               os_typed_listener_slot *slot)
{
  irqstate_t flags;

  if (sync == NULL || slot == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  listener_slot_wait_destroy_ready_locked(slot, &sync->session.lock, &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_listener_slot_destroy(slot);
}

/* =========================================================================
 * ISR-Safe Intrusive Multi-Watcher List
 * =========================================================================
 */

_Static_assert(sizeof(uintptr_t) >= sizeof(os_typed_watcher_node *),
               "os_watcher_node.priv_ptr must hold a watcher node pointer");

static inline os_typed_watcher_node *wn_next(const os_typed_watcher_node *n)
{
  return (os_typed_watcher_node *)n->priv_ptr;
}

static inline void wn_set_next(os_typed_watcher_node *n,
                               os_typed_watcher_node *next)
{
  n->priv_ptr = (uintptr_t)next;
}

static inline uint32_t wn_mask(const os_typed_watcher_node *n)
{
  return n->priv_state[0];
}

static inline void wn_set_mask(os_typed_watcher_node *n, uint32_t mask)
{
  n->priv_state[0] = mask;
}

static inline bool wn_linked(const os_typed_watcher_node *n)
{
  return (n->priv_state[1] & WN_LINKED_BIT) != 0u;
}

static inline uint32_t wn_running(const os_typed_watcher_node *n)
{
  return n->priv_state[1] & WN_RUNNING_MASK;
}

static inline void wn_set_running(os_typed_watcher_node *n, uint32_t running)
{
  n->priv_state[1] = (n->priv_state[1] & WN_LINKED_BIT) |
                     (running & WN_RUNNING_MASK);
}

static bool watcher_still_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_typed_watcher_list *list =
    OS_CONTAINER_OF(q, os_typed_watcher_list, drain_waiters);

  if (arg != 0u)
    {
      const os_typed_watcher_node *n = (const os_typed_watcher_node *)arg;
      return __atomic_load_n(&n->priv_owner, __ATOMIC_ACQUIRE) ==
               (uintptr_t)list &&
             wn_running(n) > 0u;
    }

  return list->active_dispatches > 0u;
}

static bool watcher_unlink_locked(os_typed_watcher_list *list,
                                  os_typed_watcher_node *target,
                                  os_typed_watcher_node **out_next)
{
  os_typed_watcher_node *prev = NULL;
  os_typed_watcher_node *cur = list->head;

  if (out_next != NULL)
    {
      *out_next = NULL;
    }

  while (cur != NULL)
    {
      if (cur == target)
        {
          os_typed_watcher_node *next = wn_next(target);
          if (prev == NULL)
            {
              list->head = next;
            }
          else
            {
              wn_set_next(prev, next);
            }
          wn_set_next(target, NULL);
          if (out_next != NULL)
            {
              *out_next = next;
            }
          return true;
        }
      prev = cur;
      cur = wn_next(cur);
    }

  return false;
}

static uint32_t watcher_release_batch_locked(
  os_typed_watcher_list *list,
  os_typed_watcher_node *const *nodes,
  uint32_t count,
  os_typed_waiter **ready_head)
{
  uint32_t released = 0u;
  uint32_t i;

  for (i = 0u; i < count; i++)
    {
      os_typed_watcher_node *node = nodes[i];
      uint32_t running;

      if (node == NULL)
        {
          continue;
        }

      running = wn_running(node);
      if (running > 0u)
        {
          running--;
          wn_set_running(node, running);
          released++;
        }

      if (running == 0u)
        {
          if (!wn_linked(node))
            {
              __atomic_store_n(&node->priv_owner, 0u, __ATOMIC_RELEASE);
            }
          if (!os_typed_wq_empty_locked(&list->drain_waiters))
            {
              os_typed_wq_harvest_tag_locked(&list->drain_waiters,
                                             (uintptr_t)node, true,
                                             OS_TYPED_WAIT_WOKEN, ready_head);
            }
        }
    }

  return released;
}

static bool watcher_collect_batch_locked(os_typed_watcher_cursor *cursor,
                                         os_typed_watcher_node *start)
{
  os_typed_watcher_node *prev = NULL;
  os_typed_watcher_node *cur = start;
  uint32_t count = 0u;

  while (cur != NULL && count < OS_TYPED_WATCHER_BATCH)
    {
      uint32_t matched = wn_mask(cur) & cursor->events;
      uint32_t running = wn_running(cur);
      if (matched != 0u && running < WN_RUNNING_MASK)
        {
          wn_set_running(cur, running + 1u);
          cursor->batch[count] = cur;
          cursor->hits[count] = matched;
          count++;
        }
      prev = cur;
      cur = wn_next(cur);
    }

  cursor->count = count;
  cursor->sentinel_linked = false;
  if (count == 0u)
    {
      return false;
    }

  while (cur != NULL && (wn_mask(cur) & cursor->events) == 0u)
    {
      prev = cur;
      cur = wn_next(cur);
    }

  if (cur != NULL && prev != NULL)
    {
      wn_set_mask(&cursor->sentinel, 0u);
      cursor->sentinel.priv_state[1] = 0u;
      cursor->sentinel.priv_owner = 0u;
      wn_set_next(&cursor->sentinel, cur);
      wn_set_next(prev, &cursor->sentinel);
      cursor->sentinel_linked = true;
    }

  return true;
}

void os_typed_watcher_list_init(os_typed_watcher_list *list)
{
  if (list == NULL)
    {
      return;
    }

  list->head = NULL;
  os_typed_wq_init(&list->drain_waiters);
  list->active_dispatches = 0u;
}

void os_typed_watcher_list_destroy(os_typed_watcher_list *list)
{
  if (list == NULL)
    {
      return;
    }

  DEBUGASSERT(list->head == NULL && list->active_dispatches == 0u &&
              os_typed_wq_empty_locked(&list->drain_waiters));
  os_typed_watcher_list_init(list);
}

os_result os_typed_watcher_list_add_locked(os_typed_watcher_list *list,
                                           os_typed_watcher_node *node,
                                           uint32_t event_mask,
                                           uint8_t domain)
{
  os_typed_watcher_node *cur;
  uintptr_t zero = 0u;

  if (list == NULL || node == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  cur = list->head;
  while (cur != NULL)
    {
      if (cur == node)
        {
          return os_typed_res(OS_ALREADY_EXISTS, domain, 0u, 0u);
        }
      cur = wn_next(cur);
    }

  if (!__atomic_compare_exchange_n(&node->priv_owner, &zero, (uintptr_t)list,
                                   false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (wn_running(node) != 0u)
    {
      __atomic_store_n(&node->priv_owner, 0u, __ATOMIC_RELEASE);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  wn_set_mask(node, event_mask);
  node->priv_state[1] = WN_LINKED_BIT;
  wn_set_next(node, list->head);
  list->head = node;
  return OS_RESULT_OK;
}

bool os_typed_watcher_list_detach_locked(os_typed_watcher_list *list,
                                         os_typed_watcher_node *node)
{
  if (list == NULL || node == NULL)
    {
      return false;
    }

  if (!watcher_unlink_locked(list, node, NULL))
    {
      return false;
    }

  node->priv_state[1] &= ~WN_LINKED_BIT;
  if (wn_running(node) == 0u)
    {
      __atomic_store_n(&node->priv_owner, 0u, __ATOMIC_RELEASE);
    }

  wn_set_mask(node, 0u);
  return true;
}

void os_typed_watcher_list_drain_node_locked(os_typed_watcher_list *list,
                                             os_typed_watcher_node *node,
                                             spinlock_t *lock,
                                             irqstate_t *flags_io)
{
  if (list == NULL || node == NULL)
    {
      return;
    }

  os_typed_wq_wait_force_locked(&list->drain_waiters, lock, flags_io,
                                (uintptr_t)node, watcher_still_busy_locked,
                                (uintptr_t)node);
}

bool os_typed_watcher_list_detach_and_drain_locked(
  os_typed_watcher_list *list,
  os_typed_watcher_node *node,
  spinlock_t *lock,
  irqstate_t *flags_io)
{
  if (list == NULL || node == NULL)
    {
      return false;
    }

  if (!os_typed_watcher_list_detach_locked(list, node))
    {
      if (__atomic_load_n(&node->priv_owner, __ATOMIC_ACQUIRE) ==
          (uintptr_t)list)
        {
          os_typed_watcher_list_drain_node_locked(list, node, lock, flags_io);
        }
      return false;
    }

  os_typed_watcher_list_drain_node_locked(list, node, lock, flags_io);
  return true;
}

void os_typed_watcher_list_drain_all_locked(os_typed_watcher_list *list,
                                            spinlock_t *lock,
                                            irqstate_t *flags_io)
{
  os_typed_watcher_node *cur;

  if (list == NULL || lock == NULL || flags_io == NULL)
    {
      return;
    }

  os_typed_wq_wait_force_locked(&list->drain_waiters, lock, flags_io, 0u,
                                watcher_still_busy_locked, 0u);
  if (list->active_dispatches > 0u)
    {
      return;
    }

  cur = list->head;
  while (cur != NULL)
    {
      os_typed_watcher_node *next = wn_next(cur);
      wn_set_next(cur, NULL);
      wn_set_mask(cur, 0u);
      cur->priv_state[1] = 0u;
      __atomic_store_n(&cur->priv_owner, 0u, __ATOMIC_RELEASE);
      cur = next;
    }
  list->head = NULL;
}

void os_typed_watcher_list_wait_idle_locked(os_typed_watcher_list *list,
                                            spinlock_t *lock,
                                            irqstate_t *flags_io)
{
  if (list == NULL || lock == NULL || flags_io == NULL)
    {
      return;
    }

  os_typed_wq_wait_force_locked(&list->drain_waiters, lock, flags_io, 0u,
                                watcher_still_busy_locked, 0u);
}

bool os_typed_watcher_list_pin_locked(os_typed_watcher_list *list,
                                      os_typed_watcher_node *node)
{
  uintptr_t owner;
  uint32_t running;
  bool claimed = false;

  if (list == NULL || node == NULL || list->active_dispatches == UINT32_MAX)
    {
      return false;
    }

  owner = __atomic_load_n(&node->priv_owner, __ATOMIC_ACQUIRE);
  if (owner == 0u)
    {
      if (!__atomic_compare_exchange_n(&node->priv_owner, &owner,
                                       (uintptr_t)list, false,
                                       __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        {
          return false;
        }
      claimed = true;
    }
  else if (owner != (uintptr_t)list)
    {
      return false;
    }

  running = wn_running(node);
  if (running >= WN_RUNNING_MASK)
    {
      if (claimed)
        {
          __atomic_store_n(&node->priv_owner, 0u, __ATOMIC_RELEASE);
        }
      return false;
    }

  wn_set_running(node, running + 1u);
  list->active_dispatches++;
  return true;
}

void os_typed_watcher_list_unpin_batch_unlock(
  os_typed_watcher_list *list,
  os_typed_watcher_node *const *nodes,
  uint32_t count,
  spinlock_t *lock,
  irqstate_t flags)
{
  os_typed_waiter *ready = NULL;

  if (list != NULL && nodes != NULL && count > 0u)
    {
      uint32_t released =
        watcher_release_batch_locked(list, nodes, count, &ready);
      list->active_dispatches =
        (list->active_dispatches >= released)
          ? (list->active_dispatches - released)
          : 0u;
      if (list->active_dispatches == 0u &&
          !os_typed_wq_empty_locked(&list->drain_waiters))
        {
          os_typed_wq_harvest_tag_locked(&list->drain_waiters, 0u, true,
                                         OS_TYPED_WAIT_WOKEN, &ready);
        }
    }

  if (lock != NULL)
    {
      spin_unlock_irqrestore(lock, flags);
    }

  os_typed_wq_post(ready);
}

bool os_typed_watcher_cursor_begin_locked(os_typed_watcher_list *list,
                                          os_typed_watcher_cursor *cursor,
                                          uint32_t events)
{
  if (cursor == NULL)
    {
      return false;
    }

  wn_set_next(&cursor->sentinel, NULL);
  wn_set_mask(&cursor->sentinel, 0u);
  cursor->sentinel.priv_state[1] = 0u;
  cursor->sentinel.priv_owner = 0u;
  cursor->count = 0u;
  cursor->events = events;
  cursor->active = false;
  cursor->sentinel_linked = false;

  if (list == NULL || events == 0u || list->head == NULL ||
      list->active_dispatches == UINT32_MAX)
    {
      return false;
    }

  if (!watcher_collect_batch_locked(cursor, list->head))
    {
      return false;
    }

  list->active_dispatches++;
  cursor->active = true;
  return true;
}

static bool watcher_cursor_step_unlock(os_typed_watcher_list *list,
                                       os_typed_watcher_cursor *cursor,
                                       bool advance,
                                       spinlock_t *lock,
                                       irqstate_t flags)
{
  os_typed_waiter *ready = NULL;
  bool has_more = false;

  if (list != NULL && cursor != NULL && cursor->active)
    {
      (void)watcher_release_batch_locked(list, cursor->batch, cursor->count,
                                         &ready);
      cursor->count = 0u;

      if (cursor->sentinel_linked)
        {
          os_typed_watcher_node *resume = NULL;
          (void)watcher_unlink_locked(list, &cursor->sentinel,
                                      advance ? &resume : NULL);
          cursor->sentinel_linked = false;
          if (advance)
            {
              has_more = watcher_collect_batch_locked(cursor, resume);
            }
        }

      if (!has_more)
        {
          if (list->active_dispatches > 0u)
            {
              list->active_dispatches--;
            }
          if (list->active_dispatches == 0u &&
              !os_typed_wq_empty_locked(&list->drain_waiters))
            {
              os_typed_wq_harvest_tag_locked(&list->drain_waiters, 0u, true,
                                             OS_TYPED_WAIT_WOKEN, &ready);
            }
          cursor->active = false;
        }
    }

  if (lock != NULL)
    {
      spin_unlock_irqrestore(lock, flags);
    }

  os_typed_wq_post(ready);
  return has_more;
}

bool os_typed_watcher_cursor_next_unlock(os_typed_watcher_list *list,
                                         os_typed_watcher_cursor *cursor,
                                         spinlock_t *lock,
                                         irqstate_t flags)
{
  return watcher_cursor_step_unlock(list, cursor, true, lock, flags);
}

void os_typed_watcher_cursor_end_unlock(os_typed_watcher_list *list,
                                        os_typed_watcher_cursor *cursor,
                                        spinlock_t *lock,
                                        irqstate_t flags)
{
  (void)watcher_cursor_step_unlock(list, cursor, false, lock, flags);
}
