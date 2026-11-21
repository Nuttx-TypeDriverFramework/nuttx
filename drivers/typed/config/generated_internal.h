/* Narrow selected-product entry points emitted by platform-bsp-bindings.c. */
#ifndef __DRIVERS_TYPED_CONFIG_GENERATED_INTERNAL_H
#define __DRIVERS_TYPED_CONFIG_GENERATED_INTERNAL_H

#include <nuttx/typed/platform.h>
#include <generated/typed/product_profile.h>
#include "../core/registry_epoch.h"
#include <stddef.h>
#include <stdint.h>

os_result os_generated_platform_instances_register(
    const os_platform_snapshot *snapshot);
os_result os_generated_platform_registered_states(
    const os_platform_snapshot *snapshot, os_registry_publish_state *rows,
    uint32_t capacity, uint32_t *count);
os_result os_generated_platform_boot(os_deadline deadline);
#if OS_CFG_EXTERNAL_HEAP_ADMIT
os_result os_generated_platform_heap_precheck(
    os_backing_id backing_id, uintptr_t cpu_base, size_t length,
    const os_platform_report_view *observed);
void os_generated_platform_heap_apply(
    os_backing_id backing_id, uintptr_t cpu_base, size_t length);
os_result os_generated_platform_heap_postcheck(
    os_backing_id backing_id, uintptr_t cpu_base, size_t length);
os_result os_generated_platform_internal_occupied_bytes(uint64_t *out);
#endif

#endif
