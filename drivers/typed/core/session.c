#include "drivers/typed/core/internal.h"

#include <string.h>

struct os_family_binding
{
  os_device_id device_id;
  os_family_id family_id;
  const os_interface_id *primary_iid;
  const os_family_backend_ops *ops;
  void *context;
  bool in_use;
};

struct os_session_core
{
  os_session_id session_id;
  os_device_id device_id;
  os_family_id family_id;
  const os_interface_id *primary_iid;
  uint32_t open_flags;
  const os_family_backend_ops *backend_ops;
  void *backend_ctx;
  uint32_t handle_refs;
  uint32_t active_leases;
  uint32_t close_waiters;
  bool in_use;
  bool reaping;
  bool closing;
  bool finalizing;
  bool closed;
  bool producer_queued;
  bool producer_running;
  sem_t close_sem;
};

struct os_com_handle
{
  struct os_session_core *session;
  uint16_t iid_kind;
  uint32_t refs;
  bool in_use;
};

static spinlock_t g_sess_lock = SP_UNLOCKED;
static struct os_family_binding g_bindings[OS_CFG_MAX_DEVICES];
static struct os_session_core g_sessions[OS_CFG_MAX_SESSIONS];
static struct os_com_handle g_handles[OS_CFG_MAX_COM_HANDLES];
static uint64_t g_next_session_id = 1u;

void os_typed_sessions_reset(void)
{
  uint32_t i;

  for (i = 0u; i < OS_CFG_MAX_SESSIONS; i++)
    {
      if (g_sessions[i].in_use && !g_sessions[i].reaping)
        {
          (void)nxsem_destroy(&g_sessions[i].close_sem);
        }
    }

  irqstate_t flags = spin_lock_irqsave(&g_sess_lock);
  memset(g_bindings, 0, sizeof(g_bindings));
  memset(g_sessions, 0, sizeof(g_sessions));
  memset(g_handles, 0, sizeof(g_handles));
  g_next_session_id = 1u;
  spin_unlock_irqrestore(&g_sess_lock, flags);
}

bool os_typed_has_family_binding(os_device_id device_id)
{
  irqstate_t flags;
  bool found = false;
  uint32_t i;

  if (device_id == 0u)
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  for (i = 0u; i < OS_CFG_MAX_DEVICES; i++)
    {
      if (g_bindings[i].in_use && g_bindings[i].device_id == device_id)
        {
          found = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);
  return found;
}

bool os_typed_has_active_session(os_device_id device_id)
{
  irqstate_t flags;
  bool active = false;
  uint32_t i;

  if (device_id == 0u)
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  for (i = 0u; i < OS_CFG_MAX_SESSIONS; i++)
    {
      if (g_sessions[i].in_use && !g_sessions[i].reaping &&
          !g_sessions[i].closed && g_sessions[i].device_id == device_id)
        {
          active = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);
  return active;
}

os_result os_typed_family_register(os_device_id device_id,
                                   os_family_id family_id,
                                   const os_interface_id *primary_iid,
                                   const os_family_backend_ops *ops,
                                   void *context)
{
  irqstate_t flags;
  uint32_t free_idx = UINT32_MAX;
  uint32_t i;

  if (device_id == 0u || family_id == OS_FAMILY_NONE || primary_iid == NULL ||
      ops == NULL || ops->open == NULL || ops->request_close == NULL ||
      ops->can_finalize_close == NULL || ops->finalize_close == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  for (i = 0u; i < OS_CFG_MAX_DEVICES; i++)
    {
      if (g_bindings[i].in_use)
        {
          if (g_bindings[i].device_id == device_id)
            {
              spin_unlock_irqrestore(&g_sess_lock, flags);
              return os_core_res(OS_CONFIG_CONFLICT);
            }
        }
      else if (free_idx == UINT32_MAX)
        {
          free_idx = i;
        }
    }

  if (free_idx == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  g_bindings[free_idx].device_id = device_id;
  g_bindings[free_idx].family_id = family_id;
  g_bindings[free_idx].primary_iid = primary_iid;
  g_bindings[free_idx].ops = ops;
  g_bindings[free_idx].context = context;
  g_bindings[free_idx].in_use = true;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return OS_RESULT_OK;
}

static struct os_com_handle *alloc_handle_locked(
    struct os_session_core *session, uint16_t iid_kind)
{
  uint32_t i;
  for (i = 0u; i < OS_CFG_MAX_COM_HANDLES; i++)
    {
      if (!g_handles[i].in_use)
        {
          g_handles[i].session = session;
          g_handles[i].iid_kind = iid_kind;
          g_handles[i].refs = 1u;
          g_handles[i].in_use = true;
          session->handle_refs++;
          return &g_handles[i];
        }
    }

  return NULL;
}

static bool session_drained(struct os_session_core *session)
{
  irqstate_t flags;
  bool busy;

  if (os_typed_session_has_active_requests(session) ||
      os_typed_session_has_active_subscriptions(session))
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  busy = session->active_leases != 0u || session->producer_queued ||
         session->producer_running;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  if (busy)
    {
      return false;
    }

  return session->backend_ops->can_finalize_close(session);
}

static os_result session_close_sync(struct os_session_core *session,
                                    os_deadline deadline)
{
  irqstate_t flags;
  bool first_close = false;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  if (session->closed)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return OS_RESULT_OK;
    }

  if (!session->closing)
    {
      session->closing = true;
      first_close = true;
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);

  if (first_close)
    {
      os_typed_session_cancel_requests(session);
      os_typed_session_close_subscriptions(session);
      session->backend_ops->request_close(session);
      os_typed_engine_notify();
    }

  for (;;)
    {
      os_result w;
      bool done;

      if (session_drained(session))
        {
          flags = spin_lock_irqsave(&g_sess_lock);
          if (session->closed)
            {
              spin_unlock_irqrestore(&g_sess_lock, flags);
              return OS_RESULT_OK;
            }

          if (!session->finalizing)
            {
              const os_device_boot_desc *dev;
              uint32_t wake_n;
              uint32_t i;

              session->finalizing = true;
              spin_unlock_irqrestore(&g_sess_lock, flags);

              dev = os_typed_registry_find_by_id(session->device_id);
              os_typed_device_irq_disable(dev);

              /* Execute backend finalize_close BEFORE setting session->closed
               * so concurrent open still sees !closed -> OS_BUSY!
               */
              session->backend_ops->finalize_close(session);
              os_typed_device_clock_disable(dev);

              flags = spin_lock_irqsave(&g_sess_lock);
              session->closed = true;
              wake_n = session->close_waiters + 1u;
              spin_unlock_irqrestore(&g_sess_lock, flags);

              for (i = 0u; i < wake_n; i++)
                {
                  nxsem_post(&session->close_sem);
                }

              return OS_RESULT_OK;
            }

          spin_unlock_irqrestore(&g_sess_lock, flags);
        }

      flags = spin_lock_irqsave(&g_sess_lock);
      if (session->closed)
        {
          spin_unlock_irqrestore(&g_sess_lock, flags);
          return OS_RESULT_OK;
        }

      session->close_waiters++;
      spin_unlock_irqrestore(&g_sess_lock, flags);

      os_typed_engine_notify();
      w = os_typed_wait_sem(&session->close_sem, deadline);

      flags = spin_lock_irqsave(&g_sess_lock);
      session->close_waiters--;
      done = session->closed;
      spin_unlock_irqrestore(&g_sess_lock, flags);

      if (done)
        {
          return OS_RESULT_OK;
        }

      if (w.code != OS_OK)
        {
          return w;
        }
    }
}

os_result os_typed_family_open_handle(const char *path,
                                      os_family_id expected_family,
                                      uint32_t open_flags,
                                      os_deadline deadline,
                                      const void *family_open_opts,
                                      uint16_t iid_kind,
                                      void **out_handle)
{
  const os_device_boot_desc *dev;
  const struct os_family_binding *binding = NULL;
  struct os_session_core *session = NULL;
  struct os_com_handle *handle = NULL;
  uint16_t dev_state = 0u;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  (void)deadline;
  if (path == NULL || out_handle == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  *out_handle = NULL;
  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  dev = os_typed_registry_find_by_path(path, &dev_state);
  if (dev == NULL)
    {
      return os_core_res(OS_NOT_FOUND);
    }

  if (expected_family != OS_FAMILY_NONE && dev->family_id != expected_family)
    {
      return os_core_res(OS_TYPE_MISMATCH);
    }

  if (dev_state != OS_DEVICE_STATE_READY)
    {
      os_result status = os_core_res(OS_UNAVAILABLE);
      (void)os_typed_registry_get_state(dev->device_id, NULL, &status);
      return status.code != OS_OK && status.code != OS_PENDING ?
             status : os_core_res(OS_UNAVAILABLE);
    }

  res = os_typed_workers_ensure_started();
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  for (i = 0u; i < OS_CFG_MAX_DEVICES; i++)
    {
      if (g_bindings[i].in_use && g_bindings[i].device_id == dev->device_id)
        {
          binding = &g_bindings[i];
          break;
        }
    }

  if (binding == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_UNAVAILABLE);
    }

  for (i = 0u; i < OS_CFG_MAX_SESSIONS; i++)
    {
      if (g_sessions[i].in_use && !g_sessions[i].reaping &&
          !g_sessions[i].closed && g_sessions[i].device_id == dev->device_id)
        {
          spin_unlock_irqrestore(&g_sess_lock, flags);
          return os_core_res(OS_BUSY);
        }
    }

  for (i = 0u; i < OS_CFG_MAX_SESSIONS; i++)
    {
      if (!g_sessions[i].in_use)
        {
          session = &g_sessions[i];
          break;
        }
    }

  if (session == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  memset(session, 0, sizeof(*session));
  session->session_id = g_next_session_id++;
  session->device_id = dev->device_id;
  session->family_id = binding->family_id;
  session->primary_iid = binding->primary_iid;
  session->open_flags = open_flags;
  session->backend_ops = binding->ops;
  session->backend_ctx = binding->context;
  session->in_use = true;

  handle = alloc_handle_locked(session, iid_kind);
  if (handle == NULL)
    {
      memset(session, 0, sizeof(*session));
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);

  (void)nxsem_init(&session->close_sem, 0, 0);
  res = os_typed_device_clock_enable(dev);
  if (res.code != OS_OK)
    {
      (void)nxsem_destroy(&session->close_sem);
      flags = spin_lock_irqsave(&g_sess_lock);
      memset(handle, 0, sizeof(*handle));
      memset(session, 0, sizeof(*session));
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return res;
    }

  res = os_typed_device_irq_enable(dev);
  if (res.code != OS_OK)
    {
      os_typed_device_clock_disable(dev);
      (void)nxsem_destroy(&session->close_sem);
      flags = spin_lock_irqsave(&g_sess_lock);
      memset(handle, 0, sizeof(*handle));
      memset(session, 0, sizeof(*session));
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return res;
    }

  res = session->backend_ops->open(session, family_open_opts);
  if (res.code != OS_OK)
    {
      os_typed_device_irq_disable(dev);
      os_typed_device_clock_disable(dev);
      (void)nxsem_destroy(&session->close_sem);
      flags = spin_lock_irqsave(&g_sess_lock);
      memset(handle, 0, sizeof(*handle));
      memset(session, 0, sizeof(*session));
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return res;
    }

  *out_handle = handle;
  return OS_RESULT_OK;
}

static struct os_com_handle *validate_handle_locked(void *raw,
                                                    uint16_t expected_iid)
{
  struct os_com_handle *h = raw;
  uintptr_t addr = (uintptr_t)raw;
  uintptr_t start = (uintptr_t)&g_handles[0];
  uintptr_t end = (uintptr_t)&g_handles[OS_CFG_MAX_COM_HANDLES];

  if (h == NULL || addr < start || addr >= end ||
      ((addr - start) % sizeof(*h)) != 0u)
    {
      return NULL;
    }

  if (!h->in_use || h->refs == 0u || h->session == NULL ||
      !h->session->in_use || h->session->reaping ||
      h->iid_kind != expected_iid)
    {
      return NULL;
    }

  return h;
}

os_result os_typed_handle_resolve(void *handle, uint16_t expected_iid_kind,
                                  struct os_session_core **out_session,
                                  void **out_backend_ctx)
{
  irqstate_t flags = spin_lock_irqsave(&g_sess_lock);
  struct os_com_handle *h = validate_handle_locked(handle, expected_iid_kind);
  struct os_session_core *s;

  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  s = h->session;
  if (s->closed || s->closing)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_UNAVAILABLE);
    }

  if (out_session != NULL)
    {
      *out_session = s;
    }

  if (out_backend_ctx != NULL)
    {
      *out_backend_ctx = s->backend_ctx;
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);
  return OS_RESULT_OK;
}

os_result os_typed_handle_retain(void *handle, uint16_t expected_iid_kind)
{
  irqstate_t flags = spin_lock_irqsave(&g_sess_lock);
  struct os_com_handle *h = validate_handle_locked(handle, expected_iid_kind);

  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  h->refs++;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return OS_RESULT_OK;
}

os_result os_typed_handle_close(void *handle, uint16_t expected_iid_kind,
                                os_deadline deadline)
{
  irqstate_t flags = spin_lock_irqsave(&g_sess_lock);
  struct os_com_handle *h = validate_handle_locked(handle, expected_iid_kind);
  struct os_session_core *s;

  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  s = h->session;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return session_close_sync(s, deadline);
}

os_result os_typed_handle_release(void *handle, uint16_t expected_iid_kind)
{
  irqstate_t flags;
  struct os_com_handle *h;
  struct os_session_core *s;
  bool destroy_session = false;

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  h = validate_handle_locked(handle, expected_iid_kind);
  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  s = h->session;
  if (h->refs == 1u && s->handle_refs == 1u && !s->closed &&
      (os_typed_in_dispatcher() || os_typed_in_engine()))
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_CONTEXT);
    }

  h->refs--;
  if (h->refs > 0u)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return OS_RESULT_OK;
    }

  memset(h, 0, sizeof(*h));
  if (s->handle_refs == 1u)
    {
      destroy_session = true;
    }
  else
    {
      s->handle_refs--;
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);

  if (destroy_session)
    {
      (void)session_close_sync(s, OS_DEADLINE_INFINITE);
      flags = spin_lock_irqsave(&g_sess_lock);
      s->reaping = true;
      spin_unlock_irqrestore(&g_sess_lock, flags);

      (void)nxsem_destroy(&s->close_sem);

      flags = spin_lock_irqsave(&g_sess_lock);
      memset(s, 0, sizeof(*s));
      spin_unlock_irqrestore(&g_sess_lock, flags);
    }

  return OS_RESULT_OK;
}

os_device_id os_typed_session_device_id(const struct os_session_core *session)
{
  return session != NULL ? session->device_id : 0u;
}

os_session_id os_typed_session_id(const struct os_session_core *session)
{
  return session != NULL ? session->session_id : 0u;
}

uint32_t os_typed_session_open_flags(const struct os_session_core *session)
{
  return session != NULL ? session->open_flags : 0u;
}

bool os_typed_session_is_closing(const struct os_session_core *session)
{
  return session == NULL || session->closing || session->closed;
}

os_result os_typed_session_acquire_lease(struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_sess_lock);
  if (session == NULL || !session->in_use || session->reaping ||
      session->closing || session->closed)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_UNAVAILABLE);
    }

  session->active_leases++;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return OS_RESULT_OK;
}

void os_typed_session_release_lease(struct os_session_core *session)
{
  irqstate_t flags;
  bool notify = false;

  if (session == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  if (session->active_leases > 0u)
    {
      session->active_leases--;
      notify = session->closing && !session->reaping &&
               session->active_leases == 0u;
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);
  if (notify)
    {
      nxsem_post(&session->close_sem);
    }
}

void os_typed_session_notify_close_progress(struct os_session_core *session)
{
  irqstate_t flags;
  bool can_post = false;

  if (session == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  can_post = session->in_use && !session->reaping && !session->closed;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  if (can_post)
    {
      nxsem_post(&session->close_sem);
    }
}

os_result os_typed_session_schedule_producer(struct os_session_core *session)
{
  irqstate_t flags;

  if (session == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  if (!session->in_use || session->reaping || session->closed)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_UNAVAILABLE);
    }

  session->producer_queued = true;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  os_typed_engine_notify();
  return OS_RESULT_OK;
}

bool os_typed_sessions_pump_once(void)
{
  irqstate_t flags;
  struct os_session_core *target = NULL;
  uint32_t i;

  flags = spin_lock_irqsave(&g_sess_lock);
  for (i = 0u; i < OS_CFG_MAX_SESSIONS; i++)
    {
      if (g_sessions[i].in_use && !g_sessions[i].reaping &&
          g_sessions[i].producer_queued && !g_sessions[i].producer_running)
        {
          target = &g_sessions[i];
          target->producer_queued = false;
          target->producer_running = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_sess_lock, flags);
  if (target == NULL)
    {
      return false;
    }

  if (target->backend_ops != NULL && target->backend_ops->pump_producer != NULL)
    {
      target->backend_ops->pump_producer(target);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  target->producer_running = false;
  bool notify_close = target->closing && !target->reaping &&
                      !target->closed && !target->producer_queued;
  spin_unlock_irqrestore(&g_sess_lock, flags);

  if (notify_close)
    {
      nxsem_post(&target->close_sem);
    }

  return true;
}

/* Public Local-COM IUnknown APIs (<nuttx/typed/device.h>) */

os_result os_device_open(const char *path,
                         const os_device_open_options *options,
                         os_unknown **out)
{
  uint32_t flags = options != NULL && options->flags != 0u ?
                   options->flags : OS_OPEN_CONFIG_OWNER;
  os_deadline dl = options != NULL ? options->deadline : OS_DEADLINE_INFINITE;

  if (options != NULL && (options->flags & ~OS_OPEN_CONFIG_OWNER) != 0u)
    {
      if (out != NULL)
        {
          *out = NULL;
        }

      return os_core_res(OS_INVALID_ARGUMENT);
    }

  return os_typed_family_open_handle(path, OS_FAMILY_NONE, flags, dl, NULL, 0u,
                                     (void **)out);
}

os_result os_device_close(os_unknown *unk, os_deadline deadline)
{
  return os_typed_handle_close(unk, 0u, deadline);
}

os_result os_unknown_retain(os_unknown *unk)
{
  return os_typed_handle_retain(unk, 0u);
}

os_result os_unknown_release(os_unknown *unk)
{
  return os_typed_handle_release(unk, 0u);
}

os_result os_unknown_query_interface(os_unknown *unk,
                                     const os_interface_id *iid,
                                     void **out)
{
  irqstate_t flags;
  struct os_com_handle *h;
  struct os_com_handle *derived;
  struct os_session_core *s;

  if (out != NULL)
    {
      *out = NULL;
    }

  if (unk == NULL || iid == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  h = validate_handle_locked(unk, 0u);
  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  s = h->session;
  if (s->closed || s->closing)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_UNAVAILABLE);
    }

  if (s->primary_iid == NULL ||
      memcmp(iid, s->primary_iid, sizeof(*iid)) != 0)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_TYPE_MISMATCH);
    }

  derived = alloc_handle_locked(s, (uint16_t)s->family_id);
  if (derived == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  *out = derived;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return OS_RESULT_OK;
}

os_result os_unknown_get_info(os_unknown *unk, os_device_info *out)
{
  irqstate_t flags;
  struct os_com_handle *h;
  os_device_id dev_id;

  if (unk == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  h = validate_handle_locked(unk, 0u);
  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  dev_id = h->session->device_id;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return os_device_get_info(dev_id, out);
}

os_result os_unknown_get_session_id(os_unknown *unk, os_session_id *out)
{
  irqstate_t flags;
  struct os_com_handle *h;

  if (unk == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_sess_lock);
  h = validate_handle_locked(unk, 0u);
  if (h == NULL)
    {
      spin_unlock_irqrestore(&g_sess_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  *out = h->session->session_id;
  spin_unlock_irqrestore(&g_sess_lock, flags);
  return OS_RESULT_OK;
}
