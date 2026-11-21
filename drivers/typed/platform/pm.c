#include <nuttx/irq.h>
#include <nuttx/typed/pm.h>

#include "../core/internal.h"

/* PM admission remains closed until the platform switch owner exports its
 * shared transaction gate and device quiesce/restore ledger. */
static os_result pm_result(uint32_t code)
{
  os_result r = {code, OS_DOMAIN_PLATFORM, 0, 0};
  return r;
}

os_result os_pm_begin(const os_pm_options *options, os_pm_transition **out)
{
  if (out)
    {
      *out = NULL;
    }

  if (!options || !out || options->abi.abi_size != sizeof(*options) ||
      options->abi.abi_major != 1 || !options->root || options->reserved2 ||
      (options->target != OS_PM_TARGET_IDLE &&
       options->target != OS_PM_TARGET_SUSPEND &&
       options->target != OS_PM_TARGET_RESUME))
    {
      return pm_result(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return pm_result(OS_INVALID_CONTEXT);
    }

  return pm_result(OS_UNSUPPORTED);
}

os_result os_pm_wait(os_pm_transition *transition, os_deadline deadline,
                     os_pm_result *out)
{
  (void)deadline;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return pm_result(OS_INVALID_CONTEXT);
    }

  return pm_result(transition && out ? OS_UNSUPPORTED : OS_INVALID_ARGUMENT);
}

os_result os_pm_get_result(os_pm_transition *transition, os_pm_result *out)
{
  return pm_result(transition && out ? OS_UNSUPPORTED : OS_INVALID_ARGUMENT);
}

os_result os_pm_cancel(os_pm_transition *transition)
{
  return pm_result(transition ? OS_UNSUPPORTED : OS_INVALID_ARGUMENT);
}

os_result os_pm_release(os_pm_transition *transition)
{
  return pm_result(transition ? OS_UNSUPPORTED : OS_INVALID_ARGUMENT);
}
