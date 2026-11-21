/* TargetAbi fixed mapping and diagnostics rows. */
#ifndef __DRIVERS_TYPED_PLATFORM_DMA_MAPPING_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_DMA_MAPPING_LAYOUT_H

#include <nuttx/typed/memory.h>
#include <stdbool.h>
#include <stdint.h>

struct os_dma_mapping
{
  uint8_t state;
  uint8_t route;
  os_device_id device;
  os_platform_report *report;
  void *blocker;
  os_dma_buffer *bounce;
  os_dma_buffer *owned_buffer;
  os_cpu_buffer_range original;
  os_dma_mapping_info info;
  os_backing_id backing;
  uint64_t backing_offset;
  os_master_id cpu_id;
  uint32_t direction;
  uint32_t complete_cache_next;
  os_dma_completion_info completion;
  bool completion_saved;
  bool copy_done;
  bool owned_held;
  bool bounce_held;
  os_result prepare_cause;
  os_result cleanup_error;
  uint64_t cleanup_due_ns;
};

struct diag_slot
{
  os_device_id device;
  os_dma_diagnostics data;
};

#endif
