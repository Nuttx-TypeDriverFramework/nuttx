/* Fixed-shape private publication types for the target ABI layout probe.
 * Product counts size separate pools, never these C object shapes. */
#ifndef __DRIVERS_TYPED_CORE_PUBLICATION_LAYOUT_H
#define __DRIVERS_TYPED_CORE_PUBLICATION_LAYOUT_H

#include "internal.h"
#include "registry_epoch.h"
#include "../platform/resource_internal.h"
#include "../../../fs/inode/fs_typed_namespace.h"
#include <nuttx/typed/diagnostics.h>
#include <nuttx/typed/runtime_services.h>

typedef struct os_typed_publication_frame os_typed_publication_frame;
typedef struct os_typed_publication_stage os_typed_publication_stage;

struct typed_publication_device
{
  struct os_typed_registry_instance identity;
  struct os_typed_backend backend;
  const struct os_typed_backend *resolved_backend;
  bool backend_registered;
  os_result reason;
};

struct typed_publication_path
{
  const char *path;
  os_device_id device_id;
  uint64_t generation;
  bool alias;
};

struct typed_publication_device_runtime
{
  uint32_t active_requests;
  uint32_t controls;
  bool backend_retired;
  bool dma_retired;
  bool node_released;
  os_device_diagnostics diagnostics;
};

struct os_typed_publication_frame
{
  bool used;
  bool committed;
  bool retired;
  bool retire_release_pending;
  bool disposing;
  uint32_t references;
  os_epoch epoch;
  const os_platform_snapshot *snapshot;
  os_platform_report *report;
  struct os_resource_graph_view graph_header;
  void *graph;
  void (*graph_dispose)(void *);
  uint32_t device_count;
  uint32_t path_count;
  uint32_t graph_node_count;
  uint32_t graph_edge_count;
  struct typed_publication_device *devices;
  struct typed_publication_device_runtime *runtime;
  struct typed_publication_path *paths;
  const char **claim_paths;
  struct os_resource_graph_node_view *graph_node_view;
  struct os_resource_graph_edge_view *graph_edge_view;
};

struct os_typed_publication_stage
{
  bool used;
  bool sealed;
  bool attached;
  bool effects_started;
  uint32_t kind;
  os_registry_epoch_transition *transition;
  os_runtime_service_transition *services;
  os_typed_publication_frame *frame;
  os_epoch source_epoch;
  os_epoch reserved_epoch;
  os_platform_report *reserved_report;
  os_typed_namespace_claim_token path_claim;
};

#endif
