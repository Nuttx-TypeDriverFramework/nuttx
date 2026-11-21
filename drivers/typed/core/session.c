#include "session_private.h"
#include "registry_epoch.h"
#include "publication_internal.h"
#include "default_profile.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <errno.h>
#include <limits.h>
#include <string.h>
#include <time.h>
#include <nuttx/irq.h>
#include <nuttx/sched.h>
#include <nuttx/typed/types.h>
#include <generated/typed/product_profile.h>

spinlock_t g_typed_core_lock = SP_UNLOCKED;
static struct os_session_core g_sessions[OS_CFG_CORE_SESSIONS];
static os_session_id g_next_session_id = 1;
static uint32_t g_next_producer_index;

bool os_typed_sessions_drained(void)
{
  irqstate_t flags;
  uint32_t i;
  bool drained = true;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      drained &= g_sessions[i].state == TYPED_SESSION_FREE;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return drained;
}

bool os_typed_sessions_affected_busy_locked(const os_device_id *devices,
                                             uint32_t count)
{
  uint32_t i;
  uint32_t j;

  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      if (g_sessions[i].state == TYPED_SESSION_FREE ||
          g_sessions[i].state == TYPED_SESSION_CLOSED)
        {
          continue;
        }

      for (j = 0; j < count; j++)
        {
          if (g_sessions[i].device_id == devices[j])
            {
              return true;
            }
        }
    }

  return false;
}

os_result os_typed_sessions_stage_device_compatible(
    const os_typed_publication_stage *stage, os_device_id device_id,
    const os_platform_report *candidate_report)
{
  struct os_session_core *session;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool found = false;

  if (stage == NULL || device_id == 0 || candidate_report == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      session = &g_sessions[i];
      if (session->device_id != device_id ||
          session->state == TYPED_SESSION_FREE ||
          session->state == TYPED_SESSION_CLOSED)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          continue;
        }

      if (session->state != TYPED_SESSION_OPEN ||
          session->references == UINT32_MAX)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_BUSY);
        }

      session->references++;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      found = true;
      result = os_typed_publication_stage_session_compatible(
          stage, session, candidate_report);
      os_typed_session_release_internal(session);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  return os_typed_result(found ? OS_OK : OS_UNAVAILABLE);
}

os_result os_typed_session_pool_placement_check(void)
{
  os_result result = os_typed_internal_range_check(g_sessions,
                                                   sizeof(g_sessions));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_next_producer_index,
                                          sizeof(g_next_producer_index));
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_internal_range_check(&g_typed_core_lock,
                                        sizeof(g_typed_core_lock));
}

os_result os_typed_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CORE, 0, 0};
  return result;
}

uint64_t os_typed_now_ns(void)
{
  struct timespec now;
  if (clock_gettime(CLOCK_MONOTONIC, &now) < 0)
    {
      return 0;
    }

  return (uint64_t)now.tv_sec * 1000000000ull + now.tv_nsec;
}

os_result os_typed_wait_changed(sem_t *changed, os_deadline deadline)
{
  struct timespec until;
  int ret;

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      ret = nxsem_wait_uninterruptible(changed);
    }
  else
    {
      until.tv_sec = deadline.monotonic_ns / 1000000000ull;
      until.tv_nsec = deadline.monotonic_ns % 1000000000ull;
      ret = nxsem_clockwait_uninterruptible(changed, CLOCK_MONOTONIC,
                                           &until);
    }

  if (ret == -ETIMEDOUT)
    {
      return os_typed_result(OS_TIMEOUT);
    }

  return os_typed_result(ret < 0 ? OS_IO_ERROR : OS_OK);
}

static os_result typed_session_alloc(os_device_id device_id,
                                     pid_t owner_process,
                                     bool uart_exclusive,
                                     struct os_session_core **out)
{
  irqstate_t flags;
  uint32_t i;
  uint32_t per_device = 0;
  uint32_t per_process = 0;

  *out = NULL;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_next_session_id == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      if (g_sessions[i].state != TYPED_SESSION_FREE)
        {
          per_device += g_sessions[i].device_id == device_id;
          per_process += g_sessions[i].owner_process == owner_process;
        }
    }

  if (per_device >= OS_CFG_CORE_SESSIONS_PER_DEVICE)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(uart_exclusive ? OS_BUSY : OS_NO_MEMORY);
    }

  if (per_process >= OS_CFG_CORE_SESSIONS_PER_PROCESS)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      if (g_sessions[i].state == TYPED_SESSION_FREE)
        {
          g_sessions[i].state = TYPED_SESSION_OPENING;
          g_sessions[i].references = 1;
          g_sessions[i].management_refs = 1;
          g_sessions[i].id = g_next_session_id++;
          g_sessions[i].owner_process = owner_process;
          g_sessions[i].device_id = device_id;

          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          if (nxsem_init(&g_sessions[i].changed, 0, 0) < 0)
            {
              flags = spin_lock_irqsave(&g_typed_core_lock);
              memset(&g_sessions[i], 0, sizeof(g_sessions[i]));
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_NO_MEMORY);
            }

          *out = &g_sessions[i];
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_NO_MEMORY);
}

static void typed_session_free(struct os_session_core *session)
{
  struct os_device_binding_ref *binding_ref = session->binding_ref;
  os_typed_publication_frame *lease_frame = session->lease_frame;
  void (*final_release)(void *) = session->final_release;
  void *final_release_context = session->final_release_context;
  irqstate_t flags;

  if (final_release != NULL)
    {
      final_release(final_release_context);
    }

  nxsem_destroy(&session->changed);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  memset(session, 0, sizeof(*session));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (lease_frame != NULL)
    {
      os_typed_publication_release(lease_frame);
    }

  if (binding_ref != NULL)
    {
      os_registry_descriptor_release(binding_ref);
    }
}

static bool typed_failed_open_wake(os_device_id device_id)
{
  irqstate_t flags;
  uint32_t i;
  bool found = false;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      if (g_sessions[i].failed_open &&
          g_sessions[i].device_id == device_id)
        {
          if (g_sessions[i].producer_worker != NULL)
            {
              g_sessions[i].producer_pending = true;
            }

          g_sessions[i].failed_open_pending = true;
          found = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (found)
    {
      os_typed_engine_notify();
    }

  return found;
}

os_result os_typed_session_open_claimed_ex(
    struct os_typed_open_claim *claim,
    const os_device_open_options *options,
    os_result (*prepare_profile)(struct os_session_core *, void *),
    void (*rollback_profile)(struct os_session_core *, void *),
    void *context, struct os_session_core **out)
{
  const struct os_typed_backend *backend;
  struct os_device_binding_ref *binding_ref;
  struct os_session_core *session;
  os_result result;
  irqstate_t flags;

  if (out == NULL || claim == NULL || claim->blocker == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (!os_typed_workers_running())
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return os_typed_result(OS_UNAVAILABLE);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (options == NULL || options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  if (options->reserved != 0 ||
      (options->flags & ~(OS_OPEN_CONFIG_OWNER | OS_OPEN_SHARED)) != 0)
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_registry_descriptor_acquire(claim->descriptor_id,
                                           claim->epoch, claim->family_id,
                                           claim->binding_id, claim->role,
                                           &binding_ref);
  if (result.code != OS_OK)
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return result;
    }

  result = os_typed_binding_backend(binding_ref, &backend);
  if (result.code != OS_OK)
    {
      os_registry_descriptor_release(binding_ref);
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return result;
    }

  if (typed_failed_open_wake(claim->device_id))
    {
      os_registry_descriptor_release(binding_ref);
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      result = os_typed_result(OS_BUSY);
      result.flags = OS_RESULT_BUFFER_RETAINED |
                     OS_RESULT_CONTEXT_RETAINED;
      return result;
    }

  result = typed_session_alloc(claim->device_id, nxsched_getpid(),
                               claim->family_id == OS_FAMILY_UART,
                               &session);
  if (result.code != OS_OK)
    {
      os_registry_descriptor_release(binding_ref);
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return result;
    }

  session->device_id = claim->device_id;
  session->generation = claim->generation;
  session->epoch = claim->epoch;
  session->descriptor_id = claim->descriptor_id;
  session->family_id = claim->family_id;
  session->binding_id = claim->binding_id;
  session->role = claim->role;
  session->open_flags = options->flags;
  session->backend = backend;
  session->binding_ref = binding_ref;
  if (prepare_profile != NULL)
    {
      result = prepare_profile(session, context);
      if (result.code != OS_OK)
        {
          typed_session_free(session);
          os_typed_registry_gate_leave(claim->blocker);
          claim->blocker = NULL;
          return result;
        }
    }

  result = backend->open(backend->context, session, options);
  if (result.code != OS_OK)
    {
      if (rollback_profile != NULL)
        {
          rollback_profile(session, context);
        }

      if (session->failed_open_cleanup != NULL)
        {
          flags = spin_lock_irqsave(&g_typed_core_lock);
          session->failed_open = true;
          session->failed_open_pending = true;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          result.flags |= OS_RESULT_BUFFER_RETAINED |
                          OS_RESULT_CONTEXT_RETAINED;
          os_typed_engine_notify();
        }
      else
        {
          typed_session_free(session);
        }

      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  session->state = TYPED_SESSION_OPEN;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_registry_gate_leave(claim->blocker);
  claim->blocker = NULL;
  *out = session;
  return os_typed_result(OS_OK);
}

os_result os_typed_session_open_claimed(
    struct os_typed_open_claim *claim,
    const os_device_open_options *options, struct os_session_core **out)
{
  return os_typed_session_open_claimed_ex(claim, options, NULL, NULL,
                                          NULL, out);
}

os_result os_typed_session_open(os_descriptor_id descriptor_id,
                                const os_device_open_options *options,
                                struct os_session_core **out)
{
  struct os_typed_open_claim claim;
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_registry_binding_info(descriptor_id, &claim.device_id,
                                          &claim.epoch, &claim.family_id,
                                          &claim.binding_id, &claim.role,
                                          &claim.generation);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_registry_validate(descriptor_id, claim.epoch,
                                      claim.family_id, claim.role,
                                      &claim.generation);
  if (result.code != OS_OK)
    {
      return result;
    }

  claim.descriptor_id = descriptor_id;
  result = os_typed_registry_gate_enter(claim.device_id, claim.epoch,
                                        OS_TYPED_GATE_PREPARED,
                                        &claim.blocker);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_session_open_claimed(&claim, options, out);
}

os_result os_typed_session_retain(struct os_session_core *session)
{
  irqstate_t flags;

  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state == TYPED_SESSION_FREE ||
      session->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  session->references++;
  session->management_refs++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_release(struct os_session_core *session)
{
  irqstate_t flags;
  bool last;

  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state == TYPED_SESSION_FREE || session->references == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  last = session->management_refs == 1;
  if (last && session->state != TYPED_SESSION_CLOSED)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session->references--;
  session->management_refs--;
  last = session->references == 0;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (last)
    {
      typed_session_free(session);
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_session_hold_internal(struct os_session_core *session)
{
  irqstate_t flags;

  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state == TYPED_SESSION_FREE ||
      session->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  session->references++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_release_internal(struct os_session_core *session)
{
  irqstate_t flags;
  bool last;

  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state == TYPED_SESSION_FREE || session->references == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  session->references--;
  last = session->references == 0;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (last)
    {
      typed_session_free(session);
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_session_lease_acquire(struct os_session_core *session)
{
  irqstate_t flags;
  os_result result;
  os_typed_publication_frame *frame;
  os_epoch epoch;
  bool keep = false;

  if (session == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

  result = os_typed_session_execution_acquire(session, &frame, &epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPEN &&
      session->state != TYPED_SESSION_OPENING)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_registry_request_allowed_locked(
      session, frame, 0);
  if (result.code == OS_OK && session->lease_frame != NULL &&
      session->lease_frame != frame)
    {
      result = os_typed_result(OS_BUSY);
    }
  if (result.code == OS_OK && session->active_leases == UINT32_MAX)
    {
      result = os_typed_result(OS_NO_MEMORY);
    }

  if (result.code == OS_OK)
    {
      if (session->lease_frame == NULL)
        {
          session->lease_frame = frame;
          keep = true;
        }

      session->active_leases++;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (!keep)
    {
      os_typed_publication_release(frame);
    }

  return result;
}

os_result os_typed_session_lease_return(struct os_session_core *session)
{
  irqstate_t flags;
  os_typed_publication_frame *frame = NULL;

  if (session == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->active_leases == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  session->active_leases--;
  if (session->active_leases == 0)
    {
      frame = session->lease_frame;
      session->lease_frame = NULL;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame != NULL)
    {
      os_typed_publication_release(frame);
    }

  nxsem_post(&session->changed);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_producer_lease_acquire(
    struct os_session_core *session)
{
  irqstate_t flags;
  os_result result;
  os_typed_publication_frame *frame;
  os_epoch epoch;
  bool keep = false;

  if (session == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

  result = os_typed_session_execution_acquire(session, &frame, &epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if ((session->state != TYPED_SESSION_OPENING &&
       session->state != TYPED_SESSION_OPEN) ||
      session->producer_lease_held)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      return os_typed_result(OS_BUSY);
    }

  result = os_typed_registry_request_allowed_locked(session, frame, 0);
  if (result.code == OS_OK && session->lease_frame != NULL &&
      session->lease_frame != frame)
    {
      result = os_typed_result(OS_BUSY);
    }
  if (result.code == OS_OK && session->active_leases == UINT32_MAX)
    {
      result = os_typed_result(OS_NO_MEMORY);
    }

  if (result.code == OS_OK)
    {
      if (session->lease_frame == NULL)
        {
          session->lease_frame = frame;
          keep = true;
        }

      session->active_leases++;
      session->producer_lease_held = true;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (!keep)
    {
      os_typed_publication_release(frame);
    }

  return result;
}

os_result os_typed_session_producer_lease_return(
    struct os_session_core *session)
{
  irqstate_t flags;
  os_typed_publication_frame *frame = NULL;

  if (session == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!session->producer_lease_held || session->active_leases == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  session->producer_lease_held = false;
  session->active_leases--;
  if (session->active_leases == 0)
    {
      frame = session->lease_frame;
      session->lease_frame = NULL;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame != NULL)
    {
      os_typed_publication_release(frame);
    }

  nxsem_post(&session->changed);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_close_finalize_bind(
    struct os_session_core *session,
    os_result (*finalize)(void *, struct os_session_core *),
    void *context)
{
  irqstate_t flags;

  if (session == NULL || finalize == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL || finalize == NULL ?
                             OS_INVALID_ARGUMENT : OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if ((session->state != TYPED_SESSION_OPENING &&
       session->state != TYPED_SESSION_OPEN) ||
      session->close_finalize != NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session->close_finalize = finalize;
  session->close_finalize_context = context;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_finalizer_bind(struct os_session_core *session,
    void (*finalize)(void *), void *context)
{
  irqstate_t flags;

  if (session == NULL || finalize == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL || finalize == NULL ?
                             OS_INVALID_ARGUMENT : OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if ((session->state != TYPED_SESSION_OPENING &&
       session->state != TYPED_SESSION_OPEN) ||
      session->final_release != NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session->final_release = finalize;
  session->final_release_context = context;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_producer_bind(struct os_session_core *session,
    void (*worker)(void *), void *context)
{
  irqstate_t flags;

  if (session == NULL || worker == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL || worker == NULL ?
                             OS_INVALID_ARGUMENT : OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if ((session->state != TYPED_SESSION_OPENING &&
       session->state != TYPED_SESSION_OPEN) ||
      session->producer_worker != NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session->producer_worker = worker;
  session->producer_context = context;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_producer_notify(struct os_session_core *session)
{
  irqstate_t flags;

  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->producer_worker == NULL ||
      session->state == TYPED_SESSION_FREE ||
      session->state == TYPED_SESSION_CLOSED)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  session->producer_pending = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_engine_notify();
  return os_typed_result(OS_OK);
}

os_result os_typed_session_producer_unbind(struct os_session_core *session)
{
  irqstate_t flags;

  if (session == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->producer_worker == NULL || session->producer_pending ||
      session->producer_running)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session->producer_worker = NULL;
  session->producer_context = NULL;
  session->producer_wait_event_slot = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_failed_open_cleanup_bind(
    struct os_session_core *session,
    os_result (*cleanup)(void *, struct os_session_core *), void *context)
{
  irqstate_t flags;

  if (session == NULL || cleanup == NULL || up_interrupt_context())
    {
      return os_typed_result(session == NULL || cleanup == NULL ?
                             OS_INVALID_ARGUMENT : OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPENING ||
      session->failed_open_cleanup != NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session->failed_open_cleanup = cleanup;
  session->failed_open_context = context;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_producer_pump_once(void)
{
  struct os_session_core *session = NULL;
  void (*worker)(void *) = NULL;
  os_result (*cleanup)(void *, struct os_session_core *) = NULL;
  void *context;
  os_result result;
  bool safe;
  irqstate_t flags;
  uint32_t offset;
  uint32_t index;

  if (!os_typed_in_engine())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
#if OS_CFG_CORE_SESSIONS > 0
  for (offset = 0; offset < OS_CFG_CORE_SESSIONS; offset++)
    {
      index = (g_next_producer_index + offset) % OS_CFG_CORE_SESSIONS;
      if (g_sessions[index].producer_pending &&
          !g_sessions[index].producer_running &&
          g_sessions[index].producer_worker != NULL)
        {
          session = &g_sessions[index];
          session->producer_pending = false;
          session->producer_wait_event_slot = false;
          session->producer_running = true;
          worker = session->producer_worker;
          context = session->producer_context;
          g_next_producer_index = (index + 1) % OS_CFG_CORE_SESSIONS;
          break;
        }
      else if (g_sessions[index].failed_open_pending &&
               g_sessions[index].failed_open_cleanup != NULL &&
               !g_sessions[index].failed_open_running &&
               !g_sessions[index].producer_pending &&
               !g_sessions[index].producer_running)
        {
          session = &g_sessions[index];
          session->failed_open_pending = false;
          session->failed_open_running = true;
          cleanup = session->failed_open_cleanup;
          context = session->failed_open_context;
          g_next_producer_index = (index + 1) % OS_CFG_CORE_SESSIONS;
          break;
        }
    }
#else
  (void)offset;
  (void)index;
#endif

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (session == NULL)
    {
      return os_typed_result(OS_NOT_FOUND);
    }

  if (cleanup != NULL)
    {
      result = cleanup(context, session);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      session->failed_open_running = false;
      safe = result.code == OS_OK &&
             session->producer_worker == NULL &&
             !session->producer_pending &&
             !session->producer_running &&
             !session->producer_lease_held &&
             session->active_leases == 0;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (safe)
        {
          typed_session_free(session);
        }

      return os_typed_result(OS_OK);
    }

  worker(context);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  session->producer_running = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&session->changed);
  if (session->failed_open)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      session->failed_open_pending = true;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_engine_notify();
    }
  return os_typed_result(OS_OK);
}

bool os_typed_session_producers_event_slot_available_locked(void)
{
  uint32_t i;
  bool wake = false;

  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      if (g_sessions[i].producer_wait_event_slot &&
          g_sessions[i].producer_worker != NULL &&
          g_sessions[i].state != TYPED_SESSION_FREE &&
          g_sessions[i].state != TYPED_SESSION_CLOSED)
        {
          g_sessions[i].producer_wait_event_slot = false;
          g_sessions[i].producer_pending = true;
          wake = true;
        }
    }

  return wake;
}

void os_typed_session_event_slot_wake_waiters(void)
{
  irqstate_t flags;
  uint32_t i;
  bool wake;

  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      wake = g_sessions[i].close_wait_event_slot;
      g_sessions[i].close_wait_event_slot = false;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (wake)
        {
          nxsem_post(&g_sessions[i].changed);
        }
    }
}

os_result os_session_core_release(struct os_session_core *session)
{
  return os_typed_session_release(session);
}

os_session_id os_typed_session_id(struct os_session_core *session)
{
  return session == NULL ? 0 : session->id;
}

os_device_id os_typed_session_device_id(struct os_session_core *session)
{
  return session == NULL ? 0 : session->device_id;
}

os_descriptor_id os_typed_session_descriptor(struct os_session_core *session)
{
  return session == NULL ? 0 : session->descriptor_id;
}

uint32_t os_typed_session_open_flags(struct os_session_core *session)
{
  return session == NULL ? 0 : session->open_flags;
}

os_result os_typed_session_backend(struct os_session_core *session,
                                   os_family_id family_id,
                                   const struct os_typed_backend **out)
{
  if (session == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (session->family_id != family_id)
    {
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  *out = session->backend;
  return os_typed_result(OS_OK);
}

os_result os_typed_session_snapshot(
    struct os_session_core *session,
    const os_platform_snapshot **out_snapshot, os_epoch *out_epoch)
{
  os_typed_publication_frame *frame;
  os_result result;
  irqstate_t flags;

  if (session == NULL || out_snapshot == NULL || out_epoch == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out_snapshot = NULL;
  *out_epoch = 0;
  result = os_typed_session_hold_internal(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPENING &&
      session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release_internal(session);
      return os_typed_result(OS_UNAVAILABLE);
    }

  frame = os_typed_binding_frame(session->binding_ref);
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame == NULL || os_typed_publication_epoch(frame) != session->epoch)
    {
      os_typed_session_release_internal(session);
      return os_typed_result(OS_REMOVED);
    }

  *out_snapshot = os_typed_publication_snapshot(frame);
  *out_epoch = session->epoch;
  os_typed_session_release_internal(session);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_default_get(
    struct os_session_core *session, os_typed_source_key key,
    const void **out_view, uint32_t *out_view_bytes)
{
  os_typed_publication_frame *frame;
  const os_platform_snapshot *snapshot;
  os_device_id device_id;
  uint32_t binding_id;
  uint32_t role;
  uint32_t default_index;
  os_result result;
  irqstate_t flags;

  if (session == NULL || out_view == NULL || out_view_bytes == NULL ||
      key.record_id == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out_view = NULL;
  *out_view_bytes = 0;
  result = os_typed_session_hold_internal(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPENING &&
      session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release_internal(session);
      return os_typed_result(OS_UNAVAILABLE);
    }

  frame = os_typed_binding_frame(session->binding_ref);
  device_id = session->device_id;
  binding_id = session->binding_id;
  role = session->role;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame == NULL || os_typed_publication_epoch(frame) != session->epoch)
    {
      os_typed_session_release_internal(session);
      return os_typed_result(OS_REMOVED);
    }

  snapshot = os_typed_publication_snapshot(frame);
  result = os_typed_config_snapshot_default_find(snapshot, device_id,
                                                  binding_id, role,
                                                  &default_index);
  if (result.code != OS_OK)
    {
      os_typed_session_release_internal(session);
      return result;
    }

  result = os_typed_config_snapshot_typed_get(snapshot, default_index,
                                                binding_id, key, out_view,
                                                out_view_bytes);
  os_typed_session_release_internal(session);
  return result;
}

os_result os_typed_session_uart_capacity(
    struct os_session_core *session, const os_cfg_uart_capacity **out)
{
  os_typed_publication_frame *frame;
  const os_platform_snapshot *snapshot;
  os_device_id device_id;
  os_result result;
  irqstate_t flags;

  if (session == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_session_hold_internal(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPENING &&
      session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release_internal(session);
      return os_typed_result(OS_UNAVAILABLE);
    }

  frame = os_typed_binding_frame(session->binding_ref);
  device_id = session->device_id;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame == NULL || os_typed_publication_epoch(frame) != session->epoch)
    {
      os_typed_session_release_internal(session);
      return os_typed_result(OS_REMOVED);
    }

  snapshot = os_typed_publication_snapshot(frame);
  result = os_typed_config_uart_capacity(snapshot, device_id, out);
  os_typed_session_release_internal(session);
  return result;
}

void os_typed_session_request_added(struct os_session_core *session,
                                    bool has_callback)
{
  session->active_requests++;
  if (has_callback)
    {
      session->callback_pending++;
    }
}

void os_typed_session_request_done(struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  session->active_requests--;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&session->changed);
}

void os_typed_session_callback_done(struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  session->callback_pending--;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&session->changed);
}

os_result os_session_core_request_close(struct os_session_core *session)
{
  irqstate_t flags;
  os_result result;

  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state == TYPED_SESSION_OPEN)
    {
      session->state = TYPED_SESSION_PREFLIGHT;
    }
  else if (session->state == TYPED_SESSION_PREFLIGHT)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }
  else
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_OK);
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  result = session->backend->preclose == NULL ? os_typed_result(OS_OK) :
           session->backend->preclose(session->backend->context, session);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (result.code != OS_OK)
    {
      session->state = TYPED_SESSION_OPEN;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      nxsem_post(&session->changed);
      return result;
    }

  session->state = TYPED_SESSION_CLOSING;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_request_stop_session(session);
}

static os_result typed_close_retained_result(struct os_session_core *session,
                                             os_result result)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  result.flags = os_typed_request_session_retained_flags_locked(session);
  if (session->active_leases != 0)
    {
      result.flags |= OS_RESULT_BUFFER_RETAINED;
    }

  if (session->callback_pending != 0 ||
      session->active_controls != 0 ||
      session->producer_pending || session->producer_running ||
      session->producer_wait_event_slot)
    {
      result.flags |= OS_RESULT_CONTEXT_RETAINED;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

os_result os_session_core_close(struct os_session_core *session,
                                os_deadline deadline)
{
  os_result result;
  irqstate_t flags;
  bool ready;
  bool retry_producer;

  if (session == NULL || os_typed_in_dispatcher() ||
      up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  retry_producer = session->state == TYPED_SESSION_CLOSING &&
                   session->producer_lease_held &&
                   session->producer_worker != NULL &&
                   !session->producer_pending &&
                   !session->producer_running;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  result = os_session_core_request_close(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (retry_producer)
    {
      (void)os_typed_session_producer_notify(session);
    }

  if (session->close_finalize != NULL)
    {
      for (;;)
        {
          flags = spin_lock_irqsave(&g_typed_core_lock);
          if (session->close_finalized)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              break;
            }

          ready = session->active_requests == 0 &&
                  session->callback_pending == 0 &&
                  !session->producer_lease_held &&
                  !session->producer_pending &&
                  !session->producer_running &&
                  !session->producer_wait_event_slot &&
                  !session->close_claimed;
          if (ready)
            {
              session->close_claimed = true;
            }

          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          if (ready)
            {
              result = session->close_finalize(
                  session->close_finalize_context, session);
              flags = spin_lock_irqsave(&g_typed_core_lock);
              session->close_claimed = false;
              if (result.code == OS_OK)
                {
                  session->close_finalized = true;
                }

              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              if (result.code == OS_OK)
                {
                  nxsem_post(&session->changed);
                  break;
                }

              if (result.code != OS_BUSY)
                {
                  return result;
                }

              result = os_typed_session_event_slot_wait(session, deadline);
              if (result.code != OS_OK)
                {
                  return typed_close_retained_result(session, result);
                }

              continue;
            }

          result = os_typed_wait_changed(&session->changed, deadline);
          if (result.code != OS_OK)
            {
              return typed_close_retained_result(session, result);
            }
        }
    }

  os_typed_subscription_close_session(session);
  result = os_typed_subscription_drain_session(session, deadline);
  if (result.code != OS_OK)
    {
      return result;
    }

  for (;;)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (session->state == TYPED_SESSION_CLOSED)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }

      ready = session->active_requests == 0 &&
              session->callback_pending == 0 &&
              session->active_controls == 0 &&
              session->active_leases == 0 &&
              !session->producer_pending && !session->producer_running &&
              !session->producer_wait_event_slot &&
              !session->close_claimed;
      if (ready)
        {
          session->close_claimed = true;
        }
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (ready)
        {
          result = session->backend->close(session->backend->context, session);
          if (result.code != OS_OK)
            {
              flags = spin_lock_irqsave(&g_typed_core_lock);
              session->close_claimed = false;
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              nxsem_post(&session->changed);
              return result;
            }

          flags = spin_lock_irqsave(&g_typed_core_lock);
          session->state = TYPED_SESSION_CLOSED;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          nxsem_post(&session->changed);
          return os_typed_result(OS_OK);
        }

      result = os_typed_wait_changed(&session->changed, deadline);
      if (result.code != OS_OK)
        {
          return typed_close_retained_result(session, result);
        }
    }
}
