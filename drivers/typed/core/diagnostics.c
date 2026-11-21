#include "session_private.h"
#include "diagnostics_layout.h"

#include <nuttx/irq.h>
#include <nuttx/typed/diagnostics.h>
#include <generated/typed/product_profile.h>

#define OS_TYPED_BOOTSTRAP_INITIALIZER(id, major, minor, capabilities) \
  {id, major, minor, capabilities},
static struct typed_compiled_module g_modules[OS_CFG_COMPILED_MODULES] =
{
  OS_TYPED_BOOTSTRAP_MODULE_ROWS(OS_TYPED_BOOTSTRAP_INITIALIZER)
};
#undef OS_TYPED_BOOTSTRAP_INITIALIZER
static uint32_t g_module_count = OS_TYPED_BOOTSTRAP_MODULE_COUNT;
_Static_assert(OS_CFG_COMPILED_MODULES >= OS_TYPED_BOOTSTRAP_MODULE_COUNT,
               "compiled module catalog needs core modules");

os_result os_typed_contract_register(os_module_id module_id,
                                     uint16_t major, uint16_t minor,
                                     uint64_t capabilities)
{
  irqstate_t flags;
  uint32_t i;

  if (module_id == 0 || module_id > OS_MODULE_HOST_CONFIG_COMPILER ||
      major == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < g_module_count; i++)
    {
      if (g_modules[i].id == module_id)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  if (g_module_count == OS_CFG_COMPILED_MODULES)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  g_modules[g_module_count].id = module_id;
  g_modules[g_module_count].major = major;
  g_modules[g_module_count].minor = minor;
  g_modules[g_module_count].capabilities = capabilities;
  g_module_count++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_contract_get_info(os_module_id module_id, os_contract_info *out)
{
  irqstate_t flags;
  uint32_t i;

  if (module_id == 0 || module_id > OS_MODULE_HOST_CONFIG_COMPILER ||
      out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < g_module_count; i++)
    {
      if (g_modules[i].id == module_id)
        {
          out->abi.abi_size = sizeof(*out);
          out->abi.abi_major = 1;
          out->abi.abi_minor = 0;
          out->contract_major = g_modules[i].major;
          out->contract_minor = g_modules[i].minor;
          out->module_id = module_id;
          out->capabilities = g_modules[i].capabilities;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_NOT_FOUND);
}
