#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_class_common.h>
#include <drivers/typed/usb/usb_net_internal.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_net.h>
#include <string.h>

#define OS_USB_NET_NDP_MAX_HOPS      16u
#define OS_USB_NET_NTB_OUT_MAX_DGRM  8u

#define OS_USB_NET_NOTIFY_IDLE       0u
#define OS_USB_NET_NOTIFY_CONN       1u
#define OS_USB_NET_NOTIFY_SPEED      2u

typedef struct usb_net_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  bool                   tx_submitting;
  bool                   lock_ready;
} usb_net_sync_priv;

typedef struct net_listener_install
{
  os_usb_net_listener *listener;
  uint32_t             event_mask;
} net_listener_install;

_Static_assert(sizeof(os_usb_net) == 4u,
               "os_usb_net handle must be 4 bytes");
_Static_assert(offsetof(os_usb_net_instance, port) == 0u,
               "os_usb_net_instance.port must start at offset 0");
_Static_assert(offsetof(usb_net_sync_priv, sync) == 0u,
               "usb_net_sync_priv.sync must start at offset 0");
_Static_assert(sizeof(usb_net_sync_priv) <=
                 sizeof(((struct os_usb_net_port *)0)->sync_storage),
               "os_usb_net_port.sync_storage too small");
_Static_assert(_Alignof(usb_net_sync_priv) <= _Alignof(uint64_t),
               "os_usb_net_port.sync_storage alignment mismatch");

static os_typed_registry g_net_registry = OS_TYPED_REGISTRY_INIT;

static inline usb_net_sync_priv *net_priv(struct os_usb_net_port *port)
{
  return (usb_net_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_net_port *net_port_from_sync(
  os_typed_dev_sync *sync)
{
  usb_net_sync_priv *priv = OS_CONTAINER_OF(sync, usb_net_sync_priv, sync);
  return (struct os_usb_net_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_usb_net_port, sync_storage));
}

static os_typed_listener_slot *net_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, usb_net_sync_priv, sync)->listener_slot;
}

static os_typed_listener_slot *net_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  usb_net_sync_priv *priv = OS_CONTAINER_OF(sync, usb_net_sync_priv, sync);
  struct os_usb_net_port *port = net_port_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
  return &priv->listener_slot;
}

static os_result net_acquire_op(os_usb_net handle,
                                bool allow_isr,
                                struct os_usb_net_port **out_port)
{
  os_typed_dev_sync *sync = NULL;

  *out_port = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_net_registry, handle.v, OS_DOMAIN_USB,
                                 allow_isr, false, NULL, &sync));
  *out_port = net_port_from_sync(sync);
  return OS_RESULT_OK;
}

static void net_release_op(struct os_usb_net_port *port)
{
  os_typed_session_release_op(&net_priv(port)->sync.session);
}

static inline void net_clear_tx_locked(struct os_usb_net_port *port)
{
  port->tx_busy = false;
  port->tx_need_zlp = false;
  port->tx_frame_bytes = 0u;
}

/* =========================================================================
 * Gate 6 Validation Helpers
 * =========================================================================
 */

static bool is_valid_local_unicast_mac(const os_dtb_bytes *mac)
{
  if (mac == NULL || mac->data == NULL || mac->len != 6u)
    {
      return false;
    }

  /* Locally administered (bit 1 = 1), unicast (bit 0 = 0) */
  return (mac->data[0] & 0x03u) == 0x02u;
}

/* =========================================================================
 * Event Notification & Link-Down Cleanup
 * =========================================================================
 */

static void net_notify_event(struct os_usb_net_port *port, uint32_t events)
{
  usb_net_sync_priv *priv;
  os_usb_net_listener *cb = NULL;
  uint32_t hit = 0u;
  irqstate_t flags;

  if (port == NULL || !usb_class_init_load_acq(&port->initialized) ||
      events == 0u)
    {
      return;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->listener != NULL && port->listener->on_event != NULL)
    {
      hit = port->listener_mask & events;
      if (hit != 0u &&
          os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                     &priv->listener_slot))
        {
          cb = port->listener;
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (cb != NULL)
    {
      cb->on_event(cb, hit);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

static void net_emit_link_down_and_txdone(struct os_usb_net_port *port,
                                          bool was_up,
                                          bool was_tx_busy)
{
  if (was_tx_busy)
    {
      os_netdev_bridge_txdone(&port->bridge);
    }

  if (was_up)
    {
      os_netdev_bridge_set_carrier(&port->bridge, false);
      net_notify_event(port, OS_USB_NET_EV_LINK_DOWN);
    }
}

/* =========================================================================
 * Bulk OUT RX Arm & Bounds-Safe NTB-16 Parser
 * =========================================================================
 */

static void net_arm_rx(struct os_usb_net_port *port)
{
  usb_net_sync_priv *priv = net_priv(port);
  bool should_arm = false;
  uint32_t arm_len = 0u;
  uint32_t arm_gen = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->configured && port->link_up &&
      !os_typed_session_is_resetting_locked(&priv->sync.session) &&
      !port->rx_armed && port->rx_dgram_count == 0u && port->active_mps > 0u)
    {
      port->rx_armed = true;
      port->rx_accum_len = 0u;
      port->rx_expected_len = 0u;
      arm_len = (uint32_t)port->active_mps;
      arm_gen = port->conn_gen;
      should_arm = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!should_arm)
    {
      return;
    }

  if (os_usb_dev_ep_rx(port->parent,
                       os_usb_ep_addr_out(port->config.ep_bulk_out),
                       port->config.ntb_rx_buf,
                       arm_len).code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->conn_gen == arm_gen)
        {
          port->rx_armed = false;
          port->rx_accum_len = 0u;
          port->rx_expected_len = 0u;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
}

static void net_record_malformed_and_rearm(struct os_usb_net_port *port)
{
  usb_net_sync_priv *priv = net_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  port->rx_malformed_ntb = os_typed_sat_add_u32(port->rx_malformed_ntb, 1u);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  net_arm_rx(port);
}

static bool net_parse_ntb16(
  const uint8_t *buf,
  uint32_t rx_len,
  os_usb_net_rx_dgram out_dgrams[OS_USB_NET_MAX_RX_DATAGRAMS],
  uint8_t *out_count,
  uint32_t *out_dropped)
{
  uint32_t sig;
  uint16_t hdr_len;
  uint16_t block_len;
  uint32_t effective_block_len;
  uint16_t ndp_off;
  uint16_t visited[OS_USB_NET_NDP_MAX_HOPS];
  uint32_t hops = 0u;
  uint8_t count = 0u;
  uint32_t dropped = 0u;

  *out_count = 0u;
  *out_dropped = 0u;

  if (buf == NULL || rx_len < OS_USB_NCM_NTH16_LEN)
    {
      return false;
    }

  sig = os_usb_get_le32(&buf[0]);
  hdr_len = os_usb_get_le16(&buf[4]);
  block_len = os_usb_get_le16(&buf[8]);
  ndp_off = os_usb_get_le16(&buf[10]);

  if (sig != OS_USB_NCM_NTH16_SIG || hdr_len != OS_USB_NCM_NTH16_LEN)
    {
      return false;
    }

  effective_block_len = (block_len == 0u) ? rx_len : (uint32_t)block_len;
  if (effective_block_len < OS_USB_NCM_NTH16_LEN ||
      effective_block_len > rx_len ||
      ndp_off == 0u)
    {
      return false;
    }

  while (ndp_off != 0u)
    {
      uint32_t ndp_sig;
      uint16_t ndp_len;
      uint16_t next_ndp;
      uint32_t pos;
      uint32_t end;
      uint32_t h;
      bool found_term = false;

      if (hops >= OS_USB_NET_NDP_MAX_HOPS)
        {
          return false;
        }

      for (h = 0u; h < hops; h++)
        {
          if (visited[h] == ndp_off)
            {
              return false;
            }
        }
      visited[hops++] = ndp_off;

      if (ndp_off < OS_USB_NCM_NTH16_LEN ||
          (ndp_off & 3u) != 0u ||
          (uint32_t)ndp_off + OS_USB_NCM_NDP16_MIN_LEN > effective_block_len)
        {
          return false;
        }

      ndp_sig = os_usb_get_le32(&buf[ndp_off]);
      ndp_len = os_usb_get_le16(&buf[ndp_off + 4u]);
      next_ndp = os_usb_get_le16(&buf[ndp_off + 6u]);

      if ((ndp_sig != OS_USB_NCM_NDP16_NOCRC_SIG &&
           ndp_sig != OS_USB_NCM_NDP16_CRC_SIG) ||
          ndp_len < OS_USB_NCM_NDP16_MIN_LEN ||
          (ndp_len & 3u) != 0u ||
          (uint32_t)ndp_off + (uint32_t)ndp_len > effective_block_len)
        {
          return false;
        }

      pos = (uint32_t)ndp_off + 8u;
      end = (uint32_t)ndp_off + (uint32_t)ndp_len;

      while (pos + 4u <= end)
        {
          uint16_t d_idx = os_usb_get_le16(&buf[pos]);
          uint16_t d_len = os_usb_get_le16(&buf[pos + 2u]);
          pos += 4u;

          if (d_idx == 0u && d_len == 0u)
            {
              found_term = true;
              break;
            }

          if (d_idx < OS_USB_NCM_NTH16_LEN ||
              d_len < OS_USB_NET_ETH_MIN_LEN ||
              d_len > OS_USB_NET_ETH_MAX_LEN ||
              (uint32_t)d_idx + (uint32_t)d_len > effective_block_len)
            {
              return false;
            }

          if (count < OS_USB_NET_MAX_RX_DATAGRAMS)
            {
              out_dgrams[count].offset = d_idx;
              out_dgrams[count].length = d_len;
              count++;
            }
          else
            {
              dropped++;
            }
        }

      if (!found_term)
        {
          return false;
        }

      ndp_off = next_ndp;
    }

  *out_count = count;
  *out_dropped = dropped;
  return true;
}

/* =========================================================================
 * Interrupt IN Notification Helper (Win11 usbncm.sys Sequence)
 * =========================================================================
 */

static void net_send_notify(struct os_usb_net_port *port, uint8_t stage)
{
  usb_net_sync_priv *priv = net_priv(port);
  uint8_t *buf = port->config.notify_buf;
  uint8_t ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  uint32_t len;
  uint32_t gen;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || !port->link_up)
    {
      port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  port->notify_stage = stage;
  gen = port->conn_gen;

  buf[0] = (uint8_t)(OS_USB_REQ_DIR_IN |
                     OS_USB_REQ_TYPE_CLASS |
                     OS_USB_REQ_RECIP_INTERFACE);
  os_usb_put_le16(&buf[4], (uint16_t)port->config.first_interface);

  if (stage == OS_USB_NET_NOTIFY_SPEED)
    {
      uint32_t bps = (port->speed == OS_USB_SPEED_HIGH)
                       ? OS_USB_NCM_HS_LINK_BPS
                       : OS_USB_NCM_FS_LINK_BPS;
      buf[1] = OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE;
      os_usb_put_le16(&buf[2], 0u);
      os_usb_put_le16(&buf[6], 8u);
      os_usb_put_le32(&buf[8], bps);
      os_usb_put_le32(&buf[12], bps);
      len = OS_USB_NET_NOTIFY_SPEED_LEN;
    }
  else
    {
      buf[1] = OS_USB_CDC_NOTIF_NETWORK_CONNECTION;
      os_usb_put_le16(&buf[2], 1u);
      os_usb_put_le16(&buf[6], 0u);
      len = OS_USB_NET_NOTIFY_CONN_LEN;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (os_usb_dev_ep_tx(port->parent, ep_int, buf, len).code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->conn_gen == gen)
        {
          port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
}

/* =========================================================================
 * Unified os_netdev_bridge Operations (Zero void*, OS_CONTAINER_OF)
 * =========================================================================
 */

static os_result usb_net_bridge_ifup(os_netdev_bridge *bridge)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);

  return usb_class_init_load_acq(&port->initialized)
           ? OS_RESULT_OK
           : usb_class_res(OS_UNAVAILABLE);
}

static void usb_net_bridge_ifdown(os_netdev_bridge *bridge)
{
  (void)bridge;
}

static os_result usb_net_bridge_tx_begin(os_netdev_bridge *bridge,
                                         uint32_t frame_len,
                                         uint8_t **out_dst,
                                         uint32_t *out_token)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  uint32_t ntb_len;
  uint16_t seq;
  uint8_t *buf;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized) ||
      out_dst == NULL || out_token == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (!port->configured || !port->link_up ||
      os_typed_session_is_resetting_locked(&priv->sync.session) ||
      port->active_mps == 0u || port->tx_busy || priv->tx_submitting)
    {
      port->tx_busy_count = os_typed_sat_add_u32(port->tx_busy_count, 1u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_BUSY);
    }

  ntb_len = OS_USB_NET_NTB_HDR_TOTAL + frame_len;
  if (frame_len < OS_USB_NET_ETH_MIN_LEN ||
      frame_len > OS_USB_NET_ETH_MAX_LEN ||
      ntb_len > port->active_ntb_in_max ||
      ntb_len > port->config.ntb_tx_bytes ||
      ntb_len > UINT16_MAX)
    {
      port->tx_dropped_frames =
        os_typed_sat_add_u32(port->tx_dropped_frames, 1u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  port->tx_busy = true;
  port->tx_need_zlp = false;
  port->tx_frame_bytes = frame_len;
  port->tx_pending_mps = port->active_mps;
  port->tx_pending_max_in = port->active_ntb_in_max;
  seq = port->tx_seq++;
  *out_token = port->conn_gen;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Pack NTH16 (12B) + 4B-aligned NDP16 (16B) at front of ntb_tx_buf */
  buf = port->config.ntb_tx_buf;
  os_usb_put_le32(&buf[0], OS_USB_NCM_NTH16_SIG);
  os_usb_put_le16(&buf[4], OS_USB_NCM_NTH16_LEN);
  os_usb_put_le16(&buf[6], seq);
  os_usb_put_le16(&buf[8], (uint16_t)ntb_len);
  os_usb_put_le16(&buf[10], OS_USB_NCM_NTH16_LEN);

  os_usb_put_le32(&buf[12], OS_USB_NCM_NDP16_NOCRC_SIG);
  os_usb_put_le16(&buf[16], OS_USB_NCM_NDP16_MIN_LEN);
  os_usb_put_le16(&buf[18], 0u);
  os_usb_put_le16(&buf[20], OS_USB_NET_NTB_HDR_TOTAL);
  os_usb_put_le16(&buf[22], (uint16_t)frame_len);
  os_usb_put_le16(&buf[24], 0u);
  os_usb_put_le16(&buf[26], 0u);

  *out_dst = buf + OS_USB_NET_NTB_HDR_TOTAL;
  return OS_RESULT_OK;
}

static void usb_net_bridge_tx_abort(os_netdev_bridge *bridge, uint32_t token)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized))
    {
      return;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->conn_gen == token)
    {
      net_clear_tx_locked(port);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static os_result usb_net_bridge_tx_commit(os_netdev_bridge *bridge,
                                          uint32_t frame_len,
                                          uint32_t token)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  uint32_t ntb_len = OS_USB_NET_NTB_HDR_TOTAL + frame_len;
  uint16_t mps;
  uint32_t max_in;
  os_result res;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  mps = port->tx_pending_mps;
  max_in = port->tx_pending_max_in;
  if (port->conn_gen != token || !port->configured || !port->link_up ||
      os_typed_session_is_resetting_locked(&priv->sync.session) || mps == 0u)
    {
      if (port->conn_gen == token)
        {
          net_clear_tx_locked(port);
        }
      port->tx_busy_count = os_typed_sat_add_u32(port->tx_busy_count, 1u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_BUSY);
    }
  port->tx_need_zlp = (ntb_len < max_in) && ((ntb_len % (uint32_t)mps) == 0u);
  priv->tx_submitting = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_usb_dev_ep_tx(port->parent,
                         os_usb_ep_addr_in(port->config.ep_bulk_in),
                         port->config.ntb_tx_buf,
                         ntb_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      priv->tx_submitting = false;
      if (port->conn_gen == token)
        {
          net_clear_tx_locked(port);
        }
      port->tx_busy_count = os_typed_sat_add_u32(port->tx_busy_count, 1u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_BUSY);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->conn_gen != token)
    {
      /* Keep tx_submitting set while aborting the stale submission */
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_usb_dev_ep_abort(port->parent,
                          os_usb_ep_addr_in(port->config.ep_bulk_in));
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      priv->tx_submitting = false;
      port->tx_busy_count = os_typed_sat_add_u32(port->tx_busy_count, 1u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_BUSY);
    }
  priv->tx_submitting = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return OS_RESULT_OK;
}

static bool usb_net_bridge_rx_peek(os_netdev_bridge *bridge,
                                   const uint8_t **out_frame,
                                   uint16_t *out_len,
                                   uint32_t *out_token)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized) ||
      out_frame == NULL || out_len == NULL || out_token == NULL)
    {
      return false;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || !port->link_up ||
      os_typed_session_is_resetting_locked(&priv->sync.session) ||
      port->rx_dgram_head >= port->rx_dgram_count)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return false;
    }

  *out_frame = port->config.ntb_rx_buf +
               port->rx_dgrams[port->rx_dgram_head].offset;
  *out_len = port->rx_dgrams[port->rx_dgram_head].length;
  *out_token = port->conn_gen;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return true;
}

static void usb_net_bridge_rx_consume(os_netdev_bridge *bridge,
                                      uint32_t token,
                                      bool delivered)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  bool should_rearm = false;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized))
    {
      return;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->conn_gen != token ||
      os_typed_session_is_resetting_locked(&priv->sync.session) ||
      port->rx_dgram_head >= port->rx_dgram_count)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  if (delivered)
    {
      port->rx_frames++;
      port->rx_bytes += port->rx_dgrams[port->rx_dgram_head].length;
    }
  else
    {
      port->rx_dropped_frames =
        os_typed_sat_add_u32(port->rx_dropped_frames, 1u);
    }

  port->rx_dgram_head++;
  if (port->rx_dgram_head >= port->rx_dgram_count)
    {
      port->rx_dgram_head = 0u;
      port->rx_dgram_count = 0u;
      should_rearm = port->configured && port->link_up;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (should_rearm)
    {
      net_arm_rx(port);
    }
}

static const os_netdev_bridge_ops g_usb_net_bridge_ops =
{
  .ifup            = usb_net_bridge_ifup,
  .ifdown          = usb_net_bridge_ifdown,
  .tx_begin        = usb_net_bridge_tx_begin,
  .tx_commit       = usb_net_bridge_tx_commit,
  .tx_abort        = usb_net_bridge_tx_abort,
  .tx_reclaim_poll = NULL,
  .rx_peek         = usb_net_bridge_rx_peek,
  .rx_consume      = usb_net_bridge_rx_consume,
#ifdef CONFIG_NET_MCASTGROUP
  .addmac          = NULL,
  .rmmac           = NULL,
#endif
};

/* =========================================================================
 * USB Function Callbacks (CDC-NCM 1.0, Protected by v3 Disconnect-First)
 * =========================================================================
 */

static void net_reset_data_state_locked(struct os_usb_net_port *port)
{
  net_clear_tx_locked(port);
  port->rx_armed = false;
  port->rx_accum_len = 0u;
  port->rx_expected_len = 0u;
  port->rx_dgram_head = 0u;
  port->rx_dgram_count = 0u;
  port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
  port->conn_gen++;
}

static void net_handle_link_down_locked(struct os_usb_net_port *port,
                                        bool clear_config,
                                        bool *out_was_up,
                                        bool *out_was_tx_busy)
{
  *out_was_up = port->link_up;
  *out_was_tx_busy = port->tx_busy;
  port->data_alt = 0u;
  port->link_up = false;
  net_reset_data_state_locked(port);
  if (*out_was_up)
    {
      port->link_changes = os_typed_sat_add_u32(port->link_changes, 1u);
    }
  if (clear_config)
    {
      port->configured = false;
      port->active_mps = 0u;
      port->speed = OS_USB_SPEED_UNKNOWN;
      port->active_ntb_in_max = port->config.ntb_in_max_bytes;
    }
}

static void net_link_down_and_emit(struct os_usb_net_port *port,
                                   bool clear_config)
{
  usb_net_sync_priv *priv = net_priv(port);
  bool was_up = false;
  bool was_tx_busy = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  net_handle_link_down_locked(port, clear_config, &was_up, &was_tx_busy);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  net_emit_link_down_and_txdone(port, was_up, was_tx_busy);
}

static os_result net_fn_set_config(os_usb_function *fn,
                                   bool active,
                                   os_usb_speed speed)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  os_usb_dev_port *parent = port->parent;
  uint16_t active_mps;
  uint8_t ep_int;
  bool was_up = false;
  bool was_tx_busy = false;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      net_link_down_and_emit(port, true);
      return OS_RESULT_OK;
    }

  if (parent == NULL || !usb_class_init_load_acq(&port->initialized))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  active_mps = usb_class_active_mps(speed, port->config.fs_mps,
                                    port->config.hs_mps);
  if (active_mps == 0u ||
      (uint32_t)active_mps > port->config.ntb_rx_bytes ||
      (uint32_t)active_mps > port->config.ntb_tx_bytes)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  ep_int = os_usb_ep_addr_in(port->config.ep_int_in);

  /* Data Interface starts in Alt 0 (0 endpoints, link down); open Int IN */
  res = os_usb_dev_ep_open(parent, fn, ep_int,
                           OS_USB_EP_TYPE_INTERRUPT, OS_USB_INT_DEFAULT_MPS);
  if (res.code != OS_OK)
    {
      return usb_class_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  net_handle_link_down_locked(port, false, &was_up, &was_tx_busy);
  port->configured = true;
  port->speed = speed;
  port->active_mps = active_mps;
  port->active_ntb_in_max = port->config.ntb_in_max_bytes;
  port->tx_seq = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  net_emit_link_down_and_txdone(port, was_up, was_tx_busy);
  return OS_RESULT_OK;
}

static os_result net_set_data_alt0(struct os_usb_net_port *port,
                                   uint8_t ep_int,
                                   uint8_t ep_in,
                                   uint8_t ep_out)
{
  usb_net_sync_priv *priv = net_priv(port);
  os_usb_dev_port *parent = port->parent;
  bool was_up = false;
  bool was_tx_busy = false;
  bool close_bulk;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  close_bulk = (port->data_alt == 1u);
  net_handle_link_down_locked(port, false, &was_up, &was_tx_busy);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (parent != NULL)
    {
      os_usb_dev_ep_abort(parent, ep_int);
      if (close_bulk)
        {
          usb_class_close_ep_pair(parent, ep_in, ep_out, true);
        }
    }

  net_emit_link_down_and_txdone(port, was_up, was_tx_busy);
  return OS_RESULT_OK;
}

static os_result net_set_data_alt1(struct os_usb_net_port *port,
                                   os_usb_function *fn,
                                   uint8_t ep_int,
                                   uint8_t ep_in,
                                   uint8_t ep_out)
{
  usb_net_sync_priv *priv = net_priv(port);
  os_usb_dev_port *parent = port->parent;
  uint16_t mps;
  bool was_up = false;
  bool was_tx_busy = false;
  bool reopen_eps;
  os_result res;
  irqstate_t flags;

  if (parent == NULL || !usb_class_init_load_acq(&port->initialized))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || port->active_mps == 0u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_DISCONNECTED);
    }
  mps = port->active_mps;
  reopen_eps = (port->data_alt == 1u);
  if (reopen_eps)
    {
      net_handle_link_down_locked(port, false, &was_up, &was_tx_busy);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (reopen_eps)
    {
      usb_class_close_ep_pair(parent, ep_in, ep_out, true);
    }

  res = os_usb_dev_ep_open(parent, fn, ep_in, OS_USB_EP_TYPE_BULK, mps);
  if (res.code != OS_OK)
    {
      res = usb_class_norm_res(res);
      goto fail_reopen;
    }

  res = os_usb_dev_ep_open(parent, fn, ep_out, OS_USB_EP_TYPE_BULK, mps);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(parent, ep_in);
      res = usb_class_norm_res(res);
      goto fail_reopen;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      usb_class_close_ep_pair(parent, ep_in, ep_out, false);
      res = usb_class_res(OS_DISCONNECTED);
      goto fail_reopen;
    }
  if (!reopen_eps)
    {
      was_up = port->link_up;
      was_tx_busy = port->tx_busy;
    }
  port->data_alt = 1u;
  port->link_up = true;
  net_reset_data_state_locked(port);
  if (!was_up)
    {
      port->link_changes = os_typed_sat_add_u32(port->link_changes, 1u);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (was_tx_busy)
    {
      os_netdev_bridge_txdone(&port->bridge);
    }

  /* Abort stale Int IN, arm Bulk OUT Stage 1, and send SPEED_CHANGE first
   * (Windows usbncm.sys reads link speed before NETWORK_CONNECTION(1)).
   */
  os_usb_dev_ep_abort(parent, ep_int);
  net_arm_rx(port);
  net_send_notify(port, OS_USB_NET_NOTIFY_SPEED);
  os_netdev_bridge_set_carrier(&port->bridge, true);
  net_notify_event(port, OS_USB_NET_EV_LINK_UP);
  return OS_RESULT_OK;

fail_reopen:
  if (reopen_eps)
    {
      net_emit_link_down_and_txdone(port, was_up, was_tx_busy);
    }
  return res;
}

static os_result net_fn_set_interface(os_usb_function *fn,
                                      uint8_t iface,
                                      uint8_t alt)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  uint8_t comm_if = port->config.first_interface;
  uint8_t ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  if (iface == comm_if)
    {
      return alt == 0u ? OS_RESULT_OK : usb_class_res(OS_INVALID_ARGUMENT);
    }

  if (iface != (uint8_t)(comm_if + 1u) || alt > 1u)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  return (alt == 0u) ? net_set_data_alt0(port, ep_int, ep_in, ep_out)
                     : net_set_data_alt1(port, fn, ep_int, ep_in, ep_out);
}

static os_result net_fn_get_interface(os_usb_function *fn,
                                      uint8_t iface,
                                      uint8_t *out_alt)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  irqstate_t flags;

  if (out_alt == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  if (iface == port->config.first_interface)
    {
      *out_alt = 0u;
      return OS_RESULT_OK;
    }

  if (iface == (uint8_t)(port->config.first_interface + 1u))
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      *out_alt = port->data_alt;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return OS_RESULT_OK;
    }

  return usb_class_res(OS_INVALID_ARGUMENT);
}

static os_result net_fn_class_setup(os_usb_function *fn,
                                    const os_usb_setup_packet *setup,
                                    uint8_t *data,
                                    uint32_t data_len,
                                    uint32_t *out_len)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  bool is_in;
  irqstate_t flags;

  if (setup == NULL || out_len == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  *out_len = 0u;

  /* CDC-NCM class requests target the Communications Interface */
  if ((setup->bm_request_type & OS_USB_REQ_RECIP_MASK) !=
        OS_USB_REQ_RECIP_INTERFACE ||
      setup->w_index != (uint16_t)port->config.first_interface)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  is_in = (setup->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_IN;

  switch (setup->b_request)
    {
      case OS_USB_CDC_REQ_GET_NTB_PARAMETERS:
        if (!is_in || setup->w_value != 0u || data == NULL ||
            data_len < OS_USB_NCM_NTB_PARAMS_LEN)
          {
            return usb_class_res(OS_INVALID_ARGUMENT);
          }

        os_usb_put_le16(&data[0], OS_USB_NCM_NTB_PARAMS_LEN);
        os_usb_put_le16(&data[2], 0x0001u); /* NTB-16 only */
        os_usb_put_le32(&data[4], port->config.ntb_in_max_bytes);
        os_usb_put_le16(&data[8], 4u);      /* wNdpInDivisor */
        os_usb_put_le16(&data[10], 0u);     /* wNdpInPayloadRemainder */
        os_usb_put_le16(&data[12], 4u);     /* wNdpInAlignment */
        os_usb_put_le16(&data[14], 0u);     /* wReserved */
        os_usb_put_le32(&data[16], port->config.ntb_out_max_bytes);
        os_usb_put_le16(&data[20], 4u);     /* wNdpOutDivisor */
        os_usb_put_le16(&data[22], 0u);     /* wNdpOutPayloadRemainder */
        os_usb_put_le16(&data[24], 4u);     /* wNdpOutAlignment */
        os_usb_put_le16(&data[26], OS_USB_NET_NTB_OUT_MAX_DGRM);
        *out_len = OS_USB_NCM_NTB_PARAMS_LEN;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_NTB_FORMAT:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 2u)
          {
            return usb_class_res(OS_INVALID_ARGUMENT);
          }
        os_usb_put_le16(data, 0x0000u); /* NTB-16 */
        *out_len = 2u;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_SET_NTB_FORMAT:
        return (is_in || setup->w_length != 0u || setup->w_value != 0x0000u)
                 ? usb_class_res(OS_INVALID_ARGUMENT)
                 : OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_NTB_INPUT_SIZE:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 4u)
          {
            return usb_class_res(OS_INVALID_ARGUMENT);
          }
        flags = spin_lock_irqsave(&priv->sync.session.lock);
        os_usb_put_le32(data, port->active_ntb_in_max);
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        *out_len = 4u;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE:
        {
          uint32_t req_size;

          if (is_in || setup->w_value != 0u || data == NULL || data_len != 4u)
            {
              return usb_class_res(OS_INVALID_ARGUMENT);
            }

          req_size = os_usb_get_le32(data);
          if (req_size < OS_USB_NET_NTB_MIN_BYTES ||
              req_size > port->config.ntb_in_max_bytes)
            {
              return usb_class_res(OS_INVALID_ARGUMENT);
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          port->active_ntb_in_max = req_size;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_SET_ETH_PACKET_FILTER:
        /* Silent ACK (NCM device passes all frames to host/stack filter) */
        return (is_in || setup->w_length != 0u)
                 ? usb_class_res(OS_INVALID_ARGUMENT)
                 : OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_NET_ADDRESS:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 6u)
          {
            return usb_class_res(OS_INVALID_ARGUMENT);
          }
        /* Report the HOST-side NIC MAC matching iMACAddress */
        memcpy(data, port->config.mac.data, 6u);
        *out_len = 6u;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_MAX_DATAGRAM_SIZE:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 2u)
          {
            return usb_class_res(OS_INVALID_ARGUMENT);
          }
        os_usb_put_le16(data, OS_USB_NET_ETH_MAX_LEN);
        *out_len = 2u;
        return OS_RESULT_OK;

      default:
        return usb_class_res(OS_UNSUPPORTED);
    }
}

static void net_fn_on_ep_in_done(os_usb_function *fn,
                                 uint8_t ep_in,
                                 uint32_t xferred)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  bool send_zlp = false;
  bool notify_txdone = false;
  uint32_t gen = 0u;
  irqstate_t flags;
  (void)xferred;

  /* 1. Interrupt IN notification sequence: SPEED_CHANGE -> NETWORK_CONNECTION */
  if (ep_in == os_usb_ep_addr_in(port->config.ep_int_in))
    {
      bool send_conn = false;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->configured && port->link_up &&
          port->notify_stage == OS_USB_NET_NOTIFY_SPEED)
        {
          send_conn = true;
        }
      else if (port->notify_stage == OS_USB_NET_NOTIFY_CONN)
        {
          port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (send_conn)
        {
          net_send_notify(port, OS_USB_NET_NOTIFY_CONN);
        }
      return;
    }

  /* 2. Bulk IN NTB-16 completion */
  if (ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || !port->link_up)
    {
      notify_txdone = port->tx_busy;
      net_clear_tx_locked(port);
    }
  else if (port->tx_need_zlp)
    {
      port->tx_need_zlp = false;
      gen = port->conn_gen;
      send_zlp = true;
    }
  else if (port->tx_busy)
    {
      uint32_t fbytes = port->tx_frame_bytes;
      net_clear_tx_locked(port);
      if (fbytes > 0u)
        {
          port->tx_frames++;
          port->tx_bytes += fbytes;
          port->tx_ntb_count = os_typed_sat_add_u32(port->tx_ntb_count, 1u);
        }
      notify_txdone = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (send_zlp)
    {
      if (os_usb_dev_ep_tx(port->parent, ep_in, NULL, 0u).code != OS_OK)
        {
          bool drop_notify = false;
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (port->conn_gen == gen && port->tx_busy)
            {
              net_clear_tx_locked(port);
              drop_notify = true;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (drop_notify)
            {
              os_netdev_bridge_txdone(&port->bridge);
            }
        }
      return;
    }

  if (notify_txdone)
    {
      os_netdev_bridge_txdone(&port->bridge);
    }
}

/* Stage 1 (initial active_mps packet): validate NTH16, arm MPS-aligned Stage 2
 * when more data remains, or output total_len when the NTB is complete.
 */
static bool net_rx_handle_stage1(struct os_usb_net_port *port,
                                 uint8_t ep_out,
                                 uint16_t active_mps,
                                 uint32_t gen,
                                 uint32_t xferred,
                                 uint32_t *out_total_len)
{
  usb_net_sync_priv *priv = net_priv(port);
  uint32_t sig;
  uint16_t hdr_len;
  uint16_t block_len;
  uint32_t arm_rem = 0u;
  uint32_t next_expected = 0u;

  if (xferred == 0u)
    {
      /* Stray trailing ZLP (Linux/macOS/Win11): absorb and re-arm Stage 1 */
      net_arm_rx(port);
      return false;
    }

  if (xferred < OS_USB_NCM_NTH16_LEN || xferred > port->config.ntb_rx_bytes)
    {
      net_record_malformed_and_rearm(port);
      return false;
    }

  sig = os_usb_get_le32(&port->config.ntb_rx_buf[0]);
  hdr_len = os_usb_get_le16(&port->config.ntb_rx_buf[4]);
  block_len = os_usb_get_le16(&port->config.ntb_rx_buf[8]);

  if (sig != OS_USB_NCM_NTH16_SIG ||
      hdr_len != OS_USB_NCM_NTH16_LEN ||
      (uint32_t)block_len > port->config.ntb_out_max_bytes ||
      (block_len > 0u && block_len < OS_USB_NCM_NTH16_LEN))
    {
      net_record_malformed_and_rearm(port);
      return false;
    }

  if (xferred == (uint32_t)active_mps &&
      (uint32_t)active_mps < port->config.ntb_rx_bytes)
    {
      uint32_t max_rem = ((port->config.ntb_rx_bytes - xferred) /
                          (uint32_t)active_mps) * (uint32_t)active_mps;
      if (block_len == 0u)
        {
          /* CDC-NCM 1.0 §3.2.1 dynamic short-packet termination mode */
          arm_rem = max_rem;
          next_expected = 0u;
        }
      else if ((uint32_t)block_len > xferred)
        {
          /* MPS-aligned remainder completes exact N*MPS NTB without ZLP wait */
          uint32_t rem = (uint32_t)block_len - xferred;
          arm_rem = usb_class_align_up_u32(rem, (uint32_t)active_mps);
          if (arm_rem == 0u || arm_rem > max_rem)
            {
              arm_rem = max_rem;
            }
          next_expected = (uint32_t)block_len;
        }
    }

  if (arm_rem > 0u)
    {
      bool arm_stage2 = false;
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

      if (port->conn_gen == gen && port->configured &&
          port->link_up && !port->rx_armed)
        {
          port->rx_accum_len = xferred;
          port->rx_expected_len = next_expected;
          port->rx_armed = true;
          arm_stage2 = true;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (arm_stage2 &&
          os_usb_dev_ep_rx(port->parent, ep_out,
                           port->config.ntb_rx_buf + xferred,
                           arm_rem).code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (port->conn_gen == gen)
            {
              port->rx_armed = false;
              port->rx_accum_len = 0u;
              port->rx_expected_len = 0u;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          net_arm_rx(port);
        }
      return false;
    }

  *out_total_len = xferred;
  return true;
}

static bool net_rx_handle_stage2(struct os_usb_net_port *port,
                                 uint32_t accum,
                                 uint32_t expected,
                                 uint32_t xferred,
                                 uint32_t *out_total_len)
{
  uint32_t total_len;

  if (accum > port->config.ntb_rx_bytes ||
      xferred > port->config.ntb_rx_bytes - accum)
    {
      net_record_malformed_and_rearm(port);
      return false;
    }

  total_len = accum + xferred;
  if ((expected > 0u && total_len < expected) ||
      (expected == 0u && total_len > port->config.ntb_out_max_bytes))
    {
      net_record_malformed_and_rearm(port);
      return false;
    }

  *out_total_len = total_len;
  return true;
}

static void net_fn_on_ep_out_done(os_usb_function *fn,
                                  uint8_t ep_out,
                                  uint32_t xferred)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  os_usb_net_rx_dgram parsed[OS_USB_NET_MAX_RX_DATAGRAMS];
  uint8_t count = 0u;
  uint32_t dropped = 0u;
  uint32_t accum;
  uint32_t expected;
  uint32_t total_len = 0u;
  uint16_t active_mps;
  uint32_t gen;
  bool active;
  bool ready;
  irqstate_t flags;

  if (ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->rx_armed = false;
  active = port->configured && port->link_up;
  gen = port->conn_gen;
  accum = port->rx_accum_len;
  expected = port->rx_expected_len;
  active_mps = port->active_mps;
  if (!active || accum > 0u)
    {
      port->rx_accum_len = 0u;
      port->rx_expected_len = 0u;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!active || active_mps == 0u)
    {
      return;
    }

  ready = (accum == 0u)
            ? net_rx_handle_stage1(port, ep_out, active_mps, gen, xferred,
                                   &total_len)
            : net_rx_handle_stage2(port, accum, expected, xferred,
                                   &total_len);
  if (!ready)
    {
      return;
    }

  if (!net_parse_ntb16(port->config.ntb_rx_buf, total_len,
                       parsed, &count, &dropped))
    {
      net_record_malformed_and_rearm(port);
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->conn_gen != gen || !port->configured || !port->link_up)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  port->rx_ntb_count = os_typed_sat_add_u32(port->rx_ntb_count, 1u);
  port->rx_dropped_frames =
    os_typed_sat_add_u32(port->rx_dropped_frames, dropped);
  if (count > 0u)
    {
      memcpy(port->rx_dgrams, parsed, count * sizeof(os_usb_net_rx_dgram));
      port->rx_dgram_head = 0u;
      port->rx_dgram_count = count;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (count > 0u)
    {
      os_netdev_bridge_rxready(&port->bridge);
    }
  else
    {
      net_arm_rx(port);
    }
}

static void net_fn_on_reset(os_usb_function *fn)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);

  net_link_down_and_emit(port, true);
}

static const os_usb_function_ops g_usb_net_fn_ops =
{
  .bind             = NULL,
  .set_config       = net_fn_set_config,
  .set_interface    = net_fn_set_interface,
  .get_interface    = net_fn_get_interface,
  .class_setup      = net_fn_class_setup,
  .on_ep_in_done    = net_fn_on_ep_in_done,
  .on_ep_out_done   = net_fn_on_ep_out_done,
  .on_ep_clear_halt = NULL,
  .on_reset         = net_fn_on_reset
};

/* =========================================================================
 * Driver Probe & Disconnect-First Two-Pass Family Reset
 * =========================================================================
 */

static bool validate_net_config(const os_usb_net_family_config_t *cfg,
                                bool parent_use_dma)
{
  /* os_typed_dma_align_bytes() delegates to os_dma_cache_line_bytes()
   * (floor 4B; safe 4B fallback when !CONFIG_OS_DMA).
   */
  uint32_t dma_align = os_typed_dma_align_bytes();
  uint32_t min_notify = usb_class_align_up_u32(OS_USB_NET_NOTIFY_MAX_LEN,
                                               dma_align);
  uint32_t max_mps;
  uint32_t align_unit;

  if (cfg == NULL || min_notify == 0u || cfg->interface_count != 2u ||
      !usb_class_ep_num_valid(cfg->ep_int_in) ||
      !usb_class_ep_num_valid(cfg->ep_bulk_in) ||
      !usb_class_ep_num_valid(cfg->ep_bulk_out) ||
      cfg->ep_int_in == cfg->ep_bulk_in ||
      cfg->fs_mps < 8u || cfg->fs_mps > OS_USB_FS_BULK_MPS ||
      cfg->hs_mps < cfg->fs_mps || cfg->hs_mps > OS_USB_HS_BULK_MPS ||
      !is_valid_local_unicast_mac(&cfg->mac) ||
      !os_netdev_bridge_is_valid_prefix(cfg->netif_prefix) ||
      cfg->ntb_in_max_bytes < OS_USB_NET_NTB_MIN_BYTES ||
      cfg->ntb_in_max_bytes > UINT16_MAX ||
      cfg->ntb_out_max_bytes < OS_USB_NET_NTB_MIN_BYTES ||
      cfg->ntb_out_max_bytes > UINT16_MAX)
    {
      return false;
    }

  if (parent_use_dma &&
      ((cfg->fs_mps % dma_align) != 0u || (cfg->hs_mps % dma_align) != 0u))
    {
      return false;
    }

  max_mps = usb_class_max_mps(cfg->fs_mps, cfg->hs_mps);
  align_unit = max_mps > dma_align ? max_mps : dma_align;

  return usb_class_buf_valid(cfg->ntb_rx_buf, cfg->ntb_rx_bytes,
                             cfg->ntb_out_max_bytes, dma_align, align_unit) &&
         usb_class_buf_valid(cfg->ntb_tx_buf, cfg->ntb_tx_bytes,
                             cfg->ntb_in_max_bytes, dma_align, align_unit) &&
         usb_class_buf_valid(cfg->notify_buf, cfg->notify_buf_bytes,
                             min_notify, dma_align, dma_align);
}

static os_result usb_net_probe(const os_device_desc *dev)
{
  const os_usb_net_family_config_t *cfg;
  struct os_usb_net_port *port;
  usb_net_sync_priv *priv;
  os_usb_dev_port *parent;
  os_netdev_bridge_config bcfg;
  irqstate_t rflags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || dev->family != OS_FAMILY_USB_NET ||
      dev->runtime == NULL || dev->family_config == NULL ||
      dev->parent == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_class_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_net_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_net_config(cfg, os_usb_dev_uses_dma(parent)))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  port = &((os_usb_net_instance *)(uintptr_t)dev->runtime)->port;
  priv = net_priv(port);

  rflags = spin_lock_irqsave(&g_net_registry.lock);
  res = usb_class_check_probe_locked(&g_net_registry, &priv->sync,
                                     &priv->listener_slot, priv->lock_ready,
                                     &port->initialized);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&g_net_registry.lock, rflags);
      return res;
    }

  memset(port, 0, offsetof(struct os_usb_net_port, initialized));
  usb_class_claim_session_locked(&priv->sync, &priv->lock_ready,
                                 &port->initialized);
  spin_unlock_irqrestore(&g_net_registry.lock, rflags);

  priv->tx_submitting = false;
  res = os_typed_listener_slot_init(&priv->listener_slot);
  if (res.code != OS_OK)
    {
      goto fail_unclaim;
    }

  port->parent = parent;
  port->config = *cfg;
  port->active_ntb_in_max = cfg->ntb_in_max_bytes;

  /* iMACAddress (cfg->mac) is the HOST-side virtual NIC MAC; flip octet 5 LSB
   * for the DEVICE-side netdev so the host does not drop ARP as self-loopback.
   */
  memcpy(port->mac, cfg->mac.data, 6u);
  port->mac[5] ^= 0x01u;

  port->fn.ops = &g_usb_net_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = cfg->first_interface;
  port->fn.interface_count = cfg->interface_count;

  /* Register netdev bridge BEFORE USB function (strict LIFO with teardown) so
   * on_reset() / set_interface() always observe an initialized bridge.
   */
  memset(&bcfg, 0, sizeof(bcfg));
  bcfg.ifname_prefix = port->config.netif_prefix;
  memcpy(bcfg.mac, port->mac, 6u);
  bcfg.tx_quota = 1u;
  bcfg.rx_quota = 4u;
  bcfg.work_queue = 0u; /* HPWORK */
  bcfg.err_domain = OS_DOMAIN_USB;

  res = os_netdev_bridge_register(&port->bridge, &g_usb_net_bridge_ops, &bcfg);
  if (res.code != OS_OK)
    {
      goto fail_listener;
    }

  res = os_usb_dev_register_function(parent, &port->fn);
  if (res.code != OS_OK)
    {
      goto fail_bridge;
    }

  res = os_typed_reg_publish(&g_net_registry, &priv->sync,
                             NULL, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      (void)os_usb_dev_unregister_function(parent, &port->fn);
      goto fail_bridge;
    }

  return OS_RESULT_OK;

fail_bridge:
  os_netdev_bridge_unregister(&port->bridge);
fail_listener:
  os_typed_listener_slot_destroy(&priv->listener_slot);
fail_unclaim:
  memset(port, 0, offsetof(struct os_usb_net_port, initialized));
  usb_class_unclaim_probe_slot(&g_net_registry, &priv->sync,
                               &port->initialized);
  return usb_class_norm_res(res);
}

OS_DRIVER_NO_CONFIG(os_usb_net_driver, usb_net_probe);

static os_typed_waiter *net_reset_pass1_locked(os_typed_dev_sync *sync)
{
  (void)net_detach_listener_locked(sync);
  return NULL;
}

static void net_reset_pass1_drain(os_typed_dev_sync *sync)
{
  struct os_usb_net_port *port = net_port_from_sync(sync);
  usb_net_sync_priv *priv = net_priv(port);
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized))
    {
      return;
    }

  /* Disconnect-First while port->bridge is still registered and valid so
   * on_reset() safely invokes os_netdev_bridge_{txdone,set_carrier(false)}.
   */
  if (port->parent != NULL)
    {
      (void)os_usb_dev_unregister_function(port->parent, &port->fn);
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &sync->session.lock, &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);
}

static void net_reset_pass2(os_typed_dev_sync *sync)
{
  struct os_usb_net_port *port = net_port_from_sync(sync);
  usb_net_sync_priv *priv = net_priv(port);
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);

  /* Strict LIFO: unregister netdev bridge AFTER USB callbacks have drained
   * and while port->parent remains valid for any in-flight tx_commit().
   */
  os_netdev_bridge_unregister(&port->bridge);

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &sync->session.lock,
                                                   &flags);
  usb_class_init_store_rel(&port->initialized, false);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_listener_slot_destroy(&priv->listener_slot);

  /* Clear port payload strictly before session_destroy(), preserving atomic
   * initialized, bridge (unregistered), and sync locks.
   */
  memset(port, 0, offsetof(struct os_usb_net_port, initialized));
  os_typed_session_destroy(&sync->session);
}

void os_usb_net_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_net_registry,
                              net_reset_pass1_locked,
                              net_reset_pass1_drain,
                              net_reset_pass2);
}

/* =========================================================================
 * Public Typed API (Zero void*, Observational Handle)
 * =========================================================================
 */

os_result os_usb_net_open_device(const struct os_device_desc *dev,
                                 os_usb_net *out)
{
  return usb_class_open_device_immediate(
    &g_net_registry, dev, OS_FAMILY_USB_NET,
    offsetof(struct os_usb_net_port, sync_storage),
    out != NULL ? &out->v : NULL);
}

os_result os_usb_net_open(const os_usb_net_alias *alias, os_usb_net *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_USB_NET_INVALID;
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
                                        OS_FAMILY_USB_NET, OS_DOMAIN_USB,
                                        &dev));
  return os_usb_net_open_device(dev, out);
}

os_result os_usb_net_open_path(const char *path, os_usb_net *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_USB_NET_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_USB_NET,
                                       OS_DOMAIN_USB, &dev));
  return os_usb_net_open_device(dev, out);
}

os_result os_usb_net_close(os_usb_net net, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_net_registry, net.v, OS_DOMAIN_USB,
                                  NULL, &sync));
  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_USB));

  flags = spin_lock_irqsave(&sync->session.lock);
  (void)net_detach_listener_locked(sync);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_session_finish_close(&sync->session);

  /* Network interface stays registered and online after observational close */
  return OS_RESULT_OK;
}

os_result os_usb_net_get_info(os_usb_net net, os_usb_net_info *out)
{
  struct os_usb_net_port *port = NULL;
  usb_net_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(net_acquire_op(net, true, &port));
  priv = net_priv(port);

  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  memcpy(out->ifname, port->bridge.ifname, sizeof(out->ifname));
  out->ifname[sizeof(out->ifname) - 1u] = '\0';
  memcpy(out->mac, port->mac, 6u);
  out->mtu = OS_USB_NET_ETH_MTU;
  out->ntb_in_max_bytes = port->config.ntb_in_max_bytes;
  out->ntb_out_max_bytes = port->config.ntb_out_max_bytes;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  net_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_net_get_state(os_usb_net net, os_usb_net_state *out)
{
  struct os_usb_net_port *port = NULL;
  usb_net_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(net_acquire_op(net, true, &port));
  priv = net_priv(port);

  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->configured = port->configured;
  out->link_up = port->link_up;
  out->netdev_registered = os_netdev_bridge_is_registered(&port->bridge);
  out->active_mps = port->active_mps;
  out->active_ntb_in_max = port->active_ntb_in_max;
  out->rx_frames = port->rx_frames;
  out->rx_bytes = port->rx_bytes;
  out->tx_frames = port->tx_frames;
  out->tx_bytes = port->tx_bytes;
  out->rx_ntb_count = port->rx_ntb_count;
  out->tx_ntb_count = port->tx_ntb_count;
  out->rx_malformed_ntb = port->rx_malformed_ntb;
  out->rx_dropped_frames = port->rx_dropped_frames;
  out->tx_dropped_frames = port->tx_dropped_frames;
  out->tx_busy_count = port->tx_busy_count;
  out->link_changes = port->link_changes;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  net_release_op(port);
  return OS_RESULT_OK;
}

static void net_install_listener_locked(os_typed_dev_sync *sync,
                                        uintptr_t ctx_arg)
{
  const net_listener_install *inst = (const net_listener_install *)ctx_arg;
  struct os_usb_net_port *port = net_port_from_sync(sync);

  if (inst->listener != NULL && inst->event_mask != 0u)
    {
      port->listener = inst->listener;
      port->listener_mask = inst->event_mask;
    }
}

os_result os_usb_net_set_listener(os_usb_net net,
                                  os_usb_net_listener *listener,
                                  uint32_t event_mask)
{
  net_listener_install inst;
  uint32_t masked = event_mask & OS_USB_NET_EV_ALL;
  bool is_detach;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  is_detach = (listener == NULL || masked == 0u);
  inst.listener = listener;
  inst.event_mask = masked;

  return usb_class_update_listener(&g_net_registry, net.v, is_detach,
                                   net_listener_slot,
                                   net_detach_listener_locked,
                                   is_detach ? NULL
                                             : net_install_listener_locked,
                                   (uintptr_t)&inst);
}
