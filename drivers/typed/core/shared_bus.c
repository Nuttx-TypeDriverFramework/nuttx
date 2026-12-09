#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/shared_bus.h>

_Static_assert(offsetof(os_typed_shared_bus, msess) == 0u,
               "os_typed_shared_bus.msess must be the first member");
_Static_assert(sizeof(os_typed_shared_bus) <= 192u,
               "os_typed_shared_bus must fit inside i2c sync_storage[24] (192 B)");

static inline uint8_t sb_domain_load(const os_typed_shared_bus *bus)
{
  return (bus != NULL)
           ? __atomic_load_n(&bus->msess.domain, __ATOMIC_RELAXED)
           : OS_DOMAIN_CORE;
}

static os_result sb_on_first_open(os_typed_msess_dev *dev,
                                  os_typed_msess_node *first_node)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);

  if (bus->bus_ops == NULL || bus->bus_ops->on_first_open == NULL)
    {
      return OS_RESULT_OK;
    }

  /* multi_session.c Step 5 always re-checks dev->registered / reg->resetting
   * after on_first_open returns and invokes on_last_close on failure.
   */
  return bus->bus_ops->on_first_open(bus, first_node);
}

static void sb_on_last_close(os_typed_msess_dev *dev)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);

  if (bus->bus_ops != NULL && bus->bus_ops->on_last_close != NULL)
    {
      bus->bus_ops->on_last_close(bus);
    }
}

static os_result sb_can_open_locked(os_typed_msess_dev *dev,
                                    const os_typed_msess_node *cand)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);

  if (bus->bus_ops != NULL && bus->bus_ops->can_open_locked != NULL)
    {
      return bus->bus_ops->can_open_locked(bus, cand);
    }

  return OS_RESULT_OK;
}

static os_typed_waiter *sb_on_abort_session_locked(os_typed_msess_dev *dev,
                                                   os_typed_msess_node *node,
                                                   bool *out_need_post)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);
  os_typed_waiter *wake;

  if (out_need_post != NULL)
    {
      *out_need_post = false;
    }

  wake = os_typed_fifo_gate_abort_tag_locked(&bus->gate, (uintptr_t)node, true,
                                             OS_TYPED_WAIT_CANCELLED);

  if (bus->gate.locked && bus->gate.owner_tag == (uintptr_t)node)
    {
      __atomic_store_n(&bus->poll_abort, true, __ATOMIC_RELEASE);
      if (bus->xfer_active && out_need_post != NULL &&
          os_typed_drain_try_enter_locked(&dev->lifecycle_ref))
        {
          *out_need_post = true;
        }
    }

  return wake;
}

static void sb_on_abort_post(os_typed_msess_dev *dev)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);

  (void)nxsem_post(&bus->xfer_done_sem);
  os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
}

static void sb_on_reset_destroy(os_typed_msess_dev *dev)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);

  if (bus->bus_ops != NULL && bus->bus_ops->on_reset_destroy != NULL)
    {
      bus->bus_ops->on_reset_destroy(bus);
    }

  (void)nxsem_destroy(&bus->xfer_done_sem);
  os_typed_fifo_gate_init(&bus->gate);
  bus->xfer_active = false;
  bus->xfer_status = OS_RESULT_OK;
  __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
}

static const os_typed_msess_ops g_shared_bus_msess_ops =
{
  .on_first_open           = sb_on_first_open,
  .on_last_close           = sb_on_last_close,
  .can_open_locked         = sb_can_open_locked,
  .can_close_locked        = NULL,
  .on_abort_session_locked = sb_on_abort_session_locked,
  .on_abort_post           = sb_on_abort_post,
  .on_reset_pass1_drain    = NULL,
  .on_reset_destroy        = sb_on_reset_destroy,
  .timeout_policy          = OS_TYPED_MSESS_ROLLBACK
};

static os_result sb_gate_check_locked(os_typed_fifo_gate *gate,
                                      uintptr_t tag,
                                      uint32_t check_arg,
                                      bool post_grant)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(gate, os_typed_shared_bus, gate);
  const os_typed_msess_node *sess = (const os_typed_msess_node *)tag;

  if (!bus->msess.registered ||
      os_typed_msess_is_aborted_locked(sess, check_arg))
    {
      return os_typed_res(OS_CANCELLED, bus->msess.domain, 0u, 0u);
    }

  if (post_grant)
    {
      __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
    }

  return OS_RESULT_OK;
}

typedef struct sb_reg_ctx
{
  os_typed_msess_reg_ctx         base;
  const os_typed_shared_bus_ops *bus_ops;
  os_typed_msess_update_fn       inner_fn;
  os_typed_msess_reg_ctx        *inner_ctx;
  sem_t                          xfer_done_sem;
  bool                           have_sem;
  bool                           sem_consumed;
} sb_reg_ctx;

static os_result sb_apply_register_locked(os_typed_msess_dev *dev,
                                          os_typed_msess_reg_ctx *ctx)
{
  sb_reg_ctx *sc = OS_CONTAINER_OF(ctx, sb_reg_ctx, base);
  os_typed_shared_bus *bus = OS_CONTAINER_OF(dev, os_typed_shared_bus, msess);
  bool is_fresh = !__atomic_load_n(&dev->initialized, __ATOMIC_RELAXED);

  if (is_fresh && !sc->have_sem)
    {
      return os_typed_res(OS_BUSY, 0u, 0u, 0u);
    }

  if (sc->inner_fn != NULL)
    {
      os_result res = sc->inner_fn(dev, sc->inner_ctx);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  if (is_fresh)
    {
      os_typed_fifo_gate_init(&bus->gate);
      bus->xfer_done_sem = sc->xfer_done_sem;
      bus->xfer_status = OS_RESULT_OK;
      bus->xfer_active = false;
      __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
      sc->sem_consumed = true;
    }

  bus->bus_ops = sc->bus_ops;
  return OS_RESULT_OK;
}

os_result os_typed_shared_bus_register_or_update(
  os_typed_msess_registry *reg,
  os_typed_shared_bus *bus,
  const os_typed_shared_bus_ops *bus_ops,
  uint32_t max_sessions,
  uint8_t domain,
  os_typed_msess_update_fn update_locked_fn,
  os_typed_msess_reg_ctx *ctx)
{
  sb_reg_ctx sc;
  os_result res;

  if (reg == NULL || bus == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  sc.base._tag = 0u;
  sc.bus_ops = bus_ops;
  sc.inner_fn = update_locked_fn;
  sc.inner_ctx = ctx;
  sc.have_sem = false;
  sc.sem_consumed = false;

  if (!__atomic_load_n(&bus->msess.initialized, __ATOMIC_ACQUIRE))
    {
      if (nxsem_init(&sc.xfer_done_sem, 0, 0) != 0)
        {
          return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
        }
      (void)nxsem_set_protocol(&sc.xfer_done_sem, SEM_PRIO_NONE);
      sc.have_sem = true;
    }

  res = os_typed_msess_register_or_update(reg, &bus->msess,
                                          &g_shared_bus_msess_ops,
                                          max_sessions, domain,
                                          sb_apply_register_locked, &sc.base);
  if (sc.have_sem && !sc.sem_consumed)
    {
      (void)nxsem_destroy(&sc.xfer_done_sem);
    }

  return res;
}

os_result os_typed_shared_bus_acquire_gate(os_typed_shared_bus *bus,
                                           os_typed_msess_node *sess,
                                           uint32_t start_abort_seq,
                                           os_deadline deadline,
                                           uint8_t domain)
{
  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  return os_typed_fifo_gate_acquire(&bus->gate, &bus->msess.lock,
                                    (uintptr_t)sess, start_abort_seq,
                                    deadline, domain, sb_gate_check_locked);
}

void os_typed_shared_bus_release_gate(os_typed_shared_bus *bus)
{
  if (bus == NULL)
    {
      return;
    }

  os_typed_fifo_gate_release(&bus->gate, &bus->msess.lock);
}

os_result os_typed_shared_bus_begin_step(os_typed_shared_bus *bus,
                                         os_typed_msess_node *sess,
                                         uint32_t start_abort_seq)
{
  irqstate_t flags;
  uint8_t domain = sb_domain_load(bus);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  os_typed_sem_drain(&bus->xfer_done_sem);

  flags = spin_lock_irqsave(&bus->msess.lock);
  if (!bus->msess.registered ||
      os_typed_msess_is_aborted_locked(sess, start_abort_seq))
    {
      spin_unlock_irqrestore(&bus->msess.lock, flags);
      return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
  bus->xfer_active = true;
  bus->xfer_status = OS_RESULT_OK;
  spin_unlock_irqrestore(&bus->msess.lock, flags);
  return OS_RESULT_OK;
}

void os_typed_shared_bus_cancel_step(os_typed_shared_bus *bus)
{
  irqstate_t flags;

  if (bus == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&bus->msess.lock);
  bus->xfer_active = false;
  spin_unlock_irqrestore(&bus->msess.lock, flags);
  os_typed_sem_drain(&bus->xfer_done_sem);
}

os_result os_typed_shared_bus_wait_step(os_typed_shared_bus *bus,
                                        os_typed_msess_node *sess,
                                        uint32_t start_abort_seq,
                                        os_deadline deadline)
{
  uint8_t domain = sb_domain_load(bus);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  for (; ; )
    {
      irqstate_t flags;
      os_result wres;
      void (*hw_abort)(os_typed_shared_bus *);

      flags = spin_lock_irqsave(&bus->msess.lock);
      if (!bus->xfer_active)
        {
          os_result st = os_typed_norm_res(bus->xfer_status, domain);
          spin_unlock_irqrestore(&bus->msess.lock, flags);
          return st;
        }

      if (!bus->msess.registered ||
          os_typed_msess_is_aborted_locked(sess, start_abort_seq))
        {
          hw_abort = (bus->bus_ops != NULL) ? bus->bus_ops->hw_abort_xfer : NULL;
          spin_unlock_irqrestore(&bus->msess.lock, flags);
          if (hw_abort != NULL)
            {
              hw_abort(bus);
            }
          os_typed_shared_bus_cancel_step(bus);
          return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
        }
      spin_unlock_irqrestore(&bus->msess.lock, flags);

      wres = os_typed_sem_wait_deadline(&bus->xfer_done_sem, deadline, domain);
      if (wres.code != OS_OK)
        {
          flags = spin_lock_irqsave(&bus->msess.lock);
          if (!bus->xfer_active)
            {
              os_result st = os_typed_norm_res(bus->xfer_status, domain);
              spin_unlock_irqrestore(&bus->msess.lock, flags);
              return st;
            }
          if (!bus->msess.registered ||
              os_typed_msess_is_aborted_locked(sess, start_abort_seq))
            {
              wres = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
            }
          hw_abort = (bus->bus_ops != NULL) ? bus->bus_ops->hw_abort_xfer : NULL;
          spin_unlock_irqrestore(&bus->msess.lock, flags);
          if (hw_abort != NULL)
            {
              hw_abort(bus);
            }
          os_typed_shared_bus_cancel_step(bus);
          return wres;
        }
    }
}

os_result os_typed_shared_bus_begin_poll(os_typed_shared_bus *bus,
                                         os_typed_msess_node *sess,
                                         uint32_t start_abort_seq)
{
  irqstate_t flags;
  uint8_t domain = sb_domain_load(bus);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&bus->msess.lock);
  if (!bus->msess.registered ||
      os_typed_msess_is_aborted_locked(sess, start_abort_seq))
    {
      spin_unlock_irqrestore(&bus->msess.lock, flags);
      return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&bus->msess.lock, flags);
  return OS_RESULT_OK;
}

bool os_typed_shared_bus_is_aborted(os_typed_shared_bus *bus,
                                    const os_typed_msess_node *sess,
                                    uint32_t start_abort_seq)
{
  irqstate_t flags;
  bool aborted;

  if (bus == NULL || sess == NULL)
    {
      return true;
    }

  flags = spin_lock_irqsave(&bus->msess.lock);
  aborted = !bus->msess.registered ||
            os_typed_msess_is_aborted_locked(sess, start_abort_seq);
  spin_unlock_irqrestore(&bus->msess.lock, flags);
  return aborted;
}

os_result os_typed_shared_bus_finish_poll(os_typed_shared_bus *bus,
                                          const os_typed_msess_node *sess,
                                          uint32_t start_abort_seq,
                                          os_result poll_res)
{
  uint8_t domain = sb_domain_load(bus);
  os_result res;

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_typed_norm_res(poll_res, domain);
  if (res.code != OS_OK &&
      os_typed_shared_bus_is_aborted(bus, sess, start_abort_seq))
    {
      return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  return res;
}

void os_typed_shared_bus_xfer_done(os_typed_shared_bus *bus, os_result status)
{
  irqstate_t flags;
  bool wake;

  if (bus == NULL ||
      !__atomic_load_n(&bus->msess.initialized, __ATOMIC_ACQUIRE))
    {
      return;
    }

  flags = spin_lock_irqsave(&bus->msess.lock);
  if (!__atomic_load_n(&bus->msess.initialized, __ATOMIC_RELAXED) ||
      !bus->xfer_active)
    {
      spin_unlock_irqrestore(&bus->msess.lock, flags);
      return;
    }

  bus->xfer_status = status;
  bus->xfer_active = false;
  wake = os_typed_drain_try_enter_locked(&bus->msess.lifecycle_ref);
  spin_unlock_irqrestore(&bus->msess.lock, flags);

  if (wake)
    {
      (void)nxsem_post(&bus->xfer_done_sem);
      os_typed_drain_leave(&bus->msess.lifecycle_ref, &bus->msess.lock);
    }
}
