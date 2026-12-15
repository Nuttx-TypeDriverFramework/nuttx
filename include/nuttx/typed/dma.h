#ifndef __INCLUDE_NUTTX_TYPED_DMA_H
#define __INCLUDE_NUTTX_TYPED_DMA_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum os_dma_dir
{
  OS_DMA_DIR_RX = 1u,
  OS_DMA_DIR_TX = 2u
} os_dma_dir;

/* master_id == 0 means CPU-RW reachable (skip DMA master_mask filter, still obey policy) */
#define OS_DMA_MASTER_CPU UINT8_C(0)

typedef enum os_dma_heap_tier
{
  OS_DMA_HEAP_ONCHIP_FAST      = 0u, /* Primary fast on-chip heap (e.g. axi_heap / KRN_HEAP) */
  OS_DMA_HEAP_EXTERNAL_BULK    = 1u, /* Large external bulk RAM heap (e.g. Path B sdram_heap) */
  OS_DMA_HEAP_ONCHIP_DEDICATED = 2u  /* Dedicated small on-chip heap (e.g. peripheral-local SRAM) */
} os_dma_heap_tier;

typedef enum os_dma_alloc_policy
{
  OS_DMA_ALLOC_FAST  = 0u, /* Tier order: ONCHIP_FAST(0) -> EXTERNAL_BULK(1) -> ONCHIP_DEDICATED(2) */
  OS_DMA_ALLOC_LARGE = 1u  /* Tier order: EXTERNAL_BULK(1) -> ONCHIP_FAST(0) -> ONCHIP_DEDICATED(2) */
} os_dma_alloc_policy;

typedef enum os_dma_sync_op
{
  OS_DMA_SYNC_CLEAN            = 1u,
  OS_DMA_SYNC_INVALIDATE       = 2u,
  OS_DMA_SYNC_CLEAN_INVALIDATE = 3u
} os_dma_sync_op;

typedef enum os_memory_access
{
  OS_MEMORY_ACCESS_NONE    = 0u,
  OS_MEMORY_ACCESS_READ    = 1u << 0,
  OS_MEMORY_ACCESS_WRITE   = 1u << 1,
  OS_MEMORY_ACCESS_RW      = 3u,
  OS_MEMORY_ACCESS_EXECUTE = 1u << 2
} os_memory_access;

typedef enum os_cache_policy
{
  OS_CACHE_POLICY_NONE          = 0u,
  OS_CACHE_POLICY_WRITE_THROUGH = 1u,
  OS_CACHE_POLICY_WRITE_BACK    = 2u
} os_cache_policy;

#define OS_CACHE_ALIGNED(n) _Alignas(n)

typedef struct os_memory_window
{
  const char *name;
  uintptr_t cpu_base;
  uintptr_t dma_base;
  size_t size;
  uint64_t master_mask;
  uint8_t access;
  uint8_t cache_policy;
  uint16_t cache_line_bytes;
} os_memory_window;

/* SMP Cache Maintenance Contract:
 * - Each callback MUST be Inner-Shareable / cluster-wide across all CPUs (or
 *   issue an IPI cache shootdown on non-broadcast SMP architectures).
 * - Each callback MUST enforce full barrier completion (e.g. DSB SY) before
 *   returning so DMA masters and peer CPUs observe the maintenance result.
 * - The registered os_cache_ops table MUST have static/immortal lifetime.
 */
typedef struct os_cache_ops
{
  void (*clean)(uintptr_t addr, size_t len);
  void (*invalidate)(uintptr_t addr, size_t len);
  void (*clean_invalidate)(uintptr_t addr, size_t len);
} os_cache_ops;

typedef enum os_transport_mode
{
  OS_TRANSPORT_POLL = 0u,
  OS_TRANSPORT_IRQ  = 1u,
  OS_TRANSPORT_DMA  = 2u
} os_transport_mode;

typedef struct os_family_dma_caps
{
  uint8_t tx_mode;
  uint8_t tx_master_id;
  uint16_t tx_align_bytes;
  uint32_t tx_max_step_bytes;
  uint8_t rx_mode;
  uint8_t rx_master_id;
  uint16_t rx_align_bytes;
  uint32_t rx_max_step_bytes;
  bool allow_bounce;
} os_family_dma_caps;

typedef struct os_dma_heap_desc
{
  const char *name;
  uintptr_t   cpu_base;
  uintptr_t   dma_base;
  size_t      size;
  uint64_t    master_mask;
  /* Lower value = higher priority:
   *   0 = primary fast on-chip heap (e.g. axi_heap / KRN_HEAP)
   *   1 = large external RAM heap (e.g. sdram_heap)
   *   2 = dedicated small on-chip heap (e.g. peripheral-local SRAM)
   * Selection order: preference ASC -> popcount(master_mask) ASC -> size DESC.
   */
  uint8_t     preference;
  bool        use_krn_heap;
} os_dma_heap_desc;

#define OS_ONCHIP_HEAP_TABLE_MAGIC   UINT32_C(0x48454150) /* "HEAP" */
#define OS_ONCHIP_HEAP_TABLE_VERSION UINT32_C(3)

typedef struct os_onchip_heap_entry
{
  uint64_t cpu_base;    /*  0.. 7 (8 B) */
  uint64_t dma_base;    /*  8..15 (8 B) */
  uint64_t size;        /* 16..23 (8 B) */
  uint64_t master_mask; /* 24..31 (8 B) */
  uint8_t  preference;  /* 32     (1 B) */
  uint8_t  reserved[7]; /* 33..39 (7 B) */
} os_onchip_heap_entry;

_Static_assert(sizeof(os_onchip_heap_entry) == 40u,
               "os_onchip_heap_entry ABI size mismatch");

typedef struct os_onchip_heap_table_header
{
  uint32_t magic;       /* 0..3   */
  uint32_t version;     /* 4..7   */
  uint32_t crc32;       /* 8..11  CRC-32 over bytes [12 .. 24 + capacity*40 - 1] */
  uint32_t capacity;    /* 12..15 CSConfig-sized max entries for this chip */
  uint32_t count;       /* 16..19 */
  uint32_t reserved;    /* 20..23 keeps entries[] 8-byte aligned */
} os_onchip_heap_table_header;

_Static_assert(sizeof(os_onchip_heap_table_header) == 24u,
               "os_onchip_heap_table_header ABI size mismatch");

static inline const os_onchip_heap_entry *
os_onchip_heap_table_entries(const os_onchip_heap_table_header *hdr)
{
  return (const os_onchip_heap_entry *)(uintptr_t)((const uint8_t *)hdr +
                                                   sizeof(*hdr));
}

#if defined(__GNUC__) && !defined(__clang__)
#  define OS_ONCHIP_HEAPS_ATTR __attribute__((used, externally_visible))
#elif defined(__clang__)
#  define OS_ONCHIP_HEAPS_ATTR __attribute__((used))
#else
#  define OS_ONCHIP_HEAPS_ATTR /* empty */
#endif

typedef struct os_memory_topology
{
  const os_memory_window *windows;
  uint32_t                window_count;
  const os_cache_ops     *cache_ops;
  const os_dma_heap_desc *heaps;
  uint32_t                heap_count;
} os_memory_topology;

/* Single-owner / caller-serialized DMA mapping handle: callers MUST serialize
 * os_dma_mapping_complete() and os_dma_mapping_release() across CPUs (never
 * invoke concurrently on the same os_dma_mapping instance).
 */
typedef struct os_dma_mapping
{
  uint8_t   *caller_buf;
  uint8_t   *dma_buf;
  uintptr_t  bus_addr;
  uint32_t   length;
  uint32_t   dma_span;
  uint32_t   state_magic;
  uint16_t   cache_line_bytes;
  uint8_t    cache_policy;
  uint8_t    direction;
  uint8_t    master_id;
  uint8_t    flags;
} os_dma_mapping;

#define OS_DMA_MAPPING_ACTIVE_MAGIC UINT32_C(0x444D414D) /* "DMAM" */
#define OS_DMA_MAPPING_NONE         ((os_dma_mapping){ 0 })

static inline bool os_dma_mapping_is_active(const os_dma_mapping *mapping)
{
  return mapping != NULL && mapping->state_magic == OS_DMA_MAPPING_ACTIVE_MAGIC;
}

typedef struct os_dma_mapping_info
{
  uintptr_t bus_addr;
  uint8_t *cpu_addr;
  uint32_t length;
  uint8_t master_id;
  bool bounced;
  bool coherent;
} os_dma_mapping_info;

/* Streaming / segmented caller-buffer cursor (head-body-tail & multi-chunk bounce) */

typedef struct os_dma_stream
{
  union
  {
    const uint8_t *tx;
    uint8_t *rx;
  } buf;
  uint32_t total_len;
  uint32_t offset;
  uint32_t mid_start;
  uint32_t mid_end;
  uint32_t max_step_bytes;
  uint16_t align_bytes;
  uint8_t master_id;
  uint8_t dir;
  bool allow_bounce;
  os_dma_mapping active_mapping;
} os_dma_stream;

typedef struct os_dma_heap_info
{
  const char *window_name;
  size_t      name_len;
  uintptr_t   cpu_base;
  size_t      total_bytes;
  size_t      used_bytes;
  size_t      free_bytes;
  size_t      largest_free_bytes;
  uint64_t    master_mask;
  uint32_t    alloc_count;
  uint8_t     preference;
} os_dma_heap_info;

void os_dma_reset(void);
os_result os_dma_set_memory_topology(const os_memory_topology *topo);
/* Returns immutable boot-installed windows & cache_ops view only
 * (heaps == NULL, heap_count == 0u); query dynamic heaps via
 * os_dma_heap_count() + os_dma_get_heap_info().
 * Lifetime: returns a pinned, permanently immutable view pointer safe across
 * both thread and ISR contexts; subsequent policy or topology updates retire
 * previously exposed views via copy-on-write without mutating their contents.
 */
const os_memory_topology *os_dma_get_memory_topology(void);
uint32_t os_dma_cache_line_bytes(void);
uint32_t os_dma_max_bounce_block(uint8_t master_id);

/* Validate a post-link ELF-patched on-chip free RAM heap table
 * (magic, version 3, capacity, IEEE 802.3 CRC-32 over bytes
 * [12 .. 24 + capacity*40 - 1], and entry bounds).
 */
os_result os_dma_validate_onchip_heap_table(
    const os_onchip_heap_table_header *hdr);

/* Validate a post-link ELF-patched v3 on-chip free RAM heap table and
 * register each slice as an independent DMA heap whose name is derived
 * directly from its enclosing /memory-windows Resource Tree window
 * ("<window>" for fragment 0, "<window>_<idx>" for split fragments).
 */
os_result os_dma_apply_onchip_heaps(
    const os_onchip_heap_table_header *hdr);

/* Dynamically mount/unmount an independent domain heap at runtime
 * (e.g. a sub-range sdram_heap after external SDRAM controller initialization).
 */
os_result os_dma_register_heap(const os_dma_heap_desc *desc);
os_result os_dma_unregister_heap(const char *heap_name);

/* Allocate cache-line-isolated memory from the highest-priority reachable
 * domain heap for master_id under the requested tier routing policy.
 * Pass master_id == OS_DMA_MASTER_CPU (0) for CPU-only/non-DMA-scanout buffers.
 */
os_result os_dma_alloc(uint8_t master_id,
                       os_dma_alloc_policy policy,
                       size_t bytes,
                       size_t align,
                       uint8_t **out_cpu_addr,
                       uintptr_t *out_dma_addr);

/* Lock-safe validation of [cpu_addr, cpu_addr + len) against /memory-windows
 * permissions and master_id reachability, resolving bus/DMA address.
 */
os_result os_dma_resolve_range(uint8_t master_id,
                               uintptr_t cpu_addr,
                               size_t len,
                               uint8_t req_access,
                               uintptr_t *out_dma_addr);

/* Lock-safe validation that [addr, addr + len) does not overlap any
 * /memory-windows entry lacking req_access (e.g. OS_MEMORY_ACCESS_READ for TX
 * or OS_MEMORY_ACCESS_WRITE for RX).
 */
os_result os_dma_check_cpu_access(uintptr_t addr,
                                  size_t len,
                                  uint8_t req_access);

/* Window-validated, barrier-included cache synchronization primitive.
 * Raw OS_DMA_SYNC_INVALIDATE requires cache-line alignment on both cpu_addr
 * and len (returns OS_ALIGNMENT_ERROR if unaligned); CLEAN and CLEAN_INVALIDATE
 * round outward safely to cache-line boundaries. No-op on NON_CACHEABLE /
 * WRITE_THROUGH clean / RO clean windows.
 */
os_result os_dma_sync_range(uintptr_t cpu_addr,
                            size_t len,
                            os_dma_sync_op op);

/* Allocate cache-line-isolated memory from a specific named heap
 * (e.g. "sdram_heap" / "main_heap" / "local_sram"); release via os_dma_free().
 */
os_result os_dma_alloc_from_heap(const char *heap_name,
                                 size_t bytes,
                                 size_t align,
                                 uint8_t **out_cpu_addr,
                                 uintptr_t *out_dma_addr);

/* Return memory allocated by os_dma_alloc / os_dma_alloc_from_heap to its
 * owning domain heap.
 */
os_result os_dma_free(uint8_t *cpu_addr);

/* Atomically update a single memory window's live access & cache policy
 * without returning OS_BUSY for active mappings or mutating previously
 * exposed topology views (clones via copy-on-write when exposed, which
 * requires thread context).
 */
os_result os_dma_update_window_policy(uintptr_t cpu_base,
                                      size_t size,
                                      uint8_t access,
                                      os_cache_policy cache_policy,
                                      uint16_t cache_line_bytes);

/* Query live usage statistics for registered independent DMA heaps.
 * Copies the heap name into caller-supplied name_buf (NUL-terminated if
 * name_buf != NULL && name_buf_size > 0u) and sets out->window_name to
 * name_buf (or NULL when omitted), recording the untruncated length in
 * out->name_len so callers never hold a dangling pointer into internal nodes.
 */
uint32_t os_dma_heap_count(void);
os_result os_dma_get_heap_info(uint32_t index,
                               os_dma_heap_info *out,
                               char *name_buf,
                               size_t name_buf_size);

/* Destroy/reset all registered independent DMA heaps (boot teardown / Host tests). */
void os_dma_reset_heaps(void);

os_result os_dma_prepare_tx(uint8_t master_id,
                            const uint8_t *buf,
                            uint32_t len,
                            uint16_t align_bytes,
                            bool allow_bounce,
                            os_dma_mapping *out_mapping);
os_result os_dma_prepare_rx(uint8_t master_id,
                            uint8_t *buf,
                            uint32_t len,
                            uint16_t align_bytes,
                            bool allow_bounce,
                            os_dma_mapping *out_mapping);
os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                  os_dma_mapping_info *out);
os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced);
os_result os_dma_mapping_release(os_dma_mapping *mapping);

os_result os_dma_stream_init_tx(os_dma_stream *stream,
                                uint8_t master_id,
                                const uint8_t *buf,
                                uint32_t len,
                                uint16_t align_bytes,
                                uint32_t max_step_bytes,
                                bool allow_bounce);
os_result os_dma_stream_init_rx(os_dma_stream *stream,
                                uint8_t master_id,
                                uint8_t *buf,
                                uint32_t len,
                                uint16_t align_bytes,
                                uint32_t max_step_bytes,
                                bool allow_bounce);
os_result os_dma_stream_next(os_dma_stream *stream,
                             os_dma_mapping_info *out_seg);
os_result os_dma_stream_complete_step(os_dma_stream *stream,
                                      uint32_t valid_bytes,
                                      bool hardware_quiesced);
void os_dma_stream_close(os_dma_stream *stream);

os_result os_dma_prepare_circular_rx(uint8_t master_id,
                                     uint8_t *ring_cpu,
                                     uint32_t ring_bytes,
                                     uint16_t align_bytes,
                                     uint32_t max_step_bytes,
                                     uintptr_t *out_bus_addr);
void os_dma_invalidate_circular_range(const uint8_t *ring_cpu,
                                      uint32_t ring_bytes,
                                      uint32_t offset,
                                      uint32_t count);
os_result os_dma_prepare_fixed_byte(uint8_t master_id,
                                    os_dma_dir dir,
                                    uint8_t *local_line,
                                    uint32_t local_bytes,
                                    uint8_t fill_byte,
                                    uint16_t align_bytes,
                                    uintptr_t *out_bus_addr,
                                    os_dma_mapping *out_fallback_mapping);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DMA_H */
