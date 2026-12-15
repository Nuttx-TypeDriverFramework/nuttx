#ifndef __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H
#define __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#endif

#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS
#  define CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS 2000u
#endif

#ifndef CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS
#  define CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS 5000u
#endif

/* Strict acyclic lock order:
 *   (automount ctrl_lock -> mount_lock)
 *     -> priv->lifecycle_lock
 *       -> g_block_registry.lock
 *         -> priv->sync.session.lock
 *   g_block_reset_hooks_lock is a leaf lock (never nests any other lock).
 */
typedef enum block_owner_mode
{
  BLOCK_OWNER_NONE          = 0u,
  BLOCK_OWNER_TYPED         = 1u,
  BLOCK_OWNER_VFS           = 2u,
  BLOCK_OWNER_VFS_TRANSIENT = 3u
} block_owner_mode;

typedef enum block_io_kind
{
  BLOCK_IO_READ  = 0u,
  BLOCK_IO_WRITE = 1u,
  BLOCK_IO_SYNC  = 2u,
  BLOCK_IO_TRIM  = 3u
} block_io_kind;

typedef struct block_io_req
{
  block_io_kind  kind;
  bool           is_vfs;
  uint32_t       start_abort_seq;
  uint64_t       start_lba;
  uint64_t       sector_count;
  uint8_t       *rx_buf;
  const uint8_t *tx_buf;
  os_deadline    deadline;
} block_io_req;

typedef struct block_vfs_record
{
  os_block_port *port;
  uint32_t       reg_epoch;
} block_vfs_record;

typedef struct block_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_pi_lock       lifecycle_lock;
  os_typed_drain_ref     lifecycle_ref;
  os_typed_drain_ref     abort_ref;
  os_typed_fifo_gate     io_gate;
  os_typed_listener_slot listener_slot;
  os_typed_watcher_list  media_watchers;
  block_vfs_record      *vfs_rec;
  uint32_t               vfs_handle_u32;
  uint32_t               reg_epoch;
  uint8_t                owner_mode;
  bool                   vfs_registered;
} block_sync_priv;

_Static_assert(sizeof(os_block) == 4u,
               "os_block handle must be 4 bytes");
_Static_assert(offsetof(block_sync_priv, sync) == 0u,
               "block_sync_priv.sync must be at offset 0");
_Static_assert(sizeof(block_sync_priv) <=
                 sizeof(((struct os_block_port *)0)->sync_storage),
               "os_block_port.sync_storage too small for block_sync_priv");
_Static_assert(_Alignof(block_sync_priv) <= _Alignof(uint64_t),
               "os_block_port.sync_storage alignment mismatch");

extern os_typed_registry g_block_registry;

static inline os_result block_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

static inline os_result block_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_STORAGE);
}

static inline block_sync_priv *block_port_priv(os_block_port *port)
{
  return (block_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline const block_sync_priv *block_port_priv_const(
  const os_block_port *port)
{
  return (const block_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_block_port *block_port_from_sync(os_typed_dev_sync *sync)
{
  block_sync_priv *priv = OS_CONTAINER_OF(sync, block_sync_priv, sync);
  return (os_block_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_block_port, sync_storage));
}

static inline const os_block_port *block_port_from_sync_const(
  const os_typed_dev_sync *sync)
{
  const block_sync_priv *priv =
    OS_CONTAINER_OF(sync, block_sync_priv, sync);
  return (const os_block_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_block_port, sync_storage));
}

static inline bool os_block_port_is_ready_acq(const os_block_port *port)
{
  return port != NULL &&
         os_typed_dev_is_ready_acq(&block_port_priv_const(port)->sync.slot_state);
}

static inline bool os_block_port_is_vfs_registered(const os_block_port *port)
{
  return port != NULL &&
         __atomic_load_n(&block_port_priv_const(port)->vfs_registered,
                         __ATOMIC_ACQUIRE);
}

static inline void os_block_port_set_vfs_registered(os_block_port *port,
                                                    bool value)
{
  if (port != NULL)
    {
      __atomic_store_n(&block_port_priv(port)->vfs_registered, value,
                       __ATOMIC_RELEASE);
    }
}

static inline bool block_is_port_ready_locked(const os_block_port *port)
{
  const block_sync_priv *priv;

  if (!os_block_port_is_ready_acq(port))
    {
      return false;
    }

  priv = block_port_priv_const(port);
  return !os_typed_session_is_resetting_locked(&priv->sync.session) &&
         priv->sync.session.slot != 0u &&
         port->hw != NULL &&
         port->hw->ops != NULL &&
         port->dev != NULL &&
         os_device_state_load_acq(port->dev) == OS_DEVICE_STATE_READY;
}

static inline bool block_is_port_ready_epoch_locked(const os_block_port *port,
                                                    uint32_t expected_epoch)
{
  if (!block_is_port_ready_locked(port))
    {
      return false;
    }

  return expected_epoch == 0u ||
         block_port_priv_const(port)->reg_epoch == expected_epoch;
}

static inline os_result block_check_owner_active_locked(
  const os_block_port *port,
  bool is_vfs)
{
  const block_sync_priv *priv = block_port_priv_const(port);
  uint8_t want = is_vfs ? (uint8_t)BLOCK_OWNER_VFS : (uint8_t)BLOCK_OWNER_TYPED;

  if (priv->owner_mode != want ||
      !os_typed_session_accepts_user_io_locked(&priv->sync.session) ||
      (is_vfs && port->vfs_open_refs == 0u))
    {
      return block_res(is_vfs ? OS_UNAVAILABLE : OS_NOT_FOUND);
    }

  return OS_RESULT_OK;
}

static inline void block_close_backend_if_needed(os_block_port *port)
{
  if (port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->close != NULL)
    {
      port->hw->ops->close(port->hw);
    }
}

static inline void block_bind_session_info_locked(os_block_port *port,
                                                  const os_block_info *info,
                                                  uint32_t media_gen)
{
  port->bound_media_gen = media_gen;
  port->session_sector_count = info->sector_count;
  port->session_sector_bytes = info->sector_bytes;
  port->session_supports_trim =
    ((info->flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) != 0u) &&
    port->hw != NULL && port->hw->ops != NULL && port->hw->ops->trim != NULL;
  port->session_read_only = (info->flags & OS_BLOCK_FLAG_READ_ONLY) != 0u;
}

static inline void block_clear_session_info_locked(os_block_port *port)
{
  port->bound_media_gen = 0u;
  port->session_sector_count = 0u;
  port->session_sector_bytes = 0u;
  port->read_sectors = 0u;
  port->write_sectors = 0u;
  port->trim_sectors = 0u;
  port->error_count = 0u;
  port->session_supports_trim = false;
  port->session_read_only = false;
  port->media_stale = false;
  port->io_in_backend = false;
}

static inline void block_release_session_op(os_block_port *port)
{
  os_typed_session_release_op(&block_port_priv(port)->sync.session);
}

/* Shared core helpers (block_core.c) */
bool block_path_segments_valid(const char *p);
bool block_is_valid_vfs_path(const char *path);
bool block_is_port_ready(const os_block_port *port, uint32_t expected_epoch);
os_result block_lifecycle_pin(os_block_port *port,
                              bool require_ready,
                              uint32_t expected_epoch);
void block_lifecycle_unpin(os_block_port *port);
os_result block_lifecycle_enter(os_block_port *port,
                                uint32_t expected_epoch,
                                os_deadline deadline,
                                bool force);
void block_lifecycle_leave(os_block_port *port);
os_result block_acquire_raw_op(os_block h,
                               bool allow_isr,
                               bool cancel_on_close,
                               os_block_port **out_port,
                               uint32_t *out_abort_seq);
os_result block_acquire_vfs_op(os_block_port *port,
                               uint32_t expected_epoch,
                               uint32_t *out_abort_seq);
void block_abort_io_and_backend(os_block_port *port,
                                bool allow_concurrent_abort);
os_result block_open_initial_session(os_block_port *port,
                                     bool is_vfs,
                                     uint32_t *out_handle_u32);
os_result block_resolve_device_to_port(const os_device_desc *dev,
                                       bool require_ready,
                                       os_block_port **out_port);

/* Shared I/O helpers (block_io.c) */
os_result block_acquire_io(os_block_port *port,
                           uint32_t start_abort_seq,
                           os_deadline deadline);
bool block_enter_backend_io(os_block_port *port, uint32_t start_abort_seq);
os_result block_finish_backend_io_and_release(os_block_port *port,
                                              uint32_t start_abort_seq,
                                              os_result res,
                                              bool fail_ok_if_aborted);
os_result block_query_live_info(os_block_port *port,
                                bool allow_bus_xfer,
                                os_deadline deadline,
                                os_block_info *out_info,
                                bool *out_present,
                                bool *out_read_only,
                                uint32_t *out_media_gen);
os_result block_open_backend_checked(os_block_port *port,
                                     os_deadline deadline,
                                     os_block_info *out_info,
                                     uint32_t *out_media_gen);
os_result block_check_session_media_and_info(os_block_port *port,
                                             bool is_vfs,
                                             bool allow_bus_xfer,
                                             os_deadline deadline,
                                             os_block_info *out_info,
                                             bool *out_read_only);
os_result block_run_live_probe_io(os_block_port *port,
                                  uint32_t start_abort_seq,
                                  os_deadline gate_deadline,
                                  uint32_t probe_timeout_ms,
                                  bool fail_ok_if_aborted,
                                  os_block_info *out_info,
                                  bool *out_present,
                                  bool *out_read_only,
                                  uint32_t *out_media_gen);
os_result block_run_io(os_block_port *port, const block_io_req *req);

/* Internal VFS session & I/O channel (block_bridge.c) */
os_result os_block_vfs_open_session(os_block_port *port,
                                    uint32_t expected_epoch);
os_result os_block_vfs_close_session(os_block_port *port,
                                     uint32_t expected_epoch);
os_result os_block_vfs_read_sectors(os_block_port *port,
                                    uint64_t start_lba,
                                    uint8_t *buf,
                                    uint32_t sector_count,
                                    uint32_t expected_epoch);
os_result os_block_vfs_write_sectors(os_block_port *port,
                                     uint64_t start_lba,
                                     const uint8_t *buf,
                                     uint32_t sector_count,
                                     uint32_t expected_epoch);
os_result os_block_vfs_sync_session(os_block_port *port,
                                    uint32_t expected_epoch);
os_result os_block_vfs_probe_geometry(os_block_port *port,
                                      os_block_info *out_info,
                                      bool *out_available,
                                      bool *out_mediachanged,
                                      bool *out_writeenabled,
                                      uint32_t expected_epoch);
os_result os_block_vfs_check_ready(const os_block_port *port,
                                   uint32_t expected_epoch);

/* VFS record registration (block_vfs.c) */
uint32_t block_next_vfs_epoch(void);
int os_block_vfs_register(os_block_port *port,
                          const char *vfs_path,
                          bool *out_vfs_registered,
                          block_vfs_record **out_vfs_rec,
                          uint32_t *out_reg_epoch);
void block_vfs_unregister_record(const char *vfs_path,
                                 bool *vfs_registered,
                                 block_vfs_record **vfs_rec);
void os_block_vfs_unregister(os_block_port *port);

/* Automount & media watch bridge (block_bridge.c / block_automount.c) */
typedef bool (*os_block_port_visit_fn)(os_block_port *port,
                                       uint32_t index,
                                       os_typed_cb_ctx *ctx);

os_result os_block_query_port_presence(os_block_port *port, bool *out_present);
os_result os_block_query_automount_eligible(os_block_port *port,
                                            char *dev_path_buf,
                                            size_t dev_path_buf_size,
                                            size_t *out_dev_path_len);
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
uint32_t os_block_foreach_automount_port(os_block_port_visit_fn visitor,
                                         os_typed_cb_ctx *ctx);
void os_block_automount_reset(void);

#endif /* __DRIVERS_TYPED_BLOCK_BLOCK_INTERNAL_H */
