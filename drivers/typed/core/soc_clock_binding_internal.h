#ifndef __DRIVERS_TYPED_CORE_SOC_CLOCK_BINDING_INTERNAL_H
#define __DRIVERS_TYPED_CORE_SOC_CLOCK_BINDING_INTERNAL_H

#include <nuttx/typed/types.h>
#include <stdbool.h>

os_result os_typed_clock_binding_retry_faults(void);
bool os_typed_clock_binding_fault_pending(os_deadline *next_due);

#endif
