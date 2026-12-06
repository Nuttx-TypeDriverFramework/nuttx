#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_BLOCK_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_BLOCK_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/block_storage.h> may only be included by generated firmware code or the kernel BLOCK family runtime."
#endif

#include <nuttx/typed/backend/block.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_block_port
{
  const os_device_desc *dev;
  os_block_backend *hw;
  os_block_family_config_t config;
  os_block_listener *listener;
  uint64_t session_sector_count;
  uint64_t read_sectors;
  uint64_t write_sectors;
  uint64_t trim_sectors;
  uint32_t listener_mask;
  uint32_t bound_media_gen;
  uint32_t session_sector_bytes;
  uint32_t vfs_open_refs;
  uint32_t active_ops;
  uint32_t abort_seq;
  uint32_t error_count;
  uint32_t backend_abort_inflight;
  uint16_t generation;
  bool raw_open;
  bool raw_opening;
  bool closing;
  bool media_stale;
  bool session_read_only;
  bool session_supports_trim;
  bool io_in_backend;
  bool io_waiting_abort_done;
  bool vfs_registered;
  bool vfs_transient_busy;
  bool initialized;
  bool registered;
  _Alignas(uint64_t) uint64_t sync_storage[32];
};

_Static_assert(sizeof(((struct os_block_port *)0)->sync_storage) ==
                 32u * sizeof(uint64_t),
               "os_block_port.sync_storage must be 256 bytes");
_Static_assert((offsetof(struct os_block_port, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_block_port.sync_storage must be 8-byte aligned");

typedef struct os_block_dev
{
  struct os_block_port port;
} os_block_dev;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_BLOCK_STORAGE_H */
