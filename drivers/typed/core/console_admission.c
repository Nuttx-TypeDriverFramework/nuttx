#include "console_admission.h"
#include "publication_internal.h"
#include "session_private.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"

#include <nuttx/irq.h>

#define TYPED_CONSOLE_ALLOC(n) ((n) == 0 ? 1 : (n))

static struct os_typed_console_admission *
    g_console_admissions[TYPED_CONSOLE_ALLOC(OS_CFG_CONSOLES_COUNT)];

os_result os_typed_console_admit_uart_view(
    const void *uart_view, struct os_typed_console_admission *token,
    const os_cfg_console_capacity **capacity)
{
  const struct os_typed_registry_instance *device;
  const os_cfg_console_capacity *row;
  struct os_session_core *session;
  os_typed_publication_frame *frame;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  uint32_t free_index = OS_CFG_CONSOLES_COUNT;

  if (uart_view == NULL || token == NULL || capacity == NULL || token->active)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *capacity = NULL;
  result = os_typed_view_session(uart_view, OS_FAMILY_UART, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, session->device_id,
                                             session->generation, &device);
  if (result.code != OS_OK || device->epoch != session->epoch ||
      device->family_id != OS_FAMILY_UART ||
      device->state != OS_DEVICE_STATE_READY ||
      session->epoch != os_typed_publication_epoch(frame))
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_REMOVED);
    }

  result = os_typed_config_console_capacity(
      os_typed_publication_snapshot(frame), session->device_id, &row);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  result = os_typed_session_hold_internal(session);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPEN ||
      os_typed_registry_gate_closed_locked() ||
      session->device_id != device->device_id ||
      session->generation != device->generation ||
      session->epoch != device->epoch)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release_internal(session);
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CONSOLES_COUNT; i++)
    {
      if (g_console_admissions[i] == NULL)
        {
          if (free_index == OS_CFG_CONSOLES_COUNT)
            {
              free_index = i;
            }
        }
      else if (g_console_admissions[i]->device_id == session->device_id)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          os_typed_session_release_internal(session);
          os_typed_publication_release(frame);
          return os_typed_result(OS_BUSY);
        }
    }

  if (free_index == OS_CFG_CONSOLES_COUNT)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release_internal(session);
      os_typed_publication_release(frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  token->active = true;
  token->releasing = false;
  token->session_ref_held = true;
  token->frame_ref_held = true;
  token->device_id = session->device_id;
  token->generation = session->generation;
  token->epoch = session->epoch;
  token->frame = frame;
  token->session = session;
  token->capacity = row;
  g_console_admissions[free_index] = token;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

  if (!os_typed_publication_is_active(frame))
    {
      result = os_typed_console_admission_release(token);
      return result.code == OS_OK ? os_typed_result(OS_REMOVED) : result;
    }

  *capacity = row;
  return os_typed_result(OS_OK);
}

os_result os_typed_console_admission_release(
    struct os_typed_console_admission *token)
{
  os_typed_publication_frame *frame;
  struct os_session_core *session;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (token == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!token->active || token->releasing)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(token->active ? OS_BUSY :
                             OS_INVALID_CONTEXT);
    }

  for (i = 0; i < OS_CFG_CONSOLES_COUNT; i++)
    {
      if (g_console_admissions[i] == token)
        {
          break;
        }
    }

  if (i == OS_CFG_CONSOLES_COUNT)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  token->releasing = true;
  frame = token->frame;
  session = token->session;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

  /* A live token owns both refs. Their valid release paths return OK even
   * when retired-frame disposal is deferred; keep RX exclusivity reserved
   * until both have actually been dropped. */
  if (token->session_ref_held)
    {
      result = os_typed_session_release_internal(session);
      if (result.code != OS_OK)
        {
          goto retry;
        }

      token->session_ref_held = false;
    }

  if (token->frame_ref_held)
    {
      result = os_typed_publication_release(frame);
      if (result.code != OS_OK)
        {
          goto retry;
        }

      token->frame_ref_held = false;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  g_console_admissions[i] = NULL;
  token->active = false;
  token->releasing = false;
  token->frame = NULL;
  token->session = NULL;
  token->capacity = NULL;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);

retry:
  flags = spin_lock_irqsave(&g_typed_core_lock);
  token->releasing = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

bool os_typed_console_affected_busy(const os_device_id *devices,
                                    uint32_t count)
{
  irqstate_t flags;
  uint32_t i;
  uint32_t j;
  bool busy = false;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CONSOLES_COUNT && !busy; i++)
    {
      if (g_console_admissions[i] == NULL)
        {
          continue;
        }

      for (j = 0; j < count; j++)
        {
          if (g_console_admissions[i]->device_id == devices[j])
            {
              busy = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return busy;
}

os_result os_typed_console_admission_pool_placement_check(void)
{
  return os_typed_internal_range_check(g_console_admissions,
                                        sizeof(g_console_admissions));
}
