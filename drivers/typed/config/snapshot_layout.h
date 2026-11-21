/* Fixed-shape snapshot records for the target ABI layout probe. */
#ifndef __DRIVERS_TYPED_CONFIG_SNAPSHOT_LAYOUT_H
#define __DRIVERS_TYPED_CONFIG_SNAPSHOT_LAYOUT_H

#include <nuttx/typed/platform.h>
#include "../core/internal.h"
#include <stdbool.h>
#include <stdint.h>

struct alias_owner_index
{
  os_device_id device_id;
  uint32_t first;
  uint32_t count;
};

struct typed_slot
{
  uint32_t namespace_binding_id;
  uint32_t record_id;
  uint32_t binding_id;
  uint32_t view_bytes;
  const void *view;
  bool filled;
};

struct os_platform_binding_options
{
  const struct os_platform_snapshot *snapshot;
  const uint8_t *bytes;
  uint32_t default_index;
  uint32_t byte_length;
  uint32_t binding_id;
  uint16_t major;
  uint16_t minor;
  bool used;
};

struct os_platform_snapshot
{
  struct os_platform_snapshot *next;
  uint32_t refs;
  uint32_t length;
  bool sealed;
  uint8_t *bytes;
  const char **alias_paths;
  struct alias_owner_index *alias_index;
  uint32_t alias_count;
  uint32_t device_count;
  const void *console_rows;
  uint32_t console_count;
  const void *device_capacity_rows;
  uint32_t device_capacity_count;
  const void *uart_rows;
  uint32_t uart_count;
  struct typed_slot *typed_slots;
  uint32_t default_slot_count;
  uint32_t resource_slot_count;
  struct os_epoch_descriptor_interfaces *interface_index;
  uint32_t interface_index_count;
  struct os_epoch_interface_entry *interface_entries;
  uint32_t interface_entry_count;
  bool interfaces_ready;
  struct os_platform_binding_options *binding_handles;
  uint32_t binding_handle_count;
  os_platform_clock_attachment *clock_attachments;
  uint32_t clock_attachment_count;
  uint32_t clock_attachment_capacity;
  uint8_t *arena;
  uint32_t arena_bytes;
  uint32_t arena_used;
};

#endif
