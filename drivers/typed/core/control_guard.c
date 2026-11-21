#include "session_private.h"
#include "control_guard_layout.h"
#include "publication_internal.h"
#include "../platform/memory_internal.h"

#include <string.h>
#include <nuttx/irq.h>
#include <generated/typed/product_profile.h>

static struct os_control_call_guard g_guards[OS_CFG_CORE_CONTROL_GUARDS];

os_result os_typed_control_guard_placement_check(void)
{
  return os_typed_internal_range_check(g_guards, sizeof(g_guards));
}

os_result os_session_control_enter(struct os_session_core *session,
                                   struct os_control_call_guard **out)
{
  irqstate_t flags;
  uint32_t i;
  os_result result;
  os_typed_publication_frame *execution_frame = NULL;
  os_epoch execution_epoch;

  if (session == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  result = os_typed_session_execution_acquire(session,
      &execution_frame, &execution_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_registry_control_claim_locked(session,
                                                  execution_frame);
  if (result.code != OS_OK)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return result;
    }

  for (i = 0; i < OS_CFG_CORE_CONTROL_GUARDS; i++)
    {
      if (!g_guards[i].used)
        {
          g_guards[i].used = true;
          g_guards[i].quiesced = false;
          g_guards[i].session = session;
          g_guards[i].execution_frame = execution_frame;
          g_guards[i].epoch = execution_epoch;
          g_guards[i].generation = session->generation;
          session->active_controls++;
          *out = &g_guards[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  os_typed_registry_control_leave_locked(session, execution_frame);
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(execution_frame);
  return os_typed_result(OS_NO_MEMORY);
}

os_result os_session_control_mark_quiesced(struct os_control_call_guard *guard)
{
  irqstate_t flags;

  if (guard == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!guard->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  guard->quiesced = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_session_control_leave(struct os_control_call_guard *guard)
{
  struct os_session_core *session;
  os_typed_publication_frame *execution_frame;
  irqstate_t flags;

  if (guard == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!guard->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (!guard->quiesced)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  session = guard->session;
  execution_frame = guard->execution_frame;
  session->active_controls--;
  os_typed_registry_control_leave_locked(session, execution_frame);
  memset(guard, 0, sizeof(*guard));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(execution_frame);
  nxsem_post(&session->changed);
  os_typed_registry_gate_wake();
  return os_typed_result(OS_OK);
}
