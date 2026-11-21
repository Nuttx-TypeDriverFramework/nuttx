/* Sole typed Boot/transition coordinator entry used by selected P6 glue. */
#ifndef __DRIVERS_TYPED_CONFIG_CONFIG_COORDINATOR_H
#define __DRIVERS_TYPED_CONFIG_CONFIG_COORDINATOR_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

os_result os_typed_config_boot_start(const os_platform_snapshot *snapshot,
                                     os_deadline deadline);
/* Borrowed while the sole Boot coordinator calls selected BSP callbacks. */
os_result os_typed_config_boot_candidate_snapshot(
    const os_platform_snapshot **out);

#endif
