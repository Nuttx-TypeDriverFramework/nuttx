/* Early Boot CLOCK uses the existing critical executor under BootBegin token. */
#ifndef __DRIVERS_TYPED_PLATFORM_ARCH_CRITICAL_INTERNAL_H
#define __DRIVERS_TYPED_PLATFORM_ARCH_CRITICAL_INTERNAL_H

#include <nuttx/typed/backend/arch_critical.h>
#include <stdbool.h>

struct os_registry_epoch_transition;
struct os_platform_snapshot;
struct os_platform_report;

os_result os_typed_arch_critical_boot_preflight(
    const struct os_registry_epoch_transition *transition,
    const struct os_platform_snapshot *snapshot,
    const struct os_platform_report *safe_internal_report,
    const os_arch_critical_plan *plan);
os_result os_typed_arch_critical_boot_execute(
    const struct os_registry_epoch_transition *transition,
    const struct os_platform_snapshot *snapshot,
    const struct os_platform_report *safe_internal_report,
    const os_arch_critical_plan *plan,
    os_arch_critical_result *out);
bool os_typed_arch_critical_in_callback(void);
bool os_typed_arch_critical_retained(void);

#endif
