/* Private borrowed views of a fully validated, owned platform snapshot. */
#ifndef __DRIVERS_TYPED_CONFIG_INTERNAL_H
#define __DRIVERS_TYPED_CONFIG_INTERNAL_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <generated/typed/product_profile.h>
#include <generated/typed/typed_source_projection.h>
#include "../core/internal.h"
#include <stdbool.h>

/* One immutable catalog is selected from the compiled binding before its
 * SourceKey is known. Counts live with their generated constant arrays. */
struct os_typed_source_catalog_view
{
  const struct os_typed_source_record *records;
  const uint32_t *record_count;
  const struct os_typed_source_field *fields;
  const uint32_t *field_count;
  const struct os_typed_source_root *roots;
  const uint32_t *root_count;
  os_result (*materialize)(uint32_t binding_id, os_typed_source_key key,
      const void *canonical_block, uint32_t byte_length,
      os_typed_arena_alloc_fn alloc, void *alloc_context,
      const void **out_view, uint32_t *out_view_bytes);
  os_result (*validate)(uint32_t binding_id, os_typed_source_key key,
      const void *view, uint32_t view_bytes);
};

os_result os_typed_source_catalog_for_binding(uint32_t binding_id,
    const struct os_typed_source_catalog_view **out);
const struct os_typed_source_catalog_view *os_typed_source_core_catalog(void);
const struct os_typed_source_record *os_typed_source_record_find_in(
    const struct os_typed_source_catalog_view *catalog,
    os_typed_source_key key);
const struct os_typed_source_field *os_typed_source_field_at(
    const struct os_typed_source_catalog_view *catalog,
    const struct os_typed_source_record *record, uint32_t ordinal);
const struct os_typed_source_root *os_typed_source_root_find_in(
    const struct os_typed_source_catalog_view *catalog,
    uint32_t binding_id, uint32_t option_kind);

struct os_typed_config_image
{
  uint8_t *bytes;
  uint32_t length;
  bool bounded;
};

os_result os_typed_config_bound_static(const os_platform_description *description,
                                       uint32_t byte_length,
                                       struct os_typed_config_image *out);
os_result os_typed_config_load_bounded_image(
    struct os_typed_config_image *image, os_platform_snapshot **out);
os_result os_typed_config_validate_image(
    const struct os_typed_config_image *image);
void os_typed_config_image_release(struct os_typed_config_image *image);
os_result os_typed_config_snapshot_create(
    struct os_typed_config_image *image, os_platform_snapshot **out);
os_result os_typed_config_snapshot_seal(os_platform_snapshot *snapshot);
os_result os_typed_config_snapshot_interfaces_build(
    os_platform_snapshot *candidate);
os_result os_typed_config_snapshot_interfaces_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const struct os_epoch_interface_entry **out_entries,
    uint32_t *out_count,
    const struct os_compiled_interface_entry **out_rom_rows,
    uint32_t *out_rom_count);
os_result os_typed_config_snapshot_arena_alloc(void *snapshot_context,
    uint32_t bytes, uint32_t alignment, void **out);
os_result os_typed_config_snapshot_typed_store(os_platform_snapshot *snapshot,
    uint32_t default_index, uint32_t binding_id, os_typed_source_key key,
    const void *view, uint32_t view_bytes);
os_result os_typed_config_snapshot_typed_get(
    const os_platform_snapshot *snapshot, uint32_t default_index,
    uint32_t binding_id, os_typed_source_key key,
    const void **out_view, uint32_t *out_view_bytes);
os_result os_typed_config_snapshot_resource_typed_store(
    os_platform_snapshot *snapshot, uint32_t resource_index,
    uint32_t binding_id, os_typed_source_key key,
    const void *view, uint32_t view_bytes);
os_result os_typed_config_snapshot_resource_typed_get(
    const os_platform_snapshot *snapshot, uint32_t kind,
    os_platform_id resource_id, uint32_t binding_id,
    os_typed_source_key key, const void **out_view,
    uint32_t *out_view_bytes);
os_result os_typed_config_snapshot_default_find(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    uint32_t binding_id, uint32_t role, uint32_t *default_index);
os_result os_typed_config_snapshot_clock_attach(
    os_platform_snapshot *snapshot, uint32_t default_index,
    os_clock_private_config *config);
os_result os_typed_config_snapshot_clock_attachment_get(
    const os_platform_snapshot *snapshot, os_resource_id clock_node_id,
    uint32_t *default_index, const os_clock_private_config **config);
os_result os_typed_config_snapshot_clock_outputs_get(
    const os_platform_snapshot *snapshot,
    const os_clock_switch_plan *goal,
    const os_clock_output_desc **outputs, uint32_t *count);
os_result os_typed_config_snapshot_clock_goal_at(
    const os_platform_snapshot *snapshot, uint32_t goal_index,
    const os_clock_switch_plan **out);
os_result os_typed_config_snapshot_pin_state_get(
    const os_platform_snapshot *snapshot, os_platform_id resource_id,
    uint32_t state, const os_pin_state_descriptor **out);
os_result os_typed_config_snapshot_build_owner_resolve(
    const os_platform_snapshot *snapshot, uint32_t owner_id,
    os_device_id *out);

os_result os_typed_snapshot_retain(const os_platform_snapshot *snapshot);
os_result os_typed_config_snapshot_candidate_retain(
    const os_platform_snapshot *snapshot);
os_result os_typed_snapshot_pin_span(const void *pointer, uint32_t byte_length,
                                     const os_platform_snapshot **out);
os_result os_typed_transport_get(os_descriptor_id descriptor,
                                 uint32_t operation_class, uint32_t direction,
                                 os_epoch epoch,
                                 os_transport_policy_entry *out,
                                 uint32_t *constraint_index);
os_result os_typed_spi_target_get(os_descriptor_id descriptor,
                                  os_epoch epoch,
                                  os_spi_target_connection *out);
os_result os_typed_snapshot_transport_policy_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const os_transport_policy_options **out);
os_result os_typed_snapshot_transport_entry_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    uint32_t operation_class, uint32_t direction,
    const os_transport_policy_entry **out);
os_result os_typed_snapshot_spi_target_connection_get(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const os_spi_target_connection **out);

struct os_typed_dma_catalog_view
{
  const os_dma_route_options *route;
  const os_dma_channel_constraint *constraints;
  uint32_t constraint_count;
  const uint32_t *channel_ids;
  uint32_t channel_count;
};

os_result os_typed_dma_channel_catalog_acquire(
    os_resource_key route_key, os_epoch epoch,
    const os_platform_snapshot **snapshot,
    struct os_typed_dma_catalog_view *out);
os_result os_typed_active_mapped_window_get(os_device_id device_id,
    uint32_t window_id, os_epoch epoch, os_memory_view_info *actual_info);

os_result os_typed_config_snapshot_tables(
    const os_platform_snapshot *snapshot,
    const os_platform_resource **resources, uint32_t *resource_count,
    const os_platform_dependency **dependencies, uint32_t *dependency_count,
    const os_platform_device **devices, uint32_t *device_count);
os_result os_typed_config_snapshot_aliases(
    const os_platform_snapshot *snapshot,
    const os_platform_alias **aliases, uint32_t *alias_count);
os_result os_typed_config_snapshot_alias_paths(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const char *const **paths, uint32_t *path_count);
os_result os_typed_config_console_capacity(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const os_cfg_console_capacity **out);
os_result os_typed_config_device_capacity(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const os_cfg_device_capacity **out);
os_result os_typed_config_uart_capacity(
    const os_platform_snapshot *snapshot, os_device_id device_id,
    const os_cfg_uart_capacity **out);
os_result os_typed_config_snapshot_resource_refs(
    const os_platform_snapshot *snapshot,
    const os_platform_resource_ref **refs, uint32_t *ref_count);
os_result os_typed_config_snapshot_device_claim_refs(
    const os_platform_snapshot *snapshot, os_descriptor_id descriptor,
    const os_platform_resource_ref **refs, uint32_t *count,
    uint32_t *binding_id);
os_result os_typed_snapshot_frame_target_index(
    const os_platform_snapshot *snapshot, os_resource_key key,
    uint32_t use, uint32_t parameter, uint32_t *out_index);
os_result os_typed_config_snapshot_boot_actions(
    const os_platform_snapshot *snapshot,
    const os_platform_boot_action **actions, uint32_t *action_count);
os_result os_typed_config_snapshot_placements(
    const os_platform_snapshot *snapshot,
    const os_platform_placement **placements, uint32_t *placement_count);
os_result os_typed_config_snapshot_string(
    const os_platform_snapshot *snapshot, os_platform_string span,
    const char **out);
os_result os_typed_config_device_semantic_equal(
    const os_platform_snapshot *source, const os_platform_snapshot *candidate,
    os_device_id device_id, bool *equal);
os_result os_typed_config_resource_semantic_equal(
    const os_platform_snapshot *source, const os_platform_snapshot *candidate,
    uint32_t kind, os_platform_id resource_id, bool *equal);

#endif
