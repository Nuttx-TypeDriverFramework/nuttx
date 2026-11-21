/* A mapping owns the report, pool block and platform gate until safe return. */
#include "memory_internal.h"
#include "dma_mapping_layout.h"
#include "../core/internal.h"

#include <generated/typed/product_profile.h>
#include <nuttx/spinlock.h>
#include <nuttx/irq.h>
#include <arch/barriers.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#define DETAIL(c, d) ((os_result){(c), OS_DOMAIN_MEMORY, 0, (d)})
#define NONZERO(n) ((n) == 0 ? 1 : (n))
#define INIT_ABI(x) do { (x).abi.abi_size = sizeof(x); \
                         (x).abi.abi_major = 1; \
                         (x).abi.abi_minor = 0; } while (0)
#define MAPPING_FREE 0
#define MAPPING_PREPARING 1
#define MAPPING_PREPARED 2
#define MAPPING_SUBMITTED 3
#define MAPPING_COMPLETING 4
#define MAPPING_COMPLETED 5
#define MAPPING_FAULT_PREPARE 6
#define MAPPING_RELEASE_RETRY 7
#define DMA_CLEANUP_RETRY_NS UINT64_C(10000000)

static os_result buffer_retained(os_result result)
{
  result.flags |= OS_RESULT_BUFFER_RETAINED;
  return result;
}

static struct os_dma_mapping g_mappings[NONZERO(OS_CFG_MEMORY_MAPPINGS)];
static spinlock_t g_mapping_lock = SP_UNLOCKED;
static struct diag_slot g_diagnostics[
    NONZERO(OS_CFG_CORE_STATIC_DEVICES + OS_CFG_CORE_DYNAMIC_DEVICES)];

static void add64(uint64_t *value, uint64_t amount)
{
  *value = *value > UINT64_MAX - amount ? UINT64_MAX : *value + amount;
}

static struct diag_slot *diagnostics_for(os_device_id device)
{
  struct diag_slot *empty = NULL;
  uint32_t i;
  for (i = 0; i < OS_CFG_CORE_STATIC_DEVICES +
                  OS_CFG_CORE_DYNAMIC_DEVICES; i++)
    {
      if (g_diagnostics[i].device == device)
        {
          return &g_diagnostics[i];
        }

      if (empty == NULL && g_diagnostics[i].device == 0)
        {
          empty = &g_diagnostics[i];
        }
    }

  if (empty != NULL)
    {
      empty->device = device;
    }

  return empty;
}

static const os_transport_path_desc *find_path(
    const os_platform_report_view *v, os_transport_path_id id)
{
  uint32_t i;
  for (i = 0; i < v->path_count; i++)
    {
      if (v->paths[i].id == id)
        {
          return &v->paths[i];
        }
    }

  return NULL;
}

static bool ready_backing(const os_platform_report_view *v,
                          os_backing_id backing);

static const os_master_address_view *find_cpu_range(
    const os_platform_report_view *v, os_master_id cpu,
    uintptr_t address, uint32_t length, uint32_t access,
    os_backing_id *backing, uint64_t *offset)
{
  uint32_t i;
  uint32_t j;
  for (i = 0; i < v->view_count; i++)
    {
      const os_master_address_view *view = &v->views[i];
      if (view->master_id != cpu || address < view->address_base ||
          address - view->address_base > view->length ||
          length > view->length - (address - view->address_base))
        {
          continue;
        }

      for (j = 0; j < v->edge_count; j++)
        {
          const os_master_region_edge *edge = &v->edges[j];
          if (edge->master_id == cpu && edge->view_id == view->id &&
              edge->known == 1 && (edge->access & access) == access)
            {
              *backing = view->backing_id;
              *offset = view->backing_offset +
                        address - view->address_base;
              return view;
            }
        }
    }

  return NULL;
}

static bool cpu_copy_allowed(const os_platform_report_view *v,
                             os_master_id cpu, uintptr_t address,
                             uint32_t length, uint32_t access)
{
  uint64_t cursor = address;
  uint64_t end = cursor + length;
  while (cursor < end)
    {
      uint64_t chunk = 0;
      uint32_t i;
      uint32_t j;
      for (i = 0; i < v->view_count; i++)
        {
          const os_master_address_view *view = &v->views[i];
          if (view->master_id != cpu || cursor < view->address_base ||
              cursor >= view->address_base + view->length)
            {
              continue;
            }

          for (j = 0; j < v->edge_count; j++)
            {
              const os_master_region_edge *edge = &v->edges[j];
              if (edge->master_id == cpu && edge->view_id == view->id &&
                  edge->known == 1 &&
                  (edge->access & access) == access &&
                  ready_backing(v, view->backing_id))
                {
                  chunk = view->address_base + view->length - cursor;
                  if (chunk > end - cursor)
                    {
                      chunk = end - cursor;
                    }

                  break;
                }
            }

          if (chunk != 0)
            {
              break;
            }
        }

      if (chunk == 0)
        {
          return false;
        }

      cursor += chunk;
    }

  return true;
}

static bool map_master(const os_platform_report_view *v,
                       os_master_id master, os_backing_id backing,
                       uint64_t offset, uint32_t length,
                       uint32_t access, uint64_t *bus_address)
{
  uint32_t i;
  uint32_t j;
  for (i = 0; i < v->view_count; i++)
    {
      const os_master_address_view *view = &v->views[i];
      if (view->master_id != master || view->backing_id != backing ||
          offset < view->backing_offset ||
          offset - view->backing_offset > view->length ||
          length > view->length - (offset - view->backing_offset))
        {
          continue;
        }

      for (j = 0; j < v->edge_count; j++)
        {
          const os_master_region_edge *edge = &v->edges[j];
          if (edge->master_id == master && edge->view_id == view->id &&
              edge->known == 1 && (edge->access & access) == access)
            {
              *bus_address = view->address_base +
                             offset - view->backing_offset;
              return true;
            }
        }
    }

  return false;
}

static bool ready_backing(const os_platform_report_view *v,
                          os_backing_id backing)
{
  uint32_t i;
  for (i = 0; i < v->region_count; i++)
    {
      if (v->regions[i].id == backing)
        {
          return v->regions[i].readiness == OS_MEMORY_READY;
        }
    }

  return false;
}

static bool path_accepts(const os_transport_path_desc *path,
                         uint64_t address, uint32_t length)
{
  if (path->address_alignment == 0 || path->length_granule == 0 ||
      length == 0 || length > path->maximum_bytes ||
      address % path->address_alignment != 0 ||
      length % path->length_granule != 0)
    {
      return false;
    }

  if (path->boundary_bytes != 0 &&
      address / path->boundary_bytes !=
      (address + length - 1) / path->boundary_bytes)
    {
      return false;
    }

  return true;
}

static bool rx_line_owned(const os_platform_report_view *v,
                          os_master_id cpu, os_memory_view_id view_id,
                          const os_cpu_buffer_range *range)
{
  uintptr_t data = (uintptr_t)range->data;
  uintptr_t base = (uintptr_t)range->allocation_base;
  const os_master_address_view *request_view = NULL;
  uint64_t backing_start;
  uint64_t backing_end;
  uint32_t i;
  if (range->exclusive_extent != 1 || base > data ||
      range->length > range->allocation_length ||
      data - base > range->allocation_length - range->length)
    {
      return false;
    }

  for (i = 0; i < v->view_count; i++)
    {
      if (v->views[i].id == view_id && v->views[i].master_id == cpu)
        {
          request_view = &v->views[i];
          break;
        }
    }

  if (request_view == NULL || base < request_view->address_base ||
      base - request_view->address_base > request_view->length ||
      range->allocation_length >
          request_view->length - (base - request_view->address_base))
    {
      return false;
    }

  backing_start = request_view->backing_offset +
                  base - request_view->address_base;
  backing_end = backing_start + range->allocation_length;

  for (i = 0; i < v->cpu_state_count; i++)
    {
      const os_cpu_memory_snapshot *s = &v->cpu_state[i];
      const os_master_address_view *alias = NULL;
      uint32_t j;
      uint64_t request_offset = request_view->backing_offset +
                                data - request_view->address_base;
      if (s->cpu_id != cpu || s->cache_mode == OS_CACHE_NONE)
        {
          continue;
        }

      for (j = 0; j < v->view_count; j++)
        {
          if (v->views[j].id == s->view_id &&
              v->views[j].backing_id == request_view->backing_id &&
              request_offset >= v->views[j].backing_offset &&
              request_offset - v->views[j].backing_offset <=
                  v->views[j].length &&
              range->length <= v->views[j].length -
                  (request_offset - v->views[j].backing_offset))
            {
              alias = &v->views[j];
              break;
            }
        }

      if (alias != NULL)
        {
          uint64_t alias_address;
          uint64_t first;
          uint64_t end;
          uint64_t first_backing;
          uint64_t end_backing;
          uint32_t line = s->cache_line_bytes;
          alias_address = alias->address_base + request_offset -
                          alias->backing_offset;
          if (line == 0 || os_typed_memory_hook_find(s->hook_id) == NULL ||
              alias_address > UINT64_MAX - range->length ||
              alias_address + range->length > UINT64_MAX - (line - 1))
            {
              return false;
            }

          first = alias_address - alias_address % line;
          end = (alias_address + range->length + line - 1) &
                ~(uint64_t)(line - 1);
          if (first < alias->address_base ||
              end - alias->address_base > alias->length)
            {
              return false;
            }

          first_backing = alias->backing_offset +
                          first - alias->address_base;
          end_backing = alias->backing_offset +
                        end - alias->address_base;
          if (first_backing < backing_start || end_backing > backing_end)
            {
              return false;
            }
        }
    }

  return true;
}

static os_result cache_phase(const os_platform_report_view *v,
                             const struct os_dma_mapping *mapping,
                             uint32_t phase, uint32_t start,
                             uint32_t *next)
{
  uint32_t i;
  bool seen = false;
  for (i = start; i < v->cpu_state_count; i++)
    {
      const os_cpu_memory_snapshot *s = &v->cpu_state[i];
      const os_master_address_view *view = NULL;
      const os_memory_hook_ops *hook;
      uint64_t address;
      uint64_t length;
      uint32_t j;
      os_result result;
      if (s->cpu_id != mapping->cpu_id)
        {
          continue;
        }

      for (j = 0; j < v->view_count; j++)
        {
          if (v->views[j].id == s->view_id &&
              v->views[j].backing_id == mapping->backing &&
              v->views[j].master_id == s->cpu_id &&
              mapping->backing_offset >= v->views[j].backing_offset &&
              mapping->backing_offset - v->views[j].backing_offset >=
                  s->view_offset &&
              mapping->backing_offset - v->views[j].backing_offset -
                  s->view_offset <= s->length &&
              mapping->info.length <= s->length -
                  (mapping->backing_offset -
                   v->views[j].backing_offset - s->view_offset))
            {
              view = &v->views[j];
              break;
            }
        }

      if (view == NULL)
        {
          continue;
        }

      seen = true;
      hook = os_typed_memory_hook_find(s->hook_id);
      if (hook == NULL)
        {
          if (s->cache_mode != OS_CACHE_NONE)
            {
              return DETAIL(OS_UNSUPPORTED, 10);
            }

          UP_MB();
          *next = i + 1;
          continue;
        }

      address = view->address_base + mapping->backing_offset -
                view->backing_offset;
      length = mapping->info.length;
      if (s->cache_mode != OS_CACHE_NONE)
        {
          uint32_t line = s->cache_line_bytes;
          if (line == 0 || address > UINT64_MAX - length ||
              address + length > UINT64_MAX - (line - 1))
            {
              return DETAIL(OS_UNSUPPORTED, 4);
            }

          uint64_t first = address - address % line;
          uint64_t last = (address + length + line - 1) &
                          ~(uint64_t)(line - 1);
          address = first;
          length = last - first;
          if (phase == 1 && s->cache_mode == OS_CACHE_WRITE_BACK)
            {
              if (hook->clean == NULL ||
                  (mapping->direction == 2 && hook->invalidate == NULL))
                {
                  return DETAIL(OS_UNSUPPORTED, 10);
                }

              result = hook->clean(s->cpu_id, address, length);
              if (result.code == OS_OK && mapping->direction == 2)
                {
                  result = hook->invalidate(s->cpu_id, address, length);
                }
            }
          else if (mapping->direction == 2)
            {
              if (hook->invalidate == NULL)
                {
                  return DETAIL(OS_UNSUPPORTED, 10);
                }

              result = hook->invalidate(s->cpu_id, address, length);
            }
          else
            {
              result = RESULT(OS_OK);
            }

          if (result.code != OS_OK)
            {
              return result;
            }
        }

      result = hook->barrier(s->cpu_id, phase);
      if (result.code != OS_OK)
        {
          return result;
        }

      *next = i + 1;
    }

  return seen ? RESULT(OS_OK) : DETAIL(OS_UNSUPPORTED, 10);
}

/* Each successful return removes exactly one owned reference.  A failed
 * return keeps the pointer and the mapping slot for the caller or cleanup
 * worker to retry; the physical pool owner remains occupied. */
static os_result mapping_rollback(struct os_dma_mapping *mapping)
{
  os_result result;
  if (mapping->owned_buffer != NULL)
    {
      if (mapping->owned_held)
        {
          result = os_typed_dma_buffer_drop(mapping->owned_buffer);
          if (result.code != OS_OK)
            {
              return result;
            }

          mapping->owned_held = false;
        }

      mapping->owned_buffer = NULL;
    }

  if (mapping->bounce != NULL)
    {
      if (mapping->bounce_held)
        {
          result = os_typed_dma_buffer_drop(mapping->bounce);
          if (result.code != OS_OK)
            {
              return result;
            }

          mapping->bounce_held = false;
        }

      result = os_dma_buffer_release(mapping->bounce);
      if (result.code != OS_OK)
        {
          return result;
        }

      mapping->bounce = NULL;
    }

  if (mapping->report != NULL)
    {
      result = os_platform_report_release(mapping->report);
      if (result.code != OS_OK)
        {
          return result;
        }

      mapping->report = NULL;
    }

  if (mapping->blocker != NULL)
    {
      result = os_typed_registry_gate_leave(mapping->blocker);
      if (result.code != OS_OK)
        {
          return result;
        }

      mapping->blocker = NULL;
    }

  return RESULT(OS_OK);
}

static uint64_t cleanup_retry_due(void)
{
  uint64_t now = os_typed_now_ns();
  return now > UINT64_MAX - DMA_CLEANUP_RETRY_NS ? UINT64_MAX :
         now + DMA_CLEANUP_RETRY_NS;
}

static os_result prepare_failed(struct os_dma_mapping *mapping,
                                os_result cause)
{
  os_result cleanup;
  irqstate_t flags;
  uint64_t retry_due;

  mapping->prepare_cause = cause;
  cleanup = mapping_rollback(mapping);
  /* A rejected Prepare never exposes a token or keeps an application range
   * for later access.  Fault cleanup uses only the owned release handles. */
  memset(&mapping->original, 0, sizeof(mapping->original));
  retry_due = cleanup.code == OS_OK ? 0 : cleanup_retry_due();
  flags = spin_lock_irqsave(&g_mapping_lock);
  if (cleanup.code == OS_OK)
    {
      mapping->state = MAPPING_FREE;
    }
  else
    {
      mapping->cleanup_error = cleanup;
      mapping->cleanup_due_ns = retry_due;
      mapping->state = MAPPING_FAULT_PREPARE;
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  if (cleanup.code != OS_OK)
    {
      os_typed_engine_notify();
      return cleanup;
    }

  return cause;
}

bool os_typed_dma_cleanup_pending(os_deadline *next_due)
{
  irqstate_t flags;
  uint32_t i;
  uint64_t earliest = UINT64_MAX;
  bool pending = false;

  flags = spin_lock_irqsave(&g_mapping_lock);
  for (i = 0; i < OS_CFG_MEMORY_MAPPINGS; i++)
    {
      if (g_mappings[i].state == MAPPING_FAULT_PREPARE)
        {
          pending = true;
          if (g_mappings[i].cleanup_due_ns < earliest)
            {
              earliest = g_mappings[i].cleanup_due_ns;
            }
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  if (next_due != NULL)
    {
      next_due->monotonic_ns = pending ? earliest : UINT64_MAX;
    }

  return pending;
}

os_result os_typed_dma_cleanup_step(os_deadline *next_due, bool *done)
{
  struct os_dma_mapping *mapping = NULL;
  irqstate_t flags;
  os_result result;
  uint64_t now;
  uint64_t retry_due;
  uint32_t i;

  if (next_due == NULL || done == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  *done = false;
  now = os_typed_now_ns();
  flags = spin_lock_irqsave(&g_mapping_lock);
  for (i = 0; i < OS_CFG_MEMORY_MAPPINGS; i++)
    {
      if (g_mappings[i].state == MAPPING_FAULT_PREPARE &&
          g_mappings[i].cleanup_due_ns <= now)
        {
          mapping = &g_mappings[i];
          mapping->state = MAPPING_PREPARING;
          break;
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  if (mapping == NULL)
    {
      *done = !os_typed_dma_cleanup_pending(next_due);
      return RESULT(OS_OK);
    }

  result = mapping_rollback(mapping);
  retry_due = result.code == OS_OK ? 0 : cleanup_retry_due();
  flags = spin_lock_irqsave(&g_mapping_lock);
  if (result.code == OS_OK)
    {
      mapping->state = MAPPING_FREE;
      mapping->cleanup_due_ns = 0;
    }
  else
    {
      mapping->cleanup_error = result;
      mapping->cleanup_due_ns = retry_due;
      mapping->state = MAPPING_FAULT_PREPARE;
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  *done = !os_typed_dma_cleanup_pending(next_due);
  return result;
}

static os_result dma_prepare_impl(const os_dma_prepare_options *options,
                                  os_dma_mapping **out)
{
  os_platform_report *report;
  os_platform_report_view v;
  const os_transport_path_desc *path;
  const os_master_address_view *cpu_view;
  struct os_dma_mapping *mapping = NULL;
  os_cpu_buffer_range bounce_range;
  os_backing_id backing;
  uint64_t offset;
  uint64_t bus_address = 0;
  uint64_t epoch;
  uint32_t i;
  os_master_id executing_cpu;
  irqstate_t flags;
  os_result result;
  bool direct;

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  *out = NULL;
  if (options == NULL || options->device_id == 0 ||
      options->cpu_id == 0 || options->range.data == NULL ||
      options->range.length == 0 ||
      (options->direction != 1 && options->direction != 2) ||
      options->allow_bounce > 1 ||
      (uintptr_t)options->range.data >
          UINTPTR_MAX - options->range.length)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_typed_current_cpu_master_id(&executing_cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (executing_cpu != options->cpu_id)
    {
      return DETAIL(OS_UNSUPPORTED, 10);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  for (i = 0; i < OS_CFG_MEMORY_MAPPINGS; i++)
    {
      if (g_mappings[i].state == MAPPING_FREE)
        {
          mapping = &g_mappings[i];
          memset(mapping, 0, sizeof(*mapping));
          mapping->state = MAPPING_PREPARING;
          mapping->device = options->device_id;
          break;
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  if (mapping == NULL)
    {
      return RESULT(OS_NO_MEMORY);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_mapping_lock);
      mapping->state = MAPPING_FREE;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return result;
    }

  mapping->report = report;
  INIT_ABI(v);
  result = os_platform_report_get_view(report, &v, &epoch);
  if (result.code != OS_OK)
    {
      return prepare_failed(mapping, result);
    }

  path = find_path(&v, options->path_id);
  if (path == NULL || path->device_id != options->device_id ||
      (path->direction_mask & options->direction) == 0 ||
      options->range.length > path->maximum_bytes ||
      path->length_granule == 0 ||
      options->range.length % path->length_granule != 0)
    {
      return prepare_failed(mapping, DETAIL(OS_UNSUPPORTED, 6));
    }

  /* shortcut: cross-core D-cache rendezvous is not wired; enable multicore
   * DMA only when the architecture hook can maintain every CPU domain. */
  {
    uint32_t cpu_count = 0;
    for (i = 0; i < v.master_count; i++)
      {
        if (v.masters[i].kind == OS_MASTER_CPU)
          {
            cpu_count++;
          }
      }

    if (cpu_count != 1)
      {
        return prepare_failed(mapping, DETAIL(OS_UNSUPPORTED, 10));
      }
  }

  cpu_view = find_cpu_range(&v, options->cpu_id,
                            (uintptr_t)options->range.data,
                            options->range.length,
                            options->direction == 1 ? OS_MEM_READ :
                                                      OS_MEM_WRITE,
                            &backing, &offset);
  if (cpu_view == NULL &&
      !cpu_copy_allowed(&v, options->cpu_id,
                        (uintptr_t)options->range.data,
                        options->range.length,
                        options->direction == 1 ? OS_MEM_READ :
                                                  OS_MEM_WRITE))
    {
      return prepare_failed(mapping, DETAIL(OS_PERMISSION_DENIED, 1));
    }

  if (cpu_view != NULL && !ready_backing(&v, backing))
    {
      return prepare_failed(mapping, DETAIL(OS_UNAVAILABLE, 3));
    }

  mapping->cpu_id = options->cpu_id;
  mapping->direction = options->direction;
  mapping->original = options->range;
  mapping->info.report_epoch = epoch;
  mapping->info.length = options->range.length;
  mapping->info.master_id = path->master_id;
  mapping->info.path_id = path->id;

  result = os_typed_registry_gate_enter(options->device_id, epoch,
                                         OS_TYPED_GATE_PREPARED,
                                         &mapping->blocker);
  if (result.code != OS_OK)
    {
      return prepare_failed(mapping, result);
    }

  mapping->owned_buffer = os_typed_dma_buffer_find(&options->range);
  if (mapping->owned_buffer != NULL)
    {
      if (!os_typed_dma_buffer_is_report(mapping->owned_buffer, report))
        {
          mapping->owned_buffer = NULL;
          return prepare_failed(mapping, DETAIL(OS_BUSY, 9));
        }
    }

  direct = cpu_view != NULL &&
           map_master(&v, path->master_id, backing, offset,
                      options->range.length,
                      options->direction == 1 ? OS_MEM_READ : OS_MEM_WRITE,
                      &bus_address) &&
           path_accepts(path, bus_address, options->range.length) &&
           (options->direction == 1 ||
            rx_line_owned(&v, options->cpu_id, cpu_view->id,
                          &options->range));
  if (direct)
    {
      mapping->route = 1;
      mapping->backing = backing;
      mapping->backing_offset = offset;
      mapping->info.bus_address = bus_address;
    }
  else
    {
      if (options->allow_bounce == 0)
        {
          return prepare_failed(mapping, DETAIL(OS_UNSUPPORTED, 4));
        }

      result = os_typed_dma_buffer_take(report, options->path_id,
                                         options->direction,
                                         options->range.length,
                                         options->cpu_id,
                                         &mapping->bounce);
      if (result.code != OS_OK)
        {
          return prepare_failed(mapping, result);
        }

      result = os_typed_dma_buffer_hold(mapping->bounce);
      if (result.code != OS_OK)
        {
          return prepare_failed(mapping, result);
        }

      mapping->bounce_held = true;

      result = os_dma_buffer_get_range(mapping->bounce, &bounce_range);
      if (result.code != OS_OK)
        {
          return prepare_failed(mapping, result);
        }

      if (find_cpu_range(&v, options->cpu_id,
                         (uintptr_t)bounce_range.data,
                         bounce_range.length, OS_MEM_READ | OS_MEM_WRITE,
                         &mapping->backing,
                         &mapping->backing_offset) == NULL ||
          !map_master(&v, path->master_id, mapping->backing,
                      mapping->backing_offset, bounce_range.length,
                      options->direction == 1 ? OS_MEM_READ : OS_MEM_WRITE,
                      &bus_address))
        {
          return prepare_failed(mapping, DETAIL(OS_UNSUPPORTED, 2));
        }

      mapping->route = 2;
      mapping->info.bus_address = bus_address;
      if (options->direction == 1)
        {
          memcpy(bounce_range.data, options->range.data,
                 options->range.length);
        }
    }

  result = cache_phase(&v, mapping, 1, 0, &i);
  if (result.code != OS_OK)
    {
      return prepare_failed(mapping, result);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  struct diag_slot *diag = diagnostics_for(mapping->device);
  if (diag == NULL)
    {
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return prepare_failed(mapping, RESULT(OS_NO_MEMORY));
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  if (mapping->owned_buffer != NULL)
    {
      result = os_typed_dma_buffer_hold(mapping->owned_buffer);
      if (result.code != OS_OK)
        {
          return prepare_failed(mapping, result);
        }

      mapping->owned_held = true;
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  mapping->state = MAPPING_PREPARED;
  if (diag != NULL)
    {
      diag->data.epoch = epoch;
      if (diag->data.mapping_active != UINT32_MAX)
        {
          diag->data.mapping_active++;
        }
      if (diag->data.mapping_active > diag->data.mapping_high_water)
        {
          diag->data.mapping_high_water = diag->data.mapping_active;
        }

      if (mapping->route == 1)
        {
          add64(&diag->data.direct_count, 1);
        }
      else
        {
          add64(&diag->data.bounce_count, 1);
          if (diag->data.pool_used != UINT32_MAX)
            {
              diag->data.pool_used++;
            }

          if (mapping->direction == 1)
            {
              add64(&diag->data.copy_bytes, mapping->info.length);
            }

          if (diag->data.pool_used > diag->data.pool_high_water)
            {
              diag->data.pool_high_water = diag->data.pool_used;
            }
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  *out = mapping;
  return RESULT(OS_OK);
}

os_result os_dma_prepare(const os_dma_prepare_options *options,
                          os_dma_mapping **out)
{
  os_result result = dma_prepare_impl(options, out);
  irqstate_t flags;
  struct diag_slot *diag;
  if (result.code == OS_OK || options == NULL || options->device_id == 0)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  diag = diagnostics_for(options->device_id);
  if (diag != NULL)
    {
      diag->data.last_path = options->path_id;
      diag->data.last_reason = result.detail != 0 ? result.detail :
          (result.code == OS_NO_MEMORY ? 7 :
           result.code == OS_PERMISSION_DENIED ? 1 : 6);
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return result;
}

os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                   os_dma_mapping_info *out)
{
  if (mapping == NULL || out == NULL ||
      mapping->state == MAPPING_FREE ||
      mapping->state == MAPPING_PREPARING ||
      mapping->state == MAPPING_FAULT_PREPARE ||
      mapping->state == MAPPING_RELEASE_RETRY)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = mapping->info;
  return RESULT(OS_OK);
}

os_result os_dma_mapping_mark_submitted(os_dma_mapping *mapping)
{
  irqstate_t flags;
  os_result result;
  os_platform_report *current;
  os_platform_report_view v;
  os_epoch epoch;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (mapping == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  if (mapping->state != MAPPING_PREPARED)
    {
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return RESULT(OS_BUSY);
    }

  mapping->state = MAPPING_PREPARING;
  spin_unlock_irqrestore(&g_mapping_lock, flags);
  result = os_platform_report_acquire(&current);
  if (result.code == OS_OK)
    {
      INIT_ABI(v);
      result = os_platform_report_get_view(current, &v, &epoch);
      if (os_platform_report_release(current).code != OS_OK)
        {
          /* A valid acquired report pin has a no-fail return path; Core
           * retains any retired-frame cleanup fault in its own engine. */
          PANIC();
        }
      if (result.code == OS_OK && epoch != mapping->info.report_epoch)
        {
          result = DETAIL(OS_BUSY, 9);
        }
    }

  if (result.code == OS_OK)
    {
      result = os_typed_registry_gate_upgrade(mapping->blocker,
                                               OS_TYPED_GATE_SUBMITTED);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  mapping->state = result.code == OS_OK ? MAPPING_SUBMITTED :
                                           MAPPING_PREPARED;
  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return result.code == OS_OK ? result : buffer_retained(result);
}

os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                   const os_dma_completion_info *completion)
{
  os_platform_report_view v;
  os_epoch epoch;
  os_result result;
  irqstate_t flags;
  os_cpu_buffer_range bounce_range;
  uint32_t next;

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (mapping == NULL || completion == NULL ||
      completion->valid_bytes > mapping->info.length)
    {
      return mapping == NULL ? RESULT(OS_INVALID_ARGUMENT) :
             buffer_retained(RESULT(OS_INVALID_ARGUMENT));
    }

  if (completion->hardware_quiesced > 1)
    {
      return buffer_retained(RESULT(OS_INVALID_ARGUMENT));
    }

  if (completion->hardware_quiesced == 0)
    {
      return buffer_retained(RESULT(OS_BUSY));
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  if (mapping->state != MAPPING_SUBMITTED)
    {
      bool retained = mapping->state == MAPPING_COMPLETING ||
                      mapping->state == MAPPING_PREPARED;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return retained ? buffer_retained(RESULT(OS_BUSY)) :
                        RESULT(OS_BUSY);
    }

  mapping->state = MAPPING_COMPLETING;
  if (!mapping->completion_saved)
    {
      mapping->completion = *completion;
      mapping->completion_saved = true;
    }
  else if (mapping->completion.valid_bytes != completion->valid_bytes ||
           mapping->completion.status.code != completion->status.code)
    {
      mapping->state = MAPPING_SUBMITTED;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return buffer_retained(RESULT(OS_CONFIG_CONFLICT));
    }

  next = mapping->complete_cache_next;
  spin_unlock_irqrestore(&g_mapping_lock, flags);

  INIT_ABI(v);
  result = os_platform_report_get_view(mapping->report, &v, &epoch);
  if (result.code == OS_OK)
    {
      result = cache_phase(&v, mapping, 2, next, &next);
    }

  if (result.code == OS_OK && mapping->direction == 2 &&
      mapping->bounce != NULL && !mapping->copy_done)
    {
      result = os_dma_buffer_get_range(mapping->bounce, &bounce_range);
      if (result.code == OS_OK)
        {
          memcpy(mapping->original.data, bounce_range.data,
                 completion->valid_bytes);
          mapping->copy_done = true;
        }
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  mapping->complete_cache_next = next;
  if (result.code != OS_OK)
    {
      mapping->state = MAPPING_SUBMITTED;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return buffer_retained(result);
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  result = os_typed_registry_gate_leave(mapping->blocker);
  flags = spin_lock_irqsave(&g_mapping_lock);
  if (result.code != OS_OK)
    {
      mapping->state = MAPPING_SUBMITTED;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return buffer_retained(result);
    }

  mapping->blocker = NULL;
  mapping->state = MAPPING_COMPLETED;
  if (mapping->bounce != NULL && mapping->direction == 2)
    {
      struct diag_slot *diag = diagnostics_for(mapping->device);
      if (diag != NULL)
        {
          add64(&diag->data.copy_bytes, completion->valid_bytes);
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return RESULT(OS_OK);
}

os_result os_dma_mapping_release(os_dma_mapping *mapping)
{
  irqstate_t flags;
  os_result result;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (mapping == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  if (mapping->state != MAPPING_PREPARED &&
      mapping->state != MAPPING_COMPLETED &&
      mapping->state != MAPPING_RELEASE_RETRY)
    {
      bool retained = mapping->state == MAPPING_SUBMITTED ||
                      mapping->state == MAPPING_COMPLETING;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return retained ?
             buffer_retained(RESULT(OS_BUSY)) : RESULT(OS_BUSY);
    }

  mapping->state = MAPPING_PREPARING;
  spin_unlock_irqrestore(&g_mapping_lock, flags);
  result = mapping_rollback(mapping);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_mapping_lock);
      mapping->state = MAPPING_RELEASE_RETRY;
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return buffer_retained(result);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  struct diag_slot *diag = diagnostics_for(mapping->device);
  if (diag != NULL && diag->data.mapping_active != 0)
    {
      diag->data.mapping_active--;
      if (mapping->route == 2 && diag->data.pool_used != 0)
        {
          diag->data.pool_used--;
        }
    }

  mapping->state = MAPPING_FREE;
  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_dma_preflight_switch(os_backing_id backing_id,
                                         os_transport_path_id path_id)
{
  irqstate_t flags;
  uint32_t i;
  if (backing_id == 0 && path_id == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (backing_id != 0 && os_typed_dma_pool_backing_busy(backing_id))
    {
      return RESULT(OS_BUSY);
    }

  if (path_id != 0 && os_typed_dma_pool_path_busy(path_id))
    {
      return RESULT(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  for (i = 0; i < OS_CFG_MEMORY_MAPPINGS; i++)
    {
      if (g_mappings[i].state != MAPPING_FREE &&
          ((backing_id != 0 && g_mappings[i].backing == backing_id) ||
           (path_id != 0 && g_mappings[i].info.path_id == path_id)))
        {
          spin_unlock_irqrestore(&g_mapping_lock, flags);
          return RESULT(OS_BUSY);
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_dma_preflight_devices(const os_device_id *ids,
                                         uint32_t count)
{
  irqstate_t flags;
  uint32_t i;
  uint32_t j;
  if (ids == NULL || count == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (os_typed_dma_pool_device_busy(ids, count))
    {
      return RESULT(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  for (i = 0; i < OS_CFG_MEMORY_MAPPINGS; i++)
    {
      if (g_mappings[i].state == MAPPING_FREE)
        {
          continue;
        }

      for (j = 0; j < count; j++)
        {
          if (g_mappings[i].device == ids[j])
            {
              spin_unlock_irqrestore(&g_mapping_lock, flags);
              return RESULT(OS_BUSY);
            }
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return RESULT(OS_OK);
}

os_result os_dma_get_diagnostics(os_device_id device,
                                  os_dma_diagnostics *out)
{
  os_platform_report *report;
  os_platform_report_view view;
  os_epoch epoch;
  uint64_t generation;
  os_result result;
  irqstate_t flags;
  if (device == 0 || out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  INIT_ABI(view);
  result = os_platform_report_get_view(report, &view, &epoch);
  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_registry_current_generation(device, epoch,
                                                 &generation);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  struct diag_slot *diag = diagnostics_for(device);
  if (diag == NULL)
    {
      spin_unlock_irqrestore(&g_mapping_lock, flags);
      return RESULT(OS_NO_MEMORY);
    }

  *out = diag->data;
  out->epoch = epoch;
  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_dma_diagnostics_retire(os_device_id device)
{
  irqstate_t flags;
  uint32_t i;
  if (device == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (os_typed_dma_pool_device_busy(&device, 1))
    {
      return RESULT(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_mapping_lock);
  for (i = 0; i < OS_CFG_MEMORY_MAPPINGS; i++)
    {
      if (g_mappings[i].device == device &&
          g_mappings[i].state != MAPPING_FREE)
        {
          spin_unlock_irqrestore(&g_mapping_lock, flags);
          return RESULT(OS_BUSY);
        }
    }

  for (i = 0; i < OS_CFG_CORE_STATIC_DEVICES +
                  OS_CFG_CORE_DYNAMIC_DEVICES; i++)
    {
      if (g_diagnostics[i].device == device)
        {
          memset(&g_diagnostics[i], 0, sizeof(g_diagnostics[i]));
          break;
        }
    }

  spin_unlock_irqrestore(&g_mapping_lock, flags);
  return RESULT(OS_OK);
}
