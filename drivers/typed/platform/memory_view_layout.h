/* TargetAbi fixed QSPI mapped-view lease row. */
#ifndef __DRIVERS_TYPED_PLATFORM_MEMORY_VIEW_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_MEMORY_VIEW_LAYOUT_H

#include <nuttx/typed/memory.h>

struct os_memory_view
{
  uint8_t state;
  os_device_id device;
  os_platform_report *report;
  void *blocker;
  uint32_t hardware_refs;
  os_memory_view_info info;
};

#endif
