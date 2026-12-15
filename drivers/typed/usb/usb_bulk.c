#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_class_common.h>
#include <nuttx/typed/backend/usb_bulk_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_bulk.h>
#include <string.h>

typedef struct usb_bulk_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_fifo_gate     tx_gate;
  os_typed_fifo_gate     rx_gate;
  os_typed_wait_queue    tx_ep_wq;
  os_typed_wait_queue    rx_ep_wq;
  os_result              rx_arm_err;
} usb_bulk_sync_priv;

typedef struct bulk_probe_ctx
{
  os_typed_cb_ctx                   base;
  const os_usb_bulk_family_config_t *cfg;
} bulk_probe_ctx;

typedef struct bulk_conn_snap
{
  uint32_t conn_gen;
  uint32_t ep_in_gen;
  uint16_t active_mps;
} bulk_conn_snap;

typedef struct bulk_rx_wait_ctx
{
  struct os_usb_bulk_port *port;
  os_typed_session        *session;
  uint32_t                 start_abort;
  uint32_t                 start_conn_gen;
} bulk_rx_wait_ctx;

typedef struct bulk_listener_install
{
  os_typed_cb_ctx       base;
  os_usb_bulk_listener *listener;
  uint32_t              event_mask;
} bulk_listener_install;

typedef enum bulk_rx_step_status
{
  BULK_RX_CONTINUE = 0u,
  BULK_RX_DONE     = 1u,
  BULK_RX_OVERFLOW = 2u
} bulk_rx_step_status;

_Static_assert(sizeof(os_usb_bulk) == 4u,
               "os_usb_bulk handle must be 4 bytes");
_Static_assert(offsetof(os_usb_bulk_instance, port) == 0u,
               "os_usb_bulk_instance.port must start at offset 0");
_Static_assert(offsetof(usb_bulk_sync_priv, sync) == 0u,
               "usb_bulk_sync_priv.sync must start at offset 0");
_Static_assert(sizeof(usb_bulk_sync_priv) <=
                 sizeof(((struct os_usb_bulk_port *)0)->sync_storage),
               "os_usb_bulk_port.sync_storage too small");
_Static_assert(_Alignof(usb_bulk_sync_priv) <= _Alignof(uint64_t),
               "os_usb_bulk_port.sync_storage alignment mismatch");

static os_typed_registry g_bulk_registry = OS_TYPED_REGISTRY_INIT;

static inline usb_bulk_sync_priv *bulk_priv(struct os_usb_bulk_port *port)
{
  return (usb_bulk_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_bulk_port *bulk_port_from_sync(
  os_typed_dev_sync *sync)
{
  usb_bulk_sync_priv *priv = OS_CONTAINER_OF(sync, usb_bulk_sync_priv, sync);
  return (struct os_usb_bulk_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_usb_bulk_port, sync_storage));
}

static os_typed_listener_slot *bulk_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, usb_bulk_sync_priv, sync)->listener_slot;
}

static void bulk_detach_listener_locked(os_typed_dev_sync *sync)
{
  struct os_usb_bulk_port *port = bulk_port_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
}

static os_result bulk_acquire_op(os_usb_bulk handle,
                                 bool allow_isr,
                                 struct os_usb_bulk_port **out_port,
                                 uint32_t *out_abort_seq)
{
  os_typed_dev_sync *sync = NULL;

  *out_port = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_bulk_registry, handle.v, OS_DOMAIN_USB,
                                 allow_isr, false, out_abort_seq, &sync));
  *out_port = bulk_port_from_sync(sync);
  return OS_RESULT_OK;
}

static void bulk_release_op(struct os_usb_bulk_port *port)
{
  os_typed_session_release_op(&bulk_priv(port)->sync.session);
}

static os_typed_waiter *bulk_wake_all_locked(usb_bulk_sync_priv *priv,
                                             os_typed_wait_outcome outcome)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  os_typed_wq_splice(&tail,
                     os_typed_fifo_gate_abort_all_locked(&priv->tx_gate,
                                                         outcome));
  os_typed_wq_splice(&tail,
                     os_typed_fifo_gate_abort_all_locked(&priv->rx_gate,
                                                         outcome));
  os_typed_wq_splice(&tail,
                     os_typed_wq_harvest_all_locked(&priv->tx_ep_wq, outcome));
  os_typed_wq_splice(&tail,
                     os_typed_wq_harvest_all_locked(&priv->rx_ep_wq, outcome));
  return ready;
}

static void bulk_notify_event(struct os_usb_bulk_port *port, uint32_t events)
{
  usb_bulk_sync_priv *priv;
  os_usb_bulk_listener *cb = NULL;
  void (*cb_fn)(os_usb_bulk_listener *self, uint32_t ev) = NULL;
  uint32_t hit = 0u;
  irqstate_t flags;

  if (port == NULL || events == 0u)
    {
      return;
    }

  priv = bulk_priv(port);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  OS_TYPED_LISTENER_SNAPSHOT(cb, cb_fn, port->listener, on_event);
  if (cb_fn != NULL)
    {
      hit = port->listener_mask & events;
      if (hit == 0u ||
          !os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                      &priv->listener_slot))
        {
          cb = NULL;
          cb_fn = NULL;
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (cb_fn != NULL)
    {
      cb_fn(cb, hit);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

/* =========================================================================
 * RX Pre-Arm Helper (1 active_mps packet in DMA-aligned rx_buf)
 * =========================================================================
 */

static os_result bulk_arm_rx(struct os_usb_bulk_port *port)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  bool should_arm = false;
  uint16_t arm_mps = 0u;
  uint32_t arm_gen = 0u;
  uint32_t arm_ep_gen = 0u;
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->configured && !port->rx_armed && !port->rx_pkt_ready &&
      port->active_mps > 0u)
    {
      port->rx_armed = true;
      priv->rx_arm_err = OS_RESULT_OK;
      arm_mps = port->active_mps;
      arm_gen = port->conn_gen;
      arm_ep_gen = port->ep_out_gen;
      should_arm = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!should_arm)
    {
      return OS_RESULT_OK;
    }

  res = os_usb_dev_ep_rx(port->parent,
                         os_usb_ep_addr_out(port->config.ep_bulk_out),
                         arm_ep_gen,
                         port->config.rx_buf,
                         (uint32_t)arm_mps);
  if (res.code != OS_OK)
    {
      os_result err = usb_class_norm_res(res);
      os_typed_waiter *wake_rx = NULL;
      bool notify_err = false;
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->conn_gen == arm_gen && port->configured)
        {
          port->rx_armed = false;
          priv->rx_arm_err = err;
          wake_rx = os_typed_wq_harvest_all_locked(&priv->rx_ep_wq,
                                                   OS_TYPED_WAIT_WOKEN);
          if (err.code != OS_DISCONNECTED)
            {
              port->rx_error_count =
                os_typed_sat_add_u32(port->rx_error_count, 1u);
              notify_err = true;
            }
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake_rx);
      if (notify_err)
        {
          bulk_notify_event(port, OS_USB_BULK_EV_ERROR);
        }
      return err;
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * USB Function Callbacks (Vendor Bulk / WinUSB, v3 Disconnect-First)
 * =========================================================================
 */

static void bulk_handle_disconnect_or_reset(struct os_usb_bulk_port *port)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  os_typed_waiter *ready;
  bool was_configured;
  irqstate_t flags;

  if (!os_typed_dev_is_inited_or_ready_acq(&priv->sync.slot_state))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_configured = port->configured;
  port->configured = false;
  port->active_mps = 0u;
  port->rx_armed = false;
  port->rx_pkt_ready = false;
  port->rx_pkt_len = 0u;
  priv->rx_arm_err = OS_RESULT_OK;
  port->tx_ep_busy = false;
  port->tx_disconnected = true;
  port->ep_in_gen = 0u;
  port->ep_out_gen = 0u;
  port->conn_gen++;
  ready = bulk_wake_all_locked(priv, OS_TYPED_WAIT_REJECTED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(ready);

  if (was_configured)
    {
      bulk_notify_event(port, OS_USB_BULK_EV_DISCONNECTED);
    }
}

static os_result bulk_fn_set_config(os_usb_function *fn,
                                    bool active,
                                    os_usb_speed speed)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);
  os_usb_dev_port *parent = port->parent;
  uint16_t active_mps;
  uint8_t ep_in;
  uint8_t ep_out;
  uint32_t ep_in_gen = 0u;
  uint32_t ep_out_gen = 0u;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      bulk_handle_disconnect_or_reset(port);
      return OS_RESULT_OK;
    }

  if (parent == NULL || !os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  active_mps = usb_class_active_mps(speed, port->config.fs_mps,
                                    port->config.hs_mps);
  if (active_mps == 0u || (uint32_t)active_mps > port->config.rx_buf_bytes ||
      (uint32_t)active_mps > port->config.tx_buf_bytes)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  res = os_usb_dev_ep_open(parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, active_mps, &ep_in_gen);
  if (res.code != OS_OK)
    {
      return usb_class_norm_res(res);
    }

  res = os_usb_dev_ep_open(parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, active_mps, &ep_out_gen);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(parent, ep_in, ep_in_gen);
      return usb_class_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->configured = true;
  port->active_mps = active_mps;
  port->rx_armed = false;
  port->rx_pkt_ready = false;
  port->rx_pkt_len = 0u;
  priv->rx_arm_err = OS_RESULT_OK;
  port->tx_ep_busy = false;
  port->tx_completed = false;
  port->tx_disconnected = false;
  port->tx_status = OS_RESULT_OK;
  port->ep_in_gen = ep_in_gen;
  port->ep_out_gen = ep_out_gen;
  port->conn_gen++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Pre-arm ep_out immediately so EV_RX_READY fires before recv_packet() */
  (void)bulk_arm_rx(port);
  bulk_notify_event(port, OS_USB_BULK_EV_CONNECTED);
  return OS_RESULT_OK;
}

static void bulk_fn_on_ep_in_done(os_usb_function *fn,
                                  uint8_t ep_in,
                                  uint32_t ep_gen,
                                  uint32_t xferred,
                                  os_result status)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);
  os_typed_waiter *wake_tx = NULL;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->configured && port->ep_in_gen == ep_gen && port->tx_ep_busy)
    {
      port->tx_ep_busy = false;
      port->tx_completed = true;
      port->tx_status = usb_class_norm_res(status);
      if (status.code == OS_OK)
        {
          port->tx_bytes += xferred;
        }
      wake_tx = os_typed_wq_harvest_all_locked(&priv->tx_ep_wq,
                                               OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_tx);
}

static void bulk_fn_on_ep_out_done(os_usb_function *fn,
                                   uint8_t ep_out,
                                   uint32_t ep_gen,
                                   uint32_t xferred,
                                   os_result status)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);
  os_typed_waiter *wake_rx;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || port->ep_out_gen != ep_gen)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  port->rx_armed = false;

  if (status.code != OS_OK)
    {
      port->rx_error_count = os_typed_sat_add_u32(port->rx_error_count, 1u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      (void)bulk_arm_rx(port);
      bulk_notify_event(port, OS_USB_BULK_EV_ERROR);
      return;
    }

  if (xferred > port->config.rx_buf_bytes)
    {
      xferred = port->config.rx_buf_bytes;
    }

  port->rx_pkt_len = xferred;
  port->rx_pkt_ready = true;
  port->rx_bytes += xferred;
  wake_rx = os_typed_wq_harvest_all_locked(&priv->rx_ep_wq,
                                           OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_rx);
  bulk_notify_event(port, OS_USB_BULK_EV_RX_READY);
}

static void bulk_fn_on_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);

  if (os_typed_dev_is_ready_acq(&priv->sync.slot_state) &&
      ep_addr == os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      (void)bulk_arm_rx(port);
    }
}

static void bulk_fn_on_reset(os_usb_function *fn)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);

  bulk_handle_disconnect_or_reset(port);
}

static const os_usb_function_ops g_usb_bulk_fn_ops =
{
  .bind             = NULL,
  .set_config       = bulk_fn_set_config,
  .set_interface    = NULL,
  .get_interface    = NULL,
  .class_setup      = NULL,
  .on_ep_in_done    = bulk_fn_on_ep_in_done,
  .on_ep_out_done   = bulk_fn_on_ep_out_done,
  .on_ep_clear_halt = bulk_fn_on_ep_clear_halt,
  .on_reset         = bulk_fn_on_reset
};

/* =========================================================================
 * Driver Probe & Disconnect-First Two-Pass Family Reset
 * =========================================================================
 */

static bool validate_bulk_config(const os_usb_bulk_family_config_t *cfg,
                                 bool parent_hs,
                                 bool use_dma)
{
  uint32_t dma_align;
  uint32_t max_mps;
  uint32_t min_rx_align;
  usb_class_buf_span spans[2];

  if (cfg == NULL ||
      !usb_class_ep_num_valid(cfg->ep_bulk_in) ||
      !usb_class_ep_num_valid(cfg->ep_bulk_out))
    {
      return false;
    }

  dma_align = os_typed_dma_align_bytes();
  if (!usb_class_validate_bulk_mps(cfg->fs_mps, cfg->hs_mps,
                                   parent_hs, use_dma, dma_align))
    {
      return false;
    }

  max_mps = usb_class_max_mps(cfg->fs_mps, cfg->hs_mps);
  min_rx_align = max_mps > dma_align ? max_mps : dma_align;
  if (!usb_class_buf_valid(cfg->rx_buf, cfg->rx_buf_bytes,
                           max_mps, dma_align, min_rx_align) ||
      !usb_class_buf_valid(cfg->tx_buf, cfg->tx_buf_bytes,
                           max_mps, dma_align, dma_align))
    {
      return false;
    }

  spans[0].ptr = cfg->rx_buf;
  spans[0].bytes = cfg->rx_buf_bytes;
  spans[1].ptr = cfg->tx_buf;
  spans[1].bytes = cfg->tx_buf_bytes;
  return usb_class_check_no_buf_overlap(spans, 2u);
}

static os_result bulk_probe_init_port(os_typed_dev_sync *sync,
                                      os_usb_dev_port *parent,
                                      os_typed_cb_ctx *user_ctx)
{
  const bulk_probe_ctx *bctx = OS_CONTAINER_OF(user_ctx, bulk_probe_ctx, base);
  usb_bulk_sync_priv *priv = OS_CONTAINER_OF(sync, usb_bulk_sync_priv, sync);
  struct os_usb_bulk_port *port = bulk_port_from_sync(sync);

  port->parent = parent;
  port->config = *bctx->cfg;
  port->fn.ops = &g_usb_bulk_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = bctx->cfg->first_interface;
  port->fn.interface_count = 1u;

  os_typed_fifo_gate_init(&priv->tx_gate);
  os_typed_fifo_gate_init(&priv->rx_gate);
  os_typed_wq_init(&priv->tx_ep_wq);
  os_typed_wq_init(&priv->rx_ep_wq);
  priv->rx_arm_err = OS_RESULT_OK;
  return OS_RESULT_OK;
}

static os_result usb_bulk_probe(const os_device_desc *dev)
{
  const os_usb_bulk_family_config_t *cfg;
  os_usb_dev_port *parent;
  struct os_usb_bulk_port *port;
  usb_bulk_sync_priv *priv;
  bulk_probe_ctx bctx;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || dev->family != OS_FAMILY_USB_BULK ||
      dev->parent == NULL || dev->family_config == NULL ||
      dev->runtime == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_class_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_bulk_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_bulk_config(cfg, usb_class_parent_hs_capable(dev->parent),
                            os_usb_dev_uses_dma(parent)))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  port = &((os_usb_bulk_instance *)(uintptr_t)dev->runtime)->port;
  priv = bulk_priv(port);
  bctx.base._tag = 0u;
  bctx.cfg = cfg;

  return usb_class_probe_register(&g_bulk_registry,
                                  (uint8_t *)(uintptr_t)port,
                                  offsetof(struct os_usb_bulk_port,
                                           sync_storage),
                                  offsetof(struct os_usb_bulk_port,
                                           sync_storage),
                                  parent,
                                  &port->fn,
                                  &priv->listener_slot,
                                  bulk_probe_init_port,
                                  NULL,
                                  &bctx.base,
                                  NULL,
                                  NULL);
}

OS_DRIVER_NO_CONFIG(os_usb_bulk_driver, usb_bulk_probe);

static os_typed_waiter *bulk_reset_pass1_locked(os_typed_dev_sync *sync)
{
  usb_bulk_sync_priv *priv = OS_CONTAINER_OF(sync, usb_bulk_sync_priv, sync);

  bulk_detach_listener_locked(sync);
  return bulk_wake_all_locked(priv, OS_TYPED_WAIT_CANCELLED);
}

static void bulk_reset_pass1_drain(os_typed_dev_sync *sync)
{
  struct os_usb_bulk_port *port = bulk_port_from_sync(sync);
  usb_bulk_sync_priv *priv = bulk_priv(port);

  usb_class_reset_pass1_drain(sync, port->parent, &port->fn,
                              &priv->listener_slot);
}

static void bulk_reset_pass2(os_typed_dev_sync *sync)
{
  struct os_usb_bulk_port *port = bulk_port_from_sync(sync);
  usb_bulk_sync_priv *priv = bulk_priv(port);

  if (!os_typed_dev_is_inited_or_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);
  memset(port, 0, offsetof(struct os_usb_bulk_port, sync_storage));
  os_typed_reg_reset_pass2_destroy_listener(sync, &priv->listener_slot);
  os_typed_session_destroy(&sync->session);
}

void os_usb_bulk_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_bulk_registry,
                              bulk_reset_pass1_locked,
                              bulk_reset_pass1_drain,
                              bulk_reset_pass2,
                              NULL);
}

/* =========================================================================
 * Public Session & Packet-Framed I/O API
 * =========================================================================
 */

os_result os_usb_bulk_open_device(const struct os_device_desc *dev,
                                  os_usb_bulk *out)
{
  struct os_usb_bulk_port *port;
  os_result res;

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_USB_BULK, OS_DOMAIN_USB,
                                      out != NULL ? &out->v : NULL));
  port = &((os_usb_bulk_instance *)(uintptr_t)dev->runtime)->port;
  res = os_typed_reg_open_immediate(&g_bulk_registry, &bulk_priv(port)->sync,
                                    OS_DOMAIN_USB, &out->v);
  return res.code == OS_NOT_FOUND ? usb_class_res(OS_UNAVAILABLE) : res;
}

os_result os_usb_bulk_open(const os_usb_bulk_alias *alias, os_usb_bulk *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_USB_BULK_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_USB_BULK, OS_DOMAIN_USB,
                                        &dev));
  return os_usb_bulk_open_device(dev, out);
}

os_result os_usb_bulk_open_path(const char *path, os_usb_bulk *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_USB_BULK_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_USB_BULK,
                                       OS_DOMAIN_USB, &dev));
  return os_usb_bulk_open_device(dev, out);
}

os_result os_usb_bulk_close(os_usb_bulk bulk, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  usb_bulk_sync_priv *priv;
  os_typed_waiter *ready;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_bulk_registry, bulk.v, OS_DOMAIN_USB,
                                  NULL, &sync));
  priv = OS_CONTAINER_OF(sync, usb_bulk_sync_priv, sync);

  flags = spin_lock_irqsave(&sync->session.lock);
  ready = bulk_wake_all_locked(priv, OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(ready);

  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_USB));

  flags = spin_lock_irqsave(&sync->session.lock);
  bulk_detach_listener_locked(sync);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &sync->session.lock, &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

static os_result bulk_check_conn_locked(usb_bulk_sync_priv *priv,
                                        uintptr_t tag,
                                        uint32_t start_abort,
                                        bool post_grant)
{
  struct os_usb_bulk_port *port = bulk_port_from_sync(&priv->sync);
  bulk_conn_snap *snap = (bulk_conn_snap *)tag;

  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort))
    {
      return usb_class_res(OS_CANCELLED);
    }

  if (!port->configured)
    {
      return usb_class_res(OS_DISCONNECTED);
    }

  if (post_grant)
    {
      snap->conn_gen = port->conn_gen;
      snap->ep_in_gen = port->ep_in_gen;
      snap->active_mps = port->active_mps;
    }

  return OS_RESULT_OK;
}

static os_result bulk_tx_gate_check_locked(os_typed_fifo_gate *gate,
                                           uintptr_t tag,
                                           uint32_t check_arg,
                                           bool post_grant)
{
  return bulk_check_conn_locked(
    OS_CONTAINER_OF(gate, usb_bulk_sync_priv, tx_gate),
    tag, check_arg, post_grant);
}

static os_result bulk_rx_gate_check_locked(os_typed_fifo_gate *gate,
                                           uintptr_t tag,
                                           uint32_t check_arg,
                                           bool post_grant)
{
  return bulk_check_conn_locked(
    OS_CONTAINER_OF(gate, usb_bulk_sync_priv, rx_gate),
    tag, check_arg, post_grant);
}

os_result os_usb_bulk_send_packet(os_usb_bulk bulk,
                                  const uint8_t *buf,
                                  uint32_t len,
                                  uint32_t flags_mask,
                                  os_deadline deadline,
                                  uint32_t *out_sent)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  bulk_conn_snap snap = { 0u, 0u, 0u };
  usb_stream_tx_ctx tx_ctx;
  uint32_t start_abort = 0u;
  uint32_t total_sent = 0u;
  os_result res;

  if (out_sent != NULL)
    {
      *out_sent = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if ((len > 0u && buf == NULL) ||
      (flags_mask & ~(uint32_t)OS_USB_BULK_TX_AUTO_ZLP) != 0u)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(bulk_acquire_op(bulk, false, &port, &start_abort));
  priv = bulk_priv(port);

  res = usb_class_gate_acquire(&priv->tx_gate, &priv->sync.session,
                               &port->configured, start_abort, deadline,
                               bulk_tx_gate_check_locked, (uintptr_t)&snap);
  if (res.code != OS_OK)
    {
      bulk_release_op(port);
      return res;
    }

  tx_ctx.session = &priv->sync.session;
  tx_ctx.tx_ep_wq = &priv->tx_ep_wq;
  tx_ctx.parent = port->parent;
  tx_ctx.configured = &port->configured;
  tx_ctx.conn_gen = &port->conn_gen;
  tx_ctx.extra_gen = NULL;
  tx_ctx.tx_ep_busy = &port->tx_ep_busy;
  tx_ctx.tx_completed = &port->tx_completed;
  tx_ctx.tx_disconnected = &port->tx_disconnected;
  tx_ctx.tx_status = &port->tx_status;
  tx_ctx.start_abort = start_abort;
  tx_ctx.start_conn_gen = snap.conn_gen;
  tx_ctx.start_extra_gen = 0u;
  tx_ctx.start_ep_gen = snap.ep_in_gen;
  tx_ctx.ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  tx_ctx.extra_gen_err_code = OS_UNAVAILABLE;

  res = usb_stream_send_buf(&tx_ctx, port->config.tx_buf,
                            port->config.tx_buf_bytes, snap.active_mps,
                            buf, len,
                            (flags_mask & OS_USB_BULK_TX_AUTO_ZLP) != 0u,
                            true, deadline, &total_sent);

  os_typed_fifo_gate_release(&priv->tx_gate, &priv->sync.session.lock);

  if (out_sent != NULL)
    {
      *out_sent = total_sent;
    }

  if (res.code == OS_OK)
    {
      bulk_notify_event(port, OS_USB_BULK_EV_TX_DONE);
    }

  bulk_release_op(port);
  return res;
}

static bool bulk_rx_not_ready_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const bulk_rx_wait_ctx *ctx = (const bulk_rx_wait_ctx *)arg;
  (void)q;
  return !ctx->port->rx_pkt_ready &&
         bulk_priv(ctx->port)->rx_arm_err.code == OS_OK &&
         ctx->port->configured &&
         ctx->port->conn_gen == ctx->start_conn_gen &&
         !os_typed_session_is_aborted_locked(ctx->session, ctx->start_abort);
}

/* Consume a ready OUT packet, preserving USB transfer boundaries and draining
 * trailing packets on overflow until the terminating short packet / ZLP.
 */
static bulk_rx_step_status bulk_consume_rx_pkt_locked(
  struct os_usb_bulk_port *port,
  uint8_t *buf,
  uint32_t cap,
  uint16_t active_mps,
  uint32_t *io_total,
  bool *io_overflowing)
{
  uint32_t pkt_len = port->rx_pkt_len;
  bool is_short = (pkt_len < (uint32_t)active_mps);

  if (!(*io_overflowing))
    {
      if (pkt_len <= cap - *io_total)
        {
          if (pkt_len > 0u)
            {
              memcpy(buf + *io_total, port->config.rx_buf, pkt_len);
              *io_total += pkt_len;
            }
        }
      else
        {
          *io_overflowing = true;
        }
    }

  port->rx_pkt_ready = false;
  port->rx_pkt_len = 0u;

  if (*io_overflowing)
    {
      return is_short ? BULK_RX_OVERFLOW : BULK_RX_CONTINUE;
    }

  return (is_short || *io_total == cap) ? BULK_RX_DONE : BULK_RX_CONTINUE;
}

os_result os_usb_bulk_recv_packet(os_usb_bulk bulk,
                                  uint8_t *buf,
                                  uint32_t cap,
                                  os_deadline deadline,
                                  uint32_t *out_len)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  bulk_conn_snap snap = { 0u, 0u, 0u };
  bulk_rx_wait_ctx wctx;
  uint32_t start_abort = 0u;
  uint32_t total = 0u;
  bool overflowing = false;
  os_result res;

  if (out_len != NULL)
    {
      *out_len = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (out_len == NULL || (cap > 0u && buf == NULL))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(bulk_acquire_op(bulk, false, &port, &start_abort));
  priv = bulk_priv(port);

  res = usb_class_gate_acquire(&priv->rx_gate, &priv->sync.session,
                               &port->configured, start_abort, deadline,
                               bulk_rx_gate_check_locked, (uintptr_t)&snap);
  if (res.code != OS_OK)
    {
      bulk_release_op(port);
      return res;
    }

  /* Ensure ep_out is armed if no pre-received packet is waiting */
  res = bulk_arm_rx(port);
  if (res.code == OS_OK)
    {
      wctx.port = port;
      wctx.session = &priv->sync.session;
      wctx.start_abort = start_abort;
      wctx.start_conn_gen = snap.conn_gen;

      for (;;)
        {
          bulk_rx_step_status step;
          os_result arm_res;
          irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

          res = os_typed_wq_wait_deadline_locked(&priv->rx_ep_wq,
                                                 &priv->sync.session.lock,
                                                 &flags, 0u,
                                                 bulk_rx_not_ready_locked,
                                                 (uintptr_t)&wctx,
                                                 deadline, OS_DOMAIN_USB);
          if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                 start_abort))
            {
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              res = usb_class_res(OS_CANCELLED);
              break;
            }
          if (!port->configured || port->conn_gen != snap.conn_gen)
            {
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              res = usb_class_res(OS_DISCONNECTED);
              break;
            }
          if (!port->rx_pkt_ready)
            {
              if (priv->rx_arm_err.code != OS_OK)
                {
                  res = priv->rx_arm_err;
                }
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              break;
            }

          step = bulk_consume_rx_pkt_locked(port, buf, cap, snap.active_mps,
                                            &total, &overflowing);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          /* Always re-arm OUT EP for either continuation or next message */
          arm_res = bulk_arm_rx(port);

          if (step == BULK_RX_DONE)
            {
              res = OS_RESULT_OK;
              break;
            }
          if (step == BULK_RX_OVERFLOW)
            {
              total = 0u;
              res = usb_class_res(OS_NO_MEMORY);
              break;
            }
          if (arm_res.code != OS_OK)
            {
              res = arm_res;
              break;
            }
        }
    }

  os_typed_fifo_gate_release(&priv->rx_gate, &priv->sync.session.lock);

  if (res.code == OS_OK)
    {
      *out_len = total;
    }

  bulk_release_op(port);
  return res;
}

static os_typed_waiter *bulk_abort_hook_locked(os_typed_session *sess,
                                               os_typed_cb_ctx *ctx)
{
  os_typed_dev_sync *sync = OS_CONTAINER_OF(sess, os_typed_dev_sync, session);
  usb_bulk_sync_priv *priv = OS_CONTAINER_OF(sync, usb_bulk_sync_priv, sync);

  (void)ctx;
  return bulk_wake_all_locked(priv, OS_TYPED_WAIT_CANCELLED);
}

os_result os_usb_bulk_abort(os_usb_bulk bulk)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  os_result res;

  OS_TRY(bulk_acquire_op(bulk, true, &port, NULL));
  priv = bulk_priv(port);

  res = os_typed_session_abort(&priv->sync.session, bulk.v, OS_DOMAIN_USB,
                               bulk_abort_hook_locked, NULL);

  bulk_release_op(port);
  return res;
}

os_result os_usb_bulk_get_info(os_usb_bulk bulk, os_usb_bulk_info *out)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(bulk_acquire_op(bulk, true, &port, NULL));
  priv = bulk_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->rx_buf_bytes = port->config.rx_buf_bytes;
  out->tx_buf_bytes = port->config.tx_buf_bytes;
  out->max_packet_size = usb_class_max_mps(port->config.fs_mps,
                                           port->config.hs_mps);
  out->interface_number = port->config.first_interface;
  out->in_ep = os_usb_ep_addr_in(port->config.ep_bulk_in);
  out->out_ep = os_usb_ep_addr_out(port->config.ep_bulk_out);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  bulk_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_bulk_get_state(os_usb_bulk bulk, os_usb_bulk_state *out)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(bulk_acquire_op(bulk, true, &port, NULL));
  priv = bulk_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->configured = port->configured;
  out->rx_packet_ready = port->rx_pkt_ready;
  out->active_mps = port->active_mps;
  out->rx_packet_len = port->rx_pkt_ready ? port->rx_pkt_len : 0u;
  out->rx_bytes = port->rx_bytes;
  out->tx_bytes = port->tx_bytes;
  out->rx_error_count = port->rx_error_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  bulk_release_op(port);
  return OS_RESULT_OK;
}

static void bulk_install_listener_locked(os_typed_dev_sync *sync,
                                         os_typed_cb_ctx *cb_ctx)
{
  const bulk_listener_install *inst =
    OS_CONTAINER_OF(cb_ctx, bulk_listener_install, base);
  struct os_usb_bulk_port *port = bulk_port_from_sync(sync);

  if (inst->listener != NULL && inst->event_mask != 0u)
    {
      port->listener = inst->listener;
      port->listener_mask = inst->event_mask;
    }
}

static const os_typed_listener_update_ops g_bulk_listener_ops =
{
  .get_slot             = bulk_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = bulk_detach_listener_locked,
  .install_locked       = bulk_install_listener_locked,
  .post_change_unlocked = NULL
};

os_result os_usb_bulk_set_listener(os_usb_bulk bulk,
                                   os_usb_bulk_listener *listener,
                                   uint32_t event_mask)
{
  bulk_listener_install inst;
  bool has_listener;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && event_mask != 0u && listener->on_event == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  has_listener = (listener != NULL && event_mask != 0u);
  inst.base._tag = 0u;
  inst.listener = listener;
  inst.event_mask = event_mask;

  return os_typed_reg_set_listener(&g_bulk_registry, bulk.v, OS_DOMAIN_USB,
                                   event_mask, OS_USB_BULK_EV_ALL,
                                   has_listener, &g_bulk_listener_ops,
                                   &inst.base);
}
