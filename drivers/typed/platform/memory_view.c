/* QSPI mapped windows lease the sealed report and block affected unmap. */
#include "memory_internal.h"
#include "memory_view_layout.h"
#include "../core/internal.h"

#include <generated/typed/product_profile.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#if OS_CFG_QSPI_MAPPED_LEASES > 0

#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(struct os_memory_view) == 80,
                       "ARM32 mapped view lease budget");
_Static_assert(_Alignof(struct os_memory_view) == 8,
                       "ARM32 mapped view lease alignment");
#endif

static struct os_memory_view g_views[OS_CFG_QSPI_MAPPED_LEASES];
static spinlock_t g_view_lock = SP_UNLOCKED;

static bool actual_in_report(const os_platform_report_view *report,
                             const os_memory_view_info *actual)
{
  uint32_t i;
  uint32_t j;
  bool ready = false;
  for (i = 0; i < report->region_count; i++)
    {
      if (report->regions[i].id == actual->backing_id &&
          report->regions[i].readiness == OS_MEMORY_READY)
        {
          ready = true;
          break;
        }
    }

  if (!ready)
    {
      return false;
    }

  for (i = 0; i < report->view_count; i++)
    {
      const os_master_address_view *view = &report->views[i];
      if (view->id != actual->cpu_view_id ||
          view->backing_id != actual->backing_id ||
          actual->cpu_address < view->address_base ||
          actual->cpu_address - view->address_base > view->length ||
          actual->length > view->length -
              (actual->cpu_address - view->address_base))
        {
          continue;
        }

      {
        bool cpu = false;
        for (j = 0; j < report->master_count; j++)
          {
            if (report->masters[j].id == view->master_id &&
                report->masters[j].kind == OS_MASTER_CPU)
              {
                cpu = true;
                break;
              }
          }

        if (!cpu)
          {
            continue;
          }
      }

      for (j = 0; j < report->edge_count; j++)
        {
          const os_master_region_edge *edge = &report->edges[j];
          if (edge->view_id == view->id &&
              edge->master_id == view->master_id &&
              edge->known == 1 &&
              (edge->access & actual->access) == actual->access)
            {
              uint32_t k;
              uint64_t offset = actual->cpu_address - view->address_base;
              for (k = 0; k < report->cpu_state_count; k++)
                {
                  const os_cpu_memory_snapshot *state =
                      &report->cpu_state[k];
                  if (state->cpu_id == view->master_id &&
                      state->view_id == view->id &&
                      offset >= state->view_offset &&
                      offset - state->view_offset <= state->length &&
                      actual->length <= state->length -
                          (offset - state->view_offset) &&
                      (state->access & actual->access) == actual->access)
                    {
                      return true;
                    }
                }
            }
        }
    }

  return false;
}

os_result os_typed_memory_view_acquire(os_device_id device,
                                       const os_memory_view_info *actual,
                                       os_memory_view **out)
{
  os_platform_report *report;
  os_platform_report_view report_view;
  os_epoch epoch;
  os_result result;
  void *blocker = NULL;
  irqstate_t flags;
  uint32_t i;

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (device == 0 || actual == NULL || actual->backing_id == 0 ||
      actual->cpu_view_id == 0 || actual->length == 0 ||
      actual->cpu_address > UINTPTR_MAX ||
      actual->length - 1 > UINTPTR_MAX - actual->cpu_address ||
      actual->access == 0 ||
      (actual->access & ~(OS_MEM_READ | OS_MEM_WRITE |
                          OS_MEM_EXECUTE)) != 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (actual->abi.abi_size < sizeof(*actual) ||
      actual->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  report_view.abi.abi_size = sizeof(report_view);
  report_view.abi.abi_major = 1;
  report_view.abi.abi_minor = 0;
  result = os_platform_report_get_view(report, &report_view, &epoch);
  if (result.code == OS_OK &&
      (actual->report_epoch != epoch ||
       !actual_in_report(&report_view, actual)))
    {
      result = RESULT(OS_CONFIG_CONFLICT);
    }

  if (result.code != OS_OK)
    {
      os_platform_report_release(report);
      return result;
    }

  result = os_typed_registry_gate_enter(device, epoch,
                                         OS_TYPED_GATE_PREPARED, &blocker);
  if (result.code != OS_OK)
    {
      os_platform_report_release(report);
      return result;
    }

  flags = spin_lock_irqsave(&g_view_lock);
  for (i = 0; i < OS_CFG_QSPI_MAPPED_LEASES; i++)
    {
      if (g_views[i].state == 0)
        {
          g_views[i].state = 1;
          g_views[i].device = device;
          g_views[i].report = report;
          g_views[i].blocker = blocker;
          g_views[i].hardware_refs = 0;
          g_views[i].info = *actual;
          g_views[i].info.abi.abi_size = sizeof(g_views[i].info);
          g_views[i].info.abi.abi_major = 1;
          g_views[i].info.abi.abi_minor = 0;
          *out = &g_views[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_view_lock, flags);
  if (*out == NULL)
    {
      os_typed_registry_gate_leave(blocker);
      os_platform_report_release(report);
      return RESULT(OS_NO_MEMORY);
    }

  return RESULT(OS_OK);
}

os_result os_memory_view_get_info(os_memory_view *view,
                                  os_memory_view_info *out)
{
  irqstate_t flags;
  if (view == NULL || out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_view_lock);
  if (view->state != 1)
    {
      spin_unlock_irqrestore(&g_view_lock, flags);
      return RESULT(OS_BUSY);
    }

  *out = view->info;
  spin_unlock_irqrestore(&g_view_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_memory_view_hold(os_memory_view *view)
{
  irqstate_t flags;
  if (view == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_view_lock);
  if (view->state != 1 || view->hardware_refs == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_view_lock, flags);
      return RESULT(OS_BUSY);
    }

  view->hardware_refs++;
  spin_unlock_irqrestore(&g_view_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_memory_view_drop(os_memory_view *view)
{
  irqstate_t flags;
  if (view == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_view_lock);
  if (view->state != 1 || view->hardware_refs == 0)
    {
      spin_unlock_irqrestore(&g_view_lock, flags);
      return RESULT(OS_INVALID_ARGUMENT);
    }

  view->hardware_refs--;
  spin_unlock_irqrestore(&g_view_lock, flags);
  return RESULT(OS_OK);
}

bool os_typed_memory_view_device_busy(os_device_id device)
{
  irqstate_t flags = spin_lock_irqsave(&g_view_lock);
  uint32_t i;
  bool busy = false;
  for (i = 0; i < OS_CFG_QSPI_MAPPED_LEASES; i++)
    {
      if (g_views[i].state != 0 && g_views[i].device == device)
        {
          busy = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_view_lock, flags);
  return busy;
}

os_result os_memory_view_release(os_memory_view *view)
{
  os_result result;
  os_platform_report *report;
  irqstate_t flags;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (view == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_view_lock);
  if (view->state != 1 || view->hardware_refs != 0)
    {
      spin_unlock_irqrestore(&g_view_lock, flags);
      return RESULT(OS_BUSY);
    }

  view->state = 2;
  report = view->report;
  spin_unlock_irqrestore(&g_view_lock, flags);
  result = os_typed_registry_gate_leave(view->blocker);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_view_lock);
      view->state = 1;
      spin_unlock_irqrestore(&g_view_lock, flags);
      return result;
    }

  flags = spin_lock_irqsave(&g_view_lock);
  view->state = 0;
  view->report = NULL;
  view->blocker = NULL;
  spin_unlock_irqrestore(&g_view_lock, flags);
  return os_platform_report_release(report);
}

#else

os_result os_typed_memory_view_acquire(os_device_id device,
                                       const os_memory_view_info *actual,
                                       os_memory_view **out)
{
  (void)device;
  (void)actual;
  if (out != NULL)
    {
      *out = NULL;
    }

  return RESULT(OS_UNSUPPORTED);
}

os_result os_memory_view_get_info(os_memory_view *view,
                                  os_memory_view_info *out)
{
  (void)view;
  (void)out;
  return RESULT(OS_UNSUPPORTED);
}

os_result os_memory_view_release(os_memory_view *view)
{
  (void)view;
  return RESULT(OS_UNSUPPORTED);
}

os_result os_typed_memory_view_hold(os_memory_view *view)
{
  (void)view;
  return RESULT(OS_UNSUPPORTED);
}

os_result os_typed_memory_view_drop(os_memory_view *view)
{
  (void)view;
  return RESULT(OS_UNSUPPORTED);
}

bool os_typed_memory_view_device_busy(os_device_id device)
{
  (void)device;
  return false;
}

#endif
