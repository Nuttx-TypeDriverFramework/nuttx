#ifndef __DRIVERS_TYPED_CORE_REGISTRY_EPOCH_H
#define __DRIVERS_TYPED_CORE_REGISTRY_EPOCH_H

#include <stdbool.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/sdmmc.h>

typedef struct os_device_binding_ref os_device_binding_ref;
typedef struct os_registry_epoch_transition os_registry_epoch_transition;

typedef struct
{
  os_abi_header abi;
  os_device_id parent_device_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  uint32_t flags;
} os_dynamic_device_desc;

typedef struct
{
  os_abi_header abi;
  os_device_id device_id;
  uint64_t generation;
  os_epoch configuration_epoch;
  os_descriptor_id descriptor_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
} os_device_binding_info;

typedef struct
{
  os_device_id device_id;
  uint16_t state;
  uint16_t reserved;
  os_result reason;
} os_registry_publish_state;

typedef struct
{
  os_abi_header abi;
  os_epoch effective_epoch;
  uint32_t affected_count;
  uint32_t reserved;
} os_registry_publication_result;

enum os_typed_dynamic_change
{
  OS_TYPED_DYNAMIC_ADD = 1,
  OS_TYPED_DYNAMIC_REMOVE = 2
};

typedef struct
{
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
} os_typed_dynamic_child_type;

typedef struct os_typed_dynamic_child_row
{
  os_device_id device_id;
  uint64_t generation;
  os_descriptor_id descriptor_id;
  os_device_id parent_device_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  const char *path;
} os_typed_dynamic_child_row;

os_result os_typed_dynamic_pair_reserve(
    os_epoch expected_source, os_device_id ready_host_parent,
    const os_typed_dynamic_child_type *card_type,
    const os_typed_dynamic_child_type *block_type,
    os_device_info *card_out, os_device_info *block_out);
os_result os_typed_dynamic_pair_registration_begin(
    os_epoch expected_source, const os_typed_dynamic_child_row *rows,
    uint32_t row_count, const os_sd_card_info *card_candidate,
    const os_platform_snapshot **snapshot_out);
os_result os_typed_dynamic_children_publish(
    os_epoch expected_source, enum os_typed_dynamic_change change,
    const os_typed_dynamic_child_row *rows, uint32_t row_count,
    os_platform_report *actual_candidate,
    os_registry_publication_result *out);
os_result os_typed_dynamic_publish_finish(
    os_epoch expected_source, os_device_id card_device_id,
    os_device_id block_device_id);

os_result os_registry_dynamic_reserve(const os_dynamic_device_desc *description,
                                      os_device_info *out);
os_result os_registry_dynamic_discard(os_device_id device_id,
                                      uint64_t generation);
os_result os_registry_descriptor_acquire(os_descriptor_id descriptor_id,
                                        os_epoch expected_epoch,
                                        os_family_id expected_family,
                                        uint32_t expected_binding_id,
                                        uint32_t expected_role,
                                        os_device_binding_ref **out);
os_result os_registry_descriptor_get_info(os_device_binding_ref *binding,
                                          os_device_binding_info *out);
os_result os_registry_descriptor_release(os_device_binding_ref *binding);

os_result os_registry_epoch_prepare(os_platform_config_owner *owner,
                                    const os_platform_snapshot *candidate,
                                    os_epoch expected_source,
                                    os_registry_epoch_transition **out);
/* Boot uses the same one transition slot and publisher, with source epoch 0. */
os_result os_typed_registry_boot_begin(const os_platform_snapshot *snapshot,
                                       os_registry_epoch_transition **out);
os_result os_typed_registry_boot_abort(
    os_registry_epoch_transition *transition, bool hardware_restored);
/* Private epoch-zero authority for early Boot CLOCK callbacks. */
os_result os_typed_registry_boot_token_validate(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot);
os_result os_registry_epoch_get_affected(
    os_registry_epoch_transition *transition,
    const os_device_id **devices, uint32_t *count);
os_result os_registry_epoch_publish(os_registry_epoch_transition *transition,
                                    const os_platform_report *actual_report,
                                    const os_registry_publish_state *states,
                                    uint32_t count,
                                    os_registry_publication_result *out);
os_result os_registry_epoch_restore(os_registry_epoch_transition *transition,
                                    const os_platform_report *actual_report,
                                    const os_registry_publish_state *states,
                                    uint32_t count,
                                    os_registry_publication_result *out);
os_result os_registry_epoch_finish(os_registry_epoch_transition *transition);
os_result os_typed_registry_device_state_publish(
    os_epoch expected_source, os_device_id device_id, uint16_t state,
    os_result reason, os_platform_report *actual_candidate,
    os_registry_publication_result *out);
os_result os_typed_registry_private_abort(
    os_epoch expected_source, const os_device_id *affected,
    uint32_t affected_count, bool hardware_restored);

#endif
