#ifndef __DRIVERS_TYPED_PLATFORM_DMA_INTERNAL_H
#define __DRIVERS_TYPED_PLATFORM_DMA_INTERNAL_H

#ifdef __NuttX__
#  include <nuttx/config.h>
#  include <nuttx/mm/mm.h>
#endif

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OS_DMA_VALID_ACCESS_MASK \
  ((uint8_t)(OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE))

#define OS_DMA_MAP_FLAG_BOUNCED     UINT8_C(1u << 0)
#define OS_DMA_MAP_FLAG_COHERENT    UINT8_C(1u << 1)
#define OS_DMA_MAP_FLAG_COMPLETED   UINT8_C(1u << 2)

/* Stack fastpath capacity for candidate heap sorting; keeps ARM -Og frames
 * well under 256 B while covering typical MCU domain counts with zero alloc.
 */
#define DMA_SMALL_CAND_CAP          8u
#define DMA_MIN_HEAP_BYTES          64u

/* Self-contained immutable topology view: topo.windows points to windows[],
 * immediately followed by the packed NUL-terminated window name blob.
 */
typedef struct dma_topo_view
{
  struct dma_topo_view *retired_next;
  os_memory_topology topo;
#ifndef __NuttX__
  size_t data_bytes;
  size_t cap_bytes;
  uint64_t seq;
#endif
  bool exposed;
  os_memory_window windows[];
} dma_topo_view;

#ifdef __NuttX__
typedef struct dma_heap_backend
{
  struct mm_heap_s *mm_heap;
  struct mm_heap_s *heap_owner;
} dma_heap_backend;
#else
struct host_dma_block;

typedef struct dma_heap_backend
{
  struct host_dma_block *head;
  uintptr_t arena_start;
  uintptr_t arena_end;
  spinlock_t lock;
} dma_heap_backend;

typedef void (*host_dma_post_alloc_hook_fn)(uint8_t *ptr,
                                            size_t eff_align,
                                            size_t aligned_bytes);
void host_dma_set_post_alloc_hook(host_dma_post_alloc_hook_fn hook);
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
  bool active;
  bool marked_keep;
  bool retiring;
  dma_heap_backend backend;
  char name[];
} dma_heap_slot;

/* Shared internal state across dma_topology.c, dma_heap.c, and dma_map.c */

extern spinlock_t g_os_dma_lock;
extern os_memory_window *g_os_dma_windows;
extern uint32_t g_os_dma_window_count;
extern const os_cache_ops *g_os_dma_cache_ops;
extern bool g_os_dma_has_topology;
extern bool g_os_dma_topology_updating;

extern dma_heap_slot *g_os_dma_heaps_head;
extern uint32_t g_os_dma_heap_count;

extern uint32_t g_os_dma_active_mappings;

static inline os_result dma_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_MEMORY, 0u, 0u);
}

static inline os_result dma_unlock_res(irqstate_t flags, uint16_t code)
{
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return code == OS_OK ? OS_RESULT_OK : dma_res(code);
}

static inline bool os_dma_priv_is_pow2_u32(uint32_t v)
{
  return v != 0u && (v & (v - 1u)) == 0u;
}

static inline bool os_dma_priv_align_arg_valid(size_t align)
{
  return align == 0u ||
         ((align & (align - 1u)) == 0u && align <= (SIZE_MAX / 2u));
}

static inline bool os_dma_priv_mapping_active(const os_dma_mapping *m)
{
  return os_dma_mapping_is_active(m);
}

static inline bool os_dma_priv_span_in_window(const os_memory_window *w,
                                              uintptr_t addr, size_t len)
{
  return w != NULL && len > 0u && addr >= w->cpu_base && len <= w->size &&
         (addr - w->cpu_base) <= (w->size - len);
}

static inline bool os_dma_priv_ranges_overlap(uintptr_t a_base, size_t a_size,
                                              uintptr_t b_base, size_t b_size)
{
  uintptr_t a_end;
  uintptr_t b_end;

  if (a_size == 0u || b_size == 0u)
    {
      return false;
    }

  a_end = (a_base > UINTPTR_MAX - (a_size - 1u)) ? UINTPTR_MAX
                                                 : (a_base + (a_size - 1u));
  b_end = (b_base > UINTPTR_MAX - (b_size - 1u)) ? UINTPTR_MAX
                                                 : (b_base + (b_size - 1u));
  return a_base <= b_end && b_base <= a_end;
}

static inline bool os_dma_priv_cache_ops_valid_for_dir(const os_cache_ops *ops,
                                                       uint8_t policy,
                                                       uint8_t dir)
{
  if (policy == OS_CACHE_POLICY_NONE)
    {
      return true;
    }
  if (ops == NULL)
    {
      return false;
    }
  if (dir == OS_DMA_DIR_RX)
    {
      return ops->invalidate != NULL;
    }
  return policy != OS_CACHE_POLICY_WRITE_BACK ||
         ops->clean != NULL || ops->clean_invalidate != NULL;
}

static inline bool os_dma_priv_slot_owns_arena(const dma_heap_slot *h)
{
#ifdef __NuttX__
  return h != NULL && !h->use_krn_heap && h->size > 0u;
#else
  return h != NULL && h->size > 0u;
#endif
}

static inline void os_dma_priv_unpin_slot_locked(dma_heap_slot *h)
{
  if (h != NULL && h->active_ops > 0u)
    {
      h->active_ops--;
    }
}

/* Topology & cache maintenance internal helpers (dma_topology.c) */

const os_memory_window *os_dma_priv_find_window_in_array(
    const os_memory_window *windows, uint32_t window_count,
    uintptr_t addr, size_t len);
bool os_dma_priv_lookup_live_window_snapshot(
    uintptr_t addr, size_t len, os_memory_window *out_copy,
    const os_cache_ops **out_cache_ops, bool *out_has_topo);
bool os_dma_priv_validate_window_policy_fields(
    uintptr_t cpu_base, size_t size, uint8_t access,
    uint8_t cache_policy, uint16_t cache_line_bytes);
bool os_dma_priv_validate_cache_ops_for_policy(
    const os_cache_ops *cache_ops, uint8_t cache_policy);
os_result os_dma_priv_validate_heap_window(
    const os_memory_window *windows, uint32_t window_count,
    const os_cache_ops *cache_ops, uintptr_t cpu_base, uintptr_t dma_base,
    size_t size, uint64_t master_mask, bool check_master_mask,
    uint16_t ro_err_code, const os_memory_window **out_win,
    uint32_t *out_win_idx, uintptr_t *out_expected_dma);
bool os_dma_priv_cache_align_range(uintptr_t addr, size_t len, uint16_t line,
                                   uintptr_t *out_start, size_t *out_len);
os_result os_dma_priv_cache_clean(const os_cache_ops *ops,
                                  uintptr_t addr, size_t len);
os_result os_dma_priv_cache_clean_invalidate(const os_cache_ops *ops,
                                             uint8_t policy,
                                             uintptr_t addr, size_t len);
os_result os_dma_priv_cache_clean_invalidate_span(
    const os_cache_ops *cache_ops, const os_memory_window *win,
    uintptr_t addr, size_t len);
void os_dma_priv_finish_topology_update_unlock(void);
void os_dma_priv_retire_all_heaps(bool clear_topology);

/* Heap registry & backend internal helpers (dma_heap.c / host_dma_backend.c) */

os_result os_dma_priv_alloc(uint8_t master_id, os_dma_alloc_policy policy,
                            size_t bytes, size_t align,
                            uint8_t **out_cpu_addr, uintptr_t *out_dma_addr,
                            size_t *out_alloc_bytes);
dma_heap_slot *os_dma_priv_alloc_heap_slot(const char *base_name,
                                           uint32_t frag_idx);
bool os_dma_priv_any_heap_op_active_locked(void);
bool os_dma_priv_heap_conflicts_locked(const char *name,
                                       uintptr_t cpu_base, size_t size);
dma_heap_slot **os_dma_priv_heaps_tail_locked(void);
void os_dma_priv_publish_heap_locked(dma_heap_slot ***tail_pp,
                                     dma_heap_slot *node);
bool os_dma_priv_backend_can_init(uintptr_t cpu_base, size_t size);
bool os_dma_priv_backend_init(const char *stable_name, uintptr_t cpu_base,
                              size_t size, dma_heap_backend *out);
void os_dma_priv_backend_destroy(dma_heap_backend *backend);
uint8_t *os_dma_priv_backend_alloc(dma_heap_backend *backend,
                                   bool use_krn_heap,
                                   size_t eff_align, size_t aligned_bytes);
os_result os_dma_priv_backend_free(dma_heap_backend *backend,
                                   bool use_krn_heap, uint8_t *cpu_addr);
void os_dma_priv_backend_stats(dma_heap_backend *backend, bool use_krn_heap,
                               size_t *out_arena, size_t *out_free,
                               size_t *out_largest);
size_t os_dma_priv_backend_bounce_reserve(size_t gran, size_t base_gran);
bool os_dma_priv_backend_krn_matches(uintptr_t cpu_base, size_t size,
                                     uintptr_t addr);
void os_dma_priv_destroy_retired_list(dma_heap_slot *retire_head);
void os_dma_priv_unlink_retiring_heaps_locked(void);
void os_dma_priv_free_retired_nodes(dma_heap_slot *retire_head);
void os_dma_priv_finish_retire(dma_heap_slot *destroy_head,
                               dma_heap_slot *extra_free_head,
                               bool clear_updating);

#ifdef __NuttX__
static inline void os_dma_priv_topo_bump_seq_locked(void)
{
}
#else
void os_dma_priv_topo_bump_seq_locked(void);
bool os_dma_priv_host_try_get_tls_topology(
    dma_topo_view *const *live_view_pp,
    const os_memory_topology **out_topo);
#endif

#endif /* __DRIVERS_TYPED_PLATFORM_DMA_INTERNAL_H */
