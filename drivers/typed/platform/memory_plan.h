/* One bounded physical-claim ledger for desired placements and actual rows. */
#ifndef __DRIVERS_TYPED_PLATFORM_MEMORY_PLAN_H
#define __DRIVERS_TYPED_PLATFORM_MEMORY_PLAN_H

#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>
#include <stdbool.h>

struct os_typed_memory_plan;

os_result os_typed_memory_plan_prepare(
    const os_platform_snapshot *snapshot,
    const os_platform_report_view *observed_before_addregion,
    struct os_typed_memory_plan **out);
os_result os_typed_memory_plan_mark_irreversible(
    struct os_typed_memory_plan *plan);
/* Controlled claim view for the BSP precheck; never publish as actual. */
os_result os_typed_memory_plan_preinstall_view(
    struct os_typed_memory_plan *plan,
    const os_platform_report_view *observed_before_addregion,
    const os_platform_report_view **controlled);
os_result os_typed_memory_plan_heap_extent(
    struct os_typed_memory_plan *plan,
    const os_platform_report_view *observed_before_addregion,
    uint32_t index, os_backing_id *backing,
    uintptr_t *cpu_base, size_t *length);
os_result os_typed_memory_plan_merge_final(
    struct os_typed_memory_plan *plan,
    const os_platform_report_view *observed_after_addregion,
    const os_platform_report_view **merged);
os_result os_typed_memory_plan_commit(struct os_typed_memory_plan *plan);
os_result os_typed_memory_plan_discard(struct os_typed_memory_plan *plan,
                                       bool hardware_unchanged);

#endif
