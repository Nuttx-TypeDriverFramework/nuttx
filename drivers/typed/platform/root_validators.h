/* Private ROOT typed option validators used by generated Load projection. */
#ifndef __DRIVERS_TYPED_PLATFORM_ROOT_VALIDATORS_H
#define __DRIVERS_TYPED_PLATFORM_ROOT_VALIDATORS_H

#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>

os_result os_dma_validate_route_options(const os_dma_route_options *view,
                                         uint32_t view_bytes);
os_result os_memory_domain_validate_options(
    const os_memory_domain_options *view, uint32_t view_bytes);
os_result os_typed_transport_validate_policy(
    const os_transport_policy_options *view, uint32_t view_bytes);
os_result os_bus_validate_descriptor(
    const os_platform_bus_descriptor *view, uint32_t view_bytes);

#endif
