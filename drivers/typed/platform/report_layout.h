/* TargetAbi layout: one fixed report header and seven separate row pools. */
#ifndef __DRIVERS_TYPED_PLATFORM_REPORT_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_REPORT_LAYOUT_H

#include <nuttx/typed/memory.h>
#include "../core/publication_internal.h"

struct os_platform_report
{
  uint8_t state;
  uint32_t references;
  uint32_t stage_owner_refs;
  os_epoch epoch;
  os_typed_publication_frame *owner_frame;
  os_platform_report_view view;
  os_memory_region_desc *regions;
  os_bus_master_desc *masters;
  os_master_address_view *views;
  os_master_region_edge *edges;
  os_cpu_memory_snapshot *cpu_state;
  os_memory_reservation *reservations;
  os_transport_path_desc *paths;
};

#endif
