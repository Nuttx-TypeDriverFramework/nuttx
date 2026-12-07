#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/eth.h>
#include <nuttx/typed/backend/eth_storage.h>
#ifdef OS_NETDEV_BRIDGE_HOST_TEST
#  include <drivers/typed/net/netdev_bridge_test.h>
#endif
#include <nuttx/typed/eth.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#ifdef __NuttX__
#  include <nuttx/clock.h>
#  include <nuttx/wqueue.h>
#endif

#define OS_ETH_MIN_FRAME_LEN        14u
#define OS_ETH_DEFAULT_MTU          1500u
#define OS_ETH_MIN_MTU              68u
#define OS_ETH_MAX_MTU              1500u
#define OS_ETH_MAX_VLAN_OVERHEAD    18u /* 14B Ethernet header + 4B optional 802.1Q tag */
#define OS_ETH_DEFAULT_POLL_MS      500u
#define OS_ETH_MDIO_MAX_ADDR        31u
#define OS_ETH_MDIO_MAX_REG         31u

typedef struct eth_sync_priv
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       mdio_lock;
#ifdef __NuttX__
  struct work_s          link_work;
#endif
} eth_sync_priv;

_Static_assert(sizeof(os_eth) == 4u, "os_eth handle must be 4 bytes");
_Static_assert(sizeof(eth_sync_priv) <=
               sizeof(((os_eth_dev *)0)->sync_storage),
               "os_eth_dev.sync_storage too small");
_Static_assert(_Alignof(eth_sync_priv) <= _Alignof(uint64_t),
               "os_eth_dev.sync_storage alignment mismatch");

static os_typed_registry g_eth_reg = OS_TYPED_REGISTRY_INIT;

static inline os_result eth_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_NET, 0u, 0u);
}

static inline os_result eth_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_NET);
}

static inline eth_sync_priv *eth_priv(os_eth_dev *port)
{
  return (eth_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_eth_dev *eth_from_reg_node(os_typed_reg_node *node)
{
  eth_sync_priv *priv = OS_CONTAINER_OF(node, eth_sync_priv, reg_node);
  return (os_eth_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_eth_dev, sync_storage));
}

static inline bool is_eth_port_ready(const os_eth_dev *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         !port->resetting &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static bool is_valid_eth_prefix(const char *prefix)
{
  size_t len = 0u;

  if (prefix == NULL)
    {
      return false;
    }

  while (prefix[len] != '\0')
    {
      char c = prefix[len];
      bool is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
      if (!is_alpha || len >= 10u)
        {
          return false;
        }
      len++;
    }

  return len >= 1u && len <= 10u;
}

static bool is_valid_unicast_mac(const uint8_t mac[6])
{
  uint8_t or_all;

  if (mac == NULL)
    {
      return false;
    }

  or_all = (uint8_t)(mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]);
  if (or_all == 0u)
    {
      return false;
    }

  /* Bit 0 of octet 0 must be 0 (unicast) */
  return (mac[0] & 0x01u) == 0u;
}

static os_eth_dev *find_eth_port_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_eth_reg, slot);
  return node != NULL ? eth_from_reg_node(node) : NULL;
}

/* =========================================================================
 * Event Notification & Handle Op Refcounting
 * ========================================================================= */

static void eth_notify_event(os_eth_dev *port, uint32_t events)
{
  eth_sync_priv *priv;
  os_eth_listener *cb = NULL;
  uint32_t hit = 0u;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing && !port->resetting &&
      port->listener != NULL && port->listener->on_event != NULL)
    {
      hit = port->listener_mask & events;
      if (hit != 0u &&
          priv->session.active_ops < UINT32_MAX &&
          os_typed_listener_slot_enter_locked(&priv->listener_slot))
        {
          cb = port->listener;
          priv->session.active_ops++;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, hit);
  os_typed_listener_slot_leave(&priv->listener_slot, &priv->session.lock);
  os_typed_session_release_op(&priv->session);
}

static os_result eth_acquire_op(os_eth handle,
                                bool allow_isr,
                                os_eth_dev **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_eth_dev *port;
  eth_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  *out_port = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return eth_res(OS_NOT_FOUND);
    }

  port = find_eth_port_by_slot(slot);
  if (!is_eth_port_ready(port))
    {
      return eth_res(OS_NOT_FOUND);
    }

  priv = eth_priv(port);
  res = os_typed_session_acquire_op(&priv->session,
                                    handle.v,
                                    OS_DOMAIN_NET,
                                    allow_isr,
                                    NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_release_op(&priv->session);
      return eth_res(OS_NOT_FOUND);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  *out_port = port;
  return OS_RESULT_OK;
}

static void eth_release_op(os_eth_dev *port)
{
  os_typed_session_release_op(&eth_priv(port)->session);
}

/* =========================================================================
 * PHY Link Polling Step (LPWORK on NuttX, Direct Step in Host Test)
 * ========================================================================= */

static void eth_poll_link_step(os_eth_dev *port)
{
  eth_sync_priv *priv;
  os_phy_backend *phy = NULL;
  os_eth_backend *hw = NULL;
  os_phy_link_status status;
  os_result res;
  bool prev_up = false;
  bool prev_duplex = false;
  uint16_t prev_speed = 0u;
  bool link_toggled = false;
  bool params_changed = false;
  bool should_notify = false;
  bool notify_up = false;
  irqstate_t flags;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->resetting || !port->ifup || !port->phy_attached ||
      port->phy == NULL || port->phy->ops == NULL ||
      port->phy->ops->poll_link == NULL || port->hw == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }
  phy = port->phy;
  hw = port->hw;
  prev_up = port->link_up;
  prev_duplex = port->full_duplex;
  prev_speed = port->speed_mbps;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  memset(&status, 0, sizeof(status));
  res = phy->ops->poll_link(phy, &status);
  if (res.code != OS_OK)
    {
      return;
    }

  if (!status.link_up)
    {
      status.full_duplex = false;
      status.speed_mbps = 0u;
    }

  link_toggled = (status.link_up != prev_up);
  params_changed = link_toggled ||
                   (status.link_up &&
                    (status.full_duplex != prev_duplex ||
                     status.speed_mbps != prev_speed));
  if (!params_changed)
    {
      return;
    }

  if (hw->ops != NULL && hw->ops->set_link != NULL)
    {
      res = hw->ops->set_link(hw, &status);
      if (res.code != OS_OK && status.link_up)
        {
          return;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->resetting && port->ifup)
    {
      bool actual_toggle = (status.link_up != port->link_up);
      port->link_up = status.link_up;
      port->full_duplex = status.full_duplex;
      port->speed_mbps = status.speed_mbps;
      if (actual_toggle)
        {
          port->link_changes++;
          should_notify = true;
          notify_up = status.link_up;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (should_notify)
    {
      os_netdev_bridge_set_carrier(&port->bridge, notify_up);
      eth_notify_event(port, notify_up ? OS_ETH_EV_LINK_UP : OS_ETH_EV_LINK_DOWN);
    }
}

#ifdef __NuttX__
static void eth_link_worker(FAR void *arg)
{
  os_eth_dev *port = (os_eth_dev *)arg;
  eth_sync_priv *priv;
  bool reschedule = false;
  uint32_t interval_ms = OS_ETH_DEFAULT_POLL_MS;
  irqstate_t flags;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  eth_poll_link_step(port);

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->initialized && !port->resetting && port->ifup && port->phy_attached)
    {
      reschedule = true;
      if (port->phy_info.poll_interval_ms > 0u)
        {
          interval_ms = port->phy_info.poll_interval_ms;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (reschedule)
    {
      clock_t delay = MSEC2TICK(interval_ms);
      if (delay == 0)
        {
          delay = 1;
        }
      (void)work_queue(LPWORK, &priv->link_work, eth_link_worker, port, delay);
    }
}
#endif

#ifdef OS_NETDEV_BRIDGE_HOST_TEST
void os_eth_host_poll_link_once(os_eth_dev *eth_dev)
{
  eth_poll_link_step(eth_dev);
}
#endif

/* =========================================================================
 * Unified Netdev Bridge Operations (Zero void*, OS_CONTAINER_OF)
 * ========================================================================= */

static os_result eth_bridge_ifup(os_netdev_bridge *bridge)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  os_result res;
  irqstate_t flags;

  /* Serialize hw->ops->ifup() (which may reset heth / DMAMR.SWR) against
   * concurrent os_eth_phy_read/write() MDIO accesses via priv->mdio_lock.
   * Lock order is strictly monotonic: netdev_lock -> mdio_lock -> session.lock
   * (os_eth_mdio_read/write never acquire netdev_lock).
   */
  OS_TRY(os_typed_pi_lock_acquire(&priv->mdio_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_NET));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->initialized || port->resetting || !port->phy_attached ||
      port->hw == NULL || port->hw->ops == NULL || port->hw->ops->ifup == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->mdio_lock);
      return eth_res(OS_UNAVAILABLE);
    }
  if (port->ifup)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->mdio_lock);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = port->hw->ops->ifup(port->hw);
  os_typed_pi_lock_release(&priv->mdio_lock);
  if (res.code != OS_OK)
    {
      return eth_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (port->hw->ops->ifdown != NULL)
        {
          port->hw->ops->ifdown(port->hw);
        }
      return eth_res(OS_UNAVAILABLE);
    }
  port->ifup = true;
  port->link_up = false;
  port->full_duplex = false;
  port->speed_mbps = 0u;
  port->rx_pending_valid = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

#ifdef __NuttX__
  (void)work_queue(LPWORK, &priv->link_work, eth_link_worker, port, 0);
#endif

  return OS_RESULT_OK;
}

static void eth_bridge_ifdown(os_netdev_bridge *bridge)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  bool was_link_up = false;
  bool resetting = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  resetting = port->resetting;
  port->ifup = false;
  was_link_up = port->link_up;
  port->link_up = false;
  port->full_duplex = false;
  port->speed_mbps = 0u;
  port->rx_pending_valid = false;
  if (was_link_up)
    {
      port->link_changes++;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

#ifdef __NuttX__
  (void)work_cancel_sync(LPWORK, &priv->link_work);
  (void)work_cancel_sync(LPWORK, &priv->link_work);
#endif

  os_netdev_bridge_set_carrier(&port->bridge, false);

  if (!resetting && port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->ifdown != NULL)
    {
      port->hw->ops->ifdown(port->hw);
    }

  if (was_link_up)
    {
      eth_notify_event(port, OS_ETH_EV_LINK_DOWN);
    }
}

static os_result eth_bridge_tx_begin(os_netdev_bridge *bridge,
                                     uint32_t frame_len,
                                     uint8_t **out_dst,
                                     uint32_t *out_token)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  bool can_tx;
  uint32_t max_frame;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  can_tx = port->initialized && !port->resetting && port->ifup && port->link_up;
  max_frame = (uint32_t)port->config.mtu + OS_ETH_MAX_VLAN_OVERHEAD;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!can_tx)
    {
      return eth_res(OS_BUSY);
    }

  if (frame_len < OS_ETH_MIN_FRAME_LEN || frame_len > max_frame)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->tx_errors++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return eth_res(OS_INVALID_ARGUMENT);
    }

  return eth_norm_res(port->hw->ops->tx_begin(port->hw, frame_len,
                                              out_dst, out_token));
}

static os_result eth_bridge_tx_commit(os_netdev_bridge *bridge,
                                      uint32_t frame_len,
                                      uint32_t token)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  os_result res;
  irqstate_t flags;

  res = port->hw->ops->tx_commit(port->hw, frame_len, token);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (res.code == OS_OK)
    {
      port->tx_frames++;
      port->tx_bytes += frame_len;
    }
  else
    {
      port->tx_errors++;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return eth_norm_res(res);
}

static void eth_bridge_tx_abort(os_netdev_bridge *bridge, uint32_t token)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);

  if (port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->tx_abort != NULL)
    {
      port->hw->ops->tx_abort(port->hw, token);
    }
}

static uint32_t eth_bridge_tx_reclaim_poll(os_netdev_bridge *bridge)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  bool active;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  active = port->initialized && !port->resetting && port->ifup;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!active || port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->tx_reclaim_poll == NULL)
    {
      return 0u;
    }

  return port->hw->ops->tx_reclaim_poll(port->hw);
}

static bool eth_bridge_rx_peek(os_netdev_bridge *bridge,
                               const uint8_t **out_frame,
                               uint16_t *out_len,
                               uint32_t *out_token)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  bool active;
  bool got;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  active = port->initialized && !port->resetting && port->ifup;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!active || port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->rx_peek == NULL)
    {
      return false;
    }

  got = port->hw->ops->rx_peek(port->hw, out_frame, out_len, out_token);
  if (got)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->rx_pending_valid = true;
      port->rx_pending_len = *out_len;
      port->rx_pending_token = *out_token;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  return got;
}

static void eth_bridge_rx_consume(os_netdev_bridge *bridge,
                                  uint32_t token,
                                  bool delivered)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  irqstate_t flags;

  if (port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->rx_consume != NULL)
    {
      port->hw->ops->rx_consume(port->hw, token, delivered);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (delivered)
    {
      port->rx_frames++;
      if (port->rx_pending_valid && port->rx_pending_token == token)
        {
          port->rx_bytes += port->rx_pending_len;
        }
    }
  else
    {
      port->rx_drops++;
    }
  port->rx_pending_valid = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);
}

#ifdef CONFIG_NET_MCASTGROUP
static os_result eth_bridge_addmac(os_netdev_bridge *bridge,
                                   const uint8_t mac[6])
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  bool active;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  active = port->initialized && !port->resetting;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!active)
    {
      return eth_res(OS_UNAVAILABLE);
    }

  if (port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->addmac == NULL)
    {
      return eth_res(OS_UNSUPPORTED);
    }

  return eth_norm_res(port->hw->ops->addmac(port->hw, mac));
}

static os_result eth_bridge_rmmac(os_netdev_bridge *bridge,
                                  const uint8_t mac[6])
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  bool active;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  active = port->initialized && !port->resetting;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!active)
    {
      return eth_res(OS_UNAVAILABLE);
    }

  if (port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->rmmac == NULL)
    {
      return eth_res(OS_UNSUPPORTED);
    }

  return eth_norm_res(port->hw->ops->rmmac(port->hw, mac));
}
#endif

static const os_netdev_bridge_ops g_eth_bridge_ops =
{
  .ifup            = eth_bridge_ifup,
  .ifdown          = eth_bridge_ifdown,
  .tx_begin        = eth_bridge_tx_begin,
  .tx_commit       = eth_bridge_tx_commit,
  .tx_abort        = eth_bridge_tx_abort,
  .tx_reclaim_poll = eth_bridge_tx_reclaim_poll,
  .rx_peek         = eth_bridge_rx_peek,
  .rx_consume      = eth_bridge_rx_consume,
#ifdef CONFIG_NET_MCASTGROUP
  .addmac          = eth_bridge_addmac,
  .rmmac           = eth_bridge_rmmac,
#endif
};

/* =========================================================================
 * Backend Registration, MDIO Bus & Stage-40 PHY Attachment
 * ========================================================================= */

os_eth_dev *os_eth_backend_register(const os_device_desc *dev,
                                    os_eth_backend *hw)
{
  const os_eth_family_config_t *cfg;
  const char *prefix;
  os_eth_dev *port;
  eth_sync_priv *priv;
  uint8_t mac[6];
  os_result res;
  irqstate_t flags;

  if (dev == NULL || dev->family != OS_FAMILY_ETH ||
      dev->runtime == NULL || dev->family_config == NULL ||
      hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  if (hw->ops->ifup == NULL || hw->ops->ifdown == NULL ||
      hw->ops->set_link == NULL || hw->ops->tx_begin == NULL ||
      hw->ops->tx_commit == NULL || hw->ops->tx_abort == NULL ||
      hw->ops->rx_peek == NULL || hw->ops->rx_consume == NULL ||
      hw->ops->mdio_read == NULL || hw->ops->mdio_write == NULL ||
      hw->ops->get_mac == NULL)
    {
      return NULL;
    }

  cfg = (const os_eth_family_config_t *)dev->family_config;
  prefix = (cfg->netif_prefix != NULL && cfg->netif_prefix[0] != '\0')
             ? cfg->netif_prefix
             : "eth";
  if (!is_valid_eth_prefix(prefix) ||
      cfg->tx_desc_count == 0u ||
      cfg->tx_desc_count > OS_NETDEV_BRIDGE_MAX_TX_SLOTS ||
      cfg->rx_desc_count == 0u)
    {
      return NULL;
    }

  if (cfg->mtu != 0u &&
      (cfg->mtu < OS_ETH_MIN_MTU || cfg->mtu > OS_ETH_MAX_MTU))
    {
      return NULL;
    }

  if (cfg->has_mac)
    {
      if (cfg->mac.data == NULL || cfg->mac.len != 6u ||
          !is_valid_unicast_mac(cfg->mac.data))
        {
          return NULL;
        }
    }

  memset(mac, 0, sizeof(mac));
  res = hw->ops->get_mac(hw, mac);
  if (res.code != OS_OK || !is_valid_unicast_mac(mac))
    {
      return NULL;
    }

  port = (os_eth_dev *)(uintptr_t)dev->runtime;
  if (port->initialized || port->registered)
    {
      return NULL;
    }
  memset(port, 0, sizeof(*port));

  priv = eth_priv(port);
  if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
    {
      return NULL;
    }
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      os_typed_session_destroy(&priv->session);
      return NULL;
    }
  if (os_typed_pi_lock_init(&priv->mdio_lock).code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_session_destroy(&priv->session);
      return NULL;
    }

  if (os_typed_reg_add(&g_eth_reg, &priv->reg_node).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->mdio_lock);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_session_destroy(&priv->session);
      return NULL;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.slot = priv->reg_node.slot;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  port->dev = dev;
  port->hw = hw;
  port->config = *cfg;
  port->config.netif_prefix = prefix;
  if (port->config.mtu == 0u)
    {
      port->config.mtu = OS_ETH_DEFAULT_MTU;
    }
  memcpy(port->mac, mac, 6u);
  port->initialized = true;
  port->registered = true;

  /* Stage 30: Do NOT register netdev or start link_work yet; wait for Stage 40
   * PHY driver to complete hardware reset + PHYID check and call
   * os_eth_attach_phy().
   */
  return port;
}

os_eth_dev *os_eth_find_by_device(const os_device_desc *dev)
{
  os_eth_dev *port;

  if (dev == NULL || dev->family != OS_FAMILY_ETH || dev->runtime == NULL)
    {
      return NULL;
    }

  port = (os_eth_dev *)(uintptr_t)dev->runtime;
  if (!port->initialized || !port->registered || port->resetting)
    {
      return NULL;
    }

  return port;
}

os_result os_eth_mdio_read(os_eth_dev *eth_dev,
                           uint8_t phy_addr,
                           uint8_t reg,
                           uint16_t *out_val)
{
  eth_sync_priv *priv;
  os_result res;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (eth_dev == NULL || !eth_dev->initialized || !eth_dev->registered ||
      eth_dev->resetting || out_val == NULL ||
      phy_addr > OS_ETH_MDIO_MAX_ADDR || reg > OS_ETH_MDIO_MAX_REG)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  priv = eth_priv(eth_dev);
  OS_TRY(os_typed_pi_lock_acquire(&priv->mdio_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_NET));
  if (eth_dev->resetting || eth_dev->hw == NULL || eth_dev->hw->ops == NULL ||
      eth_dev->hw->ops->mdio_read == NULL)
    {
      os_typed_pi_lock_release(&priv->mdio_lock);
      return eth_res(OS_UNAVAILABLE);
    }

  res = eth_dev->hw->ops->mdio_read(eth_dev->hw, phy_addr, reg, out_val);
  os_typed_pi_lock_release(&priv->mdio_lock);
  return eth_norm_res(res);
}

os_result os_eth_mdio_write(os_eth_dev *eth_dev,
                            uint8_t phy_addr,
                            uint8_t reg,
                            uint16_t val)
{
  eth_sync_priv *priv;
  os_result res;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (eth_dev == NULL || !eth_dev->initialized || !eth_dev->registered ||
      eth_dev->resetting ||
      phy_addr > OS_ETH_MDIO_MAX_ADDR || reg > OS_ETH_MDIO_MAX_REG)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  priv = eth_priv(eth_dev);
  OS_TRY(os_typed_pi_lock_acquire(&priv->mdio_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_NET));
  if (eth_dev->resetting || eth_dev->hw == NULL || eth_dev->hw->ops == NULL ||
      eth_dev->hw->ops->mdio_write == NULL)
    {
      os_typed_pi_lock_release(&priv->mdio_lock);
      return eth_res(OS_UNAVAILABLE);
    }

  res = eth_dev->hw->ops->mdio_write(eth_dev->hw, phy_addr, reg, val);
  os_typed_pi_lock_release(&priv->mdio_lock);
  return eth_norm_res(res);
}

os_result os_eth_attach_phy(os_eth_dev *eth_dev,
                            os_phy_backend *phy,
                            const os_phy_info *info)
{
  eth_sync_priv *priv;
  os_netdev_bridge_config bcfg;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (eth_dev == NULL || !eth_dev->initialized || !eth_dev->registered ||
      eth_dev->resetting || phy == NULL || phy->ops == NULL ||
      phy->ops->poll_link == NULL || info == NULL ||
      info->phy_addr > OS_ETH_MDIO_MAX_ADDR)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  priv = eth_priv(eth_dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (eth_dev->phy_attached)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return eth_res(OS_ALREADY_EXISTS);
    }
  eth_dev->phy = phy;
  eth_dev->phy_info = *info;
  if (eth_dev->phy_info.poll_interval_ms == 0u)
    {
      eth_dev->phy_info.poll_interval_ms = OS_ETH_DEFAULT_POLL_MS;
    }
  eth_dev->phy_attached = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  memset(&bcfg, 0, sizeof(bcfg));
  bcfg.ifname_prefix = eth_dev->config.netif_prefix;
  memcpy(bcfg.mac, eth_dev->mac, 6u);
  bcfg.tx_quota = eth_dev->config.tx_desc_count <= OS_NETDEV_BRIDGE_MAX_TX_SLOTS
                    ? eth_dev->config.tx_desc_count
                    : OS_NETDEV_BRIDGE_MAX_TX_SLOTS;
  bcfg.rx_quota = eth_dev->config.rx_desc_count <= OS_NETDEV_BRIDGE_MAX_TX_SLOTS
                    ? eth_dev->config.rx_desc_count
                    : OS_NETDEV_BRIDGE_MAX_TX_SLOTS;
  bcfg.work_queue = 0u; /* HPWORK */
  bcfg.err_domain = OS_DOMAIN_NET;

  res = os_netdev_bridge_register(&eth_dev->bridge, &g_eth_bridge_ops, &bcfg);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      eth_dev->phy_attached = false;
      eth_dev->phy = NULL;
      memset(&eth_dev->phy_info, 0, sizeof(eth_dev->phy_info));
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return eth_norm_res(res);
    }

  return OS_RESULT_OK;
}

void os_eth_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_eth_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_eth_dev *port = eth_from_reg_node(cur);
      eth_sync_priv *priv = eth_priv(port);
      os_phy_backend *phy;
      os_eth_backend *hw;
      irqstate_t flags;

      cur->next = NULL;
      cur->slot = 0u;

      if (!port->initialized)
        {
          cur = next;
          continue;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.closing = true;
      priv->session.abort_seq++;
      port->resetting = true;
      port->registered = false;
      port->ifup = false;
      port->link_up = false;
      port->full_duplex = false;
      port->speed_mbps = 0u;
      port->listener = NULL;
      port->listener_mask = 0u;
      port->rx_pending_valid = false;
      os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                          &priv->session.lock,
                                          &flags);
      phy = port->phy;
      hw = port->hw;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      (void)os_typed_session_wait_quiesce(&priv->session,
                                          OS_DEADLINE_INFINITE,
                                          OS_DOMAIN_NET);

      /* FIRST cancel link_work, drain any in-flight MDIO lock holder, and shut
       * down child PHY (while MAC MDIO hardware is still powered), then stop
       * MAC hardware & IRQs so zero new ISR or LPWORK callbacks can fire into
       * the netdev bridge, THEN unregister the netdev bridge cleanly.
       */
#ifdef __NuttX__
      (void)work_cancel_sync(LPWORK, &priv->link_work);
      (void)work_cancel_sync(LPWORK, &priv->link_work);
#endif

      if (os_typed_pi_lock_acquire(&priv->mdio_lock,
                                   OS_DEADLINE_INFINITE,
                                   OS_DOMAIN_NET).code == OS_OK)
        {
          os_typed_pi_lock_release(&priv->mdio_lock);
        }

      if (phy != NULL && phy->ops != NULL && phy->ops->shutdown != NULL)
        {
          (void)phy->ops->shutdown(phy);
        }

      if (hw != NULL && hw->ops != NULL && hw->ops->shutdown != NULL)
        {
          (void)hw->ops->shutdown(hw);
        }

      os_netdev_bridge_unregister(&port->bridge);

      os_typed_pi_lock_destroy(&priv->mdio_lock);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_session_destroy(&priv->session);
      port->phy_attached = false;
      port->phy = NULL;
      port->hw = NULL;
      port->initialized = false;
      cur = next;
    }
}

void os_eth_backend_notify_rx(os_eth_dev *dev)
{
  if (dev != NULL && dev->initialized && !dev->resetting &&
      dev->bridge.registered)
    {
      os_netdev_bridge_rxready(&dev->bridge);
    }
}

void os_eth_backend_notify_tx_done(os_eth_dev *dev, uint32_t completed_count)
{
  if (dev != NULL && dev->initialized && !dev->resetting &&
      dev->bridge.registered)
    {
      os_netdev_bridge_txdone_n(&dev->bridge, completed_count);
    }
}

void os_eth_backend_record_rx_drop(os_eth_dev *dev)
{
  eth_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  priv = eth_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  dev->rx_drops++;
  spin_unlock_irqrestore(&priv->session.lock, flags);
}

void os_eth_backend_record_tx_error(os_eth_dev *dev)
{
  eth_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  priv = eth_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  dev->tx_errors++;
  spin_unlock_irqrestore(&priv->session.lock, flags);
}

/* =========================================================================
 * Public Typed API (Uniform open_device & close(eth, deadline), Zero void*)
 * ========================================================================= */

os_result os_eth_open_device(const struct os_device_desc *dev, os_eth *out)
{
  os_eth_dev *port;
  eth_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;

  if (out != NULL)
    {
      *out = OS_ETH_INVALID;
    }

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_ETH)
    {
      return eth_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return eth_res(OS_UNAVAILABLE);
    }

  port = os_eth_find_by_device(dev);
  if (!is_eth_port_ready(port))
    {
      return eth_res(OS_UNAVAILABLE);
    }

  priv = eth_priv(port);
  OS_TRY(os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_NET));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!is_eth_port_ready(port))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_finish_close(&priv->session);
      return eth_res(OS_UNAVAILABLE);
    }
  port->listener = NULL;
  port->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_eth_open(const os_eth_alias *alias, os_eth *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ETH_INVALID;
    }

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_ETH, &dev);
  if (res.code != OS_OK)
    {
      return eth_norm_res(res);
    }

  return os_eth_open_device(dev, out);
}

os_result os_eth_open_path(const char *path, os_eth *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ETH_INVALID;
    }

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_ETH, &dev);
  if (res.code != OS_OK)
    {
      return eth_norm_res(res);
    }

  return os_eth_open_device(dev, out);
}

os_result os_eth_close(os_eth eth, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_eth_dev *port;
  eth_sync_priv *priv;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(eth.v, &slot, &gen))
    {
      return eth_res(OS_NOT_FOUND);
    }

  port = find_eth_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return eth_res(OS_NOT_FOUND);
    }

  priv = eth_priv(port);
  OS_TRY(os_typed_session_begin_close(&priv->session, eth.v, OS_DOMAIN_NET));

  /* Drain active ops (including bounded MDIO diagnostics) and in-flight
   * listener callbacks up to deadline; on OS_TIMEOUT, listener stays intact.
   */
  OS_TRY(os_typed_session_wait_quiesce(&priv->session, deadline,
                                       OS_DOMAIN_NET));

  flags = spin_lock_irqsave(&priv->session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);

  /* Closing the observational/control handle keeps netdev online */
  return OS_RESULT_OK;
}

os_result os_eth_get_info(os_eth eth, os_eth_info *out)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = eth_acquire_op(eth, true, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = eth_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->session.lock);
  memcpy(out->ifname, port->bridge.ifname, sizeof(out->ifname));
  out->ifname[sizeof(out->ifname) - 1u] = '\0';
  memcpy(out->mac, port->mac, 6u);
  out->phy_addr = port->phy_info.phy_addr;
  out->rmii = port->config.rmii;
  out->phy_id = port->phy_info.phy_id;
  out->mtu = port->config.mtu;
  out->tx_desc_count = port->config.tx_desc_count;
  out->rx_desc_count = port->config.rx_desc_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  eth_release_op(port);
  return OS_RESULT_OK;
}

os_result os_eth_get_state(os_eth eth, os_eth_state *out)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = eth_acquire_op(eth, true, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = eth_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->session.lock);
  out->ifup = port->ifup;
  out->link_up = port->link_up;
  out->full_duplex = port->full_duplex;
  out->speed_mbps = port->speed_mbps;
  out->rx_frames = port->rx_frames;
  out->rx_bytes = port->rx_bytes;
  out->tx_frames = port->tx_frames;
  out->tx_bytes = port->tx_bytes;
  out->rx_drops = port->rx_drops;
  out->tx_errors = port->tx_errors;
  out->link_changes = port->link_changes;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  eth_release_op(port);
  return OS_RESULT_OK;
}

os_result os_eth_set_listener(os_eth eth,
                              os_eth_listener *listener,
                              uint32_t event_mask)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  os_result res;
  irqstate_t flags = 0u;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = eth_acquire_op(eth, false, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = eth_priv(port);
  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &port->resetting,
                                           &flags))
    {
      eth_release_op(port);
      return eth_res(OS_CANCELLED);
    }

  port->listener = NULL;
  port->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing && !port->resetting)
    {
      port->listener = listener;
      port->listener_mask = listener != NULL ? (event_mask & OS_ETH_EV_ALL) : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = eth_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  eth_release_op(port);
  return res;
}

os_result os_eth_phy_read(os_eth eth, uint8_t reg, uint16_t *out_val)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  bool attached;
  uint8_t phy_addr;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (out_val == NULL || reg > OS_ETH_MDIO_MAX_REG)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = eth_acquire_op(eth, false, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  attached = port->phy_attached;
  phy_addr = port->phy_info.phy_addr;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!attached)
    {
      eth_release_op(port);
      return eth_res(OS_UNAVAILABLE);
    }

  res = os_eth_mdio_read(port, phy_addr, reg, out_val);
  eth_release_op(port);
  return res;
}

os_result os_eth_phy_write(os_eth eth, uint8_t reg, uint16_t val)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  bool attached;
  uint8_t phy_addr;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (reg > OS_ETH_MDIO_MAX_REG)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = eth_acquire_op(eth, false, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  attached = port->phy_attached;
  phy_addr = port->phy_info.phy_addr;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!attached)
    {
      eth_release_op(port);
      return eth_res(OS_UNAVAILABLE);
    }

  res = os_eth_mdio_write(port, phy_addr, reg, val);
  eth_release_op(port);
  return res;
}
