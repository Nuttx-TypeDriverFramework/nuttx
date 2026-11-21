/* Private memory/report ownership.  The Host profile emits the pool layout. */
#ifndef __DRIVERS_TYPED_PLATFORM_MEMORY_INTERNAL_H
#define __DRIVERS_TYPED_PLATFORM_MEMORY_INTERNAL_H

#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>
#include <stdbool.h>

typedef struct
{
  uint32_t block_bytes;
  uint32_t block_count;
  os_backing_id placement_backing_id;
} os_typed_pool_class_config;

extern const os_typed_pool_class_config
  os_generated_pool_classes[];

typedef struct
{
  uint32_t first;
  uint32_t count;
} os_typed_pool_class_path_span;

extern const os_typed_pool_class_path_span
  os_generated_pool_class_paths[];
extern const os_transport_path_id
  os_generated_pool_permitted_path_ids[];

typedef struct
{
  os_backing_id backing_id;
  uint64_t backing_offset;
  uint32_t block_bytes;
  uint32_t class_index;
} os_typed_pool_block_config;

extern const os_typed_pool_block_config os_generated_pool_blocks[];

/* One row per generated block, independent of retained reports.  The index
 * identifies its canonical backing interval. */
typedef struct
{
  os_dma_buffer *holder;
} os_typed_physical_block_owner;

/* SoC port resolves the executing CPU to the same ID used in the report. */
os_result os_typed_current_cpu_master_id(os_master_id *out);

struct os_typed_publication_frame;
os_result os_typed_report_reserve_candidate(os_platform_report **out);
os_result os_typed_report_normalize_reserved(os_platform_report *slot,
                                             const os_platform_report_view *view,
                                             os_report_error *error);
os_result os_typed_report_stage_retain(os_platform_report *candidate);
os_result os_typed_report_stage_discard(os_platform_report *candidate);
os_result os_typed_report_stage_bind(
    os_platform_report *candidate,
    struct os_typed_publication_frame *frame,
    os_epoch epoch, uint32_t *external_refs);
os_result os_typed_report_owner_drop(os_platform_report *report);
os_result os_typed_report_raw_retain_locked(
    const os_platform_report *report);
os_result os_typed_report_raw_release_locked(os_platform_report *report);
os_result os_typed_report_retain(const os_platform_report *report);
os_result os_typed_report_epoch(const os_platform_report *report,
                                os_epoch *out_epoch);
bool os_typed_report_content_equal(const os_platform_report *a,
                                    const os_platform_report *b);
/* Borrow only while caller holds the report's owning publication frame. */
os_result os_typed_report_view_borrow(const os_platform_report *report,
                                      const os_platform_report_view **out);
bool os_typed_report_backing_equal(const os_platform_report *a,
                                    const os_platform_report *b,
                                    os_backing_id backing);
bool os_typed_report_path_equal(const os_platform_report *a,
                                 const os_platform_report *b,
                                 os_transport_path_id path_id);
os_result os_typed_platform_actual_candidate_collect(
    const os_platform_snapshot *candidate_snapshot,
    os_platform_report **out);
os_result os_typed_internal_range_check(const void *ptr, size_t length);
os_result os_typed_boot_internal_range_check(
    const os_platform_report *safe_internal_report,
    const void *ptr, size_t length);
os_result os_typed_internal_cstring_check(const char *text);
os_result os_typed_transport_path_get(os_transport_path_id path_id,
                                      os_epoch epoch,
                                      os_transport_path_desc *out_path,
                                      os_master_id *out_cpu_id);

/* Switch preflight blocks an affected domain while any mapping is Prepared or
 * Submitted.  The caller holds the same platform transaction gate. */
os_result os_typed_dma_preflight_switch(os_backing_id backing_id,
                                        os_transport_path_id path_id);
os_result os_typed_dma_preflight_devices(const os_device_id *ids,
                                         uint32_t count);
/* Prepare-failed mappings remain in the fixed mapping pool until the core
 * engine has safely returned every retained reference. */
bool os_typed_dma_cleanup_pending(os_deadline *next_due);
os_result os_typed_dma_cleanup_step(os_deadline *next_due, bool *done);
/* Core calls retire after closing that Device generation's admission gate. */
os_result os_typed_dma_diagnostics_retire(os_device_id device);

void os_typed_memory_hooks_freeze(void);
const os_memory_hook_ops *os_typed_memory_hook_find(os_memory_hook_id id);
/* Caller already owns the executable mapping publication gate and has
 * quiesced writers; this performs single-CPU data/instruction synchronization. */
os_result os_typed_memory_publish_executable(os_master_id cpu_id,
                                              uintptr_t address,
                                              uint32_t length,
                                              os_epoch epoch);

os_result os_typed_memory_view_acquire(os_device_id device,
                                       const os_memory_view_info *actual,
                                       os_memory_view **out);
os_result os_typed_memory_view_hold(os_memory_view *view);
os_result os_typed_memory_view_drop(os_memory_view *view);
bool os_typed_memory_view_device_busy(os_device_id device);
bool os_typed_arch_critical_available(void);

os_result os_typed_dma_buffer_take(os_platform_report *report,
                                   os_transport_path_id path,
                                   uint32_t direction, uint32_t length,
                                   os_master_id cpu_id,
                                   os_dma_buffer **out);
os_result os_typed_dma_buffer_hold(os_dma_buffer *buffer);
os_result os_typed_dma_buffer_drop(os_dma_buffer *buffer);
bool os_typed_dma_pool_backing_busy(os_backing_id backing_id);
bool os_typed_dma_pool_path_busy(os_transport_path_id path_id);
bool os_typed_dma_pool_device_busy(const os_device_id *ids,
                                   uint32_t count);
os_dma_buffer *os_typed_dma_buffer_find(const os_cpu_buffer_range *range);
bool os_typed_dma_buffer_is_report(os_dma_buffer *buffer,
                                   os_platform_report *report);

#endif
