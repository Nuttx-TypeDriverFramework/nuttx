/* Fixed blocks live in reported DMA_POOL reservations, never on a task stack. */
#include "memory_internal.h"
#include "dma_pool_layout.h"

#include <generated/typed/product_profile.h>
#include <nuttx/spinlock.h>
#include <nuttx/irq.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include "../core/internal.h"

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))
#define INIT_ABI(x) do { (x).abi.abi_size = sizeof(x); \
                         (x).abi.abi_major = 1; \
                         (x).abi.abi_minor = 0; } while (0)

static struct pool_set g_pools[OS_CFG_MEMORY_RETAINED_REPORTS];
static struct os_dma_buffer
  g_pool_blocks[OS_CFG_MEMORY_RETAINED_REPORTS]
               [NONZERO(OS_CFG_MEMORY_POOL_BLOCKS)];
#if OS_CFG_MEMORY_POOL_BLOCKS > 0
static os_typed_physical_block_owner
  g_physical_owners[OS_CFG_MEMORY_POOL_BLOCKS];
#endif
static spinlock_t g_pool_lock = SP_UNLOCKED;

static struct os_dma_buffer *pool_block(struct pool_set *set,
                                        uint32_t index)
{
  return &g_pool_blocks[set - g_pools][index];
}

#if OS_CFG_MEMORY_POOL_BLOCKS > 0
static bool blocks_overlap(const os_typed_pool_block_config *a,
                           const os_typed_pool_block_config *b)
{
  if (a->backing_id != b->backing_id)
    {
      return false;
    }

  if (a->backing_offset <= b->backing_offset)
    {
      return b->backing_offset - a->backing_offset < a->block_bytes;
    }

  return a->backing_offset - b->backing_offset < b->block_bytes;
}

#endif

/* All retained reports consult the same physical ownership table.  Compare
 * intervals as well as indices so overlapping layout rows cannot both win. */
static bool physical_block_busy(uint32_t index)
{
#if OS_CFG_MEMORY_POOL_BLOCKS > 0
  uint32_t i;
  for (i = 0; i < OS_CFG_MEMORY_POOL_BLOCKS; i++)
    {
      if (g_physical_owners[i].holder != NULL &&
          blocks_overlap(&os_generated_pool_blocks[index],
                         &os_generated_pool_blocks[i]))
        {
          return true;
        }
    }
#else
  (void)index;
#endif

  return false;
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

static bool reserved_block(const os_platform_report_view *v,
                           const os_typed_pool_block_config *block)
{
  uint32_t i;
  for (i = 0; i < v->region_count; i++)
    {
      if (v->regions[i].id == block->backing_id &&
          v->regions[i].kind == OS_MEMORY_RAM &&
          v->regions[i].readiness == OS_MEMORY_READY &&
          v->regions[i].allocator_eligible != 0 &&
          block->backing_offset <= v->regions[i].length &&
          block->block_bytes <=
          v->regions[i].length - block->backing_offset)
        {
          break;
        }
    }

  if (i == v->region_count)
    {
      return false;
    }

  for (i = 0; i < v->reservation_count; i++)
    {
      const os_memory_reservation *r = &v->reservations[i];
      if (r->purpose == OS_RES_DMA_POOL &&
          r->backing_id == block->backing_id &&
          block->backing_offset >= r->offset &&
          block->backing_offset - r->offset <= r->length &&
          block->block_bytes <=
          r->length - (block->backing_offset - r->offset))
        {
          return true;
        }
    }

  return false;
}

static bool translated(const os_platform_report_view *v,
                       os_master_id master, os_backing_id backing,
                       uint64_t offset, uint32_t length, uint32_t access,
                       uint64_t *address)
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
              *address = view->address_base + offset - view->backing_offset;
              return true;
            }
        }
    }

  return false;
}

static bool class_allows_path(uint32_t class_index,
                              os_transport_path_id path_id)
{
  const os_typed_pool_class_path_span *span;
  uint32_t i;
  if (class_index >= OS_CFG_MEMORY_POOL_CLASS_COUNT)
    {
      return false;
    }

  span = &os_generated_pool_class_paths[class_index];
  if (span->first > OS_CFG_MEMORY_POOL_CLASS_PATH_IDS ||
      span->count > OS_CFG_MEMORY_POOL_CLASS_PATH_IDS - span->first)
    {
      return false;
    }

  for (i = 0; i < span->count; i++)
    {
      if (os_generated_pool_permitted_path_ids[span->first + i] == path_id)
        {
          return true;
        }
    }

  return false;
}

static bool block_eligible(const os_platform_report_view *v,
                           const os_transport_path_desc *path,
                           const os_typed_pool_block_config *block,
                           uint32_t direction, uint32_t length,
                           os_master_id cpu_id, uint64_t *cpu_address)
{
  uint64_t dma_address;
  uint32_t i;
  uint32_t access = direction == 1 ? OS_MEM_READ : OS_MEM_WRITE;
  if (block->class_index >= OS_CFG_MEMORY_POOL_CLASS_COUNT ||
      !class_allows_path(block->class_index, path->id) ||
      block->backing_id !=
          os_generated_pool_classes[block->class_index].placement_backing_id ||
      block->block_bytes !=
          os_generated_pool_classes[block->class_index].block_bytes ||
      block->block_bytes < length || !reserved_block(v, block) ||
      !translated(v, cpu_id, block->backing_id, block->backing_offset,
                  block->block_bytes, OS_MEM_READ | OS_MEM_WRITE,
                  cpu_address) ||
      !translated(v, path->master_id, block->backing_id,
                  block->backing_offset, length, access, &dma_address) ||
      *cpu_address > UINTPTR_MAX ||
      path->address_alignment == 0 ||
      path->length_granule == 0 ||
      *cpu_address % path->address_alignment != 0 ||
      dma_address % path->address_alignment != 0 ||
      length % path->length_granule != 0 ||
      length > path->maximum_bytes ||
      (path->boundary_bytes != 0 &&
       dma_address / path->boundary_bytes !=
       (dma_address + length - 1) / path->boundary_bytes))
    {
      return false;
    }

  for (i = 0; i < v->cpu_state_count; i++)
    {
      const os_cpu_memory_snapshot *state = &v->cpu_state[i];
      uint32_t j;
      if (state->cpu_id != cpu_id || state->cache_mode == OS_CACHE_NONE)
        {
          continue;
        }

      for (j = 0; j < v->view_count; j++)
        {
          const os_master_address_view *alias = &v->views[j];
          uint64_t alias_address;
          uint64_t relative;
          if (alias->id != state->view_id ||
              alias->master_id != cpu_id ||
              alias->backing_id != block->backing_id ||
              block->backing_offset < alias->backing_offset ||
              block->backing_offset - alias->backing_offset >
                  alias->length)
            {
              continue;
            }

          relative = block->backing_offset - alias->backing_offset;
          if (block->block_bytes > alias->length - relative ||
              relative < state->view_offset ||
              relative - state->view_offset > state->length ||
              block->block_bytes >
                  state->length - (relative - state->view_offset))
            {
              return false;
            }

          alias_address = alias->address_base + relative;
          if (state->cache_line_bytes == 0 ||
              alias_address % state->cache_line_bytes != 0 ||
              block->block_bytes % state->cache_line_bytes != 0 ||
              os_typed_memory_hook_find(state->hook_id) == NULL)
            {
              return false;
            }

          break;
        }
    }

  return true;
}

static struct pool_set *pool_for(os_platform_report *report)
{
  struct pool_set *free_set = NULL;
  uint32_t i;
  uint32_t j;
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS; i++)
    {
      if (g_pools[i].report == report)
        {
          return &g_pools[i];
        }

      if (free_set == NULL)
        {
          bool empty = true;
          for (j = 0; j < OS_CFG_MEMORY_POOL_BLOCKS; j++)
            {
              if (g_pool_blocks[i][j].used)
                {
                  empty = false;
                  break;
                }
            }

          if (empty)
            {
              free_set = &g_pools[i];
            }
        }
    }

  if (free_set != NULL)
    {
      free_set->report = report;
    }

  return free_set;
}

os_result os_typed_dma_buffer_take(os_platform_report *report,
                                   os_transport_path_id path_id,
                                   uint32_t direction, uint32_t length,
                                   os_master_id cpu_id,
                                   os_dma_buffer **out)
{
  os_platform_report_view v;
  os_epoch epoch;
  const os_transport_path_desc *path;
  struct pool_set *set;
  irqstate_t flags;
  uint64_t cpu_address;
  uint64_t chosen_address = 0;
  uint32_t i;
  uint32_t chosen = UINT32_MAX;
  bool any_eligible = false;
  os_result result;
  void *blocker = NULL;

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (report == NULL || cpu_id == 0 || length == 0 ||
      (direction != 1 && direction != 2))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  INIT_ABI(v);
  result = os_platform_report_get_view(report, &v, &epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  path = find_path(&v, path_id);
  if (path == NULL || (path->direction_mask & direction) == 0)
    {
      return RESULT(OS_UNSUPPORTED);
    }

  result = os_typed_registry_gate_enter(path->device_id, epoch,
                                         OS_TYPED_GATE_PREPARED, &blocker);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_report_retain(report);
  if (result.code != OS_OK)
    {
      if (os_typed_registry_gate_leave(blocker).code != OS_OK)
        {
          PANIC();
        }

      return result;
    }

  flags = spin_lock_irqsave(&g_pool_lock);
  set = pool_for(report);
  for (i = 0; i < OS_CFG_MEMORY_POOL_BLOCKS; i++)
    {
      if (!block_eligible(&v, path, &os_generated_pool_blocks[i],
                          direction, length, cpu_id, &cpu_address))
        {
          continue;
        }

      any_eligible = true;
      if (set != NULL && !pool_block(set, i)->used &&
          !physical_block_busy(i) &&
          (chosen == UINT32_MAX ||
           os_generated_pool_blocks[i].block_bytes <
               os_generated_pool_blocks[chosen].block_bytes ||
           (os_generated_pool_blocks[i].block_bytes ==
                os_generated_pool_blocks[chosen].block_bytes &&
            os_generated_pool_blocks[i].class_index <
                os_generated_pool_blocks[chosen].class_index)))
        {
          chosen = i;
          chosen_address = cpu_address;
        }
    }

  if (chosen != UINT32_MAX)
    {
      struct os_dma_buffer *b = pool_block(set, chosen);
      b->report = report;
      b->block_index = chosen;
      b->path_id = path_id;
      b->device_id = path->device_id;
      b->blocker = blocker;
      b->length = length;
      b->mapping_refs = 0;
      b->cpu_address = (uintptr_t)chosen_address;
      b->used = true;
      b->releasing = false;
#if OS_CFG_MEMORY_POOL_BLOCKS > 0
      g_physical_owners[chosen].holder = b;
#endif
      *out = b;
    }

  spin_unlock_irqrestore(&g_pool_lock, flags);
  if (*out != NULL)
    {
      return RESULT(OS_OK);
    }

  if (os_platform_report_release(report).code != OS_OK ||
      os_typed_registry_gate_leave(blocker).code != OS_OK)
    {
      PANIC();
    }

  return RESULT(any_eligible ? OS_NO_MEMORY : OS_UNSUPPORTED);
}

os_result os_dma_buffer_allocate(os_transport_path_id path,
                                  uint32_t direction, uint32_t length,
                                  os_dma_buffer **out)
{
  os_platform_report *report;
  os_master_id cpu = 0;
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
  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_current_cpu_master_id(&cpu);
  if (result.code == OS_OK)
    {
      result = os_typed_dma_buffer_take(report, path, direction,
                                         length, cpu, out);
    }

  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }
  return result;
}

os_result os_dma_buffer_get_range(os_dma_buffer *buffer,
                                   os_cpu_buffer_range *out)
{
  if (buffer == NULL || out == NULL || !buffer->used)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  out->data = (void *)buffer->cpu_address;
  out->length = buffer->length;
  out->allocation_base = (void *)buffer->cpu_address;
  out->allocation_length =
      os_generated_pool_blocks[buffer->block_index].block_bytes;
  out->exclusive_extent = 1;
  return RESULT(OS_OK);
}

os_result os_typed_dma_buffer_hold(os_dma_buffer *buffer)
{
  irqstate_t flags;
  if (buffer == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_pool_lock);
  if (!buffer->used || buffer->releasing || buffer->blocker == NULL ||
      buffer->mapping_refs == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_pool_lock, flags);
      return RESULT(OS_BUSY);
    }

  buffer->mapping_refs++;
  spin_unlock_irqrestore(&g_pool_lock, flags);
  return RESULT(OS_OK);
}

os_result os_typed_dma_buffer_drop(os_dma_buffer *buffer)
{
  irqstate_t flags;
  if (buffer == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_pool_lock);
  if (!buffer->used || buffer->mapping_refs == 0)
    {
      spin_unlock_irqrestore(&g_pool_lock, flags);
      return RESULT(OS_INVALID_ARGUMENT);
    }

  buffer->mapping_refs--;
  spin_unlock_irqrestore(&g_pool_lock, flags);
  return RESULT(OS_OK);
}

os_result os_dma_buffer_release(os_dma_buffer *buffer)
{
  os_platform_report *report;
  irqstate_t flags;
  os_result result;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (buffer == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_pool_lock);
  if (!buffer->used || buffer->releasing || buffer->mapping_refs != 0)
    {
      spin_unlock_irqrestore(&g_pool_lock, flags);
      return RESULT(OS_BUSY);
    }

  report = buffer->report;
  buffer->releasing = true;
  spin_unlock_irqrestore(&g_pool_lock, flags);
  if (buffer->blocker != NULL)
    {
      result = os_typed_registry_gate_leave(buffer->blocker);
      if (result.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_pool_lock);
          buffer->releasing = false;
          spin_unlock_irqrestore(&g_pool_lock, flags);
          return result;
        }

      flags = spin_lock_irqsave(&g_pool_lock);
      buffer->blocker = NULL;
      spin_unlock_irqrestore(&g_pool_lock, flags);
    }

  result = os_platform_report_release(report);
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_pool_lock);
      buffer->releasing = false;
      spin_unlock_irqrestore(&g_pool_lock, flags);
      return result;
    }

  flags = spin_lock_irqsave(&g_pool_lock);
#if OS_CFG_MEMORY_POOL_BLOCKS > 0
  if (g_physical_owners[buffer->block_index].holder != buffer)
    {
      spin_unlock_irqrestore(&g_pool_lock, flags);
      return RESULT(OS_INTERNAL);
    }

  g_physical_owners[buffer->block_index].holder = NULL;
#endif
  buffer->used = false;
  buffer->releasing = false;
  buffer->report = NULL;
  buffer->blocker = NULL;
  spin_unlock_irqrestore(&g_pool_lock, flags);
  return RESULT(OS_OK);
}

bool os_typed_dma_pool_backing_busy(os_backing_id backing_id)
{
  irqstate_t flags = spin_lock_irqsave(&g_pool_lock);
  uint32_t i;
  uint32_t j;
  bool busy = false;
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS && !busy; i++)
    {
      for (j = 0; j < OS_CFG_MEMORY_POOL_BLOCKS; j++)
        {
          if (g_pool_blocks[i][j].used &&
              os_generated_pool_blocks[j].backing_id == backing_id)
            {
              busy = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_pool_lock, flags);
  return busy;
}

bool os_typed_dma_pool_path_busy(os_transport_path_id path_id)
{
  irqstate_t flags = spin_lock_irqsave(&g_pool_lock);
  uint32_t i;
  uint32_t j;
  bool busy = false;
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS && !busy; i++)
    {
      for (j = 0; j < OS_CFG_MEMORY_POOL_BLOCKS; j++)
        {
          if (g_pool_blocks[i][j].used &&
              g_pool_blocks[i][j].path_id == path_id)
            {
              busy = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_pool_lock, flags);
  return busy;
}

bool os_typed_dma_pool_device_busy(const os_device_id *ids,
                                   uint32_t count)
{
  irqstate_t flags = spin_lock_irqsave(&g_pool_lock);
  uint32_t i;
  uint32_t j;
  uint32_t k;
  bool busy = false;
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS && !busy; i++)
    {
      for (j = 0; j < OS_CFG_MEMORY_POOL_BLOCKS && !busy; j++)
        {
          if (!g_pool_blocks[i][j].used)
            {
              continue;
            }

          for (k = 0; k < count; k++)
            {
              if (g_pool_blocks[i][j].device_id == ids[k])
                {
                  busy = true;
                  break;
                }
            }
        }
    }

  spin_unlock_irqrestore(&g_pool_lock, flags);
  return busy;
}

os_dma_buffer *os_typed_dma_buffer_find(const os_cpu_buffer_range *range)
{
  irqstate_t flags;
  os_dma_buffer *found = NULL;
  uint32_t i;
  uint32_t j;
  if (range == NULL)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_pool_lock);
  for (i = 0; i < OS_CFG_MEMORY_RETAINED_REPORTS && found == NULL; i++)
    {
      for (j = 0; j < OS_CFG_MEMORY_POOL_BLOCKS; j++)
        {
          os_dma_buffer *b = &g_pool_blocks[i][j];
          if (b->used && b->cpu_address ==
              (uintptr_t)range->allocation_base &&
              (uintptr_t)range->data >= b->cpu_address &&
              (uintptr_t)range->data - b->cpu_address <=
                  os_generated_pool_blocks[j].block_bytes &&
              range->length <=
                  os_generated_pool_blocks[j].block_bytes -
                  ((uintptr_t)range->data - b->cpu_address) &&
              range->allocation_length ==
              os_generated_pool_blocks[j].block_bytes)
            {
              found = b;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_pool_lock, flags);
  return found;
}

bool os_typed_dma_buffer_is_report(os_dma_buffer *buffer,
                                   os_platform_report *report)
{
  return buffer != NULL && buffer->used && buffer->report == report;
}
