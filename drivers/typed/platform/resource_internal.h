/* Private resource graph and transaction contract. */
#ifndef __DRIVERS_TYPED_PLATFORM_RESOURCE_INTERNAL_H
#define __DRIVERS_TYPED_PLATFORM_RESOURCE_INTERNAL_H

#include <nuttx/typed/types.h>
#include <nuttx/typed/platform_provider.h>
#include <nuttx/typed/fmc.h>
#include <stdbool.h>
#include <stdint.h>

struct os_platform_snapshot;
struct os_platform_report;
struct os_registry_epoch_transition;
struct os_typed_publication_stage;
struct os_typed_publication_frame;

#define OS_RESOURCE_GRAPH_DISPOSED 0u
#define OS_RESOURCE_GRAPH_STAGED 1u
#define OS_RESOURCE_GRAPH_PUBLISHED 2u

/* Frame-owned immutable topology rows. Stable provider/ref/fault state lives
 * outside these rows and is keyed by the full (kind,id) resource key. */
struct os_resource_graph_node_view
{
  os_resource_key key;
  uint32_t topo_order;
  uint16_t entity_index;
  uint16_t flags; /* bit 0: enabled */
};

struct os_resource_graph_edge_view
{
  uint16_t child;
  uint16_t parent;
  uint32_t constraint_index;
};

struct os_resource_graph_view
{
  struct os_resource_graph_node_view *nodes;
  struct os_resource_graph_edge_view *edges;
  const struct os_platform_snapshot *snapshot; /* frame-owned borrow */
  uint32_t node_count;
  uint32_t edge_count;
  os_epoch epoch; /* zero while staged */
  uint32_t lifecycle;
  uint32_t reserved;
};

_Static_assert(sizeof(struct os_resource_graph_node_view) == 16,
                       "publication graph node stride");
_Static_assert(sizeof(struct os_resource_graph_edge_view) == 8,
                       "publication graph edge stride");
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(struct os_resource_graph_view) == 40,
                       "ARM32 publication graph header stride");
#endif

struct os_provider;
struct os_platform_snapshot;
struct os_provider_transaction;

enum os_resource_transaction_stage
{
  OS_RESOURCE_TX_INITIALIZE = 1,
  OS_RESOURCE_TX_ENABLE = 2,
  OS_RESOURCE_TX_DISABLE = 3,
  OS_RESOURCE_TX_SHUTDOWN = 4,
  OS_RESOURCE_TX_PM = 5,
  OS_RESOURCE_TX_BOOT_CLOCK_APPLY = 6,
  OS_RESOURCE_TX_BOOT_PULSE = 7
};

struct os_resource_node_spec
{
  os_resource_key key;
  const struct os_platform_snapshot *snapshot;
  bool enabled;
  bool logical_always_on;
};

struct os_resource_edge_spec
{
  os_resource_key consumer;
  os_resource_key provider;
  uint32_t constraint_index;
};

/* Hardware callbacks run outside the graph lock.  Observe must report real
 * ready or safe idle; an I/O error never means the node is idle. */
struct os_resource_node_ops
{
  os_result (*preflight)(struct os_provider *,
                         const struct os_platform_snapshot *, os_resource_key,
                         uint32_t constraint_index, uint32_t use);
  os_result (*initialize)(struct os_provider *,
                          const struct os_platform_snapshot *,
                          os_resource_key,
                          struct os_provider_transaction *);
  os_result (*enable)(struct os_provider *,
                      const struct os_platform_snapshot *, os_resource_key,
                      struct os_provider_transaction *);
  os_result (*observe_ready)(struct os_provider *,
                             const struct os_platform_snapshot *,
                             os_resource_key, bool *ready);
  os_result (*can_release)(struct os_provider *,
                           const struct os_platform_snapshot *,
                           os_resource_key);
  os_result (*disable)(struct os_provider *,
                       const struct os_platform_snapshot *, os_resource_key,
                       struct os_provider_transaction *);
  os_result (*observe_idle)(struct os_provider *,
                            const struct os_platform_snapshot *,
                            os_resource_key, bool *idle);
  os_result (*shutdown)(struct os_provider *,
                        const struct os_platform_snapshot *, os_resource_key,
                        struct os_provider_transaction *);
};

/* Canonical topology is staged into the Core publication frame. */
os_result os_resource_transaction_validate(
    const struct os_provider_transaction *transaction, os_resource_key key,
    os_epoch epoch, enum os_resource_transaction_stage stage);
os_result os_resource_transaction_validate_provider(
    const struct os_provider_transaction *transaction,
    const struct os_provider *provider,
    enum os_resource_transaction_stage stage);
os_result os_resource_graph_has_active(os_resource_key key, bool *active);
os_result os_resource_graph_has_active_epoch(os_resource_key key,
                                             os_epoch epoch, bool *active);
os_result os_resource_graph_fault_retry(os_resource_key key);
os_result os_typed_resource_graph_stage(
    const struct os_platform_snapshot *snapshot,
    struct os_typed_publication_stage *stage,
    const os_device_id *affected_devices, uint32_t affected_count);
os_result os_typed_resource_affected_idle(
    const struct os_typed_publication_frame *source_frame,
    const os_device_id *affected_devices, uint32_t affected_count);
os_result os_typed_resource_source_ledger_drained(
    const struct os_typed_publication_frame *source_frame,
    const os_device_id *affected_devices, uint32_t affected_count);
/* Read-only DYN03 proof; caller pins both frames, proves this Device is not
 * in Core's canonical affected closure, and runs outside Core spin. */
os_result os_typed_platform_device_projection_compatible(
    const struct os_typed_publication_frame *old_frame,
    const struct os_typed_publication_frame *new_frame,
    os_device_id device_id, bool *compatible);
/* Same proof before Commit, against the sole normalized epoch0 report and
 * immutable graph held by a live stage.  Caller owns the old frame pin. */
os_result os_typed_platform_device_stage_projection_compatible(
    const struct os_typed_publication_frame *old_frame,
    struct os_typed_publication_stage *stage,
    const struct os_platform_report *candidate_report,
    os_device_id device_id, bool *compatible);
os_result os_typed_resource_boot_execute(
    struct os_typed_publication_stage *stage);
os_result os_typed_resource_boot_execute_devices(
    struct os_typed_publication_stage *stage);
os_result os_typed_resource_boot_prepare_clock_ancestors(
    struct os_typed_publication_stage *stage);
os_result os_typed_resource_boot_reset_pulse(
    struct os_typed_publication_stage *stage, os_resource_key reset_key,
    const os_fmc_target_desc *targets, uint32_t target_count);
/* Borrow the current BootReady stage only across the BSP external-memory
 * callback.  FMC checks actual RUN claims and provider Observe through it. */
os_result os_typed_resource_boot_fmc_scope_begin(
    struct os_typed_publication_stage *stage,
    struct os_registry_epoch_transition *transition,
    os_epoch source_epoch);
void os_typed_resource_boot_fmc_scope_end(void);
os_result os_typed_resource_boot_fmc_provider_ready(
    os_resource_key key, os_epoch source_epoch);
os_result os_typed_resource_boot_verify(
    struct os_typed_publication_stage *stage);
os_result os_typed_resource_boot_adopt_preflight(
    struct os_typed_publication_stage *stage);
os_result os_typed_resource_boot_abort_preflight(
    struct os_typed_publication_stage *stage);
os_result os_typed_resource_boot_undo(
    struct os_typed_publication_stage *stage);
void os_typed_resource_boot_adopt(
    struct os_typed_publication_frame *published_frame);
/* The sole BootBegin transition holds the existing resource operation gate
 * around the architecture callback.  Apply uses the same g_transaction. */
os_result os_typed_resource_boot_clock_scope_begin(
    const struct os_registry_epoch_transition *transition,
    const struct os_platform_snapshot *snapshot);
os_result os_typed_resource_boot_clock_scope_end(void);
bool os_typed_resource_boot_clock_scope_active(void);
os_result os_typed_resource_boot_clock_apply(
    struct os_provider *provider, os_resource_key key,
    const os_clock_provider_ops *ops, os_clock_prepared_plan *plan);
os_result os_typed_clock_boot_apply_prepared(os_clock_prepared_plan *plan);

#endif
