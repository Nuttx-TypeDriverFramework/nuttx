#include "session_private.h"

#include <nuttx/irq.h>
#include <nuttx/typed/device.h>
#include <generated/typed/product_profile.h>

struct os_platform_config_owner
{
  bool held;
  uint64_t generation;
};

static struct os_platform_config_owner g_owner;
static sem_t g_owner_changed = SEM_INITIALIZER(0);
static uint32_t g_owner_waiters;

os_result os_platform_config_owner_acquire(os_deadline deadline,
                                            os_platform_config_owner **out)
{
  irqstate_t flags;
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (;;)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (!g_owner.held)
        {
          g_owner.held = true;
          g_owner.generation++;
          if (g_owner.generation == 0)
            {
              g_owner.generation++;
            }

          *out = &g_owner;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }

      if (g_owner_waiters == OS_CFG_CORE_OWNER_WAITERS)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_NO_MEMORY);
        }

      g_owner_waiters++;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      result = os_typed_wait_changed(&g_owner_changed, deadline);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      g_owner_waiters--;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (result.code != OS_OK)
        {
          return result;
        }
    }
}

os_result os_platform_config_owner_release(os_platform_config_owner *owner)
{
  irqstate_t flags;
  uint32_t waiters;

  if (owner == NULL || owner != &g_owner)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!g_owner.held)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  g_owner.held = false;
  waiters = g_owner_waiters;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  while (waiters-- > 0)
    {
      nxsem_post(&g_owner_changed);
    }

  return os_typed_result(OS_OK);
}

bool os_typed_config_owner_valid(os_platform_config_owner *owner)
{
  irqstate_t flags;
  bool valid;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  valid = owner == &g_owner && g_owner.held;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return valid;
}
