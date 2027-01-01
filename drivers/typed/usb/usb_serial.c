#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/console/console_ctx_internal.h>
#include <drivers/typed/usb/usb_class_common.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_serial.h>
#include <string.h>

#define USB_SERIAL_CONSOLE_EVENTS \
  (OS_USB_SERIAL_EV_RX_READY | OS_USB_SERIAL_EV_ERROR)

typedef struct usb_serial_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_fifo_gate     tx_gate;
  os_typed_wait_queue    tx_ep_wq;
  os_typed_wait_queue    rx_wq;
  os_typed_wait_queue    drain_wq;
  os_result              tx_status;
  os_result              rx_arm_err;
  uint32_t               rx_error_count;
  uint32_t               dtr_gen;
  uint32_t               ep_in_gen;
  uint32_t               ep_out_gen;
} usb_serial_sync_priv;

typedef struct serial_probe_ctx
{
  os_typed_cb_ctx                     base;
  const os_usb_serial_family_config_t *cfg;
} serial_probe_ctx;

typedef struct serial_rx_arm_plan
{
  bool     should_arm;
  uint16_t mps;
  uint32_t conn_gen;
  uint32_t ep_out_gen;
} serial_rx_arm_plan;

typedef struct serial_tx_snap
{
  uint32_t conn_gen;
  uint32_t dtr_gen;
  uint32_t ep_in_gen;
  uint16_t active_mps;
} serial_tx_snap;

typedef struct serial_wait_ctx
{
  struct os_usb_serial_port *port;
  usb_serial_sync_priv      *priv;
  uint32_t                   start_abort;
} serial_wait_ctx;

typedef struct serial_listener_install
{
  os_typed_cb_ctx         base;
  os_usb_serial_listener *listener;
  uint32_t                event_mask;
} serial_listener_install;

typedef struct usb_serial_console_ctx
{
  os_console_transport_base base;
  os_usb_serial_listener    serial_listener;
} usb_serial_console_ctx;

_Static_assert(offsetof(usb_serial_console_ctx, base) == 0u,
               "usb_serial_console_ctx.base must be first member");
_Static_assert(sizeof(usb_serial_console_ctx) <=
                 sizeof(((os_console_transport_ctx *)0)->priv_storage),
               "os_console_transport_ctx.priv_storage too small for usb_serial");
_Static_assert(_Alignof(usb_serial_console_ctx) <= _Alignof(uint64_t),
               "usb_serial_console_ctx alignment mismatch");

_Static_assert(sizeof(os_usb_serial) == 4u,
               "os_usb_serial handle must be 4 bytes");
_Static_assert(offsetof(os_usb_serial_instance, port) == 0u,
               "os_usb_serial_instance.port must start at offset 0");
_Static_assert(offsetof(usb_serial_sync_priv, sync) == 0u,
               "usb_serial_sync_priv.sync must start at offset 0");
_Static_assert(sizeof(usb_serial_sync_priv) <=
                 sizeof(((struct os_usb_serial_port *)0)->sync_storage),
               "os_usb_serial_port.sync_storage too small");
_Static_assert(_Alignof(usb_serial_sync_priv) <= _Alignof(uint64_t),
               "os_usb_serial_port.sync_storage alignment mismatch");

static os_typed_registry g_serial_registry = OS_TYPED_REGISTRY_INIT;

static inline usb_serial_sync_priv *serial_priv(
  struct os_usb_serial_port *port)
{
  return (usb_serial_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_serial_port *serial_port_from_sync(
  os_typed_dev_sync *sync)
{
  usb_serial_sync_priv *priv =
    OS_CONTAINER_OF(sync, usb_serial_sync_priv, sync);
  return (struct os_usb_serial_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_usb_serial_port, sync_storage));
}

static os_typed_listener_slot *serial_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, usb_serial_sync_priv, sync)->listener_slot;
}

static void serial_detach_listener_locked(os_typed_dev_sync *sync)
{
  struct os_usb_serial_port *port = serial_port_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
}

static os_result serial_acquire_op(os_usb_serial handle,
                                   bool allow_isr,
                                   struct os_usb_serial_port **out_port,
                                   uint32_t *out_abort_seq)
{
  os_typed_dev_sync *sync = NULL;

  *out_port = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_serial_registry, handle.v, OS_DOMAIN_USB,
                                 allow_isr, false, out_abort_seq, &sync));
  *out_port = serial_port_from_sync(sync);
  return OS_RESULT_OK;
}

static void serial_release_op(struct os_usb_serial_port *port)
{
  os_typed_session_release_op(&serial_priv(port)->sync.session);
}

static os_typed_waiter *serial_wake_all_locked(usb_serial_sync_priv *priv,
                                               os_typed_wait_outcome outcome)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  os_typed_wq_splice(&tail,
                     os_typed_fifo_gate_abort_all_locked(&priv->tx_gate,
                                                         outcome));
  os_typed_wq_splice(&tail,
                     os_typed_wq_harvest_all_locked(&priv->tx_ep_wq, outcome));
  os_typed_wq_splice(&tail,
                     os_typed_wq_harvest_all_locked(&priv->rx_wq, outcome));
  os_typed_wq_splice(&tail,
                     os_typed_wq_harvest_all_locked(&priv->drain_wq, outcome));
  return ready;
}

static void serial_notify_event(struct os_usb_serial_port *port,
                                uint32_t events)
{
  usb_serial_sync_priv *priv;
  os_usb_serial_listener *cb = NULL;
  void (*cb_fn)(os_usb_serial_listener *self, uint32_t ev) = NULL;
  uint32_t hit = 0u;
  irqstate_t flags;

  if (port == NULL || events == 0u)
    {
      return;
    }

  priv = serial_priv(port);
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
 * RX Ring Helpers & Hardware NAK Backpressure
 * =========================================================================
 */

static uint32_t ring_push_locked(struct os_usb_serial_port *port,
                                 const uint8_t *src,
                                 uint32_t len)
{
  uint32_t cap = port->config.rx_ring_bytes;
  uint32_t free_bytes = cap - port->rx_count;
  uint32_t n = len < free_bytes ? len : free_bytes;
  uint32_t first;

  if (n == 0u)
    {
      return 0u;
    }

  first = cap - port->rx_head;
  if (n <= first)
    {
      memcpy(port->config.rx_ring_buf + port->rx_head, src, n);
    }
  else
    {
      memcpy(port->config.rx_ring_buf + port->rx_head, src, first);
      memcpy(port->config.rx_ring_buf, src + first, n - first);
    }

  port->rx_head = (n < first) ? (port->rx_head + n) : (n - first);
  port->rx_count += n;
  return n;
}

static uint32_t ring_pop_locked(struct os_usb_serial_port *port,
                                uint8_t *dst,
                                uint32_t cap)
{
  uint32_t ring_cap = port->config.rx_ring_bytes;
  uint32_t n = cap < port->rx_count ? cap : port->rx_count;
  uint32_t first;

  if (n == 0u)
    {
      return 0u;
    }

  first = ring_cap - port->rx_tail;
  if (n <= first)
    {
      memcpy(dst, port->config.rx_ring_buf + port->rx_tail, n);
    }
  else
    {
      memcpy(dst, port->config.rx_ring_buf + port->rx_tail, first);
      memcpy(dst + first, port->config.rx_ring_buf, n - first);
    }

  port->rx_tail = (n < first) ? (port->rx_tail + n) : (n - first);
  port->rx_count -= n;
  return n;
}

static void serial_arm_rx_plan_locked(struct os_usb_serial_port *port,
                                      bool require_paused,
                                      bool count_backpressure,
                                      serial_rx_arm_plan *plan)
{
  usb_serial_sync_priv *priv = serial_priv(port);

  plan->should_arm = false;
  plan->mps = 0u;
  plan->conn_gen = 0u;
  plan->ep_out_gen = 0u;

  if (!port->configured || port->rx_armed || port->active_mps == 0u ||
      (require_paused && !port->rx_paused))
    {
      return;
    }

  if ((port->config.rx_ring_bytes - port->rx_count) >=
      (uint32_t)port->active_mps)
    {
      port->rx_armed = true;
      port->rx_paused = false;
      priv->rx_arm_err = OS_RESULT_OK;
      plan->mps = port->active_mps;
      plan->conn_gen = port->conn_gen;
      plan->ep_out_gen = priv->ep_out_gen;
      plan->should_arm = true;
    }
  else if (!require_paused)
    {
      port->rx_paused = true;
      if (count_backpressure)
        {
          port->rx_backpressure_count =
            os_typed_sat_add_u32(port->rx_backpressure_count, 1u);
        }
    }
}

static os_result serial_arm_rx_submit(struct os_usb_serial_port *port,
                                      const serial_rx_arm_plan *plan)
{
  os_result res;

  if (!plan->should_arm)
    {
      return OS_RESULT_OK;
    }

  res = os_usb_dev_ep_rx(port->parent,
                         os_usb_ep_addr_out(port->config.ep_bulk_out),
                         plan->ep_out_gen,
                         port->config.rx_pkt_buf,
                         (uint32_t)plan->mps);
  if (res.code != OS_OK)
    {
      usb_serial_sync_priv *priv = serial_priv(port);
      os_result err = usb_class_norm_res(res);
      os_typed_waiter *wake_rx = NULL;
      bool notify_err = false;
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

      if (port->conn_gen == plan->conn_gen && port->configured)
        {
          port->rx_armed = false;
          port->rx_paused = true;
          priv->rx_arm_err = err;
          wake_rx = os_typed_wq_harvest_all_locked(&priv->rx_wq,
                                                   OS_TYPED_WAIT_WOKEN);
          if (err.code != OS_DISCONNECTED)
            {
              priv->rx_error_count =
                os_typed_sat_add_u32(priv->rx_error_count, 1u);
              notify_err = true;
            }
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake_rx);
      if (notify_err)
        {
          serial_notify_event(port, OS_USB_SERIAL_EV_ERROR);
        }
      return err;
    }

  return OS_RESULT_OK;
}

static void serial_try_arm_rx(struct os_usb_serial_port *port,
                              bool count_backpressure)
{
  usb_serial_sync_priv *priv = serial_priv(port);
  serial_rx_arm_plan plan;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  serial_arm_rx_plan_locked(port, false, count_backpressure, &plan);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  (void)serial_arm_rx_submit(port, &plan);
}

/* =========================================================================
 * USB Function Callbacks (CDC-ACM, Protected by v3 Disconnect-First)
 * =========================================================================
 */

static void serial_handle_disconnect_or_reset(struct os_usb_serial_port *port)
{
  usb_serial_sync_priv *priv = serial_priv(port);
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
  port->dtr = false;
  port->rts = false;
  port->active_mps = 0u;
  port->rx_head = 0u;
  port->rx_tail = 0u;
  port->rx_count = 0u;
  port->rx_armed = false;
  port->rx_paused = false;
  port->tx_ep_busy = false;
  port->tx_disconnected = true;
  priv->rx_arm_err = OS_RESULT_OK;
  priv->ep_in_gen = 0u;
  priv->ep_out_gen = 0u;
  priv->dtr_gen++;
  port->conn_gen++;
  ready = serial_wake_all_locked(priv, OS_TYPED_WAIT_REJECTED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(ready);

  if (was_configured)
    {
      serial_notify_event(port, OS_USB_SERIAL_EV_DISCONNECTED);
    }
}

static os_result serial_fn_set_config(os_usb_function *fn,
                                      bool active,
                                      os_usb_speed speed)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);
  os_usb_dev_port *parent = port->parent;
  uint16_t active_mps;
  uint8_t ep_int;
  uint8_t ep_in;
  uint8_t ep_out;
  uint32_t ep_int_gen = 0u;
  uint32_t ep_in_gen = 0u;
  uint32_t ep_out_gen = 0u;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      serial_handle_disconnect_or_reset(port);
      return OS_RESULT_OK;
    }

  if (parent == NULL || !os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  active_mps = usb_class_active_mps(speed, port->config.fs_mps,
                                    port->config.hs_mps);
  if (active_mps == 0u || (uint32_t)active_mps > port->config.rx_pkt_bytes ||
      (uint32_t)active_mps > port->config.tx_buf_bytes)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  res = os_usb_dev_ep_open(parent, fn, ep_int,
                           OS_USB_EP_TYPE_INTERRUPT, OS_USB_INT_DEFAULT_MPS,
                           &ep_int_gen);
  if (res.code != OS_OK)
    {
      return usb_class_norm_res(res);
    }

  res = os_usb_dev_ep_open(parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, active_mps, &ep_in_gen);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(parent, ep_int, ep_int_gen);
      return usb_class_norm_res(res);
    }

  res = os_usb_dev_ep_open(parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, active_mps, &ep_out_gen);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(parent, ep_in, ep_in_gen);
      os_usb_dev_ep_close(parent, ep_int, ep_int_gen);
      return usb_class_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->configured = true;
  port->active_mps = active_mps;
  port->dtr = false;
  port->rts = false;
  port->rx_head = 0u;
  port->rx_tail = 0u;
  port->rx_count = 0u;
  port->rx_armed = false;
  port->rx_paused = false;
  port->tx_ep_busy = false;
  port->tx_completed = false;
  port->tx_disconnected = false;
  priv->tx_status = OS_RESULT_OK;
  priv->rx_arm_err = OS_RESULT_OK;
  priv->ep_in_gen = ep_in_gen;
  priv->ep_out_gen = ep_out_gen;
  priv->dtr_gen++;
  port->conn_gen++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  serial_try_arm_rx(port, true);
  serial_notify_event(port, OS_USB_SERIAL_EV_CONNECTED);
  return OS_RESULT_OK;
}

static os_result serial_fn_class_setup(os_usb_function *fn,
                                       const os_usb_setup_packet *setup,
                                       uint8_t *data,
                                       uint32_t data_len,
                                       uint32_t *out_len)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);
  bool is_in = (setup->bm_request_type & OS_USB_REQ_DIR_MASK) ==
               OS_USB_REQ_DIR_IN;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  if ((setup->bm_request_type & OS_USB_REQ_RECIP_MASK) !=
        OS_USB_REQ_RECIP_INTERFACE ||
      setup->w_index != (uint16_t)port->config.first_interface)
    {
      return usb_class_res(OS_UNSUPPORTED);
    }

  switch (setup->b_request)
    {
      case OS_USB_CDC_REQ_SET_LINE_CODING:
        {
          os_usb_serial_line_coding lc;

          if (is_in || setup->w_value != 0u || data == NULL || data_len != 7u)
            {
              return usb_class_res(OS_INVALID_ARGUMENT);
            }

          lc.baudrate = os_usb_get_le32(&data[0]);
          lc.stop_bits = data[4];
          lc.parity = (os_usb_serial_parity)data[5];
          lc.data_bits = data[6];

          if (lc.stop_bits > 2u ||
              (uint32_t)lc.parity > (uint32_t)OS_USB_SERIAL_PARITY_SPACE ||
              (lc.data_bits != 5u && lc.data_bits != 6u &&
               lc.data_bits != 7u && lc.data_bits != 8u &&
               lc.data_bits != 16u))
            {
              return usb_class_res(OS_INVALID_ARGUMENT);
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          port->line = lc;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          serial_notify_event(port, OS_USB_SERIAL_EV_LINE_CODING);
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_GET_LINE_CODING:
        {
          os_usb_serial_line_coding lc;

          if (!is_in || setup->w_value != 0u || data == NULL ||
              data_len < 7u || out_len == NULL)
            {
              return usb_class_res(OS_INVALID_ARGUMENT);
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          lc = port->line;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          os_usb_put_le32(&data[0], lc.baudrate);
          data[4] = lc.stop_bits;
          data[5] = (uint8_t)lc.parity;
          data[6] = lc.data_bits;
          *out_len = 7u;
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_SET_CONTROL_LINE_STATE:
        {
          bool new_dtr;
          bool new_rts;
          os_typed_waiter *wake_tx = NULL;
          os_usb_dev_port *abort_parent = NULL;
          uint32_t abort_ep_gen = 0u;

          if (is_in || setup->w_length != 0u)
            {
              return usb_class_res(OS_INVALID_ARGUMENT);
            }

          new_dtr = (setup->w_value & OS_USB_CDC_CLS_DTR) != 0u;
          new_rts = (setup->w_value & OS_USB_CDC_CLS_RTS) != 0u;
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (port->configured && port->config.require_dtr &&
              port->dtr && !new_dtr)
            {
              priv->dtr_gen++;
              wake_tx = os_typed_wq_harvest_all_locked(&priv->tx_ep_wq,
                                                       OS_TYPED_WAIT_REJECTED);
              if (port->tx_ep_busy)
                {
                  abort_parent = port->parent;
                  abort_ep_gen = priv->ep_in_gen;
                }
            }
          port->dtr = new_dtr;
          port->rts = new_rts;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          os_typed_wq_post(wake_tx);
          if (abort_parent != NULL)
            {
              os_usb_dev_ep_abort(abort_parent,
                                  os_usb_ep_addr_in(port->config.ep_bulk_in),
                                  abort_ep_gen);
            }
          serial_notify_event(port, OS_USB_SERIAL_EV_LINE_STATE);
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_SEND_BREAK:
        return (is_in || setup->w_length != 0u)
                 ? usb_class_res(OS_INVALID_ARGUMENT)
                 : OS_RESULT_OK;

      default:
        return usb_class_res(OS_UNSUPPORTED);
    }
}

static void serial_fn_on_ep_in_done(os_usb_function *fn,
                                    uint8_t ep_in,
                                    uint32_t ep_gen,
                                    uint32_t xferred,
                                    os_result status)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);
  os_typed_waiter *wake_tx = NULL;
  os_typed_waiter *wake_drain = NULL;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->configured && priv->ep_in_gen == ep_gen && port->tx_ep_busy)
    {
      port->tx_ep_busy = false;
      port->tx_completed = true;
      priv->tx_status = usb_class_norm_res(status);
      if (status.code == OS_OK)
        {
          port->tx_bytes += xferred;
        }
      wake_tx = os_typed_wq_harvest_all_locked(&priv->tx_ep_wq,
                                               OS_TYPED_WAIT_WOKEN);
      if (!os_typed_fifo_gate_is_locked(&priv->tx_gate))
        {
          wake_drain = os_typed_wq_harvest_all_locked(&priv->drain_wq,
                                                      OS_TYPED_WAIT_WOKEN);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_tx);
  os_typed_wq_post(wake_drain);
}

static void serial_fn_on_ep_out_done(os_usb_function *fn,
                                     uint8_t ep_out,
                                     uint32_t ep_gen,
                                     uint32_t xferred,
                                     os_result status)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);
  os_typed_waiter *wake_rx = NULL;
  serial_rx_arm_plan plan;
  uint32_t copied = 0u;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || priv->ep_out_gen != ep_gen)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  port->rx_armed = false;

  if (status.code != OS_OK)
    {
      priv->rx_error_count = os_typed_sat_add_u32(priv->rx_error_count, 1u);
      serial_arm_rx_plan_locked(port, false, true, &plan);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      (void)serial_arm_rx_submit(port, &plan);
      serial_notify_event(port, OS_USB_SERIAL_EV_ERROR);
      return;
    }

  if (xferred > port->config.rx_pkt_bytes)
    {
      xferred = port->config.rx_pkt_bytes;
    }

  if (xferred > 0u)
    {
      copied = ring_push_locked(port, port->config.rx_pkt_buf, xferred);
      port->rx_bytes += copied;
      if (copied > 0u)
        {
          wake_rx = os_typed_wq_harvest_all_locked(&priv->rx_wq,
                                                   OS_TYPED_WAIT_WOKEN);
        }
    }

  /* Hardware NAK backpressure: only re-arm OUT EP when ring_free >= active_mps */
  serial_arm_rx_plan_locked(port, false, true, &plan);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  (void)serial_arm_rx_submit(port, &plan);

  if (copied > 0u)
    {
      os_typed_wq_post(wake_rx);
      serial_notify_event(port, OS_USB_SERIAL_EV_RX_READY);
    }
}

static void serial_fn_on_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);

  if (os_typed_dev_is_ready_acq(&priv->sync.slot_state) &&
      ep_addr == os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      serial_try_arm_rx(port, false);
    }
}

static void serial_fn_on_reset(os_usb_function *fn)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);

  serial_handle_disconnect_or_reset(port);
}

static const os_usb_function_ops g_usb_serial_fn_ops =
{
  .bind             = NULL,
  .set_config       = serial_fn_set_config,
  .set_interface    = NULL,
  .get_interface    = NULL,
  .class_setup      = serial_fn_class_setup,
  .on_ep_in_done    = serial_fn_on_ep_in_done,
  .on_ep_out_done   = serial_fn_on_ep_out_done,
  .on_ep_clear_halt = serial_fn_on_ep_clear_halt,
  .on_reset         = serial_fn_on_reset
};

/* =========================================================================
 * Driver Probe & Disconnect-First Two-Pass Family Reset
 * =========================================================================
 */

static bool validate_serial_config(const os_usb_serial_family_config_t *cfg,
                                   bool parent_hs,
                                   bool use_dma)
{
  uint32_t dma_align;
  uint32_t max_mps;
  uint32_t min_pkt_align;
  usb_class_buf_span spans[3];

  if (cfg == NULL || cfg->interface_count != 2u ||
      !usb_class_ep_num_valid(cfg->ep_int_in) ||
      !usb_class_ep_num_valid(cfg->ep_bulk_in) ||
      !usb_class_ep_num_valid(cfg->ep_bulk_out) ||
      cfg->ep_int_in == cfg->ep_bulk_in)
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
  min_pkt_align = max_mps > dma_align ? max_mps : dma_align;
  if (!usb_class_buf_valid(cfg->rx_pkt_buf, cfg->rx_pkt_bytes,
                           max_mps, dma_align, min_pkt_align) ||
      !usb_class_buf_valid(cfg->rx_ring_buf, cfg->rx_ring_bytes,
                           max_mps, dma_align, 0u) ||
      !usb_class_buf_valid(cfg->tx_buf, cfg->tx_buf_bytes,
                           max_mps, dma_align, dma_align))
    {
      return false;
    }

  spans[0].ptr = cfg->rx_pkt_buf;
  spans[0].bytes = cfg->rx_pkt_bytes;
  spans[1].ptr = cfg->rx_ring_buf;
  spans[1].bytes = cfg->rx_ring_bytes;
  spans[2].ptr = cfg->tx_buf;
  spans[2].bytes = cfg->tx_buf_bytes;
  return usb_class_check_no_buf_overlap(spans, 3u);
}

static os_result serial_probe_init_port(os_typed_dev_sync *sync,
                                        os_usb_dev_port *parent,
                                        os_typed_cb_ctx *user_ctx)
{
  const serial_probe_ctx *sctx =
    OS_CONTAINER_OF(user_ctx, serial_probe_ctx, base);
  usb_serial_sync_priv *priv =
    OS_CONTAINER_OF(sync, usb_serial_sync_priv, sync);
  struct os_usb_serial_port *port = serial_port_from_sync(sync);

  port->parent = parent;
  port->config = *sctx->cfg;
  port->line.baudrate = UINT32_C(115200);
  port->line.stop_bits = 0u;
  port->line.parity = OS_USB_SERIAL_PARITY_NONE;
  port->line.data_bits = 8u;

  port->fn.ops = &g_usb_serial_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = sctx->cfg->first_interface;
  port->fn.interface_count = sctx->cfg->interface_count;

  os_typed_fifo_gate_init(&priv->tx_gate);
  os_typed_wq_init(&priv->tx_ep_wq);
  os_typed_wq_init(&priv->rx_wq);
  os_typed_wq_init(&priv->drain_wq);
  priv->tx_status = OS_RESULT_OK;
  priv->rx_arm_err = OS_RESULT_OK;
  priv->rx_error_count = 0u;
  priv->dtr_gen = 0u;
  priv->ep_in_gen = 0u;
  priv->ep_out_gen = 0u;
  return OS_RESULT_OK;
}

static os_result usb_serial_probe(const os_device_desc *dev)
{
  const os_usb_serial_family_config_t *cfg;
  os_usb_dev_port *parent;
  struct os_usb_serial_port *port;
  usb_serial_sync_priv *priv;
  serial_probe_ctx sctx;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || dev->family != OS_FAMILY_USB_SERIAL ||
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

  cfg = (const os_usb_serial_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_serial_config(cfg, usb_class_parent_hs_capable(dev->parent),
                              os_usb_dev_uses_dma(parent)))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  port = &((os_usb_serial_instance *)(uintptr_t)dev->runtime)->port;
  priv = serial_priv(port);
  sctx.base._tag = 0u;
  sctx.cfg = cfg;

  return usb_class_probe_register(&g_serial_registry,
                                  (uint8_t *)(uintptr_t)port,
                                  offsetof(struct os_usb_serial_port,
                                           sync_storage),
                                  offsetof(struct os_usb_serial_port,
                                           sync_storage),
                                  parent,
                                  &port->fn,
                                  &priv->listener_slot,
                                  serial_probe_init_port,
                                  NULL,
                                  &sctx.base,
                                  NULL,
                                  NULL);
}

OS_DRIVER_NO_CONFIG(os_usb_serial_driver, usb_serial_probe);

static os_typed_waiter *serial_reset_pass1_locked(os_typed_dev_sync *sync)
{
  usb_serial_sync_priv *priv =
    OS_CONTAINER_OF(sync, usb_serial_sync_priv, sync);

  serial_detach_listener_locked(sync);
  return serial_wake_all_locked(priv, OS_TYPED_WAIT_CANCELLED);
}

static void serial_reset_pass1_drain(os_typed_dev_sync *sync)
{
  struct os_usb_serial_port *port = serial_port_from_sync(sync);
  usb_serial_sync_priv *priv = serial_priv(port);

  usb_class_reset_pass1_drain(sync, port->parent, &port->fn,
                              &priv->listener_slot);
}

static void serial_reset_pass2(os_typed_dev_sync *sync)
{
  struct os_usb_serial_port *port = serial_port_from_sync(sync);
  usb_serial_sync_priv *priv = serial_priv(port);

  if (!os_typed_dev_is_inited_or_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);
  memset(port, 0, offsetof(struct os_usb_serial_port, sync_storage));
  os_typed_reg_reset_pass2_destroy_listener(sync, &priv->listener_slot);
  os_typed_session_destroy(&sync->session);
}

void os_usb_serial_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_serial_registry,
                              serial_reset_pass1_locked,
                              serial_reset_pass1_drain,
                              serial_reset_pass2,
                              NULL);
}

/* =========================================================================
 * Public Session & Stream I/O API
 * =========================================================================
 */

os_result os_usb_serial_open_device(const struct os_device_desc *dev,
                                    os_usb_serial *out)
{
  struct os_usb_serial_port *port;
  os_result res;

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_USB_SERIAL, OS_DOMAIN_USB,
                                      out != NULL ? &out->v : NULL));
  port = &((os_usb_serial_instance *)(uintptr_t)dev->runtime)->port;
  res = os_typed_reg_open_immediate(&g_serial_registry,
                                    &serial_priv(port)->sync,
                                    OS_DOMAIN_USB, &out->v);
  return res.code == OS_NOT_FOUND ? usb_class_res(OS_UNAVAILABLE) : res;
}

os_result os_usb_serial_open(const os_usb_serial_alias *alias,
                             os_usb_serial *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_USB_SERIAL_INVALID;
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
                                        OS_FAMILY_USB_SERIAL, OS_DOMAIN_USB,
                                        &dev));
  return os_usb_serial_open_device(dev, out);
}

os_result os_usb_serial_open_path(const char *path, os_usb_serial *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_USB_SERIAL_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_USB_SERIAL,
                                       OS_DOMAIN_USB, &dev));
  return os_usb_serial_open_device(dev, out);
}

os_result os_usb_serial_close(os_usb_serial ser, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  usb_serial_sync_priv *priv;
  os_typed_waiter *ready;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_serial_registry, ser.v, OS_DOMAIN_USB,
                                  NULL, &sync));
  priv = OS_CONTAINER_OF(sync, usb_serial_sync_priv, sync);

  /* Wake all blocked readers, writers, and drainers so stalled EP IN aborts */
  flags = spin_lock_irqsave(&sync->session.lock);
  ready = serial_wake_all_locked(priv, OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(ready);

  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_USB));

  flags = spin_lock_irqsave(&sync->session.lock);
  serial_detach_listener_locked(sync);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &sync->session.lock, &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

static bool serial_rx_still_empty_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const serial_wait_ctx *ctx = (const serial_wait_ctx *)arg;
  (void)q;
  return ctx->port->rx_count == 0u &&
         ctx->priv->rx_arm_err.code == OS_OK &&
         ctx->port->configured &&
         !os_typed_session_is_aborted_locked(&ctx->priv->sync.session,
                                             ctx->start_abort);
}

os_result os_usb_serial_read(os_usb_serial ser,
                             uint8_t *buf,
                             uint32_t cap,
                             os_deadline deadline,
                             uint32_t *out_read)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  serial_wait_ctx wctx;
  serial_rx_arm_plan plan;
  uint32_t start_abort = 0u;
  uint32_t nread = 0u;
  os_result res;
  irqstate_t flags;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (out_read == NULL || (cap > 0u && buf == NULL))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(serial_acquire_op(ser, false, &port, &start_abort));
  priv = serial_priv(port);
  wctx.port = port;
  wctx.priv = priv;
  wctx.start_abort = start_abort;
  plan.should_arm = false;
  plan.mps = 0u;
  plan.conn_gen = 0u;
  plan.ep_out_gen = 0u;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (cap == 0u)
    {
      if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort))
        {
          res = usb_class_res(OS_CANCELLED);
        }
      else if (!port->configured)
        {
          res = usb_class_res(OS_DISCONNECTED);
        }
      else
        {
          res = OS_RESULT_OK;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      serial_release_op(port);
      return res;
    }

  if (port->rx_count == 0u &&
      !os_typed_session_is_aborted_locked(&priv->sync.session, start_abort))
    {
      serial_arm_rx_plan_locked(port, true, false, &plan);
      if (plan.should_arm)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          (void)serial_arm_rx_submit(port, &plan);
          plan.should_arm = false;
          flags = spin_lock_irqsave(&priv->sync.session.lock);
        }
    }

  res = os_typed_wq_wait_deadline_locked(&priv->rx_wq,
                                         &priv->sync.session.lock,
                                         &flags, 0u,
                                         serial_rx_still_empty_locked,
                                         (uintptr_t)&wctx,
                                         deadline, OS_DOMAIN_USB);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort))
    {
      res = usb_class_res(OS_CANCELLED);
    }
  else if (!port->configured)
    {
      res = usb_class_res(OS_DISCONNECTED);
    }
  else if (port->rx_count > 0u)
    {
      nread = ring_pop_locked(port, buf, cap);
      serial_arm_rx_plan_locked(port, true, false, &plan);
      res = OS_RESULT_OK;
    }
  else if (priv->rx_arm_err.code != OS_OK)
    {
      res = priv->rx_arm_err;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  (void)serial_arm_rx_submit(port, &plan);
  *out_read = nread;
  serial_release_op(port);
  return res;
}

static os_result serial_tx_gate_check_locked(os_typed_fifo_gate *gate,
                                             uintptr_t tag,
                                             uint32_t check_arg,
                                             bool post_grant)
{
  usb_serial_sync_priv *priv =
    OS_CONTAINER_OF(gate, usb_serial_sync_priv, tx_gate);
  struct os_usb_serial_port *port = serial_port_from_sync(&priv->sync);
  serial_tx_snap *snap = (serial_tx_snap *)tag;

  if (os_typed_session_is_aborted_locked(&priv->sync.session, check_arg))
    {
      return usb_class_res(OS_CANCELLED);
    }

  if (!port->configured)
    {
      return usb_class_res(OS_DISCONNECTED);
    }

  if (post_grant)
    {
      if (port->config.require_dtr && !port->dtr)
        {
          return usb_class_res(OS_UNAVAILABLE);
        }
      snap->conn_gen = port->conn_gen;
      snap->dtr_gen = priv->dtr_gen;
      snap->ep_in_gen = priv->ep_in_gen;
      snap->active_mps = port->active_mps;
    }

  return OS_RESULT_OK;
}

static void serial_maybe_wake_drain(struct os_usb_serial_port *port,
                                    usb_serial_sync_priv *priv)
{
  os_typed_waiter *wake_drain = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (!os_typed_fifo_gate_is_locked(&priv->tx_gate) && !port->tx_ep_busy)
    {
      wake_drain = os_typed_wq_harvest_all_locked(&priv->drain_wq,
                                                  OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(wake_drain);
}

os_result os_usb_serial_write(os_usb_serial ser,
                              const uint8_t *buf,
                              uint32_t len,
                              os_deadline deadline,
                              uint32_t *out_written)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  serial_tx_snap snap = { 0u, 0u, 0u, 0u };
  usb_stream_tx_ctx tx_ctx;
  os_typed_waiter *wake_tx;
  os_typed_waiter *wake_drain = NULL;
  uint32_t start_abort = 0u;
  uint32_t total_sent = 0u;
  os_result res;
  irqstate_t flags;

  if (out_written != NULL)
    {
      *out_written = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (len > 0u && buf == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(serial_acquire_op(ser, false, &port, &start_abort));
  priv = serial_priv(port);

  res = usb_class_gate_acquire(&priv->tx_gate, &priv->sync.session,
                               &port->configured, start_abort, deadline,
                               serial_tx_gate_check_locked, (uintptr_t)&snap);
  if (res.code != OS_OK)
    {
      serial_maybe_wake_drain(port, priv);
      serial_release_op(port);
      return res;
    }

  tx_ctx.session = &priv->sync.session;
  tx_ctx.tx_ep_wq = &priv->tx_ep_wq;
  tx_ctx.parent = port->parent;
  tx_ctx.configured = &port->configured;
  tx_ctx.conn_gen = &port->conn_gen;
  tx_ctx.extra_gen = port->config.require_dtr ? &priv->dtr_gen : NULL;
  tx_ctx.tx_ep_busy = &port->tx_ep_busy;
  tx_ctx.tx_completed = &port->tx_completed;
  tx_ctx.tx_disconnected = &port->tx_disconnected;
  tx_ctx.tx_status = &priv->tx_status;
  tx_ctx.start_abort = start_abort;
  tx_ctx.start_conn_gen = snap.conn_gen;
  tx_ctx.start_extra_gen = snap.dtr_gen;
  tx_ctx.start_ep_gen = snap.ep_in_gen;
  tx_ctx.ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  tx_ctx.extra_gen_err_code = OS_UNAVAILABLE;

  /* Auto-append 1 ZLP when len > 0 and exact multiple of active_mps */
  res = usb_stream_send_buf(&tx_ctx, port->config.tx_buf,
                            port->config.tx_buf_bytes, snap.active_mps,
                            buf, len, true, false, deadline, &total_sent);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wake_tx = os_typed_fifo_gate_release_locked(&priv->tx_gate);
  if (!os_typed_fifo_gate_is_locked(&priv->tx_gate) && !port->tx_ep_busy)
    {
      wake_drain = os_typed_wq_harvest_all_locked(&priv->drain_wq,
                                                  OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_tx);
  os_typed_wq_post(wake_drain);

  if (out_written != NULL)
    {
      *out_written = total_sent;
    }

  if (res.code == OS_OK && len > 0u)
    {
      serial_notify_event(port, OS_USB_SERIAL_EV_TX_DONE);
    }

  serial_release_op(port);
  return res;
}

static bool serial_tx_still_draining_locked(os_typed_wait_queue *q,
                                            uintptr_t arg)
{
  const serial_wait_ctx *ctx = (const serial_wait_ctx *)arg;
  (void)q;
  return (os_typed_fifo_gate_is_locked(&ctx->priv->tx_gate) ||
          ctx->port->tx_ep_busy) &&
         ctx->port->configured &&
         !os_typed_session_is_aborted_locked(&ctx->priv->sync.session,
                                             ctx->start_abort);
}

os_result os_usb_serial_drain(os_usb_serial ser, os_deadline deadline)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  serial_wait_ctx wctx;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(serial_acquire_op(ser, false, &port, &start_abort));
  priv = serial_priv(port);
  wctx.port = port;
  wctx.priv = priv;
  wctx.start_abort = start_abort;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_wq_wait_deadline_locked(&priv->drain_wq,
                                         &priv->sync.session.lock,
                                         &flags, 0u,
                                         serial_tx_still_draining_locked,
                                         (uintptr_t)&wctx,
                                         deadline, OS_DOMAIN_USB);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort))
    {
      res = usb_class_res(OS_CANCELLED);
    }
  else if (!port->configured)
    {
      res = usb_class_res(OS_DISCONNECTED);
    }
  else if (!os_typed_fifo_gate_is_locked(&priv->tx_gate) && !port->tx_ep_busy)
    {
      res = OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  serial_release_op(port);
  return res;
}

static os_typed_waiter *serial_abort_hook_locked(os_typed_session *sess,
                                                 os_typed_cb_ctx *ctx)
{
  os_typed_dev_sync *sync = OS_CONTAINER_OF(sess, os_typed_dev_sync, session);
  usb_serial_sync_priv *priv =
    OS_CONTAINER_OF(sync, usb_serial_sync_priv, sync);

  (void)ctx;
  return serial_wake_all_locked(priv, OS_TYPED_WAIT_CANCELLED);
}

os_result os_usb_serial_abort(os_usb_serial ser)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  os_result res;

  OS_TRY(serial_acquire_op(ser, true, &port, NULL));
  priv = serial_priv(port);

  res = os_typed_session_abort(&priv->sync.session, ser.v, OS_DOMAIN_USB,
                               serial_abort_hook_locked, NULL);

  serial_release_op(port);
  return res;
}

os_result os_usb_serial_get_info(os_usb_serial ser, os_usb_serial_info *out)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(serial_acquire_op(ser, true, &port, NULL));
  priv = serial_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->rx_ring_bytes = port->config.rx_ring_bytes;
  out->tx_buf_bytes = port->config.tx_buf_bytes;
  out->max_packet_size = usb_class_max_mps(port->config.fs_mps,
                                           port->config.hs_mps);
  out->interface_number = port->config.first_interface;
  out->in_ep = os_usb_ep_addr_in(port->config.ep_bulk_in);
  out->out_ep = os_usb_ep_addr_out(port->config.ep_bulk_out);
  out->int_ep = os_usb_ep_addr_in(port->config.ep_int_in);
  out->require_dtr = port->config.require_dtr;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  serial_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_serial_get_state(os_usb_serial ser, os_usb_serial_state *out)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(serial_acquire_op(ser, true, &port, NULL));
  priv = serial_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->configured = port->configured;
  out->dtr = port->dtr;
  out->rts = port->rts;
  out->line = port->line;
  out->rx_buffered = port->rx_count;
  out->rx_backpressure_count = port->rx_backpressure_count;
  out->rx_error_count = priv->rx_error_count;
  out->rx_bytes = port->rx_bytes;
  out->tx_bytes = port->tx_bytes;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  serial_release_op(port);
  return OS_RESULT_OK;
}

static void serial_install_listener_locked(os_typed_dev_sync *sync,
                                           os_typed_cb_ctx *cb_ctx)
{
  const serial_listener_install *inst =
    OS_CONTAINER_OF(cb_ctx, serial_listener_install, base);
  struct os_usb_serial_port *port = serial_port_from_sync(sync);

  if (inst->listener != NULL && inst->event_mask != 0u)
    {
      port->listener = inst->listener;
      port->listener_mask = inst->event_mask;
    }
}

static const os_typed_listener_update_ops g_serial_listener_ops =
{
  .get_slot             = serial_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = serial_detach_listener_locked,
  .install_locked       = serial_install_listener_locked,
  .post_change_unlocked = NULL
};

os_result os_usb_serial_set_listener(os_usb_serial ser,
                                     os_usb_serial_listener *listener,
                                     uint32_t event_mask)
{
  serial_listener_install inst;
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

  return os_typed_reg_set_listener(&g_serial_registry, ser.v, OS_DOMAIN_USB,
                                   event_mask, OS_USB_SERIAL_EV_ALL,
                                   has_listener, &g_serial_listener_ops,
                                   &inst.base);
}

/* =========================================================================
 * Console Transport Adapter (g_os_usb_serial_console_ops)
 * =========================================================================
 */

static inline usb_serial_console_ctx *usb_serial_con_ctx(
  os_console_transport_ctx *ctx)
{
  return (usb_serial_console_ctx *)(uintptr_t)ctx->priv_storage;
}

static void usb_serial_console_on_event(os_usb_serial_listener *self,
                                        uint32_t events)
{
  usb_serial_console_ctx *u =
    OS_CONTAINER_OF(self, usb_serial_console_ctx, serial_listener);

  if ((events & USB_SERIAL_CONSOLE_EVENTS) == 0u)
    {
      return;
    }

  os_console_ctx_dispatch_rx(&u->base, (uint8_t)OS_DOMAIN_USB);
}

static os_result usb_serial_console_open_device(
  os_console_transport_ctx *ctx,
  const os_device_desc *dev,
  uint32_t *out_handle,
  os_console_transport_caps *out_caps)
{
  usb_serial_console_ctx *u;
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial_state st;
  irqstate_t flags;
  os_result res;

  if (out_handle != NULL)
    {
      *out_handle = 0u;
    }
  if (out_caps != NULL)
    {
      memset(out_caps, 0, sizeof(*out_caps));
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (ctx == NULL || dev == NULL || out_handle == NULL || out_caps == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  u = usb_serial_con_ctx(ctx);
  res = os_console_ctx_begin_open(&u->base, (uint8_t)OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_usb_serial_open_device(dev, &ser);
  if (res.code != OS_OK)
    {
      os_console_ctx_abort_open(&u->base);
      return res;
    }

  memset(&st, 0, sizeof(st));
  out_caps->baudrate =
    (os_usb_serial_get_state(ser, &st).code == OS_OK &&
     st.line.baudrate != 0u)
      ? st.line.baudrate
      : UINT32_C(115200);
  out_caps->rx_enabled = true;

  flags = spin_lock_irqsave(&u->base.lock);
  memset(&u->base + 1, 0, sizeof(*u) - sizeof(u->base));
  u->serial_listener.on_event = usb_serial_console_on_event;
  os_console_ctx_commit_open_locked(&u->base, (uint8_t)OS_DOMAIN_USB, ser.v);
  spin_unlock_irqrestore(&u->base.lock, flags);

  *out_handle = ser.v;
  return OS_RESULT_OK;
}

static os_result usb_serial_console_close(os_console_transport_ctx *ctx,
                                          uint32_t handle,
                                          os_deadline deadline)
{
  usb_serial_console_ctx *u;
  os_usb_serial ser = { handle };
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  u = usb_serial_con_ctx(ctx);
  res = os_console_ctx_begin_close(&u->base, (uint8_t)OS_DOMAIN_USB,
                                   handle, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_usb_serial_close(ser, deadline);
  if (res.code != OS_OK && res.code != OS_NOT_FOUND &&
      res.code != OS_UNAVAILABLE)
    {
      os_console_ctx_cancel_close(&u->base);
      return res;
    }

  if (res.code == OS_NOT_FOUND || res.code == OS_UNAVAILABLE)
    {
      (void)os_usb_serial_set_listener(ser, NULL, 0u);
    }

  os_console_ctx_drain_and_finish_close(&u->base);
  return res;
}

static os_result usb_serial_console_write(os_console_transport_ctx *ctx,
                                          uint32_t handle,
                                          const uint8_t *buf,
                                          uint32_t len,
                                          os_deadline deadline,
                                          uint32_t *out_sent)
{
  usb_serial_console_ctx *u;
  os_result res;

  if (out_sent != NULL)
    {
      *out_sent = 0u;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  u = usb_serial_con_ctx(ctx);
  res = os_console_ctx_enter_op(&u->base, (uint8_t)OS_DOMAIN_USB, handle);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_usb_serial_write((os_usb_serial){ handle }, buf, len,
                            deadline, out_sent);
  if (res.code == OS_DISCONNECTED || res.code == OS_UNAVAILABLE ||
      res.code == OS_TIMEOUT)
    {
      if (out_sent != NULL)
        {
          *out_sent = len;
        }
      res = OS_RESULT_OK;
    }
  os_console_ctx_leave_op(&u->base);
  return res;
}

static os_result usb_serial_console_read(os_console_transport_ctx *ctx,
                                         uint32_t handle,
                                         uint8_t *buf,
                                         uint32_t len,
                                         os_deadline deadline,
                                         uint32_t *out_read)
{
  usb_serial_console_ctx *u;
  os_result res;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  u = usb_serial_con_ctx(ctx);
  res = os_console_ctx_enter_op(&u->base, (uint8_t)OS_DOMAIN_USB, handle);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_usb_serial_read((os_usb_serial){ handle }, buf, len,
                           deadline, out_read);
  os_console_ctx_leave_op(&u->base);
  return res;
}

static os_result usb_serial_console_drain(os_console_transport_ctx *ctx,
                                          uint32_t handle,
                                          os_deadline deadline)
{
  usb_serial_console_ctx *u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  u = usb_serial_con_ctx(ctx);
  res = os_console_ctx_enter_op(&u->base, (uint8_t)OS_DOMAIN_USB, handle);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_usb_serial_drain((os_usb_serial){ handle }, deadline);
  if (res.code == OS_DISCONNECTED || res.code == OS_UNAVAILABLE ||
      res.code == OS_TIMEOUT)
    {
      res = OS_RESULT_OK;
    }
  os_console_ctx_leave_op(&u->base);
  return res;
}

static os_result usb_serial_console_set_rx_listener(
  os_console_transport_ctx *ctx,
  uint32_t handle,
  os_console_rx_listener *listener)
{
  usb_serial_console_ctx *u;
  os_usb_serial ser = { handle };
  os_console_rx_listener *old_rx = NULL;
  irqstate_t flags = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL || (listener != NULL && listener->on_rx_ready == NULL))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  u = usb_serial_con_ctx(ctx);
  res = os_console_ctx_enter_op_ex_locked(&u->base, (uint8_t)OS_DOMAIN_USB,
                                          handle, listener == NULL, &flags);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (listener != NULL)
    {
      old_rx = u->base.console_rx;
      u->base.console_rx = listener;
      spin_unlock_irqrestore(&u->base.lock, flags);

      res = os_usb_serial_set_listener(ser, &u->serial_listener,
                                       USB_SERIAL_CONSOLE_EVENTS);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&u->base.lock);
          if (u->base.console_rx == listener)
            {
              u->base.console_rx = old_rx;
            }
          spin_unlock_irqrestore(&u->base.lock, flags);
        }
      goto out_release;
    }

  spin_unlock_irqrestore(&u->base.lock, flags);
  res = os_usb_serial_set_listener(ser, NULL, 0u);
  if (res.code == OS_OK || res.code == OS_CANCELLED ||
      res.code == OS_UNAVAILABLE || res.code == OS_NOT_FOUND)
    {
      flags = spin_lock_irqsave(&u->base.lock);
      u->base.console_rx = NULL;
      spin_unlock_irqrestore(&u->base.lock, flags);
    }

out_release:
  os_console_ctx_leave_op(&u->base);
  return res;
}

const os_console_transport_ops g_os_usb_serial_console_ops =
{
  .open_device     = usb_serial_console_open_device,
  .close           = usb_serial_console_close,
  .write           = usb_serial_console_write,
  .read            = usb_serial_console_read,
  .drain           = usb_serial_console_drain,
  .set_rx_listener = usb_serial_console_set_rx_listener
};
