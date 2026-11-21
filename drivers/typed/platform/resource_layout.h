/* TargetAbi fixed-stride resource headers; ledger rows are separate pools. */
#ifndef __DRIVERS_TYPED_PLATFORM_RESOURCE_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_RESOURCE_LAYOUT_H

#include "resource_internal.h"
#include <nuttx/typed/memory.h>

struct os_provider_transaction
{
  os_resource_key key;
  os_epoch epoch;
  struct os_provider *provider;
  uint32_t stage;
  bool active;
};

struct stable_resource_entity
{
  os_resource_key key;
  struct os_provider *provider;
  const struct os_resource_node_ops *ops;
  uint32_t frame_refs;
  uint32_t provider_refs;
  uint32_t run_refs;
  uint32_t retention_refs;
  bool used;
};

struct graph_node
{
  struct os_resource_node_spec spec;
  struct stable_resource_entity *entity;
  struct os_provider *provider;
  const struct os_resource_node_ops *ops;
  uint32_t order;
};

struct graph_edge
{
  uint16_t child;
  uint16_t parent;
  uint32_t constraint_index;
};

enum ledger_state
{
  LEDGER_EMPTY,
  LEDGER_PENDING,
  LEDGER_ACQUIRED,
  LEDGER_RELEASED
};

struct ledger_entry
{
  uint16_t node_index;
  uint8_t state;
  uint8_t use;
  bool retained;
  uint8_t attempted;
  uint32_t constraint_index;
  void *dma_token;
  os_dma_channel_info dma_info;
};

struct os_resource_group
{
  bool used;
  bool releasing;
  bool boot_private;
  struct os_typed_publication_frame *frame;
  const struct os_resource_graph_view *staged_graph;
  void *blocker;
  os_epoch epoch;
  os_device_id consumer;
  uint64_t generation;
  struct ledger_entry *entries;
  uint32_t entry_count;
};

struct os_resource_lease
{
  bool used;
  struct os_resource_group *group;
};

struct fault_record
{
  bool used;
  os_result cause;
  os_result rollback_error;
  struct os_resource_group ledger;
};

#endif
