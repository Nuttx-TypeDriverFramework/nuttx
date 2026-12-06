#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/platform.h>
#ifdef CONFIG_OS_SDMMC
#  include <nuttx/typed/backend/sdmmc.h>
#endif
#include <string.h>

#define OS_BLOCK_OPEN_TIMEOUT_MS      2000u
#define OS_BLOCK_VFS_IO_TIMEOUT_MS    5000u
#define OS_BLOCK_MEDIA_DISPATCH_BATCH 8u
#define OS_BLOCK_LISTENER_UNLINKING   (1u << 31)

typedef struct block_io_waiter
{
  struct block_io_waiter *next;
  struct block_io_waiter *wake_next;
  sem_t sem;
  bool granted;
  bool poster_claiming;
} block_io_waiter;

typedef struct block_sync_priv
{
  spinlock_t lock;
  os_typed_pi_lock lifecycle_lock;
  sem_t close_quiesce_sem;
  sem_t abort_done_sem;
  sem_t media_quiesce_sem;
  os_typed_listener_slot listener_slot;
  os_typed_reg_node reg_node;
  block_io_waiter *wait_head;
  os_block_listener *media_watchers_head;
  uint32_t media_callback_running;
  uint32_t media_unwatch_waiters;
  bool media_unwatch_pending;
  bool io_locked;
} block_sync_priv;

_Static_assert(sizeof(os_block) == 4u,
               "os_block handle must be 4 bytes");
_Static_assert(sizeof(block_sync_priv) <=
               sizeof(((struct os_block_port *)0)->sync_storage),
               "os_block_port.sync_storage too small for block_sync_priv");
_Static_assert(_Alignof(block_sync_priv) <= _Alignof(uint64_t),
               "os_block_port.sync_storage alignment mismatch");

static os_typed_registry g_block_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result block_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

static inline os_result block_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_STORAGE);
}

static inline block_sync_priv *port_priv(os_block_port *port)
{
  return (block_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline bool is_port_ready(const os_block_port *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         port->hw != NULL &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static bool is_valid_vfs_path(const char *path)
{
  const char *p;

  if (path == NULL || path[0] == '\0')
    {
      return true;
    }

  if (strncmp(path, "/dev/", 5u) != 0 || path[5] == '\0')
    {
      return false;
    }

  if (strcmp(path, "/dev/typed") == 0 ||
      strncmp(path, "/dev/typed/", 11u) == 0)
    {
      return false;
    }

  /* Reject empty segments ("//"), "." / ".." traversal, or trailing '/' */
  p = path + 5u;
  while (*p != '\0')
    {
      const char *seg = p;
      size_t seg_len = 0u;

      while (*p != '\0' && *p != '/')
        {
          seg_len++;
          p++;
        }

      if (seg_len == 0u)
        {
          return false;
        }
      if ((seg_len == 1u && seg[0] == '.') ||
          (seg_len == 2u && seg[0] == '.' && seg[1] == '.'))
        {
          return false;
        }

      if (*p == '/')
        {
          p++;
          if (*p == '\0')
            {
              return false;
            }
        }
    }

  return true;
}

static inline os_block_port *port_from_reg_node(os_typed_reg_node *node)
{
  block_sync_priv *priv = OS_CONTAINER_OF(node, block_sync_priv, reg_node);
  return (os_block_port *)((uintptr_t)priv -
                           offsetof(struct os_block_port, sync_storage));
}

static os_block_port *find_port_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_block_registry, slot);
  return (node != NULL) ? port_from_reg_node(node) : NULL;
}

static os_result acquire_raw_op(os_block h,
                                os_block_port **out_port,
                                uint32_t *out_abort_seq)
{
  uint16_t slot = 0u;
  uint16_t gen  = 0u;
  os_block_port *port;
  block_sync_priv *priv;
  irqstate_t flags;

  *out_port = NULL;
  if (!os_handle_unpack(h.v, &slot, &gen))
    {
      return block_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (!is_port_ready(port))
    {
      return block_res(OS_NOT_FOUND);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->raw_open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_NOT_FOUND);
    }

  port->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = port->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  *out_port = port;
  return OS_RESULT_OK;
}

static os_result acquire_vfs_op(os_block_port *port, uint32_t *out_abort_seq)
{
  block_sync_priv *priv;
  irqstate_t flags;

  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->vfs_open_refs == 0u || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_UNAVAILABLE);
    }

  port->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = port->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

static void release_session_op(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);
  bool wake_close = false;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (port->active_ops > 0u)
    {
      port->active_ops--;
    }
  if (port->closing && port->active_ops == 0u)
    {
      wake_close = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_close)
    {
      (void)nxsem_post(&priv->close_quiesce_sem);
    }
}

static block_io_waiter *detach_all_block_waiters_locked(block_sync_priv *priv)
{
  block_io_waiter *head = priv->wait_head;
  block_io_waiter *cur = head;

  priv->wait_head = NULL;
  while (cur != NULL)
    {
      block_io_waiter *next = cur->next;
      cur->next = NULL;
      cur->poster_claiming = true;
      cur->wake_next = next;
      cur = next;
    }

  return head;
}

static void post_detached_block_waiters(block_io_waiter *head)
{
  while (head != NULL)
    {
      block_io_waiter *next = head->wake_next;
      head->wake_next = NULL;
      (void)nxsem_post(&head->sem);
      head = next;
    }
}

static void release_block_io(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);
  block_io_waiter *next_owner = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (priv->wait_head != NULL)
    {
      next_owner = priv->wait_head;
      priv->wait_head = next_owner->next;
      next_owner->next = NULL;
      next_owner->granted = true;
      next_owner->poster_claiming = true;
    }
  else
    {
      priv->io_locked = false;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (next_owner != NULL)
    {
      (void)nxsem_post(&next_owner->sem);
    }
}

static os_result acquire_block_io(os_block_port *port,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  block_sync_priv *priv = port_priv(port);
  block_io_waiter w;
  block_io_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_CANCELLED);
    }

  if (!priv->io_locked)
    {
      priv->io_locked = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  memset(&w, 0, sizeof(w));
  if (nxsem_init(&w.sem, 0, 0) != 0)
    {
      return block_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      return block_res(OS_CANCELLED);
    }

  if (!priv->io_locked)
    {
      priv->io_locked = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      return OS_RESULT_OK;
    }

  tail = &priv->wait_head;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = &w;
  spin_unlock_irqrestore(&priv->lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_STORAGE);

  flags = spin_lock_irqsave(&priv->lock);
  if (!w.poster_claiming)
    {
      block_io_waiter **pp = &priv->wait_head;
      while (*pp != NULL)
        {
          if (*pp == &w)
            {
              *pp = w.next;
              w.next = NULL;
              break;
            }
          pp = &(*pp)->next;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      return block_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wres.code != OS_OK)
    {
      (void)os_typed_sem_wait_deadline(&w.sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_STORAGE);
    }
  (void)nxsem_destroy(&w.sem);

  if (w.granted)
    {
      bool cancelled;
      flags = spin_lock_irqsave(&priv->lock);
      cancelled = port->closing || (port->abort_seq != start_abort_seq);
      spin_unlock_irqrestore(&priv->lock, flags);

      if (cancelled)
        {
          release_block_io(port);
          return block_res(OS_CANCELLED);
        }
      return OS_RESULT_OK;
    }

  return block_res(OS_CANCELLED);
}

static void close_backend_if_needed(os_block_port *port)
{
  if (port->hw != NULL && port->hw->ops != NULL && port->hw->ops->close != NULL)
    {
      port->hw->ops->close(port->hw);
    }
}

static void bind_session_info_locked(os_block_port *port,
                                     const os_block_info *info,
                                     uint32_t media_gen)
{
  port->bound_media_gen = media_gen;
  port->session_sector_count = info->sector_count;
  port->session_sector_bytes = info->sector_bytes;
  port->session_supports_trim =
    ((info->flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) != 0u) &&
    (port->hw != NULL && port->hw->ops != NULL && port->hw->ops->trim != NULL);
  port->session_read_only = (info->flags & OS_BLOCK_FLAG_READ_ONLY) != 0u;
}

static void clear_session_info_locked(os_block_port *port)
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
  port->io_waiting_abort_done = false;
  port->backend_abort_inflight = 0u;
}

static void run_backend_abort_tracked(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);
  bool wake_io_holder = false;
  irqstate_t flags;

  port->hw->ops->abort(port->hw);

  flags = spin_lock_irqsave(&priv->lock);
  if (port->backend_abort_inflight > 0u)
    {
      port->backend_abort_inflight--;
    }
  if (port->backend_abort_inflight == 0u && port->io_waiting_abort_done)
    {
      port->io_waiting_abort_done = false;
      wake_io_holder = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_io_holder)
    {
      (void)nxsem_post(&priv->abort_done_sem);
    }
}

static os_result finish_backend_io_and_release_ex(os_block_port *port,
                                                   uint32_t start_abort_seq,
                                                   os_result res,
                                                   bool fail_ok_if_aborted)
{
  block_sync_priv *priv = port_priv(port);
  bool wait_abort = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  port->io_in_backend = false;
  if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
    {
      port->media_stale = true;
      res = block_res(OS_MEDIA_CHANGED);
    }
  else if ((res.code != OS_OK || fail_ok_if_aborted) &&
           (port->closing || port->abort_seq != start_abort_seq))
    {
      res = block_res(OS_CANCELLED);
    }

  if (res.code != OS_OK)
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
    }

  if (port->backend_abort_inflight > 0u)
    {
      port->io_waiting_abort_done = true;
      wait_abort = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wait_abort)
    {
      for (;;)
        {
          (void)os_typed_sem_wait_deadline(&priv->abort_done_sem,
                                           OS_DEADLINE_INFINITE,
                                           OS_DOMAIN_STORAGE);
          flags = spin_lock_irqsave(&priv->lock);
          if (port->backend_abort_inflight == 0u)
            {
              port->io_waiting_abort_done = false;
              spin_unlock_irqrestore(&priv->lock, flags);
              break;
            }
          port->io_waiting_abort_done = true;
          spin_unlock_irqrestore(&priv->lock, flags);
        }
    }

  /* [EXP-04] Clear any residual backend user-abort flag strictly AFTER all
   * racing run_backend_abort_tracked() calls have completed and BEFORE
   * releasing io_locked to the next waiter.
   */
  if (port->hw != NULL && port->hw->ops->clear_abort != NULL)
    {
      port->hw->ops->clear_abort(port->hw);
    }

  release_block_io(port);
  return block_norm_res(res);
}

static inline os_result finish_backend_io_and_release(os_block_port *port,
                                                      uint32_t start_abort_seq,
                                                      os_result res)
{
  return finish_backend_io_and_release_ex(port, start_abort_seq, res, false);
}

static os_result query_live_info(os_block_port *port,
                                 bool allow_bus_xfer,
                                 os_deadline deadline,
                                 os_block_info *out_info,
                                 bool *out_present,
                                 bool *out_read_only,
                                 uint32_t *out_media_gen)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  bool present = false;
  bool read_only = false;
  uint32_t cur_gen = 0u;
  irqstate_t flags;
  os_result res;

  /* [EXP-01] Run probe_media BEFORE get_info so live card-swap/removal
   * detection invalidates stale geometry in the backend prior to snapshotting.
   */
  if (port->hw->ops->probe_media != NULL)
    {
      res = port->hw->ops->probe_media(port->hw,
                                       allow_bus_xfer,
                                       deadline,
                                       &present,
                                       &read_only,
                                       &cur_gen);
      if (res.code == OS_NO_MEDIA)
        {
          present = false;
        }
      else if (res.code != OS_OK)
        {
          return block_norm_res(res);
        }
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if (port->hw->ops->probe_media == NULL)
    {
      present = (info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u;
      read_only = (info.flags & OS_BLOCK_FLAG_READ_ONLY) != 0u;
      cur_gen = info.media_generation;
    }

  if (present && cur_gen == 0u)
    {
      return block_res(OS_IO_ERROR);
    }

  if (present)
    {
      info.flags |= OS_BLOCK_FLAG_MEDIA_PRESENT;
    }
  else
    {
      info.flags &= ~(uint32_t)OS_BLOCK_FLAG_MEDIA_PRESENT;
    }

  if (read_only)
    {
      info.flags |= OS_BLOCK_FLAG_READ_ONLY;
    }
  else
    {
      info.flags &= ~(uint32_t)OS_BLOCK_FLAG_READ_ONLY;
    }

  info.media_generation = cur_gen;

  flags = spin_lock_irqsave(&priv->lock);
  if (port->vfs_open_refs > 0u)
    {
      info.flags |= OS_BLOCK_FLAG_VFS_MOUNTED;
    }
  else
    {
      info.flags &= ~(uint32_t)OS_BLOCK_FLAG_VFS_MOUNTED;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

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

static os_result open_backend_checked(os_block_port *port,
                                      os_deadline deadline,
                                      os_block_info *out_info,
                                      uint32_t *out_media_gen)
{
  os_block_info info;
  uint32_t media_gen = 0u;
  os_result res;

  res = port->hw->ops->open(port->hw, deadline, &media_gen);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if (media_gen == 0u)
    {
      close_backend_if_needed(port);
      return block_res(OS_IO_ERROR);
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      close_backend_if_needed(port);
      return block_norm_res(res);
    }

  if ((info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u)
    {
      close_backend_if_needed(port);
      return block_res(OS_NO_MEDIA);
    }

  if (info.media_generation == 0u || info.sector_bytes == 0u)
    {
      close_backend_if_needed(port);
      return block_res(OS_IO_ERROR);
    }

  if (info.media_generation != media_gen)
    {
      close_backend_if_needed(port);
      return block_res(OS_MEDIA_CHANGED);
    }

  if (out_info != NULL)
    {
      *out_info = info;
    }
  if (out_media_gen != NULL)
    {
      *out_media_gen = media_gen;
    }

  return OS_RESULT_OK;
}

static os_result check_session_media_and_info(os_block_port *port,
                                              bool is_vfs,
                                              bool allow_bus_xfer,
                                              os_deadline deadline,
                                              os_block_info *out_info,
                                              bool *out_read_only)
{
  block_sync_priv *priv = port_priv(port);
  bool present = false;
  bool read_only = false;
  uint32_t cur_gen = 0u;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->lock);
  if (is_vfs)
    {
      if (port->vfs_open_refs == 0u || port->closing)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return block_res(OS_UNAVAILABLE);
        }
    }
  else
    {
      if (!port->raw_open || port->closing)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return block_res(OS_NOT_FOUND);
        }
    }

  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  res = query_live_info(port,
                        allow_bus_xfer,
                        deadline,
                        out_info,
                        &present,
                        &read_only,
                        &cur_gen);
  if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->media_stale = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (is_vfs && (port->vfs_open_refs == 0u || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!is_vfs && (!port->raw_open || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_NOT_FOUND);
    }

  if (port->media_stale || !present || cur_gen != port->bound_media_gen)
    {
      port->media_stale = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }

  if (port->session_read_only)
    {
      read_only = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (out_read_only != NULL)
    {
      *out_read_only = read_only;
    }

  return OS_RESULT_OK;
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
      if (!allow_zero_sectors || start_lba > cap_sectors)
        {
          return block_res(OS_INVALID_ARGUMENT);
        }
      return OS_RESULT_OK;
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

static os_result check_sector_span(const os_block_info *info,
                                   uint64_t start_lba,
                                   uint32_t sector_count,
                                   const uint8_t *buf,
                                   bool allow_zero_sectors)
{
  return check_span_values(info->sector_count,
                           info->sector_bytes,
                           start_lba,
                           sector_count,
                           buf,
                           allow_zero_sectors);
}

static os_result execute_session_read(os_block_port *port,
                                      bool is_vfs,
                                      uint32_t start_abort_seq,
                                      uint64_t start_lba,
                                      uint8_t *buf,
                                      uint32_t sector_count,
                                      os_deadline deadline)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  irqstate_t flags;
  os_result res;

  /* Stage 1: zero-HW lock-only fast screening via cached session attributes */
  flags = spin_lock_irqsave(&priv->lock);
  if (is_vfs && (port->vfs_open_refs == 0u || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!is_vfs && (!port->raw_open || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_NOT_FOUND);
    }
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }
  res = check_span_values(port->session_sector_count,
                          port->session_sector_bytes,
                          start_lba,
                          sector_count,
                          buf,
                          is_vfs);
  spin_unlock_irqrestore(&priv->lock, flags);
  OS_TRY(res);

  OS_TRY(acquire_block_io(port, start_abort_seq, deadline));

  /* Stage 2: serialized media_generation, bounds & abort verification.
   * Non-zero sector reads omit proactive bus CMD13 here because read() +
   * backend error recovery catch swapped/removed cards without doubling CMD
   * overhead; 0-sector VFS probes perform the live bus check bracketed inside
   * io_in_backend + finish_backend_io_and_release_ex ([R2-03]).
   */
  if (sector_count == 0u)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_block_io(port);
          return block_res(OS_CANCELLED);
        }
      port->io_in_backend = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = check_session_media_and_info(port,
                                         is_vfs,
                                         true,
                                         deadline,
                                         &info,
                                         NULL);
      if (res.code == OS_OK)
        {
          res = check_sector_span(&info, start_lba, sector_count, buf, is_vfs);
        }
      return finish_backend_io_and_release_ex(port, start_abort_seq, res, true);
    }

  res = check_session_media_and_info(port,
                                     is_vfs,
                                     false,
                                     deadline,
                                     &info,
                                     NULL);
  if (res.code == OS_OK)
    {
      res = check_sector_span(&info, start_lba, sector_count, buf, is_vfs);
    }
  if (res.code != OS_OK)
    {
      release_block_io(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_block_io(port);
      return block_res(OS_CANCELLED);
    }
  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->read(port->hw, start_lba, buf, sector_count, deadline);
  res = finish_backend_io_and_release(port, start_abort_seq, res);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->read_sectors += (uint64_t)sector_count;
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  return res;
}

static os_result execute_session_write(os_block_port *port,
                                       bool is_vfs,
                                       uint32_t start_abort_seq,
                                       uint64_t start_lba,
                                       const uint8_t *buf,
                                       uint32_t sector_count,
                                       os_deadline deadline)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  bool read_only = false;
  irqstate_t flags;
  os_result res;

  /* Stage 1: zero-HW lock-only fast screening via cached session attributes */
  flags = spin_lock_irqsave(&priv->lock);
  if (is_vfs && (port->vfs_open_refs == 0u || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!is_vfs && (!port->raw_open || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_NOT_FOUND);
    }
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }
  if (port->session_read_only)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_PERMISSION_DENIED);
    }
  res = check_span_values(port->session_sector_count,
                          port->session_sector_bytes,
                          start_lba,
                          sector_count,
                          buf,
                          is_vfs);
  spin_unlock_irqrestore(&priv->lock, flags);
  OS_TRY(res);

  OS_TRY(acquire_block_io(port, start_abort_seq, deadline));

  /* Stage 2: serialized media_generation, write-protect, bounds & abort check.
   * Non-zero sector writes omit proactive bus CMD13 because write() + backend
   * error recovery catch swapped/removed cards without doubling CMD overhead;
   * 0-sector VFS probes bracket allow_bus_xfer == true in io_in_backend.
   */
  if (sector_count == 0u)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_block_io(port);
          return block_res(OS_CANCELLED);
        }
      port->io_in_backend = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = check_session_media_and_info(port,
                                         is_vfs,
                                         true,
                                         deadline,
                                         &info,
                                         &read_only);
      if (res.code == OS_OK && read_only)
        {
          res = block_res(OS_PERMISSION_DENIED);
        }
      if (res.code == OS_OK)
        {
          res = check_sector_span(&info, start_lba, sector_count, buf, is_vfs);
        }
      return finish_backend_io_and_release_ex(port, start_abort_seq, res, true);
    }

  res = check_session_media_and_info(port,
                                     is_vfs,
                                     false,
                                     deadline,
                                     &info,
                                     &read_only);
  if (res.code == OS_OK && read_only)
    {
      res = block_res(OS_PERMISSION_DENIED);
    }
  if (res.code == OS_OK)
    {
      res = check_sector_span(&info, start_lba, sector_count, buf, is_vfs);
    }
  if (res.code != OS_OK)
    {
      release_block_io(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_block_io(port);
      return block_res(OS_CANCELLED);
    }
  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->write(port->hw, start_lba, buf, sector_count, deadline);
  res = finish_backend_io_and_release(port, start_abort_seq, res);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->write_sectors += (uint64_t)sector_count;
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  return res;
}

static os_result execute_session_sync(os_block_port *port,
                                      bool is_vfs,
                                      uint32_t start_abort_seq,
                                      bool skip_if_readonly,
                                      os_deadline deadline)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  bool read_only = false;
  irqstate_t flags;
  os_result res;

  /* Stage 1: zero-HW lock-only fast screening via cached session attributes */
  flags = spin_lock_irqsave(&priv->lock);
  if (is_vfs && (port->vfs_open_refs == 0u || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!is_vfs && (!port->raw_open || port->closing))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_NOT_FOUND);
    }
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }
  if (skip_if_readonly && port->session_read_only)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  OS_TRY(acquire_block_io(port, start_abort_seq, deadline));

  /* Stage 2: serialized media_generation & abort verification */
  if (port->hw->ops->sync == NULL)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_block_io(port);
          return block_res(OS_CANCELLED);
        }
      port->io_in_backend = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = check_session_media_and_info(port,
                                         is_vfs,
                                         true,
                                         deadline,
                                         &info,
                                         &read_only);
      return finish_backend_io_and_release_ex(port, start_abort_seq, res, true);
    }

  res = check_session_media_and_info(port,
                                     is_vfs,
                                     false,
                                     deadline,
                                     &info,
                                     &read_only);
  if (res.code != OS_OK)
    {
      release_block_io(port);
      return res;
    }

  if (skip_if_readonly && read_only)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_block_io(port);
          return block_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      release_block_io(port);
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_block_io(port);
      return block_res(OS_CANCELLED);
    }
  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->sync(port->hw, deadline);
  return finish_backend_io_and_release(port, start_abort_seq, res);
}

static void sweep_unlinking_watchers_locked(block_sync_priv *priv)
{
  os_block_listener **pp = &priv->media_watchers_head;

  while (*pp != NULL)
    {
      os_block_listener *node = *pp;
      if ((node->mask & OS_BLOCK_LISTENER_UNLINKING) != 0u)
        {
          *pp = node->next;
          node->next = NULL;
          node->mask = 0u;
        }
      else
        {
          pp = &node->next;
        }
    }

  priv->media_unwatch_pending = false;
}

void os_block_family_reset(void)
{
  irqstate_t flags;
  os_typed_reg_node *node;

  os_block_automount_reset();

  node = os_typed_reg_reset(&g_block_registry);

  while (node != NULL)
    {
      os_typed_reg_node *next = node->next;
      os_block_port *cur = port_from_reg_node(node);
      block_sync_priv *priv = port_priv(cur);

      node->next = NULL;
      if (cur->initialized)
        {
          bool wait_media = false;

          if (cur->vfs_registered)
            {
              os_block_vfs_unregister(cur);
            }

          flags = spin_lock_irqsave(&priv->lock);
          cur->initialized = false;
          cur->closing = true;
          cur->listener = NULL;
          cur->listener_mask = 0u;
          if (priv->media_callback_running > 0u)
            {
              os_block_listener *w = priv->media_watchers_head;
              while (w != NULL)
                {
                  w->mask = OS_BLOCK_LISTENER_UNLINKING;
                  w = w->next;
                }
              priv->media_unwatch_pending = true;
              priv->media_unwatch_waiters++;
              wait_media = true;
            }
          else
            {
              os_block_listener *w = priv->media_watchers_head;
              while (w != NULL)
                {
                  os_block_listener *wn = w->next;
                  w->next = NULL;
                  w->mask = 0u;
                  w = wn;
                }
              priv->media_watchers_head = NULL;
              priv->media_unwatch_pending = false;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          while (wait_media)
            {
              (void)os_typed_sem_wait_deadline(&priv->media_quiesce_sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_STORAGE);
              flags = spin_lock_irqsave(&priv->lock);
              if (priv->media_callback_running == 0u)
                {
                  os_block_listener *w = priv->media_watchers_head;
                  while (w != NULL)
                    {
                      os_block_listener *wn = w->next;
                      w->next = NULL;
                      w->mask = 0u;
                      w = wn;
                    }
                  priv->media_watchers_head = NULL;
                  priv->media_unwatch_pending = false;
                  wait_media = false;
                }
              else
                {
                  priv->media_unwatch_waiters++;
                }
              spin_unlock_irqrestore(&priv->lock, flags);
            }

          flags = spin_lock_irqsave(&priv->lock);
          if (!os_typed_listener_slot_is_idle_locked(&priv->listener_slot))
            {
              (void)os_typed_listener_slot_wait_quiesce_locked(
                  &priv->listener_slot, &priv->lock, &flags,
                  OS_DEADLINE_INFINITE, OS_DOMAIN_STORAGE);
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          os_typed_listener_slot_destroy(&priv->listener_slot);
          (void)nxsem_destroy(&priv->media_quiesce_sem);
          (void)nxsem_destroy(&priv->abort_done_sem);
          (void)nxsem_destroy(&priv->close_quiesce_sem);
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          priv->wait_head = NULL;
          priv->io_locked = false;
          priv->media_callback_running = 0u;
          priv->media_unwatch_waiters = 0u;
          clear_session_info_locked(cur);
          cur->registered = false;
          cur->raw_open = false;
          cur->raw_opening = false;
          cur->closing = false;
          cur->vfs_open_refs = 0u;
          cur->vfs_transient_busy = false;
        }

      node = next;
    }

#ifdef CONFIG_OS_SDMMC
  os_sdmmc_reset_all();
#endif
}

os_block_port *os_block_backend_register(const os_device_desc *dev,
                                         os_block_backend *hw)
{
  os_block_dev *bdev;
  os_block_port *port;
  const os_block_family_config_t *fcfg;
  block_sync_priv *priv;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_BLOCK || hw == NULL || hw->ops == NULL ||
      hw->ops->open == NULL || hw->ops->probe_media == NULL ||
      hw->ops->get_info == NULL || hw->ops->read == NULL ||
      hw->ops->write == NULL)
    {
      return NULL;
    }

  fcfg = (const os_block_family_config_t *)(uintptr_t)dev->family_config;
  if (!is_valid_vfs_path(fcfg->vfs_path))
    {
      return NULL;
    }
  if (fcfg->max_hz == 0u ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode != fcfg->dma.tx_mode)
    {
      return NULL;
    }
#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA)
    {
      return NULL;
    }
#endif
  if ((fcfg->bounce_bytes % 512u) != 0u ||
      (fcfg->bounce_bytes > 0u && fcfg->bounce_buf == NULL) ||
      (fcfg->bounce_bytes == 0u && fcfg->bounce_buf != NULL))
    {
      return NULL;
    }

  bdev = (os_block_dev *)(uintptr_t)dev->runtime;
  port = &bdev->port;
  if (port->initialized || port->registered)
    {
      return NULL;
    }

  memset(port, 0, sizeof(*port));
  priv = port_priv(port);
  spin_lock_init(&priv->lock);
  if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
    {
      return NULL;
    }
  if (nxsem_init(&priv->close_quiesce_sem, 0, 0) != 0)
    {
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      return NULL;
    }
  if (nxsem_init(&priv->abort_done_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->close_quiesce_sem);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      return NULL;
    }
  if (nxsem_init(&priv->media_quiesce_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->abort_done_sem);
      (void)nxsem_destroy(&priv->close_quiesce_sem);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      return NULL;
    }
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      (void)nxsem_destroy(&priv->media_quiesce_sem);
      (void)nxsem_destroy(&priv->abort_done_sem);
      (void)nxsem_destroy(&priv->close_quiesce_sem);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      return NULL;
    }
  (void)nxsem_set_protocol(&priv->close_quiesce_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->abort_done_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->media_quiesce_sem, SEM_PRIO_NONE);

  priv->wait_head = NULL;
  priv->io_locked = false;
  priv->media_watchers_head = NULL;
  priv->media_callback_running = 0u;
  priv->media_unwatch_waiters = 0u;
  priv->media_unwatch_pending = false;
  port->generation = 1u;
  port->dev = dev;
  port->hw = hw;
  port->config = *fcfg;

  if (port->config.vfs_path != NULL &&
      port->config.vfs_path[0] != '\0')
    {
      if (os_block_vfs_register(port) != 0)
        {
          os_typed_listener_slot_destroy(&priv->listener_slot);
          (void)nxsem_destroy(&priv->media_quiesce_sem);
          (void)nxsem_destroy(&priv->abort_done_sem);
          (void)nxsem_destroy(&priv->close_quiesce_sem);
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          memset(port, 0, sizeof(*port));
          return NULL;
        }
    }

  port->initialized = true;
  port->registered = true;
  if (os_typed_reg_add(&g_block_registry, &priv->reg_node).code != OS_OK)
    {
      if (port->vfs_registered)
        {
          os_block_vfs_unregister(port);
        }
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->media_quiesce_sem);
      (void)nxsem_destroy(&priv->abort_done_sem);
      (void)nxsem_destroy(&priv->close_quiesce_sem);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      memset(port, 0, sizeof(*port));
      return NULL;
    }

  return port;
}

void os_block_backend_notify_event(os_block_port *port, uint32_t events)
{
  block_sync_priv *priv;
  os_block_listener *cb = NULL;
  uint32_t matched = 0u;
  os_block_listener *media_cbs[OS_BLOCK_MEDIA_DISPATCH_BATCH];
  uint32_t media_hits[OS_BLOCK_MEDIA_DISPATCH_BATCH];
  os_block_listener *cursor = NULL;
  uint32_t media_count = 0u;
  bool media_cb_active = false;
  uint32_t i;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->initialized)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  if ((events & (OS_BLOCK_EV_MEDIA_REMOVED | OS_BLOCK_EV_MEDIA_INSERTED)) != 0u)
    {
      if (port->raw_open || port->raw_opening ||
          port->vfs_open_refs > 0u || port->vfs_transient_busy)
        {
          port->media_stale = true;
        }
    }

  if ((events & OS_BLOCK_EV_IO_ERROR) != 0u &&
      (port->raw_open || port->vfs_open_refs > 0u))
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
    }

  if (port->raw_open && !port->closing &&
      port->listener != NULL && port->listener->on_event != NULL)
    {
      matched = events & port->listener_mask;
      if (matched != 0u &&
          os_typed_listener_slot_enter_locked(&priv->listener_slot))
        {
          cb = port->listener;
        }
    }

  cursor = priv->media_watchers_head;
  while (cursor != NULL && media_count < OS_BLOCK_MEDIA_DISPATCH_BATCH)
    {
      os_block_listener *cur = cursor;
      cursor = cur->next;
      if ((cur->mask & OS_BLOCK_LISTENER_UNLINKING) == 0u &&
          cur->on_event != NULL)
        {
          uint32_t hit = events & cur->mask;
          if (hit != 0u)
            {
              media_cbs[media_count] = cur;
              media_hits[media_count] = hit;
              media_count++;
            }
        }
    }
  if (media_count > 0u)
    {
      priv->media_callback_running++;
      media_cb_active = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (cb != NULL)
    {
      cb->on_event(cb, matched);
      os_typed_listener_slot_leave(&priv->listener_slot, &priv->lock);
    }

  if (media_cb_active)
    {
      uint32_t wake_count = 0u;

      for (;;)
        {
          for (i = 0u; i < media_count; i++)
            {
              media_cbs[i]->on_event(media_cbs[i], media_hits[i]);
            }

          if (cursor == NULL)
            {
              break;
            }

          media_count = 0u;
          flags = spin_lock_irqsave(&priv->lock);
          if (!port->initialized)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              break;
            }

          while (cursor != NULL && media_count < OS_BLOCK_MEDIA_DISPATCH_BATCH)
            {
              os_block_listener *cur = cursor;
              cursor = cur->next;
              if ((cur->mask & OS_BLOCK_LISTENER_UNLINKING) == 0u &&
                  cur->on_event != NULL)
                {
                  uint32_t hit = events & cur->mask;
                  if (hit != 0u)
                    {
                      media_cbs[media_count] = cur;
                      media_hits[media_count] = hit;
                      media_count++;
                    }
                }
            }
          spin_unlock_irqrestore(&priv->lock, flags);
        }

      flags = spin_lock_irqsave(&priv->lock);
      if (priv->media_callback_running > 0u)
        {
          priv->media_callback_running--;
        }
      if (priv->media_callback_running == 0u)
        {
          if (priv->media_unwatch_pending)
            {
              sweep_unlinking_watchers_locked(priv);
            }
          if (priv->media_unwatch_waiters > 0u)
            {
              wake_count = priv->media_unwatch_waiters;
              priv->media_unwatch_waiters = 0u;
            }
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      while (wake_count > 0u)
        {
          (void)nxsem_post(&priv->media_quiesce_sem);
          wake_count--;
        }
    }
}

/* =========================================================================
 * Internal VFS session & I/O channel primitives (single source for block_vfs.c)
 * ========================================================================= */

os_result os_block_vfs_check_ready(const os_block_port *port)
{
  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  return OS_RESULT_OK;
}

os_result os_block_vfs_open_session(os_block_port *port)
{
  block_sync_priv *priv;
  os_block_info info;
  uint32_t media_gen = 0u;
  irqstate_t flags;
  os_result res;

  OS_TRY(os_block_vfs_check_ready(port));

  priv = port_priv(port);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (!is_port_ready(port))
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return block_res(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->raw_open || port->raw_opening || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return block_res(OS_BUSY);
    }

  if (port->vfs_open_refs > 0u)
    {
      uint32_t abort_seq = port->abort_seq;

      if (port->vfs_open_refs == UINT32_MAX)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_NO_MEMORY);
        }
      if (port->media_stale)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_MEDIA_CHANGED);
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      res = acquire_block_io(port,
                             abort_seq,
                             OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return res;
        }

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_block_io(port);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_CANCELLED);
        }
      port->io_in_backend = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = check_session_media_and_info(port,
                                         true,
                                         true,
                                         OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                                         NULL,
                                         NULL);
      res = finish_backend_io_and_release_ex(port, abort_seq, res, true);
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return res;
        }

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->vfs_open_refs == 0u)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_UNAVAILABLE);
        }
      if (port->media_stale)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_MEDIA_CHANGED);
        }
      if (port->vfs_open_refs == UINT32_MAX)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_NO_MEMORY);
        }
      port->vfs_open_refs++;
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return OS_RESULT_OK;
    }

  port->vfs_transient_busy = true;
  port->media_stale = false;
  port->read_sectors = 0u;
  port->write_sectors = 0u;
  port->trim_sectors = 0u;
  port->error_count = 0u;
  port->active_ops = 0u;
  port->abort_seq = 0u;
  port->io_in_backend = false;
  port->io_waiting_abort_done = false;
  port->backend_abort_inflight = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->abort_done_sem);

  res = open_backend_checked(port,
                             OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                             &info,
                             &media_gen);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->vfs_transient_busy = false;
      port->media_stale = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      close_backend_if_needed(port);
      flags = spin_lock_irqsave(&priv->lock);
      port->vfs_transient_busy = false;
      port->media_stale = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return block_res(OS_MEDIA_CHANGED);
    }

  priv->wait_head = NULL;
  priv->io_locked = false;
  bind_session_info_locked(port, &info, media_gen);
  port->vfs_open_refs = 1u;
  port->vfs_transient_busy = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

os_result os_block_vfs_close_session(os_block_port *port)
{
  block_sync_priv *priv;
  block_io_waiter *wake_waiters;
  uint32_t abort_seq;
  bool should_sync;
  bool abort_backend;
  bool need_wait;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL || !port->initialized)
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->vfs_open_refs == 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return block_res(OS_INVALID_ARGUMENT);
    }
  if (port->vfs_open_refs > 1u)
    {
      port->vfs_open_refs--;
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return OS_RESULT_OK;
    }

  should_sync = !port->media_stale && !port->session_read_only;
  port->vfs_transient_busy = true;
  abort_seq = port->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Best-effort serialized sync before final VFS unmount */
  if (should_sync && is_port_ready(port) && port->hw->ops->sync != NULL)
    {
      (void)execute_session_sync(port,
                                 true,
                                 abort_seq,
                                 true,
                                 OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->closing = true;
  port->abort_seq++;
  wake_waiters = detach_all_block_waiters_locked(priv);
  abort_backend = port->io_in_backend &&
                  port->hw != NULL &&
                  port->hw->ops->abort != NULL;
  if (abort_backend)
    {
      port->backend_abort_inflight++;
    }
  need_wait = (port->active_ops > 0u ||
               port->backend_abort_inflight > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->close_quiesce_sem);
  post_detached_block_waiters(wake_waiters);
  if (abort_backend)
    {
      run_backend_abort_tracked(port);
    }

  while (need_wait)
    {
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (port->active_ops > 0u ||
                   port->backend_abort_inflight > 0u);
      spin_unlock_irqrestore(&priv->lock, flags);
      if (!need_wait)
        {
          break;
        }

      (void)os_typed_sem_wait_deadline(&priv->close_quiesce_sem,
                                       OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                                       OS_DOMAIN_STORAGE);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!os_typed_listener_slot_is_idle_locked(&priv->listener_slot))
    {
      (void)os_typed_listener_slot_wait_quiesce_locked(
          &priv->listener_slot, &priv->lock, &flags,
          OS_DEADLINE_INFINITE, OS_DOMAIN_STORAGE);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  close_backend_if_needed(port);

  flags = spin_lock_irqsave(&priv->lock);
  port->vfs_open_refs = 0u;
  clear_session_info_locked(port);
  port->closing = false;
  port->vfs_transient_busy = false;
  priv->wait_head = NULL;
  priv->io_locked = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

os_result os_block_vfs_read_sectors(os_block_port *port,
                                    uint64_t start_lba,
                                    uint8_t *buf,
                                    uint32_t sector_count)
{
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (buf == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_vfs_op(port, &start_abort_seq));
  res = execute_session_read(port,
                             true,
                             start_abort_seq,
                             start_lba,
                             buf,
                             sector_count,
                             OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
  release_session_op(port);
  return res;
}

os_result os_block_vfs_write_sectors(os_block_port *port,
                                     uint64_t start_lba,
                                     const uint8_t *buf,
                                     uint32_t sector_count)
{
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (buf == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_vfs_op(port, &start_abort_seq));
  res = execute_session_write(port,
                              true,
                              start_abort_seq,
                              start_lba,
                              buf,
                              sector_count,
                              OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
  release_session_op(port);
  return res;
}

os_result os_block_vfs_sync_session(os_block_port *port)
{
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_vfs_op(port, &start_abort_seq));
  res = execute_session_sync(port,
                             true,
                             start_abort_seq,
                             false,
                             OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
  release_session_op(port);
  return res;
}

os_result os_block_vfs_probe_geometry(os_block_port *port,
                                      os_block_info *out_info,
                                      bool *out_available,
                                      bool *out_mediachanged,
                                      bool *out_writeenabled)
{
  block_sync_priv *priv;
  os_block_info info;
  uint32_t refs;
  uint32_t abort_seq;
  irqstate_t flags;
  os_result lock_res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out_info == NULL || out_available == NULL ||
      out_mediachanged == NULL || out_writeenabled == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  memset(&info, 0, sizeof(info));
  *out_info = info;
  *out_available = false;
  *out_mediachanged = false;
  *out_writeenabled = false;

  OS_TRY(os_block_vfs_check_ready(port));

  priv = port_priv(port);
  lock_res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                      OS_DEADLINE_INFINITE,
                                      OS_DOMAIN_STORAGE);
  if (lock_res.code != OS_OK)
    {
      return lock_res;
    }

  if (!is_port_ready(port))
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return block_res(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->raw_open || port->raw_opening || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return block_res(OS_BUSY);
    }

  refs = port->vfs_open_refs;
  abort_seq = port->abort_seq;
  if (refs == 0u)
    {
      port->vfs_transient_busy = true;
      port->media_stale = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  /* [D-3] Parked-state safe transient open -> query_live_info -> close */
  if (refs == 0u)
    {
      bool present = false;
      bool read_only = false;
      bool had_stale_ev = false;
      uint32_t media_gen = 0u;
      uint32_t cur_gen = 0u;
      os_result res = port->hw->ops->open(port->hw,
                                          OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                                          &media_gen);
      if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
        {
          flags = spin_lock_irqsave(&priv->lock);
          port->vfs_transient_busy = false;
          port->media_stale = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);

          info.sector_bytes = 512u;
          *out_info = info;
          return OS_RESULT_OK;
        }
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          port->vfs_transient_busy = false;
          port->media_stale = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_norm_res(res);
        }
      if (media_gen == 0u)
        {
          close_backend_if_needed(port);
          flags = spin_lock_irqsave(&priv->lock);
          port->vfs_transient_busy = false;
          port->media_stale = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_IO_ERROR);
        }

      res = query_live_info(port,
                            false,
                            OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                            &info,
                            &present,
                            &read_only,
                            &cur_gen);
      close_backend_if_needed(port);

      flags = spin_lock_irqsave(&priv->lock);
      had_stale_ev = port->media_stale;
      port->vfs_transient_busy = false;
      port->media_stale = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);

      if (res.code == OS_NO_MEDIA || res.code == OS_MEDIA_CHANGED)
        {
          memset(&info, 0, sizeof(info));
          info.sector_bytes = 512u;
          *out_info = info;
          return OS_RESULT_OK;
        }
      if (res.code != OS_OK)
        {
          return res;
        }

      if (!present || had_stale_ev || cur_gen != media_gen)
        {
          memset(&info, 0, sizeof(info));
          info.sector_bytes = 512u;
          *out_info = info;
          return OS_RESULT_OK;
        }

      *out_info = info;
      *out_available = true;
      *out_mediachanged = false;
      *out_writeenabled = !read_only;
      return OS_RESULT_OK;
    }
  else
    {
      bool present = false;
      bool read_only = false;
      bool changed = false;
      uint32_t cur_gen = 0u;
      os_result io_res;
      os_result qres;

      io_res = acquire_block_io(port,
                                abort_seq,
                                OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
      if (io_res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return io_res;
        }

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_block_io(port);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return block_res(OS_CANCELLED);
        }
      port->io_in_backend = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      qres = query_live_info(port,
                             true,
                             OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                             &info,
                             &present,
                             &read_only,
                             &cur_gen);
      qres = finish_backend_io_and_release(port, abort_seq, qres);

      if (qres.code == OS_NO_MEDIA || qres.code == OS_MEDIA_CHANGED)
        {
          present = false;
          qres = OS_RESULT_OK;
        }
      else if (qres.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return qres;
        }

      flags = spin_lock_irqsave(&priv->lock);
      changed = port->media_stale || !present ||
                (cur_gen != port->bound_media_gen);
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
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);

      *out_info = info;
      *out_available = present;
      *out_mediachanged = changed;
      *out_writeenabled = present && !read_only;
      return OS_RESULT_OK;
    }
}

/* =========================================================================
 * Public typed block family API
 * ========================================================================= */

os_result os_block_open_device(const struct os_device_desc *dev, os_block *out)
{
  os_block_dev *bdev;
  os_block_port *port;
  block_sync_priv *priv;
  os_block_info info;
  uint32_t media_gen = 0u;
  uint16_t gen;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }
  if (dev->family != OS_FAMILY_BLOCK)
    {
      return block_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return block_res(OS_UNAVAILABLE);
    }

  bdev = (os_block_dev *)(uintptr_t)dev->runtime;
  port = &bdev->port;
  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->raw_open || port->raw_opening || port->closing ||
      port->vfs_open_refs > 0u || port->vfs_transient_busy)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_BUSY);
    }

  port->raw_opening = true;
  port->media_stale = false;
  port->read_sectors = 0u;
  port->write_sectors = 0u;
  port->trim_sectors = 0u;
  port->error_count = 0u;
  port->active_ops = 0u;
  port->abort_seq = 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
  port->io_in_backend = false;
  port->io_waiting_abort_done = false;
  port->backend_abort_inflight = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->abort_done_sem);

  res = open_backend_checked(port,
                             OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                             &info,
                             &media_gen);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->raw_opening = false;
      port->media_stale = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      close_backend_if_needed(port);
      flags = spin_lock_irqsave(&priv->lock);
      port->raw_opening = false;
      port->media_stale = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_MEDIA_CHANGED);
    }

  priv->wait_head = NULL;
  priv->io_locked = false;
  if (port->generation == 0u)
    {
      port->generation = 1u;
    }
  bind_session_info_locked(port, &info, media_gen);
  port->raw_open = true;
  port->raw_opening = false;
  port->closing = false;
  gen = port->generation;
  spin_unlock_irqrestore(&priv->lock, flags);

  out->v = os_handle_pack(priv->reg_node.slot, gen);
  return OS_RESULT_OK;
}

os_result os_block_open(const os_block_alias *alias, os_block *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_BLOCK, &dev);
  if (res.code != OS_OK)
    {
      return block_res(res.code);
    }

  return os_block_open_device(dev, out);
}

os_result os_block_open_path(const char *path, os_block *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL || out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_BLOCK, &dev);
  if (res.code != OS_OK)
    {
      return block_res(res.code);
    }

  return os_block_open_device(dev, out);
}

os_result os_block_close(os_block blk, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen  = 0u;
  os_block_port *port;
  block_sync_priv *priv;
  block_io_waiter *wake_waiters;
  bool abort_backend;
  bool need_wait;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!os_handle_unpack(blk.v, &slot, &gen))
    {
      return block_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return block_res(OS_NOT_FOUND);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->raw_open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return block_res(OS_NOT_FOUND);
    }

  port->closing = true;
  port->abort_seq++;
  wake_waiters = detach_all_block_waiters_locked(priv);
  abort_backend = port->io_in_backend &&
                  port->hw != NULL &&
                  port->hw->ops->abort != NULL;
  if (abort_backend)
    {
      port->backend_abort_inflight++;
    }
  need_wait = (port->active_ops > 0u ||
               port->backend_abort_inflight > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->close_quiesce_sem);
  post_detached_block_waiters(wake_waiters);
  if (abort_backend)
    {
      run_backend_abort_tracked(port);
    }

  while (need_wait)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (port->active_ops > 0u ||
                   port->backend_abort_inflight > 0u);
      spin_unlock_irqrestore(&priv->lock, flags);
      if (!need_wait)
        {
          break;
        }

      wres = os_typed_sem_wait_deadline(&priv->close_quiesce_sem,
                                        deadline,
                                        OS_DOMAIN_STORAGE);
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (port->active_ops > 0u ||
                   port->backend_abort_inflight > 0u);
      if (need_wait && wres.code != OS_OK)
        {
          port->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return block_res(wres.code);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!os_typed_listener_slot_is_idle_locked(&priv->listener_slot))
    {
      os_result lwres = os_typed_listener_slot_wait_quiesce_locked(
          &priv->listener_slot, &priv->lock, &flags,
          deadline, OS_DOMAIN_STORAGE);
      if (lwres.code != OS_OK)
        {
          port->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return block_res(lwres.code);
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  close_backend_if_needed(port);

  flags = spin_lock_irqsave(&priv->lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  clear_session_info_locked(port);
  priv->wait_head = NULL;
  priv->io_locked = false;
  port->generation = os_handle_next_gen(port->generation);
  port->raw_open = false;
  port->closing = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_block_abort(os_block blk)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  block_io_waiter *wake_waiters;
  bool abort_backend;
  irqstate_t flags;

  OS_TRY(acquire_raw_op(blk, &port, NULL));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return block_res(OS_NOT_FOUND);
    }

  port->abort_seq++;
  wake_waiters = detach_all_block_waiters_locked(priv);
  abort_backend = port->io_in_backend &&
                  port->hw != NULL &&
                  port->hw->ops->abort != NULL;
  if (abort_backend)
    {
      port->backend_abort_inflight++;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  post_detached_block_waiters(wake_waiters);
  if (abort_backend)
    {
      run_backend_abort_tracked(port);
    }

  release_session_op(port);
  return OS_RESULT_OK;
}

os_result os_block_set_listener(os_block blk,
                                os_block_listener *listener,
                                uint32_t event_mask)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  if ((event_mask & ~(uint32_t)OS_BLOCK_EV_ALL) != 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op(blk, &port, NULL));
  priv = port_priv(port);

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->lock,
                                           &port->closing,
                                           NULL,
                                           &flags))
    {
      release_session_op(port);
      return block_res(OS_CANCELLED);
    }

  port->listener = NULL;
  port->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->lock,
                                      &flags);

  if (!port->closing)
    {
      port->listener = listener;
      port->listener_mask = listener != NULL ? event_mask : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = block_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->lock,
                                    flags);

  release_session_op(port);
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
  OS_TRY(acquire_raw_op(blk, &port, NULL));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->lock);
  out->read_sectors     = port->read_sectors;
  out->write_sectors    = port->write_sectors;
  out->trim_sectors     = port->trim_sectors;
  out->error_count      = port->error_count;
  out->media_generation = port->bound_media_gen;
  out->open             = port->raw_open && !port->closing;
  out->media_stale      = port->media_stale;
  out->read_only        = port->session_read_only;
  out->vfs_mounted      = (port->vfs_open_refs > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(port);
  return OS_RESULT_OK;
}

os_result os_block_get_info(os_block blk, os_block_info *out)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint32_t cur_gen = 0u;
  bool present = false;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op(blk, &port, &start_abort_seq));
  priv = port_priv(port);
  res = acquire_block_io(port, start_abort_seq, OS_DEADLINE_INFINITE);
  if (res.code != OS_OK)
    {
      release_session_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_block_io(port);
      release_session_op(port);
      return block_res(OS_CANCELLED);
    }
  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = query_live_info(port,
                        true,
                        OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                        out,
                        &present,
                        NULL,
                        &cur_gen);
  res = finish_backend_io_and_release_ex(port, start_abort_seq, res, true);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (!present || cur_gen != port->bound_media_gen)
        {
          port->media_stale = true;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  release_session_op(port);
  return res;
}

os_result os_block_read(os_block blk,
                        uint64_t start_lba,
                        uint8_t *buf,
                        uint32_t sector_count,
                        os_deadline deadline)
{
  os_block_port *port = NULL;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (buf == NULL || sector_count == 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op(blk, &port, &start_abort_seq));
  res = execute_session_read(port,
                             false,
                             start_abort_seq,
                             start_lba,
                             buf,
                             sector_count,
                             deadline);
  release_session_op(port);
  return res;
}

os_result os_block_write(os_block blk,
                         uint64_t start_lba,
                         const uint8_t *buf,
                         uint32_t sector_count,
                         os_deadline deadline)
{
  os_block_port *port = NULL;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (buf == NULL || sector_count == 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op(blk, &port, &start_abort_seq));
  res = execute_session_write(port,
                              false,
                              start_abort_seq,
                              start_lba,
                              buf,
                              sector_count,
                              deadline);
  release_session_op(port);
  return res;
}

os_result os_block_sync(os_block blk, os_deadline deadline)
{
  os_block_port *port = NULL;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_raw_op(blk, &port, &start_abort_seq));
  res = execute_session_sync(port, false, start_abort_seq, false, deadline);
  release_session_op(port);
  return res;
}

os_result os_block_trim(os_block blk,
                        uint64_t start_lba,
                        uint64_t sector_count,
                        os_deadline deadline)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  os_block_info info;
  bool read_only = false;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (sector_count == 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op(blk, &port, &start_abort_seq));
  priv = port_priv(port);

  /* Stage 1: zero-HW lock-only fast screening via cached session attributes */
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->raw_open || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return block_res(OS_NOT_FOUND);
    }
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return block_res(OS_MEDIA_CHANGED);
    }
  if (port->session_read_only)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return block_res(OS_PERMISSION_DENIED);
    }
  if (start_lba >= port->session_sector_count ||
      sector_count > (port->session_sector_count - start_lba))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return block_res(OS_INVALID_ARGUMENT);
    }
  if (!port->session_supports_trim || port->hw->ops->trim == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return block_res(OS_UNSUPPORTED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  res = acquire_block_io(port, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(port);
      return res;
    }

  /* Stage 2: serialized media_generation, write-protect, bounds & abort check */
  res = check_session_media_and_info(port,
                                     false,
                                     false,
                                     deadline,
                                     &info,
                                     &read_only);
  if (res.code == OS_OK && read_only)
    {
      res = block_res(OS_PERMISSION_DENIED);
    }
  if (res.code == OS_OK &&
      (start_lba >= info.sector_count ||
       sector_count > (info.sector_count - start_lba)))
    {
      res = block_res(OS_INVALID_ARGUMENT);
    }
  if (res.code == OS_OK &&
      ((info.flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) == 0u ||
       port->hw->ops->trim == NULL))
    {
      res = block_res(OS_UNSUPPORTED);
    }
  if (res.code != OS_OK)
    {
      release_block_io(port);
      release_session_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_block_io(port);
      release_session_op(port);
      return block_res(OS_CANCELLED);
    }
  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->trim(port->hw, start_lba, sector_count, deadline);
  res = finish_backend_io_and_release(port, start_abort_seq, res);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->trim_sectors += sector_count;
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  release_session_op(port);
  return res;
}

/* =========================================================================
 * Device-level media hot-plug watch & port discovery helpers
 * ========================================================================= */

os_result os_block_query_port_presence(os_block_port *port, bool *out_present)
{
  bool present = false;
  os_result res;

  if (out_present == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  *out_present = false;
  if (!is_port_ready(port) || port->hw->ops == NULL)
    {
      return block_res(OS_UNAVAILABLE);
    }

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

  if (port->hw->ops->probe_media != NULL)
    {
      bool ro = false;
      uint32_t gen = 0u;

      res = port->hw->ops->probe_media(port->hw,
                                       false,
                                       OS_DEADLINE_IMMEDIATE,
                                       &present,
                                       &ro,
                                       &gen);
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

  {
    os_block_info info;

    memset(&info, 0, sizeof(info));
    res = port->hw->ops->get_info(port->hw, &info);
    if (res.code != OS_OK)
      {
        return block_norm_res(res);
      }
    *out_present = (info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u;
    return OS_RESULT_OK;
  }
}

static void wait_media_callback_quiesce(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);

  for (;;)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->lock);
      if (priv->media_callback_running == 0u)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      priv->media_unwatch_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);

      (void)os_typed_sem_wait_deadline(&priv->media_quiesce_sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_STORAGE);
    }
}

static os_result fill_media_state(os_block_port *port,
                                  os_block_media_state *out)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  bool present = false;
  bool vfs_mounted;
  irqstate_t flags;
  os_result res;

  memset(out, 0, sizeof(*out));
  out->vfs_path = (port->config.vfs_path != NULL) ? port->config.vfs_path : "";

  res = os_block_query_port_presence(port, &present);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->lock);
  vfs_mounted = (port->vfs_open_refs > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  out->present = present;
  out->removable = (info.flags & OS_BLOCK_FLAG_REMOVABLE) != 0u;
  out->vfs_mounted = vfs_mounted;
  return OS_RESULT_OK;
}

static bool unlink_media_watcher_locked(block_sync_priv *priv,
                                        os_block_listener *listener)
{
  os_block_listener **pp = &priv->media_watchers_head;

  while (*pp != NULL)
    {
      if (*pp == listener)
        {
          if ((listener->mask & OS_BLOCK_LISTENER_UNLINKING) != 0u)
            {
              return false;
            }
          if (priv->media_callback_running > 0u)
            {
              listener->mask = OS_BLOCK_LISTENER_UNLINKING;
              priv->media_unwatch_pending = true;
            }
          else
            {
              *pp = listener->next;
              listener->next = NULL;
              listener->mask = 0u;
            }
          return true;
        }
      pp = &(*pp)->next;
    }

  return false;
}

os_result os_block_watch_media_port(os_block_port *port,
                                    os_block_listener *listener,
                                    uint32_t event_mask,
                                    os_block_media_state *out_initial_state)
{
  block_sync_priv *priv;
  os_block_listener *cur;
  irqstate_t flags;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }
  if (listener == NULL || listener->on_event == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }
  if ((event_mask & ~(uint32_t)OS_BLOCK_EV_ALL) != 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);

  /* Install watcher BEFORE reading initial hardware state so no hot-plug edge
   * occurring concurrently with registration can ever be lost.
   */
  flags = spin_lock_irqsave(&priv->lock);
  cur = priv->media_watchers_head;
  while (cur != NULL)
    {
      if (cur == listener)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return block_res(OS_ALREADY_EXISTS);
        }
      cur = cur->next;
    }

  listener->mask = event_mask;
  listener->next = priv->media_watchers_head;
  priv->media_watchers_head = listener;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (out_initial_state != NULL)
    {
      os_result res = fill_media_state(port, out_initial_state);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          (void)unlink_media_watcher_locked(priv, listener);
          spin_unlock_irqrestore(&priv->lock, flags);
          wait_media_callback_quiesce(port);
          return res;
        }
    }

  return OS_RESULT_OK;
}

os_result os_block_unwatch_media_port(os_block_port *port,
                                      os_block_listener *listener)
{
  block_sync_priv *priv;
  bool removed;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  removed = unlink_media_watcher_locked(priv, listener);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!removed)
    {
      return block_res(OS_NOT_FOUND);
    }

  wait_media_callback_quiesce(port);
  return OS_RESULT_OK;
}

static os_result resolve_device_to_port(const os_device_desc *dev,
                                        os_block_port **out_port)
{
  os_block_dev *bdev;
  os_block_port *port;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }
  if (dev == NULL || out_port == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }
  if (dev->family != OS_FAMILY_BLOCK)
    {
      return block_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return block_res(OS_UNAVAILABLE);
    }

  bdev = (os_block_dev *)(uintptr_t)dev->runtime;
  port = &bdev->port;
  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

os_result os_block_resolve_port_by_alias(const os_block_alias *alias,
                                         os_block_port **out_port)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }
  if (alias == NULL || alias->name == NULL || out_port == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_BLOCK, &dev);
  if (res.code != OS_OK)
    {
      return block_res(res.code);
    }

  return resolve_device_to_port(dev, out_port);
}

os_result os_block_resolve_port_by_path(const char *path,
                                        os_block_port **out_port)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }
  if (path == NULL || out_port == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_BLOCK, &dev);
  if (res.code != OS_OK)
    {
      return block_res(res.code);
    }

  return resolve_device_to_port(dev, out_port);
}

static bool is_port_automount_eligible(os_block_port *port)
{
  os_block_info info;
  os_result res;

  if (!is_port_ready(port) ||
      !port->vfs_registered ||
      port->config.vfs_path == NULL ||
      port->config.vfs_path[0] == '\0')
    {
      return false;
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      return false;
    }

  return (info.flags & OS_BLOCK_FLAG_REMOVABLE) != 0u;
}

static os_block_port *resolve_primary_sdcard_automount_port(void)
{
  const os_device_desc *dev = NULL;

  if (os_platform_resolve_alias("sdcard", true, OS_FAMILY_BLOCK, &dev).code == OS_OK &&
      dev != NULL && dev->state == OS_DEVICE_STATE_READY && dev->runtime != NULL)
    {
      os_block_port *port = &((os_block_dev *)(uintptr_t)dev->runtime)->port;
      if (is_port_automount_eligible(port))
        {
          return port;
        }
    }

  return NULL;
}

uint32_t os_block_count_automount_ports(void)
{
  os_block_port *primary = resolve_primary_sdcard_automount_port();
  uint32_t found = (primary != NULL) ? 1u : 0u;
  uint32_t count = os_platform_device_count();
  uint32_t i;

  for (i = 0u; i < count; i++)
    {
      const os_device_desc *d = os_platform_device_at(i);
      if (d != NULL &&
          d->family == OS_FAMILY_BLOCK &&
          d->state == OS_DEVICE_STATE_READY &&
          d->runtime != NULL)
        {
          os_block_port *port = &((os_block_dev *)(uintptr_t)d->runtime)->port;
          if (port != primary && is_port_automount_eligible(port))
            {
              found++;
            }
        }
    }

  return found;
}

os_block_port *os_block_get_automount_port_at(uint32_t index)
{
  os_block_port *primary = resolve_primary_sdcard_automount_port();
  uint32_t seen = 0u;
  uint32_t count;
  uint32_t i;

  if (primary != NULL)
    {
      if (index == 0u)
        {
          return primary;
        }
      seen = 1u;
    }

  count = os_platform_device_count();
  for (i = 0u; i < count; i++)
    {
      const os_device_desc *d = os_platform_device_at(i);
      if (d != NULL &&
          d->family == OS_FAMILY_BLOCK &&
          d->state == OS_DEVICE_STATE_READY &&
          d->runtime != NULL)
        {
          os_block_port *port = &((os_block_dev *)(uintptr_t)d->runtime)->port;
          if (port != primary && is_port_automount_eligible(port))
            {
              if (seen == index)
                {
                  return port;
                }
              seen++;
            }
        }
    }

  return NULL;
}

os_result os_block_watch_media(const os_block_alias *alias,
                               os_block_listener *listener,
                               uint32_t event_mask,
                               os_block_media_state *out_initial_state)
{
  os_block_port *port = NULL;
  os_result res;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }
  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return os_block_watch_media_port(port, listener, event_mask, out_initial_state);
}

os_result os_block_watch_media_path(const char *path,
                                    os_block_listener *listener,
                                    uint32_t event_mask,
                                    os_block_media_state *out_initial_state)
{
  os_block_port *port = NULL;
  os_result res;

  if (out_initial_state != NULL)
    {
      memset(out_initial_state, 0, sizeof(*out_initial_state));
    }
  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return os_block_watch_media_port(port, listener, event_mask, out_initial_state);
}

os_result os_block_unwatch_media(const os_block_alias *alias,
                                 os_block_listener *listener)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL || listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return os_block_unwatch_media_port(port, listener);
}

os_result os_block_unwatch_media_path(const char *path,
                                      os_block_listener *listener)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL || listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return os_block_unwatch_media_port(port, listener);
}

os_result os_block_watch_media_device(const struct os_device_desc *dev,
                                      os_block_listener *listener,
                                      uint32_t event_mask)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }

  res = resolve_device_to_port(dev, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return os_block_watch_media_port(port, listener, event_mask, NULL);
}

os_result os_block_unwatch_media_device(const struct os_device_desc *dev,
                                        os_block_listener *listener)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = resolve_device_to_port(dev, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return os_block_unwatch_media_port(port, listener);
}
