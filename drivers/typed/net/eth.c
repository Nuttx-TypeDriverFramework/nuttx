#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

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

#define OS_ETH_MIN_FRAME_LEN     14u
#define OS_ETH_DEFAULT_MTU       1500u
#define OS_ETH_MIN_MTU           68u
#define OS_ETH_MAX_MTU           1500u
#define OS_ETH_MAX_VLAN_OVERHEAD 18u /* 14B Ethernet header + 4B 802.1Q tag */
#define OS_ETH_DEFAULT_POLL_MS   500u
#define OS_ETH_MDIO_MAX_ADDR     31u
#define OS_ETH_MDIO_MAX_REG      31u

typedef struct eth_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       mdio_lock;
#ifdef __NuttX__
  struct work_s          link_work;
#endif
  bool                   lock_ready;
} eth_sync_priv;

_Static_assert(sizeof(os_eth) == 4u, "os_eth handle must be 4 bytes");
_Static_assert(offsetof(eth_sync_priv, sync) == 0u,
               "eth_sync_priv.sync must sit at offset 0");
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

static inline os_eth_dev *eth_from_sync(os_typed_dev_sync *sync)
{
  eth_sync_priv *priv = OS_CONTAINER_OF(sync, eth_sync_priv, sync);
  return (os_eth_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(os_eth_dev, sync_storage));
}

static inline bool eth_is_initialized_acq(const os_eth_dev *port)
{
  return port != NULL &&
         __atomic_load_n(&port->initialized, __ATOMIC_ACQUIRE);
}

static inline bool eth_is_live_locked(const os_eth_dev *port,
                                      const eth_sync_priv *priv)
{
  return __atomic_load_n(&port->initialized, __ATOMIC_RELAXED) &&
         priv->sync.session.slot != 0u &&
         !os_typed_session_is_resetting_locked(&priv->sync.session);
}

static inline void eth_set_initialized_rel(os_eth_dev *port, bool val)
{
  __atomic_store_n(&port->initialized, val, __ATOMIC_RELEASE);
}

static bool is_valid_unicast_mac(const uint8_t mac[6])
{
  uint8_t or_all;

  if (mac == NULL)
    {
      return false;
    }

  or_all = (uint8_t)(mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]);
  return or_all != 0u && (mac[0] & 0x01u) == 0u;
}

/* Pin session.active_ops for device-scoped backend/netdev/MDIO work that may
 * execute even while no observational os_eth handle is open.
 */
static os_result eth_pin_dev_op_locked(os_eth_dev *port, eth_sync_priv *priv)
{
  if (!eth_is_live_locked(port, priv))
    {
      return eth_res(OS_UNAVAILABLE);
    }

  if (priv->sync.session.active_ops == UINT32_MAX)
    {
      return eth_res(OS_BUSY);
    }

  priv->sync.session.active_ops++;
  return OS_RESULT_OK;
}

static os_result eth_pin_dev_op(os_eth_dev *port)
{
  eth_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (!eth_is_initialized_acq(port))
    {
      return eth_res(OS_UNAVAILABLE);
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = eth_pin_dev_op_locked(port, priv);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return res;
}

static os_typed_listener_slot *eth_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  os_eth_dev *port = eth_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
  return &eth_priv(port)->listener_slot;
}

static os_typed_listener_slot *eth_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, eth_sync_priv, sync)->listener_slot;
}

typedef struct eth_listener_ctx
{
  os_typed_listener_update_ctx base;
  os_eth_listener             *listener;
  uint32_t                     event_mask;
} eth_listener_ctx;

static void eth_install_listener_locked(os_typed_dev_sync *sync,
                                        os_typed_listener_update_ctx *base)
{
  const eth_listener_ctx *ctx =
    OS_CONTAINER_OF(base, eth_listener_ctx, base);
  os_eth_dev *port = eth_from_sync(sync);

  port->listener = ctx->listener;
  port->listener_mask = ctx->event_mask & OS_ETH_EV_ALL;
}

static const os_typed_listener_update_ops g_eth_listener_ops =
{
  .get_slot       = eth_get_listener_slot,
  .check_locked   = NULL,
  .detach_locked  = eth_detach_listener_locked,
  .install_locked = eth_install_listener_locked,
};

/* =========================================================================
 * Event Notification & Handle Op Refcounting
 * =========================================================================
 */

static void eth_notify_event(os_eth_dev *port, uint32_t events)
{
  eth_sync_priv *priv;
  os_eth_listener *cb = NULL;
  uint32_t hit = 0u;
  irqstate_t flags;

  if (!eth_is_initialized_acq(port) || events == 0u)
    {
      return;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(port, priv) &&
      os_typed_session_is_active_locked(&priv->sync.session) &&
      port->listener != NULL && port->listener->on_event != NULL)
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

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, hit);
  os_typed_session_leave_listener(&priv->sync.session, &priv->listener_slot);
}

static os_result eth_acquire_op(os_eth handle,
                                bool allow_isr,
                                bool cancel_on_close,
                                os_eth_dev **out_port)
{
  os_typed_dev_sync *sync = NULL;

  *out_port = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_acquire_op(&g_eth_reg, handle.v, OS_DOMAIN_NET,
                                 allow_isr, cancel_on_close, NULL, &sync));
  *out_port = eth_from_sync(sync);
  return OS_RESULT_OK;
}

static inline void eth_release_op(os_eth_dev *port)
{
  os_typed_session_release_op(&eth_priv(port)->sync.session);
}

/* =========================================================================
 * PHY Link Polling Step (LPWORK on NuttX, Direct Step in Host Test)
 * =========================================================================
 */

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
  bool params_changed;
  bool should_notify = false;
  bool notify_up = false;
  irqstate_t flags;

  if (!eth_is_initialized_acq(port))
    {
      return;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!eth_is_live_locked(port, priv) || !port->ifup || !port->phy_attached ||
      port->phy == NULL || port->phy->ops == NULL ||
      port->phy->ops->poll_link == NULL || port->hw == NULL ||
      eth_pin_dev_op_locked(port, priv).code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  phy = port->phy;
  hw = port->hw;
  prev_up = port->link_up;
  prev_duplex = port->full_duplex;
  prev_speed = port->speed_mbps;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  memset(&status, 0, sizeof(status));
  res = phy->ops->poll_link(phy, &status);
  if (res.code != OS_OK)
    {
      eth_release_op(port);
      return;
    }

  if (!status.link_up)
    {
      status.full_duplex = false;
      status.speed_mbps = 0u;
    }

  params_changed = (status.link_up != prev_up) ||
                   (status.link_up &&
                    (status.full_duplex != prev_duplex ||
                     status.speed_mbps != prev_speed));
  if (!params_changed)
    {
      eth_release_op(port);
      return;
    }

  if (hw->ops != NULL && hw->ops->set_link != NULL)
    {
      res = hw->ops->set_link(hw, &status);
      if (res.code != OS_OK && status.link_up)
        {
          eth_release_op(port);
          return;
        }
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(port, priv) && port->ifup)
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
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (should_notify)
    {
      os_netdev_bridge_set_carrier(&port->bridge, notify_up);
    }

  /* Release device op pin before dispatching user listener so listener slot
   * acquires its own paired pin and close/set_listener observe exact callback
   * lifetime.
   */
  eth_release_op(port);

  if (should_notify)
    {
      eth_notify_event(port, notify_up ? OS_ETH_EV_LINK_UP
                                       : OS_ETH_EV_LINK_DOWN);
    }
}

#ifdef __NuttX__
static void eth_link_worker(FAR void *arg)
{
  os_eth_dev *port = (os_eth_dev *)arg;
  eth_sync_priv *priv;
  irqstate_t flags;

  if (!eth_is_initialized_acq(port))
    {
      return;
    }

  eth_poll_link_step(port);

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(port, priv) && port->ifup && port->phy_attached)
    {
      uint32_t interval_ms = port->phy_info.poll_interval_ms > 0u
                               ? port->phy_info.poll_interval_ms
                               : OS_ETH_DEFAULT_POLL_MS;
      clock_t delay = MSEC2TICK(interval_ms);
      if (delay == 0)
        {
          delay = 1;
        }
      /* Queue strictly under session.lock so ifdown/reset cannot slip between
       * checking port->ifup and scheduling the next poll tick.
       */
      (void)work_queue(LPWORK, &priv->link_work, eth_link_worker, port, delay);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static void eth_cancel_link_work_sync(eth_sync_priv *priv)
{
  /* Double work_cancel_sync handles the SMP multi-worker LPWORK case where a
   * running eth_link_worker already called work_queue() under session.lock
   * immediately before ifup became false: pass 1 drains worker #1, pass 2
   * drains any queued/started worker #2 (which observes !ifup and cannot
   * re-queue worker #3).
   */
  (void)work_cancel_sync(LPWORK, &priv->link_work);
  (void)work_cancel_sync(LPWORK, &priv->link_work);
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
 * =========================================================================
 */

static os_result eth_bridge_ifup(os_netdev_bridge *bridge)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  os_eth_backend *hw = NULL;
  os_result res;
  irqstate_t flags;

  /* Pin active_ops BEFORE acquiring mdio_lock so os_eth_family_reset()
   * quiesces all in-flight ifup/ifdown/mdio callers before destroying
   * mdio_lock. Lock order: netdev_lock -> mdio_lock -> session.lock.
   */
  res = eth_pin_dev_op(port);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_pi_lock_acquire(&priv->mdio_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_NET);
  if (res.code != OS_OK)
    {
      eth_release_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!eth_is_live_locked(port, priv) || port->phy == NULL ||
      port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->ifup == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = eth_res(OS_UNAVAILABLE);
      goto out_unlock_mdio;
    }
  if (port->ifup)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = OS_RESULT_OK;
      goto out_unlock_mdio;
    }
  hw = port->hw;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = hw->ops->ifup(hw);
  if (res.code != OS_OK)
    {
      res = eth_norm_res(res);
      goto out_unlock_mdio;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!eth_is_live_locked(port, priv))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (hw->ops->ifdown != NULL)
        {
          hw->ops->ifdown(hw);
        }
      res = eth_res(OS_UNAVAILABLE);
      goto out_unlock_mdio;
    }
  port->ifup = true;
  port->link_up = false;
  port->full_duplex = false;
  port->speed_mbps = 0u;
  port->rx_pending_valid = false;
#ifdef __NuttX__
  /* Queue link_work while still holding session.lock (eliminates race vs
   * eth_bridge_ifdown's work_cancel_sync).
   */
  (void)work_queue(LPWORK, &priv->link_work, eth_link_worker, port, 0);
#endif
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  res = OS_RESULT_OK;

out_unlock_mdio:
  os_typed_pi_lock_release(&priv->mdio_lock);
  eth_release_op(port);
  return res;
}

static void eth_bridge_ifdown(os_netdev_bridge *bridge)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv;
  bool was_link_up = false;
  bool pinned;
  irqstate_t flags;

  if (!eth_is_initialized_acq(port))
    {
      return;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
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
  pinned = (eth_pin_dev_op_locked(port, priv).code == OS_OK);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

#ifdef __NuttX__
  /* Cancel link_work strictly BEFORE acquiring mdio_lock to prevent AB-BA
   * deadlock with eth_link_worker -> phy->poll_link -> os_eth_mdio_read.
   */
  eth_cancel_link_work_sync(priv);
#endif

  os_netdev_bridge_set_carrier(&port->bridge, false);

  if (pinned)
    {
      os_eth_backend *hw = NULL;

      /* Serialize hw->ops->ifdown() against os_eth_mdio_read/write() using
       * mdio_lock (same lock order: netdev_lock -> mdio_lock -> session.lock).
       */
      os_typed_pi_lock_acquire_force(&priv->mdio_lock);
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (eth_is_live_locked(port, priv) && !port->ifup &&
          port->hw != NULL && port->hw->ops != NULL &&
          port->hw->ops->ifdown != NULL)
        {
          hw = port->hw;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (hw != NULL)
        {
          hw->ops->ifdown(hw);
        }
      os_typed_pi_lock_release(&priv->mdio_lock);
      eth_release_op(port);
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  can_tx = eth_is_live_locked(port, priv) && port->ifup && port->link_up;
  max_frame = (uint32_t)port->config.mtu + OS_ETH_MAX_VLAN_OVERHEAD;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!can_tx)
    {
      return eth_res(OS_BUSY);
    }

  if (frame_len < OS_ETH_MIN_FRAME_LEN || frame_len > max_frame)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      port->tx_errors++;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK)
    {
      port->tx_frames++;
      port->tx_bytes += frame_len;
    }
  else
    {
      port->tx_errors++;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  active = eth_is_live_locked(port, priv) && port->ifup;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  active = eth_is_live_locked(port, priv) && port->ifup;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!active || port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->rx_peek == NULL)
    {
      return false;
    }

  got = port->hw->ops->rx_peek(port->hw, out_frame, out_len, out_token);
  if (got)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      port->rx_pending_valid = true;
      port->rx_pending_len = *out_len;
      port->rx_pending_token = *out_token;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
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

  flags = spin_lock_irqsave(&priv->sync.session.lock);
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
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

#ifdef CONFIG_NET_MCASTGROUP
static os_result eth_bridge_mcast(os_netdev_bridge *bridge,
                                  const uint8_t mac[6],
                                  bool is_add)
{
  os_eth_dev *port = OS_CONTAINER_OF(bridge, os_eth_dev, bridge);
  eth_sync_priv *priv = eth_priv(port);
  os_result (*fn)(os_eth_backend *, const uint8_t[6]);
  bool active;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  active = eth_is_live_locked(port, priv);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!active)
    {
      return eth_res(OS_UNAVAILABLE);
    }

  if (port->hw == NULL || port->hw->ops == NULL)
    {
      return eth_res(OS_UNSUPPORTED);
    }

  fn = is_add ? port->hw->ops->addmac : port->hw->ops->rmmac;
  if (fn == NULL)
    {
      return eth_res(OS_UNSUPPORTED);
    }

  return eth_norm_res(fn(port->hw, mac));
}

static os_result eth_bridge_addmac(os_netdev_bridge *bridge,
                                   const uint8_t mac[6])
{
  return eth_bridge_mcast(bridge, mac, true);
}

static os_result eth_bridge_rmmac(os_netdev_bridge *bridge,
                                  const uint8_t mac[6])
{
  return eth_bridge_mcast(bridge, mac, false);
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
 * =========================================================================
 */

os_eth_dev *os_eth_backend_register(const os_device_desc *dev,
                                    os_eth_backend *hw)
{
  const os_eth_family_config_t *cfg;
  const char *prefix;
  os_eth_dev *port;
  eth_sync_priv *priv;
  uint8_t mac[6];
  os_result res;
  irqstate_t rflags;
  irqstate_t sflags;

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
  if (!os_netdev_bridge_is_valid_prefix(prefix) ||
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

  if (cfg->has_mac &&
      (cfg->mac.data == NULL || cfg->mac.len != 6u ||
       !is_valid_unicast_mac(cfg->mac.data)))
    {
      return NULL;
    }

  memset(mac, 0, sizeof(mac));
  res = hw->ops->get_mac(hw, mac);
  if (res.code != OS_OK || !is_valid_unicast_mac(mac))
    {
      return NULL;
    }

  port = (os_eth_dev *)(uintptr_t)dev->runtime;
  priv = eth_priv(port);

  rflags = spin_lock_irqsave(&g_eth_reg.lock);
  if (g_eth_reg.resetting || eth_is_initialized_acq(port))
    {
      spin_unlock_irqrestore(&g_eth_reg.lock, rflags);
      return NULL;
    }

  if (priv->lock_ready)
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_eth_reg.lock, rflags);
          return NULL;
        }
      memset(port, 0, offsetof(os_eth_dev, initialized));
      priv->sync.reg_node.next = NULL;
      priv->sync.reg_node.slot = 0u;
      os_typed_session_reinit_locked(&priv->sync.session, 0u);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }
  else
    {
      memset(port, 0, offsetof(os_eth_dev, initialized));
      priv->sync.reg_node.next = NULL;
      priv->sync.reg_node.slot = 0u;
      (void)os_typed_session_init(&priv->sync.session, 0u);
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      priv->lock_ready = true;
    }

  eth_set_initialized_rel(port, true);
  spin_unlock_irqrestore(&g_eth_reg.lock, rflags);

#ifdef __NuttX__
  memset(&priv->link_work, 0, sizeof(priv->link_work));
#endif
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      goto fail_unclaim;
    }
  if (os_typed_pi_lock_init(&priv->mdio_lock).code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }

  port->hw = hw;
  port->config = *cfg;
  port->config.netif_prefix = prefix;
  if (port->config.mtu == 0u)
    {
      port->config.mtu = OS_ETH_DEFAULT_MTU;
    }
  memcpy(port->mac, mac, 6u);

  if (os_typed_reg_publish(&g_eth_reg, &priv->sync,
                           NULL, OS_DOMAIN_NET).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->mdio_lock);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }

  /* Stage 30: Do NOT register netdev or start link_work yet; wait for Stage 40
   * PHY driver to complete hardware reset + PHYID check and call
   * os_eth_attach_phy().
   */
  return port;

fail_unclaim:
  memset(port, 0, offsetof(os_eth_dev, initialized));
  os_typed_session_destroy(&priv->sync.session);
  rflags = spin_lock_irqsave(&g_eth_reg.lock);
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  eth_set_initialized_rel(port, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_eth_reg.lock, rflags);
  return NULL;
}

os_eth_dev *os_eth_find_by_device(const os_device_desc *dev)
{
  os_eth_dev *port;
  eth_sync_priv *priv;
  irqstate_t flags;
  bool live;

  if (dev == NULL || dev->family != OS_FAMILY_ETH || dev->runtime == NULL)
    {
      return NULL;
    }

  port = (os_eth_dev *)(uintptr_t)dev->runtime;
  if (!eth_is_initialized_acq(port))
    {
      return NULL;
    }

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  live = eth_is_live_locked(port, priv);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return live ? port : NULL;
}

static os_result eth_mdio_xfer(os_eth_dev *eth_dev,
                               uint8_t phy_addr,
                               uint8_t reg,
                               bool is_write,
                               uint16_t write_val,
                               uint16_t *out_val)
{
  eth_sync_priv *priv;
  os_eth_backend *hw = NULL;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (eth_dev == NULL || (!is_write && out_val == NULL) ||
      phy_addr > OS_ETH_MDIO_MAX_ADDR || reg > OS_ETH_MDIO_MAX_REG)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  res = eth_pin_dev_op(eth_dev);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = eth_priv(eth_dev);
  res = os_typed_pi_lock_acquire(&priv->mdio_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_NET);
  if (res.code != OS_OK)
    {
      eth_release_op(eth_dev);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(eth_dev, priv) && eth_dev->hw != NULL &&
      eth_dev->hw->ops != NULL)
    {
      hw = eth_dev->hw;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (hw == NULL ||
      (is_write ? hw->ops->mdio_write == NULL : hw->ops->mdio_read == NULL))
    {
      res = eth_res(OS_UNAVAILABLE);
    }
  else if (is_write)
    {
      res = eth_norm_res(hw->ops->mdio_write(hw, phy_addr, reg, write_val));
    }
  else
    {
      res = eth_norm_res(hw->ops->mdio_read(hw, phy_addr, reg, out_val));
    }

  os_typed_pi_lock_release(&priv->mdio_lock);
  eth_release_op(eth_dev);
  return res;
}

os_result os_eth_mdio_read(os_eth_dev *eth_dev,
                           uint8_t phy_addr,
                           uint8_t reg,
                           uint16_t *out_val)
{
  return eth_mdio_xfer(eth_dev, phy_addr, reg, false, 0u, out_val);
}

os_result os_eth_mdio_write(os_eth_dev *eth_dev,
                            uint8_t phy_addr,
                            uint8_t reg,
                            uint16_t val)
{
  return eth_mdio_xfer(eth_dev, phy_addr, reg, true, val, NULL);
}

os_result os_eth_attach_phy(os_eth_dev *eth_dev,
                            os_phy_backend *phy,
                            const os_phy_info *info)
{
  eth_sync_priv *priv;
  os_netdev_bridge_config bcfg;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (eth_dev == NULL || phy == NULL || phy->ops == NULL ||
      phy->ops->poll_link == NULL || info == NULL ||
      info->phy_addr > OS_ETH_MDIO_MAX_ADDR)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  if (!eth_is_initialized_acq(eth_dev))
    {
      return eth_res(OS_UNAVAILABLE);
    }

  priv = eth_priv(eth_dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!eth_is_live_locked(eth_dev, priv))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return eth_res(OS_UNAVAILABLE);
    }
  if (eth_dev->phy != NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return eth_res(OS_ALREADY_EXISTS);
    }
  res = eth_pin_dev_op_locked(eth_dev, priv);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return res;
    }
  /* Publish phy pointer to reserve attachment; phy_attached turns true only
   * once os_netdev_bridge_register() succeeds and reset has not fired, so
   * eth_reset_pass2() never races an in-flight bridge registration.
   */
  eth_dev->phy = phy;
  eth_dev->phy_info = *info;
  if (eth_dev->phy_info.poll_interval_ms == 0u)
    {
      eth_dev->phy_info.poll_interval_ms = OS_ETH_DEFAULT_POLL_MS;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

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
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK && eth_is_live_locked(eth_dev, priv))
    {
      eth_dev->phy_attached = true;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      eth_release_op(eth_dev);
      return OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (res.code == OS_OK)
    {
      os_netdev_bridge_unregister(&eth_dev->bridge);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  eth_dev->phy_attached = false;
  eth_dev->phy = NULL;
  memset(&eth_dev->phy_info, 0, sizeof(eth_dev->phy_info));
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  eth_release_op(eth_dev);
  return res.code != OS_OK ? eth_norm_res(res) : eth_res(OS_UNAVAILABLE);
}

static os_typed_waiter *eth_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_eth_dev *port = eth_from_sync(sync);

  port->ifup = false;
  port->link_up = false;
  port->full_duplex = false;
  port->speed_mbps = 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
  port->rx_pending_valid = false;
  return NULL;
}

static void eth_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_eth_dev *port = eth_from_sync(sync);
  eth_sync_priv *priv = eth_priv(port);
  irqstate_t flags;

  if (!eth_is_initialized_acq(port))
    {
      return;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &sync->session.lock,
                                      &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);
}

static void eth_reset_pass2(os_typed_dev_sync *sync)
{
  os_eth_dev *port = eth_from_sync(sync);
  eth_sync_priv *priv = eth_priv(port);
  os_phy_backend *phy;
  os_eth_backend *hw;
  bool unregister_bridge;
  irqstate_t flags;

  if (!eth_is_initialized_acq(port))
    {
      return;
    }

  /* Unregister netdev bridge strictly BEFORE quiesce / mdio_lock / link_work
   * cancel / PHY & MAC shutdown (lock order: net_lock -> mdio_lock ->
   * session.lock; zero AB-BA deadlock). Any racing attach_phy still inside
   * os_netdev_bridge_register() has phy_attached == false and rolls back its
   * own bridge before releasing active_ops.
   */
  flags = spin_lock_irqsave(&sync->session.lock);
  unregister_bridge = port->phy_attached;
  port->phy_attached = false;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (unregister_bridge)
    {
      os_netdev_bridge_unregister(&port->bridge);
    }

  os_typed_session_wait_quiesce_force(&sync->session);

  flags = spin_lock_irqsave(&sync->session.lock);
  phy = port->phy;
  hw = port->hw;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_pi_lock_acquire_force(&priv->mdio_lock);
  os_typed_pi_lock_release(&priv->mdio_lock);

#ifdef __NuttX__
  eth_cancel_link_work_sync(priv);
#endif

  if (phy != NULL && phy->ops != NULL && phy->ops->shutdown != NULL)
    {
      (void)phy->ops->shutdown(phy);
    }

  if (hw != NULL && hw->ops != NULL && hw->ops->shutdown != NULL)
    {
      (void)hw->ops->shutdown(hw);
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &sync->session.lock,
                                                   &flags);
  eth_set_initialized_rel(port, false);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_pi_lock_destroy(&priv->mdio_lock);
  os_typed_listener_slot_destroy(&priv->listener_slot);

  /* Clear device payload strictly before session_destroy(), preserving atomic
   * initialized flag, bridge (already unregistered, lock intact for post-reset
   * queries), and sync_storage (lock intact for late readers).
   */
  memset(port, 0, offsetof(os_eth_dev, initialized));
  os_typed_session_destroy(&sync->session);
}

void os_eth_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_eth_reg,
                              eth_reset_pass1_locked,
                              eth_reset_pass1_drain,
                              eth_reset_pass2);
}

void os_eth_backend_notify_rx(os_eth_dev *dev)
{
  eth_sync_priv *priv;
  irqstate_t flags;

  if (!eth_is_initialized_acq(dev))
    {
      return;
    }

  priv = eth_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(dev, priv) && dev->phy_attached)
    {
      /* Lock order: session.lock -> bridge.lock (bridge never locks session). */
      os_netdev_bridge_rxready(&dev->bridge);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

void os_eth_backend_notify_tx_done(os_eth_dev *dev, uint32_t completed_count)
{
  eth_sync_priv *priv;
  irqstate_t flags;

  if (!eth_is_initialized_acq(dev))
    {
      return;
    }

  priv = eth_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(dev, priv) && dev->phy_attached)
    {
      os_netdev_bridge_txdone_n(&dev->bridge, completed_count);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

void os_eth_backend_record_rx_drop(os_eth_dev *dev)
{
  eth_sync_priv *priv;
  irqstate_t flags;

  if (!eth_is_initialized_acq(dev))
    {
      return;
    }

  priv = eth_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(dev, priv))
    {
      dev->rx_drops = os_typed_sat_add_u32(dev->rx_drops, 1u);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

void os_eth_backend_record_tx_error(os_eth_dev *dev)
{
  eth_sync_priv *priv;
  irqstate_t flags;

  if (!eth_is_initialized_acq(dev))
    {
      return;
    }

  priv = eth_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (eth_is_live_locked(dev, priv))
    {
      dev->tx_errors = os_typed_sat_add_u32(dev->tx_errors, 1u);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

/* =========================================================================
 * Public Typed API (Uniform open_device & close(eth, deadline), Zero void*)
 * =========================================================================
 */

os_result os_eth_open_device(const struct os_device_desc *dev, os_eth *out)
{
  os_eth_dev *port;
  eth_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  os_result res;

  if (out != NULL)
    {
      *out = OS_ETH_INVALID;
    }

  if (os_typed_in_bad_thread_context())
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

  port = (os_eth_dev *)(uintptr_t)dev->runtime;
  if (!eth_is_initialized_acq(port))
    {
      return eth_res(OS_UNAVAILABLE);
    }

  priv = eth_priv(port);
  res = os_typed_reg_open_immediate(&g_eth_reg, &priv->sync,
                                    OS_DOMAIN_NET, &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? eth_res(OS_UNAVAILABLE) : res;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_eth_open(const os_eth_alias *alias, os_eth *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_ETH_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_ETH, OS_DOMAIN_NET, &dev));
  return os_eth_open_device(dev, out);
}

os_result os_eth_open_path(const char *path, os_eth *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_ETH_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_ETH, OS_DOMAIN_NET,
                                       &dev));
  return os_eth_open_device(dev, out);
}

os_result os_eth_close(os_eth eth, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_eth_dev *port;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_eth_reg, eth.v, OS_DOMAIN_NET,
                                  NULL, &sync));

  /* Drain active ops (including bounded MDIO diagnostics) and in-flight
   * listener callbacks up to deadline; on OS_TIMEOUT, listener stays intact.
   */
  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_NET));

  port = eth_from_sync(sync);
  flags = spin_lock_irqsave(&sync->session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_session_finish_close(&sync->session);

  /* Closing the observational/control handle keeps netdev online */
  return OS_RESULT_OK;
}

os_result os_eth_get_info(os_eth eth, os_eth_info *out)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(eth_acquire_op(eth, true, false, &port));

  priv = eth_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->phy_attached)
    {
      memcpy(out->ifname, port->bridge.ifname, sizeof(out->ifname));
      out->ifname[sizeof(out->ifname) - 1u] = '\0';
    }
  memcpy(out->mac, port->mac, 6u);
  out->phy_addr = port->phy_info.phy_addr;
  out->rmii = port->config.rmii;
  out->phy_id = port->phy_info.phy_id;
  out->mtu = port->config.mtu;
  out->tx_desc_count = port->config.tx_desc_count;
  out->rx_desc_count = port->config.rx_desc_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  eth_release_op(port);
  return OS_RESULT_OK;
}

os_result os_eth_get_state(os_eth eth, os_eth_state *out)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(eth_acquire_op(eth, true, false, &port));

  priv = eth_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->sync.session.lock);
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
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  eth_release_op(port);
  return OS_RESULT_OK;
}

os_result os_eth_set_listener(os_eth eth,
                              os_eth_listener *listener,
                              uint32_t event_mask)
{
  bool detach_only = (listener == NULL || (event_mask & OS_ETH_EV_ALL) == 0u);
  eth_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_eth_reg, eth.v, detach_only,
                                   OS_DOMAIN_NET, &g_eth_listener_ops,
                                   &ctx.base);
}

static os_result eth_phy_xfer(os_eth eth,
                              uint8_t reg,
                              bool is_write,
                              uint16_t write_val,
                              uint16_t *out_val)
{
  os_eth_dev *port = NULL;
  eth_sync_priv *priv;
  bool attached;
  uint8_t phy_addr;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return eth_res(OS_INVALID_CONTEXT);
    }

  if ((!is_write && out_val == NULL) || reg > OS_ETH_MDIO_MAX_REG)
    {
      return eth_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(eth_acquire_op(eth, false, false, &port));

  priv = eth_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  attached = port->phy_attached;
  phy_addr = port->phy_info.phy_addr;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = attached
          ? eth_mdio_xfer(port, phy_addr, reg, is_write, write_val, out_val)
          : eth_res(OS_UNAVAILABLE);
  eth_release_op(port);
  return res;
}

os_result os_eth_phy_read(os_eth eth, uint8_t reg, uint16_t *out_val)
{
  return eth_phy_xfer(eth, reg, false, 0u, out_val);
}

os_result os_eth_phy_write(os_eth eth, uint8_t reg, uint16_t val)
{
  return eth_phy_xfer(eth, reg, true, val, NULL);
}
