/* Immutable, bounded snapshots of actual memory and bus-master facts. */
#include "memory_internal.h"
#include "report_layout.h"

#include <generated/typed/product_profile.h>
#include <nuttx/typed/platform.h>
#include <nuttx/spinlock.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/publication_internal.h"

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#define DETAIL(c, d) ((os_result){(c), OS_DOMAIN_MEMORY, 0, (d)})
#define NONZERO(n) ((n) == 0 ? 1 : (n))
#define INIT_ABI(x) do { (x).abi.abi_size = sizeof(x); \
                         (x).abi.abi_major = 1; \
                         (x).abi.abi_minor = 0; } while (0)
#define REPORT_FREE 0
#define REPORT_RESERVED 1
#define REPORT_CANDIDATE 2
#define REPORT_PUBLISHED 3

static struct os_platform_report g_reports[OS_CFG_MEMORY_RETAINED_REPORTS];
static os_memory_region_desc
  g_report_regions[OS_CFG_MEMORY_RETAINED_REPORTS]
                  [NONZERO(OS_CFG_MEMORY_REGIONS)];
static os_bus_master_desc
  g_report_masters[OS_CFG_MEMORY_RETAINED_REPORTS]
                  [NONZERO(OS_CFG_MEMORY_MASTERS)];
static os_master_address_view
  g_report_views[OS_CFG_MEMORY_RETAINED_REPORTS]
                [NONZERO(OS_CFG_MEMORY_VIEWS)];
static os_master_region_edge
  g_report_edges[OS_CFG_MEMORY_RETAINED_REPORTS]
                [NONZERO(OS_CFG_MEMORY_EDGES)];
static os_cpu_memory_snapshot
  g_report_cpu_state[OS_CFG_MEMORY_RETAINED_REPORTS]
                    [NONZERO(OS_CFG_MEMORY_CPU_SNAPSHOTS)];
static os_memory_reservation
  g_report_reservations[OS_CFG_MEMORY_RETAINED_REPORTS]
                       [NONZERO(OS_CFG_MEMORY_RESERVATIONS)];
static os_transport_path_desc
  g_report_paths[OS_CFG_MEMORY_RETAINED_REPORTS]
                [NONZERO(OS_CFG_MEMORY_PATHS)];
static spinlock_t g_report_lock = SP_UNLOCKED;
static mutex_t g_collect_lock = NXMUTEX_INITIALIZER;
static os_platform_report_view g_collect_view;
static os_report_error g_collect_error;

static void report_bind_rows(uint32_t slot)
{
  struct os_platform_report *report = &g_reports[slot];
  report->regions = g_report_regions[slot];
  report->masters = g_report_masters[slot];
  report->views = g_report_views[slot];
  report->edges = g_report_edges[slot];
  report->cpu_state = g_report_cpu_state[slot];
  report->reservations = g_report_reservations[slot];
  report->paths = g_report_paths[slot];
}

static bool range_fits(uint64_t offset, uint64_t length, uint64_t total)
{
  return length != 0 && offset <= total && length <= total - offset;
}

static void report_error(os_report_error *out, uint32_t table,
                         uint32_t index, uint32_t field, uint32_t reason,
                         uint32_t source)
{
  if (out != NULL)
    {
      out->table_kind = table;
      out->record_index = index;
      out->field_id = field;
      out->reason = reason;
      out->source_node_id = source;
    }
}

static bool find_region(const os_platform_report_view *v, os_backing_id id,
                        const os_memory_region_desc **out)
{
  uint32_t i;
  for (i = 0; i < v->region_count; i++)
    {
      if (v->regions[i].id == id)
        {
          *out = &v->regions[i];
          return true;
        }
    }

  return false;
}

static bool find_master(const os_platform_report_view *v, os_master_id id)
{
  uint32_t i;
  for (i = 0; i < v->master_count; i++)
    {
      if (v->masters[i].id == id)
        {
          return true;
        }
    }

  return false;
}

static bool find_cpu(const os_platform_report_view *v, os_master_id id)
{
  uint32_t i;
  for (i = 0; i < v->master_count; i++)
    {
      if (v->masters[i].id == id && v->masters[i].kind == OS_MASTER_CPU)
        {
          return true;
        }
    }

  return false;
}

static bool find_dma_master(const os_platform_report_view *v,
                            os_master_id id)
{
  uint32_t i;
  for (i = 0; i < v->master_count; i++)
    {
      if (v->masters[i].id == id &&
          v->masters[i].kind != OS_MASTER_CPU)
        {
          return true;
        }
    }

  return false;
}

static bool find_view(const os_platform_report_view *v, os_memory_view_id id)
{
  uint32_t i;
  for (i = 0; i < v->view_count; i++)
    {
      if (v->views[i].id == id)
        {
          return true;
        }
    }

  return false;
}

static bool valid_report(const os_platform_report_view *v,
                         os_report_error *error)
{
  uint32_t i;
  uint32_t j;
  const os_memory_region_desc *region;

  if (v->abi.abi_size < sizeof(*v) || v->abi.abi_major != 1 ||
      v->schema_major != 1)
    {
      report_error(error, 0, 0, 0, 11, 0);
      return false;
    }

  if (v->region_count > OS_CFG_MEMORY_REGIONS ||
      v->master_count > OS_CFG_MEMORY_MASTERS ||
      v->view_count > OS_CFG_MEMORY_VIEWS ||
      v->edge_count > OS_CFG_MEMORY_EDGES ||
      v->cpu_state_count > OS_CFG_MEMORY_CPU_SNAPSHOTS ||
      v->reservation_count > OS_CFG_MEMORY_RESERVATIONS ||
      v->path_count > OS_CFG_MEMORY_PATHS ||
      (v->region_count != 0 && v->regions == NULL) ||
      (v->master_count != 0 && v->masters == NULL) ||
      (v->view_count != 0 && v->views == NULL) ||
      (v->edge_count != 0 && v->edges == NULL) ||
      (v->cpu_state_count != 0 && v->cpu_state == NULL) ||
      (v->reservation_count != 0 && v->reservations == NULL) ||
      (v->path_count != 0 && v->paths == NULL))
    {
      report_error(error, 0, 0, 0, 12, 0);
      return false;
    }

  if (v->region_count == 0 || v->master_count == 0)
    {
      report_error(error, 0, 0, 0, 11, 0);
      return false;
    }

  for (i = 0; i < v->region_count; i++)
    {
      const os_memory_region_desc *a = &v->regions[i];
      if (a->id == 0 || a->length == 0 ||
          a->physical_base > UINT64_MAX - a->length ||
          a->readiness < OS_MEMORY_NOT_READY ||
          a->readiness > OS_MEMORY_LOST ||
          a->allocator_eligible > 1 ||
          (a->allocator_eligible != 0 &&
           (a->readiness != OS_MEMORY_READY || a->kind != OS_MEMORY_RAM)))
        {
          report_error(error, 1, i, 1, 11, a->source_node_id);
          return false;
        }

      for (j = 0; j < i; j++)
        {
          const os_memory_region_desc *b = &v->regions[j];
          if (a->id == b->id)
            {
              report_error(error, 1, i, 1, 11, a->source_node_id);
              return false;
            }
        }
    }

  for (i = 0; i < v->master_count; i++)
    {
      if (v->masters[i].id == 0)
        {
          report_error(error, 2, i, 1, 11, v->masters[i].source_node_id);
          return false;
        }

      for (j = 0; j < i; j++)
        {
          if (v->masters[i].id == v->masters[j].id)
            {
              report_error(error, 2, i, 1, 11,
                           v->masters[i].source_node_id);
              return false;
            }
        }
    }

  for (i = 0; i < v->view_count; i++)
    {
      const os_master_address_view *a = &v->views[i];
      if (a->id == 0 || !find_region(v, a->backing_id, &region) ||
          !find_master(v, a->master_id) ||
          !range_fits(a->backing_offset, a->length, region->length) ||
          a->address_base > UINT64_MAX - a->length)
        {
          report_error(error, 3, i, 1, 11, 0);
          return false;
        }

      for (j = 0; j < i; j++)
        {
          const os_master_address_view *b = &v->views[j];
          uint64_t overlap;
          if (a->id == b->id)
            {
              report_error(error, 3, i, 1, 11, 0);
              return false;
            }

          if (a->master_id != b->master_id ||
              a->address_base >= b->address_base + b->length ||
              b->address_base >= a->address_base + a->length)
            {
              continue;
            }

          overlap = a->address_base > b->address_base ?
                    a->address_base : b->address_base;
          if (a->backing_id != b->backing_id ||
              a->backing_offset + (overlap - a->address_base) !=
              b->backing_offset + (overlap - b->address_base))
            {
              report_error(error, 3, i, 2, 11, 0);
              return false;
            }
        }
    }

  for (i = 0; i < v->edge_count; i++)
    {
      const os_master_region_edge *a = &v->edges[i];
      bool matching_view = false;
      for (j = 0; j < v->view_count; j++)
        {
          if (v->views[j].id == a->view_id &&
              v->views[j].master_id == a->master_id)
            {
              matching_view = true;
              break;
            }
        }

      if (!find_master(v, a->master_id) || !matching_view ||
          a->known > 1 || (a->access & ~(OS_MEM_READ | OS_MEM_WRITE |
                                               OS_MEM_EXECUTE)) != 0)
        {
          report_error(error, 4, i, 1, 11, 0);
          return false;
        }
    }

  for (i = 0; i < v->cpu_state_count; i++)
    {
      const os_cpu_memory_snapshot *a = &v->cpu_state[i];
      bool matching_view = false;
      const os_master_address_view *a_view = NULL;
      for (j = 0; j < v->view_count; j++)
        {
          if (v->views[j].id == a->view_id &&
              v->views[j].master_id == a->cpu_id &&
              range_fits(a->view_offset, a->length, v->views[j].length))
            {
              matching_view = true;
              a_view = &v->views[j];
              break;
            }
        }

      if (!find_cpu(v, a->cpu_id) || !find_view(v, a->view_id) ||
          !matching_view || a->cache_mode > OS_CACHE_WRITE_BACK ||
          a->shareable > 1 ||
          (a->access & ~(OS_MEM_READ | OS_MEM_WRITE |
                           OS_MEM_EXECUTE)) != 0 ||
          (a->cache_mode != OS_CACHE_NONE &&
           (a->cache_line_bytes == 0 ||
            (a->cache_line_bytes & (a->cache_line_bytes - 1)) != 0 ||
            a->hook_id == 0)) ||
          (a->hook_id != 0 &&
           os_typed_memory_hook_find(a->hook_id) == NULL))
        {
          report_error(error, 5, i, 1, 11, 0);
          return false;
        }

      for (j = 0; j < i; j++)
        {
          const os_cpu_memory_snapshot *b = &v->cpu_state[j];
          const os_master_address_view *b_view = NULL;
          uint32_t k;
          for (k = 0; k < v->view_count; k++)
            {
              if (v->views[k].id == b->view_id)
                {
                  b_view = &v->views[k];
                  break;
                }
            }

          if (b_view != NULL && a->cpu_id == b->cpu_id &&
              a_view->backing_id == b_view->backing_id &&
              a_view->backing_offset + a->view_offset <
                  b_view->backing_offset + b->view_offset + b->length &&
              b_view->backing_offset + b->view_offset <
                  a_view->backing_offset + a->view_offset + a->length &&
              (a->cache_mode != b->cache_mode ||
               a->cache_line_bytes != b->cache_line_bytes ||
               a->cache_domain_id != b->cache_domain_id ||
               a->hook_id != b->hook_id || a->access != b->access))
            {
              report_error(error, 5, i, 2, 11, 0);
              return false;
            }
        }
    }

  for (i = 0; i < v->reservation_count; i++)
    {
      const os_memory_reservation *a = &v->reservations[i];
      if (a->id == 0 || a->purpose < OS_RES_CODE ||
          a->purpose > OS_RES_FIRMWARE ||
          !find_region(v, a->backing_id, &region) ||
          !range_fits(a->offset, a->length, region->length))
        {
          report_error(error, 6, i, 1, 11, 0);
          return false;
        }

      for (j = 0; j < i; j++)
        {
          const os_memory_reservation *b = &v->reservations[j];
          if (a->id == b->id ||
              (a->backing_id == b->backing_id &&
               a->offset < b->offset + b->length &&
               b->offset < a->offset + a->length))
            {
              report_error(error, 6, i, 1, 11, 0);
              return false;
            }
        }
    }

  for (i = 0; i < v->path_count; i++)
    {
      const os_transport_path_desc *a = &v->paths[i];
      bool reachable = false;
      if (a->id == 0 || a->device_id == 0 ||
          !find_dma_master(v, a->master_id) ||
          a->address_alignment == 0 || a->length_granule == 0 ||
          a->maximum_bytes == 0 || a->direction_mask == 0 ||
          (a->direction_mask & ~UINT32_C(3)) != 0 ||
          a->width_mask == 0 ||
          (a->width_mask & ~UINT32_C(15)) != 0 ||
          a->supports_pio > 1 ||
          a->supports_irq > 1)
        {
          report_error(error, 7, i, 1, 11, 0);
          return false;
        }

      for (j = 0; j < v->edge_count; j++)
        {
          if (v->edges[j].master_id == a->master_id &&
              v->edges[j].known == 1 && v->edges[j].access != 0)
            {
              reachable = true;
              break;
            }
        }

      if (!reachable)
        {
          report_error(error, 7, i, 2, 11, 0);
          return false;
        }

      for (j = 0; j < i; j++)
        {
          if (a->id == v->paths[j].id)
            {
              report_error(error, 7, i, 1, 11, 0);
              return false;
            }
        }
    }

  for (i = 0; i < OS_CFG_MEMORY_POOL_BLOCKS; i++)
    {
      const os_typed_pool_block_config *block =
          &os_generated_pool_blocks[i];
      const os_typed_pool_class_config *pool;
      bool reserved = false;
      if (block->class_index >= OS_CFG_MEMORY_POOL_CLASS_COUNT)
        {
          report_error(error, 8, i, 1, 11, 0);
          return false;
        }

      pool = &os_generated_pool_classes[block->class_index];
      if (!find_region(v, block->backing_id, &region))
        {
          /* BootOnly may precede discovery of external pool backing. */
          continue;
        }

      if (block->backing_id != pool->placement_backing_id ||
          block->block_bytes != pool->block_bytes ||
          !range_fits(block->backing_offset, block->block_bytes,
                      region->length))
        {
          report_error(error, 8, i, 1, 11, 0);
          return false;
        }

      /* A reported but not-yet-Ready backing may carry the generated
       * prospective pool geometry in BootOnly.  Its OS reservation becomes
       * actual only after the memory transition installs that claim. */
      if (region->readiness == OS_MEMORY_READY)
        {
          for (j = 0; j < v->reservation_count; j++)
            {
              const os_memory_reservation *r = &v->reservations[j];
              if (r->purpose == OS_RES_DMA_POOL &&
                  r->backing_id == block->backing_id &&
                  block->backing_offset >= r->offset &&
                  block->backing_offset - r->offset <= r->length &&
                  block->block_bytes <=
                      r->length - (block->backing_offset - r->offset))
                {
                  reserved = true;
                  break;
                }
            }

          if (!reserved)
            {
              report_error(error, 8, i, 2, 11, 0);
              return false;
            }
        }

      for (j = 0; j < i; j++)
        {
          const os_typed_pool_block_config *prior =
              &os_generated_pool_blocks[j];
          if (prior->backing_id == block->backing_id &&
              block->backing_offset <
                  prior->backing_offset + prior->block_bytes &&
              prior->backing_offset <
                  block->backing_offset + block->block_bytes)
            {
              report_error(error, 8, i, 3, 11, 0);
              return false;
            }
        }
    }

  for (i = 0; i < OS_CFG_MEMORY_POOL_CLASS_COUNT; i++)
    {
      uint32_t count = 0;
      for (j = 0; j < OS_CFG_MEMORY_POOL_BLOCKS; j++)
        {
          if (os_generated_pool_blocks[j].class_index == i)
            {
              count++;
            }
        }

      if (count != os_generated_pool_classes[i].block_count)
        {
          report_error(error, 8, i, 4, 11, 0);
          return false;
        }
    }

  return true;
}

static void copy_report(struct os_platform_report *report,
                        const os_platform_report_view *view)
{
  report->view = *view;
  INIT_ABI(report->view);
#define COPY_TABLE(name, count) \
  do { \
    if (view->count != 0) memcpy(report->name, view->name, \
                                 view->count * sizeof(*view->name)); \
    report->view.name = report->name; \
  } while (0)
  COPY_TABLE(regions, region_count);
  COPY_TABLE(masters, master_count);
  COPY_TABLE(views, view_count);
  COPY_TABLE(edges, edge_count);
  COPY_TABLE(cpu_state, cpu_state_count);
  COPY_TABLE(reservations, reservation_count);
  COPY_TABLE(paths, path_count);
#undef COPY_TABLE
}

static os_result check_report_input(const os_platform_report_view *view,
                                    os_report_error *error)
{
  if (view == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (view->abi.abi_size < sizeof(*view) || view->abi.abi_major != 1 ||
      view->schema_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  os_typed_memory_hooks_freeze();
  return valid_report(view, error) ? RESULT(OS_OK) :
                                     RESULT(OS_CONFIG_CONFLICT);
}

os_result os_platform_report_normalize(const os_platform_report_view *view,
                                       os_platform_report **out,
                                       os_report_error *error)
{
  struct os_platform_report *r = NULL;
  irqstate_t flags;
  uint32_t i;
  os_result result;

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  *out = NULL;
  result = check_report_input(view, error);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_report_lock);
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS; i++)
    {
      if (g_reports[i].state == REPORT_FREE)
        {
          r = &g_reports[i];
          report_bind_rows(i);
          r->state = REPORT_RESERVED;
          r->references = 1;
          r->stage_owner_refs = 0;
          r->epoch = 0;
          r->owner_frame = NULL;
          break;
        }
    }

  spin_unlock_irqrestore(&g_report_lock, flags);
  if (r == NULL)
    {
      return RESULT(OS_NO_MEMORY);
    }

  copy_report(r, view);
  flags = spin_lock_irqsave(&g_report_lock);
  r->state = REPORT_CANDIDATE;
  spin_unlock_irqrestore(&g_report_lock, flags);
  *out = r;
  return RESULT(OS_OK);
}

os_result os_typed_platform_actual_candidate_collect(
    const os_platform_snapshot *candidate_snapshot,
    os_platform_report **out)
{
  os_platform_report *current;
  const os_platform_report_view *current_view;
  os_result rc;
  uint32_t stage;
  int locked;
  if (candidate_snapshot == NULL || out == NULL ||
      up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  do
    {
      locked = nxmutex_lock(&g_collect_lock);
    }
  while (locked == -EINTR);
  if (locked < 0)
    {
      return RESULT(OS_BUSY);
    }

  rc = os_platform_report_acquire(&current);
  if (rc.code != OS_OK)
    {
      nxmutex_unlock(&g_collect_lock);
      return rc;
    }

  rc = os_typed_report_view_borrow(current, &current_view);
  stage = rc.code == OS_OK ? current_view->boot_stage : 0;
  if (os_platform_report_release(current).code != OS_OK)
    {
      PANIC();
    }

  if (rc.code != OS_OK)
    {
      nxmutex_unlock(&g_collect_lock);
      return rc;
    }

  memset(&g_collect_view, 0, sizeof(g_collect_view));
  memset(&g_collect_error, 0, sizeof(g_collect_error));
  rc = bsp_collect_platform_report(stage, &g_collect_view);
  if (rc.code == OS_OK)
    {
      rc = os_platform_report_normalize(&g_collect_view, out,
                                         &g_collect_error);
    }

  nxmutex_unlock(&g_collect_lock);
  return rc;
}

os_result os_typed_report_reserve_candidate(os_platform_report **out)
{
  irqstate_t flags;
  uint32_t i;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_report_lock);
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS; i++)
    {
      if (g_reports[i].state == REPORT_FREE)
        {
          report_bind_rows(i);
          g_reports[i].state = REPORT_RESERVED;
          g_reports[i].references = 1;
          g_reports[i].stage_owner_refs = 1;
          g_reports[i].epoch = 0;
          g_reports[i].owner_frame = NULL;
          *out = &g_reports[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(*out == NULL ? OS_NO_MEMORY : OS_OK);
}

os_result os_typed_report_normalize_reserved(
    os_platform_report *slot, const os_platform_report_view *view,
    os_report_error *error)
{
  os_result result;
  irqstate_t flags;
  if (slot == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = check_report_input(view, error);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (slot->state != REPORT_RESERVED || slot->references != 1 ||
      slot->stage_owner_refs != 1 || slot->owner_frame != NULL)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_BUSY);
    }

  spin_unlock_irqrestore(&g_report_lock, flags);
  copy_report(slot, view);
  flags = spin_lock_irqsave(&g_report_lock);
  slot->state = REPORT_CANDIDATE;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_report_stage_retain(os_platform_report *candidate)
{
  irqstate_t flags;
  if (candidate == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (candidate->state != REPORT_CANDIDATE ||
      candidate->owner_frame != NULL || candidate->epoch != 0 ||
      candidate->stage_owner_refs != 0 ||
      candidate->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_BUSY);
    }

  candidate->references++;
  candidate->stage_owner_refs = 1;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_report_stage_discard(os_platform_report *candidate)
{
  irqstate_t flags;
  if (candidate == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (candidate->owner_frame != NULL ||
      candidate->stage_owner_refs != 1 || candidate->references == 0)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_BUSY);
    }

  candidate->stage_owner_refs = 0;
  candidate->references--;
  if (candidate->references == 0)
    {
      candidate->state = REPORT_FREE;
    }

  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_report_stage_bind(
    os_platform_report *candidate, os_typed_publication_frame *frame,
    os_epoch epoch, uint32_t *external_refs)
{
  irqstate_t flags;
  if (candidate == NULL || frame == NULL || epoch == 0 ||
      external_refs == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (candidate->state != REPORT_CANDIDATE ||
      candidate->stage_owner_refs != 1 ||
      candidate->references == 0 ||
      candidate->epoch != 0 || candidate->owner_frame != NULL)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_BUSY);
    }

  *external_refs = candidate->references - 1;
  candidate->epoch = epoch;
  candidate->owner_frame = frame;
  candidate->state = REPORT_PUBLISHED;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_report_owner_drop(os_platform_report *report)
{
  irqstate_t flags;
  if (report == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (report->stage_owner_refs != 1 || report->references == 0)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_BUSY);
    }

  report->stage_owner_refs = 0;
  report->references--;
  if (report->references == 0)
    {
      report->state = REPORT_FREE;
      report->owner_frame = NULL;
    }

  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_report_raw_retain_locked(
    const os_platform_report *report)
{
  irqstate_t flags;
  if (report == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (report->state == REPORT_FREE ||
      report->state == REPORT_RESERVED ||
      report->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_BUSY);
    }

  ((os_platform_report *)report)->references++;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_report_raw_release_locked(os_platform_report *report)
{
  irqstate_t flags;
  if (report == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (report->state == REPORT_FREE ||
      report->references <= report->stage_owner_refs)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_INVALID_ARGUMENT);
    }

  report->references--;
  if (report->references == 0)
    {
      report->state = REPORT_FREE;
    }

  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_platform_report_acquire(os_platform_report **out)
{
  os_typed_publication_frame *frame;
  os_typed_publication_frame *owned;
  const os_platform_report *report;
  os_result result;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  report = os_typed_publication_report(frame);
  if (report == NULL)
    {
      os_typed_publication_release(frame);
      return RESULT(OS_UNAVAILABLE);
    }

  result = os_typed_publication_report_pin(report, &owned);
  os_typed_publication_release(frame);
  if (result.code == OS_OK)
    {
      *out = (os_platform_report *)report;
    }

  return result;
}

os_result os_typed_report_retain(const os_platform_report *report)
{
  os_typed_publication_frame *frame;
  return os_typed_publication_report_pin(report, &frame);
}

os_result os_typed_report_epoch(const os_platform_report *report,
                                os_epoch *out_epoch)
{
  irqstate_t flags;
  if (report == NULL || out_epoch == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (report->state == REPORT_FREE ||
      report->state == REPORT_RESERVED || report->references == 0)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_UNAVAILABLE);
    }

  *out_epoch = report->epoch;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

/* Both reports are pinned and immutable while compared.  Compare fields,
 * not C struct padding or epoch/frame ownership headers. */
bool os_typed_report_content_equal(const os_platform_report *a,
                                    const os_platform_report *b)
{
  const os_platform_report_view *x;
  const os_platform_report_view *y;
  os_epoch ignored;
  uint32_t i;
  if (a == NULL || b == NULL ||
      os_typed_report_epoch(a, &ignored).code != OS_OK ||
      os_typed_report_epoch(b, &ignored).code != OS_OK)
    {
      return false;
    }

  x = &a->view;
  y = &b->view;
  if (x->schema_major != y->schema_major ||
      x->schema_minor != y->schema_minor ||
      x->platform_id != y->platform_id ||
      x->boot_stage != y->boot_stage ||
      x->region_count != y->region_count ||
      x->master_count != y->master_count ||
      x->view_count != y->view_count ||
      x->edge_count != y->edge_count ||
      x->cpu_state_count != y->cpu_state_count ||
      x->reservation_count != y->reservation_count ||
      x->path_count != y->path_count)
    {
      return false;
    }

  for (i = 0; i < x->region_count; i++)
    {
      const os_memory_region_desc *p = &x->regions[i];
      const os_memory_region_desc *q = &y->regions[i];
      if (p->id != q->id || p->kind != q->kind ||
          p->physical_base != q->physical_base ||
          p->length != q->length || p->domain_id != q->domain_id ||
          p->readiness != q->readiness ||
          p->allocator_eligible != q->allocator_eligible ||
          p->source_node_id != q->source_node_id)
        {
          return false;
        }
    }

  for (i = 0; i < x->master_count; i++)
    {
      const os_bus_master_desc *p = &x->masters[i];
      const os_bus_master_desc *q = &y->masters[i];
      if (p->id != q->id || p->kind != q->kind ||
          p->instance != q->instance ||
          p->controller_id != q->controller_id ||
          p->coherent_domain_id != q->coherent_domain_id ||
          p->source_node_id != q->source_node_id)
        {
          return false;
        }
    }

  for (i = 0; i < x->view_count; i++)
    {
      const os_master_address_view *p = &x->views[i];
      const os_master_address_view *q = &y->views[i];
      if (p->id != q->id || p->backing_id != q->backing_id ||
          p->master_id != q->master_id ||
          p->backing_offset != q->backing_offset ||
          p->address_base != q->address_base || p->length != q->length)
        {
          return false;
        }
    }

  for (i = 0; i < x->edge_count; i++)
    {
      const os_master_region_edge *p = &x->edges[i];
      const os_master_region_edge *q = &y->edges[i];
      if (p->master_id != q->master_id || p->view_id != q->view_id ||
          p->access != q->access || p->known != q->known)
        {
          return false;
        }
    }

  for (i = 0; i < x->cpu_state_count; i++)
    {
      const os_cpu_memory_snapshot *p = &x->cpu_state[i];
      const os_cpu_memory_snapshot *q = &y->cpu_state[i];
      if (p->cpu_id != q->cpu_id || p->view_id != q->view_id ||
          p->view_offset != q->view_offset || p->length != q->length ||
          p->access != q->access || p->cache_mode != q->cache_mode ||
          p->cache_line_bytes != q->cache_line_bytes ||
          p->shareable != q->shareable ||
          p->cache_domain_id != q->cache_domain_id ||
          p->hook_id != q->hook_id)
        {
          return false;
        }
    }

  for (i = 0; i < x->reservation_count; i++)
    {
      const os_memory_reservation *p = &x->reservations[i];
      const os_memory_reservation *q = &y->reservations[i];
      if (p->id != q->id || p->backing_id != q->backing_id ||
          p->offset != q->offset || p->length != q->length ||
          p->purpose != q->purpose || p->owner_id != q->owner_id)
        {
          return false;
        }
    }

  for (i = 0; i < x->path_count; i++)
    {
      const os_transport_path_desc *p = &x->paths[i];
      const os_transport_path_desc *q = &y->paths[i];
      if (p->id != q->id || p->device_id != q->device_id ||
          p->master_id != q->master_id ||
          p->direction_mask != q->direction_mask ||
          p->width_mask != q->width_mask ||
          p->address_alignment != q->address_alignment ||
          p->length_granule != q->length_granule ||
          p->maximum_bytes != q->maximum_bytes ||
          p->burst_bytes != q->burst_bytes ||
          p->boundary_bytes != q->boundary_bytes ||
          p->route_id != q->route_id ||
          p->channel_group_id != q->channel_group_id ||
          p->supports_pio != q->supports_pio ||
          p->supports_irq != q->supports_irq)
        {
          return false;
        }
    }

  return true;
}

os_result os_typed_report_view_borrow(const os_platform_report *report,
                                      const os_platform_report_view **out)
{
  irqstate_t flags;
  if (report == NULL || out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (report->state != REPORT_CANDIDATE &&
      report->state != REPORT_PUBLISHED)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_UNAVAILABLE);
    }

  *out = &report->view;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

static const os_master_address_view *view_id(
    const os_platform_report_view *report, os_memory_view_id id)
{
  uint32_t i;
  for (i = 0; i < report->view_count; i++)
    {
      if (report->views[i].id == id)
        {
          return &report->views[i];
        }
    }

  return NULL;
}

static bool view_on_backing(const os_platform_report_view *report,
                            os_memory_view_id id, os_backing_id backing)
{
  const os_master_address_view *view = view_id(report, id);
  return view != NULL && view->backing_id == backing;
}

bool os_typed_report_path_equal(const os_platform_report *a,
                                 const os_platform_report *b,
                                 os_transport_path_id path_id)
{
  const os_transport_path_desc *x = NULL;
  const os_transport_path_desc *y = NULL;
  uint32_t i;
  if (a == NULL || b == NULL || path_id == 0)
    {
      return false;
    }

  for (i = 0; i < a->view.path_count; i++)
    {
      if (a->view.paths[i].id == path_id)
        {
          x = &a->view.paths[i];
          break;
        }
    }

  for (i = 0; i < b->view.path_count; i++)
    {
      if (b->view.paths[i].id == path_id)
        {
          y = &b->view.paths[i];
          break;
        }
    }

  return x != NULL && y != NULL &&
      x->id == y->id && x->device_id == y->device_id &&
      x->master_id == y->master_id &&
      x->direction_mask == y->direction_mask &&
      x->width_mask == y->width_mask &&
      x->address_alignment == y->address_alignment &&
      x->length_granule == y->length_granule &&
      x->maximum_bytes == y->maximum_bytes &&
      x->burst_bytes == y->burst_bytes &&
      x->boundary_bytes == y->boundary_bytes &&
      x->route_id == y->route_id &&
      x->channel_group_id == y->channel_group_id &&
      x->supports_pio == y->supports_pio &&
      x->supports_irq == y->supports_irq;
}

bool os_typed_report_backing_equal(const os_platform_report *a,
                                    const os_platform_report *b,
                                    os_backing_id backing)
{
  const os_platform_report_view *x;
  const os_platform_report_view *y;
  const os_memory_region_desc *xr = NULL;
  const os_memory_region_desc *yr = NULL;
  uint32_t i;
  uint32_t j;
  uint32_t xc;
  uint32_t yc;
  if (a == NULL || b == NULL || backing == 0)
    {
      return false;
    }

  x = &a->view;
  y = &b->view;
  for (i = 0; i < x->region_count; i++)
    {
      if (x->regions[i].id == backing)
        {
          xr = &x->regions[i];
          break;
        }
    }

  for (i = 0; i < y->region_count; i++)
    {
      if (y->regions[i].id == backing)
        {
          yr = &y->regions[i];
          break;
        }
    }

  if (xr == NULL || yr == NULL || xr->kind != yr->kind ||
      xr->physical_base != yr->physical_base ||
      xr->length != yr->length || xr->domain_id != yr->domain_id ||
      xr->readiness != yr->readiness ||
      xr->allocator_eligible != yr->allocator_eligible ||
      xr->source_node_id != yr->source_node_id)
    {
      return false;
    }

  xc = 0;
  yc = 0;
  for (i = 0; i < x->view_count; i++)
    {
      const os_master_address_view *old = &x->views[i];
      const os_master_address_view *now;
      if (old->backing_id != backing)
        {
          continue;
        }

      xc++;
      now = view_id(y, old->id);
      if (now == NULL || now->backing_id != backing ||
          old->master_id != now->master_id ||
          old->backing_offset != now->backing_offset ||
          old->address_base != now->address_base ||
          old->length != now->length)
        {
          return false;
        }

      for (j = 0; j < x->master_count; j++)
        {
          const os_bus_master_desc *master = &x->masters[j];
          uint32_t k;
          if (master->id != old->master_id)
            {
              continue;
            }

          for (k = 0; k < y->master_count; k++)
            {
              const os_bus_master_desc *peer = &y->masters[k];
              if (peer->id == master->id &&
                  peer->kind == master->kind &&
                  peer->instance == master->instance &&
                  peer->controller_id == master->controller_id &&
                  peer->coherent_domain_id == master->coherent_domain_id &&
                  peer->source_node_id == master->source_node_id)
                {
                  break;
                }
            }

          if (k == y->master_count)
            {
              return false;
            }

          break;
        }

      if (j == x->master_count)
        {
          return false;
        }
    }

  for (i = 0; i < y->view_count; i++)
    {
      yc += y->views[i].backing_id == backing;
    }

  if (xc != yc)
    {
      return false;
    }

#define SAME_FILTERED(table, count_field, predicate, equal_fields) \
  do { \
    xc = 0; yc = 0; \
    for (i = 0; i < x->count_field; i++) \
      { \
        const __typeof__(*x->table) *old = &x->table[i]; \
        const os_platform_report_view *p = x; \
        const __typeof__(*x->table) *q = old; \
        (void)p; \
        if (!(predicate)) continue; \
        p = y; \
        while (yc < y->count_field) \
          { \
            q = &y->table[yc]; \
            if (predicate) break; \
            yc++; \
          } \
        if (yc == y->count_field) return false; \
        const __typeof__(*y->table) *now = &y->table[yc++]; \
        if (!(equal_fields)) return false; \
        xc++; \
      } \
    for (i = 0; i < y->count_field; i++) \
      { \
        const os_platform_report_view *p = y; \
        const __typeof__(*y->table) *q = &y->table[i]; \
        (void)p; \
        if (!(predicate)) continue; \
        { \
          if (xc == 0) return false; \
          xc--; \
        } \
      } \
    if (xc != 0) return false; \
  } while (0)

  SAME_FILTERED(edges, edge_count,
      view_on_backing(p, q->view_id, backing),
      old->master_id == now->master_id &&
      old->view_id == now->view_id &&
      old->access == now->access && old->known == now->known);
  SAME_FILTERED(cpu_state, cpu_state_count,
      view_on_backing(p, q->view_id, backing),
      old->cpu_id == now->cpu_id &&
      old->view_id == now->view_id &&
      old->view_offset == now->view_offset &&
      old->length == now->length && old->access == now->access &&
      old->cache_mode == now->cache_mode &&
      old->cache_line_bytes == now->cache_line_bytes &&
      old->shareable == now->shareable &&
      old->cache_domain_id == now->cache_domain_id &&
      old->hook_id == now->hook_id);
  SAME_FILTERED(reservations, reservation_count,
      q->backing_id == backing,
      old->id == now->id && old->backing_id == now->backing_id &&
      old->offset == now->offset && old->length == now->length &&
      old->purpose == now->purpose && old->owner_id == now->owner_id);
#undef SAME_FILTERED
  return true;
}

static os_result internal_range_check_view(
    const os_platform_report_view *view, os_master_id cpu,
    uintptr_t address, size_t length)
{
  os_result result = RESULT(OS_UNAVAILABLE);
  uint32_t i;
  uint32_t j;
  uint32_t k;
  if (view->boot_stage < OS_BOOT_STAGE_SAFE_INTERNAL ||
      view->boot_stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY)
    {
      return result;
    }

  for (i = 0; i < view->view_count; i++)
    {
      const os_master_address_view *mapping = &view->views[i];
      if (mapping->master_id != cpu ||
          address < mapping->address_base ||
          address - mapping->address_base > mapping->length ||
          length > mapping->length -
              (address - mapping->address_base))
        {
          continue;
        }

      for (j = 0; j < view->region_count; j++)
        {
          const os_memory_region_desc *region = &view->regions[j];
          if (region->id != mapping->backing_id ||
              region->kind != OS_MEMORY_RAM ||
              region->readiness != OS_MEMORY_READY)
            {
              continue;
            }

          for (k = 0; k < view->edge_count; k++)
            {
              const os_master_region_edge *edge = &view->edges[k];
              if (edge->master_id == cpu &&
                  edge->view_id == mapping->id && edge->known == 1 &&
                  (edge->access & (OS_MEM_READ | OS_MEM_WRITE)) ==
                      (OS_MEM_READ | OS_MEM_WRITE))
                {
                  result = RESULT(OS_OK);
                  return result;
                }
            }
        }
    }

  return result;
}

os_result os_typed_boot_internal_range_check(
    const os_platform_report *safe_internal_report,
    const void *ptr, size_t length)
{
  os_master_id cpu;
  os_epoch epoch;
  os_result result;
  uintptr_t address = (uintptr_t)ptr;
  if (safe_internal_report == NULL || ptr == NULL || length == 0 ||
      address > UINTPTR_MAX - length)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_typed_report_epoch(safe_internal_report, &epoch);
  if (result.code != OS_OK || epoch != 0)
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (safe_internal_report->view.boot_stage !=
      OS_BOOT_STAGE_SAFE_INTERNAL)
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  result = os_typed_current_cpu_master_id(&cpu);
  return result.code == OS_OK ?
      internal_range_check_view(&safe_internal_report->view, cpu,
                                address, length) : result;
}

os_result os_typed_internal_range_check(const void *ptr, size_t length)
{
  os_platform_report *report;
  os_master_id cpu;
  os_result result;
  uintptr_t address = (uintptr_t)ptr;
  if (ptr == NULL || length == 0 || address > UINTPTR_MAX - length)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_typed_current_cpu_master_id(&cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = internal_range_check_view(&report->view, cpu, address, length);
  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }

  return result;
}

os_result os_typed_internal_cstring_check(const char *text)
{
  os_platform_report *report;
  const os_platform_report_view *view;
  os_master_id cpu;
  os_result result;
  uintptr_t address = (uintptr_t)text;
  uint32_t i;
  uint32_t j;
  uint32_t k;
  if (text == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_typed_current_cpu_master_id(&cpu);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  view = &report->view;
  result = RESULT(OS_UNAVAILABLE);
  if (view->boot_stage < OS_BOOT_STAGE_SAFE_INTERNAL ||
      view->boot_stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY)
    {
      goto cstring_done;
    }

  for (i = 0; i < view->view_count; i++)
    {
      const os_master_address_view *mapping = &view->views[i];
      size_t available;
      uint64_t available64;
      if (mapping->master_id != cpu ||
          address < mapping->address_base ||
          address - mapping->address_base >= mapping->length)
        {
          continue;
        }

      available64 = mapping->length -
                    (address - mapping->address_base);
      if (available64 - 1 > (uint64_t)UINTPTR_MAX - address)
        {
          available64 = (uint64_t)UINTPTR_MAX - address + 1;
        }

      if (available64 > SIZE_MAX)
        {
          available64 = SIZE_MAX;
        }

      available = (size_t)available64;
      for (j = 0; j < view->region_count; j++)
        {
          const os_memory_region_desc *region = &view->regions[j];
          if (region->id != mapping->backing_id ||
              region->kind != OS_MEMORY_RAM ||
              region->readiness != OS_MEMORY_READY)
            {
              continue;
            }

          for (k = 0; k < view->edge_count; k++)
            {
              const os_master_region_edge *edge = &view->edges[k];
              if (edge->master_id == cpu &&
                  edge->view_id == mapping->id && edge->known == 1 &&
                  (edge->access & OS_MEM_READ) != 0 &&
                  memchr(text, 0, available) != NULL)
                {
                  result = RESULT(OS_OK);
                  goto cstring_done;
                }
            }
        }
    }

cstring_done:
  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }
  return result;
}

os_result os_typed_transport_path_get(os_transport_path_id path_id,
                                      os_epoch epoch,
                                      os_transport_path_desc *out_path,
                                      os_master_id *out_cpu_id)
{
  os_platform_report *report;
  os_platform_report_view view;
  os_epoch actual_epoch;
  os_result result;
  uint32_t i;
  os_master_id cpu;
  const os_transport_path_desc *path = NULL;
  if (out_path == NULL || out_cpu_id == NULL || path_id == 0 || epoch == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  INIT_ABI(view);
  result = os_platform_report_get_view(report, &view, &actual_epoch);
  if (result.code == OS_OK && actual_epoch != epoch)
    {
      result = DETAIL(OS_BUSY, 9);
    }

  if (result.code == OS_OK)
    {
      for (i = 0; i < view.path_count; i++)
        {
          if (view.paths[i].id == path_id)
            {
              path = &view.paths[i];
              break;
            }
        }

      result = os_typed_current_cpu_master_id(&cpu);
      if (result.code != OS_OK || path == NULL || cpu == 0)
        {
          if (result.code == OS_OK)
            {
              result = RESULT(OS_NOT_FOUND);
            }
        }
      else
        {
          bool reported = false;
          for (i = 0; i < view.master_count; i++)
            {
              if (view.masters[i].id == cpu &&
                  view.masters[i].kind == OS_MASTER_CPU)
                {
                  reported = true;
                  break;
                }
            }

          if (!reported)
            {
              result = RESULT(OS_CONFIG_CONFLICT);
            }
          else
            {
              *out_path = *path;
              *out_cpu_id = cpu;
            }
        }
    }

  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }
  return result;
}

os_result os_platform_report_get_view(const os_platform_report *report,
                                      os_platform_report_view *out,
                                      uint64_t *out_epoch)
{
  irqstate_t flags;
  if (report == NULL || out == NULL || out_epoch == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_report_lock);
  if (report->state == REPORT_FREE ||
      report->state == REPORT_RESERVED)
    {
      spin_unlock_irqrestore(&g_report_lock, flags);
      return RESULT(OS_UNAVAILABLE);
    }

  *out = report->view;
  *out_epoch = report->epoch;
  spin_unlock_irqrestore(&g_report_lock, flags);
  return RESULT(OS_OK);
}

os_result os_platform_report_release(os_platform_report *report)
{
  return os_typed_publication_report_unpin(report);
}
