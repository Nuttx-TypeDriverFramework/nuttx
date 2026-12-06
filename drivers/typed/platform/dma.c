#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/internal.h>

#include <nuttx/typed/dma.h>
#ifdef __NuttX__
#  include <assert.h>
#  include <nuttx/mm/mm.h>
#endif
#include <stdio.h>
#include <string.h>

#define OS_DMA_VALID_ACCESS_MASK \
  ((uint8_t)(OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE))

#define OS_DMA_MAPPING_ACTIVE_MAGIC UINT32_C(0x444D414D) /* "DMAM" */
#define OS_DMA_MAP_FLAG_BOUNCED     UINT8_C(1u << 0)
#define OS_DMA_MAP_FLAG_COHERENT    UINT8_C(1u << 1)
#define OS_DMA_MAP_FLAG_COMPLETED   UINT8_C(1u << 2)

#define DMA_SMALL_CAND_CAP          16u

static inline void *dma_meta_zalloc(size_t bytes)
{
  return os_typed_zalloc(bytes);
}

static inline void *dma_meta_malloc(size_t bytes)
{
  return os_typed_malloc(bytes);
}

static inline void dma_meta_free(void *ptr)
{
  os_typed_free(ptr);
}

#ifdef __NuttX__
typedef struct dma_heap_backend
{
  struct mm_heap_s *mm_heap;
  struct mm_heap_s *heap_owner;
} dma_heap_backend;
#else
#  define HOST_DMA_HDR_MAGIC_ALLOC UINT32_C(0x444D4141)
#  define HOST_DMA_HDR_MAGIC_FREE  UINT32_C(0x444D4146)

typedef struct host_dma_block
{
  uint32_t magic;
  uint32_t reserved;
  size_t block_size;
  struct host_dma_block *prev;
  struct host_dma_block *next;
#  if UINTPTR_MAX <= UINT32_MAX
  uint32_t pad32[3];
#  endif
} host_dma_block;

_Static_assert(sizeof(host_dma_block) == 32u,
               "host_dma_block must occupy exactly one 32B cache line");

typedef struct dma_heap_backend
{
  host_dma_block *head;
  uintptr_t arena_start;
  uintptr_t arena_end;
} dma_heap_backend;
#endif

typedef struct dma_heap_slot
{
  struct dma_heap_slot *next;
  struct dma_heap_slot *retire_next;
  uintptr_t cpu_base;
  uintptr_t dma_base;
  size_t size;
  uint64_t master_mask;
  uint32_t alloc_count;
  uint32_t active_ops;
  uint32_t generation;
  uint16_t cache_line_bytes;
  uint8_t cache_policy;
  uint8_t preference;
  bool use_krn_heap;
  bool is_external;
  bool active;
  bool marked_keep;
  bool retiring;
  dma_heap_backend backend;
#ifndef __NuttX__
  spinlock_t heap_lock;
#endif
  char name[];
} dma_heap_slot;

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

typedef struct dma_heap_cand_key
{
  dma_heap_slot *slot;
  size_t sort_size;
  uint16_t order_idx;
  uint8_t preference;
  uint8_t specificity;
} dma_heap_cand_key;

/* Two orthogonal dynamically-sized structures (zero hard static limits):
 * 1) g_windows        : KRN_HEAP-allocated chip-wide physical address map
 *                       (os_memory_window[N] + exact-length packed NUL strings)
 * 2) g_dma_heaps_head : KRN_HEAP-allocated linked list of independent free RAM heaps
 *                       (each dma_heap_slot carries exact-length char name[])
 *
 * Active DMA mappings are caller-owned opaque os_dma_mapping structs tracked
 * globally only by an O(1) active counter g_active_mappings.
 */
static spinlock_t g_dma_lock = SP_UNLOCKED;
static os_memory_window *g_windows;
static uint32_t g_window_count;
static const os_cache_ops *g_cache_ops;
static os_memory_topology g_topology_copy;
static bool g_has_topology;
static bool g_topology_updating;
static uint32_t g_active_mappings;
static dma_heap_slot *g_dma_heaps_head;
static uint32_t g_dma_heap_count;

static inline os_result dma_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_MEMORY, 0u, 0u);
}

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

static size_t next_pow2_size(size_t v)
{
  size_t p = 1u;

  if (v == 0u)
    {
      return 1u;
    }

  if ((v & (v - 1u)) == 0u)
    {
      return v;
    }

  while (p < v)
    {
      if (p > (SIZE_MAX / 2u))
        {
          return 0u;
        }
      p <<= 1u;
    }

  return p;
}

static dma_heap_slot *alloc_heap_slot_with_name(const char *name)
{
  size_t name_len;
  dma_heap_slot *node;

  if (name == NULL || name[0] == '\0')
    {
      return NULL;
    }

  name_len = strlen(name);
  if (name_len >= SIZE_MAX - sizeof(dma_heap_slot))
    {
      return NULL;
    }

  node = (dma_heap_slot *)dma_meta_zalloc(sizeof(dma_heap_slot) +
                                          name_len + 1u);
  if (node == NULL)
    {
      return NULL;
    }

  memcpy(node->name, name, name_len + 1u);
  return node;
}

static bool any_heap_op_active_locked(void)
{
  const dma_heap_slot *h;

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active_ops > 0u)
        {
          return true;
        }
    }

  return false;
}

static const os_memory_window *find_window_in_array(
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

static bool lookup_live_window_snapshot(uintptr_t addr,
                                        size_t len,
                                        os_memory_window *out_copy,
                                        const os_cache_ops **out_cache_ops,
                                        bool *out_has_topo)
{
  irqstate_t flags;
  const os_memory_window *w = NULL;

  flags = spin_lock_irqsave(&g_dma_lock);
  if (out_has_topo != NULL)
    {
      *out_has_topo = g_has_topology;
    }
  if (out_cache_ops != NULL)
    {
      *out_cache_ops = g_has_topology ? g_cache_ops : NULL;
    }
  if (g_has_topology)
    {
      w = find_window_in_array(g_windows, g_window_count, addr, len);
      if (w != NULL && out_copy != NULL)
        {
          *out_copy = *w;
        }
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return w != NULL;
}

static bool validate_window_policy_fields(uintptr_t cpu_base,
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

static bool validate_cache_ops_for_policy(const os_cache_ops *cache_ops,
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

static os_result cache_clean_invalidate_span(const os_cache_ops *cache_ops,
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

static bool cache_align_range(uintptr_t addr,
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

/* =========================================================================
 * Independent Multi-Heap Backend (NuttX mm_heap_s vs Host coalescing arena)
 * =========================================================================
 */

#ifdef __NuttX__

static bool dma_backend_init(const char *stable_name,
                             uintptr_t cpu_base,
                             size_t size,
                             dma_heap_backend *out)
{
  struct mm_heap_config_s cfg;
  struct mm_heap_s *owner = KRN_HEAP;
  struct mm_heap_s *heap = NULL;

  memset(out, 0, sizeof(*out));
  if (size < 64u)
    {
      return false;
    }

  if (owner != NULL)
    {
      memset(&cfg, 0, sizeof(cfg));
      cfg.heap = owner;
      cfg.name = stable_name != NULL ? stable_name : "dma_heap";
      cfg.start = (void *)cpu_base;
      cfg.size = size;
      cfg.nokasan = false;
      heap = mm_initialize_heap(&cfg);
      if (heap != NULL)
        {
          out->mm_heap = heap;
          out->heap_owner = owner;
          return true;
        }
    }

  /* Fallback: place struct mm_heap_s inline inside the window when KRN_HEAP
   * is unavailable or exhausted (require ample room for mm_heap_s + nodes).
   */
  if (size >= 2048u)
    {
      memset(&cfg, 0, sizeof(cfg));
      cfg.heap = NULL;
      cfg.name = stable_name != NULL ? stable_name : "dma_heap";
      cfg.start = (void *)cpu_base;
      cfg.size = size;
      cfg.nokasan = false;
      heap = mm_initialize_heap(&cfg);
      if (heap != NULL)
        {
          out->mm_heap = heap;
          out->heap_owner = NULL;
          return true;
        }
    }

  return false;
}

static void dma_backend_destroy(dma_heap_backend *backend)
{
  if (backend == NULL || backend->mm_heap == NULL)
    {
      return;
    }

  mm_uninitialize(backend->mm_heap);
  if (backend->heap_owner != NULL)
    {
      mm_free(backend->heap_owner, backend->mm_heap);
    }

  backend->mm_heap = NULL;
  backend->heap_owner = NULL;
}

#else /* !__NuttX__ (Host ASan coalescing sub-allocator) */

static bool dma_backend_init(const char *stable_name,
                             uintptr_t cpu_base,
                             size_t size,
                             dma_heap_backend *out)
{
  uintptr_t arena_start;
  size_t lead;
  size_t usable;

  (void)stable_name;
  memset(out, 0, sizeof(*out));

  if (size < sizeof(host_dma_block) + 32u ||
      cpu_base > UINTPTR_MAX - (uintptr_t)31u)
    {
      return false;
    }

  arena_start = (cpu_base + (uintptr_t)31u) & ~(uintptr_t)31u;
  lead = (size_t)(arena_start - cpu_base);
  if (lead >= size)
    {
      return false;
    }

  usable = (size - lead) & ~(size_t)31u;
  if (usable < sizeof(host_dma_block) + 32u)
    {
      return false;
    }

  out->arena_start = arena_start;
  out->arena_end = arena_start + usable;
  out->head = (host_dma_block *)arena_start;
  out->head->magic = HOST_DMA_HDR_MAGIC_FREE;
  out->head->reserved = 0u;
  out->head->block_size = usable;
  out->head->prev = NULL;
  out->head->next = NULL;
  return true;
}

static void dma_backend_destroy(dma_heap_backend *backend)
{
  if (backend != NULL)
    {
      memset(backend, 0, sizeof(*backend));
    }
}

static uint8_t *host_dma_heap_alloc(dma_heap_slot *slot,
                                    size_t eff_align,
                                    size_t aligned_bytes)
{
  irqstate_t flags;
  host_dma_block *b;
  uint8_t *result = NULL;

  flags = spin_lock_irqsave(&slot->heap_lock);
  for (b = slot->backend.head; b != NULL; b = b->next)
    {
      uintptr_t blk_addr;
      uintptr_t blk_end;
      uintptr_t payload_min;
      uintptr_t mask;
      uintptr_t p;
      uintptr_t alloc_hdr_addr;
      size_t prefix;
      size_t need_total;
      size_t suffix;
      host_dma_block *alloc_hdr;

      if (b->magic != HOST_DMA_HDR_MAGIC_FREE ||
          b->block_size < sizeof(host_dma_block))
        {
          continue;
        }

      blk_addr = (uintptr_t)b;
      blk_end = blk_addr + b->block_size;
      payload_min = blk_addr + sizeof(host_dma_block);
      mask = (uintptr_t)eff_align - 1u;

      if (payload_min > UINTPTR_MAX - mask)
        {
          continue;
        }

      p = (payload_min + mask) & ~mask;
      alloc_hdr_addr = p - sizeof(host_dma_block);
      prefix = (size_t)(alloc_hdr_addr - blk_addr);

      if (prefix > 0u && prefix < sizeof(host_dma_block))
        {
          if (p > UINTPTR_MAX - eff_align)
            {
              continue;
            }
          p += (uintptr_t)eff_align;
          alloc_hdr_addr = p - sizeof(host_dma_block);
          prefix = (size_t)(alloc_hdr_addr - blk_addr);
        }

      if (p > blk_end || (size_t)(blk_end - p) < aligned_bytes)
        {
          continue;
        }

      if (prefix >= sizeof(host_dma_block))
        {
          host_dma_block *orig_next = b->next;
          size_t rem_total = (size_t)(blk_end - alloc_hdr_addr);

          b->block_size = prefix;
          alloc_hdr = (host_dma_block *)alloc_hdr_addr;
          alloc_hdr->magic = HOST_DMA_HDR_MAGIC_ALLOC;
          alloc_hdr->reserved = 0u;
          alloc_hdr->block_size = rem_total;
          alloc_hdr->prev = b;
          alloc_hdr->next = orig_next;
          b->next = alloc_hdr;
          if (orig_next != NULL)
            {
              orig_next->prev = alloc_hdr;
            }
        }
      else
        {
          alloc_hdr = b;
          alloc_hdr->magic = HOST_DMA_HDR_MAGIC_ALLOC;
        }

      need_total = sizeof(host_dma_block) + aligned_bytes;
      suffix = alloc_hdr->block_size - need_total;
      if (suffix >= sizeof(host_dma_block))
        {
          host_dma_block *tail =
            (host_dma_block *)((uintptr_t)alloc_hdr + need_total);
          host_dma_block *after = alloc_hdr->next;

          tail->magic = HOST_DMA_HDR_MAGIC_FREE;
          tail->reserved = 0u;
          tail->block_size = suffix;
          tail->prev = alloc_hdr;
          tail->next = after;
          alloc_hdr->block_size = need_total;
          alloc_hdr->next = tail;
          if (after != NULL)
            {
              after->prev = tail;
            }
        }

      result = (uint8_t *)p;
      break;
    }
  spin_unlock_irqrestore(&slot->heap_lock, flags);
  return result;
}

static os_result host_dma_heap_free(dma_heap_slot *slot, uint8_t *cpu_addr)
{
  irqstate_t flags;
  host_dma_block *b;
  os_result res = dma_res(OS_INVALID_ARGUMENT);

  flags = spin_lock_irqsave(&slot->heap_lock);
  for (b = slot->backend.head; b != NULL; b = b->next)
    {
      if ((uintptr_t)b + sizeof(host_dma_block) == (uintptr_t)cpu_addr)
        {
          if (b->magic != HOST_DMA_HDR_MAGIC_ALLOC)
            {
              /* Double-free or corrupted header */
              res = dma_res(OS_INVALID_ARGUMENT);
              break;
            }

          b->magic = HOST_DMA_HDR_MAGIC_FREE;

          if (b->next != NULL && b->next->magic == HOST_DMA_HDR_MAGIC_FREE)
            {
              host_dma_block *nxt = b->next;
              b->block_size += nxt->block_size;
              b->next = nxt->next;
              if (b->next != NULL)
                {
                  b->next->prev = b;
                }
            }

          if (b->prev != NULL && b->prev->magic == HOST_DMA_HDR_MAGIC_FREE)
            {
              host_dma_block *prv = b->prev;
              prv->block_size += b->block_size;
              prv->next = b->next;
              if (prv->next != NULL)
                {
                  prv->next->prev = prv;
                }
            }

          res = OS_RESULT_OK;
          break;
        }
    }
  spin_unlock_irqrestore(&slot->heap_lock, flags);
  return res;
}

static void host_dma_heap_stats(dma_heap_slot *slot,
                                size_t *out_free,
                                size_t *out_largest)
{
  irqstate_t flags;
  host_dma_block *b;
  size_t free_sum = 0u;
  size_t largest = 0u;

  flags = spin_lock_irqsave(&slot->heap_lock);
  for (b = slot->backend.head; b != NULL; b = b->next)
    {
      if (b->magic == HOST_DMA_HDR_MAGIC_FREE)
        {
          size_t avail = b->block_size > sizeof(host_dma_block)
                           ? (b->block_size - sizeof(host_dma_block))
                           : 0u;
          free_sum += avail;
          if (avail > largest)
            {
              largest = avail;
            }
        }
    }
  spin_unlock_irqrestore(&slot->heap_lock, flags);

  *out_free = free_sum;
  *out_largest = largest;
}

#endif /* __NuttX__ */

/* =========================================================================
 * Multi-Heap Public Primitives & Lifecycle (Dynamic Linked List)
 * =========================================================================
 */

static void unlink_retiring_heaps_locked(void)
{
  dma_heap_slot **pp = &g_dma_heaps_head;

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

static void destroy_and_free_retired_list(dma_heap_slot *retire_head)
{
  dma_heap_slot *cur;

  /* Phase A (outside g_dma_lock): destroy backends while node->name is intact
   * so NuttX procfs_unregister_meminfo() can safely reference the name string.
   */
  for (cur = retire_head; cur != NULL; cur = cur->retire_next)
    {
      if (!cur->is_external)
        {
          dma_backend_destroy(&cur->backend);
        }
    }
}

static void free_retired_nodes(dma_heap_slot *retire_head)
{
  while (retire_head != NULL)
    {
      dma_heap_slot *next = retire_head->retire_next;
      dma_meta_free(retire_head);
      retire_head = next;
    }
}

void os_dma_reset_heaps(void)
{
  dma_heap_slot *retire_head = NULL;
  dma_heap_slot *h;
  uint32_t remaining_active = 0u;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return;
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (g_topology_updating)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return;
    }
  g_topology_updating = true;

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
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
          /* Never destroy a node with an in-flight mm_* operation */
          remaining_active++;
          continue;
        }

      /* Keep node->name intact until dma_backend_destroy() finishes
       * unregistering any /proc/meminfo reference outside g_dma_lock.
       */
      h->active = false;
      h->generation++;
      h->retiring = true;
      h->retire_next = retire_head;
      retire_head = h;
    }

  g_dma_heap_count = remaining_active;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  destroy_and_free_retired_list(retire_head);

  flags = spin_lock_irqsave(&g_dma_lock);
  unlink_retiring_heaps_locked();
  g_topology_updating = false;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  free_retired_nodes(retire_head);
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

  flags = spin_lock_irqsave(&g_dma_lock);
  if (g_topology_updating)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return;
    }
  g_topology_updating = true;

  old_windows = g_windows;
  g_windows = NULL;
  g_window_count = 0u;
  g_has_topology = false;
  g_cache_ops = NULL;
  g_active_mappings = 0u;
  memset(&g_topology_copy, 0, sizeof(g_topology_copy));

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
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
  g_dma_heap_count = remaining_active;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  dma_meta_free(old_windows);
  destroy_and_free_retired_list(retire_head);

  flags = spin_lock_irqsave(&g_dma_lock);
  unlink_retiring_heaps_locked();
  g_topology_updating = false;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  free_retired_nodes(retire_head);
}

static bool ranges_overlap(uintptr_t a_base,
                           size_t a_size,
                           uintptr_t b_base,
                           size_t b_size)
{
  uintptr_t a_end;
  uintptr_t b_end;

  if (a_size == 0u || b_size == 0u)
    {
      return false;
    }

  a_end = a_base + (a_size - 1u);
  b_end = b_base + (b_size - 1u);
  return (a_base <= b_end && b_base <= a_end);
}

static void finish_topology_update_unlock(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  g_topology_updating = false;
  spin_unlock_irqrestore(&g_dma_lock, flags);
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
      if (!validate_window_policy_fields(w->cpu_base, w->size, w->access,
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

              w = find_window_in_array(topo->windows, topo->window_count,
                                       hd->cpu_base, hd->size);
              if (w == NULL ||
                  (w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
                  !validate_cache_ops_for_policy(topo->cache_ops, w->cache_policy))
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
                  if (ranges_overlap(plan[j].cpu_base, plan[j].size,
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

          w = find_window_in_array(topo->windows, topo->window_count,
                                   hd->cpu_base, hd->size);
          if (w == NULL ||
              (w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
              (w->master_mask & hd->master_mask) != hd->master_mask ||
              !validate_cache_ops_for_policy(topo->cache_ops, w->cache_policy))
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
              if (ranges_overlap(plan[j].cpu_base, plan[j].size,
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
              dma_backend_destroy(&plan[i].created_slot->backend);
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
  flags = spin_lock_irqsave(&g_dma_lock);
  if (g_topology_updating || g_active_mappings > 0u ||
      any_heap_op_active_locked())
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY);
    }
  g_topology_updating = true;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Allocate temporary planning array outside g_dma_lock */
  if (topo->heap_count > 0u)
    {
      plan = (planned_heap *)dma_meta_zalloc(
          (size_t)topo->heap_count * sizeof(planned_heap));
      if (plan == NULL)
        {
          finish_topology_update_unlock();
          return dma_res(OS_NO_MEMORY);
        }
    }

  res = build_topology_plan(topo, plan, &plan_count);
  if (res.code != OS_OK)
    {
      dma_meta_free(plan);
      finish_topology_update_unlock();
      return res;
    }

  /* Pre-allocate compact window table + exact-length packed name blob outside lock */
  new_windows = (os_memory_window *)dma_meta_zalloc(wins_bytes + names_bytes);
  if (new_windows == NULL)
    {
      dma_meta_free(plan);
      finish_topology_update_unlock();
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
  flags = spin_lock_irqsave(&g_dma_lock);
  if (g_active_mappings > 0u || any_heap_op_active_locked())
    {
      g_topology_updating = false;
      spin_unlock_irqrestore(&g_dma_lock, flags);
      dma_meta_free(new_windows);
      dma_meta_free(plan);
      return dma_res(OS_BUSY);
    }

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      h->marked_keep = false;
    }

  for (i = 0u; i < plan_count; i++)
    {
      plan[i].matched_slot = NULL;
      plan[i].created_slot = NULL;
      for (h = g_dma_heaps_head; h != NULL; h = h->next)
        {
          if (!h->active || h->marked_keep)
            {
              continue;
            }
          if (h->use_krn_heap == plan[i].use_krn_heap &&
              h->cpu_base == plan[i].cpu_base &&
              h->size == plan[i].size)
            {
              plan[i].matched_slot = h;
              h->marked_keep = true;
              break;
            }
        }
    }

  /* Verify no removed heap has live allocations or in-flight ops */
  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep &&
          (h->alloc_count > 0u || h->active_ops > 0u))
        {
          g_topology_updating = false;
          spin_unlock_irqrestore(&g_dma_lock, flags);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          return dma_res(OS_BUSY);
        }
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Phase 2: Allocate and initialize new heap nodes OUTSIDE g_dma_lock */
  for (i = 0u; i < plan_count; i++)
    {
      dma_heap_slot *node;

      if (plan[i].matched_slot != NULL)
        {
          continue;
        }

      node = alloc_heap_slot_with_name(plan[i].name);
      if (node == NULL)
        {
          cleanup_created_plan_slots(plan, i);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          finish_topology_update_unlock();
          return dma_res(OS_NO_MEMORY);
        }

#ifdef __NuttX__
      if (plan[i].use_krn_heap)
        {
          node->backend.mm_heap = KRN_HEAP;
          node->backend.heap_owner = NULL;
          plan[i].created_slot = node;
          continue;
        }
#else
      if (plan[i].use_krn_heap && plan[i].cpu_base == 0u)
        {
          plan[i].created_slot = node;
          continue;
        }
#endif

      if (!dma_backend_init(node->name,
                            plan[i].cpu_base,
                            plan[i].size,
                            &node->backend))
        {
          dma_meta_free(node);
          cleanup_created_plan_slots(plan, i);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          finish_topology_update_unlock();
          return dma_res(OS_NO_MEMORY);
        }

      plan[i].created_slot = node;
    }

  /* Phase 3: Atomically commit new windows[] + heap linked list under lock */
  flags = spin_lock_irqsave(&g_dma_lock);

  if (g_active_mappings > 0u || any_heap_op_active_locked())
    {
      g_topology_updating = false;
      spin_unlock_irqrestore(&g_dma_lock, flags);
      cleanup_created_plan_slots(plan, plan_count);
      dma_meta_free(new_windows);
      dma_meta_free(plan);
      return dma_res(OS_BUSY);
    }

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && !h->marked_keep && h->alloc_count > 0u)
        {
          g_topology_updating = false;
          spin_unlock_irqrestore(&g_dma_lock, flags);
          cleanup_created_plan_slots(plan, plan_count);
          dma_meta_free(new_windows);
          dma_meta_free(plan);
          return dma_res(OS_BUSY);
        }
    }

  /* Atomically swap dynamic window table */
  old_windows = g_windows;
  g_windows = new_windows;
  g_window_count = topo->window_count;
  new_windows = NULL;

  /* Deactivate removed nodes while keeping their name buffers intact until
   * dma_backend_destroy() finishes outside g_dma_lock.
   */
  for (h = g_dma_heaps_head; h != NULL; h = h->next)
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
    dma_heap_slot **tail_pp = &g_dma_heaps_head;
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

  g_dma_heap_count = plan_count;

  g_cache_ops = topo->cache_ops;
  g_topology_copy.windows = g_windows;
  g_topology_copy.window_count = g_window_count;
  g_topology_copy.cache_ops = g_cache_ops;
  g_topology_copy.heaps = NULL;
  g_topology_copy.heap_count = 0u;
  g_has_topology = true;
  if (retire_head == NULL)
    {
      g_topology_updating = false;
    }

  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Free planning array and superseded window buffer outside lock */
  dma_meta_free(plan);
  dma_meta_free(old_windows);

  /* Phase 4 + 5: Destroy removed backends OUTSIDE lock, then unlink & free */
  if (retire_head != NULL)
    {
      destroy_and_free_retired_list(retire_head);

      flags = spin_lock_irqsave(&g_dma_lock);
      unlink_retiring_heaps_locked();
      g_topology_updating = false;
      spin_unlock_irqrestore(&g_dma_lock, flags);

      free_retired_nodes(retire_head);
    }

  return OS_RESULT_OK;
}

os_result os_dma_register_heap(const os_dma_heap_desc *desc)
{
  irqstate_t flags;
  const os_memory_window *w;
  const dma_heap_slot *h;
  dma_heap_slot *node = NULL;
  uintptr_t expected_dma;
  uint8_t win_cache_policy;
  uint16_t win_cache_line;
  bool init_ok;

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (desc == NULL ||
      desc->name == NULL ||
      desc->name[0] == '\0' ||
      desc->use_krn_heap ||
      desc->master_mask == 0ULL ||
      desc->cpu_base == 0u ||
      desc->size < 64u ||
      desc->cpu_base > UINTPTR_MAX - (desc->size - 1u) ||
      (desc->dma_base != 0u &&
       desc->dma_base > UINTPTR_MAX - (desc->size - 1u)))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_UNAVAILABLE);
    }

  if (g_topology_updating)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY);
    }

  w = find_window_in_array(g_windows, g_window_count,
                           desc->cpu_base, desc->size);
  if (w == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if ((w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_PERMISSION_DENIED);
    }

  if ((desc->master_mask & ~w->master_mask) != 0ULL ||
      !validate_cache_ops_for_policy(g_cache_ops, w->cache_policy))
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  expected_dma = w->dma_base + (desc->cpu_base - w->cpu_base);
  if (desc->dma_base != 0u && desc->dma_base != expected_dma)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      if (os_typed_ascii_ieq(h->name, desc->name) ||
          (h->size > 0u &&
           ranges_overlap(h->cpu_base, h->size,
                          desc->cpu_base, desc->size)))
        {
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_CONFIG_CONFLICT);
        }
    }

  if (g_dma_heap_count == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NO_MEMORY);
    }

  g_topology_updating = true;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Allocate node outside lock */
  node = alloc_heap_slot_with_name(desc->name);
  if (node == NULL)
    {
      finish_topology_update_unlock();
      return dma_res(OS_NO_MEMORY);
    }

  /* Initialize independent heap backend OUTSIDE g_dma_lock */
  init_ok = dma_backend_init(node->name,
                             desc->cpu_base,
                             desc->size,
                             &node->backend);
  if (!init_ok)
    {
      dma_meta_free(node);
      finish_topology_update_unlock();
      return dma_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology)
    {
      g_topology_updating = false;
      spin_unlock_irqrestore(&g_dma_lock, flags);
      dma_backend_destroy(&node->backend);
      dma_meta_free(node);
      return dma_res(OS_UNAVAILABLE);
    }

  /* Re-sync live window policy in case os_dma_update_window_policy raced */
  w = find_window_in_array(g_windows, g_window_count,
                           desc->cpu_base, desc->size);
  if (w == NULL || (w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
      !validate_cache_ops_for_policy(g_cache_ops, w->cache_policy))
    {
      g_topology_updating = false;
      spin_unlock_irqrestore(&g_dma_lock, flags);
      dma_backend_destroy(&node->backend);
      dma_meta_free(node);
      return dma_res(OS_PERMISSION_DENIED);
    }
  win_cache_policy = w->cache_policy;
  win_cache_line = w->cache_line_bytes;

  node->cpu_base = desc->cpu_base;
  node->dma_base = expected_dma;
  node->size = desc->size;
  node->master_mask = desc->master_mask;
  node->alloc_count = 0u;
  node->active_ops = 0u;
  node->generation = 1u;
  node->cache_line_bytes = win_cache_line;
  node->cache_policy = win_cache_policy;
  node->preference = desc->preference;
  node->use_krn_heap = false;
  node->is_external = false;
  node->marked_keep = false;
  node->retiring = false;
  node->retire_next = NULL;
  node->next = NULL;
#ifndef __NuttX__
  spin_lock_init(&node->heap_lock);
#endif
  node->active = true;

  {
    dma_heap_slot **tail_pp = &g_dma_heaps_head;
    while (*tail_pp != NULL)
      {
        tail_pp = &(*tail_pp)->next;
      }
    *tail_pp = node;
  }
  g_dma_heap_count++;
  g_topology_updating = false;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  return OS_RESULT_OK;
}

os_result os_dma_unregister_heap(const char *heap_name)
{
  irqstate_t flags;
  dma_heap_slot *target = NULL;
  dma_heap_slot *h;

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (heap_name == NULL || heap_name[0] == '\0')
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_UNAVAILABLE);
    }

  if (g_topology_updating)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY);
    }

  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (h->active && os_typed_ascii_ieq(h->name, heap_name))
        {
          target = h;
          break;
        }
    }

  if (target == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  if (target->use_krn_heap || target->is_external)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (target->alloc_count > 0u || target->active_ops > 0u)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY);
    }

  /* Two-phase teardown:
   * Phase 1 (locked): mark inactive & retiring while keeping target->name intact
   * so procfs_unregister_meminfo() completes safely outside g_dma_lock.
   */
  g_topology_updating = true;
  target->active = false;
  target->generation++;
  target->retiring = true;
  target->retire_next = NULL;
  if (g_dma_heap_count > 0u)
    {
      g_dma_heap_count--;
    }

  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Phase 2 (unlocked): destroy backend while target->name stays valid */
  dma_backend_destroy(&target->backend);

  /* Phase 3 (re-locked): unlink retired node & clear g_topology_updating */
  flags = spin_lock_irqsave(&g_dma_lock);
  unlink_retiring_heaps_locked();
  g_topology_updating = false;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Phase 4 (unlocked): release node metadata */
  dma_meta_free(target);
  return OS_RESULT_OK;
}

const os_memory_topology *os_dma_get_memory_topology(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  const os_memory_topology *t = g_has_topology ? &g_topology_copy : NULL;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return t;
}

uint32_t os_dma_cache_line_bytes(void)
{
  irqstate_t flags;
  uint32_t max_line = 0u;
  uint32_t i;

  flags = spin_lock_irqsave(&g_dma_lock);
  if (g_has_topology && g_windows != NULL)
    {
      for (i = 0u; i < g_window_count; i++)
        {
          if (g_windows[i].cache_policy != OS_CACHE_POLICY_NONE &&
              g_windows[i].cache_line_bytes > max_line)
            {
              max_line = g_windows[i].cache_line_bytes;
            }
        }
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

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

  if (!validate_window_policy_fields(cpu_base, size, access,
                                     cache_policy, cache_line_bytes))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_UNAVAILABLE);
    }

  if (g_topology_updating)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY);
    }

  if (!validate_cache_ops_for_policy(g_cache_ops, cache_policy))
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  for (i = 0u; i < g_window_count; i++)
    {
      if (g_windows[i].cpu_base == cpu_base && g_windows[i].size == size)
        {
          found = true;
          g_windows[i].access = access;
          g_windows[i].cache_policy = cache_policy;
          g_windows[i].cache_line_bytes = cache_line_bytes;
          break;
        }
    }

  if (!found)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  /* Refresh any already-mounted heap residing inside this window (never
   * implicitly creates heaps; heap lifecycle belongs strictly to heaps[] /
   * os_dma_register_heap()).
   */
  for (h = g_dma_heaps_head; h != NULL; h = h->next)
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

  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

uint32_t os_dma_heap_count(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  uint32_t count = g_dma_heap_count;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return count;
}

os_result os_dma_get_heap_info(uint32_t index,
                               os_dma_heap_info *out,
                               char *name_buf,
                               size_t name_buf_size)
{
  irqstate_t flags;
  uint32_t seen = 0u;
  dma_heap_slot *target = NULL;
  dma_heap_slot *h;
  size_t name_len = 0u;
  uintptr_t cpu_base = 0u;
  size_t total_bytes = 0u;
  uint64_t master_mask = 0ULL;
  uint32_t alloc_count = 0u;
  uint8_t preference = 0u;
  bool use_krn_heap = false;
#ifdef __NuttX__
  struct mm_heap_s *mm_heap = NULL;
#endif
  size_t free_bytes = 0u;
  size_t largest_free = 0u;

  if (out == NULL || (name_buf == NULL && name_buf_size > 0u))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  if (name_buf != NULL && name_buf_size > 0u)
    {
      name_buf[0] = '\0';
    }

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      if (seen == index)
        {
          target = h;
          target->active_ops++;
          name_len = strlen(target->name);
          if (name_buf != NULL && name_buf_size > 0u)
            {
              size_t copy_len = name_len < (name_buf_size - 1u)
                                  ? name_len
                                  : (name_buf_size - 1u);
              memcpy(name_buf, target->name, copy_len);
              name_buf[copy_len] = '\0';
            }
          cpu_base = target->cpu_base;
          total_bytes = target->size;
          master_mask = target->master_mask;
          alloc_count = target->alloc_count;
          preference = target->preference;
          use_krn_heap = target->use_krn_heap;
#ifdef __NuttX__
          mm_heap = use_krn_heap ? KRN_HEAP : target->backend.mm_heap;
#endif
          break;
        }
      seen++;
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (target == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

#ifdef __NuttX__
  if (mm_heap != NULL)
    {
      struct mallinfo mi = mm_mallinfo(mm_heap);
      if (use_krn_heap && total_bytes == 0u && mi.arena > 0)
        {
          total_bytes = (size_t)mi.arena;
        }
      free_bytes = mi.fordblks > 0 ? (size_t)mi.fordblks : 0u;
      largest_free = mi.mxordblk > 0 ? (size_t)mi.mxordblk : 0u;
      if (free_bytes > total_bytes)
        {
          free_bytes = total_bytes;
        }
      if (largest_free > free_bytes)
        {
          largest_free = free_bytes;
        }
    }
#else
  (void)use_krn_heap;
  if (total_bytes > 0u)
    {
      host_dma_heap_stats(target, &free_bytes, &largest_free);
      if (free_bytes > total_bytes)
        {
          free_bytes = total_bytes;
        }
      if (largest_free > free_bytes)
        {
          largest_free = free_bytes;
        }
    }
#endif

  flags = spin_lock_irqsave(&g_dma_lock);
  if (target->active_ops > 0u)
    {
      target->active_ops--;
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  out->window_name = (name_buf != NULL && name_buf_size > 0u) ? name_buf : NULL;
  out->name_len = name_len;
  out->cpu_base = cpu_base;
  out->total_bytes = total_bytes;
  out->free_bytes = free_bytes;
  out->largest_free_bytes = largest_free;
  out->used_bytes = total_bytes >= free_bytes ? (total_bytes - free_bytes) : 0u;
  out->master_mask = master_mask;
  out->alloc_count = alloc_count;
  out->preference = preference;
  return OS_RESULT_OK;
}

static uint8_t heap_tier_rank(uint8_t preference, os_dma_alloc_policy policy)
{
  if (policy == OS_DMA_ALLOC_LARGE)
    {
      if (preference == (uint8_t)OS_DMA_HEAP_EXTERNAL_BULK)
        {
          return 0u;
        }
      if (preference == (uint8_t)OS_DMA_HEAP_ONCHIP_FAST)
        {
          return 1u;
        }
    }

  return preference;
}

static bool cand_should_precede(const dma_heap_cand_key *a,
                                const dma_heap_cand_key *b,
                                os_dma_alloc_policy policy)
{
  uint8_t rank_a = heap_tier_rank(a->preference, policy);
  uint8_t rank_b = heap_tier_rank(b->preference, policy);

  if (rank_a != rank_b)
    {
      return rank_a < rank_b;
    }
  if (a->specificity != b->specificity)
    {
      return a->specificity < b->specificity;
    }
  if (a->sort_size != b->sort_size)
    {
      return a->sort_size > b->sort_size;
    }
  return a->order_idx < b->order_idx;
}

static void sort_heap_candidates(dma_heap_cand_key *cands,
                                 uint32_t count,
                                 os_dma_alloc_policy policy)
{
  uint32_t i;
  uint32_t j;

  for (i = 1u; i < count; i++)
    {
      dma_heap_cand_key key = cands[i];
      j = i;
      while (j > 0u && cand_should_precede(&key, &cands[j - 1u], policy))
        {
          cands[j] = cands[j - 1u];
          j--;
        }
      cands[j] = key;
    }
}

/* Collect all active heaps reachable by master_id (or all active CPU-RW heaps
 * when master_id == OS_DMA_MASTER_CPU) and pin active_ops++ on every collected
 * slot while holding g_dma_lock (prevents concurrent free).
 * Fastpath (<= 16 candidates): zero heap allocation using small_buf on stack.
 * Slowpath (> 16 candidates): temporary KRN_HEAP buffer freed by caller.
 */
static os_result acquire_heap_candidates(
    uint8_t master_id,
    dma_heap_cand_key small_buf[DMA_SMALL_CAND_CAP],
    dma_heap_cand_key **out_cands,
    bool *out_heap_alloc,
    uint32_t *out_count,
    uint16_t *out_max_line,
    bool *out_has_topo)
{
  bool any_cpu_heap = (master_id == OS_DMA_MASTER_CPU);
  uint64_t master_bit = any_cpu_heap ? 0ULL : (UINT64_C(1) << master_id);
  dma_heap_cand_key *buf = small_buf;
  uint32_t cap = DMA_SMALL_CAND_CAP;
  bool is_heap = false;

  *out_cands = small_buf;
  *out_heap_alloc = false;
  *out_count = 0u;
  *out_max_line = 0u;
  *out_has_topo = false;

  for (;;)
    {
      irqstate_t flags;
      dma_heap_slot *h;
      uint32_t match_count = 0u;
      uint32_t order = 0u;
      uint16_t max_line = 0u;
      uint32_t i;

      flags = spin_lock_irqsave(&g_dma_lock);
      if (!g_has_topology)
        {
          spin_unlock_irqrestore(&g_dma_lock, flags);
          if (is_heap)
            {
              dma_meta_free(buf);
            }
          *out_has_topo = false;
          return OS_RESULT_OK;
        }

      for (h = g_dma_heaps_head; h != NULL; h = h->next)
        {
          if (h->active &&
              (any_cpu_heap || (h->master_mask & master_bit) != 0ULL))
            {
              match_count++;
            }
        }

      if (match_count > cap)
        {
          uint32_t new_cap = (match_count <= UINT32_MAX - 4u)
                               ? (match_count + 4u)
                               : match_count;
          spin_unlock_irqrestore(&g_dma_lock, flags);
          if (is_heap)
            {
              dma_meta_free(buf);
              buf = small_buf;
              is_heap = false;
            }
          if ((size_t)new_cap > SIZE_MAX / sizeof(dma_heap_cand_key))
            {
              return dma_res(OS_NO_MEMORY);
            }
          buf = (dma_heap_cand_key *)dma_meta_malloc(
              (size_t)new_cap * sizeof(dma_heap_cand_key));
          if (buf == NULL)
            {
              return dma_res(OS_NO_MEMORY);
            }
          cap = new_cap;
          is_heap = true;
          continue;
        }

      for (i = 0u; i < g_window_count; i++)
        {
          const os_memory_window *w = &g_windows[i];
          if ((w->access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
              (any_cpu_heap || (w->master_mask & master_bit) != 0ULL) &&
              w->cache_line_bytes > max_line)
            {
              max_line = w->cache_line_bytes;
            }
        }

      match_count = 0u;
      for (h = g_dma_heaps_head; h != NULL; h = h->next)
        {
          if (!h->active)
            {
              continue;
            }
          if (any_cpu_heap || (h->master_mask & master_bit) != 0ULL)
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

      spin_unlock_irqrestore(&g_dma_lock, flags);

      *out_has_topo = true;
      *out_max_line = max_line;
      if (match_count == 0u && is_heap)
        {
          dma_meta_free(buf);
          buf = small_buf;
          is_heap = false;
        }
      *out_cands = buf;
      *out_heap_alloc = is_heap;
      *out_count = match_count;
      return OS_RESULT_OK;
    }
}

os_result os_dma_alloc(uint8_t master_id,
                       os_dma_alloc_policy policy,
                       size_t bytes,
                       size_t align,
                       uint8_t **out_cpu_addr,
                       uintptr_t *out_dma_addr)
{
  dma_heap_cand_key small_cands[DMA_SMALL_CAND_CAP];
  dma_heap_cand_key *cands = small_cands;
  bool cands_on_heap = false;
  uint32_t cand_count = 0u;
  uint16_t max_master_line = 0u;
  bool has_topo = false;
  bool any_cpu_heap;
  uint64_t master_bit;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (out_cpu_addr != NULL)
    {
      *out_cpu_addr = NULL;
    }
  if (out_dma_addr != NULL)
    {
      *out_dma_addr = 0u;
    }

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (master_id >= 64u ||
      (policy != OS_DMA_ALLOC_FAST && policy != OS_DMA_ALLOC_LARGE) ||
      bytes == 0u || out_cpu_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (align != 0u &&
      ((align & (align - 1u)) != 0u || align > (SIZE_MAX / 2u)))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  any_cpu_heap = (master_id == OS_DMA_MASTER_CPU);
  master_bit = any_cpu_heap ? 0ULL : (UINT64_C(1) << master_id);

  res = acquire_heap_candidates(master_id, small_cands, &cands,
                                &cands_on_heap, &cand_count,
                                &max_master_line, &has_topo);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (cand_count == 0u)
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  sort_heap_candidates(cands, cand_count, policy);

  /* Try each candidate heap outside g_dma_lock (active_ops already pinned!) */
  for (i = 0u; i < cand_count; i++)
    {
      dma_heap_slot *slot = cands[i].slot;
      const os_cache_ops *cache_ops = NULL;
      uintptr_t cpu_base = 0u;
      uintptr_t dma_base = 0u;
      size_t heap_size = 0u;
      uint32_t gen = 0u;
      uint16_t req_line = 0u;
      uint8_t cache_policy = OS_CACHE_POLICY_NONE;
      bool use_krn_heap = false;
      bool skip_slot = false;
#ifdef __NuttX__
      struct mm_heap_s *mm_heap = NULL;
#endif
      size_t eff_align = sizeof(uintptr_t);
      size_t aligned_bytes = 0u;
      uint8_t *ptr = NULL;
      uintptr_t resolved_dma = 0u;
      uint8_t resolved_policy = OS_CACHE_POLICY_NONE;
      bool size_overflow = false;

      flags = spin_lock_irqsave(&g_dma_lock);
      if (!slot->active ||
          (!any_cpu_heap && (slot->master_mask & master_bit) == 0ULL))
        {
          if (slot->active_ops > 0u)
            {
              slot->active_ops--;
            }
          skip_slot = true;
        }
      else
        {
          gen = slot->generation;
          cpu_base = slot->cpu_base;
          dma_base = slot->dma_base;
          heap_size = slot->size;
          cache_policy = slot->cache_policy;
          use_krn_heap = slot->use_krn_heap;
          req_line = use_krn_heap ? max_master_line : slot->cache_line_bytes;
          cache_ops = g_has_topology ? g_cache_ops : NULL;
#ifdef __NuttX__
          mm_heap = use_krn_heap ? KRN_HEAP : slot->backend.mm_heap;
#endif
        }
      spin_unlock_irqrestore(&g_dma_lock, flags);

      if (skip_slot)
        {
          continue;
        }

      if ((size_t)req_line > eff_align)
        {
          eff_align = (size_t)req_line;
        }
      if (align > eff_align)
        {
          eff_align = align;
        }

      eff_align = next_pow2_size(eff_align);
      if (eff_align == 0u || eff_align > (SIZE_MAX / 2u) ||
          bytes > SIZE_MAX - (eff_align - 1u))
        {
          size_overflow = true;
        }
      else
        {
          aligned_bytes = (bytes + (eff_align - 1u)) & ~(eff_align - 1u);
          if (use_krn_heap || aligned_bytes <= heap_size)
            {
#ifdef __NuttX__
              if (mm_heap != NULL)
                {
                  ptr = (uint8_t *)mm_memalign(mm_heap, eff_align, aligned_bytes);
                }
#else
              if (heap_size > 0u)
                {
                  ptr = host_dma_heap_alloc(slot, eff_align, aligned_bytes);
                }
#endif
            }
        }

      if (ptr != NULL)
        {
          resolved_policy = cache_policy;
          if (use_krn_heap)
            {
              os_memory_window win;
              bool valid = false;
              if (lookup_live_window_snapshot((uintptr_t)ptr, aligned_bytes,
                                              &win, &cache_ops, NULL) &&
                  (win.access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
                  (any_cpu_heap || (win.master_mask & master_bit) != 0ULL))
                {
                  bool line_ok = true;
                  if (win.cache_policy != OS_CACHE_POLICY_NONE)
                    {
                      uint16_t line = win.cache_line_bytes;
                      line_ok = (line > 0u) &&
                                (((uintptr_t)ptr % line) == 0u) &&
                                ((aligned_bytes % line) == 0u);
                    }
                  if (line_ok)
                    {
                      resolved_dma = win.dma_base + ((uintptr_t)ptr - win.cpu_base);
                      resolved_policy = win.cache_policy;
                      valid = true;
                    }
                }

              if (!valid)
                {
#ifdef __NuttX__
                  mm_free(mm_heap, (void *)ptr);
#else
                  (void)host_dma_heap_free(slot, ptr);
#endif
                  ptr = NULL;
                }
            }
          else
            {
              resolved_dma = dma_base + ((uintptr_t)ptr - cpu_base);
            }
        }

      if (ptr != NULL)
        {
          memset(ptr, 0, aligned_bytes);

          if (resolved_policy == OS_CACHE_POLICY_WRITE_BACK && cache_ops != NULL)
            {
              if (cache_ops->clean != NULL)
                {
                  cache_ops->clean((uintptr_t)ptr, aligned_bytes);
                }
              else if (cache_ops->clean_invalidate != NULL)
                {
                  cache_ops->clean_invalidate((uintptr_t)ptr, aligned_bytes);
                }
            }
        }

      flags = spin_lock_irqsave(&g_dma_lock);
      if (ptr != NULL && slot->active && slot->generation == gen)
        {
          slot->alloc_count++;
        }
      if (slot->active_ops > 0u)
        {
          slot->active_ops--;
        }
      if (size_overflow || ptr != NULL)
        {
          uint32_t j;
          for (j = i + 1u; j < cand_count; j++)
            {
              if (cands[j].slot->active_ops > 0u)
                {
                  cands[j].slot->active_ops--;
                }
            }
        }
      spin_unlock_irqrestore(&g_dma_lock, flags);

      if (size_overflow)
        {
          if (cands_on_heap)
            {
              dma_meta_free(cands);
            }
          return dma_res(OS_NO_MEMORY);
        }

      if (ptr != NULL)
        {
          if (cands_on_heap)
            {
              dma_meta_free(cands);
            }
          *out_cpu_addr = ptr;
          if (out_dma_addr != NULL)
            {
              *out_dma_addr = resolved_dma;
            }
          return OS_RESULT_OK;
        }
    }

  if (cands_on_heap)
    {
      dma_meta_free(cands);
    }
  return dma_res(OS_NO_MEMORY);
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
  if (!lookup_live_window_snapshot(cpu_addr, len, &win, NULL, &has_topo))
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

os_result os_dma_sync_range(uintptr_t cpu_addr,
                            size_t len,
                            os_dma_sync_op op)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (len == 0u || cpu_addr > UINTPTR_MAX - (len - 1u) ||
      (op != OS_DMA_SYNC_CLEAN &&
       op != OS_DMA_SYNC_INVALIDATE &&
       op != OS_DMA_SYNC_CLEAN_INVALIDATE))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(&win, 0, sizeof(win));
  if (!lookup_live_window_snapshot(cpu_addr, len, &win, &cache_ops, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if (win.cache_policy == OS_CACHE_POLICY_NONE)
    {
      return OS_RESULT_OK;
    }

  if (op == OS_DMA_SYNC_CLEAN &&
      (win.cache_policy == OS_CACHE_POLICY_WRITE_THROUGH ||
       (win.access & OS_MEMORY_ACCESS_WRITE) == 0u))
    {
      return OS_RESULT_OK;
    }

  if (win.cache_line_bytes == 0u ||
      (win.cache_line_bytes & (win.cache_line_bytes - 1u)) != 0u)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (op == OS_DMA_SYNC_INVALIDATE)
    {
      /* Raw INVALIDATE must never round outward across unaligned boundaries
       * (could discard unrelated dirty neighbor data sharing the cache line).
       */
      if ((cpu_addr % (uintptr_t)win.cache_line_bytes) != 0u ||
          (len % (size_t)win.cache_line_bytes) != 0u)
        {
          return dma_res(OS_ALIGNMENT_ERROR);
        }

      if (cache_ops == NULL || cache_ops->invalidate == NULL)
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }

      cache_ops->invalidate(cpu_addr, len);
      return OS_RESULT_OK;
    }

  if (!cache_align_range(cpu_addr, len, win.cache_line_bytes,
                         &c_start, &c_len))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (cache_ops == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (op == OS_DMA_SYNC_CLEAN)
    {
      if (cache_ops->clean != NULL)
        {
          cache_ops->clean(c_start, c_len);
          return OS_RESULT_OK;
        }
      if (cache_ops->clean_invalidate != NULL)
        {
          cache_ops->clean_invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      return dma_res(OS_CONFIG_CONFLICT);
    }

  /* OS_DMA_SYNC_CLEAN_INVALIDATE */
  if (win.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
      (win.access & OS_MEMORY_ACCESS_WRITE) != 0u)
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

os_result os_dma_alloc_from_heap(const char *heap_name,
                                 size_t bytes,
                                 size_t align,
                                 uint8_t **out_cpu_addr,
                                 uintptr_t *out_dma_addr)
{
  const os_cache_ops *cache_ops = NULL;
  dma_heap_slot *target = NULL;
  dma_heap_slot *h;
  uintptr_t cpu_base = 0u;
  uintptr_t dma_base = 0u;
  size_t heap_size = 0u;
  uint32_t gen = 0u;
  uint16_t req_line = 0u;
  uint8_t cache_policy = OS_CACHE_POLICY_NONE;
  bool use_krn_heap = false;
  bool has_topo = false;
#ifdef __NuttX__
  struct mm_heap_s *mm_heap = NULL;
#endif
  size_t eff_align = sizeof(uintptr_t);
  size_t aligned_bytes = 0u;
  uint8_t *ptr = NULL;
  uintptr_t resolved_dma = 0u;
  uint8_t resolved_policy = OS_CACHE_POLICY_NONE;
  irqstate_t flags;

  if (out_cpu_addr != NULL)
    {
      *out_cpu_addr = NULL;
    }
  if (out_dma_addr != NULL)
    {
      *out_dma_addr = 0u;
    }

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (heap_name == NULL || heap_name[0] == '\0' || bytes == 0u ||
      out_cpu_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (align != 0u &&
      ((align & (align - 1u)) != 0u || align > (SIZE_MAX / 2u)))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  has_topo = g_has_topology;
  if (g_has_topology)
    {
      for (h = g_dma_heaps_head; h != NULL; h = h->next)
        {
          if (h->active && os_typed_ascii_ieq(h->name, heap_name))
            {
              target = h;
              target->active_ops++;
              gen = target->generation;
              cpu_base = target->cpu_base;
              dma_base = target->dma_base;
              heap_size = target->size;
              cache_policy = target->cache_policy;
              use_krn_heap = target->use_krn_heap;
              req_line = target->cache_line_bytes;
              cache_ops = g_cache_ops;
#ifdef __NuttX__
              mm_heap = use_krn_heap ? KRN_HEAP : target->backend.mm_heap;
#endif
              if (use_krn_heap)
                {
                  uint32_t w;
                  uint64_t hmask = target->master_mask;
                  for (w = 0u; w < g_window_count; w++)
                    {
                      const os_memory_window *win = &g_windows[w];
                      if ((win->access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
                          (win->master_mask & hmask) != 0ULL &&
                          win->cache_line_bytes > req_line)
                        {
                          req_line = win->cache_line_bytes;
                        }
                    }
                }
              break;
            }
        }
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (target == NULL)
    {
      return dma_res(has_topo ? OS_NOT_FOUND : OS_UNAVAILABLE);
    }

  if ((size_t)req_line > eff_align)
    {
      eff_align = (size_t)req_line;
    }
  if (align > eff_align)
    {
      eff_align = align;
    }

  eff_align = next_pow2_size(eff_align);
  if (eff_align != 0u && eff_align <= (SIZE_MAX / 2u) &&
      bytes <= SIZE_MAX - (eff_align - 1u))
    {
      aligned_bytes = (bytes + (eff_align - 1u)) & ~(eff_align - 1u);
      if (use_krn_heap || aligned_bytes <= heap_size)
        {
#ifdef __NuttX__
          if (mm_heap != NULL)
            {
              ptr = (uint8_t *)mm_memalign(mm_heap, eff_align, aligned_bytes);
            }
#else
          if (heap_size > 0u)
            {
              ptr = host_dma_heap_alloc(target, eff_align, aligned_bytes);
            }
#endif
        }
    }

  if (ptr != NULL)
    {
      resolved_policy = cache_policy;
      if (use_krn_heap)
        {
          os_memory_window win;
          bool valid = false;
          if (lookup_live_window_snapshot((uintptr_t)ptr, aligned_bytes,
                                          &win, &cache_ops, NULL) &&
              (win.access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW)
            {
              bool line_ok = true;
              if (win.cache_policy != OS_CACHE_POLICY_NONE)
                {
                  uint16_t line = win.cache_line_bytes;
                  line_ok = (line > 0u) &&
                            (((uintptr_t)ptr % line) == 0u) &&
                            ((aligned_bytes % line) == 0u);
                }
              if (line_ok)
                {
                  resolved_dma = win.dma_base + ((uintptr_t)ptr - win.cpu_base);
                  resolved_policy = win.cache_policy;
                  valid = true;
                }
            }

          if (!valid)
            {
#ifdef __NuttX__
              mm_free(mm_heap, (void *)ptr);
#else
              (void)host_dma_heap_free(target, ptr);
#endif
              ptr = NULL;
            }
        }
      else
        {
          resolved_dma = dma_base + ((uintptr_t)ptr - cpu_base);
        }
    }

  if (ptr != NULL)
    {
      memset(ptr, 0, aligned_bytes);

      if (resolved_policy == OS_CACHE_POLICY_WRITE_BACK && cache_ops != NULL)
        {
          if (cache_ops->clean != NULL)
            {
              cache_ops->clean((uintptr_t)ptr, aligned_bytes);
            }
          else if (cache_ops->clean_invalidate != NULL)
            {
              cache_ops->clean_invalidate((uintptr_t)ptr, aligned_bytes);
            }
        }
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (ptr != NULL && target->active && target->generation == gen)
    {
      target->alloc_count++;
    }
  if (target->active_ops > 0u)
    {
      target->active_ops--;
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (ptr == NULL)
    {
      return dma_res(OS_NO_MEMORY);
    }

  *out_cpu_addr = ptr;
  if (out_dma_addr != NULL)
    {
      *out_dma_addr = resolved_dma;
    }
  return OS_RESULT_OK;
}

os_result os_dma_free(uint8_t *cpu_addr)
{
  irqstate_t flags;
  dma_heap_slot *target = NULL;
  dma_heap_slot *krn_slot = NULL;
  dma_heap_slot *h;
  uint32_t gen = 0u;
  os_result free_res = OS_RESULT_OK;
#ifdef __NuttX__
  struct mm_heap_s *mm_heap = NULL;
  struct mm_heap_s *krn_mm_heap = NULL;
#endif

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (cpu_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (h = g_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      if (h->use_krn_heap)
        {
          krn_slot = h;
#ifdef __NuttX__
          krn_mm_heap = KRN_HEAP;
#endif
          continue;
        }
      if (h->size > 0u &&
          (uintptr_t)cpu_addr >= h->cpu_base &&
          ((uintptr_t)cpu_addr - h->cpu_base) < h->size)
        {
          if (h->alloc_count == 0u)
            {
              spin_unlock_irqrestore(&g_dma_lock, flags);
              return dma_res(OS_INVALID_ARGUMENT);
            }
          target = h;
#ifdef __NuttX__
          mm_heap = h->backend.mm_heap;
#endif
          break;
        }
    }

  if (target == NULL && krn_slot != NULL)
    {
#ifdef __NuttX__
      if (krn_slot->alloc_count == 0u)
        {
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_INVALID_ARGUMENT);
        }
      target = krn_slot;
      mm_heap = krn_mm_heap;
#else
      if (krn_slot->size > 0u &&
          (uintptr_t)cpu_addr >= krn_slot->cpu_base &&
          ((uintptr_t)cpu_addr - krn_slot->cpu_base) < krn_slot->size)
        {
          if (krn_slot->alloc_count == 0u)
            {
              spin_unlock_irqrestore(&g_dma_lock, flags);
              return dma_res(OS_INVALID_ARGUMENT);
            }
          target = krn_slot;
        }
#endif
    }

  if (target != NULL)
    {
      target->active_ops++;
      gen = target->generation;
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (target == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

#ifdef __NuttX__
  if (mm_heap == NULL || !mm_heapmember(mm_heap, (void *)cpu_addr))
    {
      free_res = dma_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      mm_free(mm_heap, (void *)cpu_addr);
    }
#else
  free_res = host_dma_heap_free(target, cpu_addr);
#endif

  flags = spin_lock_irqsave(&g_dma_lock);
  if (free_res.code == OS_OK &&
      target->active &&
      target->generation == gen &&
      target->alloc_count > 0u)
    {
      target->alloc_count--;
    }
  if (target->active_ops > 0u)
    {
      target->active_ops--;
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  return free_res;
}

uint32_t os_dma_max_bounce_block(uint8_t master_id)
{
  dma_heap_cand_key small_cands[DMA_SMALL_CAND_CAP];
  dma_heap_cand_key *cands = small_cands;
  bool cands_on_heap = false;
  uint32_t cand_count = 0u;
  uint16_t max_line = 0u;
  bool has_topo = false;
  uint32_t best = 0u;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (master_id == 0u || master_id >= 64u || up_interrupt_context())
    {
      return 0u;
    }

  res = acquire_heap_candidates(master_id, small_cands, &cands,
                                &cands_on_heap, &cand_count,
                                &max_line, &has_topo);
  if (res.code != OS_OK || cand_count == 0u)
    {
      return 0u;
    }

  sort_heap_candidates(cands, cand_count, OS_DMA_ALLOC_FAST);

  for (i = 0u; i < cand_count; i++)
    {
      dma_heap_slot *slot = cands[i].slot;
#ifndef __NuttX__
      size_t heap_size = 0u;
#endif
      uint16_t cache_line = 0u;
      uint8_t pref = 0u;
      bool use_krn_heap = false;
      bool skip_slot = false;
#ifdef __NuttX__
      struct mm_heap_s *mm_heap = NULL;
#endif
      size_t largest = 0u;
      size_t gran = 32u;
      size_t reserve = 0u;
      size_t avail;
      size_t cap;

      flags = spin_lock_irqsave(&g_dma_lock);
      if (!slot->active)
        {
          if (slot->active_ops > 0u)
            {
              slot->active_ops--;
            }
          skip_slot = true;
        }
      else
        {
#ifndef __NuttX__
          heap_size = slot->size;
#endif
          cache_line = slot->cache_line_bytes;
          pref = slot->preference;
          use_krn_heap = slot->use_krn_heap;
#ifdef __NuttX__
          mm_heap = use_krn_heap ? KRN_HEAP : slot->backend.mm_heap;
#endif
        }
      spin_unlock_irqrestore(&g_dma_lock, flags);

      if (skip_slot)
        {
          continue;
        }

      if (use_krn_heap && (size_t)max_line > gran)
        {
          gran = (size_t)max_line;
        }
      else if ((size_t)cache_line > gran)
        {
          gran = (size_t)cache_line;
        }

#ifdef __NuttX__
      if (mm_heap != NULL)
        {
          struct mallinfo mi = mm_mallinfo(mm_heap);
          largest = mi.mxordblk > 0 ? (size_t)mi.mxordblk : 0u;
        }
      /* Account for NuttX mm_memalign's 2 * alignment temporary slack */
      reserve = 2u * gran + 32u;
#else
      if (heap_size > 0u)
        {
          size_t unused_free = 0u;
          host_dma_heap_stats(slot, &unused_free, &largest);
        }
      reserve = 0u;
#endif

      flags = spin_lock_irqsave(&g_dma_lock);
      if (slot->active_ops > 0u)
        {
          slot->active_ops--;
        }
      spin_unlock_irqrestore(&g_dma_lock, flags);

      avail = largest > reserve ? (largest - reserve) : 0u;
      if (avail >= 512u)
        {
          avail = (avail / 512u) * 512u;
        }
      else
        {
          avail = (avail / gran) * gran;
        }

      cap = (use_krn_heap || pref <= 1u) ? 4096u : 2048u;
      if (avail > cap)
        {
          avail = cap;
        }

      if ((uint32_t)avail > best)
        {
          best = (uint32_t)avail;
        }
    }

  if (cands_on_heap)
    {
      dma_meta_free(cands);
    }

  return best;
}

/* =========================================================================
 * DMA Mapping (Caller-Owned Value Struct), Bounce & Streaming Primitives
 * =========================================================================
 */

static os_result prepare_internal(uint8_t dir,
                                  uint8_t master_id,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t len,
                                  uint16_t align_bytes,
                                  bool allow_bounce,
                                  os_dma_mapping *out_mapping)
{
  os_memory_window caller_win_copy;
  os_memory_window dma_win_copy;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uintptr_t caller_addr;
  uintptr_t bus_addr = 0u;
  uint8_t *dma_buf = NULL;
  uint32_t dma_span = len;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  bool reachable;
  bool hw_aligned;
  bool rx_cache_unaligned = false;
  bool bounced = false;
  irqstate_t flags;

  if (out_mapping != NULL)
    {
      *out_mapping = OS_DMA_MAPPING_NONE;
    }

  if (out_mapping == NULL || len == 0u || master_id >= 64u ||
      (align & (align - 1u)) != 0u ||
      (dir == OS_DMA_DIR_TX && tx_buf == NULL) ||
      (dir == OS_DMA_DIR_RX && rx_buf == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  caller_addr = dir == OS_DMA_DIR_TX ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  if (!lookup_live_window_snapshot(caller_addr, (size_t)len,
                                   &caller_win_copy,
                                   &cache_ops, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  /* 1. Access permission check (always enforced, even with bounce) */
  if (dir == OS_DMA_DIR_RX &&
      (caller_win_copy.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if (dir == OS_DMA_DIR_TX &&
      (caller_win_copy.access & OS_MEMORY_ACCESS_READ) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  /* 2. Master reachability & alignment checks */
  master_bit = UINT64_C(1) << master_id;
  reachable = (caller_win_copy.master_mask & master_bit) != 0ULL;
  bus_addr = caller_win_copy.dma_base + (caller_addr - caller_win_copy.cpu_base);
  hw_aligned = (bus_addr % align) == 0u && (len % align) == 0u;

  if (dir == OS_DMA_DIR_RX &&
      caller_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = caller_win_copy.cache_line_bytes;
      if (line == 0u || (caller_addr % line) != 0u || (len % line) != 0u)
        {
          rx_cache_unaligned = true;
        }
    }

  if (reachable && hw_aligned && !rx_cache_unaligned)
    {
      /* Zero-copy path (0 heap allocation, ISR-safe) */
      dma_win_copy = caller_win_copy;
      dma_buf = (uint8_t *)caller_addr;
      dma_span = len;
      bounced = false;

      if (dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (!cache_align_range(caller_addr, (size_t)len,
                                 dma_win_copy.cache_line_bytes,
                                 &c_start, &c_len))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }

          if (dir == OS_DMA_DIR_TX &&
              dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              if (cache_ops == NULL ||
                  (cache_ops->clean == NULL &&
                   cache_ops->clean_invalidate == NULL))
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
              if (cache_ops->clean != NULL)
                {
                  cache_ops->clean(c_start, c_len);
                }
              else
                {
                  cache_ops->clean_invalidate(c_start, c_len);
                }
            }
          else if (dir == OS_DMA_DIR_RX)
            {
              if (cache_ops == NULL || cache_ops->invalidate == NULL)
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
              cache_ops->invalidate(caller_addr, (size_t)len);
            }
        }
    }
  else
    {
      uint32_t rounded_len;
      os_result alloc_res;

      if (!allow_bounce)
        {
          return dma_res(!reachable ? OS_DMA_UNREACHABLE : OS_ALIGNMENT_ERROR);
        }

      if (up_interrupt_context())
        {
          return dma_res(OS_INVALID_CONTEXT);
        }

      if (master_id == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }

      if (len > UINT32_MAX - (align - 1u))
        {
          return dma_res(OS_NO_MEMORY);
        }
      rounded_len = (len + (align - 1u)) & ~(align - 1u);

      /* Sole bounce path: borrow cache-line-isolated memory from heaps[] */
      alloc_res = os_dma_alloc(master_id,
                               OS_DMA_ALLOC_FAST,
                               (size_t)rounded_len,
                               (size_t)align,
                               &dma_buf,
                               &bus_addr);
      if (alloc_res.code != OS_OK)
        {
          return alloc_res;
        }

      if ((bus_addr % align) != 0u ||
          !lookup_live_window_snapshot((uintptr_t)dma_buf,
                                       (size_t)rounded_len,
                                       &dma_win_copy,
                                       &cache_ops,
                                       NULL))
        {
          (void)os_dma_free(dma_buf);
          return dma_res(OS_ALIGNMENT_ERROR);
        }

      if (dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
        {
          bool ops_ok = (cache_ops != NULL);
          if (dir == OS_DMA_DIR_RX)
            {
              ops_ok = ops_ok && (cache_ops->invalidate != NULL);
            }
          else if (dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              ops_ok = ops_ok &&
                       (cache_ops->clean != NULL ||
                        cache_ops->clean_invalidate != NULL);
            }
          if (!ops_ok)
            {
              (void)os_dma_free(dma_buf);
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }

      dma_span = rounded_len;
      bounced = true;
      if (dir == OS_DMA_DIR_TX)
        {
          memcpy(dma_buf, tx_buf, len);
          if (rounded_len > len)
            {
              memset(dma_buf + len, 0, rounded_len - len);
            }

          if (dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              uintptr_t c_start = 0u;
              size_t c_len = 0u;
              if (cache_align_range((uintptr_t)dma_buf, (size_t)rounded_len,
                                    dma_win_copy.cache_line_bytes,
                                    &c_start, &c_len))
                {
                  if (cache_ops->clean != NULL)
                    {
                      cache_ops->clean(c_start, c_len);
                    }
                  else if (cache_ops->clean_invalidate != NULL)
                    {
                      cache_ops->clean_invalidate(c_start, c_len);
                    }
                }
            }
        }
      else if (dir == OS_DMA_DIR_RX &&
               dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (cache_align_range((uintptr_t)dma_buf, (size_t)rounded_len,
                                dma_win_copy.cache_line_bytes,
                                &c_start, &c_len))
            {
              cache_ops->invalidate(c_start, c_len);
            }
        }
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology || g_active_mappings == UINT32_MAX)
    {
      bool had_topo = g_has_topology;
      spin_unlock_irqrestore(&g_dma_lock, flags);
      if (bounced && dma_buf != NULL)
        {
          (void)os_dma_free(dma_buf);
        }
      return dma_res(had_topo ? OS_NO_MEMORY : OS_UNAVAILABLE);
    }
  g_active_mappings++;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  memset(out_mapping, 0, sizeof(*out_mapping));
  out_mapping->caller_buf = (dir == OS_DMA_DIR_RX)
                              ? rx_buf
                              : (uint8_t *)(uintptr_t)tx_buf;
  out_mapping->dma_buf = dma_buf;
  out_mapping->bus_addr = bus_addr;
  out_mapping->length = len;
  out_mapping->dma_span = dma_span;
  out_mapping->state_magic = OS_DMA_MAPPING_ACTIVE_MAGIC;
  out_mapping->cache_line_bytes = dma_win_copy.cache_line_bytes;
  out_mapping->cache_policy = dma_win_copy.cache_policy;
  out_mapping->direction = dir;
  out_mapping->master_id = master_id;
  out_mapping->flags =
    (bounced ? OS_DMA_MAP_FLAG_BOUNCED : 0u) |
    ((dma_win_copy.cache_policy == OS_CACHE_POLICY_NONE)
       ? OS_DMA_MAP_FLAG_COHERENT
       : 0u);
  return OS_RESULT_OK;
}

os_result os_dma_prepare_tx(uint8_t master_id,
                            const uint8_t *buf,
                            uint32_t len,
                            uint16_t align_bytes,
                            bool allow_bounce,
                            os_dma_mapping *out_mapping)
{
  return prepare_internal(OS_DMA_DIR_TX, master_id, buf, NULL, len,
                          align_bytes, allow_bounce, out_mapping);
}

os_result os_dma_prepare_rx(uint8_t master_id,
                            uint8_t *buf,
                            uint32_t len,
                            uint16_t align_bytes,
                            bool allow_bounce,
                            os_dma_mapping *out_mapping)
{
  return prepare_internal(OS_DMA_DIR_RX, master_id, NULL, buf, len,
                          align_bytes, allow_bounce, out_mapping);
}

os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                  os_dma_mapping_info *out)
{
  irqstate_t flags;

  if (out == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (mapping->state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  memset(out, 0, sizeof(*out));
  out->bus_addr = mapping->bus_addr;
  out->cpu_addr = mapping->dma_buf;
  out->length = mapping->length;
  out->master_id = mapping->master_id;
  out->bounced = (mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u;
  out->coherent = (mapping->flags & OS_DMA_MAP_FLAG_COHERENT) != 0u;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced)
{
  irqstate_t flags;
  const os_cache_ops *cache_ops = NULL;
  uint8_t dma_cache_policy;
  uint16_t dma_cache_line;
  uint8_t *rx_caller;
  uint8_t *dma_buf;
  uint32_t full_len;
  uint32_t dma_span;
  uint8_t dir;
  bool bounced;

  if (!hardware_quiesced)
    {
      return dma_res(OS_BUSY);
    }

  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (mapping->state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }
  if (valid_bytes > mapping->length)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if ((mapping->flags & OS_DMA_MAP_FLAG_COMPLETED) != 0u)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return OS_RESULT_OK;
    }

  mapping->flags |= OS_DMA_MAP_FLAG_COMPLETED;
  cache_ops = g_has_topology ? g_cache_ops : NULL;
  dma_cache_policy = mapping->cache_policy;
  dma_cache_line = mapping->cache_line_bytes;
  rx_caller = mapping->caller_buf;
  dma_buf = mapping->dma_buf;
  full_len = mapping->length;
  dma_span = mapping->dma_span;
  dir = mapping->direction;
  bounced = (mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (dir == OS_DMA_DIR_RX && valid_bytes > 0u)
    {
      if (!bounced &&
          dma_cache_policy != OS_CACHE_POLICY_NONE &&
          cache_ops != NULL && cache_ops->invalidate != NULL)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (cache_align_range((uintptr_t)dma_buf, (size_t)full_len,
                                dma_cache_line, &c_start, &c_len))
            {
              cache_ops->invalidate(c_start, c_len);
            }
        }
      else if (bounced && rx_caller != NULL)
        {
          if (dma_cache_policy != OS_CACHE_POLICY_NONE &&
              cache_ops != NULL && cache_ops->invalidate != NULL)
            {
              uintptr_t c_start = 0u;
              size_t c_len = 0u;
              if (cache_align_range((uintptr_t)dma_buf, (size_t)dma_span,
                                    dma_cache_line, &c_start, &c_len))
                {
                  cache_ops->invalidate(c_start, c_len);
                }
            }
          memcpy(rx_caller, dma_buf, valid_bytes);
        }
    }

  return OS_RESULT_OK;
}

os_result os_dma_mapping_release(os_dma_mapping *mapping)
{
  irqstate_t flags;
  uint8_t *heap_free_ptr = NULL;

  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (mapping->state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  /* Bounced mappings require os_dma_free() (thread context only); non-bounced
   * zero-copy mappings remain safe to release from ISR context.
   */
  if ((mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u)
    {
      if (up_interrupt_context())
        {
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_INVALID_CONTEXT);
        }
      heap_free_ptr = mapping->dma_buf;
    }

  memset(mapping, 0, sizeof(*mapping));
  if (g_active_mappings > 0u)
    {
      g_active_mappings--;
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Return dynamic heap bounce block OUTSIDE g_dma_lock */
  if (heap_free_ptr != NULL)
    {
      (void)os_dma_free(heap_free_ptr);
    }

  return OS_RESULT_OK;
}

static os_result stream_init_common(os_dma_stream *stream,
                                    uint8_t dir,
                                    uint8_t master_id,
                                    const uint8_t *tx_buf,
                                    uint8_t *rx_buf,
                                    uint32_t len,
                                    uint16_t align_bytes,
                                    uint32_t max_step_bytes,
                                    bool allow_bounce)
{
  os_memory_window win;
  bool has_topo = false;
  uintptr_t addr;
  uintptr_t bus_addr;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  bool reachable;
  bool hw_aligned;

  if (stream == NULL || len == 0u || master_id >= 64u ||
      (align & (align - 1u)) != 0u ||
      (dir == OS_DMA_DIR_TX && tx_buf == NULL) ||
      (dir == OS_DMA_DIR_RX && rx_buf == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(stream, 0, sizeof(*stream));

  addr = dir == OS_DMA_DIR_TX ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  if (!lookup_live_window_snapshot(addr, (size_t)len,
                                   &win, NULL, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if (dir == OS_DMA_DIR_RX && (win.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if (dir == OS_DMA_DIR_TX && (win.access & OS_MEMORY_ACCESS_READ) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  master_bit = UINT64_C(1) << master_id;
  reachable = (win.master_mask & master_bit) != 0ULL;
  bus_addr = win.dma_base + (addr - win.cpu_base);
  hw_aligned = (bus_addr % align) == 0u && (len % align) == 0u;

  stream->tx_buf = tx_buf;
  stream->rx_buf = rx_buf;
  stream->total_len = len;
  stream->offset = 0u;
  stream->max_step_bytes = max_step_bytes > 0u ? max_step_bytes : UINT32_MAX;
  stream->align_bytes = align_bytes > 1u ? align_bytes : 1u;
  stream->master_id = master_id;
  stream->dir = dir;
  stream->allow_bounce = allow_bounce;

  if (!reachable)
    {
      if (!allow_bounce)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
      if (os_dma_max_bounce_block(master_id) == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
      stream->mid_start = 0u;
      stream->mid_end = 0u;
      return OS_RESULT_OK;
    }

  if (dir == OS_DMA_DIR_TX)
    {
      if (!hw_aligned)
        {
          if (!allow_bounce)
            {
              return dma_res(OS_ALIGNMENT_ERROR);
            }
          if (os_dma_max_bounce_block(master_id) == 0u)
            {
              return dma_res(OS_DMA_UNREACHABLE);
            }
          stream->mid_start = 0u;
          stream->mid_end = 0u;
        }
      else
        {
          stream->mid_start = 0u;
          stream->mid_end = len;
        }
      return OS_RESULT_OK;
    }

  /* RX on reachable writable window */
  if (win.cache_policy == OS_CACHE_POLICY_NONE)
    {
      if (!hw_aligned)
        {
          if (!allow_bounce)
            {
              return dma_res(OS_ALIGNMENT_ERROR);
            }
          if (os_dma_max_bounce_block(master_id) == 0u)
            {
              return dma_res(OS_DMA_UNREACHABLE);
            }
          stream->mid_start = 0u;
          stream->mid_end = 0u;
        }
      else
        {
          stream->mid_start = 0u;
          stream->mid_end = len;
        }
      return OS_RESULT_OK;
    }

  /* RX on WB / WT cached window: check cache-line boundaries */
  {
    uint32_t line = win.cache_line_bytes;
    uintptr_t end = addr + (uintptr_t)len;
    bool line_aligned = (addr % line) == 0u && (len % line) == 0u;

    if (line_aligned && hw_aligned)
      {
        stream->mid_start = 0u;
        stream->mid_end = len;
        return OS_RESULT_OK;
      }

    if (!allow_bounce)
      {
        return dma_res(OS_ALIGNMENT_ERROR);
      }
    if (os_dma_max_bounce_block(master_id) == 0u)
      {
        return dma_res(OS_DMA_UNREACHABLE);
      }

    /* §6.9(3): Split into [0..mid_start) head bounce, [mid_start..mid_end)
     * full cache-line-aligned double-invalidate zero-copy, [mid_end..len) tail bounce!
     */
    {
      uintptr_t aligned_start =
        (addr + ((uintptr_t)line - 1u)) & ~((uintptr_t)line - 1u);
      uintptr_t aligned_end = end & ~((uintptr_t)line - 1u);

      if (aligned_end > aligned_start &&
          (aligned_end - aligned_start) >= (uintptr_t)line &&
          (line % align) == 0u &&
          ((aligned_start - addr) % align) == 0u &&
          ((end - aligned_end) % align) == 0u)
        {
          uintptr_t mid_bus = win.dma_base + (aligned_start - win.cpu_base);
          if ((mid_bus % align) == 0u)
            {
              stream->mid_start = (uint32_t)(aligned_start - addr);
              stream->mid_end = (uint32_t)(aligned_end - addr);
              return OS_RESULT_OK;
            }
        }

      stream->mid_start = 0u;
      stream->mid_end = 0u;
      return OS_RESULT_OK;
    }
  }
}

os_result os_dma_stream_init_tx(os_dma_stream *stream,
                                uint8_t master_id,
                                const uint8_t *buf,
                                uint32_t len,
                                uint16_t align_bytes,
                                uint32_t max_step_bytes,
                                bool allow_bounce)
{
  return stream_init_common(stream, OS_DMA_DIR_TX, master_id, buf, NULL,
                            len, align_bytes, max_step_bytes, allow_bounce);
}

os_result os_dma_stream_init_rx(os_dma_stream *stream,
                                uint8_t master_id,
                                uint8_t *buf,
                                uint32_t len,
                                uint16_t align_bytes,
                                uint32_t max_step_bytes,
                                bool allow_bounce)
{
  return stream_init_common(stream, OS_DMA_DIR_RX, master_id, NULL, buf,
                            len, align_bytes, max_step_bytes, allow_bounce);
}

os_result os_dma_stream_next(os_dma_stream *stream,
                             os_dma_mapping_info *out_seg)
{
  uint32_t rem;
  uint32_t step_len;
  uint32_t align;
  bool in_zero_copy_mid;
  bool has_topo = false;
  irqstate_t flags;
  os_result res;

  if (stream == NULL || out_seg == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (os_dma_mapping_is_active(&stream->active_mapping))
    {
      return dma_res(OS_BUSY);
    }

  if (stream->offset >= stream->total_len)
    {
      memset(out_seg, 0, sizeof(*out_seg));
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  has_topo = g_has_topology;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  align = stream->align_bytes > 1u ? stream->align_bytes : 1u;
  in_zero_copy_mid = (stream->offset >= stream->mid_start &&
                      stream->offset < stream->mid_end);

  if (in_zero_copy_mid)
    {
      rem = stream->mid_end - stream->offset;
      step_len = rem;
      if (step_len > stream->max_step_bytes)
        {
          os_memory_window w;
          uintptr_t cur_addr = stream->dir == OS_DMA_DIR_TX ?
                               (uintptr_t)(stream->tx_buf + stream->offset) :
                               (uintptr_t)(stream->rx_buf + stream->offset);
          uint32_t gran = align;
          if (lookup_live_window_snapshot(cur_addr, step_len,
                                          &w, NULL, NULL) &&
              stream->dir == OS_DMA_DIR_RX &&
              w.cache_policy != OS_CACHE_POLICY_NONE &&
              w.cache_line_bytes > gran)
            {
              gran = w.cache_line_bytes;
            }
          step_len = (stream->max_step_bytes / gran) * gran;
          if (step_len == 0u)
            {
              return dma_res(OS_INVALID_ARGUMENT);
            }
        }
    }
  else
    {
      uint32_t max_blk;
      uint32_t region_end = (stream->mid_end > stream->mid_start &&
                             stream->offset < stream->mid_start) ?
                            stream->mid_start : stream->total_len;
      uint32_t cap;

      if (up_interrupt_context())
        {
          return dma_res(OS_INVALID_CONTEXT);
        }

      max_blk = os_dma_max_bounce_block(stream->master_id);
      if (max_blk == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }

      cap = max_blk < stream->max_step_bytes ? max_blk : stream->max_step_bytes;
      rem = region_end - stream->offset;
      if (rem <= cap)
        {
          step_len = rem;
          if ((step_len & ~(align - 1u)) < step_len &&
              ((step_len + (align - 1u)) & ~(align - 1u)) > max_blk)
            {
              step_len = (max_blk / align) * align;
            }
        }
      else
        {
          step_len = (cap / align) * align;
          if (step_len == 0u)
            {
              step_len = cap;
            }
        }
    }

  if (stream->dir == OS_DMA_DIR_TX)
    {
      res = os_dma_prepare_tx(stream->master_id,
                              stream->tx_buf + stream->offset,
                              step_len,
                              stream->align_bytes,
                              in_zero_copy_mid ? false : stream->allow_bounce,
                              &stream->active_mapping);
    }
  else
    {
      res = os_dma_prepare_rx(stream->master_id,
                              stream->rx_buf + stream->offset,
                              step_len,
                              stream->align_bytes,
                              in_zero_copy_mid ? false : stream->allow_bounce,
                              &stream->active_mapping);
    }

  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_dma_mapping_get_info(&stream->active_mapping, out_seg);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(&stream->active_mapping);
      return res;
    }

  if (!out_seg->bounced)
    {
      out_seg->length = step_len;
    }

  return OS_RESULT_OK;
}

os_result os_dma_stream_complete_step(os_dma_stream *stream,
                                      uint32_t valid_bytes,
                                      bool hardware_quiesced)
{
  uint32_t step_logical_len;
  irqstate_t flags;
  os_result res;

  if (stream == NULL || !os_dma_mapping_is_active(&stream->active_mapping))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (stream->active_mapping.state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }
  step_logical_len = stream->active_mapping.length;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (valid_bytes > step_logical_len)
    {
      valid_bytes = step_logical_len;
    }

  res = os_dma_mapping_complete(&stream->active_mapping,
                                valid_bytes, hardware_quiesced);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_dma_mapping_release(&stream->active_mapping);
  if (res.code != OS_OK)
    {
      return res;
    }

  stream->offset += valid_bytes;
  return OS_RESULT_OK;
}

void os_dma_stream_close(os_dma_stream *stream)
{
  if (stream == NULL)
    {
      return;
    }

  if (os_dma_mapping_is_active(&stream->active_mapping))
    {
      (void)os_dma_mapping_release(&stream->active_mapping);
    }
}

static os_result alloc_internal_bounce_block(uint8_t master_id,
                                             uint8_t dir,
                                             uint32_t min_bytes,
                                             uint32_t preferred_bytes,
                                             uint32_t max_bytes,
                                             uint32_t align,
                                             os_memory_window *out_win_copy,
                                             const os_cache_ops **out_cache_ops,
                                             uint8_t **out_cpu_buf,
                                             uintptr_t *out_bus_addr,
                                             uint32_t *out_bytes,
                                             os_dma_mapping *out_mapping)
{
  uint8_t *dma_buf = NULL;
  os_memory_window dma_win_copy;
  const os_cache_ops *cache_ops = NULL;
  uintptr_t bus_addr = 0u;
  uint32_t chosen_bytes = 0u;
  irqstate_t flags;
  os_result alloc_res;
  uint32_t req;

  *out_mapping = OS_DMA_MAPPING_NONE;
  memset(&dma_win_copy, 0, sizeof(dma_win_copy));

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (master_id == 0u)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  req = preferred_bytes >= min_bytes ? preferred_bytes : min_bytes;
  if (req > max_bytes)
    {
      req = max_bytes;
    }

  alloc_res = os_dma_alloc(master_id, OS_DMA_ALLOC_FAST, (size_t)req,
                           (size_t)align, &dma_buf, &bus_addr);
  if (alloc_res.code != OS_OK)
    {
      return alloc_res;
    }

  if ((bus_addr % align) != 0u ||
      !lookup_live_window_snapshot((uintptr_t)dma_buf,
                                   (size_t)req,
                                   &dma_win_copy,
                                   &cache_ops,
                                   NULL))
    {
      (void)os_dma_free(dma_buf);
      return dma_res(OS_ALIGNMENT_ERROR);
    }

  chosen_bytes = req;
  if (dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint32_t line = dma_win_copy.cache_line_bytes;
      if (line > 0u && (chosen_bytes % line) != 0u)
        {
          chosen_bytes = (chosen_bytes + (line - 1u)) & ~(line - 1u);
        }
      if (cache_ops == NULL ||
          (dir == OS_DMA_DIR_RX && cache_ops->invalidate == NULL) ||
          (dir == OS_DMA_DIR_TX &&
           dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
           cache_ops->clean == NULL &&
           cache_ops->clean_invalidate == NULL))
        {
          (void)os_dma_free(dma_buf);
          return dma_res(OS_CONFIG_CONFLICT);
        }
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology || g_active_mappings == UINT32_MAX)
    {
      bool had_topo = g_has_topology;
      spin_unlock_irqrestore(&g_dma_lock, flags);
      (void)os_dma_free(dma_buf);
      return dma_res(had_topo ? OS_NO_MEMORY : OS_UNAVAILABLE);
    }
  g_active_mappings++;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  memset(out_mapping, 0, sizeof(*out_mapping));
  out_mapping->caller_buf = NULL;
  out_mapping->dma_buf = dma_buf;
  out_mapping->bus_addr = bus_addr;
  out_mapping->length = chosen_bytes;
  out_mapping->dma_span = chosen_bytes;
  out_mapping->state_magic = OS_DMA_MAPPING_ACTIVE_MAGIC;
  out_mapping->cache_line_bytes = dma_win_copy.cache_line_bytes;
  out_mapping->cache_policy = dma_win_copy.cache_policy;
  out_mapping->direction = dir;
  out_mapping->master_id = master_id;
  out_mapping->flags =
    OS_DMA_MAP_FLAG_BOUNCED |
    ((dma_win_copy.cache_policy == OS_CACHE_POLICY_NONE)
       ? OS_DMA_MAP_FLAG_COHERENT
       : 0u);

  *out_win_copy = dma_win_copy;
  *out_cache_ops = cache_ops;
  *out_cpu_buf = dma_buf;
  *out_bus_addr = bus_addr;
  *out_bytes = chosen_bytes;
  return OS_RESULT_OK;
}

os_result os_dma_prepare_circular_rx(uint8_t master_id,
                                     uint8_t *ring_cpu,
                                     uint32_t ring_bytes,
                                     uint16_t align_bytes,
                                     uint32_t max_step_bytes,
                                     uintptr_t *out_bus_addr)
{
  os_memory_window ring_win;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint32_t max_step = max_step_bytes > 0u ? max_step_bytes : UINT32_MAX;
  uint64_t master_bit;
  uintptr_t bus_addr;
  os_result res;

  if (out_bus_addr != NULL)
    {
      *out_bus_addr = 0u;
    }

  if (ring_cpu == NULL || ring_bytes < 4u || master_id >= 64u ||
      (align & (align - 1u)) != 0u || out_bus_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (!lookup_live_window_snapshot((uintptr_t)ring_cpu, (size_t)ring_bytes,
                                   &ring_win, &cache_ops, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if ((ring_win.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  master_bit = UINT64_C(1) << master_id;
  if ((ring_win.master_mask & master_bit) == 0ULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  bus_addr = ring_win.dma_base + ((uintptr_t)ring_cpu - ring_win.cpu_base);
  if ((bus_addr % align) != 0u ||
      (ring_bytes % align) != 0u ||
      ring_bytes > max_step)
    {
      return dma_res(OS_ALIGNMENT_ERROR);
    }

  if (ring_win.cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = ring_win.cache_line_bytes;
      if (line == 0u ||
          (((uintptr_t)ring_cpu % line) != 0u) ||
          ((ring_bytes % line) != 0u))
        {
          return dma_res(OS_ALIGNMENT_ERROR);
        }
    }

  res = cache_clean_invalidate_span(cache_ops, &ring_win,
                                    (uintptr_t)ring_cpu,
                                    (size_t)ring_bytes);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_bus_addr = bus_addr;
  return OS_RESULT_OK;
}

void os_dma_rearm_circular_rx(const uint8_t *ring_cpu, uint32_t ring_bytes)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;

  if (ring_cpu == NULL || ring_bytes == 0u)
    {
      return;
    }

  if (!lookup_live_window_snapshot((uintptr_t)ring_cpu, (size_t)ring_bytes,
                                   &win, &cache_ops, NULL))
    {
      return;
    }

  (void)cache_clean_invalidate_span(cache_ops, &win,
                                    (uintptr_t)ring_cpu, (size_t)ring_bytes);
}

void os_dma_invalidate_circular_range(const uint8_t *ring_cpu,
                                      uint32_t ring_bytes,
                                      uint32_t offset,
                                      uint32_t count)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  uint32_t first;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (ring_cpu == NULL || ring_bytes == 0u || count == 0u)
    {
      return;
    }

  if (!lookup_live_window_snapshot((uintptr_t)ring_cpu, (size_t)ring_bytes,
                                   &win, &cache_ops, NULL))
    {
      return;
    }

  if (win.cache_policy == OS_CACHE_POLICY_NONE ||
      cache_ops == NULL || cache_ops->invalidate == NULL)
    {
      return;
    }

  if (count >= ring_bytes)
    {
      offset = 0u;
      count = ring_bytes;
    }
  else
    {
      offset %= ring_bytes;
    }

  first = ring_bytes - offset;
  if (count < first)
    {
      first = count;
    }

  if (cache_align_range((uintptr_t)(ring_cpu + offset), (size_t)first,
                        win.cache_line_bytes, &c_start, &c_len))
    {
      cache_ops->invalidate(c_start, c_len);
    }

  if (count > first)
    {
      uint32_t second = count - first;
      if (cache_align_range((uintptr_t)ring_cpu, (size_t)second,
                            win.cache_line_bytes, &c_start, &c_len))
        {
          cache_ops->invalidate(c_start, c_len);
        }
    }
}

os_result os_dma_prepare_fixed_byte(uint8_t master_id,
                                    uint8_t dir,
                                    uint8_t *local_line,
                                    uint32_t local_bytes,
                                    uint8_t fill_byte,
                                    uint16_t align_bytes,
                                    uintptr_t *out_bus_addr,
                                    os_dma_mapping *out_fallback_mapping)
{
  bool has_topo = false;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  irqstate_t flags;
  os_result res;

  if (out_fallback_mapping != NULL)
    {
      *out_fallback_mapping = OS_DMA_MAPPING_NONE;
    }

  if (master_id >= 64u || (align & (align - 1u)) != 0u ||
      out_bus_addr == NULL || out_fallback_mapping == NULL ||
      (dir != OS_DMA_DIR_TX && dir != OS_DMA_DIR_RX))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  has_topo = g_has_topology;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  master_bit = UINT64_C(1) << master_id;

  if (local_line != NULL && local_bytes >= align)
    {
      os_memory_window win;
      const os_cache_ops *cache_ops = NULL;
      if (lookup_live_window_snapshot((uintptr_t)local_line,
                                      (size_t)local_bytes,
                                      &win, &cache_ops, NULL) &&
          (win.access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
          (win.master_mask & master_bit) != 0ULL)
        {
          uintptr_t bus =
            win.dma_base + ((uintptr_t)local_line - win.cpu_base);
          bool cache_ok = true;
          if (win.cache_policy != OS_CACHE_POLICY_NONE)
            {
              uint16_t line = win.cache_line_bytes;
              cache_ok = (line > 0u) &&
                         (((uintptr_t)local_line % line) == 0u) &&
                         ((local_bytes % line) == 0u);
            }

          if ((bus % align) == 0u && cache_ok)
            {
              if (dir == OS_DMA_DIR_TX)
                {
                  memset(local_line, fill_byte, align);
                  if (win.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
                    {
                      if (cache_ops == NULL)
                        {
                          return dma_res(OS_CONFIG_CONFLICT);
                        }
                      if (cache_ops->clean != NULL)
                        {
                          cache_ops->clean((uintptr_t)local_line,
                                           (size_t)local_bytes);
                        }
                      else if (cache_ops->clean_invalidate != NULL)
                        {
                          cache_ops->clean_invalidate(
                              (uintptr_t)local_line, (size_t)local_bytes);
                        }
                      else
                        {
                          return dma_res(OS_CONFIG_CONFLICT);
                        }
                    }
                }
              else if (win.cache_policy != OS_CACHE_POLICY_NONE)
                {
                  if (cache_ops == NULL || cache_ops->invalidate == NULL)
                    {
                      return dma_res(OS_CONFIG_CONFLICT);
                    }
                  cache_ops->invalidate((uintptr_t)local_line,
                                        (size_t)local_bytes);
                }

              *out_bus_addr = bus;
              return OS_RESULT_OK;
            }
        }
    }

  {
    os_memory_window b_win;
    const os_cache_ops *cache_ops = NULL;
    uint8_t *b_cpu = NULL;
    uintptr_t b_bus = 0u;
    uint32_t b_bytes = 0u;

    res = alloc_internal_bounce_block(master_id, dir,
                                      align, align, UINT32_MAX, align,
                                      &b_win, &cache_ops, &b_cpu, &b_bus,
                                      &b_bytes, out_fallback_mapping);
    if (res.code != OS_OK)
      {
        return res;
      }

    if (dir == OS_DMA_DIR_TX)
      {
        memset(b_cpu, fill_byte, b_bytes);
        if (b_win.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
            cache_ops != NULL)
          {
            if (cache_ops->clean != NULL)
              {
                cache_ops->clean((uintptr_t)b_cpu, (size_t)b_bytes);
              }
            else if (cache_ops->clean_invalidate != NULL)
              {
                cache_ops->clean_invalidate((uintptr_t)b_cpu, (size_t)b_bytes);
              }
          }
      }
    else if (b_win.cache_policy != OS_CACHE_POLICY_NONE &&
             cache_ops != NULL && cache_ops->invalidate != NULL)
      {
        cache_ops->invalidate((uintptr_t)b_cpu, (size_t)b_bytes);
      }

    *out_bus_addr = b_bus;
    return OS_RESULT_OK;
  }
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

          if (ranges_overlap((uintptr_t)cpu_base, (size_t)size,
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

  /* Phase 1 (under g_dma_lock): pin topology & heap list via g_topology_updating */
  flags = spin_lock_irqsave(&g_dma_lock);
  if (!g_has_topology)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_UNAVAILABLE);
    }
  if (g_topology_updating)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY);
    }
  if (count == 0u)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return OS_RESULT_OK;
    }
  if (g_window_count == 0u)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (count > UINT32_MAX - g_dma_heap_count)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NO_MEMORY);
    }
  g_topology_updating = true;
  win_count = g_window_count;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  /* Phase 2 (outside g_dma_lock, with g_topology_updating == true):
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
          const os_memory_window *cand = &g_windows[k];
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
          !validate_cache_ops_for_policy(g_cache_ops, w->cache_policy))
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

      for (h = g_dma_heaps_head; h != NULL; h = h->next)
        {
          if (!h->active)
            {
              continue;
            }
          if (os_typed_ascii_ieq(h->name, node->name) ||
              (h->size > 0u &&
               ranges_overlap(h->cpu_base, h->size,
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
              ranges_overlap(nodes[j]->cpu_base, nodes[j]->size,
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
      if (!dma_backend_init(nodes[i]->name,
                            nodes[i]->cpu_base,
                            nodes[i]->size,
                            &nodes[i]->backend))
        {
          res = dma_res(OS_NO_MEMORY);
          goto fail;
        }
      inited++;
    }

  /* Phase 3 (under g_dma_lock): atomically publish all count nodes at once */
  flags = spin_lock_irqsave(&g_dma_lock);
  {
    dma_heap_slot **tail_pp = &g_dma_heaps_head;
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

  g_dma_heap_count += count;
  g_topology_updating = false;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  dma_meta_free(nodes);
  dma_meta_free(frag_counts);
  return OS_RESULT_OK;

fail:
  for (i = 0u; i < inited; i++)
    {
      dma_backend_destroy(&nodes[i]->backend);
    }
  for (i = 0u; i < allocated; i++)
    {
      dma_meta_free(nodes[i]);
    }
  dma_meta_free(nodes);
  dma_meta_free(frag_counts);
  finish_topology_update_unlock();
  return res;
}
