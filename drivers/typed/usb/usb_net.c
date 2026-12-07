#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_net_internal.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_net_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_net.h>
#include <nuttx/typed/usb_spec.h>
#include <stdio.h>
#include <string.h>

#define OS_USB_NET_NDP_MAX_HOPS      16u
#define OS_USB_NET_NTB_OUT_MAX_DGRM  8u

#define OS_USB_NET_NOTIFY_IDLE       0u
#define OS_USB_NET_NOTIFY_CONN       1u
#define OS_USB_NET_NOTIFY_SPEED      2u

static inline uint32_t usb_net_dma_align_bytes(void)
{
  return os_typed_dma_align_bytes();
}

typedef struct usb_net_sync_priv
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_listener_slot listener_slot;
  bool                   tx_submitting;
} usb_net_sync_priv;

_Static_assert(sizeof(os_usb_net) == 4u,
               "os_usb_net handle must be 4 bytes");
_Static_assert(sizeof(usb_net_sync_priv) <=
               sizeof(((struct os_usb_net_port *)0)->sync_storage),
               "os_usb_net_port.sync_storage too small");
_Static_assert(_Alignof(usb_net_sync_priv) <= _Alignof(uint64_t),
               "os_usb_net_port.sync_storage alignment mismatch");

static os_typed_registry g_net_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result usb_net_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_net_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_USB);
}

static inline usb_net_sync_priv *net_priv(struct os_usb_net_port *port)
{
  return (usb_net_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_net_port *net_port_from_priv(
    usb_net_sync_priv *priv)
{
  return (struct os_usb_net_port *)(
    (uintptr_t)priv - offsetof(struct os_usb_net_port, sync_storage));
}

static inline bool is_net_port_ready(const struct os_usb_net_port *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         !port->resetting &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static struct os_usb_net_port *find_net_port_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_net_registry, slot);
  if (node == NULL)
    {
      return NULL;
    }

  return net_port_from_priv(
    OS_CONTAINER_OF(node, usb_net_sync_priv, reg_node));
}

static struct os_usb_net_port *net_port_from_device(const os_device_desc *dev)
{
  os_usb_net_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_NET ||
      dev->runtime == NULL)
    {
      return NULL;
    }

  inst = (os_usb_net_instance *)(uintptr_t)dev->runtime;
  if (!inst->port.initialized || !inst->port.registered ||
      inst->port.resetting)
    {
      return NULL;
    }

  return &inst->port;
}

/* =========================================================================
 * Gate 6 Validation Helpers
 * ========================================================================= */

static bool is_valid_netif_prefix(const char *s)
{
  size_t len = 0u;

  if (s == NULL)
    {
      return false;
    }

  while (s[len] != '\0')
    {
      char c = s[len];
      bool is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
      if (!is_alpha || len >= 10u)
        {
          return false;
        }
      len++;
    }

  return len >= 1u && len <= 10u;
}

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
 * Event Notification & Operation Reference Counting
 * ========================================================================= */

static void net_notify_event(struct os_usb_net_port *port, uint32_t events)
{
  usb_net_sync_priv *priv;
  os_usb_net_listener *cb = NULL;
  uint32_t hit = 0u;
  uint32_t wake_session = 0u;
  uint32_t wake_listener = 0u;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = net_priv(port);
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

static os_result net_acquire_op(os_usb_net handle,
                                bool allow_isr,
                                struct os_usb_net_port **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_net_port *port;
  usb_net_sync_priv *priv;
  os_result res;

  *out_port = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return usb_net_res(OS_NOT_FOUND);
    }

  port = find_net_port_by_slot(slot);
  if (!is_net_port_ready(port))
    {
      return usb_net_res(OS_NOT_FOUND);
    }

  priv = net_priv(port);
  res = os_typed_session_acquire_op(&priv->session, handle.v,
                                    OS_DOMAIN_USB, allow_isr, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static void net_release_op(struct os_usb_net_port *port)
{
  usb_net_sync_priv *priv = net_priv(port);
  os_typed_session_release_op(&priv->session);
}

/* =========================================================================
 * Bulk OUT RX Arm & Bounds-Safe NTB-16 Parser
 * ========================================================================= */

static void net_arm_rx(struct os_usb_net_port *port)
{
  usb_net_sync_priv *priv = net_priv(port);
  bool should_arm = false;
  uint32_t arm_len = 0u;
  uint32_t arm_gen = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->configured && port->link_up && !port->resetting &&
      !port->rx_armed && port->rx_dgram_count == 0u &&
      port->active_mps > 0u)
    {
      port->rx_armed = true;
      port->rx_accum_len = 0u;
      port->rx_expected_len = 0u;
      arm_len = (uint32_t)port->active_mps;
      arm_gen = port->conn_gen;
      should_arm = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!should_arm)
    {
      return;
    }

  if (os_usb_dev_ep_rx(port->parent,
                       os_usb_ep_addr_out(port->config.ep_bulk_out),
                       port->config.ntb_rx_buf,
                       arm_len).code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->conn_gen == arm_gen)
        {
          port->rx_armed = false;
          port->rx_accum_len = 0u;
          port->rx_expected_len = 0u;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

static bool net_parse_ntb16(const uint8_t *buf,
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

  if (sig != OS_USB_NCM_NTH16_SIG ||
      hdr_len != OS_USB_NCM_NTH16_LEN)
    {
      return false;
    }

  effective_block_len = (block_len == 0u) ? rx_len : (uint32_t)block_len;
  if (effective_block_len < OS_USB_NCM_NTH16_LEN ||
      effective_block_len > rx_len)
    {
      return false;
    }

  if (ndp_off == 0u ||
      ndp_off < OS_USB_NCM_NTH16_LEN ||
      (ndp_off & 3u) != 0u ||
      (uint32_t)ndp_off + OS_USB_NCM_NDP16_MIN_LEN > effective_block_len)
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

      if (ndp_sig != OS_USB_NCM_NDP16_NOCRC_SIG &&
          ndp_sig != OS_USB_NCM_NDP16_CRC_SIG)
        {
          return false;
        }

      if (ndp_len < OS_USB_NCM_NDP16_MIN_LEN ||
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
 * Interrupt IN Notification Helpers (Win11 usbncm.sys Sequence)
 * ========================================================================= */

static void net_send_network_connection(struct os_usb_net_port *port,
                                        bool connected)
{
  usb_net_sync_priv *priv = net_priv(port);
  uint8_t *buf = port->config.notify_buf;
  uint8_t ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  uint32_t gen;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting || (connected && !port->link_up))
    {
      port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }
  port->notify_stage = connected ? OS_USB_NET_NOTIFY_CONN : OS_USB_NET_NOTIFY_IDLE;
  gen = port->conn_gen;

  buf[0] = (uint8_t)(OS_USB_REQ_DIR_IN |
                     OS_USB_REQ_TYPE_CLASS |
                     OS_USB_REQ_RECIP_INTERFACE);
  buf[1] = OS_USB_CDC_NOTIF_NETWORK_CONNECTION;
  os_usb_put_le16(&buf[2], connected ? 1u : 0u);
  os_usb_put_le16(&buf[4], (uint16_t)port->config.first_interface);
  os_usb_put_le16(&buf[6], 0u);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (os_usb_dev_ep_tx(port->parent, ep_int, buf, 8u).code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->conn_gen == gen)
        {
          port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

static void net_send_speed_change(struct os_usb_net_port *port)
{
  usb_net_sync_priv *priv = net_priv(port);
  uint8_t *buf = port->config.notify_buf;
  uint8_t ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  uint32_t bps;
  uint32_t gen;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || !port->link_up || port->resetting)
    {
      port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  bps = (port->speed == OS_USB_SPEED_HIGH)
          ? OS_USB_NCM_HS_LINK_BPS
          : OS_USB_NCM_FS_LINK_BPS;
  port->notify_stage = OS_USB_NET_NOTIFY_SPEED;
  gen = port->conn_gen;

  buf[0] = (uint8_t)(OS_USB_REQ_DIR_IN |
                     OS_USB_REQ_TYPE_CLASS |
                     OS_USB_REQ_RECIP_INTERFACE);
  buf[1] = OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE;
  os_usb_put_le16(&buf[2], 0u);
  os_usb_put_le16(&buf[4], (uint16_t)port->config.first_interface);
  os_usb_put_le16(&buf[6], 8u);
  os_usb_put_le32(&buf[8], bps);
  os_usb_put_le32(&buf[12], bps);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (os_usb_dev_ep_tx(port->parent, ep_int, buf, 16u).code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->conn_gen == gen)
        {
          port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

/* =========================================================================
 * Unified os_netdev_bridge Operations (Zero void*, OS_CONTAINER_OF)
 * ========================================================================= */

static os_result usb_net_bridge_ifup(os_netdev_bridge *bridge)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  irqstate_t flags;

  if (!port->initialized)
    {
      return usb_net_res(OS_UNAVAILABLE);
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  port->if_up = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);
  return OS_RESULT_OK;
}

static void usb_net_bridge_ifdown(os_netdev_bridge *bridge)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(bridge, struct os_usb_net_port, bridge);
  usb_net_sync_priv *priv;
  irqstate_t flags;

  if (!port->initialized)
    {
      return;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  port->if_up = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);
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

  if (!port->initialized || out_dst == NULL || out_token == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);

  if (!port->configured || !port->link_up || port->resetting ||
      port->active_mps == 0u || port->tx_busy || priv->tx_submitting)
    {
      port->tx_busy_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_BUSY);
    }

  ntb_len = OS_USB_NET_NTB_HDR_TOTAL + frame_len;
  if (frame_len < OS_USB_NET_ETH_MIN_LEN ||
      frame_len > OS_USB_NET_ETH_MAX_LEN ||
      ntb_len > port->active_ntb_in_max ||
      ntb_len > port->config.ntb_tx_bytes ||
      ntb_len > UINT16_MAX)
    {
      port->tx_dropped_frames++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  port->tx_busy = true;
  port->tx_need_zlp = false;
  port->tx_frame_bytes = frame_len;
  port->tx_pending_mps = port->active_mps;
  port->tx_pending_max_in = port->active_ntb_in_max;
  seq = port->tx_seq++;
  *out_token = port->conn_gen;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Pack NTH16 (12B) + 4B-aligned NDP16 (16B) at front of os_typed_dma_align_bytes()-aligned ntb_tx_buf */
  buf = port->config.ntb_tx_buf;
  os_usb_put_le32(&buf[0], OS_USB_NCM_NTH16_SIG);
  os_usb_put_le16(&buf[4], OS_USB_NCM_NTH16_LEN);
  os_usb_put_le16(&buf[6], seq);
  os_usb_put_le16(&buf[8], (uint16_t)ntb_len);
  os_usb_put_le16(&buf[10], OS_USB_NCM_NTH16_LEN); /* wNdpIndex = 12 (4B aligned) */

  os_usb_put_le32(&buf[12], OS_USB_NCM_NDP16_NOCRC_SIG);
  os_usb_put_le16(&buf[16], OS_USB_NCM_NDP16_MIN_LEN); /* wLength = 16 */
  os_usb_put_le16(&buf[18], 0u);                       /* wNextNdpIndex = 0 */
  os_usb_put_le16(&buf[20], OS_USB_NET_NTB_HDR_TOTAL); /* dgram[0].offset = 28 */
  os_usb_put_le16(&buf[22], (uint16_t)frame_len);      /* dgram[0].length */
  os_usb_put_le16(&buf[24], 0u);                       /* terminator */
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

  if (!port->initialized)
    {
      return;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->conn_gen == token)
    {
      port->tx_busy = false;
      port->tx_need_zlp = false;
      port->tx_frame_bytes = 0u;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);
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
  bool need_zlp;
  os_result res;
  irqstate_t flags;

  if (!port->initialized)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  mps = port->tx_pending_mps;
  max_in = port->tx_pending_max_in;
  if (port->conn_gen != token || !port->configured ||
      !port->link_up || port->resetting || mps == 0u)
    {
      if (port->conn_gen == token)
        {
          port->tx_busy = false;
          port->tx_need_zlp = false;
          port->tx_frame_bytes = 0u;
        }
      port->tx_busy_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_BUSY);
    }
  need_zlp = (ntb_len < max_in) && ((ntb_len % (uint32_t)mps) == 0u);
  port->tx_need_zlp = need_zlp;
  priv->tx_submitting = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_usb_dev_ep_tx(port->parent,
                         os_usb_ep_addr_in(port->config.ep_bulk_in),
                         port->config.ntb_tx_buf,
                         ntb_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->tx_submitting = false;
      if (port->conn_gen == token)
        {
          port->tx_busy = false;
          port->tx_need_zlp = false;
          port->tx_frame_bytes = 0u;
        }
      port->tx_busy_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_BUSY);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->conn_gen != token)
    {
      /* Keep tx_submitting set while aborting the stale submission so no new
       * TX can touch ntb_tx_buf or ep_in until the abort finishes.
       */
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_usb_dev_ep_abort(port->parent,
                          os_usb_ep_addr_in(port->config.ep_bulk_in));
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->tx_submitting = false;
      port->tx_busy_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_BUSY);
    }
  priv->tx_submitting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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

  if (!port->initialized || out_frame == NULL ||
      out_len == NULL || out_token == NULL)
    {
      return false;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || !port->link_up || port->resetting ||
      port->rx_dgram_head >= port->rx_dgram_count)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return false;
    }

  *out_frame = port->config.ntb_rx_buf +
               port->rx_dgrams[port->rx_dgram_head].offset;
  *out_len = port->rx_dgrams[port->rx_dgram_head].length;
  *out_token = port->conn_gen;
  spin_unlock_irqrestore(&priv->session.lock, flags);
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

  if (!port->initialized)
    {
      return;
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->conn_gen != token || port->resetting ||
      port->rx_dgram_head >= port->rx_dgram_count)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (delivered)
    {
      port->rx_frames++;
      port->rx_bytes += port->rx_dgrams[port->rx_dgram_head].length;
    }
  else
    {
      port->rx_dropped_frames++;
    }

  port->rx_dgram_head++;
  if (port->rx_dgram_head >= port->rx_dgram_count)
    {
      port->rx_dgram_head = 0u;
      port->rx_dgram_count = 0u;
      should_rearm = port->configured && port->link_up;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
 * USB Function Callbacks (CDC-NCM 1.0)
 * ========================================================================= */

static void net_handle_link_down_locked(struct os_usb_net_port *port,
                                        bool clear_config,
                                        bool *out_was_up,
                                        bool *out_was_tx_busy)
{
  *out_was_up = port->link_up;
  *out_was_tx_busy = port->tx_busy;
  port->data_alt = 0u;
  port->link_up = false;
  port->tx_busy = false;
  port->tx_need_zlp = false;
  port->tx_frame_bytes = 0u;
  port->rx_armed = false;
  port->rx_accum_len = 0u;
  port->rx_expected_len = 0u;
  port->rx_dgram_head = 0u;
  port->rx_dgram_count = 0u;
  port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
  port->conn_gen++;
  if (*out_was_up)
    {
      port->link_changes++;
    }
  if (clear_config)
    {
      port->configured = false;
      port->active_mps = 0u;
      port->speed = OS_USB_SPEED_UNKNOWN;
      port->active_ntb_in_max = port->config.ntb_in_max_bytes;
    }
}

static os_result net_fn_set_config(os_usb_function *fn,
                                   bool active,
                                   os_usb_speed speed)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  uint16_t active_mps;
  os_result res;
  bool was_up = false;
  bool was_tx_busy = false;
  irqstate_t flags;

  if (!active)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      net_handle_link_down_locked(port, true, &was_up, &was_tx_busy);
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (was_tx_busy)
        {
          os_netdev_bridge_txdone(&port->bridge);
        }
      if (was_up)
        {
          os_netdev_bridge_set_carrier(&port->bridge, false);
          net_notify_event(port, OS_USB_NET_EV_LINK_DOWN);
        }
      return OS_RESULT_OK;
    }

  active_mps = (speed == OS_USB_SPEED_HIGH)
                 ? port->config.hs_mps
                 : port->config.fs_mps;
  if (active_mps == 0u ||
      (uint32_t)active_mps > port->config.ntb_rx_bytes ||
      (uint32_t)active_mps > port->config.ntb_tx_bytes)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  /* Data Interface starts in Alt 0 (0 endpoints, link down); only open Int IN. */
  res = os_usb_dev_ep_open(port->parent, fn,
                           os_usb_ep_addr_in(port->config.ep_int_in),
                           OS_USB_EP_TYPE_INTERRUPT,
                           OS_USB_INT_DEFAULT_MPS);
  if (res.code != OS_OK)
    {
      return usb_net_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  net_handle_link_down_locked(port, false, &was_up, &was_tx_busy);
  port->configured = true;
  port->speed = speed;
  port->active_mps = active_mps;
  port->active_ntb_in_max = port->config.ntb_in_max_bytes;
  port->tx_seq = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (was_tx_busy)
    {
      os_netdev_bridge_txdone(&port->bridge);
    }
  if (was_up)
    {
      os_netdev_bridge_set_carrier(&port->bridge, false);
      net_notify_event(port, OS_USB_NET_EV_LINK_DOWN);
    }

  return OS_RESULT_OK;
}

static os_result net_fn_set_interface(os_usb_function *fn,
                                      uint8_t iface,
                                      uint8_t alt)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  uint8_t comm_if = port->config.first_interface;
  uint8_t data_if = (uint8_t)(comm_if + 1u);
  uint8_t ep_int = os_usb_ep_addr_in(port->config.ep_int_in);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint16_t mps;
  bool was_up = false;
  bool was_tx_busy = false;
  bool reopen_eps = false;
  os_result res;
  irqstate_t flags;

  if (iface == comm_if)
    {
      return alt == 0u ? OS_RESULT_OK : usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (iface != data_if || alt > 1u)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (alt == 0u)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      reopen_eps = (port->data_alt == 1u);
      net_handle_link_down_locked(port, false, &was_up, &was_tx_busy);
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_usb_dev_ep_abort(port->parent, ep_int);
      if (reopen_eps)
        {
          os_usb_dev_ep_abort(port->parent, ep_in);
          os_usb_dev_ep_abort(port->parent, ep_out);
          os_usb_dev_ep_close(port->parent, ep_in);
          os_usb_dev_ep_close(port->parent, ep_out);
        }

      if (was_tx_busy)
        {
          os_netdev_bridge_txdone(&port->bridge);
        }
      if (was_up)
        {
          os_netdev_bridge_set_carrier(&port->bridge, false);
          net_notify_event(port, OS_USB_NET_EV_LINK_DOWN);
        }

      return OS_RESULT_OK;
    }

  /* alt == 1: activate Bulk IN & Bulk OUT endpoints and bring link UP */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting || port->active_mps == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_DISCONNECTED);
    }
  mps = port->active_mps;
  reopen_eps = (port->data_alt == 1u);
  if (reopen_eps)
    {
      net_handle_link_down_locked(port, false, &was_up, &was_tx_busy);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (reopen_eps)
    {
      os_usb_dev_ep_abort(port->parent, ep_in);
      os_usb_dev_ep_abort(port->parent, ep_out);
      os_usb_dev_ep_close(port->parent, ep_in);
      os_usb_dev_ep_close(port->parent, ep_out);
    }

  res = os_usb_dev_ep_open(port->parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, mps);
  if (res.code != OS_OK)
    {
      if (reopen_eps)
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
      return usb_net_norm_res(res);
    }

  res = os_usb_dev_ep_open(port->parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, mps);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(port->parent, ep_in);
      if (reopen_eps)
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
      return usb_net_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_usb_dev_ep_close(port->parent, ep_out);
      os_usb_dev_ep_close(port->parent, ep_in);
      if (reopen_eps)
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
      return usb_net_res(OS_DISCONNECTED);
    }
  if (!reopen_eps)
    {
      was_up = port->link_up;
      was_tx_busy = port->tx_busy;
    }
  port->data_alt = 1u;
  port->link_up = true;
  port->tx_busy = false;
  port->tx_need_zlp = false;
  port->tx_frame_bytes = 0u;
  port->rx_armed = false;
  port->rx_accum_len = 0u;
  port->rx_expected_len = 0u;
  port->rx_dgram_head = 0u;
  port->rx_dgram_count = 0u;
  port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
  port->conn_gen++;
  if (!was_up)
    {
      port->link_changes++;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (was_tx_busy)
    {
      os_netdev_bridge_txdone(&port->bridge);
    }

  /* Abort any stale Interrupt IN notification, arm Bulk OUT Stage 1, and send
   * SPEED_CHANGE -> NETWORK_CONNECTION(1) (Windows usbncm.sys reads link speed
   * before transitioning NDIS to Connected).
   */
  os_usb_dev_ep_abort(port->parent, ep_int);
  net_arm_rx(port);
  net_send_speed_change(port);
  os_netdev_bridge_set_carrier(&port->bridge, true);
  net_notify_event(port, OS_USB_NET_EV_LINK_UP);
  return OS_RESULT_OK;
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
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (iface == port->config.first_interface)
    {
      *out_alt = 0u;
      return OS_RESULT_OK;
    }

  if (iface == (uint8_t)(port->config.first_interface + 1u))
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      *out_alt = port->data_alt;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return OS_RESULT_OK;
    }

  return usb_net_res(OS_INVALID_ARGUMENT);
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
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  *out_len = 0u;

  /* CDC-NCM class requests target the Communications Interface */
  if ((setup->bm_request_type & OS_USB_REQ_RECIP_MASK) !=
        OS_USB_REQ_RECIP_INTERFACE ||
      setup->w_index != (uint16_t)port->config.first_interface)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  is_in = (setup->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_IN;

  switch (setup->b_request)
    {
      case OS_USB_CDC_REQ_GET_NTB_PARAMETERS:
        if (!is_in || setup->w_value != 0u || data == NULL ||
            data_len < OS_USB_NCM_NTB_PARAMS_LEN)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }

        os_usb_put_le16(&data[0], OS_USB_NCM_NTB_PARAMS_LEN); /* wLength = 28 */
        os_usb_put_le16(&data[2], 0x0001u);                   /* NTB-16 only */
        os_usb_put_le32(&data[4], port->config.ntb_in_max_bytes);
        os_usb_put_le16(&data[8], 4u);                        /* wNdpInDivisor = 4 */
        os_usb_put_le16(&data[10], 0u);                       /* wNdpInPayloadRemainder = 0 */
        os_usb_put_le16(&data[12], 4u);                       /* wNdpInAlignment = 4 */
        os_usb_put_le16(&data[14], 0u);                       /* wReserved */
        os_usb_put_le32(&data[16], port->config.ntb_out_max_bytes);
        os_usb_put_le16(&data[20], 4u);                       /* wNdpOutDivisor = 4 */
        os_usb_put_le16(&data[22], 0u);                       /* wNdpOutPayloadRemainder = 0 */
        os_usb_put_le16(&data[24], 4u);                       /* wNdpOutAlignment = 4 */
        os_usb_put_le16(&data[26], OS_USB_NET_NTB_OUT_MAX_DGRM);
        *out_len = OS_USB_NCM_NTB_PARAMS_LEN;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_NTB_FORMAT:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 2u)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }
        os_usb_put_le16(data, 0x0000u); /* NTB-16 */
        *out_len = 2u;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_SET_NTB_FORMAT:
        if (is_in || setup->w_length != 0u || setup->w_value != 0x0000u)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_NTB_INPUT_SIZE:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 4u)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }
        flags = spin_lock_irqsave(&priv->session.lock);
        os_usb_put_le32(data, port->active_ntb_in_max);
        spin_unlock_irqrestore(&priv->session.lock, flags);
        *out_len = 4u;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE:
        {
          uint32_t req_size;

          if (is_in || setup->w_value != 0u || data == NULL || data_len != 4u)
            {
              return usb_net_res(OS_INVALID_ARGUMENT);
            }

          req_size = os_usb_get_le32(data);
          if (req_size < OS_USB_NET_NTB_MIN_BYTES ||
              req_size > port->config.ntb_in_max_bytes)
            {
              return usb_net_res(OS_INVALID_ARGUMENT);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          port->active_ntb_in_max = req_size;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return OS_RESULT_OK;
        }

      case OS_USB_CDC_REQ_SET_ETH_PACKET_FILTER:
        if (is_in || setup->w_length != 0u)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }
        flags = spin_lock_irqsave(&priv->session.lock);
        port->packet_filter = setup->w_value;
        spin_unlock_irqrestore(&priv->session.lock, flags);
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_NET_ADDRESS:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 6u)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }
        /* GET_NET_ADDRESS reports the HOST-side NIC MAC matching iMACAddress */
        memcpy(data, port->config.mac.data, 6u);
        *out_len = 6u;
        return OS_RESULT_OK;

      case OS_USB_CDC_REQ_GET_MAX_DATAGRAM_SIZE:
        if (!is_in || setup->w_value != 0u || data == NULL || data_len < 2u)
          {
            return usb_net_res(OS_INVALID_ARGUMENT);
          }
        os_usb_put_le16(data, OS_USB_NET_ETH_MAX_LEN);
        *out_len = 2u;
        return OS_RESULT_OK;

      default:
        return usb_net_res(OS_UNSUPPORTED);
    }
}

static void net_fn_on_ep_in_done(os_usb_function *fn,
                                 uint8_t ep_in,
                                 uint32_t xferred)
{
  struct os_usb_net_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_net_port, fn);
  usb_net_sync_priv *priv = net_priv(port);
  irqstate_t flags;
  (void)xferred;

  /* 1. Interrupt IN notification sequence completion: SPEED_CHANGE -> NETWORK_CONNECTION(1) */
  if (ep_in == os_usb_ep_addr_in(port->config.ep_int_in))
    {
      bool send_conn = false;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->configured && port->link_up && !port->resetting &&
          port->notify_stage == OS_USB_NET_NOTIFY_SPEED)
        {
          send_conn = true;
        }
      else if (port->notify_stage == OS_USB_NET_NOTIFY_CONN)
        {
          port->notify_stage = OS_USB_NET_NOTIFY_IDLE;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (send_conn)
        {
          net_send_network_connection(port, true);
        }
      return;
    }

  /* 2. Bulk IN NTB-16 data transfer completion */
  if (ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  {
    bool send_zlp = false;
    bool notify_txdone = false;
    uint32_t gen = 0u;

    flags = spin_lock_irqsave(&priv->session.lock);
    if (!port->configured || !port->link_up || port->resetting)
      {
        bool was_tx_busy = port->tx_busy;
        port->tx_busy = false;
        port->tx_need_zlp = false;
        port->tx_frame_bytes = 0u;
        spin_unlock_irqrestore(&priv->session.lock, flags);
        if (was_tx_busy)
          {
            os_netdev_bridge_txdone(&port->bridge);
          }
        return;
      }

    if (port->tx_need_zlp)
      {
        port->tx_need_zlp = false;
        gen = port->conn_gen;
        send_zlp = true;
      }
    else if (port->tx_busy)
      {
        port->tx_busy = false;
        if (port->tx_frame_bytes > 0u)
          {
            port->tx_frames++;
            port->tx_bytes += port->tx_frame_bytes;
            port->tx_ntb_count++;
            port->tx_frame_bytes = 0u;
          }
        notify_txdone = true;
      }
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (send_zlp)
      {
        if (os_usb_dev_ep_tx(port->parent, ep_in, NULL, 0u).code != OS_OK)
          {
            flags = spin_lock_irqsave(&priv->session.lock);
            if (port->conn_gen == gen)
              {
                port->tx_busy = false;
                port->tx_frame_bytes = 0u;
              }
            spin_unlock_irqrestore(&priv->session.lock, flags);
            os_netdev_bridge_txdone(&port->bridge);
          }
        return;
      }

    if (notify_txdone)
      {
        os_netdev_bridge_txdone(&port->bridge);
      }
  }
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
  uint32_t total_len;
  uint16_t active_mps;
  bool active;
  bool valid;
  uint32_t gen;
  irqstate_t flags;

  if (ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->rx_armed = false;
  active = port->configured && port->link_up && !port->resetting;
  gen = port->conn_gen;
  accum = port->rx_accum_len;
  expected = port->rx_expected_len;
  active_mps = port->active_mps;
  if (!active || accum > 0u)
    {
      port->rx_accum_len = 0u;
      port->rx_expected_len = 0u;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!active || active_mps == 0u)
    {
      return;
    }

  if (accum == 0u)
    {
      uint32_t sig;
      uint16_t hdr_len;
      uint16_t block_len;
      uint32_t arm_rem = 0u;
      uint32_t next_expected = 0u;

      if (xferred == 0u)
        {
          /* Stray trailing ZLP (Linux/macOS/Win11): ignore and re-arm Stage 1 */
          net_arm_rx(port);
          return;
        }

      if (xferred < OS_USB_NCM_NTH16_LEN ||
          xferred > port->config.ntb_rx_bytes)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          port->rx_malformed_ntb++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          net_arm_rx(port);
          return;
        }

      sig = os_usb_get_le32(&port->config.ntb_rx_buf[0]);
      hdr_len = os_usb_get_le16(&port->config.ntb_rx_buf[4]);
      block_len = os_usb_get_le16(&port->config.ntb_rx_buf[8]);

      if (sig != OS_USB_NCM_NTH16_SIG ||
          hdr_len != OS_USB_NCM_NTH16_LEN ||
          (uint32_t)block_len > port->config.ntb_out_max_bytes ||
          (block_len > 0u && block_len < OS_USB_NCM_NTH16_LEN))
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          port->rx_malformed_ntb++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          net_arm_rx(port);
          return;
        }

      if (block_len == 0u &&
          xferred == (uint32_t)active_mps &&
          (uint32_t)active_mps < port->config.ntb_rx_bytes)
        {
          /* CDC-NCM 1.0 §3.2.1 dynamic short-packet termination mode:
           * always cap at MPS-aligned ntb_rx_bytes so DMA/DOEPTSIZ stays
           * strictly os_typed_dma_align_bytes()/MPS-aligned even if
           * ntb_out_max_bytes is unaligned.
           */
          arm_rem = ((port->config.ntb_rx_bytes - xferred) /
                     (uint32_t)active_mps) * (uint32_t)active_mps;
          next_expected = 0u;
        }
      else if ((uint32_t)block_len > xferred &&
               xferred == (uint32_t)active_mps)
        {
          /* Stage 2: MPS-aligned remaining transfer so N*MPS NTB completes
           * immediately on PKTCNT==0 without waiting for a trailing ZLP.
           * Bound against MPS-aligned ntb_rx_bytes (never unaligned
           * ntb_out_max_bytes) to preserve os_typed_dma_align_bytes()/MPS
           * DMA & DOEPTSIZ alignment.
           */
          uint32_t rem = (uint32_t)block_len - xferred;
          uint32_t max_rem = ((port->config.ntb_rx_bytes - xferred) /
                              (uint32_t)active_mps) * (uint32_t)active_mps;
          arm_rem = ((rem + (uint32_t)active_mps - 1u) / (uint32_t)active_mps) *
                    (uint32_t)active_mps;
          if (arm_rem > max_rem)
            {
              arm_rem = max_rem;
            }
          next_expected = (uint32_t)block_len;
        }

      if (arm_rem > 0u)
        {
          bool arm_stage2 = false;

          flags = spin_lock_irqsave(&priv->session.lock);
          if (port->conn_gen == gen && port->configured &&
              port->link_up && !port->resetting && !port->rx_armed)
            {
              port->rx_accum_len = xferred;
              port->rx_expected_len = next_expected;
              port->rx_armed = true;
              arm_stage2 = true;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (!arm_stage2)
            {
              return;
            }

          if (os_usb_dev_ep_rx(port->parent,
                               ep_out,
                               port->config.ntb_rx_buf + xferred,
                               arm_rem).code != OS_OK)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              if (port->conn_gen == gen)
                {
                  port->rx_armed = false;
                  port->rx_accum_len = 0u;
                  port->rx_expected_len = 0u;
                }
              spin_unlock_irqrestore(&priv->session.lock, flags);
              net_arm_rx(port);
            }
          return;
        }

      total_len = xferred;
    }
  else
    {
      if (accum > port->config.ntb_rx_bytes ||
          xferred > port->config.ntb_rx_bytes - accum)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          port->rx_malformed_ntb++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          net_arm_rx(port);
          return;
        }

      total_len = accum + xferred;
      if ((expected > 0u && total_len < expected) ||
          (expected == 0u && total_len > port->config.ntb_out_max_bytes))
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          port->rx_malformed_ntb++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          net_arm_rx(port);
          return;
        }
    }

  valid = net_parse_ntb16(port->config.ntb_rx_buf, total_len,
                          parsed, &count, &dropped);
  if (!valid)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->rx_malformed_ntb++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      net_arm_rx(port);
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->conn_gen != gen || !port->configured || !port->link_up ||
      port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  port->rx_ntb_count++;
  port->rx_dropped_frames += dropped;
  if (count > 0u)
    {
      memcpy(port->rx_dgrams, parsed, count * sizeof(os_usb_net_rx_dgram));
      port->rx_dgram_head = 0u;
      port->rx_dgram_count = count;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
  usb_net_sync_priv *priv = net_priv(port);
  bool was_up = false;
  bool was_tx_busy = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  net_handle_link_down_locked(port, true, &was_up, &was_tx_busy);
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
 * Driver Probe & Family Reset
 * ========================================================================= */

static os_result usb_net_probe(const os_device_desc *dev)
{
  const os_usb_net_family_config_t *cfg;
  os_usb_net_instance *inst;
  struct os_usb_net_port *port;
  usb_net_sync_priv *priv;
  os_usb_dev_port *parent;
  uint32_t max_mps;
  uint32_t align_unit;
  os_result res;
  irqstate_t flags;

  if (dev == NULL || dev->family != OS_FAMILY_USB_NET ||
      dev->runtime == NULL || dev->family_config == NULL ||
      dev->parent == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_net_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_net_family_config_t *)dev->family_config;

  if (cfg->interface_count != 2u ||
      cfg->ep_int_in == 0u || cfg->ep_int_in >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_bulk_in == 0u || cfg->ep_bulk_in >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_bulk_out == 0u || cfg->ep_bulk_out >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_int_in == cfg->ep_bulk_in)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->fs_mps < 8u || cfg->fs_mps > OS_USB_FS_BULK_MPS ||
      cfg->hs_mps < cfg->fs_mps || cfg->hs_mps > OS_USB_HS_BULK_MPS)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (!is_valid_local_unicast_mac(&cfg->mac))
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (!is_valid_netif_prefix(cfg->netif_prefix))
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->ntb_in_max_bytes < OS_USB_NET_NTB_MIN_BYTES ||
      cfg->ntb_in_max_bytes > UINT16_MAX ||
      cfg->ntb_out_max_bytes < OS_USB_NET_NTB_MIN_BYTES ||
      cfg->ntb_out_max_bytes > UINT16_MAX)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  {
    const os_usb_dev_family_config_t *pcfg =
      (const os_usb_dev_family_config_t *)(uintptr_t)dev->parent->family_config;
    bool parent_use_dma = (pcfg != NULL &&
                           pcfg->dma.tx_mode == OS_TRANSPORT_DMA);
    uint32_t dma_align = usb_net_dma_align_bytes();
    uint32_t min_notify = dma_align > 32u ? dma_align : 32u;

    if (parent_use_dma &&
        ((cfg->fs_mps % dma_align) != 0u || (cfg->hs_mps % dma_align) != 0u))
      {
        return usb_net_res(OS_INVALID_ARGUMENT);
      }

    max_mps = cfg->hs_mps > cfg->fs_mps ? cfg->hs_mps : cfg->fs_mps;
    align_unit = max_mps > dma_align ? max_mps : dma_align;

    if (cfg->ntb_rx_buf == NULL ||
        (((uintptr_t)cfg->ntb_rx_buf) % dma_align) != 0u ||
        cfg->ntb_rx_bytes < cfg->ntb_out_max_bytes ||
        (cfg->ntb_rx_bytes % align_unit) != 0u)
      {
        return usb_net_res(OS_INVALID_ARGUMENT);
      }

    if (cfg->ntb_tx_buf == NULL ||
        (((uintptr_t)cfg->ntb_tx_buf) % dma_align) != 0u ||
        cfg->ntb_tx_bytes < cfg->ntb_in_max_bytes ||
        (cfg->ntb_tx_bytes % align_unit) != 0u)
      {
        return usb_net_res(OS_INVALID_ARGUMENT);
      }

    if (cfg->notify_buf == NULL ||
        (((uintptr_t)cfg->notify_buf) % dma_align) != 0u ||
        cfg->notify_buf_bytes < min_notify ||
        (cfg->notify_buf_bytes % dma_align) != 0u)
      {
        return usb_net_res(OS_INVALID_ARGUMENT);
      }
  }

  inst = (os_usb_net_instance *)(uintptr_t)dev->runtime;
  port = &inst->port;
  memset(port, 0, sizeof(*port));

  priv = net_priv(port);
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      memset(port, 0, sizeof(*port));
      return usb_net_res(OS_NO_MEMORY);
    }

  res = os_typed_session_init(&priv->session, 1u);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return usb_net_norm_res(res);
    }

  port->dev = dev;
  port->parent = parent;
  port->config = *cfg;
  port->active_ntb_in_max = cfg->ntb_in_max_bytes;
  /* iMACAddress (cfg->mac) specifies the HOST-side virtual NIC's MAC address;
   * derive a distinct locally-administered unicast MAC for the DEVICE-side
   * netdev (flip LSB of octet 5) so the host never drops device-originated
   * ARP requests as self-loopback frames!
   */
  memcpy(port->mac, cfg->mac.data, 6u);
  port->mac[5] ^= 0x01u;
  port->fn.ops = &g_usb_net_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = cfg->first_interface;
  port->fn.interface_count = cfg->interface_count;
  port->initialized = true;

  res = os_usb_dev_register_function(parent, &port->fn);
  if (res.code != OS_OK)
    {
      port->initialized = false;
      os_typed_session_destroy(&priv->session);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return usb_net_norm_res(res);
    }

  {
    os_netdev_bridge_config bcfg;

    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.ifname_prefix = port->config.netif_prefix;
    memcpy(bcfg.mac, port->mac, 6u);
    bcfg.tx_quota = 1u;
    bcfg.rx_quota = 4u;
    bcfg.work_queue = 0u; /* HPWORK */
    bcfg.err_domain = OS_DOMAIN_USB;
    res = os_netdev_bridge_register(&port->bridge, &g_usb_net_bridge_ops, &bcfg);
  }
  if (res.code != OS_OK)
    {
      (void)os_usb_dev_unregister_function(parent, &port->fn);
      port->initialized = false;
      os_typed_session_destroy(&priv->session);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return usb_net_norm_res(res);
    }

  res = os_typed_reg_add(&g_net_registry, &priv->reg_node);
  if (res.code != OS_OK)
    {
      os_netdev_bridge_unregister(&port->bridge);
      (void)os_usb_dev_unregister_function(parent, &port->fn);
      port->initialized = false;
      os_typed_session_destroy(&priv->session);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return usb_net_norm_res(res);
    }

  port->netdev_registered = port->bridge.registered;

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.slot = priv->reg_node.slot;
  port->registered = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return OS_RESULT_OK;
}

OS_DRIVER_NO_CONFIG(os_usb_net_driver, usb_net_probe);

void os_usb_net_family_reset(void)
{
  os_typed_reg_node *node;
  irqstate_t flags;

  node = os_typed_reg_reset(&g_net_registry);
  while (node != NULL)
    {
      os_typed_reg_node *next = node->next;
      usb_net_sync_priv *priv =
        OS_CONTAINER_OF(node, usb_net_sync_priv, reg_node);
      struct os_usb_net_port *cur = net_port_from_priv(priv);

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
      cur->link_up = false;
      cur->data_alt = 0u;
      cur->tx_busy = false;
      cur->tx_need_zlp = false;
      cur->rx_armed = false;
      cur->rx_accum_len = 0u;
      cur->rx_expected_len = 0u;
      cur->rx_dgram_head = 0u;
      cur->rx_dgram_count = 0u;
      cur->conn_gen++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (cur->parent != NULL)
        {
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_int_in));
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_bulk_in));
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_out(cur->config.ep_bulk_out));
          os_usb_dev_ep_close(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_int_in));
          os_usb_dev_ep_close(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_bulk_in));
          os_usb_dev_ep_close(cur->parent,
                              os_usb_ep_addr_out(cur->config.ep_bulk_out));
        }

      /* Pattern A: wait_quiesce drains both active task ops and callbacks */
      (void)os_typed_session_wait_quiesce(&priv->session,
                                          OS_DEADLINE_INFINITE,
                                          OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      cur->listener = NULL;
      cur->listener_mask = 0u;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_finish_close(&priv->session);

      /* Unregister netdev bridge BEFORE tearing down USB function & sync */
      os_netdev_bridge_unregister(&cur->bridge);
      cur->netdev_registered = false;

      if (cur->parent != NULL)
        {
          (void)os_usb_dev_unregister_function(cur->parent, &cur->fn);
          cur->parent = NULL;
        }

      cur->initialized = false;
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_session_destroy(&priv->session);
      node = next;
    }
}

/* =========================================================================
 * Public Typed API (Zero void*, Observational Handle)
 * ========================================================================= */

static os_result usb_net_open_port(struct os_usb_net_port *port,
                                   os_usb_net *out)
{
  usb_net_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  os_result res;
  irqstate_t flags;

  if (port == NULL || out == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  priv = net_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!is_net_port_ready(port))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_net_res(OS_UNAVAILABLE);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!is_net_port_ready(port))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_finish_close(&priv->session);
      return usb_net_res(OS_UNAVAILABLE);
    }
  port->listener = NULL;
  port->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_usb_net_open_device(const struct os_device_desc *dev,
                                 os_usb_net *out)
{
  struct os_usb_net_port *port;

  if (out != NULL)
    {
      *out = OS_USB_NET_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_net_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_USB_NET)
    {
      return usb_net_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return usb_net_res(OS_UNAVAILABLE);
    }

  port = net_port_from_device(dev);
  if (!is_net_port_ready(port))
    {
      return usb_net_res(OS_UNAVAILABLE);
    }

  return usb_net_open_port(port, out);
}

os_result os_usb_net_open(const os_usb_net_alias *alias, os_usb_net *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_NET_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_net_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      out == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_USB_NET, &dev);
  if (res.code != OS_OK)
    {
      return usb_net_norm_res(res);
    }

  return os_usb_net_open_device(dev, out);
}

os_result os_usb_net_open_path(const char *path, os_usb_net *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_NET_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_net_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_USB_NET, &dev);
  if (res.code != OS_OK)
    {
      return usb_net_norm_res(res);
    }

  return os_usb_net_open_device(dev, out);
}

os_result os_usb_net_close(os_usb_net net, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_net_port *port;
  usb_net_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_net_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(net.v, &slot, &gen))
    {
      return usb_net_res(OS_NOT_FOUND);
    }

  port = find_net_port_by_slot(slot);
  if (!is_net_port_ready(port))
    {
      return usb_net_res(OS_NOT_FOUND);
    }

  priv = net_priv(port);
  res = os_typed_session_begin_close(&priv->session, net.v, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Pattern A: one quiesce drains both active task ops and listener callbacks */
  res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);

  /* Network interface stays registered and online after observational close */
  return OS_RESULT_OK;
}

os_result os_usb_net_get_info(os_usb_net net, os_usb_net_info *out)
{
  struct os_usb_net_port *port = NULL;
  usb_net_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  res = net_acquire_op(net, true, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = net_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->session.lock);
  memcpy(out->ifname, port->bridge.ifname, sizeof(out->ifname));
  out->ifname[sizeof(out->ifname) - 1u] = '\0';
  memcpy(out->mac, port->mac, 6u);
  out->mtu = OS_USB_NET_ETH_MTU;
  out->ntb_in_max_bytes = port->config.ntb_in_max_bytes;
  out->ntb_out_max_bytes = port->config.ntb_out_max_bytes;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  net_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_net_get_state(os_usb_net net, os_usb_net_state *out)
{
  struct os_usb_net_port *port = NULL;
  usb_net_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  res = net_acquire_op(net, true, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = net_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->session.lock);
  out->configured = port->configured;
  out->link_up = port->link_up;
  out->netdev_registered = port->netdev_registered;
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
  spin_unlock_irqrestore(&priv->session.lock, flags);

  net_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_net_set_listener(os_usb_net net,
                                  os_usb_net_listener *listener,
                                  uint32_t event_mask)
{
  struct os_usb_net_port *port = NULL;
  usb_net_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_net_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return usb_net_res(OS_INVALID_ARGUMENT);
    }

  res = net_acquire_op(net, false, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = net_priv(port);
  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &port->resetting,
                                           &flags))
    {
      net_release_op(port);
      return usb_net_res(OS_CANCELLED);
    }

  port->listener = NULL;
  port->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing && !port->resetting)
    {
      port->listener = listener;
      port->listener_mask = listener != NULL ? (event_mask & OS_USB_NET_EV_ALL) : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = usb_net_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  net_release_op(port);
  return res;
}
