#include <nuttx/config.h>
#include "dma_internal.h"

#include <stdalign.h>
#include <string.h>

#define DMA_BOUNCE_STEP_UNIT_BYTES     512u
#define DMA_BOUNCE_CAP_PRIMARY_BYTES   4096u
#define DMA_BOUNCE_CAP_DEDICATED_BYTES 2048u
#define DMA_POLICY_RETRY_MAX           2u

#ifdef __NuttX__
#  include <nuttx/mm/mm.h>
#  define DMA_INLINE_MM_HEAP_MIN_BYTES 2048u
#endif

typedef struct dma_heap_cand_key
{
  dma_heap_slot *slot;
  size_t sort_size;
  uint16_t order_idx;
  uint8_t preference;
  uint8_t specificity;
} dma_heap_cand_key;

typedef struct dma_slot_alloc_snap
{
  dma_heap_slot *slot;
  const os_cache_ops *cache_ops;
  uintptr_t cpu_base;
  uintptr_t dma_base;
  size_t heap_size;
  uint64_t topo_seq;
  uint64_t line_master_mask;
  uint32_t gen;
  uint16_t req_line;
  uint8_t cache_policy;
  bool use_krn_heap;
  bool line_any_cpu;
} dma_slot_alloc_snap;

/* Dynamic intrusive linked list of independent free-RAM DMA heaps
 * (each dma_heap_slot carries exact-length char name[]).
 */
dma_heap_slot *g_os_dma_heaps_head;
uint32_t g_os_dma_heap_count;

static uint8_t popcount64(uint64_t v)
{
  uint8_t c = 0u;

  while (v != 0ULL)
    {
      v &= (v - 1ULL);
      c++;
    }
  return c;
}

static void clear_alloc_outputs(uint8_t **out_cpu, uintptr_t *out_dma)
{
  if (out_cpu != NULL)
    {
      *out_cpu = NULL;
    }
  if (out_dma != NULL)
    {
      *out_dma = 0u;
    }
}

dma_heap_slot *os_dma_priv_alloc_heap_slot(const char *base_name,
                                           uint32_t frag_idx)
{
  size_t base_len;
  size_t suffix_len = 0u;
  char suffix[16];
  char *sp = &suffix[sizeof(suffix)];
  dma_heap_slot *node;

  if (base_name == NULL || base_name[0] == '\0')
    {
      return NULL;
    }

  base_len = strlen(base_name);
  if (frag_idx > 0u)
    {
      uint32_t v = frag_idx;
      while (v > 0u)
        {
          *--sp = (char)('0' + (v % 10u));
          v /= 10u;
        }
      *--sp = '_';
      suffix_len = (size_t)(&suffix[sizeof(suffix)] - sp);
    }

  if (base_len > SIZE_MAX - sizeof(dma_heap_slot) - 1u ||
      suffix_len > SIZE_MAX - sizeof(dma_heap_slot) - 1u - base_len)
    {
      return NULL;
    }

  node = (dma_heap_slot *)os_typed_zalloc(sizeof(dma_heap_slot) +
                                          base_len + suffix_len + 1u);
  if (node == NULL)
    {
      return NULL;
    }

  memcpy(node->name, base_name, base_len);
  if (suffix_len > 0u)
    {
      memcpy(node->name + base_len, sp, suffix_len);
    }
  node->name[base_len + suffix_len] = '\0';
  return node;
}

bool os_dma_priv_any_heap_op_active_locked(void)
{
  const dma_heap_slot *h;

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active_ops > 0u)
        {
          return true;
        }
    }
  return false;
}

bool os_dma_priv_heap_conflicts_locked(const char *name,
                                       uintptr_t cpu_base, size_t size)
{
  const dma_heap_slot *h;

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active &&
          (os_typed_ascii_ieq(h->name, name) ||
           (h->size > 0u &&
            os_typed_spans_overlap(h->cpu_base, h->size, cpu_base, size))))
        {
          return true;
        }
    }
  return false;
}

dma_heap_slot **os_dma_priv_heaps_tail_locked(void)
{
  dma_heap_slot **tail_pp = &g_os_dma_heaps_head;

  while (*tail_pp != NULL)
    {
      tail_pp = &(*tail_pp)->next;
    }
  return tail_pp;
}

void os_dma_priv_publish_heap_locked(dma_heap_slot ***tail_pp,
                                     dma_heap_slot *node)
{
  node->alloc_count = 0u;
  node->active_ops = 0u;
  node->generation = 1u;
  node->marked_keep = false;
  node->retiring = false;
  node->retire_next = NULL;
  node->next = NULL;
  node->active = true;
  **tail_pp = node;
  *tail_pp = &node->next;
}

/* =========================================================================
 * Independent Multi-Heap Backend (NuttX mm_heap_s; Host lives in
 * drivers/typed/tests/host_dma_backend.c)
 * =========================================================================
 */

#ifdef __NuttX__

typedef struct dma_nx_heap_backend
{
  struct mm_heap_s *mm_heap;
  struct mm_heap_s *heap_owner;
} dma_nx_heap_backend;

_Static_assert(sizeof(dma_nx_heap_backend) <= sizeof(dma_heap_backend) &&
               _Alignof(dma_nx_heap_backend) <= _Alignof(dma_heap_backend),
               "dma_heap_backend opaque storage too small for NuttX backend");

static inline dma_nx_heap_backend *dma_nx_backend(dma_heap_backend *backend)
{
  return (dma_nx_heap_backend *)(uintptr_t)backend->opaque;
}

bool os_dma_priv_backend_needs_init(bool use_krn_heap, uintptr_t cpu_base)
{
  (void)cpu_base;
  return !use_krn_heap;
}

static struct mm_heap_s *dma_mm_resolve(dma_heap_backend *backend,
                                        bool use_krn_heap)
{
  if (use_krn_heap)
    {
      return KRN_HEAP;
    }
  return backend != NULL ? dma_nx_backend(backend)->mm_heap : NULL;
}

static struct mm_heap_s *dma_mm_init_one(struct mm_heap_s *owner,
                                         const char *stable_name,
                                         uintptr_t cpu_base, size_t size)
{
  struct mm_heap_config_s cfg;

  memset(&cfg, 0, sizeof(cfg));
  cfg.heap = owner;
  cfg.name = stable_name != NULL ? stable_name : "dma_heap";
  cfg.start = (void *)cpu_base;
  cfg.size = size;
  return mm_initialize_heap(&cfg);
}

bool os_dma_priv_backend_can_init(uintptr_t cpu_base, size_t size)
{
  return cpu_base != 0u && size >= DMA_MIN_HEAP_BYTES &&
         cpu_base <= UINTPTR_MAX - (size - 1u);
}

bool os_dma_priv_backend_init(const char *stable_name, uintptr_t cpu_base,
                              size_t size, dma_heap_backend *out)
{
  dma_nx_heap_backend *nx = dma_nx_backend(out);
  struct mm_heap_s *owner = KRN_HEAP;
  struct mm_heap_s *heap = NULL;

  memset(out, 0, sizeof(*out));
  if (!os_dma_priv_backend_can_init(cpu_base, size))
    {
      return false;
    }
  if (owner != NULL)
    {
      heap = dma_mm_init_one(owner, stable_name, cpu_base, size);
    }
  if (heap == NULL && size >= DMA_INLINE_MM_HEAP_MIN_BYTES)
    {
      owner = NULL;
      heap = dma_mm_init_one(NULL, stable_name, cpu_base, size);
    }
  if (heap == NULL)
    {
      return false;
    }

  nx->mm_heap = heap;
  nx->heap_owner = owner;
  return true;
}

void os_dma_priv_backend_destroy(dma_heap_backend *backend)
{
  dma_nx_heap_backend *nx;

  if (backend == NULL)
    {
      return;
    }
  nx = dma_nx_backend(backend);
  if (nx->mm_heap == NULL)
    {
      return;
    }
  mm_uninitialize(nx->mm_heap);
  if (nx->heap_owner != NULL)
    {
      mm_free(nx->heap_owner, nx->mm_heap);
    }
  nx->mm_heap = NULL;
  nx->heap_owner = NULL;
}

uint8_t *os_dma_priv_backend_alloc(dma_heap_backend *backend,
                                   bool use_krn_heap,
                                   size_t eff_align, size_t aligned_bytes)
{
  struct mm_heap_s *mm_heap = dma_mm_resolve(backend, use_krn_heap);

  return mm_heap != NULL
           ? (uint8_t *)mm_memalign(mm_heap, eff_align, aligned_bytes)
           : NULL;
}

os_result os_dma_priv_backend_free(dma_heap_backend *backend,
                                   bool use_krn_heap, uint8_t *cpu_addr)
{
  struct mm_heap_s *mm_heap = dma_mm_resolve(backend, use_krn_heap);

  if (mm_heap == NULL || !mm_heapmember(mm_heap, (void *)cpu_addr))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  mm_free(mm_heap, (void *)cpu_addr);
  return OS_RESULT_OK;
}

void os_dma_priv_backend_stats(dma_heap_backend *backend, bool use_krn_heap,
                               size_t *out_arena, size_t *out_free,
                               size_t *out_largest)
{
  struct mm_heap_s *mm_heap = dma_mm_resolve(backend, use_krn_heap);
  size_t arena = 0u;
  size_t free_bytes = 0u;
  size_t largest = 0u;

  if (mm_heap != NULL)
    {
      struct mallinfo mi = mm_mallinfo(mm_heap);
      arena = mi.arena > 0 ? (size_t)mi.arena : 0u;
      free_bytes = mi.fordblks > 0 ? (size_t)mi.fordblks : 0u;
      largest = mi.mxordblk > 0 ? (size_t)mi.mxordblk : 0u;
    }
  if (out_arena != NULL)
    {
      *out_arena = arena;
    }
  if (out_free != NULL)
    {
      *out_free = free_bytes;
    }
  if (out_largest != NULL)
    {
      *out_largest = largest;
    }
}

size_t os_dma_priv_backend_bounce_reserve(size_t gran, size_t base_gran)
{
  /* Account for NuttX mm_memalign's 2 * alignment slack plus chunk header. */
  return 2u * gran + base_gran;
}

bool os_dma_priv_backend_krn_matches(uintptr_t cpu_base, size_t size,
                                     uintptr_t addr)
{
  (void)cpu_base;
  (void)size;
  (void)addr;
  return true;
}

#endif /* __NuttX__ */

/* =========================================================================
 * Multi-Heap Lifecycle & Retirement Helpers
 * =========================================================================
 */

void os_dma_priv_unlink_retiring_heaps_locked(void)
{
  dma_heap_slot **pp = &g_os_dma_heaps_head;

  while (*pp != NULL)
    {
      if ((*pp)->retiring)
        {
          dma_heap_slot *node = *pp;
          *pp = node->next;
          node->next = NULL;
        }
      else
        {
          pp = &(*pp)->next;
        }
    }
}

void os_dma_priv_destroy_retired_list(dma_heap_slot *retire_head)
{
  dma_heap_slot *cur;

  /* Destroy backends outside g_os_dma_lock while node->name stays intact for
   * NuttX procfs_unregister_meminfo().
   */
  for (cur = retire_head; cur != NULL; cur = cur->retire_next)
    {
      if (os_dma_priv_slot_owns_arena(cur))
        {
          os_dma_priv_backend_destroy(&cur->backend);
        }
    }
}

void os_dma_priv_free_retired_nodes(dma_heap_slot *retire_head)
{
  while (retire_head != NULL)
    {
      dma_heap_slot *next = retire_head->retire_next;
      os_typed_free(retire_head);
      retire_head = next;
    }
}

void os_dma_priv_finish_retire(dma_heap_slot *destroy_head,
                               dma_heap_slot *extra_free_head,
                               bool clear_updating)
{
  irqstate_t flags;

  os_dma_priv_destroy_retired_list(destroy_head);
  flags = spin_lock_irqsave(&g_os_dma_lock);
  os_dma_priv_unlink_retiring_heaps_locked();
  if (clear_updating)
    {
      os_dma_priv_finish_topology_update_from_locked(flags);
    }
  else
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
    }

  os_dma_priv_free_retired_nodes(destroy_head);
  os_dma_priv_free_retired_nodes(extra_free_head);
}

void os_dma_reset_heaps(void)
{
  os_dma_priv_retire_all_heaps(false);
}

os_result os_dma_register_heap(const os_dma_heap_desc *desc)
{
  irqstate_t flags;
  const os_memory_window *w = NULL;
  dma_heap_slot *node;
  dma_heap_slot **tail_pp;
  uintptr_t expected_dma = 0u;
  uint16_t win_line = 0u;
  uint8_t win_policy = OS_CACHE_POLICY_NONE;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (desc == NULL || desc->name == NULL || desc->name[0] == '\0' ||
      desc->use_krn_heap || desc->master_mask == 0ULL ||
      desc->cpu_base == 0u || desc->size < DMA_MIN_HEAP_BYTES ||
      desc->cpu_base > UINTPTR_MAX - (desc->size - 1u) ||
      (desc->dma_base != 0u && desc->dma_base > UINTPTR_MAX - (desc->size - 1u)))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology)
    {
      return dma_unlock_res(flags, OS_UNAVAILABLE);
    }
  if (g_os_dma_topology_updating)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  res = os_dma_priv_validate_heap_window(
    g_os_dma_windows, g_os_dma_window_count, g_os_dma_cache_ops,
    desc->cpu_base, desc->dma_base, desc->size, desc->master_mask,
    true, OS_PERMISSION_DENIED, &w, NULL, &expected_dma);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return res;
    }
  if (os_dma_priv_heap_conflicts_locked(desc->name, desc->cpu_base, desc->size))
    {
      return dma_unlock_res(flags, OS_CONFIG_CONFLICT);
    }
  if (g_os_dma_heap_count == UINT32_MAX)
    {
      return dma_unlock_res(flags, OS_NO_MEMORY);
    }
  win_line = w->cache_line_bytes;
  win_policy = w->cache_policy;
  g_os_dma_topology_updating = true;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  node = os_dma_priv_alloc_heap_slot(desc->name, 0u);
  if (node == NULL || !os_dma_priv_backend_init(node->name, desc->cpu_base,
                                                desc->size, &node->backend))
    {
      os_typed_free(node);
      os_dma_priv_finish_topology_update_unlock();
      return dma_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  node->cpu_base = desc->cpu_base;
  node->dma_base = expected_dma;
  node->size = desc->size;
  node->master_mask = desc->master_mask;
  node->cache_line_bytes = win_line;
  node->cache_policy = win_policy;
  node->preference = desc->preference;

  tail_pp = os_dma_priv_heaps_tail_locked();
  os_dma_priv_publish_heap_locked(&tail_pp, node);
  g_os_dma_heap_count++;
  os_dma_priv_finish_topology_update_from_locked(flags);
  return OS_RESULT_OK;
}

os_result os_dma_unregister_heap(const char *heap_name)
{
  irqstate_t flags;
  dma_heap_slot *target = NULL;
  dma_heap_slot *h;

  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (heap_name == NULL || heap_name[0] == '\0')
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology)
    {
      return dma_unlock_res(flags, OS_UNAVAILABLE);
    }
  if (g_os_dma_topology_updating)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && os_typed_ascii_ieq(h->name, heap_name))
        {
          target = h;
          break;
        }
    }
  if (target == NULL)
    {
      return dma_unlock_res(flags, OS_NOT_FOUND);
    }
  if (target->use_krn_heap)
    {
      return dma_unlock_res(flags, OS_INVALID_ARGUMENT);
    }
  if (target->alloc_count > 0u || target->active_ops > 0u)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }

  g_os_dma_topology_updating = true;
  target->active = false;
  target->generation++;
  target->retiring = true;
  target->retire_next = NULL;
  if (g_os_dma_heap_count > 0u)
    {
      g_os_dma_heap_count--;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  os_dma_priv_finish_retire(target, NULL, true);
  return OS_RESULT_OK;
}

uint32_t os_dma_heap_count(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  uint32_t count = g_os_dma_heap_count;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return count;
}

os_result os_dma_get_heap_info(uint32_t index, os_dma_heap_info *out,
                               char *name_buf, size_t name_buf_size)
{
  irqstate_t flags;
  uint32_t seen = 0u;
  dma_heap_slot *target = NULL;
  dma_heap_slot *h;
  size_t arena_bytes = 0u;
  size_t free_bytes = 0u;
  size_t largest_free = 0u;
  bool use_krn_heap = false;

  if (out == NULL || (name_buf == NULL && name_buf_size > 0u))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  if (name_buf != NULL && name_buf_size > 0u)
    {
      name_buf[0] = '\0';
    }
  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      if (seen++ == index)
        {
          if (h->active_ops == UINT32_MAX)
            {
              return dma_unlock_res(flags, OS_BUSY);
            }
          target = h;
          target->active_ops++;
          out->name_len = strlen(target->name);
          if (name_buf != NULL && name_buf_size > 0u)
            {
              size_t copy_len = out->name_len < (name_buf_size - 1u)
                                  ? out->name_len
                                  : (name_buf_size - 1u);
              memcpy(name_buf, target->name, copy_len);
              name_buf[copy_len] = '\0';
              out->window_name = name_buf;
            }
          out->cpu_base = target->cpu_base;
          out->total_bytes = target->size;
          out->master_mask = target->master_mask;
          out->alloc_count = target->alloc_count;
          out->preference = target->preference;
          use_krn_heap = target->use_krn_heap;
          break;
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (target == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  os_dma_priv_backend_stats(&target->backend, use_krn_heap,
                            &arena_bytes, &free_bytes, &largest_free);
  if (use_krn_heap && out->total_bytes == 0u && arena_bytes > 0u)
    {
      out->total_bytes = arena_bytes;
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  os_dma_priv_unpin_slot_locked(target);
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (free_bytes > out->total_bytes)
    {
      free_bytes = out->total_bytes;
    }
  if (largest_free > free_bytes)
    {
      largest_free = free_bytes;
    }
  out->free_bytes = free_bytes;
  out->largest_free_bytes = largest_free;
  out->used_bytes = out->total_bytes - free_bytes;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Candidate Selection & Unified Slot Allocator
 * =========================================================================
 */

static uint16_t max_rw_cache_line_locked(bool any_cpu, uint64_t mask,
                                         uint16_t init_line)
{
  uint16_t max_line = init_line;
  uint32_t i;

  for (i = 0u; i < g_os_dma_window_count; i++)
    {
      const os_memory_window *w = &g_os_dma_windows[i];
      if ((w->access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
          (any_cpu || (w->master_mask & mask) != 0ULL) &&
          w->cache_line_bytes > max_line)
        {
          max_line = w->cache_line_bytes;
        }
    }
  return max_line;
}

static uint8_t heap_tier_rank(uint8_t pref, os_dma_alloc_policy policy)
{
  if (policy == OS_DMA_ALLOC_LARGE)
    {
      if (pref == (uint8_t)OS_DMA_HEAP_EXTERNAL_BULK)
        {
          return 0u;
        }
      if (pref == (uint8_t)OS_DMA_HEAP_ONCHIP_FAST)
        {
          return 1u;
        }
    }
  return pref;
}

static bool cand_should_precede(const dma_heap_cand_key *a,
                                const dma_heap_cand_key *b,
                                os_dma_alloc_policy policy)
{
  uint8_t ra = heap_tier_rank(a->preference, policy);
  uint8_t rb = heap_tier_rank(b->preference, policy);

  if (ra != rb)
    {
      return ra < rb;
    }
  if (a->specificity != b->specificity)
    {
      return a->specificity < b->specificity;
    }
  return a->sort_size != b->sort_size ? (a->sort_size > b->sort_size)
                                      : (a->order_idx < b->order_idx);
}

static void sort_heap_candidates(dma_heap_cand_key *cands, uint32_t count,
                                 os_dma_alloc_policy policy)
{
  uint32_t i;

  for (i = 1u; i < count; i++)
    {
      dma_heap_cand_key key = cands[i];
      uint32_t j = i;
      while (j > 0u && cand_should_precede(&key, &cands[j - 1u], policy))
        {
          cands[j] = cands[j - 1u];
          j--;
        }
      cands[j] = key;
    }
}

static os_result acquire_heap_candidates(
    uint8_t master_id, dma_heap_cand_key small_buf[DMA_SMALL_CAND_CAP],
    dma_heap_cand_key **out_cands, bool *out_heap_alloc,
    uint32_t *out_count, uint16_t *out_max_line, bool *out_has_topo)
{
  bool any_cpu = (master_id == OS_DMA_MASTER_CPU);
  uint64_t master_bit = any_cpu ? 0ULL : (UINT64_C(1) << master_id);
  dma_heap_cand_key *buf = small_buf;
  uint32_t cap = DMA_SMALL_CAND_CAP;
  bool is_heap = false;
  uint16_t err = OS_OK;
  irqstate_t flags;

  *out_cands = small_buf;
  *out_heap_alloc = false;
  *out_count = 0u;
  *out_max_line = 0u;
  *out_has_topo = false;

  for (;;)
    {
      dma_heap_slot *h;
      uint32_t match_count = 0u;
      uint32_t order = 0u;

      flags = spin_lock_irqsave(&g_os_dma_lock);
      if (g_os_dma_topology_updating)
        {
          err = OS_BUSY;
          goto exit_locked;
        }
      if (!g_os_dma_has_topology)
        {
          goto exit_locked;
        }

      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (h->active && (any_cpu || (h->master_mask & master_bit) != 0ULL))
            {
              if (h->active_ops == UINT32_MAX)
                {
                  err = OS_BUSY;
                  goto exit_locked;
                }
              match_count++;
            }
        }

      if (match_count > cap)
        {
          uint32_t new_cap = (match_count <= UINT32_MAX - 4u)
                               ? (match_count + 4u)
                               : match_count;
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          if (is_heap)
            {
              os_typed_free(buf);
              buf = small_buf;
              is_heap = false;
            }
          if ((size_t)new_cap > SIZE_MAX / sizeof(dma_heap_cand_key) ||
              (buf = (dma_heap_cand_key *)os_typed_malloc(
                 (size_t)new_cap * sizeof(dma_heap_cand_key))) == NULL)
            {
              return dma_res(OS_NO_MEMORY);
            }
          cap = new_cap;
          is_heap = true;
          continue;
        }

      *out_max_line = max_rw_cache_line_locked(any_cpu, master_bit, 0u);
      match_count = 0u;
      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (!h->active)
            {
              continue;
            }
          if (any_cpu || (h->master_mask & master_bit) != 0ULL)
            {
              h->active_ops++;
              buf[match_count].slot = h;
              buf[match_count].sort_size =
                (h->use_krn_heap && h->size == 0u) ? SIZE_MAX : h->size;
              buf[match_count].order_idx =
                order <= UINT16_MAX ? (uint16_t)order : UINT16_MAX;
              buf[match_count].preference = h->preference;
              buf[match_count].specificity = popcount64(h->master_mask);
              match_count++;
            }
          order++;
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

      *out_has_topo = true;
      if (match_count == 0u && is_heap)
        {
          os_typed_free(buf);
          buf = small_buf;
          is_heap = false;
        }
      *out_cands = buf;
      *out_heap_alloc = is_heap;
      *out_count = match_count;
      return OS_RESULT_OK;
    }

exit_locked:
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  if (is_heap)
    {
      os_typed_free(buf);
    }
  return err == OS_OK ? OS_RESULT_OK : dma_res(err);
}

static void snapshot_slot_locked(dma_heap_slot *slot, bool line_any_cpu,
                                 uint64_t line_master_mask,
                                 dma_slot_alloc_snap *out)
{
  out->slot = slot;
  out->cache_ops = g_os_dma_has_topology ? g_os_dma_cache_ops : NULL;
  out->cpu_base = slot->cpu_base;
  out->dma_base = slot->dma_base;
  out->heap_size = slot->size;
  out->topo_seq = os_dma_priv_topo_seq_locked();
  out->line_master_mask = line_master_mask;
  out->gen = slot->generation;
  out->req_line = slot->use_krn_heap
    ? max_rw_cache_line_locked(line_any_cpu, line_master_mask,
                               slot->cache_line_bytes)
    : slot->cache_line_bytes;
  out->cache_policy = slot->cache_policy;
  out->use_krn_heap = slot->use_krn_heap;
  out->line_any_cpu = line_any_cpu;
}

/* Allocates, validates, optionally zero-fills & cache-cleans, and commits
 * alloc_count++ for an already-pinned slot (active_ops >= 1); retries up to
 * DMA_POLICY_RETRY_MAX times on concurrent topology/policy mutation and
 * always unpins before return.
 */
static uint8_t *dma_alloc_from_slot(const dma_slot_alloc_snap *init_snap,
                                    size_t bytes, size_t align,
                                    bool zero_and_clean,
                                    bool filter_master, uint64_t master_bit,
                                    const os_memory_window *req_win,
                                    uintptr_t *out_dma,
                                    size_t *out_alloc_bytes,
                                    uint16_t *out_err)
{
  dma_slot_alloc_snap snap = *init_snap;
  uint32_t attempt;

  *out_err = OS_NO_MEMORY;

  for (attempt = 0u; attempt <= DMA_POLICY_RETRY_MAX; attempt++)
    {
      const os_cache_ops *cache_ops = snap.cache_ops;
      size_t eff_align = sizeof(uintptr_t);
      size_t aligned_bytes = 0u;
      uint8_t *ptr = NULL;
      uintptr_t resolved_dma = 0u;
      uint8_t resolved_policy = snap.cache_policy;
      uint16_t resolved_line = 0u;
      bool rollback_free = false;
      bool retry_mismatch = false;
      irqstate_t flags;

      if ((size_t)snap.req_line > eff_align)
        {
          eff_align = (size_t)snap.req_line;
        }
      if (align > eff_align)
        {
          eff_align = align;
        }

      eff_align = os_typed_next_pow2_size(eff_align);
      if (eff_align != 0u && eff_align <= (SIZE_MAX / 2u) &&
          bytes <= SIZE_MAX - (eff_align - 1u))
        {
          aligned_bytes = (bytes + (eff_align - 1u)) & ~(eff_align - 1u);
          if (snap.use_krn_heap || aligned_bytes <= snap.heap_size)
            {
              ptr = os_dma_priv_backend_alloc(&snap.slot->backend,
                                              snap.use_krn_heap,
                                              eff_align, aligned_bytes);
            }
        }

      if (ptr != NULL && snap.use_krn_heap)
        {
          os_memory_window win;
          bool req_win_ok = (req_win == NULL) ||
                            os_dma_priv_span_in_window(req_win,
                                                       (uintptr_t)ptr,
                                                       aligned_bytes);
          bool win_ok = os_dma_priv_lookup_live_window_snapshot(
                          (uintptr_t)ptr, aligned_bytes, &win, &cache_ops,
                          NULL, NULL) &&
                        (win.access & OS_MEMORY_ACCESS_RW) ==
                          OS_MEMORY_ACCESS_RW &&
                        (!filter_master ||
                         (win.master_mask & master_bit) != 0ULL) &&
                        (win.cache_policy == OS_CACHE_POLICY_NONE ||
                         (win.cache_line_bytes > 0u &&
                          ((uintptr_t)ptr % win.cache_line_bytes) == 0u &&
                          (aligned_bytes % win.cache_line_bytes) == 0u));
          if (!req_win_ok || !win_ok ||
              !os_dma_priv_validate_cache_ops_for_policy(cache_ops,
                                                         win.cache_policy))
            {
              (void)os_dma_priv_backend_free(&snap.slot->backend,
                                             snap.use_krn_heap, ptr);
              flags = spin_lock_irqsave(&g_os_dma_lock);
              if (snap.slot->active && snap.slot->generation == snap.gen &&
                  os_dma_priv_topo_seq_locked() != snap.topo_seq)
                {
                  if (attempt < DMA_POLICY_RETRY_MAX)
                    {
                      snapshot_slot_locked(snap.slot, snap.line_any_cpu,
                                           snap.line_master_mask, &snap);
                      spin_unlock_irqrestore(&g_os_dma_lock, flags);
                      continue;
                    }
                  *out_err = OS_BUSY;
                }
              else if (!req_win_ok)
                {
                  *out_err = OS_DMA_UNREACHABLE;
                }
              else if (win_ok)
                {
                  *out_err = OS_CONFIG_CONFLICT;
                }
              os_dma_priv_unpin_slot_locked(snap.slot);
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
              return NULL;
            }
          resolved_dma = win.dma_base + ((uintptr_t)ptr - win.cpu_base);
          resolved_policy = win.cache_policy;
          resolved_line = win.cache_line_bytes;
        }
      else if (ptr != NULL)
        {
          if (req_win != NULL &&
              !os_dma_priv_span_in_window(req_win, (uintptr_t)ptr,
                                          aligned_bytes))
            {
              (void)os_dma_priv_backend_free(&snap.slot->backend,
                                             snap.use_krn_heap, ptr);
              flags = spin_lock_irqsave(&g_os_dma_lock);
              *out_err = OS_DMA_UNREACHABLE;
              os_dma_priv_unpin_slot_locked(snap.slot);
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
              return NULL;
            }
          resolved_dma = snap.dma_base + ((uintptr_t)ptr - snap.cpu_base);
        }

      if (ptr != NULL && zero_and_clean)
        {
          memset(ptr, 0, aligned_bytes);
          if (resolved_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              os_result cres = os_dma_priv_cache_clean(cache_ops,
                                                       (uintptr_t)ptr,
                                                       aligned_bytes);
              if (cres.code != OS_OK)
                {
                  (void)os_dma_priv_backend_free(&snap.slot->backend,
                                                 snap.use_krn_heap, ptr);
                  flags = spin_lock_irqsave(&g_os_dma_lock);
                  os_dma_priv_unpin_slot_locked(snap.slot);
                  spin_unlock_irqrestore(&g_os_dma_lock, flags);
                  *out_err = cres.code;
                  return NULL;
                }
            }
        }

      flags = spin_lock_irqsave(&g_os_dma_lock);
      if (ptr != NULL)
        {
          if (snap.slot->active && snap.slot->generation == snap.gen &&
              snap.slot->alloc_count < UINT32_MAX)
            {
              bool topo_same = (os_dma_priv_topo_seq_locked() == snap.topo_seq);
              bool req_win_ok = (req_win == NULL) ||
                                os_dma_priv_span_in_window(req_win,
                                                           (uintptr_t)ptr,
                                                           aligned_bytes);
              bool policy_ok = topo_same && req_win_ok;
              if (policy_ok && snap.use_krn_heap)
                {
                  const os_memory_window *w = g_os_dma_has_topology
                    ? os_dma_priv_find_window_in_array(
                        g_os_dma_windows, g_os_dma_window_count,
                        (uintptr_t)ptr, aligned_bytes)
                    : NULL;
                  policy_ok =
                    w != NULL &&
                    (w->access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
                    (!filter_master || (w->master_mask & master_bit) != 0ULL) &&
                    (w->dma_base + ((uintptr_t)ptr - w->cpu_base)) ==
                      resolved_dma &&
                    w->cache_policy == resolved_policy &&
                    w->cache_line_bytes == resolved_line &&
                    (w->cache_policy == OS_CACHE_POLICY_NONE ||
                     (w->cache_line_bytes > 0u &&
                      ((uintptr_t)ptr % w->cache_line_bytes) == 0u &&
                      (aligned_bytes % w->cache_line_bytes) == 0u)) &&
                    os_dma_priv_validate_cache_ops_for_policy(
                      g_os_dma_cache_ops, w->cache_policy);
                }
              else if (policy_ok)
                {
                  policy_ok = snap.slot->cache_policy == resolved_policy &&
                              snap.slot->cache_line_bytes == snap.req_line;
                }
              if (policy_ok)
                {
                  snap.slot->alloc_count++;
                }
              else
                {
                  rollback_free = true;
                  if (!req_win_ok && topo_same)
                    {
                      *out_err = OS_DMA_UNREACHABLE;
                    }
                  else
                    {
                      retry_mismatch = true;
                    }
                }
            }
          else
            {
              rollback_free = true;
            }
        }
      if (!rollback_free)
        {
          os_dma_priv_unpin_slot_locked(snap.slot);
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

      if (rollback_free)
        {
          /* Keep active_ops pinned across rollback free so slot stays alive. */
          (void)os_dma_priv_backend_free(&snap.slot->backend,
                                         snap.use_krn_heap, ptr);
          flags = spin_lock_irqsave(&g_os_dma_lock);
          if (retry_mismatch && snap.slot->active &&
              snap.slot->generation == snap.gen)
            {
              if (attempt < DMA_POLICY_RETRY_MAX)
                {
                  snapshot_slot_locked(snap.slot, snap.line_any_cpu,
                                       snap.line_master_mask, &snap);
                  spin_unlock_irqrestore(&g_os_dma_lock, flags);
                  continue;
                }
              *out_err = OS_BUSY;
            }
          os_dma_priv_unpin_slot_locked(snap.slot);
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          return NULL;
        }
      if (ptr != NULL)
        {
          if (out_dma != NULL)
            {
              *out_dma = resolved_dma;
            }
          if (out_alloc_bytes != NULL)
            {
              *out_alloc_bytes = aligned_bytes;
            }
          *out_err = OS_OK;
        }
      return ptr;
    }

  return NULL;
}

os_result os_dma_priv_alloc(uint8_t master_id, os_dma_alloc_policy policy,
                            size_t bytes, size_t align, bool zero_and_clean,
                            uint8_t **out_cpu_addr, uintptr_t *out_dma_addr,
                            size_t *out_alloc_bytes)
{
  dma_heap_cand_key small_cands[DMA_SMALL_CAND_CAP];
  dma_heap_cand_key *cands = small_cands;
  bool cands_on_heap = false;
  uint32_t cand_count = 0u;
  uint16_t max_master_line = 0u;
  bool has_topo = false;
  bool any_cpu;
  uint64_t master_bit;
  os_result res;
  uint32_t i;

  clear_alloc_outputs(out_cpu_addr, out_dma_addr);
  if (out_alloc_bytes != NULL)
    {
      *out_alloc_bytes = 0u;
    }
  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (master_id >= OS_DMA_MAX_MASTERS ||
      (policy != OS_DMA_ALLOC_FAST && policy != OS_DMA_ALLOC_LARGE) ||
      bytes == 0u || out_cpu_addr == NULL ||
      !os_dma_priv_align_arg_valid(align))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  any_cpu = (master_id == OS_DMA_MASTER_CPU);
  master_bit = any_cpu ? 0ULL : (UINT64_C(1) << master_id);
  res = acquire_heap_candidates(master_id, small_cands, &cands,
                                &cands_on_heap, &cand_count,
                                &max_master_line, &has_topo);
  (void)max_master_line;
  if (res.code != OS_OK)
    {
      return res;
    }
  if (cand_count == 0u)
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  sort_heap_candidates(cands, cand_count, policy);
  res = dma_res(OS_NO_MEMORY);

  for (i = 0u; i < cand_count; i++)
    {
      dma_heap_slot *slot = cands[i].slot;
      dma_slot_alloc_snap snap;
      bool skip = false;
      uint16_t slot_err = OS_NO_MEMORY;
      uint8_t *ptr;
      irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);

      if (!slot->active || slot->alloc_count == UINT32_MAX ||
          (!any_cpu && (slot->master_mask & master_bit) == 0ULL))
        {
          os_dma_priv_unpin_slot_locked(slot);
          skip = true;
        }
      else
        {
          snapshot_slot_locked(slot, any_cpu, master_bit, &snap);
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      if (skip)
        {
          continue;
        }

      ptr = dma_alloc_from_slot(&snap, bytes, align, zero_and_clean,
                                !any_cpu, master_bit, NULL, out_dma_addr,
                                out_alloc_bytes, &slot_err);
      if (ptr != NULL || slot_err == OS_BUSY)
        {
          uint32_t j;
          if (i + 1u < cand_count)
            {
              flags = spin_lock_irqsave(&g_os_dma_lock);
              for (j = i + 1u; j < cand_count; j++)
                {
                  os_dma_priv_unpin_slot_locked(cands[j].slot);
                }
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
            }
          if (ptr != NULL)
            {
              *out_cpu_addr = ptr;
              res = OS_RESULT_OK;
            }
          else
            {
              res = dma_res(OS_BUSY);
            }
          break;
        }
      if (slot_err == OS_CONFIG_CONFLICT)
        {
          res = dma_res(OS_CONFIG_CONFLICT);
        }
    }

  if (cands_on_heap)
    {
      os_typed_free(cands);
    }
  return res;
}

os_result os_dma_alloc(uint8_t master_id, os_dma_alloc_policy policy,
                       size_t bytes, size_t align,
                       uint8_t **out_cpu_addr, uintptr_t *out_dma_addr)
{
  return os_dma_priv_alloc(master_id, policy, bytes, align, true,
                           out_cpu_addr, out_dma_addr, NULL);
}

os_result os_dma_alloc_from_heap(const char *heap_name, size_t bytes,
                                 size_t align, uint8_t **out_cpu_addr,
                                 uintptr_t *out_dma_addr)
{
  dma_slot_alloc_snap snap;
  dma_heap_slot *h;
  bool found = false;
  uint16_t slot_err = OS_NO_MEMORY;
  uint8_t *ptr;
  irqstate_t flags;

  clear_alloc_outputs(out_cpu_addr, out_dma_addr);
  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (heap_name == NULL || heap_name[0] == '\0' || bytes == 0u ||
      out_cpu_addr == NULL || !os_dma_priv_align_arg_valid(align))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  if (!g_os_dma_has_topology)
    {
      return dma_unlock_res(flags, OS_UNAVAILABLE);
    }
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && os_typed_ascii_ieq(h->name, heap_name))
        {
          if (h->active_ops == UINT32_MAX)
            {
              return dma_unlock_res(flags, OS_BUSY);
            }
          if (h->alloc_count == UINT32_MAX)
            {
              return dma_unlock_res(flags, OS_NO_MEMORY);
            }
          h->active_ops++;
          snapshot_slot_locked(h, false, h->master_mask, &snap);
          found = true;
          break;
        }
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (!found)
    {
      return dma_res(OS_NOT_FOUND);
    }
  ptr = dma_alloc_from_slot(&snap, bytes, align, true, false, 0ULL, NULL,
                            out_dma_addr, NULL, &slot_err);
  if (ptr == NULL)
    {
      return dma_res(slot_err);
    }
  *out_cpu_addr = ptr;
  return OS_RESULT_OK;
}

typedef enum dma_slot_filter_mode
{
  DMA_SLOT_FILTER_WIN_FIXED = 0u,
  DMA_SLOT_FILTER_WIN_KRN   = 1u,
  DMA_SLOT_FILTER_TIER      = 2u
} dma_slot_filter_mode;

static bool slot_matches_filter_locked(const dma_heap_slot *h,
                                       dma_slot_filter_mode mode,
                                       const os_memory_window *win,
                                       uint8_t tier)
{
  if (!h->active)
    {
      return false;
    }

  switch (mode)
    {
      case DMA_SLOT_FILTER_WIN_FIXED:
        return !h->use_krn_heap && h->size > 0u &&
               os_dma_priv_span_in_window(win, h->cpu_base, h->size);

      case DMA_SLOT_FILTER_WIN_KRN:
        return h->use_krn_heap &&
               (h->size == 0u ||
                os_dma_priv_span_in_window(win, h->cpu_base, h->size));

      case DMA_SLOT_FILTER_TIER:
        return h->preference == tier;

      default:
        return false;
    }
}

static const os_memory_window *find_live_window_locked(const char *domain_name)
{
  uint32_t w;

  if (g_os_dma_windows == NULL || domain_name == NULL)
    {
      return NULL;
    }
  for (w = 0u; w < g_os_dma_window_count; w++)
    {
      if (g_os_dma_windows[w].name != NULL &&
          os_typed_ascii_ieq(g_os_dma_windows[w].name, domain_name))
        {
          return &g_os_dma_windows[w];
        }
    }
  return NULL;
}

static os_result acquire_filtered_slots(
    dma_slot_filter_mode mode, const char *domain_name, uint8_t tier,
    dma_heap_slot *small_buf[DMA_SMALL_CAND_CAP],
    dma_heap_slot ***out_slots, bool *out_heap_alloc,
    uint32_t *out_count, bool *out_has_topo,
    os_memory_window *out_win)
{
  dma_heap_slot **buf = small_buf;
  uint32_t cap = DMA_SMALL_CAND_CAP;
  bool is_heap = false;
  uint16_t err = OS_OK;
  irqstate_t flags;

  *out_slots = small_buf;
  *out_heap_alloc = false;
  *out_count = 0u;
  *out_has_topo = false;
  if (out_win != NULL)
    {
      memset(out_win, 0, sizeof(*out_win));
    }

  for (;;)
    {
      dma_heap_slot *h;
      os_memory_window resolved_win;
      const os_memory_window *filter_win = NULL;
      uint32_t match_count = 0u;

      flags = spin_lock_irqsave(&g_os_dma_lock);
      if (g_os_dma_topology_updating)
        {
          err = OS_BUSY;
          goto exit_locked;
        }
      if (!g_os_dma_has_topology)
        {
          goto exit_locked;
        }

      if (domain_name != NULL)
        {
          const os_memory_window *live_win = find_live_window_locked(domain_name);
          if (live_win == NULL || live_win->size == 0u)
            {
              err = OS_DMA_UNREACHABLE;
              goto exit_locked;
            }
          if ((live_win->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
            {
              err = OS_PERMISSION_DENIED;
              goto exit_locked;
            }
          resolved_win = *live_win;
          resolved_win.name = NULL;
          filter_win = &resolved_win;
        }

      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (slot_matches_filter_locked(h, mode, filter_win, tier))
            {
              if (h->active_ops == UINT32_MAX)
                {
                  err = OS_BUSY;
                  goto exit_locked;
                }
              match_count++;
            }
        }

      if (match_count > cap)
        {
          uint32_t new_cap = (match_count <= UINT32_MAX - 4u)
                               ? (match_count + 4u)
                               : match_count;
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          if (is_heap)
            {
              os_typed_free(buf);
              buf = small_buf;
              is_heap = false;
            }
          if ((size_t)new_cap > SIZE_MAX / sizeof(dma_heap_slot *) ||
              (buf = (dma_heap_slot **)os_typed_malloc(
                 (size_t)new_cap * sizeof(dma_heap_slot *))) == NULL)
            {
              return dma_res(OS_NO_MEMORY);
            }
          cap = new_cap;
          is_heap = true;
          continue;
        }

      match_count = 0u;
      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
        {
          if (slot_matches_filter_locked(h, mode, filter_win, tier))
            {
              h->active_ops++;
              buf[match_count++] = h;
            }
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

      *out_has_topo = true;
      if (out_win != NULL && filter_win != NULL)
        {
          *out_win = resolved_win;
        }
      if (match_count == 0u && is_heap)
        {
          os_typed_free(buf);
          buf = small_buf;
          is_heap = false;
        }
      *out_slots = buf;
      *out_heap_alloc = is_heap;
      *out_count = match_count;
      return OS_RESULT_OK;
    }

exit_locked:
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  if (is_heap)
    {
      os_typed_free(buf);
    }
  return err == OS_OK ? OS_RESULT_OK : dma_res(err);
}

static os_result try_alloc_filtered_slots(
    dma_heap_slot *const *slots, uint32_t count, size_t bytes, size_t align,
    const os_memory_window *req_win, uint16_t default_fail_err,
    uint8_t **out_cpu_addr)
{
  bool saw_no_mem = false;
  bool saw_conflict = false;
  uint32_t i;

  for (i = 0u; i < count; i++)
    {
      dma_heap_slot *slot = slots[i];
      dma_slot_alloc_snap snap;
      bool skip = false;
      uint16_t slot_err = OS_NO_MEMORY;
      uint8_t *ptr;
      irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);

      if (!slot->active || slot->alloc_count == UINT32_MAX)
        {
          if (slot->active && slot->alloc_count == UINT32_MAX)
            {
              saw_no_mem = true;
            }
          os_dma_priv_unpin_slot_locked(slot);
          skip = true;
        }
      else
        {
          snapshot_slot_locked(slot, true, 0ULL, &snap);
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      if (skip)
        {
          continue;
        }

      ptr = dma_alloc_from_slot(&snap, bytes, align, true, false, 0ULL,
                                req_win, NULL, NULL, &slot_err);
      if (ptr != NULL || slot_err == OS_BUSY)
        {
          uint32_t j;
          if (i + 1u < count)
            {
              flags = spin_lock_irqsave(&g_os_dma_lock);
              for (j = i + 1u; j < count; j++)
                {
                  os_dma_priv_unpin_slot_locked(slots[j]);
                }
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
            }
          if (ptr != NULL)
            {
              *out_cpu_addr = ptr;
              return OS_RESULT_OK;
            }
          return dma_res(OS_BUSY);
        }
      if (slot_err == OS_CONFIG_CONFLICT)
        {
          saw_conflict = true;
        }
      else if (slot_err == OS_NO_MEMORY)
        {
          saw_no_mem = true;
        }
    }

  if (saw_conflict)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (saw_no_mem)
    {
      return dma_res(OS_NO_MEMORY);
    }
  return dma_res(default_fail_err);
}

os_result os_dma_priv_alloc_in_named_window(const char *domain_name,
                                            size_t bytes, size_t align,
                                            uint8_t **out_cpu_addr)
{
  dma_heap_slot *small_slots[DMA_SMALL_CAND_CAP];
  dma_heap_slot **slots = small_slots;
  os_memory_window win_copy;
  bool on_heap = false;
  uint32_t count = 0u;
  bool has_topo = false;
  os_result res;

  if (out_cpu_addr != NULL)
    {
      *out_cpu_addr = NULL;
    }
  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (domain_name == NULL || domain_name[0] == '\0' || bytes == 0u ||
      out_cpu_addr == NULL || !os_dma_priv_align_arg_valid(align))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  /* Stage 1: resolve live window internally (without pinning g_os_dma_view as
   * exposed) and pin fixed-range active heaps strictly contained in it.
   */
  res = acquire_filtered_slots(DMA_SLOT_FILTER_WIN_FIXED, domain_name, 0u,
                               small_slots, &slots, &on_heap, &count,
                               &has_topo, &win_copy);
  if (res.code != OS_OK)
    {
      return res;
    }
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }
  if (count > 0u)
    {
      res = try_alloc_filtered_slots(slots, count, bytes, align, &win_copy,
                                     OS_NO_MEMORY, out_cpu_addr);
      if (on_heap)
        {
          os_typed_free(slots);
        }
      return res;
    }

  /* Stage 2: only probe use_krn_heap slots when zero fixed-range heaps
   * cover the resolved window; req_win enforcement rejects outside pointers.
   */
  res = acquire_filtered_slots(DMA_SLOT_FILTER_WIN_KRN, domain_name, 0u,
                               small_slots, &slots, &on_heap, &count,
                               &has_topo, &win_copy);
  if (res.code != OS_OK)
    {
      return res;
    }
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }
  if (count == 0u)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  res = try_alloc_filtered_slots(slots, count, bytes, align, &win_copy,
                                 OS_DMA_UNREACHABLE, out_cpu_addr);
  if (on_heap)
    {
      os_typed_free(slots);
    }
  return res;
}

os_result os_dma_priv_alloc_tier(os_dma_heap_tier tier,
                                 size_t bytes, size_t align,
                                 uint8_t **out_cpu_addr)
{
  dma_heap_slot *small_slots[DMA_SMALL_CAND_CAP];
  dma_heap_slot **slots = small_slots;
  bool on_heap = false;
  uint32_t count = 0u;
  bool has_topo = false;
  os_result res;

  if (out_cpu_addr != NULL)
    {
      *out_cpu_addr = NULL;
    }
  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (bytes == 0u || out_cpu_addr == NULL ||
      !os_dma_priv_align_arg_valid(align) ||
      (uint8_t)tier > (uint8_t)OS_DMA_HEAP_ONCHIP_DEDICATED)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_filtered_slots(DMA_SLOT_FILTER_TIER, NULL, (uint8_t)tier,
                               small_slots, &slots, &on_heap, &count,
                               &has_topo, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }
  if (count == 0u)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  res = try_alloc_filtered_slots(slots, count, bytes, align, NULL,
                                 OS_NO_MEMORY, out_cpu_addr);
  if (on_heap)
    {
      os_typed_free(slots);
    }
  return res;
}

os_result os_dma_free(uint8_t *cpu_addr)
{
  irqstate_t flags;
  dma_heap_slot *target = NULL;
  dma_heap_slot *krn_slot = NULL;
  dma_heap_slot *h;
  uint32_t gen;
  bool use_krn;
  os_result free_res;

  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (cpu_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      if (h->use_krn_heap)
        {
          krn_slot = h;
          continue;
        }
      if (h->size > 0u && (uintptr_t)cpu_addr >= h->cpu_base &&
          ((uintptr_t)cpu_addr - h->cpu_base) < h->size)
        {
          target = h;
          break;
        }
    }
  if (target == NULL && krn_slot != NULL &&
      os_dma_priv_backend_krn_matches(krn_slot->cpu_base, krn_slot->size,
                                      (uintptr_t)cpu_addr))
    {
      target = krn_slot;
    }
  if (target == NULL)
    {
      return dma_unlock_res(flags, OS_NOT_FOUND);
    }
  if (target->alloc_count == 0u)
    {
      return dma_unlock_res(flags, OS_INVALID_ARGUMENT);
    }
  if (target->active_ops == UINT32_MAX)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }

  target->active_ops++;
  gen = target->generation;
  use_krn = target->use_krn_heap;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  free_res = os_dma_priv_backend_free(&target->backend, use_krn, cpu_addr);

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (free_res.code == OS_OK && target->active && target->generation == gen &&
      target->alloc_count > 0u)
    {
      target->alloc_count--;
    }
  os_dma_priv_unpin_slot_locked(target);
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return free_res;
}

static uint32_t measure_slot_bounce_block(dma_heap_slot *slot,
                                          uint16_t max_line, size_t base_gran)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  uint16_t slot_line;
  uint8_t pref;
  bool use_krn;
  size_t largest = 0u;
  size_t gran = base_gran;
  size_t reserve = 0u;
  size_t avail;
  size_t cap;

  if (!slot->active)
    {
      os_dma_priv_unpin_slot_locked(slot);
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return 0u;
    }
  use_krn = slot->use_krn_heap;
  slot_line = use_krn ? max_line : slot->cache_line_bytes;
  pref = slot->preference;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if ((size_t)slot_line > gran)
    {
      gran = (size_t)slot_line;
    }
  os_dma_priv_backend_stats(&slot->backend, use_krn, NULL, NULL, &largest);
  reserve = os_dma_priv_backend_bounce_reserve(gran, base_gran);

  flags = spin_lock_irqsave(&g_os_dma_lock);
  os_dma_priv_unpin_slot_locked(slot);
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  avail = largest > reserve ? (largest - reserve) : 0u;
  avail = (avail >= DMA_BOUNCE_STEP_UNIT_BYTES)
            ? ((avail / DMA_BOUNCE_STEP_UNIT_BYTES) * DMA_BOUNCE_STEP_UNIT_BYTES)
            : ((avail / gran) * gran);
  cap = (use_krn || pref <= 1u) ? DMA_BOUNCE_CAP_PRIMARY_BYTES
                                : DMA_BOUNCE_CAP_DEDICATED_BYTES;
  return (uint32_t)(avail > cap ? cap : avail);
}

uint32_t os_dma_max_bounce_block(uint8_t master_id)
{
  dma_heap_cand_key small_cands[DMA_SMALL_CAND_CAP];
  dma_heap_cand_key *cands = small_cands;
  bool cands_on_heap = false;
  uint32_t cand_count = 0u;
  uint16_t max_line = 0u;
  bool has_topo = false;
  size_t base_gran;
  uint32_t best = 0u;
  uint32_t i;

  if (master_id == 0u || master_id >= OS_DMA_MAX_MASTERS ||
      os_typed_in_bad_thread_context() ||
      acquire_heap_candidates(master_id, small_cands, &cands, &cands_on_heap,
                              &cand_count, &max_line, &has_topo).code != OS_OK ||
      cand_count == 0u)
    {
      return 0u;
    }

  base_gran = (size_t)os_typed_dma_align_bytes();
  if (alignof(max_align_t) > base_gran)
    {
      base_gran = alignof(max_align_t);
    }
  base_gran = os_typed_next_pow2_size(base_gran);
  if (base_gran == 0u)
    {
      base_gran = alignof(max_align_t);
    }

  for (i = 0u; i < cand_count; i++)
    {
      uint32_t avail = measure_slot_bounce_block(cands[i].slot, max_line,
                                                 base_gran);
      if (avail > best)
        {
          best = avail;
        }
    }
  if (cands_on_heap)
    {
      os_typed_free(cands);
    }
  return best;
}
