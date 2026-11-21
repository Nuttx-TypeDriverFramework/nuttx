/* Private typed runtime contract. Public ABI is generated in include/nuttx/typed. */
#ifndef __DRIVERS_TYPED_CORE_INTERNAL_H
#define __DRIVERS_TYPED_CORE_INTERNAL_H

#include <nuttx/typed/types.h>
#include <nuttx/typed/request.h>
#include <stdbool.h>
#include <stdint.h>

struct os_session_core;
struct os_device_binding_ref;
struct os_typed_publication_frame;
struct os_typed_publication_stage;
struct os_platform_snapshot;
struct os_platform_config_owner;
struct os_namespace_entry;
struct os_registry_event;
struct os_platform_report;
struct os_registry_publish_state;
struct os_device_info;
struct os_device_interface_info;
struct os_typed_dynamic_child_row;
struct os_sd_card_info;

/* Immutable product template. A selected epoch derives its descriptor slice
 * from these rows and its own validated defaults. */
struct os_compiled_interface_entry
{
  os_interface_id interface_id;
  uint16_t interface_major;
  uint16_t interface_minor;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t binding_role;
  uint32_t profile_binding_id;
  uint32_t profile_role;
  uint32_t profile_namespace_binding_id;
  uint32_t profile_record_id;
  os_module_id adapter_module_id;
  uint32_t adapter_binding_id;
};

struct os_compiled_interface_template_index
{
  os_module_id module_id;
  uint32_t primary_binding_id;
  os_family_id primary_family_id;
  uint32_t primary_role;
  uint32_t first;
  uint32_t count;
};

struct os_epoch_descriptor_interfaces
{
  os_descriptor_id descriptor_id;
  uint32_t first;
  uint32_t count;
};

struct os_epoch_interface_entry
{
  uint32_t template_index;
  uint32_t profile_default_index;
};

struct os_typed_registry_instance
{
  os_device_id device_id;
  os_device_id parent_device_id;
  uint64_t generation;
  os_descriptor_id descriptor_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  os_epoch epoch;
  uint16_t state;
  const char *path;
  const char *const *aliases;
  uint32_t alias_count;
  const struct os_epoch_interface_entry *interfaces;
  const struct os_compiled_interface_entry *template_rows;
  uint32_t interface_count;
};

/* Borrowed identities and frame stay live until both startup blockers leave.
 * The parent blocker is present only when expected_parent_id is nonzero. */
struct os_typed_startup_claim
{
  struct os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *child;
  const struct os_typed_registry_instance *parent;
  void *child_blocker;
  void *parent_blocker;
};

struct os_typed_registration_info
{
  os_device_id device_id;
  uint64_t generation;
  os_descriptor_id descriptor_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  const struct os_platform_snapshot *snapshot;
};

os_result os_typed_registry_registration_info(
    os_descriptor_id descriptor_id, struct os_typed_registration_info *out);
os_result os_typed_registry_dynamic_rows_stage(
    os_epoch expected_source, const struct os_typed_dynamic_child_row *rows,
    const struct os_platform_snapshot *expected_snapshot,
    const char **stable_paths);
void os_typed_registry_dynamic_frame_added(os_device_id device_id,
                                           uint64_t generation);
os_result os_typed_registry_dynamic_frame_drop(os_device_id device_id,
                                               uint64_t generation);
void os_typed_registry_dynamic_pair_published(
    const struct os_typed_dynamic_child_row *rows, bool added,
    os_epoch effective_epoch);

/* Loader passes a view of a verified canonical snapshot.  Core copies the
 * identity fields and pins the snapshot; this is not a generated catalog. */
os_result os_typed_registry_register_static(
    const struct os_typed_registry_instance *instance,
    const struct os_platform_snapshot *snapshot);

#define OS_TYPED_BSP_INTERNAL_MEMORY 1u
#define OS_TYPED_BSP_REGISTER_PROVIDERS 2u
#define OS_TYPED_BSP_REGISTER_BACKENDS 3u
#define OS_TYPED_BSP_EXTERNAL_MEMORY 4u
os_result os_typed_bsp_boot_invoke(uint32_t stage, os_descriptor_id target,
                                   os_deadline deadline);
void os_typed_bsp_freeze_registration(void);
bool os_typed_config_owner_valid(struct os_platform_config_owner *owner);
os_result os_typed_contract_register(os_module_id module_id,
                                     uint16_t major, uint16_t minor,
                                     uint64_t capabilities);

/* A compiled adapter is registered once against a generated descriptor.  The
 * core owns identity, session, request and callback lifetime; the adapter owns
 * hardware evidence and family payloads. */
struct os_typed_backend
{
  os_descriptor_id descriptor_id;
  os_epoch epoch;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  os_module_id adapter_module_id;
  void *context;
  os_result (*open)(void *context, struct os_session_core *session,
                    const os_device_open_options *options);
  os_result (*request_stop)(void *context, os_request_id request_id);
  os_result (*preclose)(void *context, struct os_session_core *session);
  os_result (*close)(void *context, struct os_session_core *session);
  os_result (*retire)(void *context, os_descriptor_id descriptor_id,
                      os_epoch epoch);
  os_result (*metadata_child_factory)(
      void *host_context,
      const struct os_typed_dynamic_child_row *card_row,
      const struct os_sd_card_info *card_candidate,
      void **out_immutable_context);
  os_result (*metadata_child_retire)(void *context,
                                      os_descriptor_id descriptor_id,
                                      os_epoch epoch);
  void (*publication_committed)(void *context,
                                os_descriptor_id descriptor_id,
                                uint64_t generation, os_epoch epoch);
};

os_result os_typed_backend_register(const struct os_typed_backend *backend);
os_result os_typed_backend_register_descriptor(
    os_descriptor_id descriptor_id, os_family_id family_id, void *context,
    os_result (*open)(void *, struct os_session_core *,
                      const os_device_open_options *),
    os_result (*request_stop)(void *, os_request_id),
    os_result (*preclose)(void *, struct os_session_core *),
    os_result (*close)(void *, struct os_session_core *),
    os_result (*retire)(void *, os_descriptor_id, os_epoch));
os_result os_typed_registry_reap_retired(void);
os_result os_typed_registry_reap_wait(os_deadline deadline);
os_result os_typed_binding_backend(struct os_device_binding_ref *binding,
                                   const struct os_typed_backend **out);
struct os_typed_publication_frame *os_typed_binding_frame(
    struct os_device_binding_ref *binding);
os_result os_typed_registry_validate(os_descriptor_id descriptor_id,
                                     os_epoch epoch, os_family_id family_id,
                                     uint32_t role, uint64_t *generation);
os_result os_typed_registry_validate_device(os_device_id device_id,
                                            uint64_t generation,
                                            os_epoch epoch);
os_result os_typed_registry_current_generation(os_device_id device_id,
                                               os_epoch epoch,
                                               uint64_t *generation);
os_result os_typed_registry_binding_info(os_descriptor_id descriptor_id,
                                         os_device_id *device_id,
                                         os_epoch *epoch,
                                         os_family_id *family_id,
                                         uint32_t *binding_id,
                                         uint32_t *role,
                                         uint64_t *generation);
os_result os_typed_registry_get_info_epoch(
    os_device_id device_id, uint64_t generation, os_epoch epoch,
    struct os_device_info *out);
os_result os_typed_registry_get_interface_epoch(
    os_device_id device_id, uint64_t generation, os_epoch epoch,
    uint32_t index, struct os_device_interface_info *out);
os_result os_typed_registry_gate_enter(os_device_id device_id,
                                       os_epoch epoch, uint32_t stage,
                                       void **blocker);
os_result os_typed_registry_startup_claim_enter(
    os_descriptor_id child_descriptor, os_device_id expected_child_id,
    uint64_t expected_child_generation, os_family_id expected_child_family,
    uint16_t required_child_state, os_device_id expected_parent_id,
    struct os_typed_startup_claim *claim);
os_result os_typed_registry_startup_claim_validate(
    const struct os_typed_startup_claim *claim, os_epoch *active_epoch);
void os_typed_registry_startup_claim_leave(
    struct os_typed_startup_claim *claim);
#define OS_TYPED_GATE_PREPARED 1u
#define OS_TYPED_GATE_SUBMITTED 2u
os_result os_typed_registry_gate_upgrade(void *blocker, uint32_t stage);
os_result os_typed_registry_gate_leave(void *blocker);
os_result os_typed_registry_gate_close(os_epoch source_epoch);
os_result os_typed_registry_gate_reset_unpublished(void);
os_result os_typed_registry_gate_wait(os_deadline deadline);
os_result os_typed_registry_gate_open(os_epoch effective_epoch);
os_result os_typed_registry_gate_validate_closed(os_epoch source_epoch);
bool os_typed_registry_gate_is_closed(void);
bool os_typed_registry_gate_closed_locked(void);
bool os_typed_sessions_affected_busy_locked(const os_device_id *devices,
                                             uint32_t count);
os_result os_typed_sessions_stage_device_compatible(
    const struct os_typed_publication_stage *stage,
    os_device_id device_id,
    const struct os_platform_report *candidate_report);
bool os_typed_registry_affected_busy(
    const struct os_typed_publication_frame *source,
    const os_device_id *devices, uint32_t count);
os_result os_typed_registry_active_snapshot_acquire(
    const struct os_platform_snapshot **snapshot, os_epoch *epoch);
os_epoch os_typed_registry_published_epoch(void);
bool os_typed_registry_path_reserved(const char *path);
bool os_typed_registry_path_valid(const char *path, bool allow_root);
bool os_typed_registry_lookup_path_valid(const char *path, bool allow_root);
bool os_typed_registry_has_descendant(const char *directory);
os_result os_typed_registry_emit_event(const struct os_registry_event *event);
uint64_t os_typed_registry_event_overflow_count(void);
os_result os_typed_registry_collect_namespace_locked(
    const struct os_typed_publication_frame *frame,
    const char *directory, struct os_namespace_entry *entries,
    uint32_t capacity, uint32_t *count);
os_result os_typed_namespace_pool_placement_check(void);
void os_typed_diag_request_admitted(struct os_session_core *session,
                                    uint32_t callback_count);
void os_typed_diag_request_terminal(struct os_session_core *session);
void os_typed_diag_request_released(struct os_session_core *session);
void os_typed_diag_callback_done(struct os_session_core *session);
void os_typed_diag_rx_overflow(os_device_id device_id, os_epoch epoch);
void os_typed_diag_request_admitted_locked(struct os_session_core *session,
                                           uint32_t callback_count);
void os_typed_diag_callback_added_locked(struct os_session_core *session);
/* Caller holds g_typed_core_lock for these device-level admission checks. */
os_result os_typed_registry_control_claim_locked(
    struct os_session_core *session,
    struct os_typed_publication_frame *execution_frame);
void os_typed_registry_control_leave_locked(
    struct os_session_core *session,
    struct os_typed_publication_frame *execution_frame);
os_result os_typed_registry_request_allowed_locked(
    struct os_session_core *session,
    struct os_typed_publication_frame *execution_frame,
    os_epoch expected_epoch);
os_result os_typed_registry_request_claim_locked(
    struct os_session_core *session,
    struct os_typed_publication_frame *execution_frame);
void os_typed_registry_request_done_locked(
    struct os_session_core *session,
    struct os_typed_publication_frame *execution_frame);
/* Success returns an Owned active frame. */
os_result os_typed_session_execution_acquire(
    struct os_session_core *session,
    struct os_typed_publication_frame **out_frame,
    os_epoch *out_epoch);
void os_typed_registry_gate_wake(void);

/* The factory and all family wrappers use the same Session and reference
 * counter.  A typed view is a logical reference to this object, never a new
 * hardware Open. */
os_result os_typed_session_open(os_descriptor_id descriptor_id,
                                const os_device_open_options *options,
                                struct os_session_core **out);
struct os_typed_open_claim
{
  os_descriptor_id descriptor_id;
  os_device_id device_id;
  os_device_id parent_device_id;
  os_epoch epoch;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  uint64_t generation;
  void *blocker;
};
os_result os_typed_registry_path_reserve(const char *path,
                                         os_family_id expected_family,
                                         os_device_id expected_device,
                                         uint64_t expected_generation,
                                         struct os_typed_open_claim *out);
os_result os_typed_session_open_claimed(
    struct os_typed_open_claim *claim,
    const os_device_open_options *options, struct os_session_core **out);
os_result os_typed_session_open_claimed_ex(
    struct os_typed_open_claim *claim,
    const os_device_open_options *options,
    os_result (*prepare_profile)(struct os_session_core *session,
                                 void *context),
    void (*rollback_profile)(struct os_session_core *session, void *context),
    void *context, struct os_session_core **out);
os_result os_typed_session_open_path(const char *path,
                                     os_family_id expected_family,
                                     const os_device_open_options *options,
                                     struct os_session_core **out);
os_result os_typed_view_open_path(const char *path,
                                  os_family_id expected_family,
                                  const os_device_open_options *options,
                                  void **view);
os_result os_typed_view_open_claimed(struct os_typed_open_claim *claim,
                                     const os_device_open_options *options,
                                     void **view);
os_result os_typed_view_open_path_ex(
    const char *path, os_family_id expected_family,
    const os_device_open_options *options,
    os_result (*prepare_profile)(struct os_session_core *session,
                                 void *context),
    void (*rollback_profile)(struct os_session_core *session, void *context),
    void *context, void **view);
os_result os_typed_parent_open(os_device_id device_id, os_epoch epoch,
                               os_family_id expected_family,
                               const os_device_open_options *options,
                               void **view);
os_result os_typed_session_retain(struct os_session_core *session);
os_result os_typed_session_release(struct os_session_core *session);
os_result os_typed_session_hold_internal(struct os_session_core *session);
os_result os_typed_session_release_internal(struct os_session_core *session);
os_result os_typed_session_lease_acquire(struct os_session_core *session);
os_result os_typed_session_lease_return(struct os_session_core *session);
os_result os_typed_session_producer_lease_acquire(
    struct os_session_core *session);
os_result os_typed_session_producer_lease_return(
    struct os_session_core *session);
os_result os_typed_session_close_finalize_bind(
    struct os_session_core *session,
    os_result (*finalize)(void *context, struct os_session_core *session),
    void *context);
os_result os_typed_session_finalizer_bind(struct os_session_core *session,
    void (*finalize)(void *context), void *context);
os_result os_typed_session_producer_bind(struct os_session_core *session,
    void (*worker)(void *context), void *context);
os_result os_typed_session_producer_notify(struct os_session_core *session);
os_result os_typed_session_producer_wait_event_slot(
    struct os_session_core *session);
os_result os_typed_session_producer_unbind(struct os_session_core *session);
os_result os_typed_session_failed_open_cleanup_bind(
    struct os_session_core *session,
    os_result (*cleanup)(void *context, struct os_session_core *session),
    void *context);
os_result os_session_core_request_close(struct os_session_core *session);
os_result os_session_core_close(struct os_session_core *session,
                                os_deadline deadline);
os_result os_session_core_release(struct os_session_core *session);
os_session_id os_typed_session_id(struct os_session_core *session);
os_device_id os_typed_session_device_id(struct os_session_core *session);
os_result os_typed_session_backend(struct os_session_core *session,
                                   os_family_id family_id,
                                   const struct os_typed_backend **out);
/* Borrowed immutable snapshot from this Session's exact pinned frame. */
os_result os_typed_session_snapshot(
    struct os_session_core *session,
    const struct os_platform_snapshot **out_snapshot,
    os_epoch *out_epoch);
os_descriptor_id os_typed_session_descriptor(struct os_session_core *session);
/* Borrowed Session, retained by the live typed view; no Release is owed. */
os_result os_typed_view_session(const void *view, os_family_id family_id,
                                struct os_session_core **out);
os_result os_typed_view_create(struct os_session_core *session,
                               os_family_id family_id, void **out);
os_result os_typed_view_close(void *view, os_deadline deadline);
os_result os_typed_view_release(void *view);
uint32_t os_typed_session_open_flags(struct os_session_core *session);

struct os_control_call_guard;
os_result os_session_control_enter(struct os_session_core *session,
                                   struct os_control_call_guard **out);
os_result os_session_control_mark_quiesced(struct os_control_call_guard *guard);
os_result os_session_control_leave(struct os_control_call_guard *guard);

/* Request admission and terminal publication are the only operation engine.
 * Family callback adapters receive a borrowed typed result during dispatch;
 * no untyped public operation surface is created. */
typedef void (*os_typed_delivery)(void *context, os_request *request);
typedef void (*os_typed_subscription_delivery)(void *context,
                                                const void *event);
os_result os_typed_subscription_create(
    struct os_session_core *session, uint32_t event_mask,
    os_typed_subscription_delivery callback, void *context,
    void (*destroy_context)(void *context),
    os_subscription **out);
os_result os_typed_subscription_create_armed(
    struct os_session_core *session, uint32_t event_mask,
    os_typed_subscription_delivery callback, void *context,
    os_result (*on_close)(void *context),
    void (*destroy_context)(void *context), os_subscription **out);
os_result os_typed_subscription_activate(os_subscription *subscription);
os_result os_typed_subscription_publish(os_subscription *subscription,
                                         const void *event,
                                         void (*release_event)(const void *));
os_result os_typed_subscription_publish_device(
    os_device_id device_id, os_epoch epoch, os_family_id family_id,
    uint32_t event_mask, const void *event,
    os_result (*retain_event)(const void *event, const void **owned),
    void (*release_event)(const void *owned));
os_result os_typed_subscription_prepare_device(
    os_device_id device_id, os_epoch epoch, os_family_id family_id,
    uint32_t event_mask, const void *event,
    os_result (*retain_event)(const void *event, const void **owned),
    void (*release_event)(const void *owned), uint64_t *out_batch);
os_result os_typed_subscription_prepare_session(
    struct os_session_core *session, uint32_t event_mask,
    const void *event,
    os_result (*retain_event)(const void *event, const void **owned),
    void (*release_event)(const void *owned), uint64_t *out_batch);
os_result os_typed_subscription_publish_session(
    struct os_session_core *session, uint32_t event_mask,
    const void *event,
    os_result (*retain_event)(const void *event, const void **owned),
    void (*release_event)(const void *owned));
os_result os_typed_subscription_commit_batch(uint64_t batch);
os_result os_typed_subscription_cancel_batch(uint64_t batch);
os_result os_typed_request_admit(struct os_session_core *session,
                                 uint32_t family_operation,
                                 uint32_t reliable_event_mask,
                                 os_epoch expected_epoch,
                                 const os_submit_options *options,
                                 bool borrows_buffer,
                                 os_typed_delivery completion,
                                 void *completion_context,
                                 os_request **out);
os_result os_typed_request_mark_prepared(os_request *request);
os_result os_typed_request_mark_started(os_request *request);
os_result os_typed_request_stop_intent(os_request *request, os_result reason);
os_result os_typed_request_retry_stop(os_request *request);
os_result os_typed_request_stop_reason(os_request *request,
                                       os_result *out_reason);
os_result os_typed_request_mark_quiesced(os_request *request,
                                         os_result actual_result);
os_result os_typed_request_quiesced_result(os_request *request,
                                           os_result *out_result);
os_result os_typed_request_publish_terminal(os_request *request);
os_request_id os_typed_request_id(const os_request *request);
os_result os_typed_request_lookup(os_request_id id, os_family_id family_id,
                                  os_request **out);
os_result os_typed_request_unpin(os_request *request);
os_result os_typed_request_schedule(os_request *request,
                                    void (*worker)(void *), void *context);
os_result os_typed_engine_pump_once(void);
os_result os_typed_dispatch_pump_once(void);
os_deadline os_typed_engine_next_deadline(void);
os_result os_typed_engine_wait(os_deadline deadline);
os_result os_typed_dispatch_wait(os_deadline deadline);
void os_typed_engine_notify(void);
void os_typed_dispatch_notify(void);
void os_typed_dispatch_bind_tid(int32_t tid);
void os_typed_engine_bind_tid(int32_t tid);
bool os_typed_in_engine(void);
bool os_typed_request_runtime_drained(void);
bool os_typed_workers_running(void);
os_result os_typed_request_sync_placement_check(void);
os_result os_typed_request_worker_sems_init(void);
void os_typed_request_worker_sems_destroy(void);
bool os_typed_sessions_drained(void);
os_result os_typed_session_pool_placement_check(void);
os_result os_typed_registry_pool_placement_check(void);
os_result os_typed_control_guard_placement_check(void);
os_result os_typed_services_placement_check(void);
os_result os_typed_request_set_payload(os_request *request, void *payload,
                                       void (*release)(void *payload));
os_result os_typed_request_get_payload(os_request *request,
                                       uint32_t expected_operation,
                                       const void **out);
os_result os_typed_request_peek_payload(os_request *request,
                                        uint32_t expected_operation,
                                        const void **out);
bool os_typed_in_dispatcher(void);
uint64_t os_typed_now_ns(void);

#endif
