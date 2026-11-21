/* TargetAbi layout: fixed set/buffer rows and a single physical owner row. */
#ifndef __DRIVERS_TYPED_PLATFORM_DMA_POOL_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_DMA_POOL_LAYOUT_H

#include <nuttx/typed/memory.h>
#include <stdbool.h>
#include <stdint.h>

struct os_dma_buffer
{
  os_platform_report *report;
  uint32_t block_index;
  os_transport_path_id path_id;
  os_device_id device_id;
  void *blocker;
  uint32_t length;
  uint32_t mapping_refs;
  uintptr_t cpu_address;
  bool used;
  bool releasing;
};

struct pool_set
{
  os_platform_report *report;
};

#endif
