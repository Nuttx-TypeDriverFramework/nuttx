/* Single architecture entry for clock, retained RAM and XIP transitions. */
#include <nuttx/typed/backend/arch_critical.h>
#include <nuttx/typed/memory.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <generated/typed/product_profile.h>
#include <assert.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/registry_epoch.h"
#include "arch_critical_internal.h"
#include "memory_internal.h"

#define RESULT(c) ((os_result){(c), OS_DOMAIN_PLATFORM, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))

static const os_arch_critical_ops *g_ops;
static void *g_context;
static spinlock_t g_lock = SP_UNLOCKED;
static bool g_executing;
static bool g_callback_active;
static union
{
  uint64_t align;
  uint8_t bytes[NONZERO(OS_CFG_PLATFORM_INTERNAL_WORKSPACE_BYTES)];
} g_workspace;
static os_arch_critical_plan g_plan_copy;
static os_arch_critical_result g_result_copy;

bool os_typed_arch_critical_available(void)
{
  return g_ops != NULL;
}

bool os_typed_arch_critical_in_callback(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_lock);
  bool active = g_callback_active;
  spin_unlock_irqrestore(&g_lock, flags);
  return active;
}

bool os_typed_arch_critical_retained(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_lock);
  bool retained = g_executing && !g_callback_active;
  spin_unlock_irqrestore(&g_lock, flags);
  return retained;
}

static void *workspace_take(size_t *used, size_t length, size_t alignment)
{
  size_t offset;
  if (alignment == 0 || *used > SIZE_MAX - (alignment - 1))
    {
      return NULL;
    }

  offset = (*used + alignment - 1) & ~(alignment - 1);
  if (offset > sizeof(g_workspace.bytes) ||
      length > sizeof(g_workspace.bytes) - offset)
    {
      return NULL;
    }

  *used = offset + length;
  return &g_workspace.bytes[offset];
}

static os_result copy_plan(const os_arch_critical_plan *plan)
{
  size_t used = 0;
  size_t bytes;
  void *p;
  g_plan_copy = *plan;

  if (plan->clock_count != 0)
    {
      if (plan->clock_count > SIZE_MAX / sizeof(*plan->clocks))
        {
          return RESULT(OS_NO_MEMORY);
        }

      bytes = plan->clock_count * sizeof(*plan->clocks);
      p = workspace_take(&used, bytes, _Alignof(os_clock_prepared_plan *));
      if (p == NULL)
        {
          return RESULT(OS_NO_MEMORY);
        }

      memcpy(p, plan->clocks, bytes);
      g_plan_copy.clocks = p;
    }

  if (plan->memory_count != 0)
    {
      if (plan->memory_count > SIZE_MAX / sizeof(*plan->memories))
        {
          return RESULT(OS_NO_MEMORY);
        }

      bytes = plan->memory_count * sizeof(*plan->memories);
      p = workspace_take(&used, bytes, _Alignof(os_arch_memory_step));
      if (p == NULL)
        {
          return RESULT(OS_NO_MEMORY);
        }

      memcpy(p, plan->memories, bytes);
      g_plan_copy.memories = p;
    }

  if (plan->dependency_count != 0)
    {
      if (plan->dependency_count >
          SIZE_MAX / sizeof(*plan->dependency_resources))
        {
          return RESULT(OS_NO_MEMORY);
        }

      bytes = plan->dependency_count *
              sizeof(*plan->dependency_resources);
      p = workspace_take(&used, bytes, _Alignof(os_resource_key));
      if (p == NULL)
        {
          return RESULT(OS_NO_MEMORY);
        }

      memcpy(p, plan->dependency_resources, bytes);
      g_plan_copy.dependency_resources = p;
    }

  return RESULT(OS_OK);
}

os_result os_arch_critical_register(const os_arch_critical_ops *ops,
                                     void *context)
{
  irqstate_t flags;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (ops == NULL || ops->preflight == NULL ||
      ops->execute == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_lock);
  if (g_ops != NULL)
    {
      spin_unlock_irqrestore(&g_lock, flags);
      return RESULT(OS_CONFIG_CONFLICT);
    }

  g_ops = ops;
  g_context = context;
  spin_unlock_irqrestore(&g_lock, flags);
  return RESULT(OS_OK);
}

static os_result validate_plan_shape(const os_arch_critical_plan *plan,
                                     bool boot)
{
  uint32_t i;

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (plan == NULL || plan->abi.abi_size < sizeof(*plan) ||
      plan->abi.abi_major != 1 ||
      (boot ? plan->source_epoch != 0 : plan->source_epoch == 0) ||
      plan->cpu_mask == 0 || plan->flags != 0 ||
      (plan->clock_count != 0 && plan->clocks == NULL) ||
      (plan->memory_count != 0 && plan->memories == NULL) ||
      (plan->dependency_count != 0 && plan->dependency_resources == NULL))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < plan->clock_count; i++)
    {
      if (plan->clocks[i] == NULL)
        {
          return RESULT(OS_INVALID_ARGUMENT);
        }
    }

  for (i = 0; i < plan->dependency_count; i++)
    {
      if (plan->dependency_resources[i].kind == 0 ||
          plan->dependency_resources[i].id == 0)
        {
          return RESULT(OS_INVALID_ARGUMENT);
        }
    }

  for (i = 0; i < plan->memory_count; i++)
    {
      if (plan->memories[i].target == 0 ||
          plan->memories[i].reserved != 0 ||
          plan->memories[i].operation < 1 ||
          plan->memories[i].operation > 4 ||
          plan->memories[i].mapped_options.read_template.tx_data != NULL ||
          plan->memories[i].mapped_options.read_template.rx_data != NULL ||
          plan->memories[i].mapped_options.write_template.tx_data != NULL ||
          plan->memories[i].mapped_options.write_template.rx_data != NULL)
        {
          return RESULT(OS_INVALID_ARGUMENT);
        }
    }

  return RESULT(OS_OK);
}

static os_result validate_plan(const os_arch_critical_plan *plan)
{
  os_platform_report *report;
  os_epoch epoch;
  os_result result = validate_plan_shape(plan, false);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_report_epoch(report, &epoch);
  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }
  if (result.code != OS_OK)
    {
      return result;
    }

  if (epoch != plan->source_epoch)
    {
      return RESULT(OS_BUSY);
    }

  return os_typed_registry_gate_validate_closed(plan->source_epoch);
}

static os_result validate_boot_plan(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot,
    const os_platform_report *safe_internal_report,
    const os_arch_critical_plan *plan)
{
  os_epoch epoch;
  os_result result = validate_plan_shape(plan, true);
  if (result.code != OS_OK || safe_internal_report == NULL)
    {
      return result.code == OS_OK ? RESULT(OS_INVALID_ARGUMENT) : result;
    }

  result = os_typed_registry_boot_token_validate(transition, snapshot);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_report_epoch(safe_internal_report, &epoch);
  if (result.code != OS_OK || epoch != 0)
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (plan->memory_count != 0 ||
      plan->clock_count > SIZE_MAX / sizeof(*plan->clocks) ||
      plan->dependency_count >
          SIZE_MAX / sizeof(*plan->dependency_resources))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_typed_boot_internal_range_check(safe_internal_report,
                                               plan, sizeof(*plan));
  if (result.code == OS_OK && plan->clock_count != 0)
    {
      result = os_typed_boot_internal_range_check(safe_internal_report,
                  plan->clocks,
                  plan->clock_count * sizeof(*plan->clocks));
    }

  if (result.code == OS_OK && plan->dependency_count != 0)
    {
      result = os_typed_boot_internal_range_check(safe_internal_report,
                  plan->dependency_resources,
                  plan->dependency_count *
                      sizeof(*plan->dependency_resources));
    }

  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_boot_internal_range_check(safe_internal_report,
                                               &g_workspace,
                                               sizeof(g_workspace));
  if (result.code == OS_OK)
    {
      result = os_typed_boot_internal_range_check(safe_internal_report,
                                                   &g_plan_copy,
                                                   sizeof(g_plan_copy));
    }

  if (result.code == OS_OK)
    {
      result = os_typed_boot_internal_range_check(safe_internal_report,
                                                   &g_result_copy,
                                                   sizeof(g_result_copy));
    }

  return result;
}

os_result os_typed_arch_critical_boot_preflight(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot,
    const os_platform_report *safe_internal_report,
    const os_arch_critical_plan *plan)
{
  os_result result = validate_boot_plan(transition, snapshot,
                                        safe_internal_report, plan);
  if (result.code != OS_OK)
    {
      return result;
    }

  return g_ops == NULL ? RESULT(OS_UNSUPPORTED) :
      g_ops->preflight(g_context, plan);
}

os_result os_arch_critical_preflight(const os_arch_critical_plan *plan)
{
  os_result result = validate_plan(plan);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (g_ops == NULL)
    {
      return RESULT(OS_UNSUPPORTED);
    }

  return g_ops->preflight(g_context, plan);
}

static os_result execute_validated(const os_arch_critical_plan *plan,
                                   os_arch_critical_result *out)
{
  os_result result;
  irqstate_t flags;
  bool executed = false;

  flags = spin_lock_irqsave(&g_lock);
  if (g_executing)
    {
      spin_unlock_irqrestore(&g_lock, flags);
      return RESULT(OS_BUSY);
    }

  g_executing = true;
  spin_unlock_irqrestore(&g_lock, flags);
  if (g_ops == NULL)
    {
      result = RESULT(OS_UNSUPPORTED);
    }
  else
    {
      result = copy_plan(plan);
      if (result.code == OS_OK)
        {
          result = g_ops->preflight(g_context, &g_plan_copy);
        }

      if (result.code == OS_OK)
        {
          executed = true;
          memset(&g_result_copy, 0, sizeof(g_result_copy));
          g_result_copy.abi.abi_size = sizeof(g_result_copy);
          g_result_copy.abi.abi_major = 1;
          g_result_copy.abi.abi_minor = 0;
          flags = spin_lock_irqsave(&g_lock);
          g_callback_active = true;
          spin_unlock_irqrestore(&g_lock, flags);
          result = g_ops->execute(g_context, &g_plan_copy,
                                   &g_result_copy);
          flags = spin_lock_irqsave(&g_lock);
          g_callback_active = false;
          spin_unlock_irqrestore(&g_lock, flags);
          if (g_result_copy.cpus_restored == 1)
            {
              *out = g_result_copy;
            }
        }
    }
  flags = spin_lock_irqsave(&g_lock);
  if (executed && g_result_copy.cpus_restored != 1)
    {
      /* Keep the workspace and transition gate owned for fatal recovery. */
      spin_unlock_irqrestore(&g_lock, flags);
      return (os_result){OS_PARTIAL_FAILURE, OS_DOMAIN_PLATFORM,
                         OS_RESULT_CONTEXT_RETAINED, 0};
    }

  g_executing = false;
  spin_unlock_irqrestore(&g_lock, flags);
  return result;
}

os_result os_arch_critical_execute(const os_arch_critical_plan *plan,
                                    os_arch_critical_result *out)
{
  os_result result;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  result = validate_plan(plan);
  return result.code == OS_OK ? execute_validated(plan, out) : result;
}

os_result os_typed_arch_critical_boot_execute(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot,
    const os_platform_report *safe_internal_report,
    const os_arch_critical_plan *plan,
    os_arch_critical_result *out)
{
  os_result result;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  result = validate_boot_plan(transition, snapshot,
                               safe_internal_report, plan);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_boot_internal_range_check(safe_internal_report,
                                               out, sizeof(*out));
  return result.code == OS_OK ? execute_validated(plan, out) : result;
}
