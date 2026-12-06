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

static inline os_result dma_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_MEMORY, 0u, 0u);
}

static inline bool os_dma_priv_ranges_overlap(uintptr_t a_base,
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

/* Shared internal state across dma_topology.c, dma_heap.c, and dma_map.c */

extern spinlock_t g_os_dma_lock;
extern os_memory_window *g_os_dma_windows;
extern uint32_t g_os_dma_window_count;
extern const os_cache_ops *g_os_dma_cache_ops;
extern os_memory_topology g_os_dma_topology_copy;
extern bool g_os_dma_has_topology;
extern bool g_os_dma_topology_updating;

extern dma_heap_slot *g_os_dma_heaps_head;
extern uint32_t g_os_dma_heap_count;

extern uint32_t g_os_dma_active_mappings;

/* Topology & cache geometry internal helpers (dma_topology.c) */

const os_memory_window *os_dma_priv_find_window_in_array(
    const os_memory_window *windows,
    uint32_t window_count,
    uintptr_t addr,
    size_t len);
bool os_dma_priv_lookup_live_window_snapshot(
    uintptr_t addr,
    size_t len,
    os_memory_window *out_copy,
    const os_cache_ops **out_cache_ops,
    bool *out_has_topo);
bool os_dma_priv_validate_window_policy_fields(uintptr_t cpu_base,
                                               size_t size,
                                               uint8_t access,
                                               uint8_t cache_policy,
                                               uint16_t cache_line_bytes);
bool os_dma_priv_validate_cache_ops_for_policy(const os_cache_ops *cache_ops,
                                               uint8_t cache_policy);
bool os_dma_priv_cache_align_range(uintptr_t addr,
                                   size_t len,
                                   uint16_t line,
                                   uintptr_t *out_start,
                                   size_t *out_len);
os_result os_dma_priv_cache_clean_invalidate_span(
    const os_cache_ops *cache_ops,
    const os_memory_window *win,
    uintptr_t addr,
    size_t len);
void os_dma_priv_finish_topology_update_unlock(void);

/* Heap registry & backend internal helpers (dma_heap.c) */

dma_heap_slot *os_dma_priv_alloc_heap_slot_with_name(const char *name);
bool os_dma_priv_any_heap_op_active_locked(void);
bool os_dma_priv_backend_init(const char *stable_name,
                              uintptr_t cpu_base,
                              size_t size,
                              dma_heap_backend *out);
void os_dma_priv_backend_destroy(dma_heap_backend *backend);
void os_dma_priv_unlink_retiring_heaps_locked(void);
void os_dma_priv_destroy_retired_list(dma_heap_slot *retire_head);
void os_dma_priv_free_retired_nodes(dma_heap_slot *retire_head);

#endif /* __DRIVERS_TYPED_PLATFORM_DMA_INTERNAL_H */
