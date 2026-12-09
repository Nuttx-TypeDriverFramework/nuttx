/* =========================================================================
 * Host ASan DMA Heap Coalescing Backend & Per-Thread Topology Snapshot Cache
 * Mounted alongside platform/dma_{topology,heap,map}.c in Host CMake tests so
 * production firmware files stay free of Host test scaffolding.
 * =========================================================================
 */

#include <drivers/typed/platform/dma_internal.h>

#include <string.h>

#define HOST_DMA_HDR_MAGIC_ALLOC UINT32_C(0x444D4141)
#define HOST_DMA_HDR_MAGIC_FREE  UINT32_C(0x444D4146)

typedef struct host_dma_block
{
  uint32_t magic;
  uint32_t reserved;
  size_t block_size;
  struct host_dma_block *prev;
  struct host_dma_block *next;
#if UINTPTR_MAX <= UINT32_MAX
  uint32_t pad32[3];
#endif
} host_dma_block;

_Static_assert(sizeof(host_dma_block) == 32u,
               "host_dma_block must occupy exactly one 32B cache line");

#define HOST_DMA_ALIGN (sizeof(host_dma_block))
#define HOST_DMA_MASK  ((uintptr_t)(HOST_DMA_ALIGN - 1u))

static host_dma_post_alloc_hook_fn g_host_post_alloc_hook;

void host_dma_set_post_alloc_hook(host_dma_post_alloc_hook_fn hook)
{
  __atomic_store_n(&g_host_post_alloc_hook, hook, __ATOMIC_RELEASE);
}

static bool host_dma_compute_arena(uintptr_t cpu_base, size_t size,
                                   uintptr_t *out_start, size_t *out_usable)
{
  uintptr_t start;
  size_t lead;
  size_t usable;

  if (cpu_base == 0u || size < 2u * HOST_DMA_ALIGN ||
      cpu_base > UINTPTR_MAX - HOST_DMA_MASK)
    {
      return false;
    }
  start = (cpu_base + HOST_DMA_MASK) & ~HOST_DMA_MASK;
  lead = (size_t)(start - cpu_base);
  if (lead >= size)
    {
      return false;
    }
  usable = (size - lead) & ~(size_t)HOST_DMA_MASK;
  if (usable < 2u * HOST_DMA_ALIGN || start > UINTPTR_MAX - usable)
    {
      return false;
    }
  if (out_start != NULL)
    {
      *out_start = start;
    }
  if (out_usable != NULL)
    {
      *out_usable = usable;
    }
  return true;
}

static void host_dma_insert_after(host_dma_block *prev, host_dma_block *node,
                                  uint32_t magic, size_t block_size)
{
  host_dma_block *after = prev->next;

  node->magic = magic;
  node->reserved = 0u;
  node->block_size = block_size;
  node->prev = prev;
  node->next = after;
  prev->next = node;
  if (after != NULL)
    {
      after->prev = node;
    }
}

static void host_dma_try_merge_next(host_dma_block *b)
{
  if (b != NULL && b->next != NULL && b->next->magic == HOST_DMA_HDR_MAGIC_FREE)
    {
      host_dma_block *nxt = b->next;
      b->block_size += nxt->block_size;
      b->next = nxt->next;
      if (b->next != NULL)
        {
          b->next->prev = b;
        }
    }
}

bool os_dma_priv_backend_can_init(uintptr_t cpu_base, size_t size)
{
  return host_dma_compute_arena(cpu_base, size, NULL, NULL);
}

bool os_dma_priv_backend_init(const char *stable_name, uintptr_t cpu_base,
                              size_t size, dma_heap_backend *out)
{
  uintptr_t start = 0u;
  size_t usable = 0u;

  (void)stable_name;
  memset(out, 0, sizeof(*out));
  if (!host_dma_compute_arena(cpu_base, size, &start, &usable))
    {
      return false;
    }

  spin_lock_init(&out->lock);
  out->arena_start = start;
  out->arena_end = start + usable;
  out->head = (host_dma_block *)start;
  memset(out->head, 0, sizeof(*out->head));
  out->head->magic = HOST_DMA_HDR_MAGIC_FREE;
  out->head->block_size = usable;
  return true;
}

void os_dma_priv_backend_destroy(dma_heap_backend *backend)
{
  if (backend != NULL)
    {
      memset(backend, 0, sizeof(*backend));
    }
}

uint8_t *os_dma_priv_backend_alloc(dma_heap_backend *backend,
                                   bool use_krn_heap,
                                   size_t eff_align, size_t aligned_bytes)
{
  irqstate_t flags;
  uintptr_t mask;
  uint8_t *result = NULL;
  host_dma_block *b;

  (void)use_krn_heap;
  if (backend == NULL || backend->arena_end == 0u || eff_align == 0u)
    {
      return NULL;
    }

  mask = (uintptr_t)eff_align - 1u;
  flags = spin_lock_irqsave(&backend->lock);
  for (b = backend->head; b != NULL; b = b->next)
    {
      uintptr_t blk_addr = (uintptr_t)b;
      uintptr_t blk_end;
      uintptr_t p;
      uintptr_t hdr_addr;
      size_t prefix;
      size_t need;
      host_dma_block *alloc_hdr;

      if (b->magic != HOST_DMA_HDR_MAGIC_FREE || b->block_size < HOST_DMA_ALIGN)
        {
          continue;
        }
      blk_end = blk_addr + b->block_size;
      if (blk_addr + HOST_DMA_ALIGN > UINTPTR_MAX - mask)
        {
          continue;
        }

      p = (blk_addr + HOST_DMA_ALIGN + mask) & ~mask;
      hdr_addr = p - HOST_DMA_ALIGN;
      prefix = (size_t)(hdr_addr - blk_addr);
      if (prefix > 0u && prefix < HOST_DMA_ALIGN)
        {
          uintptr_t min_p = blk_addr + 2u * HOST_DMA_ALIGN;
          if (min_p < blk_addr || min_p > UINTPTR_MAX - mask)
            {
              continue;
            }
          p = (min_p + mask) & ~mask;
          hdr_addr = p - HOST_DMA_ALIGN;
          prefix = (size_t)(hdr_addr - blk_addr);
        }
      if (p > blk_end || (size_t)(blk_end - p) < aligned_bytes)
        {
          continue;
        }

      if (prefix >= HOST_DMA_ALIGN)
        {
          b->block_size = prefix;
          alloc_hdr = (host_dma_block *)hdr_addr;
          host_dma_insert_after(b, alloc_hdr, HOST_DMA_HDR_MAGIC_ALLOC,
                                (size_t)(blk_end - hdr_addr));
        }
      else
        {
          alloc_hdr = b;
          alloc_hdr->magic = HOST_DMA_HDR_MAGIC_ALLOC;
        }

      need = HOST_DMA_ALIGN + aligned_bytes;
      if (alloc_hdr->block_size - need >= HOST_DMA_ALIGN)
        {
          size_t suffix = alloc_hdr->block_size - need;
          alloc_hdr->block_size = need;
          host_dma_insert_after(
            alloc_hdr, (host_dma_block *)((uintptr_t)alloc_hdr + need),
            HOST_DMA_HDR_MAGIC_FREE, suffix);
        }
      result = (uint8_t *)p;
      break;
    }
  spin_unlock_irqrestore(&backend->lock, flags);

  if (result != NULL)
    {
      host_dma_post_alloc_hook_fn hook =
        __atomic_load_n(&g_host_post_alloc_hook, __ATOMIC_ACQUIRE);
      if (hook != NULL)
        {
          hook(result, eff_align, aligned_bytes);
        }
    }
  return result;
}

os_result os_dma_priv_backend_free(dma_heap_backend *backend,
                                   bool use_krn_heap, uint8_t *cpu_addr)
{
  irqstate_t flags;
  os_result res = dma_res(OS_INVALID_ARGUMENT);
  host_dma_block *b;

  (void)use_krn_heap;
  if (backend == NULL || backend->arena_end == 0u)
    {
      return res;
    }

  flags = spin_lock_irqsave(&backend->lock);
  for (b = backend->head; b != NULL; b = b->next)
    {
      if ((uintptr_t)b + HOST_DMA_ALIGN == (uintptr_t)cpu_addr)
        {
          if (b->magic == HOST_DMA_HDR_MAGIC_ALLOC)
            {
              b->magic = HOST_DMA_HDR_MAGIC_FREE;
              host_dma_try_merge_next(b);
              if (b->prev != NULL && b->prev->magic == HOST_DMA_HDR_MAGIC_FREE)
                {
                  host_dma_try_merge_next(b->prev);
                }
              res = OS_RESULT_OK;
            }
          break;
        }
    }
  spin_unlock_irqrestore(&backend->lock, flags);
  return res;
}

void os_dma_priv_backend_stats(dma_heap_backend *backend, bool use_krn_heap,
                               size_t *out_arena, size_t *out_free,
                               size_t *out_largest)
{
  irqstate_t flags;
  size_t free_sum = 0u;
  size_t largest = 0u;
  host_dma_block *b;

  (void)use_krn_heap;
  if (out_arena != NULL)
    {
      *out_arena = 0u;
    }
  if (backend != NULL && backend->arena_end != 0u)
    {
      flags = spin_lock_irqsave(&backend->lock);
      for (b = backend->head; b != NULL; b = b->next)
        {
          if (b->magic == HOST_DMA_HDR_MAGIC_FREE &&
              b->block_size > HOST_DMA_ALIGN)
            {
              size_t avail = b->block_size - HOST_DMA_ALIGN;
              free_sum += avail;
              if (avail > largest)
                {
                  largest = avail;
                }
            }
        }
      spin_unlock_irqrestore(&backend->lock, flags);
    }
  if (out_free != NULL)
    {
      *out_free = free_sum;
    }
  if (out_largest != NULL)
    {
      *out_largest = largest;
    }
}

size_t os_dma_priv_backend_bounce_reserve(size_t gran, size_t base_gran)
{
  (void)gran;
  (void)base_gran;
  return 0u;
}

bool os_dma_priv_backend_krn_matches(uintptr_t cpu_base, size_t size,
                                     uintptr_t addr)
{
  return size > 0u && addr >= cpu_base && (addr - cpu_base) < size;
}

/* =========================================================================
 * Host Per-Thread Topology Snapshot Cache
 * =========================================================================
 */

typedef struct dma_tls_snap_node
{
  struct dma_tls_snap_node *next;
  dma_topo_view *view;
} dma_tls_snap_node;

/* Intentional LeakSanitizer (LSan) reachability anchor: keeps each thread's
 * reusable _Thread_local topology snapshot reachable across worker-thread exit
 * (O(threads) bounded memory, avoids Win32 TLS destructor boilerplate).
 */
static dma_tls_snap_node *g_os_dma_tls_nodes;
static uint64_t g_os_dma_topo_seq = 1u;
static _Thread_local dma_topo_view *t_os_dma_topo_snap;
static _Thread_local dma_tls_snap_node *t_os_dma_topo_node;

void os_dma_priv_topo_bump_seq_locked(void)
{
  if (++g_os_dma_topo_seq == 0u)
    {
      g_os_dma_topo_seq = 1u;
    }
}

bool os_dma_priv_host_try_get_tls_topology(
    dma_topo_view *const *live_view_pp,
    const os_memory_topology **out_topo)
{
  while (!up_interrupt_context())
    {
      irqstate_t flags;
      const dma_topo_view *src;
      size_t need;
      dma_topo_view *new_snap;

      flags = spin_lock_irqsave(&g_os_dma_lock);
      src = *live_view_pp;
      if (!g_os_dma_has_topology || src == NULL)
        {
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          *out_topo = NULL;
          return true;
        }
      if (t_os_dma_topo_snap != NULL &&
          t_os_dma_topo_snap->seq == g_os_dma_topo_seq)
        {
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          *out_topo = &t_os_dma_topo_snap->topo;
          return true;
        }

      need = src->data_bytes;
      if (t_os_dma_topo_snap != NULL && t_os_dma_topo_snap->cap_bytes >= need)
        {
          size_t wb = (size_t)src->topo.window_count * sizeof(os_memory_window);
          const char *sn = (const char *)((const uint8_t *)src->windows + wb);
          char *dn = (char *)((uint8_t *)t_os_dma_topo_snap->windows + wb);
          uint32_t i;

          memcpy(t_os_dma_topo_snap->windows, src->windows, need);
          for (i = 0u; i < src->topo.window_count; i++)
            {
              t_os_dma_topo_snap->windows[i].name =
                dn + (src->windows[i].name - sn);
            }
          t_os_dma_topo_snap->data_bytes = need;
          t_os_dma_topo_snap->seq = g_os_dma_topo_seq;
          t_os_dma_topo_snap->topo = src->topo;
          t_os_dma_topo_snap->topo.windows = t_os_dma_topo_snap->windows;
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          *out_topo = &t_os_dma_topo_snap->topo;
          return true;
        }
      spin_unlock_irqrestore(&g_os_dma_lock, flags);

      if (need > SIZE_MAX - sizeof(dma_topo_view))
        {
          break;
        }
      new_snap = (dma_topo_view *)os_typed_zalloc(sizeof(dma_topo_view) + need);
      if (new_snap == NULL)
        {
          break;
        }
      new_snap->cap_bytes = need;
      if (t_os_dma_topo_node == NULL)
        {
          t_os_dma_topo_node =
            (dma_tls_snap_node *)os_typed_zalloc(sizeof(*t_os_dma_topo_node));
          if (t_os_dma_topo_node != NULL)
            {
              flags = spin_lock_irqsave(&g_os_dma_lock);
              t_os_dma_topo_node->next = g_os_dma_tls_nodes;
              t_os_dma_topo_node->view = new_snap;
              g_os_dma_tls_nodes = t_os_dma_topo_node;
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
            }
        }
      else
        {
          flags = spin_lock_irqsave(&g_os_dma_lock);
          t_os_dma_topo_node->view = new_snap;
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
        }
      os_typed_free(t_os_dma_topo_snap);
      t_os_dma_topo_snap = new_snap;
    }

  return false;
}
