/* Fixed-shape epoch transition row for target ABI probing. */
#ifndef __DRIVERS_TYPED_CORE_REGISTRY_EPOCH_LAYOUT_H
#define __DRIVERS_TYPED_CORE_REGISTRY_EPOCH_LAYOUT_H

#include "publication_layout.h"

struct os_registry_epoch_transition
{
  bool used;
  bool published;
  bool boot_ready_published;
  os_platform_config_owner *owner;
  os_typed_publication_frame *source_frame;
  const os_platform_snapshot *source;
  const os_platform_snapshot *candidate;
  os_platform_report *source_report;
  os_platform_report *actual_report;
  os_epoch source_epoch;
  os_epoch effective_epoch;
  const os_platform_device *source_devices;
  const os_platform_device *candidate_devices;
  uint32_t source_device_count;
  uint32_t candidate_device_count;
  const os_platform_resource *source_resources;
  const os_platform_resource *candidate_resources;
  uint32_t source_resource_count;
  uint32_t candidate_resource_count;
  const os_platform_dependency *source_dependencies;
  const os_platform_dependency *candidate_dependencies;
  uint32_t source_dependency_count;
  uint32_t candidate_dependency_count;
  const os_platform_resource_ref *source_refs;
  const os_platform_resource_ref *candidate_refs;
  uint32_t source_ref_count;
  uint32_t candidate_ref_count;
  bool *source_resource_changed;
  bool *candidate_resource_changed;
  os_device_id *affected;
  uint32_t affected_count;
};

#endif
