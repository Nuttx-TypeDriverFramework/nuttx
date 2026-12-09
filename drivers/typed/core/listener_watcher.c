#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#if defined(__NuttX__) && defined(CONFIG_SMP)
#  error "Typed driver stack-local os_typed_waiter requires UP (upstream SEM_PRIO_NONE fastpath races sem_post_slow on SMP)"
#endif

#include <drivers/typed/core/internal.h>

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

os_result os_typed_reg_classify_teardown_res(os_typed_registry *reg,
                                             uint32_t handle_u32,
                                             uint8_t domain,
                                             os_result fallback)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  os_typed_dev_sync *sync;
  irqstate_t rflags;
  irqstate_t sflags;
  os_result res = fallback;

  if (reg == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  node = os_typed_reg_find_locked(reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sync = OS_CONTAINER_OF(node, os_typed_dev_sync, reg_node);
  sflags = spin_lock_irqsave(&sync->session.lock);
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

  os_typed_drain_init(&slot->callbacks);
  os_typed_drain_init(&slot->drain_pins);
  os_typed_wq_init(&slot->update_waiters);
  slot->updating = false;
}

bool os_typed_listener_slot_enter_locked(os_typed_listener_slot *slot)
{
  return slot != NULL && os_typed_drain_try_enter_locked(&slot->callbacks);
}

os_typed_waiter *os_typed_listener_slot_leave_locked(
  os_typed_listener_slot *slot)
{
  return slot != NULL ? os_typed_drain_leave_locked(&slot->callbacks) : NULL;
}

void os_typed_listener_slot_leave(os_typed_listener_slot *slot,
                                  spinlock_t *lock)
{
  if (slot == NULL || lock == NULL)
    {
      return;
    }

  os_typed_drain_leave(&slot->callbacks, lock);
}

bool os_typed_listener_slot_is_idle_locked(const os_typed_listener_slot *slot)
{
  return slot == NULL || os_typed_drain_is_idle_locked(&slot->callbacks);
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

os_result os_typed_listener_slot_lock_update(os_typed_listener_slot *slot,
                                             spinlock_t *lock,
                                             uint8_t domain,
                                             irqstate_t *out_flags)
{
  irqstate_t flags;

  if (slot == NULL || lock == NULL || out_flags == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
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

os_result os_typed_listener_slot_begin_update(os_typed_listener_slot *slot,
                                              os_typed_session *session,
                                              uint8_t domain,
                                              irqstate_t *out_flags)
{
  irqstate_t flags = 0u;
  os_result res;

  if (slot == NULL || session == NULL || out_flags == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_typed_listener_slot_lock_update(slot, &session->lock, domain,
                                           &flags);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (!os_typed_session_is_active_locked(session))
    {
      res = session_teardown_res_locked(session, domain);
      os_typed_listener_slot_end_update(slot, &session->lock, flags);
      return res;
    }

  *out_flags = flags;
  return OS_RESULT_OK;
}

os_result os_typed_listener_slot_begin_update_or_drain_locked(
  os_typed_listener_slot *slot,
  os_typed_dev_sync *sync,
  bool detach_only,
  os_typed_listener_detach_fn detach_locked_fn,
  uint8_t domain,
  irqstate_t *out_flags)
{
  irqstate_t flags = 0u;
  os_result res;

  if (slot == NULL || sync == NULL || out_flags == NULL ||
      (detach_only && detach_locked_fn == NULL))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  res = os_typed_listener_slot_begin_update(slot, &sync->session, domain,
                                            &flags);
  if (res.code == OS_OK)
    {
      *out_flags = flags;
      return OS_RESULT_OK;
    }

  if (detach_only &&
      (res.code == OS_CANCELLED || res.code == OS_UNAVAILABLE))
    {
      flags = spin_lock_irqsave(&sync->session.lock);
      (void)detach_locked_fn(sync);
      os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);
      res = session_teardown_res_locked(&sync->session, domain);
      spin_unlock_irqrestore(&sync->session.lock, flags);
    }

  return res;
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

bool os_typed_listener_slot_pin_drain_locked(os_typed_listener_slot *slot)
{
  return slot != NULL && os_typed_drain_try_enter_locked(&slot->drain_pins);
}

os_typed_waiter *os_typed_listener_slot_unpin_drain_locked(
  os_typed_listener_slot *slot)
{
  return slot != NULL ? os_typed_drain_leave_locked(&slot->drain_pins) : NULL;
}

void os_typed_listener_slot_drain_and_unpin_unlock(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t flags)
{
  os_typed_waiter *ready;

  if (lock == NULL)
    {
      return;
    }

  if (slot == NULL)
    {
      spin_unlock_irqrestore(lock, flags);
      return;
    }

  os_typed_listener_slot_drain_locked(slot, lock, &flags);
  ready = os_typed_listener_slot_unpin_drain_locked(slot);
  spin_unlock_irqrestore(lock, flags);
  os_typed_wq_post(ready);
}

void os_typed_listener_slot_drain_and_unpin(os_typed_listener_slot *slot,
                                            spinlock_t *lock)
{
  irqstate_t flags;

  if (slot == NULL || lock == NULL || up_interrupt_context())
    {
      return;
    }

  flags = spin_lock_irqsave(lock);
  os_typed_listener_slot_drain_and_unpin_unlock(slot, lock, flags);
}

void os_typed_listener_slot_wait_destroy_ready_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io)
{
  if (slot == NULL || lock == NULL || flags_io == NULL ||
      up_interrupt_context())
    {
      return;
    }

  for (; ; )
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

void os_typed_listener_slot_end_update(os_typed_listener_slot *slot,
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
  if (s == NULL || slot == NULL || !os_typed_session_is_isr_live_locked(s) ||
      s->active_ops == UINT32_MAX)
    {
      return false;
    }

  if (!os_typed_listener_slot_enter_locked(slot))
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
  cb_ready = os_typed_listener_slot_leave_locked(slot);
  op_ready = os_typed_session_leave_op_locked(s);
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(cb_ready);
  os_typed_wq_post(op_ready);
}

os_result os_typed_reg_drain_listener_on_teardown(
  os_typed_registry *reg,
  uint32_t handle_u32,
  uint8_t domain,
  os_typed_listener_detach_fn detach_locked_fn)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  os_typed_dev_sync *sync;
  os_typed_listener_slot *ls;
  bool was_registered;
  irqstate_t rflags;
  irqstate_t sflags;

  if (reg == NULL || detach_locked_fn == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  node = os_typed_reg_find_locked(reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sync = OS_CONTAINER_OF(node, os_typed_dev_sync, reg_node);
  sflags = spin_lock_irqsave(&sync->session.lock);
  if (sync->session.slot != slot || sync->session.generation != gen ||
      sync->session._state == OS_TYPED_SESS_CLOSED ||
      sync->session._state == OS_TYPED_SESS_OPENING)
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  was_registered = !os_typed_session_is_resetting_locked(&sync->session);
  ls = detach_locked_fn(sync);
  if (ls != NULL && !os_typed_listener_slot_pin_drain_locked(ls))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  /* Strict LIFO unlock: drain_pins keeps sync->session.lock alive */
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);

  if (ls != NULL)
    {
      os_typed_listener_slot_drain_and_unpin(ls, &sync->session.lock);
    }

  return os_typed_res(was_registered ? OS_CANCELLED : OS_UNAVAILABLE,
                      domain, 0u, 0u);
}

os_result os_typed_reg_set_listener(
  os_typed_registry *reg,
  uint32_t handle_u32,
  bool detach_only,
  uint8_t domain,
  const os_typed_listener_update_ops *ops,
  os_typed_listener_update_ctx *ctx)
{
  os_typed_dev_sync *sync = NULL;
  os_typed_listener_slot *slot;
  irqstate_t flags = 0u;
  os_result res;

  if (reg == NULL || ops == NULL || ops->get_slot == NULL ||
      ops->detach_locked == NULL ||
      (!detach_only && ops->install_locked == NULL))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  res = os_typed_reg_acquire_op(reg, handle_u32, domain, false, true, NULL,
                                &sync);
  if (res.code != OS_OK)
    {
      if (detach_only &&
          (res.code == OS_CANCELLED || res.code == OS_NOT_FOUND))
        {
          return os_typed_reg_drain_listener_on_teardown(reg, handle_u32,
                                                         domain,
                                                         ops->detach_locked);
        }

      return res.code == OS_CANCELLED
               ? os_typed_reg_classify_teardown_res(reg, handle_u32, domain,
                                                    res)
               : res;
    }

  if (!detach_only && ops->check_locked != NULL)
    {
      flags = spin_lock_irqsave(&sync->session.lock);
      res = os_typed_norm_res(ops->check_locked(sync, ctx), domain);
      spin_unlock_irqrestore(&sync->session.lock, flags);
      if (res.code != OS_OK)
        {
          os_typed_session_release_op(&sync->session);
          return res;
        }
    }

  slot = ops->get_slot(sync);
  if (slot == NULL)
    {
      os_typed_session_release_op(&sync->session);
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_typed_listener_slot_begin_update_or_drain_locked(
    slot, sync, detach_only, ops->detach_locked, domain, &flags);
  if (res.code != OS_OK)
    {
      os_typed_session_release_op(&sync->session);
      return res;
    }

  (void)ops->detach_locked(sync);
  os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);

  if (os_typed_session_is_active_locked(&sync->session))
    {
      if (!detach_only)
        {
          ops->install_locked(sync, ctx);
        }
      res = OS_RESULT_OK;
    }
  else
    {
      res = session_teardown_res_locked(&sync->session, domain);
    }

  os_typed_listener_slot_end_update(slot, &sync->session.lock, flags);
  os_typed_session_release_op(&sync->session);
  return res;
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

static inline uint32_t wn_running(const os_typed_watcher_node *n)
{
  return n->priv_state[1];
}

static inline void wn_set_running(os_typed_watcher_node *n, uint32_t running)
{
  n->priv_state[1] = running;
}

static bool watcher_still_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  if (arg != 0u)
    {
      return wn_running((const os_typed_watcher_node *)arg) > 0u;
    }

  return OS_CONTAINER_OF(q, os_typed_watcher_list, drain_waiters)
           ->active_dispatches > 0u;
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

      if (running == 0u && !os_typed_wq_empty_locked(&list->drain_waiters))
        {
          os_typed_wq_harvest_tag_locked(&list->drain_waiters,
                                         (uintptr_t)node, true,
                                         OS_TYPED_WAIT_WOKEN, ready_head);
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
      if (matched != 0u && running < UINT32_MAX)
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
      wn_set_running(&cursor->sentinel, 0u);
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

  list->head = NULL;
  os_typed_wq_init(&list->drain_waiters);
  list->active_dispatches = 0u;
}

os_result os_typed_watcher_list_add_locked(os_typed_watcher_list *list,
                                           os_typed_watcher_node *node,
                                           uint32_t event_mask,
                                           uint8_t domain)
{
  os_typed_watcher_node *cur;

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

  if (wn_running(node) != 0u)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  wn_set_mask(node, event_mask);
  wn_set_running(node, 0u);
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
  if (!os_typed_watcher_list_detach_locked(list, node))
    {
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
      wn_set_running(cur, 0u);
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
  uint32_t running;

  if (list == NULL || node == NULL || list->active_dispatches == UINT32_MAX)
    {
      return false;
    }

  running = wn_running(node);
  if (running == UINT32_MAX)
    {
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
  wn_set_running(&cursor->sentinel, 0u);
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
