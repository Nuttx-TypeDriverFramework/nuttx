#include <drivers/typed/platform/dma_internal.h>

#ifdef __NuttX__
#  include <assert.h>
#endif
#include <stdio.h>
#include <string.h>

typedef struct planned_heap
{
  const char *name;
  uintptr_t cpu_base;
  uintptr_t dma_base;
  size_t size;
  uint64_t master_mask;
  uint16_t cache_line_bytes;
  uint8_t cache_policy;
  uint8_t preference;
  bool use_krn_heap;
  bool is_external;
  dma_heap_slot *matched_slot;
  dma_heap_slot *created_slot;
} planned_heap;

/* Physical memory window table and cache operations (zero hard static limits).
 * g_os_dma_windows is KRN_HEAP-allocated (os_memory_window[N] + packed names).
 */
spinlock_t g_os_dma_lock = SP_UNLOCKED;
os_memory_window *g_os_dma_windows;
uint32_t g_os_dma_window_count;
const os_cache_ops *g_os_dma_cache_ops;
os_memory_topology g_os_dma_topology_copy;
bool g_os_dma_has_topology;
bool g_os_dma_topology_updating;

const os_memory_window *os_dma_priv_find_window_in_array(
    const os_memory_window *windows,
    uint32_t window_count,
    uintptr_t addr,
    size_t len)
{
  uint32_t i;

  if (windows == NULL || window_count == 0u || len == 0u ||
      addr > UINTPTR_MAX - (len - 1u))
    {
      return NULL;
    }

  for (i = 0u; i < window_count; i++)
    {
      const os_memory_window *w = &windows[i];
      if (addr >= w->cpu_base && len <= w->size &&
          (addr - w->cpu_base) <= (w->size - len))
        {
          return w;
        }
    }

  return NULL;
}

bool os_dma_priv_lookup_live_window_snapshot(uintptr_t addr,
                                        size_t len,
                                        os_memory_window *out_copy,
                                        const os_cache_ops **out_cache_ops,
                                        bool *out_has_topo)
{
  irqstate_t flags;
  const os_memory_window *w = NULL;

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (out_has_topo != NULL)
    {
      *out_has_topo = g_os_dma_has_topology;
    }
  if (out_cache_ops != NULL)
    {
      *out_cache_ops = g_os_dma_has_topology ? g_os_dma_cache_ops : NULL;
    }
  if (g_os_dma_has_topology)
    {
      w = os_dma_priv_find_window_in_array(g_os_dma_windows, g_os_dma_window_count, addr, len);
      if (w != NULL && out_copy != NULL)
        {
          *out_copy = *w;
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return w != NULL;
}

bool os_dma_priv_validate_window_policy_fields(uintptr_t cpu_base,
                                          size_t size,
                                          uint8_t access,
                                          uint8_t cache_policy,
                                          uint16_t cache_line_bytes)
{
  if (size == 0u || cpu_base > UINTPTR_MAX - (size - 1u))
    {
      return false;
    }

  if ((access & ~OS_DMA_VALID_ACCESS_MASK) != 0u)
    {
      return false;
    }

  if (cache_policy != OS_CACHE_POLICY_NONE &&
      cache_policy != OS_CACHE_POLICY_WRITE_THROUGH &&
      cache_policy != OS_CACHE_POLICY_WRITE_BACK)
    {
      return false;
    }

  if (cache_policy != OS_CACHE_POLICY_NONE)
    {
      uintptr_t line_mask;
      if (cache_line_bytes == 0u ||
          (cache_line_bytes & (cache_line_bytes - 1u)) != 0u)
        {
          return false;
        }
      line_mask = (uintptr_t)cache_line_bytes - 1u;
      if (cpu_base > UINTPTR_MAX - size ||
          (cpu_base + size) > UINTPTR_MAX - line_mask)
        {
          return false;
        }
    }
  else if (cache_line_bytes != 0u &&
           (cache_line_bytes & (cache_line_bytes - 1u)) != 0u)
    {
      return false;
    }

  return true;
}

bool os_dma_priv_validate_cache_ops_for_policy(const os_cache_ops *cache_ops,
                                          uint8_t cache_policy)
{
  if (cache_policy == OS_CACHE_POLICY_NONE)
    {
      return true;
    }

  if (cache_ops == NULL || cache_ops->invalidate == NULL)
    {
      return false;
    }

  if (cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
      cache_ops->clean == NULL &&
      cache_ops->clean_invalidate == NULL)
    {
      return false;
    }

  return true;
}

os_result os_dma_priv_cache_clean_invalidate_span(const os_cache_ops *cache_ops,
                                             const os_memory_window *win,
                                             uintptr_t addr,
                                             size_t len)
{
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (win == NULL || win->cache_policy == OS_CACHE_POLICY_NONE || len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (win->cache_line_bytes == 0u ||
      (win->cache_line_bytes & (win->cache_line_bytes - 1u)) != 0u)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  c_start = addr & ~((uintptr_t)win->cache_line_bytes - 1u);
  c_len = (((addr + len + ((uintptr_t)win->cache_line_bytes - 1u)) &
            ~((uintptr_t)win->cache_line_bytes - 1u)) - c_start);

  if (cache_ops == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
    {
      if (cache_ops->clean_invalidate != NULL)
        {
          cache_ops->clean_invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      if (cache_ops->clean != NULL && cache_ops->invalidate != NULL)
        {
          cache_ops->clean(c_start, c_len);
          cache_ops->invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (cache_ops->invalidate == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  cache_ops->invalidate(c_start, c_len);
  return OS_RESULT_OK;
}

bool os_dma_priv_cache_align_range(uintptr_t addr,
                              size_t len,
                              uint16_t line,
                              uintptr_t *out_start,
                              size_t *out_len)
{
  uintptr_t mask;
  uintptr_t start;
  uintptr_t end;

  if (len == 0u || line == 0u || (line & (line - 1u)) != 0u)
    {
      return false;
    }

  mask = (uintptr_t)line - 1u;
  if (addr > UINTPTR_MAX - len || (addr + len) > UINTPTR_MAX - mask)
    {
      return false;
    }

  start = addr & ~mask;
  end = (addr + len + mask) & ~mask;
  if (end - start > SIZE_MAX)
    {
      return false;
    }

  *out_start = start;
  *out_len = (size_t)(end - start);
  return true;
}

void os_dma_priv_finish_topology_update_unlock(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  g_os_dma_topology_updating = false;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
}

void os_dma_reset(void)
{
  dma_heap_slot *retire_head = NULL;
  dma_heap_slot *h;
  os_memory_window *old_windows = NULL;
  uint32_t remaining_active = 0u;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return;
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return;
    }
  g_os_dma_topology_updating = true;

  old_windows = g_os_dma_windows;
  g_os_dma_windows = NULL;
  g_os_dma_window_count = 0u;
  g_os_dma_has_topology = false;
  g_os_dma_cache_ops = NULL;
  g_os_dma_active_mappings = 0u;
  memset(&g_os_dma_topology_copy, 0, sizeof(g_os_dma_topology_copy));

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
#ifdef __NuttX__
      DEBUGASSERT(h->active_ops == 0u);
#endif
      if (h->active_ops > 0u)
        {
          remaining_active++;
          continue;
        }

      h->active = false;
      h->generation++;
      h->retiring = true;
      h->retire_next = retire_head;
      retire_head = h;
    }
  g_os_dma_heap_count = remaining_active;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  dma_meta_free(old_windows);
  os_dma_priv_destroy_retired_list(retire_head);

  flags = spin_lock_irqsave(&g_os_dma_lock);
  os_dma_priv_unlink_retiring_heaps_locked();
  g_os_dma_topology_updating = false;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  os_dma_priv_free_retired_nodes(retire_head);
}

static os_result build_topology_plan(const os_memory_topology *topo,
                                     planned_heap *plan,
                                     uint32_t *out_plan_count)
{
  uint32_t plan_count = 0u;
  bool saw_krn_heap = false;
  uint32_t i;
  uint32_t j;

  /* 1. Validate windows[] (pure physical hardware access + cache policy) */
  for (i = 0u; i < topo->window_count; i++)
    {
      const os_memory_window *w = &topo->windows[i];
      if (!os_dma_priv_validate_window_policy_fields(w->cpu_base, w->size, w->access,
                                         w->cache_policy, w->cache_line_bytes) ||
          w->dma_base > UINTPTR_MAX - (w->size - 1u))
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }
    }

  /* 2. Plan explicit topo->heaps[] */
  for (i = 0u; i < topo->heap_count; i++)
    {
      const os_dma_heap_desc *hd = &topo->heaps[i];
      planned_heap *dst;

      if (hd->name == NULL || hd->name[0] == '\0' || hd->master_mask == 0ULL)
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }

      for (j = 0u; j < plan_count; j++)
        {
          if (os_typed_ascii_ieq(plan[j].name, hd->name))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }

      dst = &plan[plan_count];
      dst->name = hd->name;
      dst->master_mask = hd->master_mask;
      dst->preference = hd->preference;
      dst->use_krn_heap = hd->use_krn_heap;

      if (hd->use_krn_heap)
        {
          if (saw_krn_heap)
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
          saw_krn_heap = true;
          dst->is_external = true;

          if (hd->cpu_base != 0u || hd->size != 0u)
            {
              const os_memory_window *w;
              uintptr_t expected_dma;
              if (hd->cpu_base == 0u || hd->size < 64u ||
                  hd->cpu_base > UINTPTR_MAX - (hd->size - 1u))
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }

              w = os_dma_priv_find_window_in_array(topo->windows, topo->window_count,
                                       hd->cpu_base, hd->size);
              if (w == NULL ||
                  (w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
                  !os_dma_priv_validate_cache_ops_for_policy(topo->cache_ops, w->cache_policy))
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }

              expected_dma = w->dma_base + (hd->cpu_base - w->cpu_base);
              if (hd->dma_base != 0u && hd->dma_base != expected_dma)
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }

              for (j = 0u; j < plan_count; j++)
                {
                  if (os_dma_priv_ranges_overlap(plan[j].cpu_base, plan[j].size,
                                     hd->cpu_base, hd->size))
                    {
                      return dma_res(OS_CONFIG_CONFLICT);
                    }
                }

              dst->cpu_base = hd->cpu_base;
              dst->dma_base = expected_dma;
              dst->size = hd->size;
              dst->cache_policy = w->cache_policy;
              dst->cache_line_bytes = w->cache_line_bytes;
            }
          else
            {
              dst->cpu_base = 0u;
              dst->dma_base = 0u;
              dst->size = 0u;
              dst->cache_policy = OS_CACHE_POLICY_NONE;
              dst->cache_line_bytes = 0u;
            }
        }
      else
        {
          const os_memory_window *w;
          uintptr_t expected_dma;
          if (hd->cpu_base == 0u || hd->size < 64u ||
              hd->cpu_base > UINTPTR_MAX - (hd->size - 1u))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }

          w = os_dma_priv_find_window_in_array(topo->windows, topo->window_count,
                                   hd->cpu_base, hd->size);
          if (w == NULL ||
              (w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
              (w->master_mask & hd->master_mask) != hd->master_mask ||
              !os_dma_priv_validate_cache_ops_for_policy(topo->cache_ops, w->cache_policy))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }

          expected_dma = w->dma_base + (hd->cpu_base - w->cpu_base);
          if (hd->dma_base != 0u && hd->dma_base != expected_dma)
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }

          for (j = 0u; j < plan_count; j++)
            {
              if (os_dma_priv_ranges_overlap(plan[j].cpu_base, plan[j].size,
                                 hd->cpu_base, hd->size))
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
            }

          dst->is_external = false;
          dst->cpu_base = hd->cpu_base;
          dst->dma_base = expected_dma;
          dst->size = hd->size;
          dst->cache_policy = w->cache_policy;
          dst->cache_line_bytes = w->cache_line_bytes;
        }

      plan_count++;
    }

  *out_plan_count = plan_count;
  return OS_RESULT_OK;
}

static bool plan_needs_backend_init(const planned_heap *p)
{
  if (p->matched_slot != NULL)
    {
      return false;
    }
#ifdef __NuttX__
  if (p->use_krn_heap)
    {
      return false;
    }
#else
  if (p->use_krn_heap && p->cpu_base == 0u)
    {
      return false;
    }
#endif
  return p->size > 0u;
}

static void cleanup_created_plan_slots(planned_heap *plan, uint32_t limit)
{
  uint32_t i;

  if (plan == NULL)
    {
      return;
    }

  for (i = 0u; i < limit; i++)
    {
      if (plan[i].created_slot != NULL)
        {
          if (!plan[i].is_external)
            {
              os_dma_priv_backend_destroy(&plan[i].created_slot->backend);
            }
          dma_meta_free(plan[i].created_slot);
          plan[i].created_slot = NULL;
        }
    }
}

os_result os_dma_set_memory_topology(const os_memory_topology *topo)
{
  planned_heap *plan = NULL;
  os_memory_window *new_windows = NULL;
  os_memory_window *old_windows = NULL;
  dma_heap_slot *retire_head = NULL;
  dma_heap_slot *h;
  uint32_t plan_count = 0u;
  size_t wins_bytes;
  size_t names_bytes;
  char *names_base;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (topo == NULL || topo->windows == NULL || topo->window_count == 0u ||
      (topo->heap_count > 0u && topo->heaps == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if ((size_t)topo->window_count > SIZE_MAX / sizeof(os_memory_window))
    {
      return dma_res(OS_NO_MEMORY);
    }

  wins_bytes = (size_t)topo->window_count * sizeof(os_memory_window);
  names_bytes = 0u;
  for (i = 0u; i < topo->window_count; i++)
    {
      size_t len;
      if (topo->windows[i].name == NULL || topo->windows[i].name[0] == '\0')
        {
          return dma_res(OS_INVALID_ARGUMENT);
        }
      len = strlen(topo->windows[i].name);
      if (len >= SIZE_MAX - names_bytes)
        {
          return dma_res(OS_NO_MEMORY);
        }
      names_bytes += len + 1u;
    }

  if (names_bytes > SIZE_MAX - wins_bytes)
    {
      return dma_res(OS_NO_MEMORY);
    }

  if ((size_t)topo->heap_count > SIZE_MAX / sizeof(planned_heap))
    {
      return dma_res(OS_NO_MEMORY);
    }

  /* Serialize topology updates and reject if any mapping or heap op is live */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating || g_os_dma_active_mappings > 0u ||
      os_dma_priv_any_heap_op_active_locked())
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_BUSY);
    }
  g_os_dma_topology_updating = true;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Allocate temporary planning array outside g_os_dma_lock */
  if (topo->heap_count > 0u)
    {
      plan = (planned_heap *)dma_meta_zalloc(
          (size_t)topo->heap_count * sizeof(planned_heap));
      if (plan == NULL)
        {
          os_dma_priv_finish_topology_update_unlock();
          return dma_res(OS_NO_MEMORY);
        }
    }

  res = build_topology_plan(topo, plan, &plan_count);
  if (res.code != OS_OK)
    {
      dma_meta_free(plan);
      os_dma_priv_finish_topology_update_unlock();
      return res;
    }

  /* Pre-allocate compact window table + exact-length packed name blob outside lock */
  new_windows = (os_memory_window *)dma_meta_zalloc(wins_bytes + names_bytes);
  if (new_windows == NULL)
    {
      dma_meta_free(plan);
      os_dma_priv_finish_topology_update_unlock();
      return dma_res(OS_NO_MEMORY);
    }

  names_base = (char *)((uint8_t *)new_windows + wins_bytes);
  for (i = 0u; i < topo->window_count; i++)
    {
      size_t len = strlen(topo->windows[i].name);
      new_windows[i] = topo->windows[i];
      memcpy(names_base, topo->windows[i].name, len + 1u);
      new_windows[i].name = names_base;
      names_base += len + 1u;
    }

  /* Phase 1: Match existing heaps in-place (preserving live nodes & names) */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_active_mappings > 0u || os_dma_priv_any_heap_op_active_locked())
    {
      g_os_dma_topology_updating = false;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      dma_meta_free(new_windows);
      dma_meta_free(plan);
      return dma_res(OS_BUSY);
    }

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      h->marked_keep = false;
    }

  for (i = 0u; i < plan_count; i++)
    {
      plan[i].matched_slot = NULL;
      plan[i].created_slot = NULL;
      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (!h->active || h->marked_keep)
            {
              continue;
            }
          if (h->use_krn_heap == plan[i].use_krn_heap &&
              h->cpu_base == plan[i].cpu_base &&
              h->size == plan[i].size &&
              os_typed_ascii_ieq(h->name, plan[i].name))
            {
              plan[i].matched_slot = h;
              h->marked_keep = true;
              break;
            }
        }
    }

  /* Verify no removed heap has live allocations or in-flight ops */
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep &&
          (h->alloc_count > 0u || h->active_ops > 0u))
        {
          g_os_dma_topology_updating = false;
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          return dma_res(OS_BUSY);
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Phase 2A: Pre-allocate ALL new heap slot structs OUTSIDE g_os_dma_lock
   * before retiring or initializing any overlapping physical RAM.
   */
  for (i = 0u; i < plan_count; i++)
    {
      dma_heap_slot *node;

      if (plan[i].matched_slot != NULL)
        {
          continue;
        }

      node = os_dma_priv_alloc_heap_slot_with_name(plan[i].name);
      if (node == NULL)
        {
          cleanup_created_plan_slots(plan, i);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          os_dma_priv_finish_topology_update_unlock();
          return dma_res(OS_NO_MEMORY);
        }

#ifdef __NuttX__
      if (plan[i].use_krn_heap)
        {
          node->backend.mm_heap = KRN_HEAP;
          node->backend.heap_owner = NULL;
        }
#endif
      plan[i].created_slot = node;
    }

  /* Phase 2B: Re-verify zero live allocations/ops on unmatched heaps, then
   * retire, destroy, and unlink any unmatched active non-KRN heap whose
   * physical RAM overlaps a new plan[i] strictly BEFORE calling
   * os_dma_priv_backend_init() on the overlapping new heap.
   */
  {
    dma_heap_slot *pre_retire_head = NULL;

    flags = spin_lock_irqsave(&g_os_dma_lock);
    if (g_os_dma_active_mappings > 0u || os_dma_priv_any_heap_op_active_locked())
      {
        g_os_dma_topology_updating = false;
        spin_unlock_irqrestore(&g_os_dma_lock, flags);
        cleanup_created_plan_slots(plan, plan_count);
        dma_meta_free(new_windows);
        dma_meta_free(plan);
        return dma_res(OS_BUSY);
      }

    for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
      {
        if (h->active && !h->marked_keep &&
            (h->alloc_count > 0u || h->active_ops > 0u))
          {
            g_os_dma_topology_updating = false;
            spin_unlock_irqrestore(&g_os_dma_lock, flags);
            cleanup_created_plan_slots(plan, plan_count);
            dma_meta_free(new_windows);
            dma_meta_free(plan);
            return dma_res(OS_BUSY);
          }
      }

    for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
      {
        bool overlaps_new = false;

        if (!h->active || h->marked_keep || h->use_krn_heap ||
            h->is_external || h->size == 0u)
          {
            continue;
          }

        for (i = 0u; i < plan_count; i++)
          {
            if (plan_needs_backend_init(&plan[i]) &&
                os_dma_priv_ranges_overlap(h->cpu_base, h->size,
                                           plan[i].cpu_base, plan[i].size))
              {
                overlaps_new = true;
                break;
              }
          }

        if (overlaps_new)
          {
            h->active = false;
            h->generation++;
            h->retiring = true;
            h->retire_next = pre_retire_head;
            pre_retire_head = h;
            if (g_os_dma_heap_count > 0u)
              {
                g_os_dma_heap_count--;
              }
          }
      }
    spin_unlock_irqrestore(&g_os_dma_lock, flags);

    if (pre_retire_head != NULL)
      {
        os_dma_priv_destroy_retired_list(pre_retire_head);

        flags = spin_lock_irqsave(&g_os_dma_lock);
        os_dma_priv_unlink_retiring_heaps_locked();
        spin_unlock_irqrestore(&g_os_dma_lock, flags);

        os_dma_priv_free_retired_nodes(pre_retire_head);
        pre_retire_head = NULL;
      }
  }

  /* Phase 2C: Initialize new heap backends OUTSIDE g_os_dma_lock */
  for (i = 0u; i < plan_count; i++)
    {
      dma_heap_slot *node = plan[i].created_slot;

      if (!plan_needs_backend_init(&plan[i]))
        {
          continue;
        }

      if (!os_dma_priv_backend_init(node->name,
                                    plan[i].cpu_base,
                                    plan[i].size,
                                    &node->backend))
        {
          cleanup_created_plan_slots(plan, plan_count);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          os_dma_priv_finish_topology_update_unlock();
          return dma_res(OS_NO_MEMORY);
        }
    }

  /* Phase 3: Atomically commit new windows[] + heap linked list under lock */
  flags = spin_lock_irqsave(&g_os_dma_lock);

  if (g_os_dma_active_mappings > 0u || os_dma_priv_any_heap_op_active_locked())
    {
      g_os_dma_topology_updating = false;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      cleanup_created_plan_slots(plan, plan_count);
      dma_meta_free(new_windows);
      dma_meta_free(plan);
      return dma_res(OS_BUSY);
    }

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep && h->alloc_count > 0u)
        {
          g_os_dma_topology_updating = false;
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          cleanup_created_plan_slots(plan, plan_count);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          return dma_res(OS_BUSY);
        }
    }

  /* Atomically swap dynamic window table */
  old_windows = g_os_dma_windows;
  g_os_dma_windows = new_windows;
  g_os_dma_window_count = topo->window_count;
  new_windows = NULL;

  /* Deactivate removed nodes while keeping their name buffers intact until
   * os_dma_priv_backend_destroy() finishes outside g_os_dma_lock.
   */
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep)
        {
          h->active = false;
          h->generation++;
          h->retiring = true;
          h->retire_next = retire_head;
          retire_head = h;
        }
    }

  /* Refresh kept nodes in-place and append newly created nodes to list tail */
  {
    dma_heap_slot **tail_pp = &g_os_dma_heaps_head;
    while (*tail_pp != NULL)
      {
        tail_pp = &(*tail_pp)->next;
      }

    for (i = 0u; i < plan_count; i++)
      {
        if (plan[i].matched_slot != NULL)
          {
            /* Keep name and backend untouched so mm_procfs.name never mutates */
            dma_heap_slot *dst = plan[i].matched_slot;
            dst->dma_base = plan[i].dma_base;
            dst->master_mask = plan[i].master_mask;
            dst->cache_policy = plan[i].cache_policy;
            dst->cache_line_bytes = plan[i].cache_line_bytes;
            dst->preference = plan[i].preference;
          }
        else
          {
            dma_heap_slot *dst = plan[i].created_slot;
            dst->cpu_base = plan[i].cpu_base;
            dst->dma_base = plan[i].dma_base;
            dst->size = plan[i].size;
            dst->master_mask = plan[i].master_mask;
            dst->alloc_count = 0u;
            dst->active_ops = 0u;
            dst->generation = 1u;
            dst->cache_line_bytes = plan[i].cache_line_bytes;
            dst->cache_policy = plan[i].cache_policy;
            dst->preference = plan[i].preference;
            dst->use_krn_heap = plan[i].use_krn_heap;
            dst->is_external = plan[i].is_external;
            dst->marked_keep = false;
            dst->retiring = false;
            dst->retire_next = NULL;
            dst->next = NULL;
#ifndef __NuttX__
            spin_lock_init(&dst->heap_lock);
#endif
            dst->active = true;
            *tail_pp = dst;
            tail_pp = &dst->next;
            plan[i].created_slot = NULL;
          }
      }
  }

  g_os_dma_heap_count = plan_count;

  g_os_dma_cache_ops = topo->cache_ops;
  g_os_dma_topology_copy.windows = g_os_dma_windows;
  g_os_dma_topology_copy.window_count = g_os_dma_window_count;
  g_os_dma_topology_copy.cache_ops = g_os_dma_cache_ops;
  g_os_dma_topology_copy.heaps = NULL;
  g_os_dma_topology_copy.heap_count = 0u;
  g_os_dma_has_topology = true;
  if (retire_head == NULL)
    {
      g_os_dma_topology_updating = false;
    }

  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Free planning array and superseded window buffer outside lock */
  dma_meta_free(plan);
  dma_meta_free(old_windows);

  /* Phase 4 + 5: Destroy removed backends OUTSIDE lock, then unlink & free */
  if (retire_head != NULL)
    {
      os_dma_priv_destroy_retired_list(retire_head);

      flags = spin_lock_irqsave(&g_os_dma_lock);
      os_dma_priv_unlink_retiring_heaps_locked();
      g_os_dma_topology_updating = false;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

      os_dma_priv_free_retired_nodes(retire_head);
    }

  return OS_RESULT_OK;
}

const os_memory_topology *os_dma_get_memory_topology(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  const os_memory_topology *t = g_os_dma_has_topology ? &g_os_dma_topology_copy : NULL;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return t;
}

uint32_t os_dma_cache_line_bytes(void)
{
  irqstate_t flags;
  uint32_t max_line = 0u;
  uint32_t i;

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_has_topology && g_os_dma_windows != NULL)
    {
      for (i = 0u; i < g_os_dma_window_count; i++)
        {
          if (g_os_dma_windows[i].cache_policy != OS_CACHE_POLICY_NONE &&
              g_os_dma_windows[i].cache_line_bytes > max_line)
            {
              max_line = g_os_dma_windows[i].cache_line_bytes;
            }
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  return max_line > 0u ? max_line : 1u;
}

os_result os_dma_update_window_policy(uintptr_t cpu_base,
                                      size_t size,
                                      uint8_t access,
                                      uint8_t cache_policy,
                                      uint16_t cache_line_bytes)
{
  irqstate_t flags;
  dma_heap_slot *h;
  bool found = false;
  uint32_t i;

  if (!os_dma_priv_validate_window_policy_fields(cpu_base, size, access,
                                     cache_policy, cache_line_bytes))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_UNAVAILABLE);
    }

  if (g_os_dma_topology_updating)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_BUSY);
    }

  if (!os_dma_priv_validate_cache_ops_for_policy(g_os_dma_cache_ops, cache_policy))
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  for (i = 0u; i < g_os_dma_window_count; i++)
    {
      if (g_os_dma_windows[i].cpu_base == cpu_base && g_os_dma_windows[i].size == size)
        {
          found = true;
          g_os_dma_windows[i].access = access;
          g_os_dma_windows[i].cache_policy = cache_policy;
          g_os_dma_windows[i].cache_line_bytes = cache_line_bytes;
          break;
        }
    }

  if (!found)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  /* Refresh any already-mounted heap residing inside this window (never
   * implicitly creates heaps; heap lifecycle belongs strictly to heaps[] /
   * os_dma_register_heap()).
   */
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active || h->size == 0u)
        {
          continue;
        }
      if (h->cpu_base >= cpu_base && h->size <= size &&
          (h->cpu_base - cpu_base) <= (size - h->size))
        {
          h->cache_policy = cache_policy;
          h->cache_line_bytes = cache_line_bytes;
        }
    }

  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_resolve_range(uint8_t master_id,
                               uintptr_t cpu_addr,
                               size_t len,
                               uint8_t req_access,
                               uintptr_t *out_dma_addr)
{
  os_memory_window win;
  bool has_topo = false;

  if (out_dma_addr != NULL)
    {
      *out_dma_addr = 0u;
    }

  if (master_id >= 64u || len == 0u ||
      (req_access & ~OS_DMA_VALID_ACCESS_MASK) != 0u ||
      cpu_addr > UINTPTR_MAX - (len - 1u))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(&win, 0, sizeof(win));
  if (!os_dma_priv_lookup_live_window_snapshot(cpu_addr, len, &win, NULL, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if ((win.access & req_access) != req_access)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  if (master_id != OS_DMA_MASTER_CPU)
    {
      uint64_t master_bit = UINT64_C(1) << master_id;
      if ((win.master_mask & master_bit) == 0ULL)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
    }

  if (out_dma_addr != NULL)
    {
      *out_dma_addr = win.dma_base + (cpu_addr - win.cpu_base);
    }

  return OS_RESULT_OK;
}

os_result os_dma_check_cpu_access(uintptr_t addr,
                                  size_t len,
                                  uint8_t req_access)
{
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  uintptr_t last;
  uint32_t i;
  irqstate_t flags;

  if (len == 0u || req_access == 0u)
    {
      return OS_RESULT_OK;
    }

  if ((req_access & ~OS_DMA_VALID_ACCESS_MASK) != 0u)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (addr > UINTPTR_MAX - (len - 1u))
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  last = addr + (len - 1u);

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_has_topology && g_os_dma_windows != NULL && g_os_dma_window_count > 0u)
    {
      for (i = 0u; i < g_os_dma_window_count; i++)
        {
          const os_memory_window *w = &g_os_dma_windows[i];
          uintptr_t w_last;

          if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
            {
              continue;
            }
          w_last = w->cpu_base + (w->size - 1u);
          if (addr <= w_last && w->cpu_base <= last &&
              (w->access & req_access) != req_access)
            {
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
              return dma_res(OS_PERMISSION_DENIED);
            }
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  windows = os_platform_memory_windows(&window_count);
  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < window_count; i++)
    {
      const os_memory_window *w = &windows[i];
      uintptr_t w_last;

      if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
        {
          continue;
        }
      w_last = w->cpu_base + (w->size - 1u);
      if (addr <= w_last && w->cpu_base <= last &&
          (w->access & req_access) != req_access)
        {
          return dma_res(OS_PERMISSION_DENIED);
        }
    }

  return OS_RESULT_OK;
}

static uint32_t dma_crc32_ieee_volatile(const volatile uint8_t *data, size_t len)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint8_t chunk[32];
  size_t off = 0u;

  while (off < len)
    {
      size_t n = (len - off) > sizeof(chunk) ? sizeof(chunk) : (len - off);
      size_t i;

      for (i = 0u; i < n; i++)
        {
          chunk[i] = data[off + i];
        }

      crc = os_typed_crc32_ieee_update(crc, chunk, n);
      off += n;
    }

  return crc ^ UINT32_C(0xFFFFFFFF);
}

os_result os_dma_validate_onchip_heap_table(
    const os_onchip_heap_table_header *hdr)
{
  const volatile os_onchip_heap_table_header *vh;
  const volatile os_onchip_heap_entry *entries;
  const volatile uint8_t *raw;
  uint32_t magic;
  uint32_t version;
  uint32_t stored_crc;
  uint32_t capacity;
  uint32_t count;
  uint32_t reserved;
  uint32_t calc_crc;
  size_t crc_span;
  uint32_t i;
  uint32_t j;

  _Static_assert(offsetof(os_onchip_heap_table_header, capacity) == 12u,
                 "os_onchip_heap_table_header.capacity offset must be 12");
  _Static_assert(sizeof(os_onchip_heap_table_header) == 24u,
                 "os_onchip_heap_table_header size must be 24 bytes");

  if (hdr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

#if defined(__GNUC__) || defined(__clang__)
  /* Compiler optimization barrier prevents -flto / IPA constant folding of
   * g_os_onchip_heaps whose bytes are patched in-place after linking.
   */
  __asm__ volatile("" : "+r"(hdr) : : "memory");
#endif

  vh = (const volatile os_onchip_heap_table_header *)hdr;
  magic = vh->magic;
  version = vh->version;
  stored_crc = vh->crc32;
  capacity = vh->capacity;
  count = vh->count;
  reserved = vh->reserved;

  if (magic != OS_ONCHIP_HEAP_TABLE_MAGIC ||
      version != OS_ONCHIP_HEAP_TABLE_VERSION ||
      capacity == 0u ||
      (size_t)capacity >
      (SIZE_MAX - sizeof(os_onchip_heap_table_header)) /
      sizeof(os_onchip_heap_entry) ||
      count > capacity ||
      reserved != 0u)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  crc_span = (sizeof(os_onchip_heap_table_header) - 12u) +
             (size_t)capacity * sizeof(os_onchip_heap_entry);
  raw = (const volatile uint8_t *)vh;
  calc_crc = dma_crc32_ieee_volatile(raw + 12u, crc_span);
  if (calc_crc != stored_crc)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  entries = (const volatile os_onchip_heap_entry *)(uintptr_t)(
      raw + sizeof(os_onchip_heap_table_header));
  for (i = 0u; i < count; i++)
    {
      const volatile os_onchip_heap_entry *ve = &entries[i];
      uint64_t cpu_base = ve->cpu_base;
      uint64_t dma_base = ve->dma_base;
      uint64_t size = ve->size;
      uint64_t master_mask = ve->master_mask;

      if (cpu_base == 0ULL ||
          size < 64ULL ||
          master_mask == 0ULL ||
          size > (uint64_t)SIZE_MAX ||
          cpu_base > (uint64_t)UINTPTR_MAX ||
          (size - 1ULL) > (uint64_t)UINTPTR_MAX - cpu_base ||
          dma_base > (uint64_t)UINTPTR_MAX ||
          (dma_base != 0ULL &&
           (size - 1ULL) > (uint64_t)UINTPTR_MAX - dma_base))
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }

      {
        uint32_t r;
        for (r = 0u; r < 7u; r++)
          {
            if (ve->reserved[r] != 0u)
              {
                return dma_res(OS_CONFIG_CONFLICT);
              }
          }
      }

      for (j = 0u; j < i; j++)
        {
          const volatile os_onchip_heap_entry *vp = &entries[j];
          uint64_t prev_cpu = vp->cpu_base;
          uint64_t prev_size = vp->size;

          if (os_dma_priv_ranges_overlap((uintptr_t)cpu_base, (size_t)size,
                             (uintptr_t)prev_cpu, (size_t)prev_size))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }
    }

  return OS_RESULT_OK;
}

static dma_heap_slot *alloc_heap_slot_with_derived_name(
    const char *base_name,
    uint32_t frag_idx)
{
  size_t base_len;
  size_t suffix_len = 0u;
  char suffix[16];
  dma_heap_slot *node;

  if (base_name == NULL || base_name[0] == '\0')
    {
      return NULL;
    }

  base_len = strlen(base_name);
  if (frag_idx > 0u)
    {
      int n = snprintf(suffix, sizeof(suffix), "_%u", (unsigned int)frag_idx);
      if (n <= 0 || (size_t)n >= sizeof(suffix))
        {
          return NULL;
        }
      suffix_len = (size_t)n;
    }

  if (base_len > SIZE_MAX - sizeof(dma_heap_slot) - 1u ||
      suffix_len > SIZE_MAX - sizeof(dma_heap_slot) - 1u - base_len)
    {
      return NULL;
    }

  node = (dma_heap_slot *)dma_meta_zalloc(sizeof(dma_heap_slot) +
                                          base_len + suffix_len + 1u);
  if (node == NULL)
    {
      return NULL;
    }

  memcpy(node->name, base_name, base_len);
  if (suffix_len > 0u)
    {
      memcpy(node->name + base_len, suffix, suffix_len);
    }
  node->name[base_len + suffix_len] = '\0';
  return node;
}

os_result os_dma_apply_onchip_heaps(
    const os_onchip_heap_table_header *hdr)
{
  const volatile os_onchip_heap_table_header *vh;
  const volatile os_onchip_heap_entry *entries;
  const volatile uint8_t *raw;
  uint32_t count;
  uint32_t win_count;
  uint32_t *frag_counts = NULL;
  dma_heap_slot **nodes = NULL;
  uint32_t allocated = 0u;
  uint32_t inited = 0u;
  irqstate_t flags;
  os_result res;
  uint32_t i;
  uint32_t j;

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  res = os_dma_validate_onchip_heap_table(hdr);
  if (res.code != OS_OK)
    {
      return res;
    }

#if defined(__GNUC__) || defined(__clang__)
  __asm__ volatile("" : "+r"(hdr) : : "memory");
#endif

  vh = (const volatile os_onchip_heap_table_header *)hdr;
  count = vh->count;

  /* Phase 1 (under g_os_dma_lock): pin topology & heap list via g_os_dma_topology_updating */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_UNAVAILABLE);
    }
  if (g_os_dma_topology_updating)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_BUSY);
    }
  if (count == 0u)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return OS_RESULT_OK;
    }
  if (g_os_dma_window_count == 0u)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (count > UINT32_MAX - g_os_dma_heap_count)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NO_MEMORY);
    }
  g_os_dma_topology_updating = true;
  win_count = g_os_dma_window_count;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Phase 2 (outside g_os_dma_lock, with g_os_dma_topology_updating == true):
   * validate ALL entries, allocate unpublished FAM nodes, and init backends.
   */
  if ((size_t)win_count > SIZE_MAX / sizeof(uint32_t) ||
      (size_t)count > SIZE_MAX / sizeof(dma_heap_slot *))
    {
      res = dma_res(OS_NO_MEMORY);
      goto fail;
    }

  frag_counts = (uint32_t *)dma_meta_zalloc((size_t)win_count *
                                            sizeof(uint32_t));
  if (frag_counts == NULL)
    {
      res = dma_res(OS_NO_MEMORY);
      goto fail;
    }

  nodes = (dma_heap_slot **)dma_meta_zalloc((size_t)count *
                                            sizeof(dma_heap_slot *));
  if (nodes == NULL)
    {
      res = dma_res(OS_NO_MEMORY);
      goto fail;
    }

  raw = (const volatile uint8_t *)vh;
  entries = (const volatile os_onchip_heap_entry *)(uintptr_t)(
      raw + sizeof(os_onchip_heap_table_header));

  for (i = 0u; i < count; i++)
    {
      const volatile os_onchip_heap_entry *ve = &entries[i];
      uintptr_t cpu_base = (uintptr_t)ve->cpu_base;
      uintptr_t dma_base = (uintptr_t)ve->dma_base;
      size_t size = (size_t)ve->size;
      uint64_t master_mask = ve->master_mask;
      uint8_t preference = ve->preference;
      const os_memory_window *w = NULL;
      uint32_t win_idx = UINT32_MAX;
      uintptr_t expected_dma;
      dma_heap_slot *node;
      const dma_heap_slot *h;
      uint32_t k;

      for (k = 0u; k < win_count; k++)
        {
          const os_memory_window *cand = &g_os_dma_windows[k];
          if (cpu_base >= cand->cpu_base && size <= cand->size &&
              (cpu_base - cand->cpu_base) <= (cand->size - size))
            {
              w = cand;
              win_idx = k;
              break;
            }
        }

      if (w == NULL || w->name == NULL || w->name[0] == '\0')
        {
          res = dma_res(OS_CONFIG_CONFLICT);
          goto fail;
        }

      if ((w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
        {
          res = dma_res(OS_PERMISSION_DENIED);
          goto fail;
        }

      if ((master_mask & ~w->master_mask) != 0ULL ||
          !os_dma_priv_validate_cache_ops_for_policy(g_os_dma_cache_ops, w->cache_policy))
        {
          res = dma_res(OS_CONFIG_CONFLICT);
          goto fail;
        }

      expected_dma = w->dma_base + (cpu_base - w->cpu_base);
      if (dma_base != 0u && dma_base != expected_dma)
        {
          res = dma_res(OS_CONFIG_CONFLICT);
          goto fail;
        }

      node = alloc_heap_slot_with_derived_name(w->name, frag_counts[win_idx]);
      if (node == NULL)
        {
          res = dma_res(OS_NO_MEMORY);
          goto fail;
        }
      frag_counts[win_idx]++;

      node->cpu_base = cpu_base;
      node->dma_base = expected_dma;
      node->size = size;
      node->master_mask = master_mask;
      node->cache_line_bytes = w->cache_line_bytes;
      node->cache_policy = w->cache_policy;
      node->preference = preference;
      node->use_krn_heap = false;
      node->is_external = false;
      node->active = false;

      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (!h->active)
            {
              continue;
            }
          if (os_typed_ascii_ieq(h->name, node->name) ||
              (h->size > 0u &&
               os_dma_priv_ranges_overlap(h->cpu_base, h->size,
                              node->cpu_base, node->size)))
            {
              dma_meta_free(node);
              res = dma_res(OS_CONFIG_CONFLICT);
              goto fail;
            }
        }

      for (j = 0u; j < allocated; j++)
        {
          if (os_typed_ascii_ieq(nodes[j]->name, node->name) ||
              os_dma_priv_ranges_overlap(nodes[j]->cpu_base, nodes[j]->size,
                             node->cpu_base, node->size))
            {
              dma_meta_free(node);
              res = dma_res(OS_CONFIG_CONFLICT);
              goto fail;
            }
        }

      nodes[allocated++] = node;
    }

  for (i = 0u; i < count; i++)
    {
      if (!os_dma_priv_backend_init(nodes[i]->name,
                            nodes[i]->cpu_base,
                            nodes[i]->size,
                            &nodes[i]->backend))
        {
          res = dma_res(OS_NO_MEMORY);
          goto fail;
        }
      inited++;
    }

  /* Phase 3 (under g_os_dma_lock): atomically publish all count nodes at once */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  {
    dma_heap_slot **tail_pp = &g_os_dma_heaps_head;
    while (*tail_pp != NULL)
      {
        tail_pp = &(*tail_pp)->next;
      }

    for (i = 0u; i < count; i++)
      {
        dma_heap_slot *node = nodes[i];
        node->alloc_count = 0u;
        node->active_ops = 0u;
        node->generation = 1u;
        node->marked_keep = false;
        node->retiring = false;
        node->retire_next = NULL;
        node->next = NULL;
#ifndef __NuttX__
        spin_lock_init(&node->heap_lock);
#endif
        node->active = true;
        *tail_pp = node;
        tail_pp = &node->next;
      }
  }

  g_os_dma_heap_count += count;
  g_os_dma_topology_updating = false;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  dma_meta_free(nodes);
  dma_meta_free(frag_counts);
  return OS_RESULT_OK;

fail:
  for (i = 0u; i < inited; i++)
    {
      os_dma_priv_backend_destroy(&nodes[i]->backend);
    }
  for (i = 0u; i < allocated; i++)
    {
      dma_meta_free(nodes[i]);
    }
  dma_meta_free(nodes);
  dma_meta_free(frag_counts);
  os_dma_priv_finish_topology_update_unlock();
  return res;
}
