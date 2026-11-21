/* One Boot owner for the sealed candidate and Core publication transition. */
#include "config_coordinator.h"
#include "generated_internal.h"
#include "internal.h"
#include "../core/internal.h"
#include "../core/publication_internal.h"
#include "../core/registry_epoch.h"
#include "../platform/memory_internal.h"
#include "../platform/resource_internal.h"
#include "../platform/arch_critical_internal.h"
#include "../providers/provider_internal.h"
#ifndef OS_TYPED_CORE_UART_ONLY
#include "../fmc/fmc_internal.h"
#endif
#include "../platform/memory_plan.h"
#include "../core/workers.h"

#include <nuttx/spinlock.h>
#include <nuttx/typed/memory.h>
#include <generated/typed/product_profile.h>
#include <string.h>
#include <assert.h>

#define RESULT(c) ((os_result){(c), OS_DOMAIN_PLATFORM, 0, 0})

static spinlock_t g_coordinator_lock = SP_UNLOCKED;
static bool g_boot_busy;
static const os_platform_snapshot *g_boot_candidate;
static os_arch_critical_plan g_boot_clock_critical;
static os_arch_critical_result g_boot_clock_result;
static os_platform_report_view g_boot_observed;
static os_report_error g_boot_report_error;
static struct os_typed_worker_boot_report g_boot_workers;
static os_registry_publish_state g_boot_states[
    (OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES) == 0 ? 1 :
    (OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES)];

static void boot_report_release(os_platform_report *report)
{
  if (report != NULL && os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }
}

static void boot_candidate_clear(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_coordinator_lock);
  g_boot_candidate = NULL;
  g_boot_busy = false;
  spin_unlock_irqrestore(&g_coordinator_lock, flags);
}

static os_result boot_states_registered(
    const os_platform_snapshot *snapshot, uint32_t *count)
{
  return os_generated_platform_registered_states(snapshot, g_boot_states,
      OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES, count);
}

os_result os_typed_config_boot_candidate_snapshot(
    const os_platform_snapshot **out)
{
  irqstate_t flags;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_coordinator_lock);
  if (!g_boot_busy || g_boot_candidate == NULL)
    {
      spin_unlock_irqrestore(&g_coordinator_lock, flags);
      return RESULT(OS_UNAVAILABLE);
    }

  *out = g_boot_candidate;
  spin_unlock_irqrestore(&g_coordinator_lock, flags);
  return RESULT(OS_OK);
}

static os_result boot_register(const os_platform_snapshot *snapshot,
                               os_deadline deadline)
{
  os_result rc;
  bool registration_open = false;

  rc = os_typed_bsp_boot_invoke(OS_TYPED_BSP_INTERNAL_MEMORY, 0, deadline);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_bsp_boot_invoke(OS_TYPED_BSP_REGISTER_PROVIDERS,
                                0, deadline);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_generated_platform_instances_register(snapshot);
  if (rc.code != OS_OK)
    {
      goto discard_build;
    }

  rc = os_typed_publication_registration_begin(snapshot);
  if (rc.code != OS_OK)
    {
      goto discard_build;
    }

  registration_open = true;
  rc = os_typed_bsp_boot_invoke(OS_TYPED_BSP_REGISTER_BACKENDS,
                                0, deadline);
  if (rc.code != OS_OK)
    {
      goto discard_build;
    }

  rc = os_typed_publication_registration_end(snapshot);
  if (rc.code != OS_OK)
    {
      goto discard_build;
    }

  registration_open = false;
  os_typed_bsp_freeze_registration();
  return RESULT(OS_OK);

discard_build:
  if (registration_open)
    {
      os_result ended = os_typed_publication_registration_end(snapshot);
      if (ended.code != OS_OK)
        {
          return ended;
        }
    }

  os_result discarded = os_typed_publication_build_discard(snapshot);
  if (discarded.code != OS_OK && discarded.code != OS_INVALID_CONTEXT)
    {
      return discarded;
    }

  return rc;
}

static os_result boot_prepare_clocks(
    os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot)
{
  const os_platform_boot_action *actions;
  uint32_t action_count;
  uint32_t i;
  os_result rc = os_typed_config_snapshot_boot_actions(snapshot, &actions,
                                                       &action_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  for (i = 0; i < action_count; i++)
    {
      const os_clock_switch_plan *goal;
      const os_clock_output_desc *output;
      struct os_typed_clock_boot_plan *owned;
      if (actions[i].stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY ||
          actions[i].operation != OS_BOOT_OPERATION_PREPARE_PROVIDER ||
          actions[i].provider.kind != OS_RESOURCE_CLOCK)
        {
          continue;
        }

      rc = os_typed_config_snapshot_clock_goal_at(snapshot,
          actions[i].parameter, &goal);
      if (rc.code != OS_OK)
        {
          return rc;
        }

      rc = os_platform_snapshot_get_clock_output(snapshot,
          actions[i].provider.id, &output);
      if (rc.code != OS_OK || output->clock_id != goal->resource_id)
        {
          return RESULT(OS_CONFIG_CONFLICT);
        }

      rc = os_typed_clock_boot_prepare(transition, snapshot,
                                       goal->resource_id, &owned);
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  return RESULT(OS_OK);
}

static os_result boot_execute_clocks(
    os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot,
    const os_platform_report *safe_internal_report,
    os_deadline deadline)
{
  os_clock_prepared_plan *const *plans;
  os_result rc;
  os_result ended;
  uint32_t count;

  rc = os_typed_clock_boot_plan_list(transition, &plans, &count);
  if (rc.code != OS_OK || count == 0)
    {
      return rc;
    }

  if (OS_CFG_PLATFORM_CPU_COUNT != 1)
    {
      return RESULT(OS_UNSUPPORTED);
    }

  memset(&g_boot_clock_critical, 0, sizeof(g_boot_clock_critical));
  g_boot_clock_critical.abi.abi_size = sizeof(g_boot_clock_critical);
  g_boot_clock_critical.abi.abi_major = 1;
  g_boot_clock_critical.source_epoch = 0;
  g_boot_clock_critical.cpu_mask = 1;
  g_boot_clock_critical.clocks = plans;
  g_boot_clock_critical.clock_count = count;
  g_boot_clock_critical.deadline = deadline;

  rc = os_typed_arch_critical_boot_preflight(transition, snapshot,
      safe_internal_report, &g_boot_clock_critical);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_resource_boot_clock_scope_begin(transition, snapshot);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  memset(&g_boot_clock_result, 0, sizeof(g_boot_clock_result));
  g_boot_clock_result.abi.abi_size = sizeof(g_boot_clock_result);
  g_boot_clock_result.abi.abi_major = 1;
  rc = os_typed_arch_critical_boot_execute(transition, snapshot,
      safe_internal_report, &g_boot_clock_critical,
      &g_boot_clock_result);
  ended = os_typed_resource_boot_clock_scope_end();
  if (ended.code != OS_OK)
    {
      return ended;
    }

  if (rc.code != OS_OK)
    {
      return rc;
    }

  return os_typed_clock_boot_observe_all(transition);
}

static os_result boot_collect(uint32_t stage,
                              os_platform_report **candidate)
{
  os_result rc;
  memset(&g_boot_observed, 0, sizeof(g_boot_observed));
  memset(&g_boot_report_error, 0, sizeof(g_boot_report_error));
  rc = bsp_collect_platform_report(stage, &g_boot_observed);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (stage == OS_BOOT_STAGE_SAFE_INTERNAL)
    {
      /* The selected collector may register actual cache hooks. */
      os_typed_memory_hooks_freeze();
    }

  return os_platform_report_normalize(&g_boot_observed, candidate,
                                       &g_boot_report_error);
}

#ifndef OS_TYPED_CORE_UART_ONLY
static os_result boot_pulse_fmc_resets(
    os_typed_publication_stage *stage,
    const os_platform_snapshot *snapshot, os_epoch source_epoch)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t i;
  os_result rc = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  (void)resources;
  (void)dependencies;
  (void)resource_count;
  (void)dependency_count;
  for (i = 0; i < device_count; i++)
    {
      const os_fmc_target_desc *targets;
      os_resource_key reset_key = {0, 0};
      uint32_t target_count;
      uint32_t matches = 0;
      uint32_t target_index;
      if (!devices[i].enabled ||
          devices[i].family_id != OS_FAMILY_FMC ||
          devices[i].parent_device_id != 0)
        {
          continue;
        }

      rc = os_typed_fmc_controller_targets(devices[i].descriptor_id,
                                            source_epoch, &targets,
                                            &target_count);
      if (rc.code != OS_OK)
        {
          return rc;
        }

      for (target_index = 0; target_index < target_count; target_index++)
        {
          const os_platform_resource_ref *refs;
          const os_platform_device *child = NULL;
          os_platform_binding_entry binding;
          uint32_t ref_count;
          uint32_t binding_id;
          uint32_t j;
          for (j = 0; j < device_count; j++)
            {
              if (devices[j].device_id ==
                      targets[target_index].target_device_id &&
                  devices[j].parent_device_id == devices[i].device_id &&
                  devices[j].family_id == OS_FAMILY_FMC &&
                  devices[j].enabled)
                {
                  if (child != NULL)
                    {
                      return RESULT(OS_CONFIG_CONFLICT);
                    }

                  child = &devices[j];
                }
            }

          if (child == NULL)
            {
              return RESULT(OS_CONFIG_CONFLICT);
            }

          rc = os_typed_config_snapshot_device_claim_refs(snapshot,
              child->descriptor_id, &refs, &ref_count, &binding_id);
          if (rc.code != OS_OK || binding_id != child->binding_id)
            {
              return rc.code == OS_OK ? RESULT(OS_CONFIG_CONFLICT) : rc;
            }

          memset(&binding, 0, sizeof(binding));
          binding.abi.abi_size = sizeof(binding);
          binding.abi.abi_major = 1;
          rc = os_platform_binding_get(binding_id, &binding);
          if (rc.code != OS_OK ||
              binding.binding_major != child->binding_major ||
              binding.binding_minor < child->binding_minor)
            {
              return rc.code == OS_OK ? RESULT(OS_VERSION_MISMATCH) : rc;
            }

          for (j = 0; j < ref_count; j++)
            {
              const struct os_typed_claim_role *role;
              if (refs[j].role != OS_TYPED_FMC_INIT_RESET_WIRE_ROLE)
                {
                  continue;
                }

              role = os_typed_claim_role_find(binding_id, refs[j].role);
              if (role == NULL ||
                  role->resource_kind != OS_RESOURCE_RESET ||
                  role->phase != OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE ||
                  role->claim_use != OS_TYPED_CLAIM_USE_RUN ||
                  role->constraint_source !=
                      OS_TYPED_CLAIM_SOURCE_FRAME_TARGET ||
                  refs[j].kind != OS_RESOURCE_RESET ||
                  refs[j].resource_id == 0)
                {
                  return RESULT(OS_CONFIG_CONFLICT);
                }

              matches++;
              reset_key.kind = OS_RESOURCE_RESET;
              reset_key.id = refs[j].resource_id;
            }
        }

      if (matches > 1)
        {
          return RESULT(OS_CONFIG_CONFLICT);
        }

      if (matches == 0)
        {
          continue;
        }

      rc = os_typed_resource_boot_reset_pulse(stage, reset_key,
                                               targets, target_count);
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  return RESULT(OS_OK);
}
#endif

static void boot_cancel_before_publish(
    os_registry_epoch_transition *transition,
    os_typed_publication_stage *stage,
    os_platform_report *safe_internal_report)
{
  os_result rc = os_typed_clock_boot_undo_all(transition);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }

  if (stage != NULL)
    {
      rc = os_typed_resource_boot_undo(stage);
      if (rc.code != OS_OK && rc.code != OS_NOT_FOUND)
        {
          os_typed_publication_fail_irreversible(stage, 0, rc.code);
        }

      rc = os_typed_publication_abort(stage, true);
      if (rc.code != OS_OK)
        {
          os_typed_publication_fail_irreversible(stage, 0, rc.code);
        }
    }

  boot_report_release(safe_internal_report);
  rc = os_typed_registry_boot_abort(transition, true);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(NULL, 0, rc.code);
    }
}

static os_result boot_publish_only(
    const os_platform_snapshot *snapshot, os_deadline deadline,
    os_registry_epoch_transition **out_transition)
{
  os_registry_epoch_transition *transition = NULL;
  os_typed_publication_stage *stage = NULL;
  os_platform_report *safe_report = NULL;
  os_platform_report *final_report;
  os_registry_publication_result publication;
  uint32_t state_count;
  os_result rc;

  *out_transition = NULL;
  rc = boot_collect(OS_BOOT_STAGE_SAFE_INTERNAL, &safe_report);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_registry_boot_begin(snapshot, &transition);
  if (rc.code != OS_OK)
    {
      boot_report_release(safe_report);
      return rc;
    }

  rc = boot_states_registered(snapshot, &state_count);
  if (rc.code == OS_OK)
    {
      rc = os_typed_publication_prepare(transition, NULL, snapshot,
          NULL, g_boot_states, state_count,
          OS_TYPED_PUBLICATION_BOOT_ONLY, &stage);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_resource_graph_stage(snapshot, stage, NULL, 0);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_resource_boot_prepare_clock_ancestors(stage);
    }

  if (rc.code == OS_OK)
    {
      rc = boot_prepare_clocks(transition, snapshot);
    }

  if (rc.code == OS_OK)
    {
      rc = boot_execute_clocks(transition, snapshot, safe_report,
                                deadline);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_resource_boot_execute(stage);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_resource_boot_verify(stage);
    }

  if (rc.code != OS_OK)
    {
      boot_cancel_before_publish(transition, stage, safe_report);
      return rc;
    }

  boot_report_release(safe_report);
  safe_report = NULL;
  final_report = os_typed_publication_reserved_report(stage);
  if (final_report == NULL)
    {
      os_typed_publication_fail_irreversible(stage, 0,
                                              OS_CONFIG_CONFLICT);
    }

  memset(&g_boot_observed, 0, sizeof(g_boot_observed));
  rc = bsp_collect_platform_report(OS_BOOT_STAGE_CORE_CLOCKS,
                                    &g_boot_observed);
  if (rc.code == OS_OK)
    {
      rc = os_typed_report_normalize_reserved(final_report,
          &g_boot_observed, &g_boot_report_error);
    }

  if (rc.code == OS_OK)
    {
      memset(&publication, 0, sizeof(publication));
      publication.abi.abi_size = sizeof(publication);
      publication.abi.abi_major = 1;
      rc = os_registry_epoch_publish(transition, final_report,
                                     g_boot_states, state_count,
                                     &publication);
    }

  if (rc.code != OS_OK)
    {
      boot_cancel_before_publish(transition, stage, NULL);
      return rc;
    }

#ifndef OS_TYPED_CORE_UART_ONLY
  rc = os_typed_fmc_report_published(publication.effective_epoch);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(NULL, 0, rc.code);
    }
#endif

  rc = os_typed_clock_boot_release_all(transition);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(NULL, 0, rc.code);
    }

  *out_transition = transition;
  return RESULT(OS_OK);
}

static os_result boot_ready(const os_platform_snapshot *snapshot,
                            os_registry_epoch_transition *transition,
                            os_deadline deadline)
{
  os_typed_publication_stage *stage = NULL;
  struct os_typed_memory_plan *memory_plan = NULL;
  const os_platform_report_view *controlled;
  const os_platform_report_view *merged;
  os_platform_report *reserved;
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  os_registry_publication_result publication;
  os_backing_id backing = 0;
  uintptr_t cpu_base;
  size_t length;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t state_count;
  uint32_t i;
  bool external_done = false;
  bool fmc_scope_active = false;
  os_epoch boot_epoch;
#if OS_CFG_EXTERNAL_HEAP_ADMIT
  uint64_t occupied;
#endif
  os_result rc;

  rc = boot_states_registered(snapshot, &state_count);
  if (rc.code == OS_OK)
    {
      rc = os_typed_publication_prepare(transition, NULL, snapshot,
          NULL, g_boot_states, state_count,
          OS_TYPED_PUBLICATION_BOOT_READY, &stage);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_resource_graph_stage(snapshot, stage, NULL, 0);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_resource_boot_execute(stage);
    }

  if (rc.code != OS_OK)
    {
      goto before_external;
    }

  rc = os_platform_report_acquire(&reserved);
  if (rc.code != OS_OK)
    {
      goto before_external;
    }

  rc = os_typed_report_epoch(reserved, &boot_epoch);
  boot_report_release(reserved);
  if (rc.code != OS_OK || boot_epoch == 0)
    {
      rc = RESULT(OS_UNAVAILABLE);
      goto before_external;
    }

#ifndef OS_TYPED_CORE_UART_ONLY
  rc = boot_pulse_fmc_resets(stage, snapshot, boot_epoch);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }
#endif

  rc = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }

  (void)resources;
  (void)dependencies;
  (void)resource_count;
  (void)dependency_count;
  for (i = 0; i < device_count; i++)
    {
      if (!devices[i].enabled || devices[i].family_id != OS_FAMILY_FMC ||
          devices[i].parent_device_id == 0)
        {
          continue;
        }

      if (!fmc_scope_active)
        {
          rc = os_typed_resource_boot_fmc_scope_begin(stage, transition,
                                                       boot_epoch);
          if (rc.code != OS_OK)
            {
              os_typed_publication_fail_irreversible(stage, 0, rc.code);
            }

          fmc_scope_active = true;
        }

      rc = os_typed_bsp_boot_invoke(OS_TYPED_BSP_EXTERNAL_MEMORY,
                                    devices[i].descriptor_id, deadline);
      if (rc.code != OS_OK)
        {
          os_typed_resource_boot_fmc_scope_end();
          os_typed_publication_fail_irreversible(stage, 0, rc.code);
        }

      external_done = true;
    }

  if (fmc_scope_active)
    {
      os_typed_resource_boot_fmc_scope_end();
    }

#if OS_CFG_EXTERNAL_HEAP_ADMIT
  if (!external_done)
    {
      os_typed_publication_fail_irreversible(stage, 0,
                                              OS_CONFIG_CONFLICT);
    }
#else
  (void)external_done;
#endif

  rc = os_typed_resource_boot_execute_devices(stage);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }

  rc = os_typed_resource_boot_verify(stage);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }

  memset(&g_boot_workers, 0, sizeof(g_boot_workers));
  g_boot_workers.abi.abi_size = sizeof(g_boot_workers);
  g_boot_workers.abi.abi_major = 1;
  rc = os_typed_workers_create_parked(&g_boot_workers);
  if (rc.code != OS_OK || g_boot_workers.placement_verified != 1 ||
      g_boot_workers.kmm_after_used < g_boot_workers.kmm_before_used ||
      g_boot_workers.kmm_delta_bytes !=
          g_boot_workers.kmm_after_used - g_boot_workers.kmm_before_used)
    {
      os_typed_publication_fail_irreversible(stage, 0,
                  rc.code == OS_OK ? OS_CONFIG_CONFLICT : rc.code);
    }

#if OS_CFG_EXTERNAL_HEAP_ADMIT
  rc = os_generated_platform_internal_occupied_bytes(&occupied);
  if (rc.code != OS_OK ||
      occupied > OS_CFG_INTERNAL_CRITICAL_BUDGET_BYTES)
    {
      os_typed_publication_fail_irreversible(stage, 0,
                  rc.code == OS_OK ? OS_NO_MEMORY : rc.code);
    }
#endif

  memset(&g_boot_observed, 0, sizeof(g_boot_observed));
  rc = bsp_collect_platform_report(OS_BOOT_STAGE_EXTERNAL_MEMORY,
                                    &g_boot_observed);
  if (rc.code == OS_OK)
    {
      rc = os_typed_memory_plan_prepare(snapshot, &g_boot_observed,
                                        &memory_plan);
    }

  if (rc.code == OS_OK)
    {
      rc = os_typed_memory_plan_preinstall_view(memory_plan,
          &g_boot_observed, &controlled);
    }

#if OS_CFG_EXTERNAL_HEAP_ADMIT
  if (rc.code == OS_OK)
    {
      rc = os_typed_memory_plan_heap_extent(memory_plan,
          &g_boot_observed, 0, &backing, &cpu_base, &length);
    }

  if (rc.code == OS_OK)
    {
      os_backing_id extra_backing;
      uintptr_t extra_base;
      size_t extra_length;
      os_result extra = os_typed_memory_plan_heap_extent(memory_plan,
          &g_boot_observed, 1, &extra_backing, &extra_base,
          &extra_length);
      if (extra.code != OS_NOT_FOUND)
        {
          rc = extra.code == OS_OK ? RESULT(OS_CONFIG_CONFLICT) : extra;
        }
    }

  if (rc.code == OS_OK)
    {
      rc = os_generated_platform_heap_precheck(backing, cpu_base,
                                               length, controlled);
    }
#else
  if (rc.code == OS_OK)
    {
      os_result probe = os_typed_memory_plan_heap_extent(memory_plan,
          &g_boot_observed, 0, &backing, &cpu_base, &length);
      rc = probe.code == OS_NOT_FOUND ? RESULT(OS_OK) :
           probe.code == OS_OK ? RESULT(OS_UNSUPPORTED) : probe;
    }
#endif

  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }

  rc = os_typed_publication_seal_irreversible(stage);
  if (rc.code == OS_OK)
    {
      rc = os_typed_memory_plan_mark_irreversible(memory_plan);
    }

  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, 0, rc.code);
    }

#if OS_CFG_EXTERNAL_HEAP_ADMIT
  os_generated_platform_heap_apply(backing, cpu_base, length);
  rc = os_generated_platform_heap_postcheck(backing, cpu_base, length);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, backing, rc.code);
    }
#endif

  memset(&g_boot_observed, 0, sizeof(g_boot_observed));
  rc = bsp_collect_platform_report(OS_BOOT_STAGE_EXTERNAL_MEMORY,
                                    &g_boot_observed);
  if (rc.code == OS_OK)
    {
      rc = os_typed_memory_plan_merge_final(memory_plan,
          &g_boot_observed, &merged);
    }

  reserved = os_typed_publication_reserved_report(stage);
  if (rc.code == OS_OK && reserved != NULL)
    {
      rc = os_typed_report_normalize_reserved(reserved, merged,
                                               &g_boot_report_error);
    }

  if (rc.code != OS_OK || reserved == NULL)
    {
      os_typed_publication_fail_irreversible(stage, backing,
          rc.code == OS_OK ? OS_CONFIG_CONFLICT : rc.code);
    }

  memset(&publication, 0, sizeof(publication));
  publication.abi.abi_size = sizeof(publication);
  publication.abi.abi_major = 1;
  rc = os_registry_epoch_publish(transition, reserved,
      g_boot_states, state_count, &publication);
  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(stage, backing, rc.code);
    }

  rc = os_typed_memory_plan_commit(memory_plan);
#ifndef OS_TYPED_CORE_UART_ONLY
  if (rc.code == OS_OK)
    {
      rc = os_typed_fmc_report_published(publication.effective_epoch);
    }
#endif

  if (rc.code == OS_OK)
    {
      rc = os_typed_workers_activate();
    }

  if (rc.code == OS_OK)
    {
      rc = os_registry_epoch_finish(transition);
    }

  if (rc.code != OS_OK)
    {
      os_typed_publication_fail_irreversible(NULL, backing, rc.code);
    }

  return RESULT(OS_OK);

before_external:
  if (stage != NULL)
    {
      os_result undo = os_typed_resource_boot_undo(stage);
      if (undo.code != OS_OK && undo.code != OS_NOT_FOUND)
        {
          os_typed_publication_fail_irreversible(stage, 0, undo.code);
        }

      rc = os_typed_publication_abort(stage, true);
      if (rc.code != OS_OK)
        {
          os_typed_publication_fail_irreversible(stage, 0, rc.code);
        }
    }

  return rc;
}

os_result os_typed_config_boot_start(const os_platform_snapshot *snapshot,
                                     os_deadline deadline)
{
  os_registry_epoch_transition *transition;
  os_result rc;
  irqstate_t flags;
  if (snapshot == NULL || up_interrupt_context() ||
      os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_coordinator_lock);
  if (g_boot_busy)
    {
      spin_unlock_irqrestore(&g_coordinator_lock, flags);
      return RESULT(OS_BUSY);
    }

  g_boot_busy = true;
  g_boot_candidate = snapshot;
  spin_unlock_irqrestore(&g_coordinator_lock, flags);

  rc = boot_register(snapshot, deadline);
  if (rc.code == OS_OK)
    {
      rc = boot_publish_only(snapshot, deadline, &transition);
    }

  if (rc.code != OS_OK)
    {
      boot_candidate_clear();
      return rc;
    }

  rc = boot_ready(snapshot, transition, deadline);
  if (rc.code != OS_OK)
    {
      /* BootOnly is still true, but this product cannot open Sessions or
       * let the generated startup path continue as though Ready succeeded. */
      os_typed_publication_fail_irreversible(NULL, 0, rc.code);
    }

  boot_candidate_clear();
  return RESULT(OS_OK);
}
