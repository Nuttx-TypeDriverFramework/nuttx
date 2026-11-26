#ifndef __INCLUDE_NUTTX_TYPED_DMA_H
#define __INCLUDE_NUTTX_TYPED_DMA_H

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DMA transfer directions */

#define OS_DMA_DIR_RX   1u
#define OS_DMA_DIR_TX   2u

/* Memory window access flags */

#define OS_MEMORY_ACCESS_READ   1u
#define OS_MEMORY_ACCESS_WRITE  2u
#define OS_MEMORY_ACCESS_RW     3u

/* CPU D-Cache policies for memory windows */

#define OS_CACHE_POLICY_NONE            0u
#define OS_CACHE_POLICY_WRITE_THROUGH   1u
#define OS_CACHE_POLICY_WRITE_BACK      2u

typedef struct os_cache_ops
{
  void (*clean)(uintptr_t addr, size_t len);
  void (*invalidate)(uintptr_t addr, size_t len);
} os_cache_ops;

typedef struct os_memory_window
{
  uintptr_t cpu_base;
  uintptr_t dma_base;
  size_t size;
  uint32_t master_mask;
  uint8_t access;
  uint8_t cache_policy;
  uint16_t cache_line_bytes;
} os_memory_window;

typedef struct os_dma_bounce_pool
{
  uint8_t *buffer;
  uint32_t block_bytes;
  uint32_t block_count;
  uint32_t master_mask;
} os_dma_bounce_pool;

typedef struct os_memory_topology
{
  const os_memory_window *windows;
  uint32_t window_count;
  const os_cache_ops *cache_ops;
  const os_dma_bounce_pool *bounce_pool;
} os_memory_topology;

typedef struct os_dma_link_desc
{
  os_device_id provider_device_id;
  uint8_t master_id;
  uint8_t allow_bounce;
  uint16_t address_align;
  uint16_t length_granule;
  uint32_t max_transfer_bytes;
  uint32_t channel_id;
  const void *hw_config;
} os_dma_link_desc;

typedef struct os_dma_mapping os_dma_mapping;

typedef struct os_dma_mapping_info
{
  uintptr_t bus_addr;
  void *cpu_addr;
  uint32_t length;
  uint8_t master_id;
  uint8_t bounced;
  uint8_t coherent;
  uint8_t submitted;
} os_dma_mapping_info;

/* Optional pure-const board DMA bounce pool pointer (weakly NULL when unused) */

extern const os_dma_bounce_pool *const g_os_board_dma_bounce_pool;

/* DMA Channel / Stream Provider */

typedef struct os_dma_provider_ops
{
  os_result (*reserve)(void *context, const os_dma_link_desc *link,
                       void **out_token);
  os_result (*observe_idle)(void *context, void *token, bool *out_idle);
  os_result (*release)(void *context, void *token);
} os_dma_provider_ops;

os_result os_dma_provider_register(os_device_id provider_device_id,
                                   const os_dma_provider_ops *ops,
                                   void *context);
os_result os_dma_channel_reserve(const os_dma_link_desc *link,
                                 void **out_token);
os_result os_dma_channel_observe_idle(os_device_id provider_device_id,
                                      void *token, bool *out_idle);
os_result os_dma_channel_release(os_device_id provider_device_id, void *token);

/* SoC memory topology, board bounce pool & DMA safe buffer preparation */

os_result os_dma_set_memory_topology(const os_memory_topology *topo);
os_result os_dma_register_bounce_pool(const os_dma_bounce_pool *pool);

os_result os_dma_prepare(const os_dma_link_desc *link, uint8_t direction,
                         void *buffer, uint32_t length,
                         os_dma_mapping **out);
os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                  os_dma_mapping_info *out);
os_result os_dma_mapping_mark_submitted(os_dma_mapping *mapping);
os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced);
os_result os_dma_mapping_release(os_dma_mapping *mapping);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DMA_H */
