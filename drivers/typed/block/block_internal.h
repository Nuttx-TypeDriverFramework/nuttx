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

static inline bool os_block_port_is_vfs_registered(const os_block_port *port)
{
  return port != NULL &&
         __atomic_load_n(&port->vfs_registered, __ATOMIC_ACQUIRE);
}

static inline void os_block_port_set_vfs_registered(os_block_port *port,
                                                    bool value)
{
  if (port != NULL)
    {
      __atomic_store_n(&port->vfs_registered, value, __ATOMIC_RELEASE);
    }
}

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

os_result os_block_query_port_presence(os_block_port *port, bool *out_present);
os_result os_block_query_automount_eligible(os_block_port *port,
                                            const char **out_vfs_path);
os_result os_block_watch_media_port(os_block_port *port,
                                    os_block_listener *listener,
                                    uint32_t event_mask,
                                    os_block_media_state *out_initial_state);
os_result os_block_unwatch_media_port(os_block_port *port,
                                      os_block_listener *listener);
os_result os_block_resolve_port_by_alias(const os_block_alias *alias,
                                         bool require_ready,
                                         os_block_port **out_port);
os_result os_block_resolve_port_by_path(const char *path,
                                        bool require_ready,
                                        os_block_port **out_port);
uint32_t os_block_count_automount_ports(void);
os_block_port *os_block_get_automount_port_at(uint32_t index);
void os_block_automount_reset(void);
uint32_t os_block_automount_worker_spawn_count(void);

#ifndef __NuttX__
void os_block_host_inspect_port(const os_block_port *port,
                                uint32_t *out_active_ops,
                                bool *out_closing,
                                bool *out_waiting_abort);
#endif

#endif /* __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H */
