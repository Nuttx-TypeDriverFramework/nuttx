#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>

#include <string.h>

static os_result block_io_gate_check_locked(os_typed_fifo_gate *gate,
                                            uintptr_t tag,
                                            uint32_t start_abort_seq,
                                            bool post_grant)
{
  block_sync_priv *priv = OS_CONTAINER_OF(gate, block_sync_priv, io_gate);
  (void)tag;
  (void)post_grant;

  return os_typed_session_is_aborted_locked(&priv->sync.session,
                                            start_abort_seq)
           ? block_res(OS_CANCELLED)
           : OS_RESULT_OK;
}

os_result block_acquire_io(os_block_port *port,
                           uint32_t start_abort_seq,
                           os_deadline deadline)
{
  block_sync_priv *priv = block_port_priv(port);

  return os_typed_fifo_gate_acquire(&priv->io_gate,
                                    &priv->sync.session.lock,
                                    0u,
                                    start_abort_seq,
                                    deadline,
                                    OS_DOMAIN_STORAGE,
                                    block_io_gate_check_locked);
}

static inline void block_release_io(os_block_port *port)
{
  block_sync_priv *priv = block_port_priv(port);
  os_typed_fifo_gate_release(&priv->io_gate, &priv->sync.session.lock);
}

bool block_enter_backend_io(os_block_port *port, uint32_t start_abort_seq)
{
  block_sync_priv *priv = block_port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      block_release_io(port);
      return false;
    }

  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return true;
}

os_result block_finish_backend_io_and_release(os_block_port *port,
                                              uint32_t start_abort_seq,
                                              os_result res,
                                              bool fail_ok_if_aborted)
{
  block_sync_priv *priv = block_port_priv(port);
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->io_in_backend = false;
  if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
    {
      port->media_stale = true;
      res = block_res(OS_MEDIA_CHANGED);
    }
  else if ((res.code != OS_OK || fail_ok_if_aborted) &&
           os_typed_session_is_aborted_locked(&priv->sync.session,
                                              start_abort_seq))
    {
      res = block_res(OS_CANCELLED);
    }

  if (res.code != OS_OK)
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
    }

  /* Drain all racing hw->ops->abort() calls before clear_abort(). */
  os_typed_drain_wait_locked(&priv->abort_ref,
                             &priv->sync.session.lock,
                             &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (port->hw != NULL && port->hw->ops->clear_abort != NULL)
    {
      port->hw->ops->clear_abort(port->hw);
    }

  block_release_io(port);
  return block_norm_res(res);
}

os_result block_query_live_info(os_block_port *port,
                                bool allow_bus_xfer,
                                os_deadline deadline,
                                os_block_info *out_info,
                                bool *out_present,
                                bool *out_read_only,
                                uint32_t *out_media_gen)
{
  block_sync_priv *priv = block_port_priv(port);
  os_block_info info;
  bool present = false;
  bool read_only = false;
  uint32_t cur_gen = 0u;
  irqstate_t flags;
  os_result res;

  /* Probe media before get_info so card-swap invalidates geometry. */
  res = port->hw->ops->probe_media(port->hw, allow_bus_xfer, deadline,
                                   &present, &read_only, &cur_gen);
  if (res.code == OS_NO_MEDIA)
    {
      present = false;
    }
  else if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if (present && cur_gen == 0u)
    {
      return block_res(OS_IO_ERROR);
    }

  info.flags = present ? (info.flags | OS_BLOCK_FLAG_MEDIA_PRESENT)
                       : (info.flags & ~(uint32_t)OS_BLOCK_FLAG_MEDIA_PRESENT);
  info.flags = read_only ? (info.flags | OS_BLOCK_FLAG_READ_ONLY)
                         : (info.flags & ~(uint32_t)OS_BLOCK_FLAG_READ_ONLY);
  info.media_generation = cur_gen;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  info.flags = port->vfs_open_refs > 0u
                 ? (info.flags | OS_BLOCK_FLAG_VFS_MOUNTED)
                 : (info.flags & ~(uint32_t)OS_BLOCK_FLAG_VFS_MOUNTED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (out_info != NULL)
    {
      *out_info = info;
    }
  if (out_present != NULL)
    {
      *out_present = present;
    }
  if (out_read_only != NULL)
    {
      *out_read_only = read_only;
    }
  if (out_media_gen != NULL)
    {
      *out_media_gen = cur_gen;
    }

  return OS_RESULT_OK;
}

os_result block_open_backend_checked(os_block_port *port,
                                     os_deadline deadline,
                                     os_block_info *out_info,
                                     uint32_t *out_media_gen)
{
  uint32_t media_gen = 0u;
  os_result res;

  memset(out_info, 0, sizeof(*out_info));
  res = port->hw->ops->open(port->hw, deadline, &media_gen);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if (media_gen == 0u)
    {
      res = block_res(OS_IO_ERROR);
      goto fail_close;
    }

  res = port->hw->ops->get_info(port->hw, out_info);
  if (res.code != OS_OK)
    {
      res = block_norm_res(res);
      goto fail_close;
    }

  if ((out_info->flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u)
    {
      res = block_res(OS_NO_MEDIA);
      goto fail_close;
    }

  if (out_info->media_generation == 0u || out_info->sector_bytes == 0u)
    {
      res = block_res(OS_IO_ERROR);
      goto fail_close;
    }

  if (out_info->media_generation != media_gen)
    {
      res = block_res(OS_MEDIA_CHANGED);
      goto fail_close;
    }

  *out_media_gen = media_gen;
  return OS_RESULT_OK;

fail_close:
  block_close_backend_if_needed(port);
  return res;
}

os_result block_check_session_media_and_info(os_block_port *port,
                                             bool is_vfs,
                                             bool allow_bus_xfer,
                                             os_deadline deadline,
                                             os_block_info *out_info,
                                             bool *out_read_only)
{
  block_sync_priv *priv = block_port_priv(port);
  bool present = false;
  bool read_only = false;
  uint32_t cur_gen = 0u;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = block_check_owner_active_locked(port, is_vfs);
  if (res.code == OS_OK && port->media_stale)
    {
      res = block_res(OS_MEDIA_CHANGED);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  OS_TRY(res);

  res = block_query_live_info(port, allow_bus_xfer, deadline, out_info,
                              &present, &read_only, &cur_gen);
  if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      port->media_stale = true;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }
  OS_TRY(res);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = block_check_owner_active_locked(port, is_vfs);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return res;
    }

  if (port->media_stale || !present || cur_gen != port->bound_media_gen)
    {
      port->media_stale = true;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }

  if (port->session_read_only)
    {
      read_only = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (out_read_only != NULL)
    {
      *out_read_only = read_only;
    }
  return OS_RESULT_OK;
}

os_result block_run_live_probe_io(os_block_port *port,
                                  uint32_t start_abort_seq,
                                  os_deadline gate_deadline,
                                  uint32_t probe_timeout_ms,
                                  bool fail_ok_if_aborted,
                                  os_block_info *out_info,
                                  bool *out_present,
                                  bool *out_read_only,
                                  uint32_t *out_media_gen)
{
  os_deadline probe_deadline;
  os_result res;

  OS_TRY(block_acquire_io(port, start_abort_seq, gate_deadline));
  probe_deadline = OS_DEADLINE_MS(probe_timeout_ms);
  if (!block_enter_backend_io(port, start_abort_seq))
    {
      return block_res(OS_CANCELLED);
    }

  res = block_query_live_info(port, true, probe_deadline, out_info,
                              out_present, out_read_only, out_media_gen);
  return block_finish_backend_io_and_release(port, start_abort_seq, res,
                                             fail_ok_if_aborted);
}

static os_result check_span_values(uint64_t cap_sectors,
                                   uint32_t sector_bytes,
                                   uint64_t start_lba,
                                   uint32_t sector_count,
                                   const uint8_t *buf,
                                   bool allow_zero_sectors)
{
  uint64_t total_bytes;

  if (buf == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }
  if (sector_bytes == 0u)
    {
      return block_res(OS_IO_ERROR);
    }
  if (sector_count == 0u)
    {
      return (!allow_zero_sectors || start_lba > cap_sectors)
               ? block_res(OS_INVALID_ARGUMENT)
               : OS_RESULT_OK;
    }
  if (start_lba >= cap_sectors ||
      (uint64_t)sector_count > (cap_sectors - start_lba))
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  total_bytes = (uint64_t)sector_count * (uint64_t)sector_bytes;
  if (total_bytes > (uint64_t)UINTPTR_MAX ||
      (uintptr_t)buf > UINTPTR_MAX - ((uintptr_t)total_bytes - 1u))
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  return OS_RESULT_OK;
}

static os_result validate_io_geometry(const block_io_req *req,
                                      uint64_t cap_sectors,
                                      uint32_t sector_bytes,
                                      bool read_only,
                                      bool supports_trim,
                                      bool has_trim_op)
{
  const uint8_t *buf = (req->kind == BLOCK_IO_READ) ? req->rx_buf : req->tx_buf;

  if ((req->kind == BLOCK_IO_WRITE || req->kind == BLOCK_IO_TRIM) && read_only)
    {
      return block_res(OS_PERMISSION_DENIED);
    }

  if (req->kind == BLOCK_IO_READ || req->kind == BLOCK_IO_WRITE)
    {
      return check_span_values(cap_sectors, sector_bytes, req->start_lba,
                               (uint32_t)req->sector_count, buf, req->is_vfs);
    }

  if (req->kind == BLOCK_IO_TRIM)
    {
      if (req->start_lba >= cap_sectors ||
          req->sector_count > (cap_sectors - req->start_lba))
        {
          return block_res(OS_INVALID_ARGUMENT);
        }
      if (!supports_trim || !has_trim_op)
        {
          return block_res(OS_UNSUPPORTED);
        }
    }

  return OS_RESULT_OK;
}

os_result block_run_io(os_block_port *port, const block_io_req *req)
{
  block_sync_priv *priv = block_port_priv(port);
  os_block_info info;
  bool read_only = false;
  bool probe_only;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = block_check_owner_active_locked(port, req->is_vfs);
  if (res.code == OS_OK && port->media_stale)
    {
      res = block_res(OS_MEDIA_CHANGED);
    }
  if (res.code == OS_OK)
    {
      res = validate_io_geometry(req, port->session_sector_count,
                                 port->session_sector_bytes,
                                 port->session_read_only,
                                 port->session_supports_trim,
                                 port->hw->ops->trim != NULL);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  OS_TRY(res);

  OS_TRY(block_acquire_io(port, req->start_abort_seq, req->deadline));

  probe_only = ((req->kind == BLOCK_IO_READ || req->kind == BLOCK_IO_WRITE) &&
                req->sector_count == 0u) ||
               (req->kind == BLOCK_IO_SYNC && port->hw->ops->sync == NULL);
  if (probe_only)
    {
      if (!block_enter_backend_io(port, req->start_abort_seq))
        {
          return block_res(OS_CANCELLED);
        }
      res = block_check_session_media_and_info(port, req->is_vfs, true,
                                               req->deadline, &info,
                                               &read_only);
      if (res.code == OS_OK && req->kind != BLOCK_IO_SYNC)
        {
          res = validate_io_geometry(req, info.sector_count, info.sector_bytes,
                                     read_only, false, false);
        }
      return block_finish_backend_io_and_release(port, req->start_abort_seq,
                                                 res, true);
    }

  res = block_check_session_media_and_info(port, req->is_vfs, false,
                                           req->deadline, &info, &read_only);
  if (res.code == OS_OK)
    {
      res = validate_io_geometry(
              req, info.sector_count, info.sector_bytes, read_only,
              (info.flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) != 0u,
              port->hw->ops->trim != NULL);
    }
  if (res.code != OS_OK)
    {
      block_release_io(port);
      return res;
    }

  if (!block_enter_backend_io(port, req->start_abort_seq))
    {
      return block_res(OS_CANCELLED);
    }

  switch (req->kind)
    {
      case BLOCK_IO_READ:
        res = port->hw->ops->read(port->hw, req->start_lba, req->rx_buf,
                                  (uint32_t)req->sector_count, req->deadline);
        break;
      case BLOCK_IO_WRITE:
        res = port->hw->ops->write(port->hw, req->start_lba, req->tx_buf,
                                   (uint32_t)req->sector_count, req->deadline);
        break;
      case BLOCK_IO_SYNC:
        res = port->hw->ops->sync(port->hw, req->deadline);
        break;
      case BLOCK_IO_TRIM:
        res = port->hw->ops->trim(port->hw, req->start_lba,
                                  req->sector_count, req->deadline);
        break;
    }

  res = block_finish_backend_io_and_release(port, req->start_abort_seq, res,
                                            false);
  if (res.code == OS_OK && req->kind != BLOCK_IO_SYNC)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (req->kind == BLOCK_IO_READ)
        {
          port->read_sectors += req->sector_count;
        }
      else if (req->kind == BLOCK_IO_WRITE)
        {
          port->write_sectors += req->sector_count;
        }
      else
        {
          port->trim_sectors += req->sector_count;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  return res;
}

os_result os_block_get_state(os_block blk, os_block_state *out)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(block_acquire_raw_op(blk, true, false, &port, NULL));
  priv = block_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->read_sectors     = port->read_sectors;
  out->write_sectors    = port->write_sectors;
  out->trim_sectors     = port->trim_sectors;
  out->error_count      = port->error_count;
  out->media_generation = port->bound_media_gen;
  out->media_stale      = port->media_stale;
  out->read_only        = port->session_read_only;
  out->vfs_mounted      = (port->vfs_open_refs > 0u);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  block_release_session_op(port);
  return OS_RESULT_OK;
}

os_result os_block_get_info(os_block blk, os_block_info *out)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint32_t cur_gen = 0u;
  bool present = false;
  os_result res;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(block_acquire_raw_op(blk, false, false, &port, &start_abort_seq));
  priv = block_port_priv(port);
  res = block_run_live_probe_io(port, start_abort_seq,
                                OS_DEADLINE_INFINITE,
                                CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS,
                                true, out, &present, NULL, &cur_gen);
  if (res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (!present || cur_gen != port->bound_media_gen)
        {
          port->media_stale = true;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
  block_release_session_op(port);
  return res;
}

static os_result block_raw_exec_io(os_block blk, block_io_req *req)
{
  os_block_port *port = NULL;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if ((req->kind == BLOCK_IO_READ &&
       (req->rx_buf == NULL || req->sector_count == 0u)) ||
      (req->kind == BLOCK_IO_WRITE &&
       (req->tx_buf == NULL || req->sector_count == 0u)) ||
      (req->kind == BLOCK_IO_TRIM && req->sector_count == 0u))
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(block_acquire_raw_op(blk, false, false, &port, &req->start_abort_seq));
  req->is_vfs = false;
  res = block_run_io(port, req);
  block_release_session_op(port);
  return res;
}

os_result os_block_read(os_block blk,
                        uint64_t start_lba,
                        uint8_t *buf,
                        uint32_t sector_count,
                        os_deadline deadline)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_READ;
  req.start_lba = start_lba;
  req.sector_count = (uint64_t)sector_count;
  req.rx_buf = buf;
  req.deadline = deadline;
  return block_raw_exec_io(blk, &req);
}

os_result os_block_write(os_block blk,
                         uint64_t start_lba,
                         const uint8_t *buf,
                         uint32_t sector_count,
                         os_deadline deadline)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_WRITE;
  req.start_lba = start_lba;
  req.sector_count = (uint64_t)sector_count;
  req.tx_buf = buf;
  req.deadline = deadline;
  return block_raw_exec_io(blk, &req);
}

os_result os_block_sync(os_block blk, os_deadline deadline)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_SYNC;
  req.deadline = deadline;
  return block_raw_exec_io(blk, &req);
}

os_result os_block_trim(os_block blk,
                        uint64_t start_lba,
                        uint64_t sector_count,
                        os_deadline deadline)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_TRIM;
  req.start_lba = start_lba;
  req.sector_count = sector_count;
  req.deadline = deadline;
  return block_raw_exec_io(blk, &req);
}
