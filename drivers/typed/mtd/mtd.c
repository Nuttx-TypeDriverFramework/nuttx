#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <string.h>

typedef enum mtd_io_op_kind
{
  MTD_IO_OP_INDIRECT  = 0u,
  MTD_IO_OP_XIP_ENTER = 1u,
  MTD_IO_OP_XIP_EXIT  = 2u
} mtd_io_op_kind;

typedef enum mtd_indirect_kind
{
  MTD_IND_READ  = 0u,
  MTD_IND_WRITE = 1u,
  MTD_IND_ERASE = 2u
} mtd_indirect_kind;

typedef enum mtd_xip_state
{
  MTD_XIP_OFF      = 0u,
  MTD_XIP_ENTERING = 1u,
  MTD_XIP_ACTIVE   = 2u,
  MTD_XIP_EXITING  = 3u
} mtd_xip_state;

/* Lock order (strict acyclic): g_mtd_registry.lock -> sync.session.lock.
 * sync.session.lock protects io_gate, xip_state, and cumulative counters.
 */
typedef struct mtd_sync_priv
{
  os_typed_dev_sync  sync;        /* First member: reg_node + session */
  os_typed_fifo_gate io_gate;     /* Fair FIFO gate (tag = mtd_io_op_kind) */
  os_mtd_info        cached_info; /* Immutable geometry cached at open() */
  mtd_xip_state      xip_state;   /* Single source of truth for XIP FSM */
} mtd_sync_priv;

typedef struct mtd_reg_ctx
{
  os_typed_cb_ctx               base;
  const os_device_desc         *dev;
  os_mtd_backend               *hw;
  const os_mtd_family_config_t *fcfg;
} mtd_reg_ctx;

_Static_assert(offsetof(mtd_sync_priv, sync) == 0u,
               "mtd_sync_priv.sync must be the first member");
_Static_assert(sizeof(mtd_sync_priv) <=
               sizeof(((struct os_mtd_port *)0)->sync_storage),
               "os_mtd_port.sync_storage too small for mtd_sync_priv");
_Static_assert(_Alignof(mtd_sync_priv) <= _Alignof(uint64_t),
               "os_mtd_port.sync_storage alignment mismatch");

static os_typed_registry g_mtd_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result mtd_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

static inline mtd_sync_priv *port_priv(os_mtd_port *port)
{
  return (mtd_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_mtd_port *port_from_sync(os_typed_dev_sync *sync)
{
  mtd_sync_priv *priv = OS_CONTAINER_OF(sync, mtd_sync_priv, sync);
  return (os_mtd_port *)(uintptr_t)((uintptr_t)priv -
                                    offsetof(struct os_mtd_port, sync_storage));
}

static os_result acquire_mtd_op(os_mtd h, os_mtd_port **out_port)
{
  os_typed_dev_sync *sync = NULL;

  *out_port = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_mtd_registry, h.v, OS_DOMAIN_STORAGE,
                                 true, false, NULL, &sync));
  *out_port = port_from_sync(sync);
  return OS_RESULT_OK;
}

static void release_mtd_op(os_mtd_port *port)
{
  os_typed_session_release_op(&port_priv(port)->sync.session);
}

/* Single-truth gate admission callback for os_typed_fifo_gate_acquire().
 * On post_grant == true, returns OS_ALREADY_EXISTS for an idempotent XIP exit
 * (xip_state == MTD_XIP_OFF) so fifo_gate_acquire releases/baton-passes the
 * gate immediately without invoking hw->ops->xip_exit().
 */
static os_result mtd_try_claim_xip_locked(os_typed_fifo_gate *gate,
                                          uintptr_t tag,
                                          uint32_t check_arg,
                                          bool post_grant)
{
  mtd_sync_priv *priv = OS_CONTAINER_OF(gate, mtd_sync_priv, io_gate);
  mtd_io_op_kind kind = (mtd_io_op_kind)tag;

  (void)check_arg;

  if (os_typed_session_is_teardown_locked(&priv->sync.session))
    {
      return mtd_res(OS_CANCELLED);
    }

  if (kind != MTD_IO_OP_XIP_EXIT && priv->xip_state != MTD_XIP_OFF)
    {
      return mtd_res(OS_BUSY);
    }

  if (!post_grant)
    {
      return OS_RESULT_OK;
    }

  if (kind == MTD_IO_OP_XIP_EXIT)
    {
      if (priv->xip_state != MTD_XIP_ACTIVE)
        {
          return mtd_res(OS_ALREADY_EXISTS);
        }
      priv->xip_state = MTD_XIP_EXITING;
    }
  else if (kind == MTD_IO_OP_XIP_ENTER)
    {
      priv->xip_state = MTD_XIP_ENTERING;
    }

  return OS_RESULT_OK;
}

static void mtd_abort_waiters_and_hw(os_mtd_port *port, bool detach_waiters)
{
  mtd_sync_priv *priv = port_priv(port);
  os_typed_waiter *wake = NULL;
  irqstate_t flags;
  bool can_abort;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (detach_waiters)
    {
      wake = os_typed_fifo_gate_abort_all_locked(&priv->io_gate,
                                                 OS_TYPED_WAIT_CANCELLED);
    }
  can_abort = os_typed_fifo_gate_is_locked(&priv->io_gate) &&
              priv->xip_state == MTD_XIP_OFF;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  if (can_abort && port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->abort != NULL)
    {
      port->hw->ops->abort(port->hw);
    }
}

static os_typed_waiter *mtd_reset_pass1_locked(os_typed_dev_sync *sync)
{
  mtd_sync_priv *priv = OS_CONTAINER_OF(sync, mtd_sync_priv, sync);

  return os_typed_fifo_gate_abort_all_locked(&priv->io_gate,
                                             OS_TYPED_WAIT_CANCELLED);
}

static void mtd_reset_pass1_drain(os_typed_dev_sync *sync)
{
  mtd_abort_waiters_and_hw(port_from_sync(sync), false);
}

static bool mtd_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                   const os_typed_cb_ctx *ctx)
{
  const mtd_sync_priv *priv = OS_CONTAINER_OF(sync, const mtd_sync_priv, sync);

  (void)ctx;
  return os_typed_fifo_gate_is_locked(&priv->io_gate);
}

static os_result mtd_reg_apply_locked(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *base,
                                      bool is_rereg)
{
  os_mtd_port *port = port_from_sync(sync);
  mtd_sync_priv *priv = port_priv(port);
  mtd_reg_ctx *ctx = OS_CONTAINER_OF(base, mtd_reg_ctx, base);
  os_mtd_port *cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != port)
    {
      return mtd_res(OS_BUSY);
    }

  if (is_rereg)
    {
      os_mtd_backend *old_hw = port->hw;
      if (old_hw != NULL && old_hw != ctx->hw)
        {
          __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(port, 0, offsetof(struct os_mtd_port, sync_storage));
      os_typed_fifo_gate_init(&priv->io_gate);
    }

  priv->xip_state = MTD_XIP_OFF;
  memset(&priv->cached_info, 0, sizeof(priv->cached_info));
  port->dev = ctx->dev;
  port->hw = ctx->hw;
  port->config = *ctx->fcfg;
  __atomic_store_n(&ctx->hw->owner, port, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_mtd_reg_ops =
{
  .init_inplace    = NULL,
  .destroy_inplace = NULL,
  .is_busy_locked  = mtd_reg_is_busy_locked,
  .apply_locked    = mtd_reg_apply_locked
};

static void mtd_reset_pass2(os_typed_dev_sync *sync)
{
  os_mtd_port *port = port_from_sync(sync);
  mtd_sync_priv *priv = port_priv(port);
  os_mtd_backend *hw;
  irqstate_t flags;
  bool was_open;
  bool was_xip;
  bool was_quarantined;
  bool teardown_ok = true;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_state_locked(&sync->session) !=
             OS_TYPED_SESS_CLOSED;
  was_xip = (priv->xip_state == MTD_XIP_ACTIVE);
  was_quarantined = os_typed_sync_is_quarantined(sync);
  priv->xip_state = MTD_XIP_OFF;
  os_typed_fifo_gate_init(&priv->io_gate);
  memset(&priv->cached_info, 0, sizeof(priv->cached_info));
  hw = port->hw;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if ((was_open || was_quarantined) && hw != NULL && hw->ops != NULL)
    {
      if ((was_xip || was_quarantined) && hw->ops->xip_exit != NULL)
        {
          os_result xres = os_typed_norm_res(hw->ops->xip_exit(hw),
                                             OS_DOMAIN_STORAGE);
          teardown_ok = (xres.code == OS_OK);
        }
      if (teardown_ok && hw->ops->close != NULL)
        {
          hw->ops->close(hw);
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  flags = spin_lock_irqsave(&sync->session.lock);
  if (hw != NULL && teardown_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }
  spin_unlock_irqrestore(&sync->session.lock, flags);

  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(port, 0, offsetof(struct os_mtd_port, sync_storage));
  os_typed_session_destroy(&sync->session);
}

void os_mtd_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_mtd_registry,
                              mtd_reset_pass1_locked,
                              mtd_reset_pass1_drain,
                              mtd_reset_pass2,
                              NULL);
}

os_result os_mtd_register_device(const os_device_desc *dev,
                                 os_mtd_backend *hw)
{
  os_mtd_dev *mdev;
  os_mtd_port *port;
  const os_mtd_family_config_t *fcfg;
  mtd_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_MTD, OS_DOMAIN_STORAGE));
  if (hw->ops->get_info == NULL || hw->ops->read == NULL ||
      hw->ops->write == NULL || hw->ops->erase == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  if ((hw->ops->xip_enter == NULL) != (hw->ops->xip_exit == NULL))
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_mtd_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->flags != 0u)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  mdev = (os_mtd_dev *)(uintptr_t)dev->runtime;
  port = &mdev->port;
  ctx.base._tag = 0u;
  ctx.dev = dev;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_mtd_registry,
                                         &port_priv(port)->sync,
                                         OS_DOMAIN_STORAGE,
                                         &g_mtd_reg_ops,
                                         &ctx.base);
}

bool os_mtd_backend_is_closing(const os_mtd_port *port)
{
  mtd_sync_priv *priv;
  irqstate_t flags;
  bool closing = false;

  if (port == NULL)
    {
      return false;
    }

  priv = (mtd_sync_priv *)(uintptr_t)port->sync_storage;
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return false;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      closing = os_typed_session_is_teardown_locked(&priv->sync.session);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return closing;
}

os_result os_mtd_open_device(const struct os_device_desc *dev, os_mtd *out)
{
  os_mtd_dev *mdev;
  os_mtd_port *port;
  mtd_sync_priv *priv;
  os_mtd_info info;
  uint32_t handle_u32 = 0u;
  bool hw_opened = false;
  bool resetting;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_MTD_INVALID;
    }
  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_MTD, OS_DOMAIN_STORAGE,
                                      out != NULL ? &handle_u32 : NULL));

  mdev = (os_mtd_dev *)(uintptr_t)dev->runtime;
  port = &mdev->port;
  priv = port_priv(port);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return mtd_res(OS_UNAVAILABLE);
    }
  res = os_typed_reg_begin_open(&g_mtd_registry, &priv->sync,
                                OS_DOMAIN_STORAGE, &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? mtd_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->read_bytes = 0u;
  port->write_bytes = 0u;
  port->erase_bytes = 0u;
  port->error_count = 0u;
  priv->xip_state = MTD_XIP_OFF;
  os_typed_fifo_gate_init(&priv->io_gate);
  memset(&priv->cached_info, 0, sizeof(priv->cached_info));
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (port->hw->ops->open != NULL)
    {
      res = os_typed_norm_res(port->hw->ops->open(port->hw), OS_DOMAIN_STORAGE);
      if (res.code != OS_OK)
        {
          goto fail_open;
        }
    }
  hw_opened = true;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  resetting = os_typed_session_is_resetting_locked(&priv->sync.session);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (resetting)
    {
      res = mtd_res(OS_UNAVAILABLE);
      goto fail_open;
    }

  memset(&info, 0, sizeof(info));
  res = os_typed_norm_res(port->hw->ops->get_info(port->hw, &info),
                          OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      goto fail_open;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->cached_info = info;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      res = mtd_res(OS_UNAVAILABLE);
      goto fail_open;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_open:
  if (hw_opened && port->hw->ops->close != NULL)
    {
      port->hw->ops->close(port->hw);
    }
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_mtd_open(const os_mtd_alias *alias, os_mtd *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_MTD_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_MTD, OS_DOMAIN_STORAGE,
                                        &dev));
  return os_mtd_open_device(dev, out);
}

os_result os_mtd_open_path(const char *path, os_mtd *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_MTD_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL || out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_MTD,
                                       OS_DOMAIN_STORAGE, &dev));
  return os_mtd_open_device(dev, out);
}

os_result os_mtd_close(os_mtd mtd, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_mtd_port *port;
  mtd_sync_priv *priv;
  bool need_xip_exit;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_mtd_registry, mtd.v, OS_DOMAIN_STORAGE,
                                  NULL, &sync));
  port = port_from_sync(sync);
  priv = port_priv(port);

  mtd_abort_waiters_and_hw(port, true);

  OS_TRY(os_typed_session_wait_quiesce(&sync->session,
                                       deadline,
                                       OS_DOMAIN_STORAGE));

  flags = spin_lock_irqsave(&sync->session.lock);
  need_xip_exit = (priv->xip_state == MTD_XIP_ACTIVE);
  if (need_xip_exit)
    {
      priv->xip_state = MTD_XIP_EXITING;
    }
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (need_xip_exit && port->hw->ops->xip_exit != NULL)
    {
      os_result xres = os_typed_norm_res(port->hw->ops->xip_exit(port->hw),
                                         OS_DOMAIN_STORAGE);
      if (xres.code != OS_OK)
        {
          os_typed_waiter *wake;

          flags = spin_lock_irqsave(&sync->session.lock);
          port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
          priv->xip_state = MTD_XIP_ACTIVE;
          wake = os_typed_session_cancel_close_locked(&sync->session);
          spin_unlock_irqrestore(&sync->session.lock, flags);
          os_typed_wq_post(wake);
          return xres;
        }
    }

  if (port->hw->ops->close != NULL)
    {
      port->hw->ops->close(port->hw);
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  priv->xip_state = MTD_XIP_OFF;
  os_typed_fifo_gate_init(&priv->io_gate);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

os_result os_mtd_get_info(os_mtd mtd, os_mtd_info *out)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_mtd_op(mtd, &port));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  *out = priv->cached_info;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_mtd_op(port);
  return OS_RESULT_OK;
}

os_result os_mtd_get_state(os_mtd mtd, os_mtd_state *out)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_mtd_op(mtd, &port));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->read_bytes  = port->read_bytes;
  out->write_bytes = port->write_bytes;
  out->erase_bytes = port->erase_bytes;
  out->error_count = port->error_count;
  out->xip_active  = (priv->xip_state == MTD_XIP_ACTIVE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_mtd_op(port);
  return OS_RESULT_OK;
}

static os_result mtd_exec_indirect(os_mtd mtd,
                                   mtd_indirect_kind kind,
                                   uint64_t offset,
                                   const uint8_t *tx_buf,
                                   uint8_t *rx_buf,
                                   uint64_t len,
                                   os_deadline deadline)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  uint64_t total_bytes;
  uint32_t erase_size;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (len == 0u ||
      (kind == MTD_IND_READ && rx_buf == NULL) ||
      (kind == MTD_IND_WRITE && tx_buf == NULL))
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  priv = port_priv(port);
  total_bytes = priv->cached_info.total_bytes;
  erase_size = priv->cached_info.erase_size;

  if (kind == MTD_IND_ERASE &&
      (erase_size == 0u ||
       (offset % (uint64_t)erase_size) != 0u ||
       (len % (uint64_t)erase_size) != 0u))
    {
      res = mtd_res(OS_ALIGNMENT_ERROR);
      goto out_release_op;
    }

  if (offset > total_bytes || len > (total_bytes - offset))
    {
      res = mtd_res(OS_INVALID_ARGUMENT);
      goto out_release_op;
    }

  res = os_typed_fifo_gate_acquire(&priv->io_gate,
                                   &priv->sync.session.lock,
                                   (uintptr_t)MTD_IO_OP_INDIRECT,
                                   0u,
                                   deadline,
                                   OS_DOMAIN_STORAGE,
                                   mtd_try_claim_xip_locked);
  if (res.code != OS_OK)
    {
      goto out_release_op;
    }

  if (kind == MTD_IND_READ)
    {
      res = port->hw->ops->read(port->hw, offset, rx_buf, (uint32_t)len,
                                deadline);
    }
  else if (kind == MTD_IND_WRITE)
    {
      res = port->hw->ops->write(port->hw, offset, tx_buf, (uint32_t)len,
                                 deadline);
    }
  else
    {
      res = port->hw->ops->erase(port->hw, offset, len, deadline);
    }
  res = os_typed_norm_res(res, OS_DOMAIN_STORAGE);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK)
    {
      if (kind == MTD_IND_READ)
        {
          port->read_bytes += len;
        }
      else if (kind == MTD_IND_WRITE)
        {
          port->write_bytes += len;
        }
      else
        {
          port->erase_bytes += len;
        }
    }
  else
    {
      if (os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          res = mtd_res(OS_UNAVAILABLE);
        }
      else if (os_typed_session_is_teardown_locked(&priv->sync.session))
        {
          res = mtd_res(OS_CANCELLED);
        }

      if (res.code != OS_CANCELLED)
        {
          port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_fifo_gate_release(&priv->io_gate, &priv->sync.session.lock);

out_release_op:
  release_mtd_op(port);
  return res;
}

os_result os_mtd_read(os_mtd mtd,
                      uint64_t offset,
                      uint8_t *buf,
                      uint32_t len,
                      os_deadline deadline)
{
  return mtd_exec_indirect(mtd, MTD_IND_READ, offset, NULL, buf,
                           (uint64_t)len, deadline);
}

os_result os_mtd_write(os_mtd mtd,
                       uint64_t offset,
                       const uint8_t *buf,
                       uint32_t len,
                       os_deadline deadline)
{
  return mtd_exec_indirect(mtd, MTD_IND_WRITE, offset, buf, NULL,
                           (uint64_t)len, deadline);
}

os_result os_mtd_erase(os_mtd mtd,
                       uint64_t offset,
                       uint64_t len,
                       os_deadline deadline)
{
  return mtd_exec_indirect(mtd, MTD_IND_ERASE, offset, NULL, NULL,
                           len, deadline);
}

os_result os_mtd_xip_enter(os_mtd mtd,
                           os_mtd_xip_view *out,
                           os_deadline deadline)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  os_typed_waiter *busy_waiters = NULL;
  os_typed_waiter *next_owner = NULL;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }
  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  if (port->hw->ops->xip_enter == NULL || port->hw->ops->xip_exit == NULL)
    {
      release_mtd_op(port);
      return mtd_res(OS_UNSUPPORTED);
    }

  priv = port_priv(port);
  res = os_typed_fifo_gate_acquire(&priv->io_gate,
                                   &priv->sync.session.lock,
                                   (uintptr_t)MTD_IO_OP_XIP_ENTER,
                                   0u,
                                   deadline,
                                   OS_DOMAIN_STORAGE,
                                   mtd_try_claim_xip_locked);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  res = os_typed_norm_res(port->hw->ops->xip_enter(port->hw, out, deadline),
                          OS_DOMAIN_STORAGE);
  if (res.code != OS_OK)
    {
      memset(out, 0, sizeof(*out));
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK)
    {
      priv->xip_state = MTD_XIP_ACTIVE;
      busy_waiters = os_typed_fifo_gate_abort_tag_locked(
        &priv->io_gate, (uintptr_t)MTD_IO_OP_XIP_EXIT, false,
        OS_TYPED_WAIT_REJECTED);
    }
  else
    {
      priv->xip_state = MTD_XIP_OFF;
      if (res.code != OS_CANCELLED)
        {
          port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
        }
    }
  next_owner = os_typed_fifo_gate_release_locked(&priv->io_gate);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(busy_waiters);
  os_typed_wq_post(next_owner);

  release_mtd_op(port);
  return res;
}

os_result os_mtd_xip_exit(os_mtd mtd)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  if (port->hw->ops->xip_exit == NULL)
    {
      release_mtd_op(port);
      return mtd_res(OS_UNSUPPORTED);
    }

  priv = port_priv(port);
  res = os_typed_fifo_gate_acquire(&priv->io_gate,
                                   &priv->sync.session.lock,
                                   (uintptr_t)MTD_IO_OP_XIP_EXIT,
                                   0u,
                                   OS_DEADLINE_INFINITE,
                                   OS_DOMAIN_STORAGE,
                                   mtd_try_claim_xip_locked);
  if (res.code == OS_ALREADY_EXISTS)
    {
      release_mtd_op(port);
      return OS_RESULT_OK;
    }
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  res = os_typed_norm_res(port->hw->ops->xip_exit(port->hw), OS_DOMAIN_STORAGE);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK)
    {
      priv->xip_state = MTD_XIP_OFF;
    }
  else
    {
      priv->xip_state = MTD_XIP_ACTIVE;
      if (res.code != OS_CANCELLED)
        {
          port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_fifo_gate_release(&priv->io_gate, &priv->sync.session.lock);
  release_mtd_op(port);
  return res;
}
