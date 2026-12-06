#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_serial.h>
#include <nuttx/typed/usb_spec.h>
#include <string.h>

static inline uint32_t usb_serial_dma_align_bytes(void)
{
  return os_typed_dma_align_bytes();
}

typedef struct usb_serial_sync_priv
{
  os_typed_reg_node       reg_node;
  os_typed_session        session;
  os_typed_listener_slot  listener_slot;
  sem_t                   rx_sem;
  sem_t                   tx_done_sem;
  sem_t                   drain_sem;
  os_console_rx_listener *console_rx_listener;
} usb_serial_sync_priv;

_Static_assert(sizeof(os_usb_serial) == 4u,
               "os_usb_serial handle must be 4 bytes");
_Static_assert(sizeof(usb_serial_sync_priv) <=
               sizeof(((struct os_usb_serial_port *)0)->sync_storage),
               "os_usb_serial_port.sync_storage too small");
_Static_assert(_Alignof(usb_serial_sync_priv) <= _Alignof(uint64_t),
               "os_usb_serial_port.sync_storage alignment mismatch");

static os_typed_registry g_serial_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result usb_serial_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_serial_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_USB);
}

static inline usb_serial_sync_priv *serial_priv(
    struct os_usb_serial_port *port)
{
  return (usb_serial_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_serial_port *serial_port_from_priv(
    usb_serial_sync_priv *priv)
{
  return (struct os_usb_serial_port *)(
    (uintptr_t)priv - offsetof(struct os_usb_serial_port, sync_storage));
}

static inline bool is_serial_port_ready(const struct os_usb_serial_port *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         !port->resetting &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static struct os_usb_serial_port *find_serial_port_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_serial_registry, slot);
  if (node == NULL)
    {
      return NULL;
    }

  return serial_port_from_priv(
    OS_CONTAINER_OF(node, usb_serial_sync_priv, reg_node));
}

static struct os_usb_serial_port *serial_port_from_device(
    const os_device_desc *dev)
{
  os_usb_serial_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_SERIAL ||
      dev->runtime == NULL)
    {
      return NULL;
    }

  inst = (os_usb_serial_instance *)(uintptr_t)dev->runtime;
  if (!inst->port.initialized || !inst->port.registered ||
      inst->port.resetting)
    {
      return NULL;
    }

  return &inst->port;
}

/* =========================================================================
 * Event Notification & Waiter Helpers
 * ========================================================================= */

static void serial_notify_event(struct os_usb_serial_port *port,
                                uint32_t events)
{
  usb_serial_sync_priv *priv;
  os_usb_serial_listener *cb = NULL;
  uint32_t hit = 0u;
  uint32_t wake_session = 0u;
  uint32_t wake_listener = 0u;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = serial_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->resetting &&
      port->listener != NULL && port->listener->on_event != NULL)
    {
      hit = port->listener_mask & events;
      if (hit != 0u && os_typed_session_try_enter_op_locked(&priv->session))
        {
          if (os_typed_listener_slot_enter_locked(&priv->listener_slot))
            {
              cb = port->listener;
            }
          else
            {
              wake_session = os_typed_session_leave_op_locked(&priv->session);
            }
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);
  os_typed_session_notify_quiesce(&priv->session, wake_session);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, hit);

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_listener = os_typed_listener_slot_leave_locked(&priv->listener_slot);
  wake_session = os_typed_session_leave_op_locked(&priv->session);
  spin_unlock_irqrestore(&priv->session.lock, flags);
  os_typed_listener_slot_notify_quiesce(&priv->listener_slot, wake_listener);
  os_typed_session_notify_quiesce(&priv->session, wake_session);
}

static inline void post_sem_n(sem_t *sem, uint32_t count)
{
  os_typed_sem_post_n(sem, count);
}

/* =========================================================================
 * Handle Validation & Operation Reference Counting
 * ========================================================================= */

static os_result serial_acquire_op(os_usb_serial handle,
                                   bool allow_isr,
                                   struct os_usb_serial_port **out_port,
                                   uint32_t *out_abort_seq)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_serial_port *port;
  usb_serial_sync_priv *priv;
  os_result res;

  *out_port = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return usb_serial_res(OS_NOT_FOUND);
    }

  port = find_serial_port_by_slot(slot);
  if (!is_serial_port_ready(port))
    {
      return usb_serial_res(OS_NOT_FOUND);
    }

  priv = serial_priv(port);
  res = os_typed_session_acquire_op(&priv->session, handle.v,
                                    OS_DOMAIN_USB, allow_isr, out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static void serial_release_op(struct os_usb_serial_port *port)
{
  usb_serial_sync_priv *priv = serial_priv(port);
  os_typed_session_release_op(&priv->session);
}

/* =========================================================================
 * RX Ring Helpers & Endpoint-Level Hardware NAK Backpressure
 * ========================================================================= */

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

  port->rx_head = (port->rx_head + n) % cap;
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

  port->rx_tail = (port->rx_tail + n) % ring_cap;
  port->rx_count -= n;
  return n;
}

static void serial_try_arm_rx(struct os_usb_serial_port *port,
                              bool count_backpressure)
{
  usb_serial_sync_priv *priv = serial_priv(port);
  bool should_arm = false;
  uint16_t arm_mps = 0u;
  uint32_t arm_gen = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->configured && !port->resetting && !port->rx_armed &&
      port->active_mps > 0u)
    {
      uint32_t free_bytes = port->config.rx_ring_bytes - port->rx_count;
      if (free_bytes >= (uint32_t)port->active_mps)
        {
          port->rx_armed = true;
          port->rx_paused = false;
          arm_mps = port->active_mps;
          arm_gen = port->conn_gen;
          should_arm = true;
        }
      else
        {
          port->rx_paused = true;
          if (count_backpressure)
            {
              port->rx_backpressure_count++;
            }
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (should_arm)
    {
      os_result res = os_usb_dev_ep_rx(
        port->parent,
        os_usb_ep_addr_out(port->config.ep_bulk_out),
        port->config.rx_pkt_buf,
        (uint32_t)arm_mps);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          if (port->conn_gen == arm_gen && port->configured)
            {
              port->rx_armed = false;
              port->rx_paused = true;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
    }
}

/* =========================================================================
 * USB Function Callbacks (CDC-ACM)
 * ========================================================================= */

static void serial_handle_disconnect_or_reset(struct os_usb_serial_port *port)
{
  usb_serial_sync_priv *priv = serial_priv(port);
  bool was_configured;
  uint32_t wake_rx;
  uint32_t wake_tx;
  uint32_t wake_drain;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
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
  port->conn_gen++;

  wake_rx = port->rx_waiters;
  wake_tx = port->tx_waiters;
  wake_drain = port->drain_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  post_sem_n(&priv->tx_done_sem, wake_tx);
  post_sem_n(&priv->drain_sem, wake_drain);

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
  uint16_t active_mps;
  uint8_t ep_int;
  uint8_t ep_in;
  uint8_t ep_out;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      serial_handle_disconnect_or_reset(port);
      return OS_RESULT_OK;
    }

  active_mps = (speed == OS_USB_SPEED_HIGH)
                 ? port->config.hs_mps
                 : port->config.fs_mps;
  if (active_mps == 0u || (uint32_t)active_mps > port->config.rx_pkt_bytes ||
      (uint32_t)active_mps > port->config.tx_buf_bytes)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  res = os_usb_dev_ep_open(port->parent, fn, ep_int,
                           OS_USB_EP_TYPE_INTERRUPT, OS_USB_INT_DEFAULT_MPS);
  if (res.code != OS_OK)
    {
      return usb_serial_norm_res(res);
    }

  res = os_usb_dev_ep_open(port->parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, active_mps);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(port->parent, ep_int);
      return usb_serial_norm_res(res);
    }

  res = os_usb_dev_ep_open(port->parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, active_mps);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(port->parent, ep_in);
      os_usb_dev_ep_close(port->parent, ep_int);
      return usb_serial_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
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
  port->conn_gen++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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

  if (setup->w_index != (uint16_t)port->config.first_interface)
    {
      return usb_serial_res(OS_UNSUPPORTED);
    }

  switch (setup->b_request)
    {
      case OS_USB_CDC_REQ_SET_LINE_CODING:
        {
          os_usb_serial_line_coding lc;

          if (is_in || data == NULL || data_len != 7u)
            {
              return usb_serial_res(OS_INVALID_ARGUMENT);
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
              return usb_serial_res(OS_INVALID_ARGUMENT);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          port->line = lc;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          serial_notify_event(port, OS_USB_SERIAL_EV_LINE_CODING);
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_GET_LINE_CODING:
        {
          os_usb_serial_line_coding lc;

          if (!is_in || data == NULL || data_len < 7u || out_len == NULL)
            {
              return usb_serial_res(OS_INVALID_ARGUMENT);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          lc = port->line;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          os_usb_put_le32(&data[0], lc.baudrate);
          data[4] = lc.stop_bits;
          data[5] = (uint8_t)lc.parity;
          data[6] = lc.data_bits;
          *out_len = 7u;
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_SET_CONTROL_LINE_STATE:
        {
          bool dtr;
          bool rts;

          if (is_in || setup->w_length != 0u)
            {
              return usb_serial_res(OS_INVALID_ARGUMENT);
            }

          dtr = (setup->w_value & OS_USB_CDC_CLS_DTR) != 0u;
          rts = (setup->w_value & OS_USB_CDC_CLS_RTS) != 0u;

          flags = spin_lock_irqsave(&priv->session.lock);
          port->dtr = dtr;
          port->rts = rts;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          serial_notify_event(port, OS_USB_SERIAL_EV_LINE_STATE);
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_SEND_BREAK:
        if (is_in || setup->w_length != 0u)
          {
            return usb_serial_res(OS_INVALID_ARGUMENT);
          }
        return OS_RESULT_OK;

      default:
        return usb_serial_res(OS_UNSUPPORTED);
    }
}

static void serial_fn_on_ep_in_done(os_usb_function *fn,
                                    uint8_t ep_in,
                                    uint32_t xferred)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);
  uint32_t wake_tx = 0u;
  uint32_t wake_drain = 0u;
  irqstate_t flags;

  if (ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->tx_ep_busy = false;
  port->tx_completed = true;
  port->tx_last_xferred = xferred;
  port->tx_bytes += xferred;
  wake_tx = port->tx_waiters;
  if (!port->tx_in_progress)
    {
      wake_drain = port->drain_waiters;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->tx_done_sem, wake_tx);
  post_sem_n(&priv->drain_sem, wake_drain);
}

static void serial_fn_on_ep_out_done(os_usb_function *fn,
                                     uint8_t ep_out,
                                     uint32_t xferred)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_serial_port, fn);
  usb_serial_sync_priv *priv = serial_priv(port);
  uint32_t copied = 0u;
  uint32_t wake_rx = 0u;
  bool should_arm = false;
  uint16_t arm_mps = 0u;
  uint32_t arm_gen = 0u;
  irqstate_t flags;

  if (ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->rx_armed = false;
  if (!port->configured || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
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
          wake_rx = port->rx_waiters;
        }
    }

  /* Hardware NAK backpressure: ONLY re-arm OUT EP if ring_free >= active_mps */
  if (port->active_mps > 0u)
    {
      uint32_t free_bytes = port->config.rx_ring_bytes - port->rx_count;
      if (free_bytes >= (uint32_t)port->active_mps)
        {
          port->rx_armed = true;
          port->rx_paused = false;
          arm_mps = port->active_mps;
          arm_gen = port->conn_gen;
          should_arm = true;
        }
      else
        {
          port->rx_paused = true;
          port->rx_backpressure_count++;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (should_arm)
    {
      os_result res = os_usb_dev_ep_rx(
        port->parent,
        os_usb_ep_addr_out(port->config.ep_bulk_out),
        port->config.rx_pkt_buf,
        (uint32_t)arm_mps);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          if (port->conn_gen == arm_gen && port->configured)
            {
              port->rx_armed = false;
              port->rx_paused = true;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
    }

  if (copied > 0u)
    {
      post_sem_n(&priv->rx_sem, wake_rx);
      serial_notify_event(port, OS_USB_SERIAL_EV_RX_READY);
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
  .bind = NULL,
  .set_config = serial_fn_set_config,
  .set_interface = NULL,
  .get_interface = NULL,
  .class_setup = serial_fn_class_setup,
  .on_ep_in_done = serial_fn_on_ep_in_done,
  .on_ep_out_done = serial_fn_on_ep_out_done,
  .on_ep_clear_halt = NULL,
  .on_reset = serial_fn_on_reset
};

/* =========================================================================
 * Driver Probe & Family Reset
 * ========================================================================= */

static bool validate_serial_config(const os_usb_serial_family_config_t *cfg)
{
  uint32_t max_mps;
  uint32_t min_pkt_align;

  if (cfg == NULL)
    {
      return false;
    }

  if (cfg->interface_count != 2u ||
      cfg->ep_int_in == 0u || cfg->ep_int_in >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_bulk_in == 0u || cfg->ep_bulk_in >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_bulk_out == 0u || cfg->ep_bulk_out >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return false;
    }

  if (cfg->fs_mps == 0u || cfg->fs_mps > OS_USB_FS_BULK_MPS ||
      cfg->hs_mps == 0u || cfg->hs_mps > OS_USB_HS_BULK_MPS)
    {
      return false;
    }

  {
    uint32_t dma_align = usb_serial_dma_align_bytes();

    max_mps = cfg->hs_mps > cfg->fs_mps ? cfg->hs_mps : cfg->fs_mps;
    min_pkt_align = max_mps > dma_align ? max_mps : dma_align;

    if (cfg->rx_pkt_buf == NULL ||
        ((uintptr_t)cfg->rx_pkt_buf % dma_align) != 0u ||
        cfg->rx_pkt_bytes < max_mps ||
        (cfg->rx_pkt_bytes % min_pkt_align) != 0u)
      {
        return false;
      }

    if (cfg->rx_ring_buf == NULL ||
        ((uintptr_t)cfg->rx_ring_buf % dma_align) != 0u ||
        cfg->rx_ring_bytes < max_mps)
      {
        return false;
      }

    if (cfg->tx_buf == NULL ||
        ((uintptr_t)cfg->tx_buf % dma_align) != 0u ||
        cfg->tx_buf_bytes < max_mps ||
        (cfg->tx_buf_bytes % dma_align) != 0u)
      {
        return false;
      }
  }

  return true;
}

static os_result usb_serial_probe(const os_device_desc *dev,
                                  const os_usb_serial_hw_config *hw_cfg)
{
  const os_usb_serial_family_config_t *cfg;
  os_usb_dev_port *parent;
  os_usb_serial_instance *inst;
  struct os_usb_serial_port *port;
  usb_serial_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  (void)hw_cfg;

  if (dev == NULL || dev->family != OS_FAMILY_USB_SERIAL ||
      dev->parent == NULL || dev->family_config == NULL ||
      dev->runtime == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_serial_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_serial_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_serial_config(cfg))
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  inst = (os_usb_serial_instance *)(uintptr_t)dev->runtime;
  port = &inst->port;
  memset(port, 0, sizeof(*port));

  port->dev = dev;
  port->parent = parent;
  port->config = *cfg;
  port->line.baudrate = UINT32_C(115200);
  port->line.stop_bits = 0u;
  port->line.parity = OS_USB_SERIAL_PARITY_NONE;
  port->line.data_bits = 8u;

  port->fn.ops = &g_usb_serial_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = cfg->first_interface;
  port->fn.interface_count = cfg->interface_count;

  priv = serial_priv(port);
  if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
    {
      return usb_serial_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->tx_done_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_serial_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->drain_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_serial_res(OS_NO_MEMORY);
    }
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      (void)nxsem_destroy(&priv->drain_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_serial_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&priv->rx_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->tx_done_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->drain_sem, SEM_PRIO_NONE);

  res = os_typed_reg_add(&g_serial_registry, &priv->reg_node);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->drain_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_serial_norm_res(res);
    }

  res = os_typed_session_init(&priv->session, priv->reg_node.slot);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->drain_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_serial_norm_res(res);
    }

  port->initialized = true;

  res = os_usb_dev_register_function(parent, &port->fn);
  if (res.code != OS_OK)
    {
      port->initialized = false;
      os_typed_session_destroy(&priv->session);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->drain_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_serial_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->registered = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return OS_RESULT_OK;
}

OS_DRIVER(os_usb_serial_driver, os_usb_serial_hw_config, usb_serial_probe);

void os_usb_serial_family_reset(void)
{
  os_typed_reg_node *node;
  irqstate_t flags;

  node = os_typed_reg_reset(&g_serial_registry);
  while (node != NULL)
    {
      os_typed_reg_node *next = node->next;
      usb_serial_sync_priv *priv =
        OS_CONTAINER_OF(node, usb_serial_sync_priv, reg_node);
      struct os_usb_serial_port *cur = serial_port_from_priv(priv);
      uint32_t wake_rx;
      uint32_t wake_tx;
      uint32_t wake_drain;

      node->next = NULL;
      node->slot = 0u;

      if (!cur->initialized)
        {
          node = next;
          continue;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      cur->resetting = true;
      priv->session.closing = true;
      cur->registered = false;
      cur->configured = false;
      priv->session.abort_seq++;
      wake_rx = cur->rx_waiters;
      wake_tx = cur->tx_waiters;
      wake_drain = cur->drain_waiters;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (cur->parent != NULL)
        {
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_bulk_in));
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_out(cur->config.ep_bulk_out));
        }

      post_sem_n(&priv->rx_sem, wake_rx);
      post_sem_n(&priv->tx_done_sem, wake_tx);
      post_sem_n(&priv->drain_sem, wake_drain);

      /* Pattern A: wait_quiesce drains both active task ops and callbacks */
      (void)os_typed_session_wait_quiesce(&priv->session,
                                          OS_DEADLINE_INFINITE,
                                          OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      cur->listener = NULL;
      cur->listener_mask = 0u;
      priv->console_rx_listener = NULL;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_finish_close(&priv->session);

      if (cur->parent != NULL)
        {
          (void)os_usb_dev_unregister_function(cur->parent, &cur->fn);
          cur->parent = NULL;
        }

      cur->initialized = false;
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_session_destroy(&priv->session);
      (void)nxsem_destroy(&priv->drain_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);

      node = next;
    }
}

/* =========================================================================
 * Public Session API
 * ========================================================================= */

static os_result serial_open_port(struct os_usb_serial_port *port,
                                  os_usb_serial *out)
{
  usb_serial_sync_priv *priv = serial_priv(port);
  uint32_t handle_u32 = 0u;
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->registered || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_serial_res(OS_UNAVAILABLE);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->registered || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_finish_close(&priv->session);
      return usb_serial_res(OS_UNAVAILABLE);
    }
  port->listener = NULL;
  port->listener_mask = 0u;
  priv->console_rx_listener = NULL;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_usb_serial_open_device(const struct os_device_desc *dev,
                                    os_usb_serial *out)
{
  struct os_usb_serial_port *port;

  if (out != NULL)
    {
      *out = OS_USB_SERIAL_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_USB_SERIAL)
    {
      return usb_serial_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return usb_serial_res(OS_UNAVAILABLE);
    }

  port = serial_port_from_device(dev);
  if (!is_serial_port_ready(port))
    {
      return usb_serial_res(OS_UNAVAILABLE);
    }

  return serial_open_port(port, out);
}

os_result os_usb_serial_open(const os_usb_serial_alias *alias,
                             os_usb_serial *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_SERIAL_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      out == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_USB_SERIAL, &dev);
  if (res.code != OS_OK)
    {
      return usb_serial_norm_res(res);
    }

  return os_usb_serial_open_device(dev, out);
}

os_result os_usb_serial_open_path(const char *path, os_usb_serial *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_SERIAL_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_USB_SERIAL, &dev);
  if (res.code != OS_OK)
    {
      return usb_serial_norm_res(res);
    }

  return os_usb_serial_open_device(dev, out);
}

os_result os_usb_serial_close(os_usb_serial ser, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_serial_port *port;
  usb_serial_sync_priv *priv;
  uint32_t wake_rx;
  uint32_t wake_tx;
  uint32_t wake_drain;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(ser.v, &slot, &gen))
    {
      return usb_serial_res(OS_NOT_FOUND);
    }

  port = find_serial_port_by_slot(slot);
  if (!is_serial_port_ready(port))
    {
      return usb_serial_res(OS_NOT_FOUND);
    }

  priv = serial_priv(port);
  res = os_typed_session_begin_close(&priv->session, ser.v, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Wake blocked readers immediately while draining in-flight TX */
  flags = spin_lock_irqsave(&priv->session.lock);
  wake_rx = port->rx_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);

  flags = spin_lock_irqsave(&priv->session.lock);
  while (port->tx_ep_busy && port->configured && !port->resetting)
    {
      os_result wres;
      port->tx_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      wres = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline,
                                        OS_DOMAIN_USB);
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->tx_waiters > 0u)
        {
          port->tx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          break;
        }
    }

  /* Abort any remaining blocked readers/writers/drainers */
  wake_rx = port->rx_waiters;
  wake_tx = port->tx_waiters;
  wake_drain = port->drain_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  post_sem_n(&priv->tx_done_sem, wake_tx);
  post_sem_n(&priv->drain_sem, wake_drain);

  /* Pattern A: one quiesce drains both active task ops and listener callbacks */
  res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  priv->console_rx_listener = NULL;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
  return OS_RESULT_OK;
}

os_result os_usb_serial_read(os_usb_serial ser,
                             uint8_t *buf,
                             uint32_t cap,
                             os_deadline deadline,
                             uint32_t *out_read)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (out_read == NULL || (cap > 0u && buf == NULL))
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = serial_acquire_op(ser, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);

  for (;;)
    {
      bool should_arm = false;
      uint16_t arm_mps = 0u;
      uint32_t arm_gen = 0u;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return usb_serial_res(OS_CANCELLED);
        }

      if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return usb_serial_res(OS_DISCONNECTED);
        }

      if (cap == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return OS_RESULT_OK;
        }

      if (port->rx_count > 0u)
        {
          uint32_t n = ring_pop_locked(port, buf, cap);
          if (port->rx_paused && !port->rx_armed && port->active_mps > 0u)
            {
              uint32_t free_bytes = port->config.rx_ring_bytes - port->rx_count;
              if (free_bytes >= (uint32_t)port->active_mps)
                {
                  port->rx_paused = false;
                  port->rx_armed = true;
                  arm_mps = port->active_mps;
                  arm_gen = port->conn_gen;
                  should_arm = true;
                }
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (should_arm)
            {
              os_result arm_res = os_usb_dev_ep_rx(
                port->parent,
                os_usb_ep_addr_out(port->config.ep_bulk_out),
                port->config.rx_pkt_buf,
                (uint32_t)arm_mps);
              if (arm_res.code != OS_OK)
                {
                  flags = spin_lock_irqsave(&priv->session.lock);
                  if (port->conn_gen == arm_gen && port->configured)
                    {
                      port->rx_armed = false;
                      port->rx_paused = true;
                    }
                  spin_unlock_irqrestore(&priv->session.lock, flags);
                }
            }

          *out_read = n;
          serial_release_op(port);
          return OS_RESULT_OK;
        }

      port->rx_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->rx_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->rx_waiters > 0u)
        {
          port->rx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool cancelled = port->resetting ||
                           os_typed_session_is_aborted_locked(&priv->session,
                                                              start_abort);
          bool disconnected = !port->configured;
          bool has_data = port->rx_count > 0u;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (cancelled)
            {
              serial_release_op(port);
              return usb_serial_res(OS_CANCELLED);
            }
          if (disconnected)
            {
              serial_release_op(port);
              return usb_serial_res(OS_DISCONNECTED);
            }
          if (has_data)
            {
              continue;
            }
          serial_release_op(port);
          return wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

static os_result serial_submit_tx_wait(struct os_usb_serial_port *port,
                                       const uint8_t *tx_ptr,
                                       uint32_t tx_len,
                                       uint32_t start_abort,
                                       uint32_t start_conn_gen,
                                       os_deadline deadline)
{
  usb_serial_sync_priv *priv = serial_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_serial_res(OS_CANCELLED);
    }
  if (!port->configured || port->conn_gen != start_conn_gen)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_serial_res(OS_DISCONNECTED);
    }

  port->tx_ep_busy = true;
  port->tx_completed = false;
  port->tx_disconnected = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_usb_dev_ep_tx(port->parent, ep_in, tx_ptr, tx_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->tx_ep_busy = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_serial_norm_res(res);
    }

  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->tx_completed)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return OS_RESULT_OK;
        }
      if (!port->configured || port->tx_disconnected ||
          port->conn_gen != start_conn_gen)
        {
          port->tx_ep_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_serial_res(OS_DISCONNECTED);
        }
      if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort))
        {
          port->tx_ep_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_usb_dev_ep_abort(port->parent, ep_in);
          return usb_serial_res(OS_CANCELLED);
        }

      port->tx_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->tx_waiters > 0u)
        {
          port->tx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool done = port->tx_completed;
          bool disc = !port->configured || port->tx_disconnected ||
                      port->conn_gen != start_conn_gen;
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort);
          if (!done)
            {
              port->tx_ep_busy = false;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (done)
            {
              return OS_RESULT_OK;
            }
          if (disc)
            {
              return usb_serial_res(OS_DISCONNECTED);
            }
          os_usb_dev_ep_abort(port->parent, ep_in);
          return canc ? usb_serial_res(OS_CANCELLED) : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

os_result os_usb_serial_write(os_usb_serial ser,
                              const uint8_t *buf,
                              uint32_t len,
                              os_deadline deadline,
                              uint32_t *out_written)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  uint32_t start_abort = 0u;
  uint32_t start_conn_gen = 0u;
  uint16_t active_mps = 0u;
  uint32_t chunk_max;
  uint32_t total_sent = 0u;
  uint32_t wake_tx;
  uint32_t wake_drain;
  os_result res;
  irqstate_t flags;

  if (out_written != NULL)
    {
      *out_written = 0u;
    }

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (len > 0u && buf == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = serial_acquire_op(ser, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);

  /* Acquire exclusive TX slot respecting deadline / abort / disconnect */
  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return usb_serial_res(OS_CANCELLED);
        }
      if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return usb_serial_res(OS_DISCONNECTED);
        }
      if (!port->tx_in_progress)
        {
          if (port->config.require_dtr && !port->dtr)
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              serial_release_op(port);
              return usb_serial_res(OS_UNAVAILABLE);
            }
          port->tx_in_progress = true;
          start_conn_gen = port->conn_gen;
          active_mps = port->active_mps;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      port->tx_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->tx_waiters > 0u)
        {
          port->tx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort);
          bool disc = !port->configured;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          if (canc)
            {
              return usb_serial_res(OS_CANCELLED);
            }
          return disc ? usb_serial_res(OS_DISCONNECTED) : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  res = OS_RESULT_OK;
  if (len > 0u && active_mps > 0u)
    {
      chunk_max = (port->config.tx_buf_bytes / (uint32_t)active_mps) *
                  (uint32_t)active_mps;
      if (chunk_max == 0u)
        {
          chunk_max = active_mps;
        }

      while (total_sent < len)
        {
          uint32_t rem = len - total_sent;
          uint32_t chunk = rem > chunk_max ? chunk_max : rem;

          memcpy(port->config.tx_buf, buf + total_sent, chunk);
          res = serial_submit_tx_wait(port, port->config.tx_buf, chunk,
                                      start_abort, start_conn_gen, deadline);
          if (res.code != OS_OK)
            {
              break;
            }
          total_sent += chunk;
        }

      /* Auto-append 1 ZLP when total length > 0 and exact multiple of active_mps */
      if (res.code == OS_OK && (len % (uint32_t)active_mps) == 0u)
        {
          res = serial_submit_tx_wait(port, NULL, 0u,
                                      start_abort, start_conn_gen, deadline);
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->tx_in_progress = false;
  wake_tx = port->tx_waiters;
  wake_drain = port->drain_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->tx_done_sem, wake_tx);
  post_sem_n(&priv->drain_sem, wake_drain);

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

os_result os_usb_serial_drain(os_usb_serial ser, os_deadline deadline)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  res = serial_acquire_op(ser, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);

  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return usb_serial_res(OS_CANCELLED);
        }
      if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return usb_serial_res(OS_DISCONNECTED);
        }
      if (!port->tx_in_progress && !port->tx_ep_busy)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          return OS_RESULT_OK;
        }

      port->drain_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->drain_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->drain_waiters > 0u)
        {
          port->drain_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort);
          bool disc = !port->configured;
          bool done = !port->tx_in_progress && !port->tx_ep_busy;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          serial_release_op(port);
          if (canc)
            {
              return usb_serial_res(OS_CANCELLED);
            }
          if (disc)
            {
              return usb_serial_res(OS_DISCONNECTED);
            }
          return done ? OS_RESULT_OK : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

os_result os_usb_serial_abort(os_usb_serial ser)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  uint32_t wake_rx;
  uint32_t wake_tx;
  uint32_t wake_drain;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  res = serial_acquire_op(ser, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);
  res = os_typed_session_abort(&priv->session, ser.v, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      serial_release_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_rx = port->rx_waiters;
  wake_tx = port->tx_waiters;
  wake_drain = port->drain_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  post_sem_n(&priv->tx_done_sem, wake_tx);
  post_sem_n(&priv->drain_sem, wake_drain);

  serial_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_serial_get_info(os_usb_serial ser, os_usb_serial_info *out)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = serial_acquire_op(ser, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->session.lock);
  out->rx_ring_bytes = port->config.rx_ring_bytes;
  out->tx_buf_bytes = port->config.tx_buf_bytes;
  out->max_packet_size = port->config.hs_mps > port->config.fs_mps
                           ? port->config.hs_mps
                           : port->config.fs_mps;
  out->interface_number = port->config.first_interface;
  out->in_ep = os_usb_ep_addr_in(port->config.ep_bulk_in);
  out->out_ep = os_usb_ep_addr_out(port->config.ep_bulk_out);
  out->int_ep = os_usb_ep_addr_in(port->config.ep_int_in);
  out->require_dtr = port->config.require_dtr;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  serial_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_serial_get_state(os_usb_serial ser, os_usb_serial_state *out)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = serial_acquire_op(ser, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  out->configured = port->configured;
  out->dtr = port->dtr;
  out->rts = port->rts;
  out->line = port->line;
  out->rx_buffered = port->rx_count;
  out->rx_backpressure_count = port->rx_backpressure_count;
  out->rx_bytes = port->rx_bytes;
  out->tx_bytes = port->tx_bytes;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  serial_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_serial_set_listener(os_usb_serial ser,
                                     os_usb_serial_listener *listener,
                                     uint32_t event_mask)
{
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && event_mask != 0u && listener->on_event == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = serial_acquire_op(ser, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);
  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &port->resetting,
                                           &flags))
    {
      serial_release_op(port);
      return usb_serial_res(OS_CANCELLED);
    }

  port->listener = NULL;
  port->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing && !port->resetting)
    {
      if (listener != NULL && event_mask != 0u)
        {
          port->listener = listener;
          port->listener_mask = event_mask;
        }
      res = OS_RESULT_OK;
    }
  else
    {
      res = usb_serial_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  serial_release_op(port);
  return res;
}

/* =========================================================================
 * Console Transport Adapter (g_os_usb_serial_console_ops)
 * ========================================================================= */

static void usb_serial_console_on_event(os_usb_serial_listener *self,
                                        uint32_t events)
{
  struct os_usb_serial_port *port =
    OS_CONTAINER_OF(self, struct os_usb_serial_port, console_usb_listener);
  usb_serial_sync_priv *priv = serial_priv(port);
  os_console_rx_listener *cb = NULL;
  irqstate_t flags;

  if ((events & (OS_USB_SERIAL_EV_RX_READY |
                 OS_USB_SERIAL_EV_CONNECTED |
                 OS_USB_SERIAL_EV_DISCONNECTED)) == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  cb = priv->console_rx_listener;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (cb != NULL && cb->on_rx_ready != NULL)
    {
      cb->on_rx_ready(cb);
    }
}

static os_result usb_serial_console_open_device(
    const os_device_desc *dev,
    uint32_t *out_handle,
    os_console_transport_caps *out_caps)
{
  os_usb_serial ser = OS_USB_SERIAL_INVALID;
  os_usb_serial_state st;
  os_result res;

  if (out_handle != NULL)
    {
      *out_handle = 0u;
    }
  if (out_caps != NULL)
    {
      memset(out_caps, 0, sizeof(*out_caps));
    }

  if (up_interrupt_context())
    {
      return usb_serial_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out_handle == NULL || out_caps == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = os_usb_serial_open_device(dev, &ser);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(&st, 0, sizeof(st));
  if (os_usb_serial_get_state(ser, &st).code == OS_OK &&
      st.line.baudrate != 0u)
    {
      out_caps->baudrate = st.line.baudrate;
    }
  else
    {
      out_caps->baudrate = UINT32_C(115200);
    }

  out_caps->rx_enabled = true;
  *out_handle = ser.v;
  return OS_RESULT_OK;
}

static os_result usb_serial_console_close(uint32_t handle,
                                          os_deadline deadline)
{
  return os_usb_serial_close((os_usb_serial){ handle }, deadline);
}

static os_result usb_serial_console_write(uint32_t handle,
                                          const uint8_t *buf,
                                          uint32_t len,
                                          os_deadline deadline,
                                          uint32_t *out_sent)
{
  return os_usb_serial_write((os_usb_serial){ handle }, buf, len,
                             deadline, out_sent);
}

static os_result usb_serial_console_read(uint32_t handle,
                                         uint8_t *buf,
                                         uint32_t len,
                                         os_deadline deadline,
                                         uint32_t *out_read)
{
  return os_usb_serial_read((os_usb_serial){ handle }, buf, len,
                            deadline, out_read);
}

static os_result usb_serial_console_drain(uint32_t handle,
                                          os_deadline deadline)
{
  return os_usb_serial_drain((os_usb_serial){ handle }, deadline);
}

static os_result usb_serial_console_set_rx_listener(
    uint32_t handle,
    os_console_rx_listener *listener)
{
  os_usb_serial ser = { handle };
  struct os_usb_serial_port *port = NULL;
  usb_serial_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (listener != NULL && listener->on_rx_ready == NULL)
    {
      return usb_serial_res(OS_INVALID_ARGUMENT);
    }

  res = os_usb_serial_set_listener(ser, NULL, 0u);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = serial_acquire_op(ser, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = serial_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  port->console_usb_listener.on_event = usb_serial_console_on_event;
  priv->console_rx_listener = listener;
  spin_unlock_irqrestore(&priv->session.lock, flags);
  serial_release_op(port);

  if (listener == NULL)
    {
      return OS_RESULT_OK;
    }

  return os_usb_serial_set_listener(
      ser, &port->console_usb_listener,
      OS_USB_SERIAL_EV_RX_READY |
      OS_USB_SERIAL_EV_CONNECTED |
      OS_USB_SERIAL_EV_DISCONNECTED);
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
