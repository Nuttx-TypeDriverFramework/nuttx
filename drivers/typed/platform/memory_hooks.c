/* Real architecture hooks are registered at boot and never replaced. */
#include "memory_internal.h"
#include "memory_hooks_layout.h"

#include <generated/typed/product_profile.h>
#include <nuttx/cache.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <arch/barriers.h>
#include "../core/internal.h"

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))
#define INIT_ABI(x) do { (x).abi.abi_size = sizeof(x); \
                         (x).abi.abi_major = 1; \
                         (x).abi.abi_minor = 0; } while (0)

static os_typed_memory_hook_slot g_hooks[NONZERO(OS_CFG_MEMORY_HOOKS)];
static uint32_t g_hook_count;
static bool g_frozen;
static spinlock_t g_hook_lock = SP_UNLOCKED;

os_result os_memory_register_hooks(const os_memory_hook_ops *ops)
{
  irqstate_t flags;
  uint32_t i;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (ops == NULL || ops->id == 0 || ops->barrier == NULL ||
      (ops->clean == NULL && ops->invalidate != NULL) ||
      (ops->clean != NULL && ops->invalidate == NULL))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_hook_lock);
  if (g_frozen)
    {
      spin_unlock_irqrestore(&g_hook_lock, flags);
      return RESULT(OS_BUSY);
    }

  for (i = 0; i < g_hook_count; i++)
    {
      if (g_hooks[i]->id == ops->id)
        {
          spin_unlock_irqrestore(&g_hook_lock, flags);
          return RESULT(OS_CONFIG_CONFLICT);
        }
    }

  if (g_hook_count == OS_CFG_MEMORY_HOOKS)
    {
      spin_unlock_irqrestore(&g_hook_lock, flags);
      return RESULT(OS_NO_MEMORY);
    }

  g_hooks[g_hook_count++] = ops;
  spin_unlock_irqrestore(&g_hook_lock, flags);
  return RESULT(OS_OK);
}

void os_typed_memory_hooks_freeze(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_hook_lock);
  g_frozen = true;
  spin_unlock_irqrestore(&g_hook_lock, flags);
}

const os_memory_hook_ops *os_typed_memory_hook_find(os_memory_hook_id id)
{
  uint32_t i;
  if (id == 0)
    {
      return NULL;
    }

  for (i = 0; i < g_hook_count; i++)
    {
      if (g_hooks[i]->id == id)
        {
          return g_hooks[i];
        }
    }

  return NULL;
}

os_result os_typed_memory_publish_executable(os_master_id cpu_id,
                                              uintptr_t address,
                                              uint32_t length,
                                              os_epoch epoch)
{
  os_platform_report *report;
  os_platform_report_view view;
  os_epoch actual_epoch;
  os_result result;
  uint32_t i;
  uint32_t j;
  bool covered = false;
  bool state_found = false;
  uint32_t cpu_count = 0;
  os_master_id executing_cpu;

  if (cpu_id == 0 || length == 0 || epoch == 0 ||
      address > UINTPTR_MAX - length)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  result = os_typed_current_cpu_master_id(&executing_cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (executing_cpu != cpu_id)
    {
      return RESULT(OS_UNSUPPORTED);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  INIT_ABI(view);
  result = os_platform_report_get_view(report, &view, &actual_epoch);
  if (result.code != OS_OK || actual_epoch != epoch)
    {
      os_platform_report_release(report);
      return RESULT(OS_BUSY);
    }

  for (i = 0; i < view.master_count; i++)
    {
      if (view.masters[i].kind == OS_MASTER_CPU)
        {
          cpu_count++;
        }
    }

  if (cpu_count != 1)
    {
      /* shortcut: multi-CPU executable publication needs rendezvous;
       * enable it with an architecture hook that acknowledges every CPU. */
      os_platform_report_release(report);
      return RESULT(OS_UNSUPPORTED);
    }

  for (i = 0; i < view.view_count; i++)
    {
      const os_master_address_view *v = &view.views[i];
      covered = false;
      if (v->master_id != cpu_id || address < v->address_base ||
          address - v->address_base > v->length ||
          length > v->length - (address - v->address_base))
        {
          continue;
        }

      for (j = 0; j < view.edge_count; j++)
        {
          if (view.edges[j].master_id == cpu_id &&
              view.edges[j].view_id == v->id &&
              view.edges[j].known == 1 &&
              (view.edges[j].access & OS_MEM_EXECUTE) != 0)
            {
              covered = true;
              break;
            }
        }

      if (!covered)
        {
          continue;
        }

      {
        bool ready = false;
        for (j = 0; j < view.region_count; j++)
          {
            if (view.regions[j].id == v->backing_id &&
                view.regions[j].readiness == OS_MEMORY_READY)
              {
                ready = true;
                break;
              }
          }

        if (!ready)
          {
            result = RESULT(OS_UNAVAILABLE);
            goto done;
          }
      }

      for (j = 0; j < view.cpu_state_count; j++)
        {
          const os_cpu_memory_snapshot *state = &view.cpu_state[j];
          const os_memory_hook_ops *hook;
          uint64_t first;
          uint64_t end;
          uint32_t line;
          uint64_t view_offset = address - v->address_base;
          if (state->cpu_id != cpu_id || state->view_id != v->id ||
              view_offset < state->view_offset ||
              view_offset - state->view_offset > state->length ||
              length > state->length -
                  (view_offset - state->view_offset))
            {
              continue;
            }

          state_found = true;
          hook = os_typed_memory_hook_find(state->hook_id);
          if (state->cache_mode == OS_CACHE_WRITE_BACK)
            {
              if (hook == NULL || hook->clean == NULL)
                {
                  result = RESULT(OS_UNSUPPORTED);
                  goto done;
                }

              line = state->cache_line_bytes;
              if (line == 0 || address + length > UINTPTR_MAX - (line - 1))
                {
                  result = RESULT(OS_INVALID_ARGUMENT);
                  goto done;
                }

              first = address - address % line;
              end = (address + length + line - 1) & ~(uint64_t)(line - 1);
              result = hook->clean(cpu_id, first, end - first);
              if (result.code != OS_OK)
                {
                  goto done;
                }
            }

          if (hook != NULL)
            {
              result = hook->barrier(cpu_id, 1);
              if (result.code != OS_OK)
                {
                  goto done;
                }
            }

          UP_DSB();
          up_invalidate_icache(address, address + length);
          UP_DSB();
          UP_ISB();
          result = RESULT(OS_OK);
          goto done;
        }
    }

  result = state_found ? RESULT(OS_OK) : RESULT(OS_UNSUPPORTED);
done:
  os_platform_report_release(report);
  return result;
}
