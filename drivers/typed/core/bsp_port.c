#include "session_private.h"

#include <nuttx/irq.h>
#include <nuttx/typed/bsp.h>

static const os_bsp_boot_ops *g_boot_ops;
static void *g_boot_context;
static bool g_boot_frozen;

os_result os_bsp_register_boot_ops(const os_bsp_boot_ops *ops, void *context)
{
  irqstate_t flags;

  if (ops == NULL || ops->abi.abi_size < sizeof(*ops) ||
      ops->abi.abi_major != 1 || ops->initialize_internal_memory == NULL ||
      ops->register_providers == NULL ||
      ops->register_family_backends == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_boot_frozen || g_boot_ops != NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(g_boot_frozen ? OS_BUSY : OS_CONFIG_CONFLICT);
    }

  g_boot_ops = ops;
  g_boot_context = context;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

void os_typed_bsp_freeze_registration(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  g_boot_frozen = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

os_result os_typed_bsp_boot_invoke(uint32_t stage, os_descriptor_id target,
                                   os_deadline deadline)
{
  const os_bsp_boot_ops *ops;
  void *context;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  ops = g_boot_ops;
  context = g_boot_context;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (ops == NULL)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  switch (stage)
    {
      case OS_TYPED_BSP_INTERNAL_MEMORY:
        return ops->initialize_internal_memory(context);
      case OS_TYPED_BSP_REGISTER_PROVIDERS:
        return ops->register_providers(context);
      case OS_TYPED_BSP_REGISTER_BACKENDS:
        return ops->register_family_backends(context);
      case OS_TYPED_BSP_EXTERNAL_MEMORY:
        return ops->initialize_boot_external_memory == NULL ?
               os_typed_result(OS_UNSUPPORTED) :
               ops->initialize_boot_external_memory(context, target,
                                                    deadline);
      default:
        return os_typed_result(OS_INVALID_ARGUMENT);
    }
}
