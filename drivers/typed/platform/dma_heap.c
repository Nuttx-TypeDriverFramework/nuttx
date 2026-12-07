#include <drivers/typed/platform/dma_internal.h>

#ifdef __NuttX__
#  include <assert.h>
#endif
#include <string.h>

typedef struct dma_heap_cand_key
{
  dma_heap_slot *slot;
  size_t sort_size;
  uint16_t order_idx;
  uint8_t preference;
  uint8_t specificity;
} dma_heap_cand_key;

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

dma_heap_slot *os_dma_priv_alloc_heap_slot_with_name(const char *name)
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

/* =========================================================================
 * Independent Multi-Heap Backend (NuttX mm_heap_s vs Host coalescing arena)
 * =========================================================================
 */

#ifdef __NuttX__

bool os_dma_priv_backend_init(const char *stable_name,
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

void os_dma_priv_backend_destroy(dma_heap_backend *backend)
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

bool os_dma_priv_backend_init(const char *stable_name,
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

void os_dma_priv_backend_destroy(dma_heap_backend *backend)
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
          uintptr_t min_split_p = blk_addr + 2u * sizeof(host_dma_block);
          if (min_split_p < blk_addr || min_split_p > UINTPTR_MAX - mask)
            {
              continue;
            }
          p = (min_split_p + mask) & ~mask;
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

  /* Phase A (outside g_os_dma_lock): destroy backends while node->name is intact
   * so NuttX procfs_unregister_meminfo() can safely reference the name string.
   */
  for (cur = retire_head; cur != NULL; cur = cur->retire_next)
    {
      if (!cur->is_external)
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

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return;
    }
  g_os_dma_topology_updating = true;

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
          /* Never destroy a node with an in-flight mm_* operation */
          remaining_active++;
          continue;
        }

      /* Keep node->name intact until os_dma_priv_backend_destroy() finishes
       * unregistering any /proc/meminfo reference outside g_os_dma_lock.
       */
      h->active = false;
      h->generation++;
      h->retiring = true;
      h->retire_next = retire_head;
      retire_head = h;
    }

  g_os_dma_heap_count = remaining_active;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  os_dma_priv_destroy_retired_list(retire_head);

  flags = spin_lock_irqsave(&g_os_dma_lock);
  os_dma_priv_unlink_retiring_heaps_locked();
  g_os_dma_topology_updating = false;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  os_dma_priv_free_retired_nodes(retire_head);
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

  w = os_dma_priv_find_window_in_array(g_os_dma_windows, g_os_dma_window_count,
                           desc->cpu_base, desc->size);
  if (w == NULL)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if ((w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_PERMISSION_DENIED);
    }

  if ((desc->master_mask & ~w->master_mask) != 0ULL ||
      !os_dma_priv_validate_cache_ops_for_policy(g_os_dma_cache_ops, w->cache_policy))
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  expected_dma = w->dma_base + (desc->cpu_base - w->cpu_base);
  if (desc->dma_base != 0u && desc->dma_base != expected_dma)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_CONFIG_CONFLICT);
    }

  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
    {
      if (!h->active)
        {
          continue;
        }
      if (os_typed_ascii_ieq(h->name, desc->name) ||
          (h->size > 0u &&
           os_dma_priv_ranges_overlap(h->cpu_base, h->size,
                          desc->cpu_base, desc->size)))
        {
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          return dma_res(OS_CONFIG_CONFLICT);
        }
    }

  if (g_os_dma_heap_count == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NO_MEMORY);
    }

  g_os_dma_topology_updating = true;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Allocate node outside lock */
  node = os_dma_priv_alloc_heap_slot_with_name(desc->name);
  if (node == NULL)
    {
      os_dma_priv_finish_topology_update_unlock();
      return dma_res(OS_NO_MEMORY);
    }

  /* Initialize independent heap backend OUTSIDE g_os_dma_lock */
  init_ok = os_dma_priv_backend_init(node->name,
                             desc->cpu_base,
                             desc->size,
                             &node->backend);
  if (!init_ok)
    {
      dma_meta_free(node);
      os_dma_priv_finish_topology_update_unlock();
      return dma_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology)
    {
      g_os_dma_topology_updating = false;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      os_dma_priv_backend_destroy(&node->backend);
      dma_meta_free(node);
      return dma_res(OS_UNAVAILABLE);
    }

  /* Re-sync live window policy in case os_dma_update_window_policy raced */
  w = os_dma_priv_find_window_in_array(g_os_dma_windows, g_os_dma_window_count,
                           desc->cpu_base, desc->size);
  if (w == NULL || (w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
      !os_dma_priv_validate_cache_ops_for_policy(g_os_dma_cache_ops, w->cache_policy))
    {
      g_os_dma_topology_updating = false;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      os_dma_priv_backend_destroy(&node->backend);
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
    dma_heap_slot **tail_pp = &g_os_dma_heaps_head;
    while (*tail_pp != NULL)
      {
        tail_pp = &(*tail_pp)->next;
      }
    *tail_pp = node;
  }
  g_os_dma_heap_count++;
  g_os_dma_topology_updating = false;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  if (target->use_krn_heap || target->is_external)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (target->alloc_count > 0u || target->active_ops > 0u)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_BUSY);
    }

  /* Two-phase teardown:
   * Phase 1 (locked): mark inactive & retiring while keeping target->name intact
   * so procfs_unregister_meminfo() completes safely outside g_os_dma_lock.
   */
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

  /* Phase 2 (unlocked): destroy backend while target->name stays valid */
  os_dma_priv_backend_destroy(&target->backend);

  /* Phase 3 (re-locked): unlink retired node & clear g_os_dma_topology_updating */
  flags = spin_lock_irqsave(&g_os_dma_lock);
  os_dma_priv_unlink_retiring_heaps_locked();
  g_os_dma_topology_updating = false;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Phase 4 (unlocked): release node metadata */
  dma_meta_free(target);
  return OS_RESULT_OK;
}

uint32_t os_dma_heap_count(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  uint32_t count = g_os_dma_heap_count;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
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

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (g_os_dma_topology_updating)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_BUSY);
    }
  for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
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
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (target->active_ops > 0u)
    {
      target->active_ops--;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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
 * slot while holding g_os_dma_lock (prevents concurrent free).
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

      flags = spin_lock_irqsave(&g_os_dma_lock);
      if (g_os_dma_topology_updating)
        {
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          if (is_heap)
            {
              dma_meta_free(buf);
            }
          return dma_res(OS_BUSY);
        }
      if (!g_os_dma_has_topology)
        {
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          if (is_heap)
            {
              dma_meta_free(buf);
            }
          *out_has_topo = false;
          return OS_RESULT_OK;
        }

      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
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
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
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

      for (i = 0u; i < g_os_dma_window_count; i++)
        {
          const os_memory_window *w = &g_os_dma_windows[i];
          if ((w->access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
              (any_cpu_heap || (w->master_mask & master_bit) != 0ULL) &&
              w->cache_line_bytes > max_line)
            {
              max_line = w->cache_line_bytes;
            }
        }

      match_count = 0u;
      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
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

      spin_unlock_irqrestore(&g_os_dma_lock, flags);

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

  /* Try each candidate heap outside g_os_dma_lock (active_ops already pinned!) */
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

      flags = spin_lock_irqsave(&g_os_dma_lock);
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
          cache_ops = g_os_dma_has_topology ? g_os_dma_cache_ops : NULL;
#ifdef __NuttX__
          mm_heap = use_krn_heap ? KRN_HEAP : slot->backend.mm_heap;
#endif
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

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
              if (os_dma_priv_lookup_live_window_snapshot((uintptr_t)ptr, aligned_bytes,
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

      flags = spin_lock_irqsave(&g_os_dma_lock);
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
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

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

  flags = spin_lock_irqsave(&g_os_dma_lock);
  has_topo = g_os_dma_has_topology;
  if (g_os_dma_has_topology)
    {
      for (h = g_os_dma_heaps_head; h != NULL; h = h->next)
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
              cache_ops = g_os_dma_cache_ops;
#ifdef __NuttX__
              mm_heap = use_krn_heap ? KRN_HEAP : target->backend.mm_heap;
#endif
              if (use_krn_heap)
                {
                  uint32_t w;
                  uint64_t hmask = target->master_mask;
                  for (w = 0u; w < g_os_dma_window_count; w++)
                    {
                      const os_memory_window *win = &g_os_dma_windows[w];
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
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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
          if (os_dma_priv_lookup_live_window_snapshot((uintptr_t)ptr, aligned_bytes,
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

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (ptr != NULL && target->active && target->generation == gen)
    {
      target->alloc_count++;
    }
  if (target->active_ops > 0u)
    {
      target->active_ops--;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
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
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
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
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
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
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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

  flags = spin_lock_irqsave(&g_os_dma_lock);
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
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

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

      flags = spin_lock_irqsave(&g_os_dma_lock);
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
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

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

      flags = spin_lock_irqsave(&g_os_dma_lock);
      if (slot->active_ops > 0u)
        {
          slot->active_ops--;
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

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
