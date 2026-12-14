#include <nuttx/config.h>
#include "dma_internal.h"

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
  bool overlaps_existing;
  bool backend_inited;
  dma_heap_slot *matched_slot;
  dma_heap_slot *created_slot;
} planned_heap;

spinlock_t g_os_dma_lock = SP_UNLOCKED;
os_memory_window *g_os_dma_windows;
uint32_t g_os_dma_window_count;
const os_cache_ops *g_os_dma_cache_ops;
bool g_os_dma_has_topology;
bool g_os_dma_topology_updating;
os_typed_wait_queue g_os_dma_topo_waiters = { NULL };

static uint64_t g_os_dma_topo_seq = 1u;
static dma_topo_view *g_os_dma_view;
static dma_topo_view *g_os_dma_retired_views;

static void dma_topo_bump_seq_locked(void)
{
  g_os_dma_topo_seq++;
  if (g_os_dma_topo_seq == 0ULL)
    {
      g_os_dma_topo_seq = 1u;
    }
}

uint64_t os_dma_priv_topo_seq_locked(void)
{
  return g_os_dma_topo_seq;
}

static bool dma_topology_is_updating_locked(os_typed_wait_queue *q,
                                            uintptr_t arg)
{
  (void)q;
  (void)arg;
  return g_os_dma_topology_updating;
}

static bool dma_window_has_overlapping_active_heap_locked(uintptr_t cpu_base,
                                                          size_t size)
{
  const dma_heap_slot *h;

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->use_krn_heap && h->size > 0u &&
          os_typed_spans_overlap(h->cpu_base, h->size, cpu_base, size))
        {
          return true;
        }
    }
  return false;
}

static dma_topo_view *dma_detach_view_locked(void)
{
  dma_topo_view *old_view = g_os_dma_view;

  g_os_dma_view = NULL;
  if (old_view != NULL && old_view->exposed)
    {
      /* Keep directly-exposed views alive so callers without a release API
       * never observe a dangling .windows or .name pointer.
       */
      old_view->retired_next = g_os_dma_retired_views;
      g_os_dma_retired_views = old_view;
      return NULL;
    }
  return old_view;
}

static os_result dma_alloc_topo_view(const os_memory_topology *topo,
                                     dma_topo_view **out_view)
{
  size_t wins_bytes;
  size_t names_bytes = 0u;
  size_t data_bytes;
  dma_topo_view *view;
  char *names_dst;
  uint32_t i;

  *out_view = NULL;
  if ((size_t)topo->window_count > SIZE_MAX / sizeof(os_memory_window))
    {
      return dma_res(OS_NO_MEMORY);
    }

  wins_bytes = (size_t)topo->window_count * sizeof(os_memory_window);
  for (i = 0u; i < topo->window_count; i++)
    {
      const char *nm = topo->windows[i].name;
      size_t len;

      if (nm == NULL || nm[0] == '\0')
        {
          return dma_res(OS_INVALID_ARGUMENT);
        }
      len = strlen(nm);
      if (len >= SIZE_MAX - names_bytes)
        {
          return dma_res(OS_NO_MEMORY);
        }
      names_bytes += len + 1u;
    }

  if (names_bytes > SIZE_MAX - wins_bytes ||
      (wins_bytes + names_bytes) > SIZE_MAX - sizeof(dma_topo_view))
    {
      return dma_res(OS_NO_MEMORY);
    }

  data_bytes = wins_bytes + names_bytes;
  view = (dma_topo_view *)os_typed_zalloc(sizeof(dma_topo_view) + data_bytes);
  if (view == NULL)
    {
      return dma_res(OS_NO_MEMORY);
    }

  names_dst = (char *)((uint8_t *)view->windows + wins_bytes);
  for (i = 0u; i < topo->window_count; i++)
    {
      size_t len = strlen(topo->windows[i].name);
      view->windows[i] = topo->windows[i];
      memcpy(names_dst, topo->windows[i].name, len + 1u);
      view->windows[i].name = names_dst;
      names_dst += len + 1u;
    }

  view->topo.windows = view->windows;
  view->topo.window_count = topo->window_count;
  view->topo.cache_ops = topo->cache_ops;
  *out_view = view;
  return OS_RESULT_OK;
}

const os_memory_window *os_dma_priv_find_window_in_array(
    const os_memory_window *windows, uint32_t window_count,
    uintptr_t addr, size_t len)
{
  uint32_t i;

  if (windows == NULL || window_count == 0u || len == 0u ||
      addr > UINTPTR_MAX - (len - 1u))
    {
      return NULL;
    }

  for (i = 0u; i < window_count; i++)
    {
      if (os_dma_priv_span_in_window(&windows[i], addr, len))
        {
          return &windows[i];
        }
    }
  return NULL;
}

bool os_dma_priv_lookup_live_window_snapshot(
    uintptr_t addr, size_t len, os_memory_window *out_copy,
    const os_cache_ops **out_cache_ops, bool *out_has_topo,
    uint64_t *out_topo_seq)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  const os_memory_window *w = NULL;

  if (out_has_topo != NULL)
    {
      *out_has_topo = g_os_dma_has_topology;
    }
  if (out_topo_seq != NULL)
    {
      *out_topo_seq = g_os_dma_has_topology ? g_os_dma_topo_seq : 0ULL;
    }
  if (out_cache_ops != NULL)
    {
      *out_cache_ops = g_os_dma_has_topology ? g_os_dma_cache_ops : NULL;
    }
  if (g_os_dma_has_topology)
    {
      w = os_dma_priv_find_window_in_array(g_os_dma_windows,
                                           g_os_dma_window_count, addr, len);
      if (w != NULL && out_copy != NULL)
        {
          *out_copy = *w;
          out_copy->name = NULL;
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return w != NULL;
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
  return cache_policy != OS_CACHE_POLICY_WRITE_BACK ||
         cache_ops->clean != NULL || cache_ops->clean_invalidate != NULL;
}

os_result os_dma_priv_validate_heap_window(
    const os_memory_window *windows, uint32_t window_count,
    const os_cache_ops *cache_ops, uintptr_t cpu_base, uintptr_t dma_base,
    size_t size, uint64_t master_mask, bool check_master_mask,
    uint16_t ro_err_code, const os_memory_window **out_win,
    uint32_t *out_win_idx, uintptr_t *out_expected_dma)
{
  const os_memory_window *w;
  uintptr_t expected_dma;

  if (cpu_base == 0u || size < DMA_MIN_HEAP_BYTES ||
      cpu_base > UINTPTR_MAX - (size - 1u) ||
      (dma_base != 0u && dma_base > UINTPTR_MAX - (size - 1u)))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  w = os_dma_priv_find_window_in_array(windows, window_count, cpu_base, size);
  if (w == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if ((w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
    {
      return dma_res(ro_err_code);
    }
  if ((check_master_mask && (w->master_mask & master_mask) != master_mask) ||
      !os_dma_priv_validate_cache_ops_for_policy(cache_ops, w->cache_policy))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  expected_dma = w->dma_base + (cpu_base - w->cpu_base);
  if (dma_base != 0u && dma_base != expected_dma)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (out_win != NULL)
    {
      *out_win = w;
    }
  if (out_win_idx != NULL)
    {
      *out_win_idx = (uint32_t)(w - windows);
    }
  if (out_expected_dma != NULL)
    {
      *out_expected_dma = expected_dma;
    }
  return OS_RESULT_OK;
}

bool os_dma_priv_cache_align_range(uintptr_t addr, size_t len, uint16_t line,
                                   uintptr_t *out_start, size_t *out_len)
{
  uintptr_t mask;
  uintptr_t start;
  uintptr_t end;

  if (len == 0u || !os_dma_priv_is_pow2_u32(line) ||
      out_start == NULL || out_len == NULL)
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

os_result os_dma_priv_cache_clean(const os_cache_ops *ops,
                                  uintptr_t addr, size_t len)
{
  if (ops == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (ops->clean != NULL)
    {
      ops->clean(addr, len);
      return OS_RESULT_OK;
    }
  if (ops->clean_invalidate != NULL)
    {
      ops->clean_invalidate(addr, len);
      return OS_RESULT_OK;
    }
  return dma_res(OS_CONFIG_CONFLICT);
}

os_result os_dma_priv_cache_clean_invalidate(const os_cache_ops *ops,
                                             uint8_t policy,
                                             uintptr_t addr, size_t len)
{
  if (policy == OS_CACHE_POLICY_NONE || len == 0u)
    {
      return OS_RESULT_OK;
    }
  if (ops == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (policy == OS_CACHE_POLICY_WRITE_BACK)
    {
      if (ops->clean_invalidate != NULL)
        {
          ops->clean_invalidate(addr, len);
          return OS_RESULT_OK;
        }
      if (ops->clean != NULL && ops->invalidate != NULL)
        {
          ops->clean(addr, len);
          ops->invalidate(addr, len);
          return OS_RESULT_OK;
        }
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (ops->invalidate == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  ops->invalidate(addr, len);
  return OS_RESULT_OK;
}

os_result os_dma_priv_cache_clean_invalidate_span(
    const os_cache_ops *cache_ops, const os_memory_window *win,
    uintptr_t addr, size_t len)
{
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (win == NULL || win->cache_policy == OS_CACHE_POLICY_NONE || len == 0u)
    {
      return OS_RESULT_OK;
    }
  if (!os_dma_priv_cache_align_range(addr, len, win->cache_line_bytes,
                                     &c_start, &c_len))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  return os_dma_priv_cache_clean_invalidate(cache_ops, win->cache_policy,
                                            c_start, c_len);
}

os_typed_waiter *os_dma_priv_clear_topology_updating_locked(void)
{
  g_os_dma_topology_updating = false;
  return os_typed_wq_harvest_all_locked(&g_os_dma_topo_waiters,
                                        OS_TYPED_WAIT_WOKEN);
}

void os_dma_priv_finish_topology_update_from_locked(irqstate_t flags)
{
  os_typed_waiter *ready = os_dma_priv_clear_topology_updating_locked();
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  os_typed_wq_post(ready);
}

void os_dma_priv_finish_topology_update_unlock(void)
{
  os_dma_priv_finish_topology_update_from_locked(
      spin_lock_irqsave(&g_os_dma_lock));
}

void os_dma_priv_retire_all_heaps(bool clear_topology)
{
  dma_heap_slot *retire_head = NULL;
  dma_heap_slot *h;
  dma_topo_view *free_view = NULL;
  uint32_t remaining = 0u;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  while (g_os_dma_topology_updating)
    {
      os_typed_wq_wait_force_locked(&g_os_dma_topo_waiters, &g_os_dma_lock,
                                    &flags, 0u,
                                    dma_topology_is_updating_locked, 0u);
    }
  g_os_dma_topology_updating = true;

  if (clear_topology)
    {
      free_view = dma_detach_view_locked();
      g_os_dma_windows = NULL;
      g_os_dma_window_count = 0u;
      g_os_dma_has_topology = false;
      g_os_dma_cache_ops = NULL;
      g_os_dma_active_mappings = 0u;
      dma_topo_bump_seq_locked();
    }

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      DEBUGASSERT(h->active_ops == 0u);
      if (h->active_ops > 0u)
        {
          remaining++;
          continue;
        }
      h->active = false;
      h->generation++;
      h->retiring = true;
      h->retire_next = retire_head;
      retire_head = h;
    }
  g_os_dma_heap_count = remaining;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  os_typed_free(free_view);
  os_dma_priv_finish_retire(retire_head, NULL, true);
}

void os_dma_reset(void)
{
  os_dma_priv_retire_all_heaps(true);
}

static os_result build_topology_plan(const os_memory_topology *topo,
                                     planned_heap *plan,
                                     uint32_t *out_plan_count)
{
  uint32_t plan_count = 0u;
  bool saw_krn_heap = false;
  uint32_t i;
  uint32_t j;

  for (i = 0u; i < topo->window_count; i++)
    {
      const os_memory_window *w = &topo->windows[i];
      if (os_typed_validate_window_policy_fields(
            w->cpu_base, w->size, w->access, w->cache_policy,
            w->cache_line_bytes, OS_DOMAIN_MEMORY).code != OS_OK ||
          w->dma_base > UINTPTR_MAX - (w->size - 1u))
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }
      for (j = 0u; j < i; j++)
        {
          const os_memory_window *prev = &topo->windows[j];
          if (os_typed_ascii_ieq(prev->name, w->name) ||
              os_typed_spans_overlap(prev->cpu_base, prev->size,
                                     w->cpu_base, w->size))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }
    }

  for (i = 0u; i < topo->heap_count; i++)
    {
      const os_dma_heap_desc *hd = &topo->heaps[i];
      planned_heap *dst = &plan[plan_count];

      if (hd->name == NULL || hd->name[0] == '\0' || hd->master_mask == 0ULL ||
          (hd->use_krn_heap && saw_krn_heap))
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

      saw_krn_heap = saw_krn_heap || hd->use_krn_heap;
      dst->name = hd->name;
      dst->master_mask = hd->master_mask;
      dst->preference = hd->preference;
      dst->use_krn_heap = hd->use_krn_heap;

      if (!hd->use_krn_heap || hd->cpu_base != 0u || hd->size != 0u)
        {
          const os_memory_window *w = NULL;
          uintptr_t expected_dma = 0u;
          os_result vres = os_dma_priv_validate_heap_window(
            topo->windows, topo->window_count, topo->cache_ops,
            hd->cpu_base, hd->dma_base, hd->size, hd->master_mask,
            !hd->use_krn_heap, OS_CONFIG_CONFLICT, &w, NULL, &expected_dma);
          if (vres.code != OS_OK)
            {
              return vres;
            }
          for (j = 0u; j < plan_count; j++)
            {
              if (os_typed_spans_overlap(plan[j].cpu_base, plan[j].size,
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
      plan_count++;
    }

  *out_plan_count = plan_count;
  return OS_RESULT_OK;
}

static bool plan_needs_backend_init(const planned_heap *p)
{
  return p->matched_slot == NULL && p->size > 0u &&
         os_dma_priv_backend_needs_init(p->use_krn_heap, p->cpu_base);
}

static bool topology_can_commit_locked(bool check_unmatched)
{
  const dma_heap_slot *h;

  if (g_os_dma_active_mappings > 0u ||
      os_dma_priv_any_heap_op_active_locked())
    {
      return false;
    }
  for (h = g_os_dma_heaps_head; check_unmatched && h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep &&
          (h->alloc_count > 0u || h->active_ops > 0u))
        {
          return false;
        }
    }
  return true;
}

static void cleanup_created_plan_slots(planned_heap *plan, uint32_t count)
{
  uint32_t i;

  for (i = 0u; plan != NULL && i < count; i++)
    {
      if (plan[i].created_slot != NULL)
        {
          if (plan[i].backend_inited)
            {
              os_dma_priv_backend_destroy(&plan[i].created_slot->backend);
              plan[i].backend_inited = false;
            }
          os_typed_free(plan[i].created_slot);
          plan[i].created_slot = NULL;
        }
    }
}

static bool slot_overlaps_new_plan(const dma_heap_slot *h,
                                   planned_heap *plan,
                                   uint32_t plan_count,
                                   bool tag_plan)
{
  bool hit = false;
  uint32_t i;

  for (i = 0u; i < plan_count; i++)
    {
      if (plan_needs_backend_init(&plan[i]) &&
          os_typed_spans_overlap(h->cpu_base, h->size,
                                 plan[i].cpu_base, plan[i].size))
        {
          hit = true;
          if (!tag_plan)
            {
              break;
            }
          plan[i].overlaps_existing = true;
        }
    }
  return hit;
}

static bool init_plan_backends(planned_heap *plan, uint32_t plan_count,
                               bool overlapping)
{
  uint32_t i;

  for (i = 0u; i < plan_count; i++)
    {
      if (!plan_needs_backend_init(&plan[i]) ||
          plan[i].overlaps_existing != overlapping)
        {
          continue;
        }
      if (!os_dma_priv_backend_init(plan[i].created_slot->name,
                                    plan[i].cpu_base, plan[i].size,
                                    &plan[i].created_slot->backend))
        {
          return false;
        }
      plan[i].backend_inited = true;
    }
  return true;
}

static void rollback_overlapping_slots(planned_heap *plan, uint32_t plan_count,
                                       dma_heap_slot *ov_head)
{
  dma_heap_slot *failed_head = NULL;
  dma_heap_slot *cur = ov_head;

  cleanup_created_plan_slots(plan, plan_count);
  while (cur != NULL)
    {
      dma_heap_slot *next = cur->retire_next;
      cur->retire_next = NULL;
      if (!os_dma_priv_backend_init(cur->name, cur->cpu_base,
                                    cur->size, &cur->backend))
        {
          cur->retire_next = failed_head;
          failed_head = cur;
        }
      cur = next;
    }

  if (failed_head != NULL)
    {
      irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
      for (cur = failed_head; cur != NULL; cur = cur->retire_next)
        {
          cur->active = false;
          cur->generation++;
          cur->retiring = true;
          if (g_os_dma_heap_count > 0u)
            {
              g_os_dma_heap_count--;
            }
        }
      os_dma_priv_unlink_retiring_heaps_locked();
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      os_dma_priv_free_retired_nodes(failed_head);
    }
}

static bool match_plan_heaps_locked(planned_heap *plan, uint32_t plan_count,
                                    bool *out_has_overlap)
{
  dma_heap_slot *h;
  uint32_t i;
  bool has_overlap = false;

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      h->marked_keep = false;
    }
  for (i = 0u; i < plan_count; i++)
    {
      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (h->active && !h->marked_keep &&
              h->use_krn_heap == plan[i].use_krn_heap &&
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
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep && os_dma_priv_slot_owns_arena(h) &&
          slot_overlaps_new_plan(h, plan, plan_count, true))
        {
          has_overlap = true;
        }
    }

  *out_has_overlap = has_overlap;
  return topology_can_commit_locked(true);
}

static os_result replace_overlapping_heaps(planned_heap *plan,
                                           uint32_t plan_count,
                                           irqstate_t *flags_io,
                                           dma_heap_slot **out_ov_head)
{
  dma_heap_slot *ov_head = NULL;
  dma_heap_slot *h;
  irqstate_t flags = *flags_io;

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep && os_dma_priv_slot_owns_arena(h) &&
          slot_overlaps_new_plan(h, plan, plan_count, false))
        {
          h->retire_next = ov_head;
          ov_head = h;
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  os_dma_priv_destroy_retired_list(ov_head);
  if (!init_plan_backends(plan, plan_count, true))
    {
      rollback_overlapping_slots(plan, plan_count, ov_head);
      return dma_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!topology_can_commit_locked(true))
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      rollback_overlapping_slots(plan, plan_count, ov_head);
      return dma_res(OS_BUSY);
    }
  *flags_io = flags;
  *out_ov_head = ov_head;
  return OS_RESULT_OK;
}

static void commit_topology_locked(const os_memory_topology *topo,
                                   planned_heap *plan, uint32_t plan_count,
                                   dma_topo_view **new_view_io,
                                   dma_heap_slot *ov_head,
                                   dma_topo_view **out_free_view,
                                   dma_heap_slot **out_retire_head,
                                   os_typed_waiter **out_wake)
{
  dma_heap_slot *retire_head = NULL;
  dma_heap_slot **tail_pp;
  dma_heap_slot *h;
  uint32_t i;

  for (h = ov_head; h != NULL; h = h->retire_next)
    {
      h->active = false;
      h->generation++;
      h->retiring = true;
    }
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

  *out_free_view = dma_detach_view_locked();
  g_os_dma_view = *new_view_io;
  g_os_dma_windows = (*new_view_io)->windows;
  g_os_dma_window_count = topo->window_count;
  g_os_dma_cache_ops = topo->cache_ops;
  g_os_dma_has_topology = true;
  dma_topo_bump_seq_locked();
  *new_view_io = NULL;

  tail_pp = os_dma_priv_heaps_tail_locked();
  for (i = 0u; i < plan_count; i++)
    {
      dma_heap_slot *dst = plan[i].matched_slot != NULL ? plan[i].matched_slot
                                                        : plan[i].created_slot;
      dst->dma_base = plan[i].dma_base;
      dst->master_mask = plan[i].master_mask;
      dst->cache_policy = plan[i].cache_policy;
      dst->cache_line_bytes = plan[i].cache_line_bytes;
      dst->preference = plan[i].preference;
      if (plan[i].matched_slot == NULL)
        {
          dst->cpu_base = plan[i].cpu_base;
          dst->size = plan[i].size;
          dst->use_krn_heap = plan[i].use_krn_heap;
          os_dma_priv_publish_heap_locked(&tail_pp, dst);
          plan[i].created_slot = NULL;
          plan[i].backend_inited = false;
        }
    }

  g_os_dma_heap_count = plan_count;
  *out_wake = NULL;
  if (retire_head == NULL && ov_head == NULL)
    {
      *out_wake = os_dma_priv_clear_topology_updating_locked();
    }
  *out_retire_head = retire_head;
}

os_result os_dma_set_memory_topology(const os_memory_topology *topo)
{
  planned_heap *plan = NULL;
  dma_topo_view *new_view = NULL;
  dma_topo_view *free_old_view = NULL;
  dma_heap_slot *ov_head = NULL;
  dma_heap_slot *retire_head = NULL;
  os_typed_waiter *topo_wake = NULL;
  uint32_t plan_count = 0u;
  bool has_overlap = false;
  bool updating_held = false;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (topo == NULL || topo->windows == NULL || topo->window_count == 0u ||
      (topo->heap_count > 0u && topo->heaps == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  if ((size_t)topo->heap_count > SIZE_MAX / sizeof(planned_heap))
    {
      return dma_res(OS_NO_MEMORY);
    }

  res = dma_alloc_topo_view(topo, &new_view);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating || !topology_can_commit_locked(false))
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      os_typed_free(new_view);
      return dma_res(OS_BUSY);
    }
  g_os_dma_topology_updating = true;
  updating_held = true;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (topo->heap_count > 0u)
    {
      plan = (planned_heap *)os_typed_zalloc(
          (size_t)topo->heap_count * sizeof(planned_heap));
      if (plan == NULL)
        {
          res = dma_res(OS_NO_MEMORY);
          goto fail;
        }
    }

  res = build_topology_plan(topo, plan, &plan_count);
  if (res.code != OS_OK)
    {
      goto fail;
    }

  /* Phase 1: Match kept heaps in-place and tag physical overlaps */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!match_plan_heaps_locked(plan, plan_count, &has_overlap))
    {
      res = dma_res(OS_BUSY);
      goto fail_locked;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Phase 2A: Pre-check backend feasibility & allocate all slot nodes */
  for (i = 0u; i < plan_count; i++)
    {
      dma_heap_slot *node;
      if (plan[i].matched_slot != NULL)
        {
          continue;
        }
      if ((plan_needs_backend_init(&plan[i]) &&
           !os_dma_priv_backend_can_init(plan[i].cpu_base, plan[i].size)) ||
          (node = os_dma_priv_alloc_heap_slot(plan[i].name, 0u)) == NULL)
        {
          res = dma_res(OS_NO_MEMORY);
          goto fail;
        }
      plan[i].created_slot = node;
    }

  /* Phase 2B: Init non-overlapping new backends before touching live arenas */
  if (!init_plan_backends(plan, plan_count, false))
    {
      res = dma_res(OS_NO_MEMORY);
      goto fail;
    }

  /* Phase 3: Commit gate BEFORE touching any overlapping live heap */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!topology_can_commit_locked(true))
    {
      res = dma_res(OS_BUSY);
      goto fail_locked;
    }

  if (has_overlap)
    {
      res = replace_overlapping_heaps(plan, plan_count, &flags, &ov_head);
      if (res.code != OS_OK)
        {
          goto fail;
        }
    }

  /* Point of no return: atomically publish new view & heap list */
  commit_topology_locked(topo, plan, plan_count, &new_view, ov_head,
                         &free_old_view, &retire_head, &topo_wake);
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  os_typed_wq_post(topo_wake);

  os_typed_free(plan);
  os_typed_free(free_old_view);
  if (retire_head != NULL || ov_head != NULL)
    {
      os_dma_priv_finish_retire(retire_head, ov_head, true);
    }
  return OS_RESULT_OK;

fail_locked:
  updating_held = false;
  os_dma_priv_finish_topology_update_from_locked(flags);
fail:
  cleanup_created_plan_slots(plan, plan_count);
  os_typed_free(new_view);
  os_typed_free(plan);
  if (updating_held)
    {
      os_dma_priv_finish_topology_update_unlock();
    }
  return res;
}

static os_result eval_cpu_windows(const os_memory_window *windows,
                                  uint32_t count, uintptr_t addr, size_t len,
                                  uint8_t req_access, bool full_coverage)
{
  return full_coverage
    ? os_typed_validate_cpu_span_in_windows(windows, count, addr, len,
                                            req_access)
    : os_typed_check_cpu_span_overlap(windows, count, addr, len, req_access);
}

static os_result check_cpu_access_common(uintptr_t addr, size_t len,
                                         uint8_t req_access,
                                         bool require_full_coverage)
{
  const os_memory_window *plat_windows = NULL;
  uint32_t plat_count = 0u;
  irqstate_t flags;

  if (len == 0u || (!require_full_coverage && req_access == 0u))
    {
      return OS_RESULT_OK;
    }
  if ((req_access & ~OS_DMA_VALID_ACCESS_MASK) != 0u ||
      addr > UINTPTR_MAX - (len - 1u) ||
      (require_full_coverage && (req_access == 0u || addr == 0u)))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_has_topology && g_os_dma_windows != NULL &&
      g_os_dma_window_count > 0u)
    {
      os_result res = eval_cpu_windows(g_os_dma_windows, g_os_dma_window_count,
                                       addr, len, req_access,
                                       require_full_coverage);
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return res;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  plat_windows = os_platform_memory_windows(&plat_count);
  if (plat_windows == NULL || plat_count == 0u)
    {
      return OS_RESULT_OK;
    }
  return eval_cpu_windows(plat_windows, plat_count, addr, len,
                          req_access, require_full_coverage);
}

os_result os_dma_validate_cpu_span_access(uintptr_t addr, size_t len,
                                          uint8_t req_access)
{
  return check_cpu_access_common(addr, len, req_access, true);
}

os_result os_dma_check_cpu_access(uintptr_t addr, size_t len,
                                  uint8_t req_access)
{
  /* Per dma.h contract, overlap-only check allows unmapped holes;
   * os_dma_validate_cpu_span_access() enforces full contiguous coverage.
   */
  return check_cpu_access_common(addr, len, req_access, false);
}

/* Returns a permanently immutable window/cache_ops view safe across concurrent
 * set_memory_topology() / update_window_policy() / reset() in both thread and
 * ISR contexts by pinning the self-contained dma_topo_view as exposed.
 */
const os_memory_topology *os_dma_get_memory_topology(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  const os_memory_topology *ret = NULL;

  if (g_os_dma_has_topology && g_os_dma_view != NULL)
    {
      g_os_dma_view->exposed = true;
      ret = &g_os_dma_view->topo;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return ret;
}

uint32_t os_dma_cache_line_bytes(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  uint32_t max_line = 0u;
  uint32_t i;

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

static void sync_heaps_window_policy_locked(const os_memory_window *w)
{
  dma_heap_slot *h;

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && os_dma_priv_span_in_window(w, h->cpu_base, h->size))
        {
          h->cache_policy = w->cache_policy;
          h->cache_line_bytes = w->cache_line_bytes;
        }
    }
}

os_result os_dma_update_window_policy(uintptr_t cpu_base, size_t size,
                                      uint8_t access,
                                      os_cache_policy cache_policy,
                                      uint16_t cache_line_bytes)
{
  uint8_t policy_u8;
  bool bad_ctx;

  if (cache_policy != OS_CACHE_POLICY_NONE &&
      cache_policy != OS_CACHE_POLICY_WRITE_THROUGH &&
      cache_policy != OS_CACHE_POLICY_WRITE_BACK)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  policy_u8 = (uint8_t)cache_policy;

  if (os_typed_validate_window_policy_fields(cpu_base, size, access,
                                             policy_u8, cache_line_bytes,
                                             OS_DOMAIN_MEMORY).code != OS_OK)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  /* Sample IRQ/ISR state before spin_lock_irqsave() disables interrupts. */
  bad_ctx = os_typed_in_bad_thread_context();

  for (;;)
    {
      irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
      const dma_topo_view *src_view;
      dma_topo_view *new_view = NULL;
      uint32_t win_idx = 0u;
      bool found = false;
      os_result res;
      uint32_t i;

      if (!g_os_dma_has_topology || g_os_dma_view == NULL)
        {
          return dma_unlock_res(flags, OS_UNAVAILABLE);
        }
      if (g_os_dma_topology_updating)
        {
          return dma_unlock_res(flags, OS_BUSY);
        }
      if (!os_dma_priv_validate_cache_ops_for_policy(g_os_dma_cache_ops,
                                                     policy_u8))
        {
          return dma_unlock_res(flags, OS_CONFIG_CONFLICT);
        }

      for (i = 0u; i < g_os_dma_window_count; i++)
        {
          if (g_os_dma_windows[i].cpu_base == cpu_base &&
              g_os_dma_windows[i].size == size)
            {
              win_idx = i;
              found = true;
              break;
            }
        }
      if (!found)
        {
          return dma_unlock_res(flags, OS_NOT_FOUND);
        }
      if (g_os_dma_windows[win_idx].access == access &&
          g_os_dma_windows[win_idx].cache_policy == policy_u8 &&
          g_os_dma_windows[win_idx].cache_line_bytes == cache_line_bytes)
        {
          return dma_unlock_res(flags, OS_OK);
        }

      if ((access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW &&
          dma_window_has_overlapping_active_heap_locked(cpu_base, size))
        {
          return dma_unlock_res(flags, OS_BUSY);
        }

      if (!g_os_dma_view->exposed)
        {
          g_os_dma_windows[win_idx].access = access;
          g_os_dma_windows[win_idx].cache_policy = policy_u8;
          g_os_dma_windows[win_idx].cache_line_bytes = cache_line_bytes;
          sync_heaps_window_policy_locked(&g_os_dma_windows[win_idx]);
          dma_topo_bump_seq_locked();
          return dma_unlock_res(flags, OS_OK);
        }

      if (bad_ctx)
        {
          return dma_unlock_res(flags, OS_INVALID_CONTEXT);
        }

      /* Exposed views are permanently live and immutable once pinned, so
       * cloning src_view outside g_os_dma_lock is UAF- and race-free.
       */
      src_view = g_os_dma_view;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

      res = dma_alloc_topo_view(&src_view->topo, &new_view);
      if (res.code != OS_OK)
        {
          return res;
        }
      new_view->windows[win_idx].access = access;
      new_view->windows[win_idx].cache_policy = policy_u8;
      new_view->windows[win_idx].cache_line_bytes = cache_line_bytes;

      flags = spin_lock_irqsave(&g_os_dma_lock);
      if (g_os_dma_has_topology && !g_os_dma_topology_updating &&
          g_os_dma_view == src_view)
        {
          dma_topo_view *free_view;
          if ((access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW &&
              dma_window_has_overlapping_active_heap_locked(cpu_base, size))
            {
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
              os_typed_free(new_view);
              return dma_res(OS_BUSY);
            }
          free_view = dma_detach_view_locked();
          g_os_dma_view = new_view;
          g_os_dma_windows = new_view->windows;
          g_os_dma_window_count = new_view->topo.window_count;
          sync_heaps_window_policy_locked(&g_os_dma_windows[win_idx]);
          dma_topo_bump_seq_locked();
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          os_typed_free(free_view);
          return OS_RESULT_OK;
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      os_typed_free(new_view);
    }
}

os_result os_dma_resolve_range_info(uint8_t master_id, uintptr_t cpu_addr,
                                    size_t len, uint8_t req_access,
                                    bool check_cpu_master_bit,
                                    os_dma_range_info *out)
{
  os_memory_window win;
  bool has_topo = false;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }
  if (out == NULL || master_id >= OS_DMA_MAX_MASTERS || len == 0u ||
      (req_access & ~OS_DMA_VALID_ACCESS_MASK) != 0u ||
      cpu_addr > UINTPTR_MAX - (len - 1u))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(&win, 0, sizeof(win));
  if (!os_dma_priv_lookup_live_window_snapshot(cpu_addr, len, &win,
                                               NULL, &has_topo, NULL))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }
  if ((win.access & req_access) != req_access)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if ((check_cpu_master_bit || master_id != OS_DMA_MASTER_CPU) &&
      (win.master_mask & (UINT64_C(1) << master_id)) == 0ULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }
  out->dma_addr = win.dma_base + (cpu_addr - win.cpu_base);
  out->cache_line_bytes = win.cache_line_bytes;
  out->cache_policy = (os_cache_policy)win.cache_policy;
  return OS_RESULT_OK;
}

os_result os_dma_resolve_range(uint8_t master_id, uintptr_t cpu_addr,
                               size_t len, uint8_t req_access,
                               uintptr_t *out_dma_addr)
{
  os_dma_range_info info;
  os_result res;

  if (out_dma_addr != NULL)
    {
      *out_dma_addr = 0u;
    }
  res = os_dma_resolve_range_info(master_id, cpu_addr, len, req_access,
                                  false, &info);
  if (res.code == OS_OK && out_dma_addr != NULL)
    {
      *out_dma_addr = info.dma_addr;
    }
  return res;
}

static uint32_t dma_crc32_ieee_volatile(const volatile uint8_t *data,
                                        size_t len)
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
  uint32_t capacity;
  uint32_t count;
  uint32_t stored_crc;
  size_t total_bytes;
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
  /* Prevent -flto / IPA constant folding of post-link patched table bytes. */
  __asm__ volatile("" : "+r"(hdr) : : "memory");
#endif

  vh = (const volatile os_onchip_heap_table_header *)hdr;
  stored_crc = vh->crc32;
  capacity = vh->capacity;
  count = vh->count;

  if (vh->magic != OS_ONCHIP_HEAP_TABLE_MAGIC ||
      vh->version != OS_ONCHIP_HEAP_TABLE_VERSION ||
      capacity == 0u ||
      (size_t)capacity > (SIZE_MAX - sizeof(os_onchip_heap_table_header)) /
                         sizeof(os_onchip_heap_entry) ||
      count > capacity || vh->reserved != 0u)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  total_bytes = sizeof(os_onchip_heap_table_header) +
                (size_t)capacity * sizeof(os_onchip_heap_entry);
  raw = (const volatile uint8_t *)vh;
  if ((uintptr_t)hdr > UINTPTR_MAX - (total_bytes - 1u) ||
      dma_crc32_ieee_volatile(raw + 12u, total_bytes - 12u) != stored_crc)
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
      uint8_t r_or = 0u;
      uint32_t r;

      for (r = 0u; r < 7u; r++)
        {
          r_or |= ve->reserved[r];
        }
      if (cpu_base == 0ULL || size < (uint64_t)DMA_MIN_HEAP_BYTES ||
          ve->master_mask == 0ULL || r_or != 0u ||
          size > (uint64_t)SIZE_MAX || cpu_base > (uint64_t)UINTPTR_MAX ||
          (size - 1ULL) > (uint64_t)UINTPTR_MAX - cpu_base ||
          dma_base > (uint64_t)UINTPTR_MAX ||
          (dma_base != 0ULL &&
           (size - 1ULL) > (uint64_t)UINTPTR_MAX - dma_base))
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }
      for (j = 0u; j < i; j++)
        {
          if (os_typed_spans_overlap((uintptr_t)cpu_base, (size_t)size,
                                     (uintptr_t)entries[j].cpu_base,
                                     (size_t)entries[j].size))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }
    }
  return OS_RESULT_OK;
}

static os_result build_onchip_heap_nodes(
    const volatile os_onchip_heap_entry *entries, uint32_t count,
    uint32_t win_count, uint32_t *frag_counts, dma_heap_slot **nodes,
    uint32_t *out_allocated)
{
  uint32_t allocated = 0u;
  uint32_t i;
  uint32_t j;

  for (i = 0u; i < count; i++)
    {
      const volatile os_onchip_heap_entry *ve = &entries[i];
      const os_memory_window *w = NULL;
      const char *win_name = NULL;
      uint16_t win_line = 0u;
      uint8_t win_policy = OS_CACHE_POLICY_NONE;
      uint32_t win_idx = 0u;
      uintptr_t expected_dma = 0u;
      uintptr_t cpu_base = (uintptr_t)ve->cpu_base;
      size_t size = (size_t)ve->size;
      uint64_t master_mask = ve->master_mask;
      irqstate_t flags;
      bool conflict;
      dma_heap_slot *node;
      os_result res;

      /* g_os_dma_topology_updating == true serves as an exclusive writer
       * barrier keeping g_os_dma_view (and win_name) pinned until publish or
       * failure; still take g_os_dma_lock around shared-state inspection.
       */
      flags = spin_lock_irqsave(&g_os_dma_lock);
      res = os_dma_priv_validate_heap_window(
        g_os_dma_windows, win_count, g_os_dma_cache_ops,
        cpu_base, (uintptr_t)ve->dma_base, size, master_mask, true,
        OS_PERMISSION_DENIED, &w, &win_idx, &expected_dma);
      if (res.code == OS_OK)
        {
          win_name = w->name;
          win_line = w->cache_line_bytes;
          win_policy = w->cache_policy;
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      if (res.code != OS_OK)
        {
          *out_allocated = allocated;
          return res;
        }
      if (win_name == NULL || win_name[0] == '\0')
        {
          *out_allocated = allocated;
          return dma_res(OS_CONFIG_CONFLICT);
        }

      node = os_dma_priv_alloc_heap_slot(win_name, frag_counts[win_idx]++);
      if (node == NULL)
        {
          *out_allocated = allocated;
          return dma_res(OS_NO_MEMORY);
        }
      node->cpu_base = cpu_base;
      node->dma_base = expected_dma;
      node->size = size;
      node->master_mask = master_mask;
      node->cache_line_bytes = win_line;
      node->cache_policy = win_policy;
      node->preference = ve->preference;

      flags = spin_lock_irqsave(&g_os_dma_lock);
      conflict = os_dma_priv_heap_conflicts_locked(node->name, cpu_base, size);
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      if (conflict)
        {
          os_typed_free(node);
          *out_allocated = allocated;
          return dma_res(OS_CONFIG_CONFLICT);
        }
      for (j = 0u; j < allocated; j++)
        {
          if (os_typed_ascii_ieq(nodes[j]->name, node->name) ||
              os_typed_spans_overlap(nodes[j]->cpu_base, nodes[j]->size,
                                     cpu_base, size))
            {
              os_typed_free(node);
              *out_allocated = allocated;
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }
      nodes[allocated++] = node;
    }

  *out_allocated = allocated;
  return OS_RESULT_OK;
}

os_result os_dma_apply_onchip_heaps(const os_onchip_heap_table_header *hdr)
{
  const volatile os_onchip_heap_table_header *vh;
  const volatile os_onchip_heap_entry *entries;
  uint32_t count;
  uint32_t win_count;
  uint32_t *frag_counts = NULL;
  dma_heap_slot **nodes = NULL;
  dma_heap_slot **tail_pp;
  uint32_t allocated = 0u;
  uint32_t inited = 0u;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (os_typed_in_bad_thread_context())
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

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology)
    {
      return dma_unlock_res(flags, OS_UNAVAILABLE);
    }
  if (g_os_dma_topology_updating)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  if (count == 0u)
    {
      return dma_unlock_res(flags, OS_OK);
    }
  if (g_os_dma_window_count == 0u)
    {
      return dma_unlock_res(flags, OS_CONFIG_CONFLICT);
    }
  if (count > UINT32_MAX - g_os_dma_heap_count)
    {
      return dma_unlock_res(flags, OS_NO_MEMORY);
    }
  g_os_dma_topology_updating = true;
  win_count = g_os_dma_window_count;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if ((size_t)win_count <= SIZE_MAX / sizeof(uint32_t) &&
      (size_t)count <= SIZE_MAX / sizeof(dma_heap_slot *))
    {
      frag_counts = (uint32_t *)os_typed_zalloc((size_t)win_count *
                                                sizeof(uint32_t));
      nodes = (dma_heap_slot **)os_typed_zalloc((size_t)count *
                                                sizeof(dma_heap_slot *));
    }
  if (frag_counts == NULL || nodes == NULL)
    {
      res = dma_res(OS_NO_MEMORY);
      goto fail;
    }

  entries = (const volatile os_onchip_heap_entry *)(uintptr_t)(
      (const volatile uint8_t *)vh + sizeof(os_onchip_heap_table_header));

  res = build_onchip_heap_nodes(entries, count, win_count, frag_counts,
                                nodes, &allocated);
  if (res.code != OS_OK)
    {
      goto fail;
    }

  for (i = 0u; i < count; i++)
    {
      if (!os_dma_priv_backend_init(nodes[i]->name, nodes[i]->cpu_base,
                                    nodes[i]->size, &nodes[i]->backend))
        {
          res = dma_res(OS_NO_MEMORY);
          goto fail;
        }
      inited++;
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  tail_pp = os_dma_priv_heaps_tail_locked();
  for (i = 0u; i < count; i++)
    {
      os_dma_priv_publish_heap_locked(&tail_pp, nodes[i]);
    }
  g_os_dma_heap_count += count;
  os_dma_priv_finish_topology_update_from_locked(flags);

  os_typed_free(nodes);
  os_typed_free(frag_counts);
  return OS_RESULT_OK;

fail:
  for (i = 0u; i < inited; i++)
    {
      os_dma_priv_backend_destroy(&nodes[i]->backend);
    }
  for (i = 0u; i < allocated; i++)
    {
      os_typed_free(nodes[i]);
    }
  os_typed_free(nodes);
  os_typed_free(frag_counts);
  os_dma_priv_finish_topology_update_unlock();
  return res;
}
