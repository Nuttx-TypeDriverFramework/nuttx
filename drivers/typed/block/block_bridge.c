#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/platform.h>
#include <string.h>

/* =========================================================================
 * Internal VFS session & I/O channel primitives (called by block_vfs.c)
 * ========================================================================= */

os_result os_block_vfs_check_ready(const os_block_port *port,
                                   uint32_t expected_epoch)
{
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  return block_is_port_ready(port, expected_epoch)
           ? OS_RESULT_OK
           : block_res(OS_UNAVAILABLE);
}

os_result os_block_vfs_open_session(os_block_port *port,
                                    uint32_t expected_epoch)
{
  block_sync_priv *priv;
  uint32_t abort_seq = 0u;
  bool is_secondary = false;
  irqstate_t flags;
  os_result res;

  OS_TRY(os_block_vfs_check_ready(port, expected_epoch));
  OS_TRY(block_lifecycle_enter(port, expected_epoch, OS_DEADLINE_INFINITE,
                               false));
  priv = block_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!block_is_port_ready_epoch_locked(port, expected_epoch))
    {
      res = block_res(OS_UNAVAILABLE);
      goto out_unlock;
    }

  if (priv->owner_mode == (uint8_t)BLOCK_OWNER_VFS && port->vfs_open_refs > 0u)
    {
      if (port->vfs_open_refs == UINT32_MAX)
        {
          res = block_res(OS_NO_MEMORY);
          goto out_unlock;
        }
      if (port->media_stale)
        {
          res = block_res(OS_MEDIA_CHANGED);
          goto out_unlock;
        }
      if (!os_typed_session_try_enter_op_locked(&priv->sync.session))
        {
          res = block_res(OS_BUSY);
          goto out_unlock;
        }
      abort_seq = priv->sync.session.abort_seq;
      is_secondary = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!is_secondary)
    {
      res = block_open_initial_session(port, true, NULL);
      block_lifecycle_leave(port);
      return res;
    }

  res = block_acquire_io(port, abort_seq,
                         OS_DEADLINE_MS(CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS));
  if (res.code == OS_OK)
    {
      if (!block_enter_backend_io(port, abort_seq))
        {
          res = block_res(OS_CANCELLED);
        }
      else
        {
          res = block_check_session_media_and_info(
                  port, true, true,
                  OS_DEADLINE_MS(CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS),
                  NULL, NULL);
          res = block_finish_backend_io_and_release(port, abort_seq, res, true);
        }
    }
  block_release_session_op(port);
  if (res.code != OS_OK)
    {
      block_lifecycle_leave(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!block_is_port_ready_epoch_locked(port, expected_epoch) ||
      block_check_owner_active_locked(port, true).code != OS_OK)
    {
      res = block_res(OS_UNAVAILABLE);
    }
  else if (port->media_stale)
    {
      res = block_res(OS_MEDIA_CHANGED);
    }
  else if (port->vfs_open_refs == UINT32_MAX)
    {
      res = block_res(OS_NO_MEMORY);
    }
  else
    {
      port->vfs_open_refs++;
      res = OS_RESULT_OK;
    }

out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  block_lifecycle_leave(port);
  return res;
}

os_result os_block_vfs_close_session(os_block_port *port,
                                     uint32_t expected_epoch)
{
  block_sync_priv *priv;
  uint32_t abort_seq = 0u;
  bool should_sync = false;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!os_block_port_is_ready_acq(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  /* Force-enter lifecycle_lock: VFS close must remain uninterruptible. */
  OS_TRY(block_lifecycle_enter(port, expected_epoch, OS_DEADLINE_INFINITE,
                               true));
  priv = block_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!block_is_port_ready_epoch_locked(port, expected_epoch))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      block_lifecycle_leave(port);
      return block_res(OS_UNAVAILABLE);
    }
  if (priv->owner_mode != (uint8_t)BLOCK_OWNER_VFS || port->vfs_open_refs == 0u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      block_lifecycle_leave(port);
      return block_res(OS_INVALID_ARGUMENT);
    }
  if (port->vfs_open_refs > 1u)
    {
      port->vfs_open_refs--;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      block_lifecycle_leave(port);
      return OS_RESULT_OK;
    }

  /* Skip final sync strictly when zero sectors were written in this session. */
  if (!port->media_stale && port->write_sectors > 0u &&
      port->hw->ops->sync != NULL &&
      os_typed_session_try_enter_op_locked(&priv->sync.session))
    {
      should_sync = true;
      abort_seq = priv->sync.session.abort_seq;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (should_sync)
    {
      block_io_req sreq;
      memset(&sreq, 0, sizeof(sreq));
      sreq.kind = BLOCK_IO_SYNC;
      sreq.is_vfs = true;
      sreq.start_abort_seq = abort_seq;
      sreq.deadline = OS_DEADLINE_MS(CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS);
      (void)block_run_io(port, &sreq);
      block_release_session_op(port);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_session_begin_close_locked(&priv->sync.session,
                                            priv->vfs_handle_u32,
                                            OS_DOMAIN_STORAGE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (res.code != OS_OK)
    {
      block_lifecycle_leave(port);
      return block_res(OS_UNAVAILABLE);
    }

  block_abort_io_and_backend(port, true);

  while (os_typed_session_wait_quiesce_keep_close(
           &priv->sync.session, OS_DEADLINE_INFINITE,
           OS_DOMAIN_STORAGE).code != OS_OK)
    {
      os_typed_force_wait_backoff();
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_drain_wait_locked(&priv->abort_ref, &priv->sync.session.lock,
                             &flags);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock, &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  block_close_backend_if_needed(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->vfs_open_refs = 0u;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  priv->vfs_handle_u32 = 0u;
  block_clear_session_info_locked(port);
  os_typed_fifo_gate_init(&priv->io_gate);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_finish_close(&priv->sync.session);
  block_lifecycle_leave(port);
  return OS_RESULT_OK;
}

static os_result block_vfs_exec_io(os_block_port *port,
                                   uint32_t expected_epoch,
                                   block_io_req *req)
{
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if ((req->kind == BLOCK_IO_READ && req->rx_buf == NULL) ||
      (req->kind == BLOCK_IO_WRITE && req->tx_buf == NULL))
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(block_acquire_vfs_op(port, expected_epoch, &req->start_abort_seq));
  req->is_vfs = true;
  req->deadline = OS_DEADLINE_MS(CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS);
  res = block_run_io(port, req);
  block_release_session_op(port);
  return res;
}

os_result os_block_vfs_read_sectors(os_block_port *port,
                                    uint64_t start_lba,
                                    uint8_t *buf,
                                    uint32_t sector_count,
                                    uint32_t expected_epoch)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_READ;
  req.start_lba = start_lba;
  req.sector_count = (uint64_t)sector_count;
  req.rx_buf = buf;
  return block_vfs_exec_io(port, expected_epoch, &req);
}

os_result os_block_vfs_write_sectors(os_block_port *port,
                                     uint64_t start_lba,
                                     const uint8_t *buf,
                                     uint32_t sector_count,
                                     uint32_t expected_epoch)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_WRITE;
  req.start_lba = start_lba;
  req.sector_count = (uint64_t)sector_count;
  req.tx_buf = buf;
  return block_vfs_exec_io(port, expected_epoch, &req);
}

os_result os_block_vfs_sync_session(os_block_port *port,
                                    uint32_t expected_epoch)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_SYNC;
  return block_vfs_exec_io(port, expected_epoch, &req);
}

static os_result vfs_probe_geometry_transient(os_block_port *port,
                                              os_block_info *out_info,
                                              bool *out_available,
                                              bool *out_writeenabled)
{
  block_sync_priv *priv = block_port_priv(port);
  os_block_info info;
  uint32_t tmp_handle = 0u;
  uint32_t media_gen = 0u;
  uint32_t cur_gen = 0u;
  bool present = false;
  bool read_only = false;
  bool had_stale_ev = false;
  irqstate_t flags;
  os_result res;

  res = os_typed_reg_begin_open(&g_block_registry, &priv->sync,
                                OS_DOMAIN_STORAGE, &tmp_handle);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? block_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->owner_mode = (uint8_t)BLOCK_OWNER_VFS_TRANSIENT;
  port->media_stale = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = block_open_backend_checked(
          port, OS_DEADLINE_MS(CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS),
          &info, &media_gen);
  if (res.code == OS_OK)
    {
      res = block_query_live_info(
              port, false, OS_DEADLINE_MS(CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS),
              &info, &present, &read_only, &cur_gen);
      if (res.code == OS_OK && present && info.sector_bytes == 0u)
        {
          res = block_res(OS_IO_ERROR);
        }
      block_close_backend_if_needed(port);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  had_stale_ev = port->media_stale;
  port->media_stale = false;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_session_abort_open(&priv->sync.session);

  if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
    {
      out_info->sector_bytes = 512u;
      return OS_RESULT_OK;
    }
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if (!present || had_stale_ev || cur_gen != media_gen)
    {
      out_info->sector_bytes = 512u;
      return OS_RESULT_OK;
    }

  *out_info = info;
  *out_available = true;
  *out_writeenabled = !read_only;
  return OS_RESULT_OK;
}

os_result os_block_vfs_probe_geometry(os_block_port *port,
                                      os_block_info *out_info,
                                      bool *out_available,
                                      bool *out_mediachanged,
                                      bool *out_writeenabled,
                                      uint32_t expected_epoch)
{
  block_sync_priv *priv;
  os_block_info info;
  uint32_t abort_seq = 0u;
  uint32_t cur_gen = 0u;
  bool present = false;
  bool read_only = false;
  bool changed = false;
  bool has_vfs_session = false;
  irqstate_t flags;
  os_result res;

  if (out_info != NULL)
    {
      memset(out_info, 0, sizeof(*out_info));
    }
  if (out_available != NULL)
    {
      *out_available = false;
    }
  if (out_mediachanged != NULL)
    {
      *out_mediachanged = false;
    }
  if (out_writeenabled != NULL)
    {
      *out_writeenabled = false;
    }

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out_info == NULL || out_available == NULL ||
      out_mediachanged == NULL || out_writeenabled == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_vfs_check_ready(port, expected_epoch));
  OS_TRY(block_lifecycle_enter(port, expected_epoch, OS_DEADLINE_INFINITE,
                               false));
  priv = block_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!block_is_port_ready_epoch_locked(port, expected_epoch))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      block_lifecycle_leave(port);
      return block_res(OS_UNAVAILABLE);
    }
  if (priv->owner_mode == (uint8_t)BLOCK_OWNER_VFS && port->vfs_open_refs > 0u)
    {
      if (!os_typed_session_try_enter_op_locked(&priv->sync.session))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          block_lifecycle_leave(port);
          return block_res(OS_BUSY);
        }
      abort_seq = priv->sync.session.abort_seq;
      has_vfs_session = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!has_vfs_session)
    {
      res = vfs_probe_geometry_transient(port, out_info, out_available,
                                         out_writeenabled);
      block_lifecycle_leave(port);
      return res;
    }

  memset(&info, 0, sizeof(info));
  res = block_run_live_probe_io(
          port, abort_seq,
          OS_DEADLINE_MS(CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS),
          CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS,
          false, &info, &present, &read_only, &cur_gen);
  block_release_session_op(port);

  if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
    {
      present = false;
    }
  else if (res.code != OS_OK)
    {
      block_lifecycle_leave(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  changed = port->media_stale || !present || cur_gen != port->bound_media_gen;
  if (changed)
    {
      port->media_stale = true;
    }
  if (!present && info.sector_bytes == 0u)
    {
      info.sector_bytes = port->session_sector_bytes != 0u
                            ? port->session_sector_bytes
                            : 512u;
    }
  if (port->session_read_only)
    {
      read_only = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  block_lifecycle_leave(port);

  *out_info = info;
  *out_available = present;
  *out_mediachanged = changed;
  *out_writeenabled = present && !read_only;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Device-level media hot-plug watch & single-pass port iteration
 * ========================================================================= */

static os_result query_port_presence_pinned(os_block_port *port,
                                            bool *out_present)
{
  bool present = false;
  bool ro = false;
  uint32_t gen = 0u;
  os_result res;

  if (port->hw->ops->query_presence != NULL)
    {
      res = port->hw->ops->query_presence(port->hw, &present);
      if (res.code != OS_OK)
        {
          return block_norm_res(res);
        }
      *out_present = present;
      return OS_RESULT_OK;
    }

  res = port->hw->ops->probe_media(port->hw, false, OS_DEADLINE_IMMEDIATE,
                                   &present, &ro, &gen);
  if (res.code == OS_NO_MEDIA)
    {
      *out_present = false;
      return OS_RESULT_OK;
    }
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  *out_present = present;
  return OS_RESULT_OK;
}

os_result os_block_query_port_presence(os_block_port *port, bool *out_present)
{
  os_result res;

  if (out_present != NULL)
    {
      *out_present = false;
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out_present == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(block_lifecycle_pin(port, true, 0u));
  res = query_port_presence_pinned(port, out_present);
  block_lifecycle_unpin(port);
  return res;
}

os_result os_block_query_automount_eligible(os_block_port *port,
                                            char *dev_path_buf,
                                            size_t dev_path_buf_size,
                                            size_t *out_dev_path_len)
{
  os_block_info info;
  const char *vpath;
  size_t len;
  os_result res;

  if (dev_path_buf != NULL && dev_path_buf_size > 0u)
    {
      dev_path_buf[0] = '\0';
    }
  if (out_dev_path_len != NULL)
    {
      *out_dev_path_len = 0u;
    }
  if (dev_path_buf == NULL && dev_path_buf_size > 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(block_lifecycle_pin(port, true, 0u));
  vpath = port->config.vfs_path;
  if (!os_block_port_is_vfs_registered(port) ||
      vpath == NULL || vpath[0] == '\0')
    {
      block_lifecycle_unpin(port);
      return block_res(OS_UNSUPPORTED);
    }

  len = strlen(vpath);
  if (dev_path_buf != NULL && dev_path_buf_size > 0u)
    {
      size_t copy_len = len < (dev_path_buf_size - 1u)
                          ? len
                          : (dev_path_buf_size - 1u);
      if (copy_len > 0u)
        {
          memcpy(dev_path_buf, vpath, copy_len);
        }
      dev_path_buf[copy_len] = '\0';
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  block_lifecycle_unpin(port);
  if (res.code != OS_OK || (info.flags & OS_BLOCK_FLAG_REMOVABLE) == 0u)
    {
      if (dev_path_buf != NULL && dev_path_buf_size > 0u)
        {
          dev_path_buf[0] = '\0';
        }
      return res.code != OS_OK ? block_norm_res(res)
                               : block_res(OS_UNSUPPORTED);
    }

  if (out_dev_path_len != NULL)
    {
      *out_dev_path_len = len;
    }
  return OS_RESULT_OK;
}

static os_result fill_media_state_pinned(os_block_port *port,
                                         os_block_media_state *out)
{
  block_sync_priv *priv = block_port_priv(port);
  os_block_info info;
  bool present = false;
  irqstate_t flags;
  os_result res;

  memset(out, 0, sizeof(*out));
  out->vfs_path = (port->config.vfs_path != NULL) ? port->config.vfs_path : "";

  OS_TRY(query_port_presence_pinned(port, &present));

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->vfs_mounted = (port->vfs_open_refs > 0u);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  out->present = present;
  out->removable = (info.flags & OS_BLOCK_FLAG_REMOVABLE) != 0u;
  return OS_RESULT_OK;
}

os_result os_block_watch_media_port(os_block_port *port,
                                    os_block_listener *listener,
                                    uint32_t event_mask,
                                    os_block_media_state *out_initial_state)
{
  block_sync_priv *priv;
  os_typed_waiter *pin_wake = NULL;
  irqstate_t flags;
  os_result res;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!os_block_port_is_ready_acq(port))
    {
      return block_res(OS_UNAVAILABLE);
    }
  if (listener == NULL || listener->on_event == NULL ||
      (event_mask & ~(uint32_t)OS_BLOCK_EV_ALL) != 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  priv = block_port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!block_is_port_ready_locked(port))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!os_typed_drain_try_enter_locked(&priv->lifecycle_ref))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_BUSY);
    }
  res = os_typed_watcher_list_add_locked(&priv->media_watchers,
                                         &listener->node, event_mask,
                                         OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      pin_wake = os_typed_drain_leave_locked(&priv->lifecycle_ref);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_drain_post(pin_wake);
      return res;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (out_initial_state != NULL)
    {
      os_block_media_state snap;

      memset(&snap, 0, sizeof(snap));
      res = fill_media_state_pinned(port, &snap);
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (res.code != OS_OK ||
          os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          bool removed = os_typed_watcher_list_detach_and_drain_locked(
                           &priv->media_watchers, &listener->node,
                           &priv->sync.session.lock, &flags);
          if (!removed &&
              os_typed_session_is_resetting_locked(&priv->sync.session))
            {
              os_typed_watcher_list_drain_all_locked(
                &priv->media_watchers, &priv->sync.session.lock, &flags);
            }
          pin_wake = os_typed_drain_leave_locked(&priv->lifecycle_ref);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          os_typed_drain_post(pin_wake);
          return res.code != OS_OK ? res : block_res(OS_UNAVAILABLE);
        }
      pin_wake = os_typed_drain_leave_locked(&priv->lifecycle_ref);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_drain_post(pin_wake);
      *out_initial_state = snap;
      return OS_RESULT_OK;
    }

  block_lifecycle_unpin(port);
  return OS_RESULT_OK;
}

os_result os_block_unwatch_media_port(os_block_port *port,
                                      os_block_listener *listener)
{
  block_sync_priv *priv;
  os_typed_waiter *pin_wake;
  bool removed;
  bool was_registered;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!os_block_port_is_ready_acq(port))
    {
      return block_res(OS_UNAVAILABLE);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  priv = block_port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_block_port_is_ready_acq(port))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!os_typed_drain_try_enter_locked(&priv->lifecycle_ref))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_BUSY);
    }

  was_registered = !os_typed_session_is_resetting_locked(&priv->sync.session);
  removed = os_typed_watcher_list_detach_and_drain_locked(
              &priv->media_watchers, &listener->node,
              &priv->sync.session.lock, &flags);

  if (!removed &&
      (!was_registered ||
       os_typed_session_is_resetting_locked(&priv->sync.session)))
    {
      os_typed_watcher_list_drain_all_locked(&priv->media_watchers,
                                             &priv->sync.session.lock, &flags);
    }

  pin_wake = os_typed_drain_leave_locked(&priv->lifecycle_ref);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_drain_post(pin_wake);

  if (removed)
    {
      return OS_RESULT_OK;
    }
  return block_res(was_registered ? OS_NOT_FOUND : OS_UNAVAILABLE);
}

uint32_t os_block_foreach_automount_port(os_block_port_visit_fn visitor,
                                         os_typed_cb_ctx *ctx)
{
  uint32_t dev_count = os_platform_device_count();
  uint32_t seen = 0u;
  uint32_t i;

  /* Deterministic platform DTB order — single pass O(N). */
  for (i = 0u; i < dev_count; i++)
    {
      const os_device_desc *d = os_platform_device_at(i);
      if (d != NULL && d->family == OS_FAMILY_BLOCK &&
          os_device_state_load_acq(d) == OS_DEVICE_STATE_READY &&
          d->runtime != NULL)
        {
          os_block_port *port = &((os_block_dev *)(uintptr_t)d->runtime)->port;
          if (os_block_query_automount_eligible(port, NULL, 0u, NULL).code ==
              OS_OK)
            {
              uint32_t idx = seen++;
              if (visitor != NULL && !visitor(port, idx, ctx))
                {
                  break;
                }
            }
        }
    }

  return seen;
}

os_result os_block_watch_media(const os_block_alias *alias,
                               os_block_listener *listener,
                               uint32_t event_mask,
                               os_block_media_state *out_initial_state)
{
  os_block_port *port = NULL;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }
  OS_TRY(os_block_resolve_port_by_alias(alias, true, &port));
  return os_block_watch_media_port(port, listener, event_mask,
                                   out_initial_state);
}

os_result os_block_watch_media_path(const char *path,
                                    os_block_listener *listener,
                                    uint32_t event_mask,
                                    os_block_media_state *out_initial_state)
{
  os_block_port *port = NULL;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }
  OS_TRY(os_block_resolve_port_by_path(path, true, &port));
  return os_block_watch_media_port(port, listener, event_mask,
                                   out_initial_state);
}

os_result os_block_unwatch_media(const os_block_alias *alias,
                                 os_block_listener *listener)
{
  os_block_port *port = NULL;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_resolve_port_by_alias(alias, false, &port));
  return os_block_unwatch_media_port(port, listener);
}

os_result os_block_unwatch_media_path(const char *path,
                                      os_block_listener *listener)
{
  os_block_port *port = NULL;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_resolve_port_by_path(path, false, &port));
  return os_block_unwatch_media_port(port, listener);
}

os_result os_block_watch_media_device(const struct os_device_desc *dev,
                                      os_block_listener *listener,
                                      uint32_t event_mask,
                                      os_block_media_state *out_initial_state)
{
  os_block_port *port = NULL;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  OS_TRY(block_resolve_device_to_port(dev, true, &port));
  return os_block_watch_media_port(port, listener, event_mask,
                                   out_initial_state);
}

os_result os_block_unwatch_media_device(const struct os_device_desc *dev,
                                        os_block_listener *listener)
{
  os_block_port *port = NULL;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(block_resolve_device_to_port(dev, false, &port));
  return os_block_unwatch_media_port(port, listener);
}

const char *os_block_posix_bridge_path(const os_device_desc *dev)
{
  const os_block_port *port;
  block_sync_priv *priv;
  const char *path = NULL;
  irqstate_t flags;

  if (dev == NULL || dev->family != OS_FAMILY_BLOCK ||
      os_device_state_load_acq(dev) != OS_DEVICE_STATE_READY ||
      dev->runtime == NULL ||
      (((uintptr_t)dev->runtime) % _Alignof(os_block_dev)) != 0u)
    {
      return NULL;
    }

  port = &((const os_block_dev *)(uintptr_t)dev->runtime)->port;
  if (!os_block_port_is_ready_acq(port))
    {
      return NULL;
    }

  priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (block_is_port_ready_locked(port) && port->dev == dev &&
      os_block_port_is_vfs_registered(port) &&
      port->config.vfs_path != NULL && port->config.vfs_path[0] != '\0')
    {
      path = port->config.vfs_path;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return path;
}
