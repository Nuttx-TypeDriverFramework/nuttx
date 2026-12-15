#include <nuttx/config.h>

#include <drivers/typed/core/shared_bus.h>

_Static_assert(offsetof(os_typed_msess_gate, msess) == 0u,
               "os_typed_msess_gate.msess must be the first member");
_Static_assert(offsetof(os_typed_shared_bus, gate_dev) == 0u,
               "os_typed_shared_bus.gate_dev must be the first member");

static inline uint8_t shared_bus_domain(const os_typed_shared_bus *bus)
{
  uint8_t d = (bus != NULL)
                ? __atomic_load_n(&bus->gate_dev.msess.domain, __ATOMIC_RELAXED)
                : 0u;
  return d != 0u ? d : OS_DOMAIN_CORE;
}

static os_result sb_on_first_open(os_typed_msess_dev *dev,
                                  os_typed_msess_node *first_node)
{
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

  if (bus->bus_ops == NULL || bus->bus_ops->on_first_open == NULL)
    {
      return OS_RESULT_OK;
    }

  return bus->bus_ops->on_first_open(bus, first_node);
}

static void sb_on_last_close(os_typed_msess_dev *dev)
{
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

  if (bus->bus_ops != NULL && bus->bus_ops->on_last_close != NULL)
    {
      bus->bus_ops->on_last_close(bus);
    }
}

static os_result sb_can_open_locked(os_typed_msess_dev *dev,
                                    const os_typed_msess_node *cand)
{
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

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
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);
  os_typed_waiter *wake;
  bool was_owner = false;

  if (out_need_post != NULL)
    {
      *out_need_post = false;
    }

  wake = os_typed_msess_gate_abort_session_locked(&bus->gate_dev, node,
                                                  &was_owner);
  if (was_owner)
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
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

  (void)nxsem_post(&bus->xfer_done_sem);
  os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
}

static void sb_on_reset_destroy(os_typed_msess_dev *dev)
{
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

  if (bus->bus_ops != NULL && bus->bus_ops->on_reset_destroy != NULL)
    {
      bus->bus_ops->on_reset_destroy(bus);
    }

  (void)nxsem_destroy(&bus->xfer_done_sem);
  os_typed_fifo_gate_init(&bus->gate_dev.gate);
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
  .needs_reset_close       = NULL,
  .timeout_policy          = OS_TYPED_MSESS_ROLLBACK
};

static os_result sb_gate_extra_check_locked(os_typed_msess_gate *g,
                                            os_typed_msess_node *node,
                                            bool post_grant)
{
  os_typed_shared_bus *bus = OS_CONTAINER_OF(g, os_typed_shared_bus, gate_dev);

  (void)node;
  if (post_grant)
    {
      __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
    }

  return OS_RESULT_OK;
}

typedef struct sb_reg_ctx
{
  os_typed_cb_ctx                base;
  const os_typed_shared_bus_ops *bus_ops;
  const os_typed_msess_reg_ops  *inner_ops;
  os_typed_cb_ctx               *inner_ctx;
  uint8_t                        domain;
} sb_reg_ctx;

static os_result sb_init_inplace(os_typed_msess_dev *dev, os_typed_cb_ctx *ctx)
{
  sb_reg_ctx *sc = OS_CONTAINER_OF(ctx, sb_reg_ctx, base);
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

  if (nxsem_init(&bus->xfer_done_sem, 0, 0) != 0)
    {
      return os_typed_res(OS_NO_MEMORY, sc->domain, 0u, 0u);
    }

  (void)nxsem_set_protocol(&bus->xfer_done_sem, SEM_PRIO_NONE);
  if (sc->inner_ops->init_inplace != NULL)
    {
      os_result res = sc->inner_ops->init_inplace(dev, sc->inner_ctx);
      if (res.code != OS_OK)
        {
          (void)nxsem_destroy(&bus->xfer_done_sem);
          return res;
        }
    }

  return OS_RESULT_OK;
}

static void sb_destroy_inplace(os_typed_msess_dev *dev, os_typed_cb_ctx *ctx)
{
  sb_reg_ctx *sc = OS_CONTAINER_OF(ctx, sb_reg_ctx, base);
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);

  if (sc->inner_ops->destroy_inplace != NULL)
    {
      sc->inner_ops->destroy_inplace(dev, sc->inner_ctx);
    }

  (void)nxsem_destroy(&bus->xfer_done_sem);
}

static bool sb_is_busy_locked(const os_typed_msess_dev *dev,
                              const os_typed_cb_ctx *ctx)
{
  const sb_reg_ctx *sc = OS_CONTAINER_OF(ctx, const sb_reg_ctx, base);

  if (sc->inner_ops->is_busy_locked != NULL)
    {
      return sc->inner_ops->is_busy_locked(dev, sc->inner_ctx);
    }

  return false;
}

static os_result sb_apply_locked(os_typed_msess_dev *dev,
                                 os_typed_cb_ctx *ctx,
                                 bool is_rereg)
{
  sb_reg_ctx *sc = OS_CONTAINER_OF(ctx, sb_reg_ctx, base);
  os_typed_shared_bus *bus = os_typed_shared_bus_from_msess(dev);
  os_result res;

  res = sc->inner_ops->apply_locked(dev, sc->inner_ctx, is_rereg);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (!is_rereg)
    {
      os_typed_fifo_gate_init(&bus->gate_dev.gate);
      bus->xfer_status = OS_RESULT_OK;
      bus->xfer_active = false;
      __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
    }

  bus->bus_ops = sc->bus_ops;
  return OS_RESULT_OK;
}

static const os_typed_msess_reg_ops g_shared_bus_reg_ops =
{
  .init_inplace    = sb_init_inplace,
  .destroy_inplace = sb_destroy_inplace,
  .is_busy_locked  = sb_is_busy_locked,
  .apply_locked    = sb_apply_locked
};

os_result os_typed_shared_bus_register_or_update(
  os_typed_msess_registry *reg,
  os_typed_shared_bus *bus,
  const os_typed_shared_bus_ops *bus_ops,
  uint32_t max_sessions,
  uint8_t domain,
  const os_typed_msess_reg_ops *reg_ops,
  os_typed_cb_ctx *ctx)
{
  sb_reg_ctx sc;

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (reg == NULL || bus == NULL || reg_ops == NULL ||
      reg_ops->apply_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  sc.base._tag = 0u;
  sc.bus_ops = bus_ops;
  sc.inner_ops = reg_ops;
  sc.inner_ctx = ctx;
  sc.domain = domain;

  return os_typed_msess_register_or_update(reg, &bus->gate_dev.msess,
                                           &g_shared_bus_msess_ops,
                                           max_sessions, domain,
                                           &g_shared_bus_reg_ops, &sc.base);
}

os_result os_typed_shared_bus_acquire_gate(os_typed_shared_bus *bus,
                                           os_typed_msess_node *sess,
                                           uint32_t start_abort_seq,
                                           os_deadline deadline,
                                           uint8_t domain)
{
  uint8_t eff_domain = (domain != 0u) ? domain : shared_bus_domain(bus);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, eff_domain, 0u, 0u);
    }

  return os_typed_msess_gate_acquire(&bus->gate_dev, sess, start_abort_seq,
                                     deadline, eff_domain,
                                     sb_gate_extra_check_locked);
}

void os_typed_shared_bus_release_gate(os_typed_shared_bus *bus)
{
  if (bus == NULL)
    {
      return;
    }

  os_typed_msess_gate_release(&bus->gate_dev);
}

os_result os_typed_shared_bus_begin_step(os_typed_shared_bus *bus,
                                         os_typed_msess_node *sess,
                                         uint32_t start_abort_seq)
{
  irqstate_t flags;
  uint8_t domain = shared_bus_domain(bus);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  os_typed_sem_drain(&bus->xfer_done_sem);

  flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
  if (!bus->gate_dev.msess.registered ||
      os_typed_msess_is_aborted_locked(sess, start_abort_seq))
    {
      spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
      return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
  bus->xfer_active = true;
  bus->xfer_status = OS_RESULT_OK;
  spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
  return OS_RESULT_OK;
}

void os_typed_shared_bus_cancel_step(os_typed_shared_bus *bus)
{
  irqstate_t flags;

  if (bus == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
  bus->xfer_active = false;
  spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
  os_typed_sem_drain(&bus->xfer_done_sem);
}

os_result os_typed_shared_bus_wait_step(os_typed_shared_bus *bus,
                                        os_typed_msess_node *sess,
                                        uint32_t start_abort_seq,
                                        os_deadline deadline)
{
  uint8_t domain = shared_bus_domain(bus);
  os_result out_res;
  void (*hw_abort)(os_typed_shared_bus *);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  for (;;)
    {
      irqstate_t flags;
      os_result wres;

      flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
      if (!bus->xfer_active)
        {
          os_result st = os_typed_norm_res(bus->xfer_status, domain);
          spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
          return st;
        }

      if (!bus->gate_dev.msess.registered ||
          os_typed_msess_is_aborted_locked(sess, start_abort_seq))
        {
          bus->xfer_active = false;
          out_res = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
          hw_abort = (bus->bus_ops != NULL)
                       ? bus->bus_ops->hw_abort_xfer
                       : NULL;
          spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
          break;
        }
      spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);

      wres = os_typed_sem_wait_deadline(&bus->xfer_done_sem, deadline, domain);
      if (wres.code != OS_OK)
        {
          flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
          if (!bus->xfer_active)
            {
              os_result st = os_typed_norm_res(bus->xfer_status, domain);
              spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
              return st;
            }

          bus->xfer_active = false;
          out_res = (!bus->gate_dev.msess.registered ||
                     os_typed_msess_is_aborted_locked(sess, start_abort_seq))
                      ? os_typed_res(OS_CANCELLED, domain, 0u, 0u)
                      : wres;
          hw_abort = (bus->bus_ops != NULL)
                       ? bus->bus_ops->hw_abort_xfer
                       : NULL;
          spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
          break;
        }
    }

  if (hw_abort != NULL)
    {
      hw_abort(bus);
    }

  os_typed_shared_bus_cancel_step(bus);
  return out_res;
}

os_result os_typed_shared_bus_begin_poll(os_typed_shared_bus *bus,
                                         os_typed_msess_node *sess,
                                         uint32_t start_abort_seq)
{
  irqstate_t flags;
  uint8_t domain = shared_bus_domain(bus);

  if (bus == NULL || sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
  if (!bus->gate_dev.msess.registered ||
      os_typed_msess_is_aborted_locked(sess, start_abort_seq))
    {
      spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
      return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }

  __atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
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

  flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
  aborted = !bus->gate_dev.msess.registered ||
            os_typed_msess_is_aborted_locked(sess, start_abort_seq);
  spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
  return aborted;
}

os_result os_typed_shared_bus_finish_poll(os_typed_shared_bus *bus,
                                          const os_typed_msess_node *sess,
                                          uint32_t start_abort_seq,
                                          os_result poll_res)
{
  uint8_t domain = shared_bus_domain(bus);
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
      !os_typed_dev_is_ready_acq(&bus->gate_dev.msess.slot_state))
    {
      return;
    }

  flags = spin_lock_irqsave(&bus->gate_dev.msess.lock);
  if (__atomic_load_n(&bus->gate_dev.msess.slot_state, __ATOMIC_RELAXED) !=
        (uint8_t)OS_TYPED_SLOT_READY ||
      !bus->xfer_active)
    {
      spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);
      return;
    }

  bus->xfer_status = status;
  bus->xfer_active = false;
  wake = os_typed_drain_try_enter_locked(&bus->gate_dev.msess.lifecycle_ref);
  spin_unlock_irqrestore(&bus->gate_dev.msess.lock, flags);

  if (wake)
    {
      (void)nxsem_post(&bus->xfer_done_sem);
      os_typed_drain_leave(&bus->gate_dev.msess.lifecycle_ref,
                           &bus->gate_dev.msess.lock);
    }
}
