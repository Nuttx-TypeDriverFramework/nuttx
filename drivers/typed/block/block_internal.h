#ifndef __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H
#define __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#endif

#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

os_result os_block_vfs_open_session(os_block_port *port);
os_result os_block_vfs_close_session(os_block_port *port);

os_result os_block_vfs_read_sectors(os_block_port *port,
                                    uint64_t start_lba,
                                    uint8_t *buf,
                                    uint32_t sector_count);

os_result os_block_vfs_write_sectors(os_block_port *port,
                                     uint64_t start_lba,
                                     const uint8_t *buf,
                                     uint32_t sector_count);

os_result os_block_vfs_sync_session(os_block_port *port);

os_result os_block_vfs_probe_geometry(os_block_port *port,
                                      os_block_info *out_info,
                                      bool *out_available,
                                      bool *out_mediachanged,
                                      bool *out_writeenabled);

os_result os_block_vfs_check_ready(const os_block_port *port);

int os_block_vfs_register(os_block_port *port);
void os_block_vfs_unregister(os_block_port *port);

#endif /* __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H */
