/* Fixed-shape stable registry and binding rows for target ABI probing. */
#ifndef __DRIVERS_TYPED_CORE_REGISTRY_LAYOUT_H
#define __DRIVERS_TYPED_CORE_REGISTRY_LAYOUT_H

#include "publication_layout.h"
#include <nuttx/typed/diagnostics.h>

struct typed_registry_node
{
  bool used;
  bool active;
  bool retired;
  bool reaping;
  bool backend_retired;
  bool dma_retired;
  struct os_typed_registry_instance data;
  const os_platform_snapshot *snapshot;
  uint32_t blockers;
  uint32_t controls;
  uint32_t active_requests;
  uint32_t binding_refs;
  uint32_t frame_refs;
  char path[256];
  os_device_diagnostics diagnostics;
};

struct typed_gate_blocker
{
  bool used;
  os_typed_publication_frame *frame;
  os_device_id device_id;
  uint64_t generation;
  os_epoch epoch;
  uint32_t stage;
};

struct os_device_binding_ref
{
  bool used;
  struct typed_registry_node *node;
  os_typed_publication_frame *frame;
  const struct os_typed_backend *backend;
  os_device_binding_info frozen;
};

#endif
