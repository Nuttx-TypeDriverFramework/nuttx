#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/multi_session.h>
#include <string.h>

static bool msess_any_close_in_progress_locked(os_typed_wait_queue *q,
                                               uintptr_t arg)
{
  const os_typed_msess_dev *dev =
    OS_CONTAINER_OF(q, os_typed_msess_dev, close_waiters);
  const os_typed_msess_node *s;

  (void)arg;
  for (s = dev->sessions_head; s != NULL; s = s->next)
    {
      if (s->close_in_progress)
        {
          return true;
        }
    }

  return false;
}

static bool msess_dev_in_reg_locked(const os_typed_registry *reg,
                                    const os_typed_reg_node *target)
{
  const os_typed_reg_node *cur = reg->head;

  while (cur != NULL)
    {
      if (cur == target)
        {
          return true;
        }
      cur = cur->next;
    }

  return false;
}

static void msess_unlink_node_locked(os_typed_msess_dev *dev,
                                     os_typed_msess_node *node)
{
  os_typed_msess_node **pp = &dev->sessions_head;

  while (*pp != NULL)
    {
      if (*pp == node)
        {
          *pp = node->next;
          node->next = NULL;
          return;
        }
      pp = &(*pp)->next;
    }
}

static void msess_release_slot_locked(os_typed_msess_registry *reg,
                                      uint16_t id,
                                      const os_typed_msess_node *expected)
{
  os_typed_msess_slot *sl;

  if (reg->slots == NULL || id == 0u || (uint32_t)id > reg->slot_cap)
    {
      return;
    }

  sl = &reg->slots[id - 1u];
  if (sl->node != expected)
    {
      return;
    }

  sl->dev = NULL;
  sl->node = NULL;
  sl->generation = 0u;
  sl->next_free = reg->free_head;
  reg->free_head = id;
  if (reg->total_open > 0u)
    {
      reg->total_open--;
    }
}

static os_typed_msess_slot *msess_reclaim_slots_if_empty_locked(
  os_typed_msess_registry *reg)
{
  os_typed_msess_slot *old_slots = NULL;

  if (reg->total_open == 0u && reg->slots != NULL)
    {
      old_slots = reg->slots;
      reg->slots = NULL;
      reg->slot_cap = 0u;
      reg->free_head = 0u;
    }

  return old_slots;
}

static bool msess_lookup_and_lock(os_typed_msess_registry *reg,
                                  uint32_t handle_u32,
                                  bool allow_unregistered,
                                  os_typed_msess_dev **out_dev,
                                  os_typed_msess_node **out_node,
                                  irqstate_t *out_rflags,
                                  irqstate_t *out_dflags)
{
  uint16_t id = 0u;
  uint16_t gen = 0u;
  irqstate_t rflags;
  irqstate_t dflags;
  os_typed_msess_slot *sl;
  os_typed_msess_dev *dev;
  os_typed_msess_node *node;

  if (!os_handle_unpack(handle_u32, &id, &gen) || id == 0u)
    {
      return false;
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  if (reg->slots == NULL || (uint32_t)id > reg->slot_cap)
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return false;
    }

  sl = &reg->slots[id - 1u];
  if (sl->dev == NULL || sl->node == NULL || sl->generation != gen)
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return false;
    }

  dev = sl->dev;
  node = sl->node;
  if (!__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return false;
    }

  dflags = spin_lock_irqsave(&dev->lock);
  if (!__atomic_load_n(&dev->initialized, __ATOMIC_RELAXED) ||
      (!allow_unregistered && !dev->registered))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return false;
    }

  *out_dev = dev;
  *out_node = node;
  *out_rflags = rflags;
  *out_dflags = dflags;
  return true;
}

static void msess_close_rollback(os_typed_msess_dev *dev,
                                 os_typed_msess_node *node,
                                 os_typed_msess_timeout_policy policy)
{
  os_typed_waiter *cw_ready;
  irqstate_t dflags;

  dflags = spin_lock_irqsave(&dev->lock);
  if (policy == OS_TYPED_MSESS_ROLLBACK && dev->registered)
    {
      node->state = OS_TYPED_MSESS_OPEN;
    }
  node->close_in_progress = false;
  cw_ready = os_typed_wq_harvest_all_locked(&dev->close_waiters,
                                            OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&dev->lock, dflags);

  os_typed_wq_post(cw_ready);
  os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
}

os_result os_typed_msess_register_or_update(
  os_typed_msess_registry *reg,
  os_typed_msess_dev *dev,
  const os_typed_msess_ops *ops,
  uint32_t max_sessions,
  uint8_t domain,
  os_typed_msess_update_fn update_locked_fn,
  os_typed_msess_reg_ctx *ctx)
{
  os_typed_pi_lock new_lock;
  bool have_new_lock = false;
  os_result res = OS_RESULT_OK;
  irqstate_t rflags;
  irqstate_t dflags = 0u;

  if (reg == NULL || dev == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      os_result lres = os_typed_pi_lock_init(&new_lock);
      if (lres.code != OS_OK)
        {
          return os_typed_res(lres.code, domain, 0u, 0u);
        }
      have_new_lock = true;
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  if (reg->reg.resetting)
    {
      res = os_typed_res(OS_BUSY, domain, 0u, 0u);
      goto out_unlock;
    }

  if (__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      bool need_link;

      dflags = spin_lock_irqsave(&dev->lock);
      if (!__atomic_load_n(&dev->initialized, __ATOMIC_RELAXED) ||
          dev->open_count > 0u ||
          !os_typed_drain_is_idle_locked(&dev->lifecycle_ref) ||
          !os_typed_wq_empty_locked(&dev->close_waiters) ||
          dev->sessions_head != NULL)
        {
          res = os_typed_res(OS_BUSY, domain, 0u, 0u);
          goto out_unlock_dev;
        }

      need_link = !msess_dev_in_reg_locked(&reg->reg, &dev->reg_node);
      if (need_link && reg->reg.next_slot == UINT16_MAX)
        {
          res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
          goto out_unlock_dev;
        }

      if (update_locked_fn != NULL)
        {
          res = os_typed_norm_res(update_locked_fn(dev, ctx), domain);
          if (res.code != OS_OK)
            {
              goto out_unlock_dev;
            }
        }

      if (need_link)
        {
          reg->reg.next_slot = (uint16_t)(reg->reg.next_slot + 1u);
          dev->reg_node.slot = reg->reg.next_slot;
          dev->reg_node.next = reg->reg.head;
          reg->reg.head = &dev->reg_node;
        }

      dev->ops = ops;
      dev->max_sessions = max_sessions;
      __atomic_store_n(&dev->domain, domain, __ATOMIC_RELAXED);
      dev->registered = true;
      goto out_unlock_dev;
    }

  if (!have_new_lock)
    {
      /* Concurrent reset finished between pre-check and lock */
      res = os_typed_res(OS_BUSY, domain, 0u, 0u);
      goto out_unlock;
    }

  if (reg->reg.next_slot == UINT16_MAX)
    {
      res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
      goto out_unlock;
    }

  if (!dev->lock_ready)
    {
      spin_lock_init(&dev->lock);
      dev->lock_ready = true;
    }
  dflags = spin_lock_irqsave(&dev->lock);
  if (update_locked_fn != NULL)
    {
      res = os_typed_norm_res(update_locked_fn(dev, ctx), domain);
      if (res.code != OS_OK)
        {
          goto out_unlock_dev;
        }
    }

  dev->lifecycle_lock = new_lock;
  have_new_lock = false;
  os_typed_drain_init(&dev->lifecycle_ref);
  os_typed_wq_init(&dev->close_waiters);
  dev->sessions_head = NULL;
  dev->ops = ops;
  dev->open_count = 0u;
  dev->max_sessions = max_sessions;
  __atomic_store_n(&dev->domain, domain, __ATOMIC_RELAXED);
  dev->registered = true;

  reg->reg.next_slot = (uint16_t)(reg->reg.next_slot + 1u);
  dev->reg_node.slot = reg->reg.next_slot;
  dev->reg_node.next = reg->reg.head;
  reg->reg.head = &dev->reg_node;

  __atomic_store_n(&dev->initialized, true, __ATOMIC_RELEASE);

out_unlock_dev:
  spin_unlock_irqrestore(&dev->lock, dflags);
out_unlock:
  spin_unlock_irqrestore(&reg->reg.lock, rflags);
  if (have_new_lock)
    {
      os_typed_pi_lock_destroy(&new_lock);
    }
  return res;
}

os_result os_typed_msess_open(os_typed_msess_registry *reg,
                              os_typed_msess_dev *dev,
                              os_typed_msess_node *caller_node,
                              uint32_t *out_handle_u32)
{
  const os_typed_msess_ops *ops;
  os_typed_msess_slot *to_free = NULL;
  os_result res;
  irqstate_t rflags;
  irqstate_t dflags;
  uint8_t domain;
  bool first_open;

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  domain = (dev != NULL)
             ? __atomic_load_n(&dev->domain, __ATOMIC_RELAXED)
             : OS_DOMAIN_CORE;
  if (reg == NULL || dev == NULL || caller_node == NULL ||
      out_handle_u32 == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  /* Step 1: Pre-lock fast check, then pin lifecycle_ref under reg -> dev */
  if (!__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  if (reg->reg.resetting ||
      !__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  dflags = spin_lock_irqsave(&dev->lock);
  domain = __atomic_load_n(&dev->domain, __ATOMIC_RELAXED);
  if (!__atomic_load_n(&dev->initialized, __ATOMIC_RELAXED) ||
      !dev->registered)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  if (!os_typed_drain_try_enter_locked(&dev->lifecycle_ref))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  ops = dev->ops;
  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  /* Step 2: Acquire lifecycle_lock (serialize device open/last-close) */
  res = os_typed_pi_lock_acquire(&dev->lifecycle_lock, OS_DEADLINE_INFINITE,
                                 domain);
  if (res.code != OS_OK)
    {
      os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
      return res;
    }

  /* Step 3: Re-check registered, max_sessions, and optional can_open_locked */
  dflags = spin_lock_irqsave(&dev->lock);
  if (!dev->registered)
    {
      res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
      goto out_unlock;
    }

  if (dev->max_sessions > 0u && dev->open_count >= dev->max_sessions)
    {
      res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
      goto out_unlock;
    }

  if (ops != NULL && ops->can_open_locked != NULL)
    {
      res = os_typed_norm_res(ops->can_open_locked(dev, caller_node), domain);
      if (res.code != OS_OK)
        {
          goto out_unlock;
        }
    }

  first_open = (dev->open_count == 0u);
  spin_unlock_irqrestore(&dev->lock, dflags);

  /* Step 4: Invoke optional on_first_open under lifecycle_lock (no spinlock) */
  if (first_open && ops != NULL && ops->on_first_open != NULL)
    {
      res = os_typed_norm_res(ops->on_first_open(dev, caller_node), domain);
      if (res.code != OS_OK)
        {
          goto out_release_lifecycle;
        }
    }

  /* Step 5: Out-of-lock dynamic slot expansion + same-lock slot claim */
  res = OS_RESULT_OK;
  rflags = spin_lock_irqsave(&reg->reg.lock);
  dflags = spin_lock_irqsave(&dev->lock);
  for (; ; )
    {
      uint32_t new_cap;
      os_typed_msess_slot *new_slots;

      if (!dev->registered || reg->reg.resetting)
        {
          res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
          break;
        }

      if (reg->free_head != 0u)
        {
          uint16_t id = reg->free_head;
          os_typed_msess_slot *sl = &reg->slots[id - 1u];

          reg->free_head = sl->next_free;
          reg->last_gen = os_handle_next_gen(reg->last_gen);
          sl->dev = dev;
          sl->node = caller_node;
          sl->generation = reg->last_gen;
          sl->next_free = 0u;

          os_typed_drain_init(&caller_node->ops);
          caller_node->abort_seq = 0u;
          caller_node->session_id = id;
          caller_node->state = OS_TYPED_MSESS_OPEN;
          caller_node->close_in_progress = false;
          caller_node->next = dev->sessions_head;
          dev->sessions_head = caller_node;
          dev->open_count++;
          reg->total_open++;
          *out_handle_u32 = os_handle_pack(id, reg->last_gen);
          res = OS_RESULT_OK;
          break;
        }

      if (to_free != NULL)
        {
          spin_unlock_irqrestore(&dev->lock, dflags);
          spin_unlock_irqrestore(&reg->reg.lock, rflags);
          os_typed_free(to_free);
          to_free = NULL;
          rflags = spin_lock_irqsave(&reg->reg.lock);
          dflags = spin_lock_irqsave(&dev->lock);
          continue;
        }

      if (reg->slot_cap >= (uint32_t)UINT16_MAX)
        {
          res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
          break;
        }

      new_cap = (reg->slot_cap == 0u)
                  ? 8u
                  : ((reg->slot_cap > (uint32_t)UINT16_MAX / 2u)
                       ? (uint32_t)UINT16_MAX
                       : reg->slot_cap * 2u);
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);

      new_slots = (os_typed_msess_slot *)os_typed_zalloc(
        (size_t)new_cap * sizeof(*new_slots));
      if (new_slots == NULL)
        {
          res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
          goto rollback_unlocked;
        }

      rflags = spin_lock_irqsave(&reg->reg.lock);
      dflags = spin_lock_irqsave(&dev->lock);
      if (!dev->registered || reg->reg.resetting)
        {
          to_free = new_slots;
          res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
          break;
        }

      if (reg->free_head != 0u || reg->slot_cap >= new_cap)
        {
          to_free = new_slots;
        }
      else
        {
          uint32_t old_cap = reg->slot_cap;
          os_typed_msess_slot *old_slots = reg->slots;
          uint32_t i;

          if (old_cap > 0u && old_slots != NULL)
            {
              memcpy(new_slots, old_slots,
                     (size_t)old_cap * sizeof(*new_slots));
            }

          for (i = old_cap + 1u; i <= new_cap; i++)
            {
              new_slots[i - 1u].next_free =
                (i < new_cap) ? (uint16_t)(i + 1u) : 0u;
            }

          reg->slots = new_slots;
          reg->slot_cap = new_cap;
          reg->free_head = (uint16_t)(old_cap + 1u);
          to_free = old_slots;
        }
    }

  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);
  os_typed_free(to_free);

rollback_unlocked:
  if (res.code != OS_OK && first_open && ops != NULL &&
      ops->on_last_close != NULL)
    {
      ops->on_last_close(dev);
    }
  goto out_release_lifecycle;

out_unlock:
  spin_unlock_irqrestore(&dev->lock, dflags);
out_release_lifecycle:
  os_typed_pi_lock_release(&dev->lifecycle_lock);
  os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
  return res;
}

os_result os_typed_msess_acquire_op(os_typed_msess_registry *reg,
                                    uint32_t handle_u32,
                                    uint8_t domain,
                                    bool allow_isr,
                                    bool cancel_on_close,
                                    uint32_t *out_abort_seq,
                                    os_typed_msess_dev **out_dev,
                                    os_typed_msess_node **out_node)
{
  os_typed_msess_dev *dev = NULL;
  os_typed_msess_node *node = NULL;
  irqstate_t rflags = 0u;
  irqstate_t dflags = 0u;

  if (out_abort_seq != NULL)
    {
      *out_abort_seq = 0u;
    }

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (out_node != NULL)
    {
      *out_node = NULL;
    }

  if (reg == NULL || out_dev == NULL || out_node == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!allow_isr && up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!msess_lookup_and_lock(reg, handle_u32, cancel_on_close, &dev, &node,
                             &rflags, &dflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (!dev->registered || node->state == OS_TYPED_MSESS_CLOSING)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(cancel_on_close ? OS_CANCELLED : OS_NOT_FOUND,
                          domain, 0u, 0u);
    }

  if (!os_typed_drain_try_enter_locked(&node->ops))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (out_abort_seq != NULL)
    {
      *out_abort_seq = node->abort_seq;
    }
  *out_dev = dev;
  *out_node = node;
  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);
  return OS_RESULT_OK;
}

void os_typed_msess_release_op(os_typed_msess_dev *dev,
                               os_typed_msess_node *node)
{
  if (dev == NULL || node == NULL)
    {
      return;
    }

  os_typed_drain_leave(&node->ops, &dev->lock);
}

os_result os_typed_msess_abort(os_typed_msess_registry *reg,
                               uint32_t handle_u32,
                               uint8_t domain)
{
  os_typed_msess_dev *dev = NULL;
  os_typed_msess_node *node = NULL;
  os_typed_waiter *wake = NULL;
  void (*on_abort_post)(os_typed_msess_dev *) = NULL;
  bool need_post = false;
  irqstate_t rflags = 0u;
  irqstate_t dflags = 0u;

  if (reg == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!msess_lookup_and_lock(reg, handle_u32, false, &dev, &node,
                             &rflags, &dflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (node->state != OS_TYPED_MSESS_OPEN)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  node->abort_seq++;
  if (dev->ops != NULL)
    {
      on_abort_post = dev->ops->on_abort_post;
      if (dev->ops->on_abort_session_locked != NULL)
        {
          wake = dev->ops->on_abort_session_locked(dev, node, &need_post);
        }
    }

  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  os_typed_wq_post(wake);
  if (need_post && on_abort_post != NULL)
    {
      on_abort_post(dev);
    }

  return OS_RESULT_OK;
}

os_result os_typed_msess_close(os_typed_msess_registry *reg,
                               uint32_t handle_u32,
                               os_deadline deadline,
                               uint8_t domain)
{
  os_typed_msess_dev *dev = NULL;
  os_typed_msess_node *node = NULL;
  const os_typed_msess_ops *ops;
  os_typed_msess_timeout_policy policy;
  os_typed_waiter *wake = NULL;
  os_typed_waiter *cw_ready;
  os_typed_msess_slot *old_slots;
  bool need_post = false;
  bool last_close;
  uint16_t id;
  uint8_t dev_domain;
  irqstate_t rflags = 0u;
  irqstate_t dflags = 0u;
  os_result res;

  if (reg == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  /* Phase 1 (outside lifecycle_lock): O(1) lookup, validate, pin lifecycle_ref */
  if (!msess_lookup_and_lock(reg, handle_u32, false, &dev, &node,
                             &rflags, &dflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  ops = dev->ops;
  policy = (ops != NULL) ? ops->timeout_policy : OS_TYPED_MSESS_KEEP_CLOSING;
  dev_domain = __atomic_load_n(&dev->domain, __ATOMIC_RELAXED);

  if (node->close_in_progress ||
      (node->state != OS_TYPED_MSESS_OPEN &&
       !(policy == OS_TYPED_MSESS_KEEP_CLOSING &&
         node->state == OS_TYPED_MSESS_CLOSING)))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_NOT_FOUND, dev_domain, 0u, 0u);
    }

  if (ops != NULL && ops->can_close_locked != NULL)
    {
      res = os_typed_norm_res(ops->can_close_locked(dev, node), dev_domain);
      if (res.code != OS_OK)
        {
          spin_unlock_irqrestore(&dev->lock, dflags);
          spin_unlock_irqrestore(&reg->reg.lock, rflags);
          return res;
        }
    }

  if (!os_typed_drain_try_enter_locked(&dev->lifecycle_ref))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, dev_domain, 0u, 0u);
    }

  id = node->session_id;
  node->state = OS_TYPED_MSESS_CLOSING;
  node->close_in_progress = true;
  node->abort_seq++;
  if (ops != NULL && ops->on_abort_session_locked != NULL)
    {
      wake = ops->on_abort_session_locked(dev, node, &need_post);
    }

  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  os_typed_wq_post(wake);
  if (need_post && ops != NULL && ops->on_abort_post != NULL)
    {
      ops->on_abort_post(dev);
    }

  /* Phase 2 (strictly outside lifecycle_lock): wait for in-flight ops */
  dflags = spin_lock_irqsave(&dev->lock);
  res = os_typed_drain_wait_deadline_locked(&node->ops, &dev->lock, &dflags,
                                            deadline, dev_domain);
  spin_unlock_irqrestore(&dev->lock, dflags);
  if (res.code != OS_OK)
    {
      msess_close_rollback(dev, node, policy);
      return res;
    }

  /* Phase 3: Acquire lifecycle_lock, unlink session, reclaim slots, free node */
  res = os_typed_pi_lock_acquire(&dev->lifecycle_lock, deadline, dev_domain);
  if (res.code != OS_OK)
    {
      msess_close_rollback(dev, node, policy);
      return res;
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  dflags = spin_lock_irqsave(&dev->lock);
  msess_unlink_node_locked(dev, node);
  msess_release_slot_locked(reg, id, node);
  if (dev->open_count > 0u)
    {
      dev->open_count--;
    }
  last_close = (dev->open_count == 0u);
  old_slots = msess_reclaim_slots_if_empty_locked(reg);
  node->close_in_progress = false;
  cw_ready = os_typed_wq_harvest_all_locked(&dev->close_waiters,
                                            OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  os_typed_wq_post(cw_ready);
  os_typed_free(old_slots);

  if (last_close && ops != NULL && ops->on_last_close != NULL)
    {
      ops->on_last_close(dev);
    }

  os_typed_pi_lock_release(&dev->lifecycle_lock);

  /* Free node strictly BEFORE releasing lifecycle_ref so family_reset
   * Phase C returns with zero transiently live session allocations.
   */
  os_typed_free(node);
  os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
  return OS_RESULT_OK;
}

void os_typed_msess_family_reset(os_typed_msess_registry *reg)
{
  os_typed_reg_node *head;
  os_typed_reg_node *cur;
  os_typed_msess_slot *old_slots = NULL;
  os_typed_waiter *reset_ready;
  irqstate_t rflags;

  if (reg == NULL || up_interrupt_context())
    {
      return;
    }

  /* Serialize resets; resetting stays true across Pass 1 + Pass 2 */
  rflags = spin_lock_irqsave(&reg->reg.lock);
  if (reg->reg.resetting)
    {
      os_typed_wq_wait_force_locked(&reg->reg.reset_waiters, &reg->reg.lock,
                                    &rflags, 0u,
                                    os_typed_reg_is_resetting_locked, 0u);
    }

  reg->reg.resetting = true;
  head = reg->reg.head;
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  /* Pass 1a: Mark every device unregistered and abort all active sessions */
  for (cur = head; cur != NULL; cur = cur->next)
    {
      os_typed_msess_dev *dev =
        OS_CONTAINER_OF(cur, os_typed_msess_dev, reg_node);
      const os_typed_msess_ops *ops;
      os_typed_waiter *ready = NULL;
      os_typed_waiter **ready_tail = &ready;
      os_typed_msess_node *s;
      uint32_t post_count = 0u;
      uint32_t k;
      irqstate_t dflags;

      dflags = spin_lock_irqsave(&dev->lock);
      dev->registered = false;
      ops = dev->ops;
      for (s = dev->sessions_head; s != NULL; s = s->next)
        {
          bool need_post = false;
          s->state = OS_TYPED_MSESS_CLOSING;
          s->abort_seq++;
          if (ops != NULL && ops->on_abort_session_locked != NULL)
            {
              os_typed_wq_splice(
                &ready_tail,
                ops->on_abort_session_locked(dev, s, &need_post));
              if (need_post)
                {
                  post_count++;
                }
            }
        }
      spin_unlock_irqrestore(&dev->lock, dflags);

      os_typed_wq_post(ready);
      if (ops != NULL && ops->on_abort_post != NULL)
        {
          for (k = 0u; k < post_count; k++)
            {
              ops->on_abort_post(dev);
            }
        }
    }

  /* Pass 1b: Optional per-device drain while reg->reg.head stays visible */
  for (cur = head; cur != NULL; cur = cur->next)
    {
      os_typed_msess_dev *dev =
        OS_CONTAINER_OF(cur, os_typed_msess_dev, reg_node);
      if (dev->ops != NULL && dev->ops->on_reset_pass1_drain != NULL)
        {
          dev->ops->on_reset_pass1_drain(dev);
        }
    }

  /* Pass 2: Unlink devices while keeping reg->reg.resetting = true */
  rflags = spin_lock_irqsave(&reg->reg.lock);
  head = reg->reg.head;
  reg->reg.head = NULL;
  reg->reg.next_slot = 0u;
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  while (head != NULL)
    {
      os_typed_reg_node *next = head->next;
      os_typed_msess_dev *dev =
        OS_CONTAINER_OF(head, os_typed_msess_dev, reg_node);
      const os_typed_msess_ops *ops = dev->ops;
      os_typed_msess_node *stolen;
      irqstate_t dflags;

      head->next = NULL;
      head->slot = 0u;

      /* Phase B: Strictly drain close_in_progress BEFORE ops.count,
       * rescanning from sessions_head after every unlock.
       */
      dflags = spin_lock_irqsave(&dev->lock);
      for (; ; )
        {
          os_typed_msess_node *busy_ops = NULL;
          os_typed_msess_node *s;
          bool any_closing = false;

          for (s = dev->sessions_head; s != NULL; s = s->next)
            {
              if (s->close_in_progress)
                {
                  any_closing = true;
                  break;
                }
              if (busy_ops == NULL && s->ops.count > 0u)
                {
                  busy_ops = s;
                }
            }

          if (any_closing)
            {
              os_typed_wq_wait_force_locked(&dev->close_waiters, &dev->lock,
                                            &dflags, 0u,
                                            msess_any_close_in_progress_locked,
                                            0u);
              continue;
            }

          if (busy_ops != NULL)
            {
              os_typed_drain_wait_locked(&busy_ops->ops, &dev->lock, &dflags);
              continue;
            }

          break;
        }

      /* Phase C: Publish initialized=false (RELEASE), drain lifecycle_ref */
      __atomic_store_n(&dev->initialized, false, __ATOMIC_RELEASE);
      os_typed_drain_wait_locked(&dev->lifecycle_ref, &dev->lock, &dflags);
      spin_unlock_irqrestore(&dev->lock, dflags);

      os_typed_pi_lock_acquire_force(&dev->lifecycle_lock);
      if (dev->open_count > 0u && ops != NULL && ops->on_last_close != NULL)
        {
          ops->on_last_close(dev);
        }

      rflags = spin_lock_irqsave(&reg->reg.lock);
      dflags = spin_lock_irqsave(&dev->lock);
      stolen = dev->sessions_head;
      dev->sessions_head = NULL;
      dev->open_count = 0u;
      {
        os_typed_msess_node *s = stolen;
        while (s != NULL)
          {
            msess_release_slot_locked(reg, s->session_id, s);
            s = s->next;
          }
      }
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);

      while (stolen != NULL)
        {
          os_typed_msess_node *snext = stolen->next;
          stolen->next = NULL;
          os_typed_free(stolen);
          stolen = snext;
        }

      os_typed_pi_lock_release(&dev->lifecycle_lock);

      if (ops != NULL && ops->on_reset_destroy != NULL)
        {
          ops->on_reset_destroy(dev);
        }

      os_typed_pi_lock_destroy(&dev->lifecycle_lock);
      head = next;
    }

  /* Finalize: reclaim slot array if empty and release resetting barrier */
  rflags = spin_lock_irqsave(&reg->reg.lock);
  if (reg->reg.head == NULL)
    {
      old_slots = msess_reclaim_slots_if_empty_locked(reg);
    }
  reg->reg.resetting = false;
  reset_ready = os_typed_wq_harvest_all_locked(&reg->reg.reset_waiters,
                                               OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  os_typed_free(old_slots);
  os_typed_wq_post(reset_ready);
}
