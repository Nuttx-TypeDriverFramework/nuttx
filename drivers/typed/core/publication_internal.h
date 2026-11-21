/* One publication owner for registry, report, graph and allocator views. */
#ifndef __DRIVERS_TYPED_CORE_PUBLICATION_INTERNAL_H
#define __DRIVERS_TYPED_CORE_PUBLICATION_INTERNAL_H

#include "publication_layout.h"

#define OS_TYPED_PUBLICATION_BOOT_ONLY 1u
#define OS_TYPED_PUBLICATION_BOOT_READY 2u
#define OS_TYPED_PUBLICATION_SWITCH 3u
#define OS_TYPED_PUBLICATION_RESTORE 4u
#define OS_TYPED_PUBLICATION_DYNAMIC_ADD 5u
#define OS_TYPED_PUBLICATION_DYNAMIC_REMOVE 6u
#define OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE 7u

/* The coordinator projects one verified canonical snapshot and its compiled
 * binding identities into a free frame before Prepare.  This is the same map
 * that Commit later publishes, not a second dynamic device catalog. */
os_result os_typed_publication_register_instance(
    const os_platform_snapshot *snapshot,
    const struct os_typed_registry_instance *instance);
os_result os_typed_publication_build_discard(
    const os_platform_snapshot *snapshot);
os_result os_typed_publication_registration_begin(
    const os_platform_snapshot *snapshot);
os_result os_typed_publication_registration_end(
    const os_platform_snapshot *snapshot);
bool os_typed_publication_registration_active(void);
os_result os_typed_publication_backend_register(
    const struct os_typed_backend *backend);
os_result os_typed_publication_registration_identity(
    os_descriptor_id descriptor_id, os_family_id family_id,
    uint32_t *binding_id, uint32_t *role);

os_result os_typed_publication_prepare(os_registry_epoch_transition *transition,
    os_runtime_service_transition *services,
    const os_platform_snapshot *snapshot, os_platform_report *actual_candidate,
    const os_registry_publish_state *states, uint32_t state_count,
    uint32_t stage_kind, os_typed_publication_stage **out);
os_result os_typed_publication_stage_source_validate(
    const os_typed_publication_stage *stage,
    const os_registry_epoch_transition *transition,
    os_epoch source_epoch);
os_result os_typed_publication_stage_session_compatible(
    const os_typed_publication_stage *stage,
    struct os_session_core *session,
    const os_platform_report *candidate_report);
os_result os_typed_publication_seal_irreversible(os_typed_publication_stage *stage);
os_result os_typed_publication_mark_irreversible_effects(
    os_typed_publication_stage *stage);
os_result os_typed_publication_preflight_reversible(
    os_typed_publication_stage *stage);
void os_typed_publication_fail_irreversible(
    os_typed_publication_stage *stage, os_backing_id backing_id,
    uint32_t reason)
    __attribute__((noreturn));
os_result os_typed_publication_attach_actual(os_typed_publication_stage *stage,
    os_platform_report *actual_candidate);
os_platform_report *os_typed_publication_reserved_report(
    os_typed_publication_stage *stage);
os_result os_typed_publication_commit(os_typed_publication_stage *stage,
    os_registry_publication_result *out);
os_result os_typed_publication_abort(os_typed_publication_stage *stage,
    bool hardware_unchanged);
os_result os_typed_publication_acquire(os_typed_publication_frame **out);
os_result os_typed_publication_acquire_epoch(os_epoch epoch,
    os_typed_publication_frame **out);
os_result os_typed_publication_retain(os_typed_publication_frame *frame);
bool os_typed_publication_is_active(const os_typed_publication_frame *frame);
bool os_typed_publication_gate_states_valid(
    const os_typed_publication_frame *frame);
os_epoch os_typed_publication_epoch(const os_typed_publication_frame *frame);
const os_platform_report *os_typed_publication_report(
    const os_typed_publication_frame *frame);
const os_platform_snapshot *os_typed_publication_snapshot(
    const os_typed_publication_frame *frame);
const void *os_typed_publication_graph(
    const os_typed_publication_frame *frame);
os_result os_typed_publication_release(os_typed_publication_frame *frame);
os_result os_typed_publication_find_device(
    const os_typed_publication_frame *frame, os_device_id device_id,
    uint64_t generation, const struct os_typed_registry_instance **out);
os_result os_typed_publication_find_descriptor(
    const os_typed_publication_frame *frame,
    os_descriptor_id descriptor_id,
    const struct os_typed_registry_instance **out);
os_result os_typed_publication_runtime(
    os_typed_publication_frame *frame, os_device_id device_id,
    uint64_t generation, struct typed_publication_device_runtime **out);
bool os_typed_publication_device_busy_other(
    const os_typed_publication_frame *frame, os_device_id device_id,
    uint64_t generation);
bool os_typed_publication_dynamic_staged(os_device_id device_id,
                                         uint64_t generation);
os_result os_typed_publication_find_path(
    const os_typed_publication_frame *frame, const char *path,
    const struct os_typed_registry_instance **out);
bool os_typed_publication_has_descendant(
    const os_typed_publication_frame *frame, const char *directory);
os_result os_typed_publication_backend(
    const os_typed_publication_frame *frame,
    os_descriptor_id descriptor_id, os_family_id family_id,
    const struct os_typed_backend **out);

/* Component stage ownership is transferred to the frame only by Commit.
 * On abort the stage calls dispose, outside the publication spin gate. */
os_result os_typed_publication_stage_set_graph(
    os_typed_publication_stage *stage, void *graph,
    void (*dispose)(void *graph));
os_result os_typed_publication_stage_graph_rows(
    os_typed_publication_stage *stage,
    struct os_resource_graph_node_view **nodes, uint32_t *node_capacity,
    struct os_resource_graph_edge_view **edges, uint32_t *edge_capacity);
os_result os_typed_publication_stage_graph_header(
    os_typed_publication_stage *stage,
    struct os_resource_graph_view **out);
os_result os_typed_publication_stage_graph_readonly(
    const os_typed_publication_stage *stage,
    const struct os_resource_graph_view **out);
os_result os_typed_publication_stage_graph_counts(
    os_typed_publication_stage *stage, uint32_t node_count,
    uint32_t edge_count);
uint32_t os_typed_publication_stage_kind(
    const os_typed_publication_stage *stage);

/* Report public references pin the owning frame separately from the frame's
 * private report owner reference.  Candidate references existing at binding
 * time are incorporated before the active-pointer exchange. */
os_result os_typed_publication_report_pin(const os_platform_report *report,
    os_typed_publication_frame **out);
os_result os_typed_publication_report_unpin(os_platform_report *report);
os_result os_typed_publication_pool_placement_check(void);
os_result os_typed_publication_reap_retired(void);
bool os_typed_publication_retire_pending(os_deadline *next_due);

#endif
