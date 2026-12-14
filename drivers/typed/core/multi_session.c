#include <nuttx/config.h>

#include <drivers/typed/core/multi_session.h>
#include <string.h>

bool os_typed_msess_is_quarantined(const os_typed_msess_dev *dev)
{
  return dev != NULL && __atomic_load_n(&dev->hw_quarantined, __ATOMIC_ACQUIRE);
}

void os_typed_msess_set_quarantined(os_typed_msess_dev *dev, bool quarantined)
{
  if (dev != NULL)
    {
      __atomic_store_n(&dev->hw_quarantined, quarantined, __ATOMIC_RELEASE);
    }
}

bool os_typed_msess_is_aborted_locked(const os_typed_msess_node *node,
                                      uint32_t start_abort_seq)
{
  return node == NULL ||
         node->state == OS_TYPED_MSESS_CLOSING ||
         node->abort_seq != start_abort_seq;
}

static uint8_t msess_dev_domain(const os_typed_msess_dev *dev,
                                uint8_t fallback)
{
  uint8_t d = (dev != NULL)
                ? __atomic_load_n(&dev->domain, __ATOMIC_RELAXED)
                : 0u;
  return d != 0u ? d : (fallback != 0u ? fallback : OS_DOMAIN_CORE);
}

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

static void msess_link_device_locked(os_typed_msess_registry *reg,
                                     os_typed_msess_dev *dev)
{
  reg->reg.next_slot = (uint16_t)(reg->reg.next_slot + 1u);
  dev->reg_node.slot = reg->reg.next_slot;
  dev->reg_node.next = reg->reg.head;
  reg->reg.head = &dev->reg_node;
}

static bool msess_dev_is_busy_locked(const os_typed_msess_dev *dev)
{
  return dev->open_count > 0u ||
         !os_typed_drain_is_idle_locked(&dev->lifecycle_ref) ||
         !os_typed_wq_empty_locked(&dev->close_waiters) ||
         dev->sessions_head != NULL;
}

static void msess_abort_initing(os_typed_msess_registry *reg,
                                os_typed_msess_dev *dev)
{
  irqstate_t rflags = spin_lock_irqsave(&reg->reg.lock);
  os_typed_waiter *wake;

  __atomic_store_n(&dev->slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                   __ATOMIC_RELEASE);
  wake = os_typed_drain_leave_locked(&reg->reg.initing_ref);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);
  os_typed_drain_post(wake);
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

bool os_typed_msess_lookup_and_lock(os_typed_msess_registry *reg,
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

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (out_node != NULL)
    {
      *out_node = NULL;
    }

  if (reg == NULL || out_dev == NULL || out_node == NULL ||
      out_rflags == NULL || out_dflags == NULL ||
      !os_handle_unpack(handle_u32, &id, &gen) || id == 0u)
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
  if (!os_typed_dev_is_ready_acq(&dev->slot_state))
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return false;
    }

  dflags = spin_lock_irqsave(&dev->lock);
  if (__atomic_load_n(&dev->slot_state, __ATOMIC_RELAXED) !=
        (uint8_t)OS_TYPED_SLOT_READY ||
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
  const os_typed_msess_ops *sess_ops,
  uint32_t max_sessions,
  uint8_t domain,
  const os_typed_msess_reg_ops *reg_ops,
  os_typed_cb_ctx *ctx)
{
  os_typed_waiter *wake;
  os_result res;
  irqstate_t rflags;
  irqstate_t dflags;
  uint8_t state;

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (reg == NULL || dev == NULL || reg_ops == NULL ||
      reg_ops->apply_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  if (reg->reg.resetting)
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  state = __atomic_load_n(&dev->slot_state, __ATOMIC_RELAXED);
  if (state == (uint8_t)OS_TYPED_SLOT_INITING)
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (state == (uint8_t)OS_TYPED_SLOT_READY)
    {
      dflags = spin_lock_irqsave(&dev->lock);
      if (os_typed_msess_is_quarantined(dev) ||
          msess_dev_is_busy_locked(dev) ||
          (reg_ops->is_busy_locked != NULL &&
           reg_ops->is_busy_locked(dev, ctx)))
        {
          spin_unlock_irqrestore(&dev->lock, dflags);
          spin_unlock_irqrestore(&reg->reg.lock, rflags);
          return os_typed_res(OS_BUSY, domain, 0u, 0u);
        }

      res = os_typed_norm_res(reg_ops->apply_locked(dev, ctx, true), domain);
      if (res.code == OS_OK)
        {
          dev->ops = sess_ops;
          dev->max_sessions = max_sessions;
          __atomic_store_n(&dev->domain, domain, __ATOMIC_RELAXED);
          dev->registered = true;
        }
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return res;
    }

  if (os_typed_msess_is_quarantined(dev))
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (reg->reg.next_slot == UINT16_MAX)
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  if (!dev->lock_ready)
    {
      spin_lock_init(&dev->lock);
      dev->lock_ready = true;
    }

  dflags = spin_lock_irqsave(&dev->lock);
  if (msess_dev_is_busy_locked(dev))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  dev->registered = false;
  spin_unlock_irqrestore(&dev->lock, dflags);

  if (!os_typed_drain_try_enter_locked(&reg->reg.initing_ref))
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  __atomic_store_n(&dev->slot_state, (uint8_t)OS_TYPED_SLOT_INITING,
                   __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  res = os_typed_pi_lock_init(&dev->lifecycle_lock);
  if (res.code != OS_OK)
    {
      msess_abort_initing(reg, dev);
      return os_typed_res(res.code, domain, 0u, 0u);
    }

  if (reg_ops->init_inplace != NULL)
    {
      res = os_typed_norm_res(reg_ops->init_inplace(dev, ctx), domain);
      if (res.code != OS_OK)
        {
          if (res.domain == OS_DOMAIN_CORE && domain != 0u)
            {
              res.domain = domain;
            }

          os_typed_pi_lock_destroy(&dev->lifecycle_lock);
          msess_abort_initing(reg, dev);
          return res;
        }
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  dflags = spin_lock_irqsave(&dev->lock);
  if (reg->reg.resetting)
    {
      res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }
  else if (os_typed_msess_is_quarantined(dev))
    {
      res = os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  else if (reg->reg.next_slot == UINT16_MAX)
    {
      res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }
  else
    {
      res = os_typed_norm_res(reg_ops->apply_locked(dev, ctx, false), domain);
    }

  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      if (reg_ops->destroy_inplace != NULL)
        {
          reg_ops->destroy_inplace(dev, ctx);
        }
      os_typed_pi_lock_destroy(&dev->lifecycle_lock);
      msess_abort_initing(reg, dev);
      return res;
    }

  os_typed_drain_init(&dev->lifecycle_ref);
  os_typed_wq_init(&dev->close_waiters);
  dev->sessions_head = NULL;
  dev->ops = sess_ops;
  dev->open_count = 0u;
  dev->max_sessions = max_sessions;
  __atomic_store_n(&dev->domain, domain, __ATOMIC_RELAXED);
  dev->registered = true;
  msess_link_device_locked(reg, dev);
  __atomic_store_n(&dev->slot_state, (uint8_t)OS_TYPED_SLOT_READY,
                   __ATOMIC_RELEASE);
  wake = os_typed_drain_leave_locked(&reg->reg.initing_ref);
  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);
  os_typed_drain_post(wake);
  return OS_RESULT_OK;
}

static os_result msess_run_first_open(os_typed_msess_dev *dev,
                                      const os_typed_msess_ops *ops,
                                      os_typed_msess_node *caller_node,
                                      uint8_t domain,
                                      bool *out_first_open)
{
  irqstate_t dflags;
  os_result res;
  bool first_open;

  dflags = spin_lock_irqsave(&dev->lock);
  if (!dev->registered)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  if (os_typed_msess_is_quarantined(dev))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (dev->max_sessions > 0u && dev->open_count >= dev->max_sessions)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  if (ops != NULL && ops->can_open_locked != NULL)
    {
      res = os_typed_norm_res(ops->can_open_locked(dev, caller_node), domain);
      if (res.code != OS_OK)
        {
          spin_unlock_irqrestore(&dev->lock, dflags);
          return res;
        }
    }

  first_open = (dev->open_count == 0u);
  spin_unlock_irqrestore(&dev->lock, dflags);

  *out_first_open = first_open;
  if (first_open && ops != NULL && ops->on_first_open != NULL)
    {
      return os_typed_norm_res(ops->on_first_open(dev, caller_node), domain);
    }

  return OS_RESULT_OK;
}

static os_result msess_alloc_and_attach_slot(os_typed_msess_registry *reg,
                                             os_typed_msess_dev *dev,
                                             os_typed_msess_node *caller_node,
                                             uint8_t domain,
                                             uint32_t *out_handle_u32)
{
  os_typed_msess_slot *to_free = NULL;
  irqstate_t rflags;
  irqstate_t dflags;
  os_result res = OS_RESULT_OK;

  rflags = spin_lock_irqsave(&reg->reg.lock);
  dflags = spin_lock_irqsave(&dev->lock);
  for (;;)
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
          reg->reg.last_gen = os_handle_next_gen(reg->reg.last_gen);
          sl->dev = dev;
          sl->node = caller_node;
          sl->generation = reg->reg.last_gen;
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
          *out_handle_u32 = os_handle_pack(id, reg->reg.last_gen);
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
          return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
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
  return res;
}

os_result os_typed_msess_open(os_typed_msess_registry *reg,
                              os_typed_msess_dev *dev,
                              os_typed_msess_node *caller_node,
                              uint32_t *out_handle_u32)
{
  const os_typed_msess_ops *ops;
  os_result res;
  irqstate_t rflags;
  irqstate_t dflags;
  uint8_t domain;
  bool first_open = false;

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  domain = msess_dev_domain(dev, OS_DOMAIN_CORE);
  if (reg == NULL || dev == NULL || caller_node == NULL ||
      out_handle_u32 == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_typed_dev_is_ready_acq(&dev->slot_state))
    {
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->reg.lock);
  domain = msess_dev_domain(dev, OS_DOMAIN_CORE);
  if (reg->reg.resetting || !os_typed_dev_is_ready_acq(&dev->slot_state))
    {
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  dflags = spin_lock_irqsave(&dev->lock);
  domain = msess_dev_domain(dev, OS_DOMAIN_CORE);
  if (__atomic_load_n(&dev->slot_state, __ATOMIC_RELAXED) !=
        (uint8_t)OS_TYPED_SLOT_READY ||
      !dev->registered)
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  if (os_typed_msess_is_quarantined(dev))
    {
      spin_unlock_irqrestore(&dev->lock, dflags);
      spin_unlock_irqrestore(&reg->reg.lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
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

  res = os_typed_pi_lock_acquire(&dev->lifecycle_lock, OS_DEADLINE_INFINITE,
                                 domain);
  if (res.code != OS_OK)
    {
      os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
      return res;
    }

  res = msess_run_first_open(dev, ops, caller_node, domain, &first_open);
  if (res.code == OS_OK)
    {
      res = msess_alloc_and_attach_slot(reg, dev, caller_node, domain,
                                        out_handle_u32);
      if (res.code != OS_OK && first_open && ops != NULL &&
          ops->on_last_close != NULL)
        {
          ops->on_last_close(dev);
        }
    }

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

  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_typed_msess_lookup_and_lock(reg, handle_u32, cancel_on_close,
                                      &dev, &node, &rflags, &dflags))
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

  if (!os_typed_msess_lookup_and_lock(reg, handle_u32, false, &dev, &node,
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

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  /* Phase 1 (outside lifecycle_lock): O(1) lookup, validate, pin lifecycle_ref */
  if (!os_typed_msess_lookup_and_lock(reg, handle_u32, false, &dev, &node,
                                      &rflags, &dflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  ops = dev->ops;
  policy = (ops != NULL) ? ops->timeout_policy : OS_TYPED_MSESS_KEEP_CLOSING;
  dev_domain = msess_dev_domain(dev, domain);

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
      if (res.code == OS_BUSY && deadline.monotonic_ns == 0u)
        {
          res = os_typed_res(OS_TIMEOUT, dev_domain, 0u, 0u);
        }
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

static void msess_reset_device(os_typed_msess_registry *reg,
                               os_typed_msess_dev *dev)
{
  const os_typed_msess_ops *ops = dev->ops;
  os_typed_msess_node *stolen;
  irqstate_t rflags;
  irqstate_t dflags;

  /* Phase B: Strictly drain close_in_progress BEFORE ops.count,
   * rescanning from sessions_head after every unlock.
   */
  dflags = spin_lock_irqsave(&dev->lock);
  for (;;)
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

  /* Phase C: Early LIFO seal (reg.lock -> dev.lock -> EMPTY), then drain
   * lifecycle_ref under dev.lock.
   */
  spin_unlock_irqrestore(&dev->lock, dflags);
  rflags = spin_lock_irqsave(&reg->reg.lock);
  dflags = spin_lock_irqsave(&dev->lock);
  __atomic_store_n(&dev->slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                   __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&dev->lock, dflags);
  spin_unlock_irqrestore(&reg->reg.lock, rflags);

  dflags = spin_lock_irqsave(&dev->lock);
  os_typed_drain_wait_locked(&dev->lifecycle_ref, &dev->lock, &dflags);
  spin_unlock_irqrestore(&dev->lock, dflags);

  os_typed_pi_lock_acquire_force(&dev->lifecycle_lock);
  if (ops != NULL && ops->on_last_close != NULL &&
      (dev->open_count > 0u ||
       os_typed_msess_is_quarantined(dev) ||
       (ops->needs_reset_close != NULL && ops->needs_reset_close(dev))))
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
}

void os_typed_msess_family_reset(os_typed_msess_registry *reg)
{
  os_typed_reg_node *head;
  os_typed_reg_node *cur;
  os_typed_msess_slot *old_slots = NULL;
  os_typed_waiter *reset_ready;
  irqstate_t rflags;

  if (reg == NULL || os_typed_in_bad_thread_context())
    {
      return;
    }

  /* Serialize resets; drain INITING threads before reading head */
  rflags = spin_lock_irqsave(&reg->reg.lock);
  while (reg->reg.resetting)
    {
      os_typed_wq_wait_force_locked(&reg->reg.reset_waiters, &reg->reg.lock,
                                    &rflags, 0u,
                                    os_typed_reg_is_resetting_locked, 0u);
    }

  reg->reg.resetting = true;
  os_typed_drain_wait_locked(&reg->reg.initing_ref, &reg->reg.lock, &rflags);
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
      head->next = NULL;
      head->slot = 0u;
      msess_reset_device(reg,
                         OS_CONTAINER_OF(head, os_typed_msess_dev, reg_node));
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

static os_result sliced_fail_locked(os_typed_msess_dev *msess,
                                    const os_typed_sliced_msess_ops *ops,
                                    os_result res,
                                    irqstate_t dflags)
{
  if (ops->on_error_locked != NULL)
    {
      ops->on_error_locked(msess, res.code);
    }

  spin_unlock_irqrestore(&msess->lock, dflags);
  return res;
}

os_result os_typed_sliced_msess_run(os_typed_msess_dev *msess,
                                    os_typed_msess_node *node,
                                    uint32_t start_abort_seq,
                                    uint8_t domain,
                                    os_deadline deadline,
                                    const os_typed_sliced_msess_ops *ops,
                                    os_typed_cb_ctx *ctx)
{
  os_typed_pi_lock *hw_lock;

  if (msess == NULL || node == NULL || ops == NULL ||
      ops->get_hw_lock == NULL || ops->step_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  hw_lock = ops->get_hw_lock(msess);
  if (hw_lock == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  for (;;)
    {
      irqstate_t dflags;
      os_result res;
      bool done = false;

      dflags = spin_lock_irqsave(&msess->lock);
      if (!msess->registered ||
          os_typed_msess_is_aborted_locked(node, start_abort_seq))
        {
          return sliced_fail_locked(
            msess, ops, os_typed_res(OS_CANCELLED, domain, 0u, 0u), dflags);
        }

      if (deadline.monotonic_ns != 0u && os_typed_deadline_expired(deadline))
        {
          return sliced_fail_locked(
            msess, ops, os_typed_res(OS_TIMEOUT, domain, 0u, 0u), dflags);
        }
      spin_unlock_irqrestore(&msess->lock, dflags);

      res = os_typed_pi_lock_acquire(hw_lock, deadline, domain);
      if (res.code != OS_OK)
        {
          dflags = spin_lock_irqsave(&msess->lock);
          if (!msess->registered ||
              os_typed_msess_is_aborted_locked(node, start_abort_seq))
            {
              res = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
            }
          return sliced_fail_locked(msess, ops, res, dflags);
        }

      dflags = spin_lock_irqsave(&msess->lock);
      if (!msess->registered ||
          os_typed_msess_is_aborted_locked(node, start_abort_seq))
        {
          res = sliced_fail_locked(
            msess, ops, os_typed_res(OS_CANCELLED, domain, 0u, 0u), dflags);
          os_typed_pi_lock_release(hw_lock);
          return res;
        }
      spin_unlock_irqrestore(&msess->lock, dflags);

      res = os_typed_norm_res(
        ops->step_locked(msess, node, ctx, deadline, &done), domain);
      os_typed_pi_lock_release(hw_lock);
      if (res.code != OS_OK || done)
        {
          return res;
        }
    }
}

typedef struct msess_gate_check_ctx
{
  os_typed_cb_ctx              base;
  os_typed_msess_gate_check_fn extra_check_locked;
  uint32_t                     start_abort_seq;
  uint8_t                      domain;
} msess_gate_check_ctx;

static os_result msess_gate_check_locked(os_typed_fifo_gate *gate,
                                         uintptr_t tag,
                                         os_typed_cb_ctx *ctx,
                                         bool post_grant)
{
  os_typed_msess_gate *g = OS_CONTAINER_OF(gate, os_typed_msess_gate, gate);
  os_typed_msess_node *node = (os_typed_msess_node *)tag;
  const msess_gate_check_ctx *gc =
    OS_CONTAINER_OF(ctx, const msess_gate_check_ctx, base);

  if (!g->msess.registered ||
      os_typed_msess_is_aborted_locked(node, gc->start_abort_seq))
    {
      return os_typed_res(OS_CANCELLED, gc->domain, 0u, 0u);
    }

  if (gc->extra_check_locked != NULL)
    {
      return gc->extra_check_locked(g, node, post_grant);
    }

  return OS_RESULT_OK;
}

os_result os_typed_msess_gate_acquire(
  os_typed_msess_gate *g,
  os_typed_msess_node *node,
  uint32_t start_abort_seq,
  os_deadline deadline,
  uint8_t domain,
  os_typed_msess_gate_check_fn extra_check_locked)
{
  msess_gate_check_ctx gc;

  if (g == NULL || node == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  gc.base._tag = 0u;
  gc.extra_check_locked = extra_check_locked;
  gc.start_abort_seq = start_abort_seq;
  gc.domain = domain;
  return os_typed_fifo_gate_acquire_ctx(&g->gate, &g->msess.lock,
                                        (uintptr_t)node, deadline, domain,
                                        msess_gate_check_locked, &gc.base);
}

void os_typed_msess_gate_release(os_typed_msess_gate *g)
{
  if (g == NULL)
    {
      return;
    }

  os_typed_fifo_gate_release(&g->gate, &g->msess.lock);
}

os_typed_waiter *os_typed_msess_gate_abort_session_locked(
  os_typed_msess_gate *g,
  os_typed_msess_node *node,
  bool *out_was_owner)
{
  if (out_was_owner != NULL)
    {
      *out_was_owner = false;
    }

  if (g == NULL || node == NULL)
    {
      return NULL;
    }

  if (out_was_owner != NULL && g->gate.locked &&
      g->gate.owner_tag == (uintptr_t)node)
    {
      *out_was_owner = true;
    }

  return os_typed_fifo_gate_abort_tag_locked(&g->gate, (uintptr_t)node, true,
                                             OS_TYPED_WAIT_CANCELLED);
}
