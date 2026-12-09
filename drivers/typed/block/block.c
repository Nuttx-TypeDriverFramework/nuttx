#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/platform.h>
#include <string.h>

#define OS_BLOCK_OPEN_TIMEOUT_MS   2000u
#define OS_BLOCK_VFS_IO_TIMEOUT_MS 5000u

/* Strict acyclic lock order:
 *   (automount ctrl_lock -> mount_lock)
 *     -> priv->lifecycle_lock
 *       -> g_block_registry.lock
 *         -> priv->sync.session.lock
 *   g_block_reset_hooks_lock is a leaf lock (never nests any other lock).
 *
 * Single source of truth for session lifecycle:
 *   priv->sync.session ({CLOSED, OPENING, OPEN, CLOSING} + _force_reset)
 *   + priv->owner_mode ({NONE, TYPED, VFS, VFS_TRANSIENT})
 *   + port->vfs_open_refs (non-zero iff owner_mode == VFS && OPEN/CLOSING).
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
  bool           skip_if_readonly;
  uint32_t       start_abort_seq;
  uint64_t       start_lba;
  uint64_t       sector_count;
  uint8_t       *rx_buf;
  const uint8_t *tx_buf;
  os_deadline    deadline;
} block_io_req;

#define BLOCK_SYNC_LOCK_MAGIC UINT32_C(0x424C4B4C)

typedef struct block_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_pi_lock       lifecycle_lock;
  os_typed_drain_ref     lifecycle_ref;
  os_typed_drain_ref     abort_ref;
  os_typed_fifo_gate     io_gate;
  os_typed_listener_slot listener_slot;
  os_typed_watcher_list  media_watchers;
  uint32_t               vfs_handle_u32;
  uint32_t               lock_inited; /* BLOCK_SYNC_LOCK_MAGIC once initialized */
  uint8_t                owner_mode;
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

static os_typed_registry g_block_registry = OS_TYPED_REGISTRY_INIT;
static spinlock_t g_block_reset_hooks_lock = SP_UNLOCKED;
static os_block_reset_hook *g_block_reset_hooks_head;
static os_typed_drain_ref g_block_reset_hooks_active;
static uint32_t g_block_reset_am_seq;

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

static inline const block_sync_priv *port_priv_const(const os_block_port *port)
{
  return (const block_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_block_port *port_from_sync(os_typed_dev_sync *sync)
{
  block_sync_priv *priv = OS_CONTAINER_OF(sync, block_sync_priv, sync);
  return (os_block_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_block_port, sync_storage));
}

static inline bool port_is_initialized(const os_block_port *port)
{
  return port != NULL && __atomic_load_n(&port->initialized, __ATOMIC_ACQUIRE);
}

static inline void port_set_initialized(os_block_port *port, bool value)
{
  __atomic_store_n(&port->initialized, value, __ATOMIC_RELEASE);
}

static inline bool is_port_ready_locked(const os_block_port *port)
{
  const block_sync_priv *priv;

  if (!port_is_initialized(port))
    {
      return false;
    }

  priv = port_priv_const(port);
  return !os_typed_session_is_resetting_locked(&priv->sync.session) &&
         priv->sync.session.slot != 0u &&
         port->hw != NULL &&
         port->hw->ops != NULL &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static bool is_port_ready(const os_block_port *port)
{
  block_sync_priv *priv;
  irqstate_t flags;
  bool ready;

  if (!port_is_initialized(port))
    {
      return false;
    }

  priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  ready = is_port_ready_locked(port);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return ready;
}

static inline os_result check_owner_active_locked(const os_block_port *port,
                                                  bool is_vfs)
{
  const block_sync_priv *priv = port_priv_const(port);
  uint8_t want = is_vfs ? (uint8_t)BLOCK_OWNER_VFS : (uint8_t)BLOCK_OWNER_TYPED;

  if (priv->owner_mode != want ||
      !os_typed_session_is_active_locked(&priv->sync.session) ||
      (is_vfs && port->vfs_open_refs == 0u))
    {
      return block_res(is_vfs ? OS_UNAVAILABLE : OS_NOT_FOUND);
    }

  return OS_RESULT_OK;
}

static void close_backend_if_needed(os_block_port *port)
{
  if (port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->close != NULL)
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
    port->hw != NULL && port->hw->ops != NULL && port->hw->ops->trim != NULL;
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
}

static bool is_valid_vfs_path(const char *path)
{
  const char *p;

  if (path == NULL || path[0] == '\0')
    {
      return true;
    }

  if (strncmp(path, "/dev/", 5u) != 0 || path[5] == '\0' ||
      strcmp(path, "/dev/typed") == 0 ||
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

      if (seg_len == 0u ||
          (seg_len == 1u && seg[0] == '.') ||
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

/* =========================================================================
 * Data-driven reset hook registry
 * ========================================================================= */

void os_block_register_reset_hook(os_block_reset_hook *hook)
{
  os_block_reset_hook *cur;
  irqstate_t flags;

  if (hook == NULL || hook->on_reset == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_block_reset_hooks_lock);
  for (cur = g_block_reset_hooks_head; cur != NULL; cur = cur->next)
    {
      if (cur == hook)
        {
          spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
          return;
        }
    }
  hook->next = g_block_reset_hooks_head;
  g_block_reset_hooks_head = hook;
  spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
}

void os_block_unregister_reset_hook(os_block_reset_hook *hook)
{
  os_block_reset_hook **pp;
  irqstate_t flags;

  if (hook == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_block_reset_hooks_lock);
  pp = &g_block_reset_hooks_head;
  while (*pp != NULL)
    {
      if (*pp == hook)
        {
          *pp = hook->next;
          hook->next = NULL;
          break;
        }
      pp = &(*pp)->next;
    }
  if (!os_typed_in_bad_thread_context())
    {
      os_typed_drain_wait_locked(&g_block_reset_hooks_active,
                                 &g_block_reset_hooks_lock, &flags);
    }
  spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
}

static void block_run_reset_hooks(void)
{
  os_block_reset_hook sentinel;
  os_block_reset_hook *cur;
  os_typed_waiter *ready = NULL;
  irqstate_t flags;
  bool entered;

  sentinel.next = NULL;
  sentinel.on_reset = NULL;

  /* Walk with a stack-local sentinel (on_reset == NULL) so concurrent
   * unregister never leaves a dangling cached cur->next across unlock.
   */
  flags = spin_lock_irqsave(&g_block_reset_hooks_lock);
  entered = os_typed_drain_try_enter_locked(&g_block_reset_hooks_active);
  cur = g_block_reset_hooks_head;
  while (cur != NULL)
    {
      void (*fn)(void) = cur->on_reset;
      os_block_reset_hook **pp;

      if (fn == NULL)
        {
          cur = cur->next;
          continue;
        }

      sentinel.next = cur->next;
      cur->next = &sentinel;
      spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);

      fn();

      flags = spin_lock_irqsave(&g_block_reset_hooks_lock);
      cur = sentinel.next;
      pp = &g_block_reset_hooks_head;
      while (*pp != NULL)
        {
          if (*pp == &sentinel)
            {
              *pp = sentinel.next;
              break;
            }
          pp = &(*pp)->next;
        }
      sentinel.next = NULL;
    }
  if (entered)
    {
      ready = os_typed_drain_leave_locked(&g_block_reset_hooks_active);
    }
  spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
  os_typed_drain_post(ready);
}

/* =========================================================================
 * Lifecycle pin, PI lock, session op, FIFO I/O gate & backend abort helpers
 * ========================================================================= */

static os_result block_lifecycle_pin(os_block_port *port, bool require_ready)
{
  block_sync_priv *priv;
  irqstate_t flags;
  bool ok;

  if (!port_is_initialized(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  ok = require_ready ? is_port_ready_locked(port) : port_is_initialized(port);
  if (!ok)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (!os_typed_drain_try_enter_locked(&priv->lifecycle_ref))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return OS_RESULT_OK;
}

static void block_lifecycle_unpin(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);
  os_typed_drain_leave(&priv->lifecycle_ref, &priv->sync.session.lock);
}

static os_result block_lifecycle_enter(os_block_port *port,
                                       os_deadline deadline,
                                       bool force)
{
  block_sync_priv *priv;
  os_result res;

  OS_TRY(block_lifecycle_pin(port, true));
  priv = port_priv(port);

  if (force)
    {
      os_typed_pi_lock_acquire_force(&priv->lifecycle_lock);
      return OS_RESULT_OK;
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock, deadline,
                                 OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      block_lifecycle_unpin(port);
      return block_norm_res(res);
    }

  return OS_RESULT_OK;
}

static void block_lifecycle_leave(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  block_lifecycle_unpin(port);
}

static os_result acquire_raw_op_impl(os_block h,
                                     bool allow_isr,
                                     bool cancel_on_close,
                                     os_block_port **out_port,
                                     uint32_t *out_abort_seq)
{
  os_typed_dev_sync *sync = NULL;
  os_block_port *port;
  block_sync_priv *priv;
  irqstate_t flags;

  *out_port = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_block_registry, h.v, OS_DOMAIN_STORAGE,
                                 allow_isr, cancel_on_close, out_abort_seq,
                                 &sync));
  port = port_from_sync(sync);
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (priv->owner_mode != (uint8_t)BLOCK_OWNER_TYPED ||
      !is_port_ready_locked(port))
    {
      os_typed_waiter *wake =
        os_typed_session_leave_op_locked(&priv->sync.session);
      bool resetting =
        os_typed_session_is_resetting_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      return block_res((cancel_on_close && resetting) ? OS_CANCELLED
                                                      : OS_NOT_FOUND);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  *out_port = port;
  return OS_RESULT_OK;
}

static os_result acquire_vfs_op(os_block_port *port, uint32_t *out_abort_seq)
{
  block_sync_priv *priv;
  irqstate_t flags;

  if (!port_is_initialized(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!is_port_ready_locked(port) ||
      priv->owner_mode != (uint8_t)BLOCK_OWNER_VFS ||
      port->vfs_open_refs == 0u ||
      !os_typed_session_try_enter_op_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return block_res(OS_UNAVAILABLE);
    }
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = priv->sync.session.abort_seq;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return OS_RESULT_OK;
}

static inline void release_session_op(os_block_port *port)
{
  os_typed_session_release_op(&port_priv(port)->sync.session);
}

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

static os_result acquire_block_io(os_block_port *port,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  block_sync_priv *priv = port_priv(port);

  return os_typed_fifo_gate_acquire(&priv->io_gate,
                                    &priv->sync.session.lock,
                                    0u,
                                    start_abort_seq,
                                    deadline,
                                    OS_DOMAIN_STORAGE,
                                    block_io_gate_check_locked);
}

static inline void release_block_io(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);
  os_typed_fifo_gate_release(&priv->io_gate, &priv->sync.session.lock);
}

static bool block_try_pin_backend_abort_locked(os_block_port *port,
                                               bool allow_concurrent)
{
  block_sync_priv *priv = port_priv(port);

  if (!port->io_in_backend || port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->abort == NULL)
    {
      return false;
    }

  if (!allow_concurrent && !os_typed_drain_is_idle_locked(&priv->abort_ref))
    {
      return false;
    }

  return os_typed_drain_try_enter_locked(&priv->abort_ref);
}

static void block_run_backend_abort(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);

  port->hw->ops->abort(port->hw);
  os_typed_drain_leave(&priv->abort_ref, &priv->sync.session.lock);
}

static void block_abort_io_and_backend(os_block_port *port,
                                       bool allow_concurrent_abort)
{
  block_sync_priv *priv = port_priv(port);
  os_typed_waiter *wake;
  bool abort_backend;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wake = os_typed_fifo_gate_abort_all_locked(&priv->io_gate,
                                             OS_TYPED_WAIT_CANCELLED);
  abort_backend = block_try_pin_backend_abort_locked(port,
                                                     allow_concurrent_abort);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  if (abort_backend)
    {
      block_run_backend_abort(port);
    }
}

static bool block_enter_backend_io(os_block_port *port,
                                   uint32_t start_abort_seq)
{
  block_sync_priv *priv = port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_block_io(port);
      return false;
    }

  port->io_in_backend = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return true;
}

static os_result finish_backend_io_and_release(os_block_port *port,
                                               uint32_t start_abort_seq,
                                               os_result res,
                                               bool fail_ok_if_aborted)
{
  block_sync_priv *priv = port_priv(port);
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

  /* [EXP-04] Drain all racing hw->ops->abort() calls before clear_abort(). */
  os_typed_drain_wait_locked(&priv->abort_ref,
                             &priv->sync.session.lock,
                             &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (port->hw != NULL && port->hw->ops->clear_abort != NULL)
    {
      port->hw->ops->clear_abort(port->hw);
    }

  release_block_io(port);
  return block_norm_res(res);
}

/* =========================================================================
 * Live media query, open/check helpers & unified block_run_io()
 * ========================================================================= */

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

  /* [EXP-01] Probe media before get_info so card-swap invalidates geometry. */
  if (port->hw->ops->probe_media != NULL)
    {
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

static os_result open_backend_checked(os_block_port *port,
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
  close_backend_if_needed(port);
  return res;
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = check_owner_active_locked(port, is_vfs);
  if (res.code == OS_OK && port->media_stale)
    {
      res = block_res(OS_MEDIA_CHANGED);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  OS_TRY(res);

  res = query_live_info(port, allow_bus_xfer, deadline, out_info,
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
  res = check_owner_active_locked(port, is_vfs);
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

static os_result block_run_live_probe_io(os_block_port *port,
                                         uint32_t start_abort_seq,
                                         os_deadline gate_deadline,
                                         os_deadline probe_deadline,
                                         bool fail_ok_if_aborted,
                                         os_block_info *out_info,
                                         bool *out_present,
                                         bool *out_read_only,
                                         uint32_t *out_media_gen)
{
  os_result res;

  OS_TRY(acquire_block_io(port, start_abort_seq, gate_deadline));
  if (!block_enter_backend_io(port, start_abort_seq))
    {
      return block_res(OS_CANCELLED);
    }

  res = query_live_info(port, true, probe_deadline, out_info,
                        out_present, out_read_only, out_media_gen);
  return finish_backend_io_and_release(port, start_abort_seq, res,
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

static os_result block_run_io(os_block_port *port, const block_io_req *req)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  bool read_only = false;
  bool probe_only;
  irqstate_t flags;
  os_result res;

  /* Stage 1: zero-HW lock-only fast screening via cached session attributes */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = check_owner_active_locked(port, req->is_vfs);
  if (res.code == OS_OK && port->media_stale)
    {
      res = block_res(OS_MEDIA_CHANGED);
    }
  if (res.code == OS_OK && req->kind == BLOCK_IO_SYNC &&
      req->skip_if_readonly && port->session_read_only)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return OS_RESULT_OK;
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

  OS_TRY(acquire_block_io(port, req->start_abort_seq, req->deadline));

  /* Stage 2: 0-sector VFS probes & sync-without-op run a live bus check
   * bracketed in io_in_backend + finish_backend_io_and_release ([R2-03]).
   */
  probe_only = ((req->kind == BLOCK_IO_READ || req->kind == BLOCK_IO_WRITE) &&
                req->sector_count == 0u) ||
               (req->kind == BLOCK_IO_SYNC && port->hw->ops->sync == NULL);
  if (probe_only)
    {
      if (!block_enter_backend_io(port, req->start_abort_seq))
        {
          return block_res(OS_CANCELLED);
        }
      res = check_session_media_and_info(port, req->is_vfs, true,
                                         req->deadline, &info, &read_only);
      if (res.code == OS_OK && req->kind != BLOCK_IO_SYNC)
        {
          res = validate_io_geometry(req, info.sector_count, info.sector_bytes,
                                     read_only, false, false);
        }
      return finish_backend_io_and_release(port, req->start_abort_seq,
                                           res, true);
    }

  res = check_session_media_and_info(port, req->is_vfs, false,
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
      release_block_io(port);
      return res;
    }

  if (req->kind == BLOCK_IO_SYNC && req->skip_if_readonly && read_only)
    {
      bool aborted;
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      aborted = os_typed_session_is_aborted_locked(&priv->sync.session,
                                                   req->start_abort_seq);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_block_io(port);
      return aborted ? block_res(OS_CANCELLED) : OS_RESULT_OK;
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

  res = finish_backend_io_and_release(port, req->start_abort_seq, res, false);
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

static os_result block_open_initial_session(os_block_port *port,
                                            bool is_vfs,
                                            uint32_t *out_handle_u32)
{
  block_sync_priv *priv = port_priv(port);
  os_block_info info;
  uint32_t handle_u32 = 0u;
  uint32_t media_gen = 0u;
  irqstate_t flags;
  os_result res;

  res = os_typed_reg_begin_open(&g_block_registry, &priv->sync,
                                OS_DOMAIN_STORAGE, &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? block_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->owner_mode = is_vfs ? (uint8_t)BLOCK_OWNER_VFS
                            : (uint8_t)BLOCK_OWNER_TYPED;
  priv->vfs_handle_u32 = is_vfs ? handle_u32 : 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
  clear_session_info_locked(port);
  os_typed_fifo_gate_init(&priv->io_gate);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = open_backend_checked(port, OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                             &info, &media_gen);
  if (res.code != OS_OK)
    {
      goto fail_abort;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = block_res(OS_UNAVAILABLE);
      goto fail_close_backend;
    }
  if (port->media_stale)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = block_res(OS_MEDIA_CHANGED);
      goto fail_close_backend;
    }

  bind_session_info_locked(port, &info, media_gen);
  if (is_vfs)
    {
      port->vfs_open_refs = 1u;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      res = block_res(OS_UNAVAILABLE);
      goto fail_close_backend;
    }

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = handle_u32;
    }
  return OS_RESULT_OK;

fail_close_backend:
  close_backend_if_needed(port);
fail_abort:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  clear_session_info_locked(port);
  port->vfs_open_refs = 0u;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  priv->vfs_handle_u32 = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

/* =========================================================================
 * Two-pass family reset & backend registration
 * ========================================================================= */

static void block_destroy_sync_primitives(block_sync_priv *priv)
{
  os_typed_watcher_list_destroy(&priv->media_watchers);
  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_pi_lock_destroy(&priv->lifecycle_lock);
  os_typed_fifo_gate_init(&priv->io_gate);
  os_typed_drain_init(&priv->lifecycle_ref);
  os_typed_drain_init(&priv->abort_ref);
  os_typed_session_destroy(&priv->sync.session);
}

static void block_teardown_port(os_block_port *port)
{
  block_sync_priv *priv = port_priv(port);
  os_block_backend *hw = NULL;
  bool was_open;
  irqstate_t flags;

  if (!port_is_initialized(port))
    {
      return;
    }

  os_block_vfs_unregister(port);
  block_abort_io_and_backend(port, false);
  os_typed_session_wait_quiesce_force(&priv->sync.session);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  for (;;)
    {
      if (!os_typed_drain_is_idle_locked(&priv->abort_ref))
        {
          os_typed_drain_wait_locked(&priv->abort_ref,
                                     &priv->sync.session.lock, &flags);
          continue;
        }
      if (priv->media_watchers.active_dispatches > 0u ||
          priv->media_watchers.head != NULL)
        {
          os_typed_watcher_list_drain_all_locked(&priv->media_watchers,
                                                 &priv->sync.session.lock,
                                                 &flags);
          continue;
        }
      if (os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          os_typed_listener_slot_wait_destroy_ready_locked(
            &priv->listener_slot, &priv->sync.session.lock, &flags);
          continue;
        }
      if (!os_typed_drain_is_idle_locked(&priv->lifecycle_ref))
        {
          os_typed_drain_wait_locked(&priv->lifecycle_ref,
                                     &priv->sync.session.lock, &flags);
          continue;
        }
      break;
    }

  was_open = (priv->owner_mode == (uint8_t)BLOCK_OWNER_TYPED ||
              priv->owner_mode == (uint8_t)BLOCK_OWNER_VFS);
  hw = port->hw;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  priv->vfs_handle_u32 = 0u;
  port->vfs_open_refs = 0u;
  port_set_initialized(port, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (was_open && hw != NULL && hw->ops != NULL && hw->ops->close != NULL)
    {
      hw->ops->close(hw);
    }

  /* Cover a VFS registration that completed under lifecycle_ref mid-reset. */
  os_block_vfs_unregister(port);

  /* Preserve atomic initialized (already release-stored false) and
   * sync_storage (session.lock may still be touched by racing callers).
   * Execute strictly before block_destroy_sync_primitives() clears
   * session.slot = 0u under session.lock so concurrent
   * os_block_backend_register() during VFS-register rollback cannot win
   * re-registration until this zeroing completes (strict happens-before).
   */
  memset(port, 0, offsetof(struct os_block_port, initialized));
  block_destroy_sync_primitives(priv);
}

static os_typed_waiter *block_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_block_port *port = port_from_sync(sync);
  block_sync_priv *priv = port_priv(port);

  port->listener = NULL;
  port->listener_mask = 0u;
  return os_typed_fifo_gate_abort_all_locked(&priv->io_gate,
                                             OS_TYPED_WAIT_CANCELLED);
}

static void block_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_block_port *port = port_from_sync(sync);
  block_sync_priv *priv = port_priv(port);
  bool is_last = (sync->reg_node.next == NULL);
  irqstate_t flags;

  if (port_is_initialized(port))
    {
      bool abort_backend;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      abort_backend = port_is_initialized(port) &&
                      block_try_pin_backend_abort_locked(port, true);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (abort_backend)
        {
          block_run_backend_abort(port);
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port_is_initialized(port))
        {
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->sync.session.lock,
                                              &flags);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  /* [W4-BLK-P1-1] Stop automount strictly AFTER Pass 1a marked every port
   * _force_reset=true and Pass 1b aborted in-flight backend I/O, preventing
   * concurrent os_block_automount_start() from spawning zombie workers.
   */
  if (is_last)
    {
      __atomic_fetch_add(&g_block_reset_am_seq, 1u, __ATOMIC_RELAXED);
      os_block_automount_reset();
    }
}

static void block_reset_pass2(os_typed_dev_sync *sync)
{
  block_teardown_port(port_from_sync(sync));
}

void os_block_family_reset(void)
{
  uint32_t am_seq;

  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  am_seq = __atomic_load_n(&g_block_reset_am_seq, __ATOMIC_RELAXED);
  os_typed_reg_reset_two_pass(&g_block_registry,
                              block_reset_pass1_locked,
                              block_reset_pass1_drain,
                              block_reset_pass2);

  if (__atomic_load_n(&g_block_reset_am_seq, __ATOMIC_RELAXED) == am_seq)
    {
      os_block_automount_reset();
    }

  block_run_reset_hooks();
}

static bool block_reg_unlink_node(os_typed_reg_node *target)
{
  irqstate_t rflags = spin_lock_irqsave(&g_block_registry.lock);
  os_typed_reg_node **pp;

  if (g_block_registry.resetting)
    {
      spin_unlock_irqrestore(&g_block_registry.lock, rflags);
      return false;
    }

  pp = &g_block_registry.head;
  while (*pp != NULL)
    {
      if (*pp == target)
        {
          os_typed_dev_sync *sync =
            OS_CONTAINER_OF(target, os_typed_dev_sync, reg_node);
          irqstate_t sflags = spin_lock_irqsave(&sync->session.lock);

          *pp = target->next;
          target->next = NULL;
          target->slot = 0u;
          os_typed_session_mark_force_reset_locked(&sync->session);
          spin_unlock_irqrestore(&sync->session.lock, sflags);
          spin_unlock_irqrestore(&g_block_registry.lock, rflags);
          return true;
        }
      pp = &(*pp)->next;
    }

  spin_unlock_irqrestore(&g_block_registry.lock, rflags);
  return false;
}

static bool block_node_in_reg_locked(const os_typed_reg_node *target)
{
  const os_typed_reg_node *cur;

  for (cur = g_block_registry.head; cur != NULL; cur = cur->next)
    {
      if (cur == target)
        {
          return true;
        }
    }
  return false;
}

os_block_port *os_block_backend_register(const os_device_desc *dev,
                                         os_block_backend *hw)
{
  os_block_port *port;
  const os_block_family_config_t *fcfg;
  block_sync_priv *priv;
  os_typed_pi_lock pre_lifecycle_lock;
  uint16_t slot;
  bool has_vfs;
  irqstate_t rflags;
  irqstate_t sflags;

  if (os_typed_in_bad_thread_context() ||
      dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_BLOCK || hw == NULL || hw->ops == NULL ||
      hw->ops->open == NULL || hw->ops->probe_media == NULL ||
      hw->ops->get_info == NULL || hw->ops->read == NULL ||
      hw->ops->write == NULL)
    {
      return NULL;
    }

  fcfg = (const os_block_family_config_t *)(uintptr_t)dev->family_config;
  if (!is_valid_vfs_path(fcfg->vfs_path) ||
      fcfg->max_hz == 0u ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode != fcfg->dma.tx_mode ||
      (fcfg->bounce_bytes % 512u) != 0u ||
      (fcfg->bounce_bytes > 0u) != (fcfg->bounce_buf != NULL))
    {
      return NULL;
    }
#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA)
    {
      return NULL;
    }
#endif

  if (os_typed_pi_lock_init(&pre_lifecycle_lock).code != OS_OK)
    {
      return NULL;
    }

  port = &((os_block_dev *)(uintptr_t)dev->runtime)->port;
  priv = port_priv(port);

  /* [W4-BLK-P2-2] Serialize init, registry insert & initialized publish under
   * g_block_registry.lock -> session.lock BEFORE exposing VFS inode.
   */
  rflags = spin_lock_irqsave(&g_block_registry.lock);
  if (g_block_registry.resetting || port_is_initialized(port) ||
      g_block_registry.next_slot == UINT16_MAX ||
      block_node_in_reg_locked(&priv->sync.reg_node))
    {
      spin_unlock_irqrestore(&g_block_registry.lock, rflags);
      os_typed_pi_lock_destroy(&pre_lifecycle_lock);
      return NULL;
    }

  slot = (uint16_t)(g_block_registry.next_slot + 1u);
  if (priv->lock_inited != BLOCK_SYNC_LOCK_MAGIC)
    {
      (void)os_typed_session_init(&priv->sync.session, slot);
      priv->lock_inited = BLOCK_SYNC_LOCK_MAGIC;
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
    }
  else
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_block_registry.lock, rflags);
          os_typed_pi_lock_destroy(&pre_lifecycle_lock);
          return NULL;
        }
      os_typed_session_reinit_locked(&priv->sync.session, slot);
    }

  memset(port, 0, offsetof(struct os_block_port, initialized));
  priv->lifecycle_lock = pre_lifecycle_lock;
  (void)os_typed_listener_slot_init(&priv->listener_slot);
  os_typed_drain_init(&priv->lifecycle_ref);
  os_typed_drain_init(&priv->abort_ref);
  os_typed_fifo_gate_init(&priv->io_gate);
  os_typed_watcher_list_init(&priv->media_watchers);
  priv->vfs_handle_u32 = 0u;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  port->dev = dev;
  port->hw = hw;
  port->config = *fcfg;

  has_vfs = (port->config.vfs_path != NULL &&
             port->config.vfs_path[0] != '\0');
  if (has_vfs)
    {
      (void)os_typed_drain_try_enter_locked(&priv->lifecycle_ref);
    }

  g_block_registry.next_slot = slot;
  priv->sync.reg_node.slot = slot;
  priv->sync.reg_node.next = g_block_registry.head;
  g_block_registry.head = &priv->sync.reg_node;

  port_set_initialized(port, true);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_block_registry.lock, rflags);

  if (has_vfs)
    {
      int rc = os_block_vfs_register(port);
      if (rc != 0)
        {
          bool owned = block_reg_unlink_node(&priv->sync.reg_node);
          block_lifecycle_unpin(port);
          if (owned)
            {
              block_teardown_port(port);
            }
          return NULL;
        }

      {
        bool resetting;
        sflags = spin_lock_irqsave(&priv->sync.session.lock);
        resetting = os_typed_session_is_resetting_locked(&priv->sync.session);
        spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
        if (resetting)
          {
            os_block_vfs_unregister(port);
            block_lifecycle_unpin(port);
            return NULL;
          }
      }
      block_lifecycle_unpin(port);
    }

  return port;
}

void os_block_backend_notify_event(os_block_port *port, uint32_t events)
{
  block_sync_priv *priv;
  os_block_listener *cb = NULL;
  uint32_t matched = 0u;
  os_typed_watcher_cursor media_cursor;
  bool has_media_batch = false;
  irqstate_t flags;

  if (events == 0u || !port_is_initialized(port))
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port_is_initialized(port))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  if ((events & (OS_BLOCK_EV_MEDIA_REMOVED | OS_BLOCK_EV_MEDIA_INSERTED)) != 0u &&
      os_typed_session_is_isr_live_locked(&priv->sync.session))
    {
      port->media_stale = true;
    }

  if ((events & OS_BLOCK_EV_IO_ERROR) != 0u &&
      (priv->owner_mode == (uint8_t)BLOCK_OWNER_TYPED ||
       priv->owner_mode == (uint8_t)BLOCK_OWNER_VFS) &&
      os_typed_session_state_locked(&priv->sync.session) == OS_TYPED_SESS_OPEN)
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
    }

  if (priv->owner_mode == (uint8_t)BLOCK_OWNER_TYPED &&
      os_typed_session_is_active_locked(&priv->sync.session) &&
      port->listener != NULL && port->listener->on_event != NULL)
    {
      matched = events & port->listener_mask;
      if (matched != 0u &&
          os_typed_listener_slot_enter_locked(&priv->listener_slot))
        {
          cb = port->listener;
        }
    }

  if (!os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      has_media_batch = os_typed_watcher_cursor_begin_locked(
                          &priv->media_watchers, &media_cursor, events);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (cb != NULL)
    {
      cb->on_event(cb, matched);
      os_typed_listener_slot_leave(&priv->listener_slot,
                                   &priv->sync.session.lock);
    }

  while (has_media_batch)
    {
      uint32_t i;
      for (i = 0u; i < media_cursor.count; i++)
        {
          os_block_listener *l =
            OS_CONTAINER_OF(media_cursor.batch[i], os_block_listener, node);
          if (l->on_event != NULL)
            {
              l->on_event(l, media_cursor.hits[i]);
            }
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (!port_is_initialized(port) ||
          os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          os_typed_watcher_cursor_end_unlock(&priv->media_watchers,
                                             &media_cursor,
                                             &priv->sync.session.lock, flags);
          break;
        }

      has_media_batch = os_typed_watcher_cursor_next_unlock(
                          &priv->media_watchers, &media_cursor,
                          &priv->sync.session.lock, flags);
    }
}

/* =========================================================================
 * Internal VFS session & I/O channel primitives (for block_vfs.c)
 * ========================================================================= */

os_result os_block_vfs_check_ready(const os_block_port *port)
{
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  return is_port_ready(port) ? OS_RESULT_OK : block_res(OS_UNAVAILABLE);
}

os_result os_block_vfs_open_session(os_block_port *port)
{
  block_sync_priv *priv;
  uint32_t abort_seq = 0u;
  bool is_secondary = false;
  irqstate_t flags;
  os_result res;

  OS_TRY(os_block_vfs_check_ready(port));
  OS_TRY(block_lifecycle_enter(port, OS_DEADLINE_INFINITE, false));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!is_port_ready_locked(port))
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

  /* Secondary VFS open (e.g. second partition): verify live media generation */
  res = acquire_block_io(port, abort_seq,
                         OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS));
  if (res.code == OS_OK)
    {
      if (!block_enter_backend_io(port, abort_seq))
        {
          res = block_res(OS_CANCELLED);
        }
      else
        {
          res = check_session_media_and_info(
                  port, true, true, OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                  NULL, NULL);
          res = finish_backend_io_and_release(port, abort_seq, res, true);
        }
    }
  release_session_op(port);
  if (res.code != OS_OK)
    {
      block_lifecycle_leave(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!is_port_ready_locked(port) ||
      check_owner_active_locked(port, true).code != OS_OK)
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

os_result os_block_vfs_close_session(os_block_port *port)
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
  if (!port_is_initialized(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  /* Force-enter lifecycle_lock: VFS close must remain uninterruptible. */
  OS_TRY(block_lifecycle_enter(port, OS_DEADLINE_INFINITE, true));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!is_port_ready_locked(port))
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

  if (!port->media_stale && !port->session_read_only &&
      port->hw->ops->sync != NULL &&
      os_typed_session_try_enter_op_locked(&priv->sync.session))
    {
      should_sync = true;
      abort_seq = priv->sync.session.abort_seq;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Best-effort serialized sync before final VFS unmount */
  if (should_sync)
    {
      block_io_req sreq;
      memset(&sreq, 0, sizeof(sreq));
      sreq.kind = BLOCK_IO_SYNC;
      sreq.is_vfs = true;
      sreq.skip_if_readonly = true;
      sreq.start_abort_seq = abort_seq;
      sreq.deadline = OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS);
      (void)block_run_io(port, &sreq);
      release_session_op(port);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_session_begin_close_locked(&priv->sync.session,
                                            priv->vfs_handle_u32,
                                            OS_DOMAIN_STORAGE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (res.code != OS_OK)
    {
      /* family_reset raced in and latched _force_reset; Pass 2 closes hw. */
      block_lifecycle_leave(port);
      return block_res(OS_UNAVAILABLE);
    }

  block_abort_io_and_backend(port, true);

  /* Uninterruptible quiesce of all active VFS ops (survives -ECANCELED/OOM). */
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

  close_backend_if_needed(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->vfs_open_refs = 0u;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  priv->vfs_handle_u32 = 0u;
  clear_session_info_locked(port);
  os_typed_fifo_gate_init(&priv->io_gate);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_finish_close(&priv->sync.session);
  block_lifecycle_leave(port);
  return OS_RESULT_OK;
}

static os_result block_vfs_exec_io(os_block_port *port, block_io_req *req)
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

  OS_TRY(acquire_vfs_op(port, &req->start_abort_seq));
  req->is_vfs = true;
  req->deadline = OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS);
  res = block_run_io(port, req);
  release_session_op(port);
  return res;
}

os_result os_block_vfs_read_sectors(os_block_port *port,
                                    uint64_t start_lba,
                                    uint8_t *buf,
                                    uint32_t sector_count)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_READ;
  req.start_lba = start_lba;
  req.sector_count = (uint64_t)sector_count;
  req.rx_buf = buf;
  return block_vfs_exec_io(port, &req);
}

os_result os_block_vfs_write_sectors(os_block_port *port,
                                     uint64_t start_lba,
                                     const uint8_t *buf,
                                     uint32_t sector_count)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_WRITE;
  req.start_lba = start_lba;
  req.sector_count = (uint64_t)sector_count;
  req.tx_buf = buf;
  return block_vfs_exec_io(port, &req);
}

os_result os_block_vfs_sync_session(os_block_port *port)
{
  block_io_req req;
  memset(&req, 0, sizeof(req));
  req.kind = BLOCK_IO_SYNC;
  return block_vfs_exec_io(port, &req);
}

static os_result vfs_probe_geometry_transient(os_block_port *port,
                                              os_block_info *out_info,
                                              bool *out_available,
                                              bool *out_writeenabled)
{
  block_sync_priv *priv = port_priv(port);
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

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->open(port->hw, OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                            &media_gen);
  if (res.code == OS_OK)
    {
      if (media_gen == 0u)
        {
          close_backend_if_needed(port);
          res = block_res(OS_IO_ERROR);
        }
      else
        {
          res = query_live_info(port, false,
                                OS_DEADLINE_MS(OS_BLOCK_OPEN_TIMEOUT_MS),
                                &info, &present, &read_only, &cur_gen);
          close_backend_if_needed(port);
        }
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
                                      bool *out_writeenabled)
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

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out_info == NULL || out_available == NULL ||
      out_mediachanged == NULL || out_writeenabled == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  memset(out_info, 0, sizeof(*out_info));
  *out_available = false;
  *out_mediachanged = false;
  *out_writeenabled = false;

  OS_TRY(os_block_vfs_check_ready(port));
  OS_TRY(block_lifecycle_enter(port, OS_DEADLINE_INFINITE, false));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!is_port_ready_locked(port))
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

  /* [D-3] Parked-state transient open -> query_live_info -> close */
  if (!has_vfs_session)
    {
      res = vfs_probe_geometry_transient(port, out_info, out_available,
                                         out_writeenabled);
      block_lifecycle_leave(port);
      return res;
    }

  memset(&info, 0, sizeof(info));
  res = block_run_live_probe_io(port, abort_seq,
                                OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                                OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
                                false, &info, &present, &read_only, &cur_gen);
  release_session_op(port);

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
 * Device-to-port resolution
 * ========================================================================= */

static os_result resolve_device_to_port(const os_device_desc *dev,
                                        bool require_ready,
                                        os_block_port **out_port)
{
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

  port = &((os_block_dev *)(uintptr_t)dev->runtime)->port;
  if (require_ready ? !is_port_ready(port) : !port_is_initialized(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

os_result os_block_resolve_port_by_alias(const os_block_alias *alias,
                                         bool require_ready,
                                         os_block_port **out_port)
{
  const os_device_desc *dev = NULL;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || out_port == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_BLOCK, OS_DOMAIN_STORAGE,
                                        &dev));
  return resolve_device_to_port(dev, require_ready, out_port);
}

os_result os_block_resolve_port_by_path(const char *path,
                                        bool require_ready,
                                        os_block_port **out_port)
{
  const os_device_desc *dev = NULL;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out_port == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_BLOCK,
                                       OS_DOMAIN_STORAGE, &dev));
  return resolve_device_to_port(dev, require_ready, out_port);
}

/* =========================================================================
 * Public typed block family API
 * ========================================================================= */

os_result os_block_open_device(const struct os_device_desc *dev, os_block *out)
{
  os_block_port *port = NULL;
  uint32_t handle_u32 = 0u;
  os_result res;

  if (out != NULL)
    {
      *out = OS_BLOCK_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(resolve_device_to_port(dev, true, &port));
  res = block_open_initial_session(port, false, &handle_u32);
  if (res.code == OS_OK)
    {
      out->v = handle_u32;
    }
  return res;
}

os_result os_block_open(const os_block_alias *alias, os_block *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_BLOCK_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_BLOCK, OS_DOMAIN_STORAGE,
                                        &dev));
  return os_block_open_device(dev, out);
}

os_result os_block_open_path(const char *path, os_block *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_BLOCK_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_BLOCK,
                                       OS_DOMAIN_STORAGE, &dev));
  return os_block_open_device(dev, out);
}

static os_result block_raw_close_guard_locked(os_typed_dev_sync *sync)
{
  os_block_port *port = port_from_sync(sync);
  block_sync_priv *priv = port_priv(port);

  if (!port_is_initialized(port) ||
      priv->owner_mode != (uint8_t)BLOCK_OWNER_TYPED)
    {
      return block_res(OS_NOT_FOUND);
    }

  return os_typed_drain_try_enter_locked(&priv->lifecycle_ref)
           ? OS_RESULT_OK
           : block_res(OS_BUSY);
}

os_result os_block_close(os_block blk, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_block_port *port;
  block_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_block_registry, blk.v, OS_DOMAIN_STORAGE,
                                  block_raw_close_guard_locked, &sync));
  port = port_from_sync(sync);
  priv = port_priv(port);

  block_abort_io_and_backend(port, true);

  res = os_typed_session_wait_quiesce_keep_close(&priv->sync.session,
                                                 deadline, OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      os_typed_session_cancel_close(&priv->sync.session);
      block_lifecycle_unpin(port);
      return block_res(res.code);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_drain_wait_deadline_locked(&priv->abort_ref,
                                            &priv->sync.session.lock, &flags,
                                            deadline, OS_DOMAIN_STORAGE);
  if (res.code == OS_OK &&
      !os_typed_listener_slot_is_idle_locked(&priv->listener_slot))
    {
      res = os_typed_listener_slot_wait_quiesce_locked(
              &priv->listener_slot, &priv->sync.session.lock, &flags,
              deadline, OS_DOMAIN_STORAGE);
    }
  if (res.code != OS_OK)
    {
      os_typed_waiter *wake =
        os_typed_session_cancel_close_locked(&priv->sync.session);
      os_typed_waiter *pin_wake =
        os_typed_drain_leave_locked(&priv->lifecycle_ref);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      os_typed_drain_post(pin_wake);
      return block_res(res.code);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  close_backend_if_needed(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  clear_session_info_locked(port);
  os_typed_fifo_gate_init(&priv->io_gate);
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_finish_close(&priv->sync.session);
  block_lifecycle_unpin(port);
  return OS_RESULT_OK;
}

os_result os_block_abort(os_block blk)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  os_typed_waiter *wake;
  bool abort_backend;
  irqstate_t flags;

  OS_TRY(acquire_raw_op_impl(blk, true, false, &port, NULL));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_is_active_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_session_op(port);
      return block_res(OS_NOT_FOUND);
    }
  priv->sync.session.abort_seq++;
  wake = os_typed_fifo_gate_abort_all_locked(&priv->io_gate,
                                             OS_TYPED_WAIT_CANCELLED);
  abort_backend = block_try_pin_backend_abort_locked(port, true);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  if (abort_backend)
    {
      block_run_backend_abort(port);
    }

  release_session_op(port);
  return OS_RESULT_OK;
}

static os_typed_listener_slot *block_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  os_block_port *port = port_from_sync(sync);
  block_sync_priv *priv = port_priv(port);

  if (!port_is_initialized(port) ||
      priv->owner_mode != (uint8_t)BLOCK_OWNER_TYPED)
    {
      return NULL;
    }

  port->listener = NULL;
  port->listener_mask = 0u;
  return &priv->listener_slot;
}

os_result os_block_set_listener(os_block blk,
                                os_block_listener *listener,
                                uint32_t event_mask)
{
  os_block_port *port = NULL;
  block_sync_priv *priv;
  bool is_clear = (listener == NULL || event_mask == 0u);
  irqstate_t flags = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if ((listener != NULL && listener->on_event == NULL) ||
      (event_mask & ~(uint32_t)OS_BLOCK_EV_ALL) != 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_raw_op_impl(blk, false, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return is_clear ? os_typed_reg_drain_listener_on_teardown(
                          &g_block_registry, blk.v, OS_DOMAIN_STORAGE,
                          block_detach_listener_locked)
                      : res;
    }
  priv = port_priv(port);

  res = os_typed_listener_slot_lock_update(&priv->listener_slot,
                                           &priv->sync.session.lock,
                                           OS_DOMAIN_STORAGE, &flags);
  if (res.code != OS_OK)
    {
      release_session_op(port);
      return res;
    }

  if (os_typed_session_is_active_locked(&priv->sync.session) || is_clear)
    {
      port->listener = NULL;
      port->listener_mask = 0u;
      os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                          &priv->sync.session.lock, &flags);
    }

  if (os_typed_session_is_active_locked(&priv->sync.session))
    {
      port->listener = is_clear ? NULL : listener;
      port->listener_mask = is_clear ? 0u : event_mask;
      res = OS_RESULT_OK;
    }
  else
    {
      res = block_res(
        os_typed_session_is_resetting_locked(&priv->sync.session)
          ? OS_UNAVAILABLE
          : OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->sync.session.lock, flags);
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
  OS_TRY(acquire_raw_op_impl(blk, true, false, &port, NULL));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->read_sectors     = port->read_sectors;
  out->write_sectors    = port->write_sectors;
  out->trim_sectors     = port->trim_sectors;
  out->error_count      = port->error_count;
  out->media_generation = port->bound_media_gen;
  out->open             = priv->owner_mode == (uint8_t)BLOCK_OWNER_TYPED &&
                          os_typed_session_is_active_locked(&priv->sync.session);
  out->media_stale      = port->media_stale;
  out->read_only        = port->session_read_only;
  out->vfs_mounted      = (port->vfs_open_refs > 0u);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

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
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op_impl(blk, false, false, &port, &start_abort_seq));
  priv = port_priv(port);
  res = block_run_live_probe_io(port, start_abort_seq,
                                OS_DEADLINE_INFINITE,
                                OS_DEADLINE_MS(OS_BLOCK_VFS_IO_TIMEOUT_MS),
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
  release_session_op(port);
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
  if ((req->kind == BLOCK_IO_READ && (req->rx_buf == NULL || req->sector_count == 0u)) ||
      (req->kind == BLOCK_IO_WRITE && (req->tx_buf == NULL || req->sector_count == 0u)) ||
      (req->kind == BLOCK_IO_TRIM && req->sector_count == 0u))
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_raw_op_impl(blk, false, false, &port, &req->start_abort_seq));
  req->is_vfs = false;
  res = block_run_io(port, req);
  release_session_op(port);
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

/* =========================================================================
 * Device-level media hot-plug watch & platform-order port discovery
 * ========================================================================= */

static os_result query_port_presence_pinned(os_block_port *port,
                                            bool *out_present)
{
  bool present = false;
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

  if (port->hw->ops->probe_media != NULL)
    {
      bool ro = false;
      uint32_t gen = 0u;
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

os_result os_block_query_port_presence(os_block_port *port, bool *out_present)
{
  os_result res;

  if (out_present == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  *out_present = false;
  OS_TRY(block_lifecycle_pin(port, true));
  res = query_port_presence_pinned(port, out_present);
  block_lifecycle_unpin(port);
  return res;
}

os_result os_block_query_automount_eligible(os_block_port *port,
                                            const char **out_vfs_path)
{
  os_block_info info;
  const char *vpath;
  os_result res;

  if (out_vfs_path != NULL)
    {
      *out_vfs_path = "";
    }

  OS_TRY(block_lifecycle_pin(port, true));
  vpath = port->config.vfs_path;
  if (!os_block_port_is_vfs_registered(port) ||
      vpath == NULL || vpath[0] == '\0')
    {
      block_lifecycle_unpin(port);
      return block_res(OS_UNSUPPORTED);
    }

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  block_lifecycle_unpin(port);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if ((info.flags & OS_BLOCK_FLAG_REMOVABLE) == 0u)
    {
      return block_res(OS_UNSUPPORTED);
    }

  if (out_vfs_path != NULL)
    {
      *out_vfs_path = vpath;
    }
  return OS_RESULT_OK;
}

static os_result fill_media_state_pinned(os_block_port *port,
                                         os_block_media_state *out)
{
  block_sync_priv *priv = port_priv(port);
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
  if (!is_port_ready(port))
    {
      return block_res(OS_UNAVAILABLE);
    }
  if (listener == NULL || listener->on_event == NULL ||
      (event_mask & ~(uint32_t)OS_BLOCK_EV_ALL) != 0u)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);

  /* Install watcher before sampling initial state so no hot-plug edge drops. */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!is_port_ready_locked(port))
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
      res = fill_media_state_pinned(port, out_initial_state);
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
  if (!port_is_initialized(port))
    {
      return block_res(OS_UNAVAILABLE);
    }
  if (listener == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port_is_initialized(port))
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

  /* During teardown/reset, drain_all_locked ensures any in-flight callback for
   * an already-unlinked watcher finishes before caller's listener leaves scope.
   */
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

static os_block_port *block_enum_automount_ports(uint32_t target_index,
                                                 bool want_port,
                                                 uint32_t *out_count)
{
  uint32_t dev_count = os_platform_device_count();
  uint32_t seen = 0u;
  uint32_t i;

  /* Pure deterministic platform DTB order — no hardcoded board alias names. */
  for (i = 0u; i < dev_count; i++)
    {
      const os_device_desc *d = os_platform_device_at(i);
      if (d != NULL && d->family == OS_FAMILY_BLOCK &&
          d->state == OS_DEVICE_STATE_READY && d->runtime != NULL)
        {
          os_block_port *port = &((os_block_dev *)(uintptr_t)d->runtime)->port;
          if (os_block_query_automount_eligible(port, NULL).code == OS_OK)
            {
              if (want_port && seen == target_index)
                {
                  return port;
                }
              seen++;
            }
        }
    }

  if (out_count != NULL)
    {
      *out_count = seen;
    }
  return NULL;
}

uint32_t os_block_count_automount_ports(void)
{
  uint32_t count = 0u;
  (void)block_enum_automount_ports(0u, false, &count);
  return count;
}

os_block_port *os_block_get_automount_port_at(uint32_t index)
{
  return block_enum_automount_ports(index, true, NULL);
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
                                      uint32_t event_mask)
{
  os_block_port *port = NULL;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  OS_TRY(resolve_device_to_port(dev, true, &port));
  return os_block_watch_media_port(port, listener, event_mask, NULL);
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
  OS_TRY(resolve_device_to_port(dev, false, &port));
  return os_block_unwatch_media_port(port, listener);
}

const char *os_block_posix_bridge_path(const os_device_desc *dev)
{
  const os_block_port *port;
  block_sync_priv *priv;
  const char *path = NULL;
  irqstate_t flags;

  if (dev == NULL || dev->family != OS_FAMILY_BLOCK ||
      dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL ||
      (((uintptr_t)dev->runtime) % _Alignof(os_block_dev)) != 0u)
    {
      return NULL;
    }

  port = &((const os_block_dev *)(uintptr_t)dev->runtime)->port;
  if (!port_is_initialized(port))
    {
      return NULL;
    }

  priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (is_port_ready_locked(port) && port->dev == dev &&
      os_block_port_is_vfs_registered(port) &&
      port->config.vfs_path != NULL && port->config.vfs_path[0] != '\0')
    {
      path = port->config.vfs_path;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return path;
}

#ifndef __NuttX__
void os_block_host_inspect_port(const os_block_port *port,
                                uint32_t *out_active_ops,
                                bool *out_closing,
                                bool *out_waiting_abort)
{
  uint32_t active_ops = 0u;
  bool closing = false;
  bool waiting_abort = false;

  if (port_is_initialized(port))
    {
      block_sync_priv *priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port_is_initialized(port))
        {
          active_ops = priv->sync.session.active_ops;
          closing = os_typed_session_is_closing_locked(&priv->sync.session);
          waiting_abort = !os_typed_wq_empty_locked(&priv->abort_ref.waiters);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  if (out_active_ops != NULL)
    {
      *out_active_ops = active_ops;
    }
  if (out_closing != NULL)
    {
      *out_closing = closing;
    }
  if (out_waiting_abort != NULL)
    {
      *out_waiting_abort = waiting_abort;
    }
}
#endif
