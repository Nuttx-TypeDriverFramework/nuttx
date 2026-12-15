#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>
#include <drivers/typed/core/thread_internal.h>

#include <errno.h>
#include <nuttx/typed/platform.h>
#include <string.h>

typedef struct block_reg_ctx
{
  os_typed_cb_ctx                 base;
  const os_device_desc           *dev;
  os_block_backend               *hw;
  const os_block_family_config_t *fcfg;
  block_vfs_record               *vfs_rec;
  uint32_t                        reg_epoch;
  bool                            vfs_registered;
} block_reg_ctx;

typedef struct block_listener_ctx
{
  os_typed_cb_ctx    base;
  os_block_listener *listener;
  uint32_t           event_mask;
} block_listener_ctx;

os_typed_registry g_block_registry = OS_TYPED_REGISTRY_INIT;
static spinlock_t g_block_reset_hooks_lock = OS_TYPED_SPINLOCK_STATIC_INIT;
static os_block_reset_hook *g_block_reset_hooks_head;
static os_typed_drain_ref g_block_reset_hooks_active;
static bool g_block_reset_hooks_walker_valid;
static uintptr_t g_block_reset_hooks_walker_tid;

bool block_path_segments_valid(const char *p)
{
  if (p == NULL || *p == '\0')
    {
      return false;
    }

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

bool block_is_valid_vfs_path(const char *path)
{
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

  return block_path_segments_valid(path + 5u);
}

bool block_is_port_ready(const os_block_port *port, uint32_t expected_epoch)
{
  block_sync_priv *priv;
  irqstate_t flags;
  bool ready;

  if (!os_block_port_is_ready_acq(port))
    {
      return false;
    }

  priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  ready = block_is_port_ready_epoch_locked(port, expected_epoch);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return ready;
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
  const bool bad_ctx = os_typed_in_bad_thread_context();
  const uintptr_t self_tid = bad_ctx ? 0u : os_typed_thread_self();
  irqstate_t flags;
  bool is_walker;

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
  is_walker = !bad_ctx &&
              g_block_reset_hooks_walker_valid &&
              g_block_reset_hooks_walker_tid == self_tid;
  if (!bad_ctx && !is_walker)
    {
      os_typed_drain_wait_locked(&g_block_reset_hooks_active,
                                 &g_block_reset_hooks_lock, &flags);
    }
  spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
}

static void block_run_reset_hooks(void)
{
  const uintptr_t self_tid = os_typed_thread_self();
  os_block_reset_hook sentinel;
  os_block_reset_hook *cur;
  os_typed_waiter *ready = NULL;
  irqstate_t flags;
  bool entered;

  sentinel.next = NULL;
  sentinel.on_reset = NULL;

  /* Serialized by g_block_registry.resetting via post_pass2_unlocked. */
  flags = spin_lock_irqsave(&g_block_reset_hooks_lock);
  entered = os_typed_drain_try_enter_locked(&g_block_reset_hooks_active);
  if (!entered)
    {
      spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
      return;
    }
  g_block_reset_hooks_walker_valid = true;
  g_block_reset_hooks_walker_tid = self_tid;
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
  g_block_reset_hooks_walker_valid = false;
  g_block_reset_hooks_walker_tid = 0u;
  ready = os_typed_drain_leave_locked(&g_block_reset_hooks_active);
  spin_unlock_irqrestore(&g_block_reset_hooks_lock, flags);
  os_typed_drain_post(ready);
}

/* =========================================================================
 * Lifecycle pin, PI lock, session op & backend abort helpers
 * ========================================================================= */

os_result block_lifecycle_pin(os_block_port *port,
                              bool require_ready,
                              uint32_t expected_epoch)
{
  block_sync_priv *priv;
  irqstate_t flags;
  bool ok;

  if (!os_block_port_is_ready_acq(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = block_port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  ok = require_ready
         ? block_is_port_ready_epoch_locked(port, expected_epoch)
         : (os_block_port_is_ready_acq(port) &&
            (expected_epoch == 0u || priv->reg_epoch == expected_epoch));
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

void block_lifecycle_unpin(os_block_port *port)
{
  block_sync_priv *priv = block_port_priv(port);
  os_typed_drain_leave(&priv->lifecycle_ref, &priv->sync.session.lock);
}

os_result block_lifecycle_enter(os_block_port *port,
                                uint32_t expected_epoch,
                                os_deadline deadline,
                                bool force)
{
  block_sync_priv *priv;
  os_result res;

  OS_TRY(block_lifecycle_pin(port, true, expected_epoch));
  priv = block_port_priv(port);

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

void block_lifecycle_leave(os_block_port *port)
{
  block_sync_priv *priv = block_port_priv(port);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  block_lifecycle_unpin(port);
}

os_result block_acquire_raw_op(os_block h,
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
  port = block_port_from_sync(sync);
  priv = block_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (priv->owner_mode != (uint8_t)BLOCK_OWNER_TYPED ||
      !block_is_port_ready_locked(port))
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

os_result block_acquire_vfs_op(os_block_port *port,
                               uint32_t expected_epoch,
                               uint32_t *out_abort_seq)
{
  block_sync_priv *priv;
  irqstate_t flags;

  if (!os_block_port_is_ready_acq(port))
    {
      return block_res(OS_UNAVAILABLE);
    }

  priv = block_port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!block_is_port_ready_epoch_locked(port, expected_epoch) ||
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

static bool block_try_pin_backend_abort_locked(os_block_port *port,
                                               bool allow_concurrent)
{
  block_sync_priv *priv = block_port_priv(port);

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
  block_sync_priv *priv = block_port_priv(port);

  port->hw->ops->abort(port->hw);
  os_typed_drain_leave(&priv->abort_ref, &priv->sync.session.lock);
}

void block_abort_io_and_backend(os_block_port *port,
                                bool allow_concurrent_abort)
{
  block_sync_priv *priv = block_port_priv(port);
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

os_result block_open_initial_session(os_block_port *port,
                                     bool is_vfs,
                                     uint32_t *out_handle_u32)
{
  block_sync_priv *priv = block_port_priv(port);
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
  block_clear_session_info_locked(port);
  os_typed_fifo_gate_init(&priv->io_gate);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = block_open_backend_checked(port,
                                   OS_DEADLINE_MS(CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS),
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

  block_bind_session_info_locked(port, &info, media_gen);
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
  block_close_backend_if_needed(port);
fail_abort:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  block_clear_session_info_locked(port);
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

static void block_destroy_sync_primitives(block_sync_priv *priv,
                                          bool destroy_listener,
                                          bool destroy_session)
{
  os_typed_watcher_list_destroy(&priv->media_watchers);
  if (destroy_listener)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
    }
  os_typed_pi_lock_destroy(&priv->lifecycle_lock);
  os_typed_fifo_gate_init(&priv->io_gate);
  os_typed_drain_init(&priv->lifecycle_ref);
  os_typed_drain_init(&priv->abort_ref);
  if (destroy_session)
    {
      os_typed_session_destroy(&priv->sync.session);
    }
}

static bool block_refs_idle_locked(const block_sync_priv *priv)
{
  return os_typed_drain_is_idle_locked(&priv->abort_ref) &&
         priv->media_watchers.active_dispatches == 0u &&
         priv->media_watchers.head == NULL &&
         os_typed_drain_is_idle_locked(&priv->lifecycle_ref);
}

static void block_teardown_port(os_block_port *port)
{
  block_sync_priv *priv = block_port_priv(port);
  os_block_backend *hw = NULL;
  bool was_open;
  irqstate_t rflags;
  irqstate_t sflags;

  if (!os_block_port_is_ready_acq(port))
    {
      return;
    }

  os_block_vfs_unregister(port);
  block_abort_io_and_backend(port, false);
  os_typed_session_wait_quiesce_force(&priv->sync.session);
  os_typed_reg_reset_pass2_destroy_listener(&priv->sync, &priv->listener_slot);

  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  for (;;)
    {
      if (!os_typed_drain_is_idle_locked(&priv->abort_ref))
        {
          os_typed_drain_wait_locked(&priv->abort_ref,
                                     &priv->sync.session.lock, &sflags);
          continue;
        }
      if (priv->media_watchers.active_dispatches > 0u ||
          priv->media_watchers.head != NULL)
        {
          os_typed_watcher_list_drain_all_locked(&priv->media_watchers,
                                                 &priv->sync.session.lock,
                                                 &sflags);
          continue;
        }
      if (!os_typed_drain_is_idle_locked(&priv->lifecycle_ref))
        {
          os_typed_drain_wait_locked(&priv->lifecycle_ref,
                                     &priv->sync.session.lock, &sflags);
          continue;
        }

      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      rflags = spin_lock_irqsave(&g_block_registry.lock);
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (block_refs_idle_locked(priv))
        {
          break;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_block_registry.lock, rflags);
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
    }

  was_open = (priv->owner_mode == (uint8_t)BLOCK_OWNER_TYPED ||
              priv->owner_mode == (uint8_t)BLOCK_OWNER_VFS);
  hw = port->hw;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  priv->vfs_handle_u32 = 0u;
  priv->reg_epoch = 0u;
  port->vfs_open_refs = 0u;
  __atomic_store_n(&priv->sync.slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                   __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_block_registry.lock, rflags);

  if (was_open && hw != NULL && hw->ops != NULL && hw->ops->close != NULL)
    {
      hw->ops->close(hw);
    }

  os_block_vfs_unregister(port);
  if (hw != NULL)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }
  memset(port, 0, offsetof(struct os_block_port, sync_storage));
  block_destroy_sync_primitives(priv, false, true);
}

static os_typed_waiter *block_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_block_port *port = block_port_from_sync(sync);
  block_sync_priv *priv = block_port_priv(port);

  port->listener = NULL;
  port->listener_mask = 0u;
  return os_typed_fifo_gate_abort_all_locked(&priv->io_gate,
                                             OS_TYPED_WAIT_CANCELLED);
}

static void block_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_block_port *port = block_port_from_sync(sync);
  block_sync_priv *priv = block_port_priv(port);
  bool is_last = (sync->reg_node.next == NULL);
  irqstate_t flags;

  if (os_block_port_is_ready_acq(port))
    {
      bool abort_backend;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      abort_backend = os_block_port_is_ready_acq(port) &&
                      block_try_pin_backend_abort_locked(port, true);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (abort_backend)
        {
          block_run_backend_abort(port);
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_block_port_is_ready_acq(port))
        {
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->sync.session.lock,
                                              &flags);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  /* Stop automount ahead of Pass 2 teardown once Pass 1a marked every port
   * _force_reset and Pass 1b aborted in-flight backend I/O.
   */
  if (is_last)
    {
      os_block_automount_reset();
    }
}

static void block_reset_pass2(os_typed_dev_sync *sync)
{
  block_teardown_port(block_port_from_sync(sync));
}

static void block_reset_post_pass2_unlocked(void)
{
  os_block_automount_reset();
  block_run_reset_hooks();
}

void os_block_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_block_registry,
                              block_reset_pass1_locked,
                              block_reset_pass1_drain,
                              block_reset_pass2,
                              block_reset_post_pass2_unlocked);
}

static os_result block_vfs_errno_to_res(int rc)
{
  switch (rc)
    {
      case -EEXIST:
      case -EBUSY:
        return block_res(OS_BUSY);
      case -ENOMEM:
        return block_res(OS_NO_MEMORY);
      case -EINVAL:
        return block_res(OS_INVALID_ARGUMENT);
      default:
        return block_res(OS_IO_ERROR);
    }
}

#ifdef CONFIG_OS_DMA
static os_result block_validate_bounce_master(uint8_t master_id,
                                              const uint8_t *buf,
                                              uint32_t bytes,
                                              uint32_t req_align)
{
  os_dma_range_info info;
  uintptr_t cpu_addr = (uintptr_t)buf;
  os_result res;

  res = os_dma_resolve_range_info(master_id, cpu_addr, (size_t)bytes,
                                  OS_MEMORY_ACCESS_RW, true, &info);
  if (res.code != OS_OK)
    {
      return block_norm_res(res);
    }

  if ((info.dma_addr % (uintptr_t)req_align) != 0u ||
      (bytes % req_align) != 0u)
    {
      return block_res(OS_ALIGNMENT_ERROR);
    }

  if (info.cache_policy != OS_CACHE_POLICY_NONE &&
      (info.cache_line_bytes == 0u ||
       (cpu_addr % (uintptr_t)info.cache_line_bytes) != 0u ||
       (bytes % info.cache_line_bytes) != 0u))
    {
      return block_res(OS_ALIGNMENT_ERROR);
    }

  return OS_RESULT_OK;
}
#endif

static os_result block_validate_family_config(
  const os_block_family_config_t *fcfg)
{
  if (!block_is_valid_vfs_path(fcfg->vfs_path) ||
      fcfg->max_hz == 0u ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode != fcfg->dma.tx_mode ||
      (fcfg->bounce_bytes % 512u) != 0u ||
      (fcfg->bounce_bytes > 0u) != (fcfg->bounce_buf != NULL))
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  if (fcfg->bounce_buf != NULL &&
      (fcfg->dma.tx_mode != OS_TRANSPORT_DMA || !fcfg->dma.allow_bounce))
    {
      return block_res(OS_CONFIG_CONFLICT);
    }

#ifndef CONFIG_OS_DMA
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode == OS_TRANSPORT_DMA)
    {
      return block_res(OS_UNSUPPORTED);
    }
#else
  if (fcfg->bounce_buf != NULL)
    {
      uint32_t req_align = fcfg->dma.tx_align_bytes;

      if (fcfg->dma.rx_align_bytes > req_align)
        {
          req_align = fcfg->dma.rx_align_bytes;
        }
      if (req_align == 0u)
        {
          req_align = 1u;
        }

      OS_TRY(block_validate_bounce_master(fcfg->dma.tx_master_id,
                                          fcfg->bounce_buf,
                                          fcfg->bounce_bytes,
                                          req_align));
      if (fcfg->dma.rx_master_id != fcfg->dma.tx_master_id)
        {
          OS_TRY(block_validate_bounce_master(fcfg->dma.rx_master_id,
                                              fcfg->bounce_buf,
                                              fcfg->bounce_bytes,
                                              req_align));
        }
    }
#endif

  return OS_RESULT_OK;
}

static os_result block_reg_init_inplace(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *ctx)
{
  block_reg_ctx *rctx = OS_CONTAINER_OF(ctx, block_reg_ctx, base);
  os_block_port *port = block_port_from_sync(sync);
  block_sync_priv *priv = block_port_priv(port);
  int rc;

  if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
    {
      return block_res(OS_NO_MEMORY);
    }
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      return block_res(OS_NO_MEMORY);
    }

  os_typed_drain_init(&priv->lifecycle_ref);
  os_typed_drain_init(&priv->abort_ref);
  os_typed_fifo_gate_init(&priv->io_gate);
  os_typed_watcher_list_init(&priv->media_watchers);
  priv->vfs_rec = NULL;
  priv->vfs_handle_u32 = 0u;
  priv->reg_epoch = 0u;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  __atomic_store_n(&priv->vfs_registered, false, __ATOMIC_RELEASE);

  rc = os_block_vfs_register(port, rctx->fcfg->vfs_path,
                             &rctx->vfs_registered,
                             &rctx->vfs_rec,
                             &rctx->reg_epoch);
  if (rc != 0)
    {
      block_destroy_sync_primitives(priv, true, false);
      return block_vfs_errno_to_res(rc);
    }

  return OS_RESULT_OK;
}

static void block_reg_destroy_inplace(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *ctx)
{
  block_reg_ctx *rctx = OS_CONTAINER_OF(ctx, block_reg_ctx, base);
  block_sync_priv *priv = OS_CONTAINER_OF(sync, block_sync_priv, sync);

  block_vfs_unregister_record(rctx->fcfg->vfs_path,
                              &rctx->vfs_registered,
                              &rctx->vfs_rec);
  block_destroy_sync_primitives(priv, true, false);
}

static bool block_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                     const os_typed_cb_ctx *ctx)
{
  const os_block_port *port = block_port_from_sync_const(sync);
  const block_sync_priv *priv = block_port_priv_const(port);
  (void)ctx;

  return priv->owner_mode != (uint8_t)BLOCK_OWNER_NONE ||
         port->vfs_open_refs > 0u ||
         !os_typed_drain_is_idle_locked(&priv->lifecycle_ref) ||
         !os_typed_drain_is_idle_locked(&priv->abort_ref) ||
         os_block_port_is_vfs_registered(port) ||
         os_typed_listener_slot_is_busy_locked(&priv->listener_slot) ||
         priv->media_watchers.head != NULL ||
         priv->media_watchers.active_dispatches != 0u;
}

static os_result block_reg_apply_locked(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *ctx,
                                        bool is_rereg)
{
  block_reg_ctx *rctx = OS_CONTAINER_OF(ctx, block_reg_ctx, base);
  os_block_port *port = block_port_from_sync(sync);
  block_sync_priv *priv = block_port_priv(port);
  os_block_port *cur_owner;
  os_block_backend *old_hw = NULL;

  if (is_rereg &&
      rctx->fcfg->vfs_path != NULL && rctx->fcfg->vfs_path[0] != '\0')
    {
      return block_res(OS_BUSY);
    }

  cur_owner = __atomic_load_n(&rctx->hw->owner, __ATOMIC_ACQUIRE);
  if (cur_owner != NULL && cur_owner != port)
    {
      return block_res(OS_BUSY);
    }

  if (is_rereg)
    {
      old_hw = port->hw;
    }

  memset(port, 0, offsetof(struct os_block_port, sync_storage));
  if (!is_rereg)
    {
      priv->vfs_rec = rctx->vfs_rec;
      priv->reg_epoch = (rctx->reg_epoch != 0u) ? rctx->reg_epoch
                                                : block_next_vfs_epoch();
      __atomic_store_n(&priv->vfs_registered, rctx->vfs_registered,
                       __ATOMIC_RELEASE);
    }
  else
    {
      priv->reg_epoch = block_next_vfs_epoch();
    }

  priv->vfs_handle_u32 = 0u;
  priv->owner_mode = (uint8_t)BLOCK_OWNER_NONE;
  port->dev = rctx->dev;
  port->hw = rctx->hw;
  port->config = *rctx->fcfg;

  if (is_rereg && old_hw != NULL && old_hw != rctx->hw)
    {
      __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
    }
  __atomic_store_n(&rctx->hw->owner, port, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_block_reg_ops =
{
  .init_inplace    = block_reg_init_inplace,
  .destroy_inplace = block_reg_destroy_inplace,
  .is_busy_locked  = block_reg_is_busy_locked,
  .apply_locked    = block_reg_apply_locked,
};

os_result os_block_register_device(const os_device_desc *dev,
                                   os_block_backend *hw)
{
  const os_block_family_config_t *fcfg;
  os_block_port *port;
  block_sync_priv *priv;
  block_reg_ctx rctx;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_BLOCK, OS_DOMAIN_STORAGE));
  if (hw->ops->open == NULL || hw->ops->probe_media == NULL ||
      hw->ops->get_info == NULL || hw->ops->read == NULL ||
      hw->ops->write == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_block_family_config_t *)(uintptr_t)dev->family_config;
  OS_TRY(block_validate_family_config(fcfg));

  port = &((os_block_dev *)(uintptr_t)dev->runtime)->port;
  priv = block_port_priv(port);

  memset(&rctx, 0, sizeof(rctx));
  rctx.dev = dev;
  rctx.hw = hw;
  rctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_block_registry, &priv->sync,
                                         OS_DOMAIN_STORAGE, &g_block_reg_ops,
                                         &rctx.base);
}

void os_block_backend_notify_event(os_block_port *port, uint32_t events)
{
  block_sync_priv *priv;
  os_block_listener *cb = NULL;
  void (*cb_fn)(os_block_listener *self, uint32_t ev) = NULL;
  uint32_t matched = 0u;
  os_typed_watcher_cursor media_cursor;
  bool has_media_batch = false;
  irqstate_t flags;

  if (events == 0u || !os_block_port_is_ready_acq(port))
    {
      return;
    }

  priv = block_port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_block_port_is_ready_acq(port))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  if ((events & (OS_BLOCK_EV_MEDIA_REMOVED | OS_BLOCK_EV_MEDIA_INSERTED)) != 0u &&
      os_typed_session_tracks_hw_locked(&priv->sync.session))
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
      port->listener != NULL && port->listener->on_event != NULL)
    {
      matched = events & port->listener_mask;
      if (matched != 0u &&
          os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                     &priv->listener_slot))
        {
          OS_TYPED_LISTENER_SNAPSHOT(cb, cb_fn, port->listener, on_event);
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
      if (cb_fn != NULL)
        {
          cb_fn(cb, matched);
        }
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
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
      if (!os_block_port_is_ready_acq(port) ||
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
 * Device-to-port resolution & public open / close / abort / set_listener
 * ========================================================================= */

os_result block_resolve_device_to_port(const os_device_desc *dev,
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
  if (os_device_state_load_acq(dev) != OS_DEVICE_STATE_READY ||
      dev->runtime == NULL)
    {
      return block_res(OS_UNAVAILABLE);
    }

  port = &((os_block_dev *)(uintptr_t)dev->runtime)->port;
  if (require_ready ? !block_is_port_ready(port, 0u)
                    : !os_block_port_is_ready_acq(port))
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
  return block_resolve_device_to_port(dev, require_ready, out_port);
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
  return block_resolve_device_to_port(dev, require_ready, out_port);
}

os_result os_block_open_device(const struct os_device_desc *dev, os_block *out)
{
  os_block_port *port;
  uint32_t handle_u32 = 0u;
  os_result res;

  if (out != NULL)
    {
      *out = OS_BLOCK_INVALID;
    }
  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_BLOCK, OS_DOMAIN_STORAGE,
                                      out != NULL ? &out->v : NULL));
  port = &((os_block_dev *)(uintptr_t)dev->runtime)->port;
  if (!block_is_port_ready(port, 0u))
    {
      return block_res(OS_UNAVAILABLE);
    }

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
  os_block_port *port = block_port_from_sync(sync);
  block_sync_priv *priv = block_port_priv(port);

  if (!os_block_port_is_ready_acq(port) ||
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
  port = block_port_from_sync(sync);
  priv = block_port_priv(port);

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
  if (res.code == OS_OK)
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

  block_close_backend_if_needed(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  block_clear_session_info_locked(port);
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

  OS_TRY(block_acquire_raw_op(blk, true, false, &port, NULL));
  priv = block_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      block_release_session_op(port);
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

  block_release_session_op(port);
  return OS_RESULT_OK;
}

static os_typed_listener_slot *block_listener_get_slot(os_typed_dev_sync *sync)
{
  block_sync_priv *priv = OS_CONTAINER_OF(sync, block_sync_priv, sync);
  return &priv->listener_slot;
}

static os_result block_listener_check_locked(os_typed_dev_sync *sync,
                                             const os_typed_cb_ctx *ctx,
                                             bool detach_only)
{
  const os_block_port *port = block_port_from_sync_const(sync);
  const block_sync_priv *priv = block_port_priv_const(port);
  (void)ctx;
  (void)detach_only;

  if (!os_block_port_is_ready_acq(port) ||
      priv->owner_mode != (uint8_t)BLOCK_OWNER_TYPED)
    {
      return block_res(OS_NOT_FOUND);
    }

  return OS_RESULT_OK;
}

static void block_listener_detach_locked(os_typed_dev_sync *sync)
{
  os_block_port *port = block_port_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
}

static void block_listener_install_locked(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *ctx)
{
  os_block_port *port = block_port_from_sync(sync);
  block_listener_ctx *lctx = OS_CONTAINER_OF(ctx, block_listener_ctx, base);

  port->listener = lctx->listener;
  port->listener_mask = lctx->event_mask;
}

static const os_typed_listener_update_ops g_block_listener_ops =
{
  .get_slot             = block_listener_get_slot,
  .check_locked         = block_listener_check_locked,
  .detach_locked        = block_listener_detach_locked,
  .install_locked       = block_listener_install_locked,
  .post_change_unlocked = NULL,
};

os_result os_block_set_listener(os_block blk,
                                os_block_listener *listener,
                                uint32_t event_mask)
{
  block_listener_ctx lctx;

  if (os_typed_in_bad_thread_context())
    {
      return block_res(OS_INVALID_CONTEXT);
    }
  if (listener != NULL && listener->on_event == NULL)
    {
      return block_res(OS_INVALID_ARGUMENT);
    }

  memset(&lctx, 0, sizeof(lctx));
  lctx.listener = listener;
  lctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_block_registry, blk.v, OS_DOMAIN_STORAGE,
                                   event_mask, (uint32_t)OS_BLOCK_EV_ALL,
                                   listener != NULL, &g_block_listener_ops,
                                   &lctx.base);
}
