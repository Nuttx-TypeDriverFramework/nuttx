#ifndef __DRIVERS_TYPED_PLATFORM_DTB_DECODE_H
#define __DRIVERS_TYPED_PLATFORM_DTB_DECODE_H

#include <nuttx/typed/platform.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct os_dtb_decoded_meta
{
  const char *board_name;
  const char *part;
  const char *architecture;
  uint8_t clock_hash[OS_DTB_CLOCK_HASH_BYTES];
  bool has_clock_hash;
  const os_device_desc *chosen_console;
  const os_memory_window *memory_windows;
  uint32_t memory_window_count;
} os_dtb_decoded_meta;

typedef struct os_dtb_arena_chunk
{
  struct os_dtb_arena_chunk *next;
  uint32_t cap;
  uint32_t used;
  _Alignas(max_align_t) uint8_t data[];
} os_dtb_arena_chunk;

typedef struct os_dtb_storage_alloc
{
  uint8_t *ptr;
  bool is_dma_alloc;
} os_dtb_storage_alloc;

typedef struct os_dtb_base_alias_bind
{
  uint32_t base_index;
  const os_device_desc *target;
} os_dtb_base_alias_bind;

typedef struct os_dtb_bundle
{
  os_device_desc *devices;
  uint32_t device_count;
  os_resource *resources;
  uint32_t resource_count;
  os_dtb_storage_alloc *storage_bufs;
  uint32_t storage_buf_count;
  uint32_t storage_buf_cap;
  uint32_t dma_resource_count;
  os_dtb_arena_chunk *arena_head;

  /* Base-layer metadata (populated by os_dtb_decode_boot) */
  os_dtb_decoded_meta meta;

  /* Overlay-layer alias records (populated by os_dtb_decode_overlay) */
  os_alias_entry *aliases;
  uint32_t alias_count;
  os_dtb_base_alias_bind *base_alias_binds;
  uint32_t base_alias_bind_count;
} os_dtb_bundle;

typedef struct os_dtb_mem_sync_hook os_dtb_mem_sync_hook;

struct os_dtb_mem_sync_hook
{
  os_result (*on_memory_windows)(os_dtb_mem_sync_hook *hook,
                                 const os_memory_window *windows,
                                 uint32_t count);
};

os_result os_dtb_decode_boot(const uint8_t *blob,
                             uint32_t blob_bytes,
                             const os_platform_boot_desc *boot_desc,
                             os_dtb_mem_sync_hook *mem_sync_hook,
                             os_dtb_bundle **out_bundle,
                             char *err_buf,
                             size_t err_cap);

os_result os_dtb_decode_overlay(const uint8_t *blob,
                                uint32_t blob_bytes,
                                const os_platform_boot_desc *base_boot_desc,
                                const os_dtb_bundle *base_bundle,
                                os_dtb_bundle **out_bundle,
                                char *err_buf,
                                size_t err_cap);

void os_dtb_bundle_free(os_dtb_bundle *bundle);

#endif /* __DRIVERS_TYPED_PLATFORM_DTB_DECODE_H */
