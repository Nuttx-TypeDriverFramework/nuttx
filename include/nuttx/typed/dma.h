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

typedef enum os_memory_access
{
  OS_MEMORY_ACCESS_NONE    = 0u,
  OS_MEMORY_ACCESS_READ    = 1u,
  OS_MEMORY_ACCESS_WRITE   = 2u,
  OS_MEMORY_ACCESS_RW      = 3u,
  OS_MEMORY_ACCESS_EXECUTE = 4u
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
} os_family_dma_caps;

typedef struct os_dma_bounce_pool
{
  uint8_t *buffer;
  uint32_t block_bytes;
  uint32_t block_count;
  uint64_t master_mask;
} os_dma_bounce_pool;

typedef struct os_memory_topology
{
  const os_memory_window *windows;
  uint32_t window_count;
  const os_cache_ops *cache_ops;
  const os_dma_bounce_pool *bounce_pools;
  uint32_t bounce_pool_count;
} os_memory_topology;

typedef struct os_dma_mapping
{
  uint32_t v;
} os_dma_mapping;

#define OS_DMA_MAPPING_NONE ((os_dma_mapping){ 0u })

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
  const uint8_t *tx_buf;
  uint8_t *rx_buf;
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

void os_dma_reset(void);
os_result os_dma_set_memory_topology(const os_memory_topology *topo);
const os_memory_topology *os_dma_get_memory_topology(void);
uint32_t os_dma_max_bounce_block(uint8_t master_id);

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
os_result os_dma_mapping_get_info(os_dma_mapping mapping,
                                  os_dma_mapping_info *out);
os_result os_dma_mapping_complete(os_dma_mapping mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced);
os_result os_dma_mapping_release(os_dma_mapping mapping);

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
void os_dma_rearm_circular_rx(const uint8_t *ring_cpu, uint32_t ring_bytes);
void os_dma_invalidate_circular_range(const uint8_t *ring_cpu,
                                      uint32_t ring_bytes,
                                      uint32_t offset,
                                      uint32_t count);
os_result os_dma_prepare_fixed_byte(uint8_t master_id,
                                    uint8_t dir,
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
