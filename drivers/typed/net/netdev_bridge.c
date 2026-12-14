#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define NETDEV_BRIDGE_FREE_BATCH  8u
#define NETDEV_BRIDGE_DEFAULT_MTU 1500u
#define NETDEV_BRIDGE_MIN_MTU     68u
#define NETDEV_BRIDGE_MAX_MTU     1500u

static inline uint8_t bridge_err_domain(const os_netdev_bridge_config *cfg)
{
  return (cfg != NULL && cfg->err_domain != 0u)
           ? cfg->err_domain
           : OS_DOMAIN_NET;
}

static inline bool bridge_is_valid_args(const os_netdev_bridge *bridge,
                                        const os_netdev_bridge_ops *ops,
                                        const os_netdev_bridge_config *cfg)
{
  uint16_t eff_mtu;

  if (bridge == NULL || ops == NULL || cfg == NULL ||
      !os_netdev_bridge_is_valid_prefix(cfg->ifname_prefix) ||
      cfg->tx_quota == 0u || cfg->tx_quota > OS_NETDEV_BRIDGE_MAX_TX_SLOTS ||
      cfg->rx_quota == 0u || cfg->rx_quota > OS_NETDEV_BRIDGE_MAX_RX_QUOTA ||
      (cfg->work_queue != OS_NETDEV_BRIDGE_WQ_HPWORK &&
       cfg->work_queue != OS_NETDEV_BRIDGE_WQ_LPWORK))
    {
      return false;
    }

  eff_mtu = (cfg->mtu == 0u) ? NETDEV_BRIDGE_DEFAULT_MTU : cfg->mtu;
  if (eff_mtu < NETDEV_BRIDGE_MIN_MTU || eff_mtu > NETDEV_BRIDGE_MAX_MTU)
    {
      return false;
    }

  return ops->tx_begin != NULL && ops->tx_commit != NULL &&
         ops->rx_peek != NULL && ops->rx_consume != NULL;
}

#if defined(CONFIG_NET) && defined(CONFIG_NET_ETHERNET) && \
    defined(CONFIG_MM_IOB)

#ifdef CONFIG_NET_VLAN
#  error "os_netdev_bridge does not support CONFIG_NET_VLAN"
#endif

#include <net/if.h>
#include <nuttx/net/netdev_lowerhalf.h>
#include <nuttx/wqueue.h>

typedef struct netdev_bridge_priv
{
  struct netdev_lowerhalf_s  lower;
  struct work_s              carrier_work;
  os_netdev_bridge          *bridge;
  FAR netpkt_t              *tx_ring[OS_NETDEV_BRIDGE_MAX_TX_SLOTS];
  os_typed_drain_ref         notify_ref;
  os_typed_drain_ref         cb_ref;
  os_typed_drain_ref         tx_active;
  uint8_t                    tx_head;
  uint8_t                    tx_tail;
  uint8_t                    tx_count;
  uint8_t                    tx_done_ready;
  uint8_t                    tx_quota;
  bool                       desired_carrier;
  bool                       applied_carrier;
  bool                       ifup;
  bool                       unregistered;
  bool                       lock_ready;
  spinlock_t                 lock;
} netdev_bridge_priv;

_Static_assert(sizeof(netdev_bridge_priv) <=
                 sizeof(((os_netdev_bridge *)0)->priv_storage),
               "os_netdev_bridge.priv_storage too small for netdev_bridge_priv");
_Static_assert(_Alignof(netdev_bridge_priv) <= _Alignof(uint64_t),
               "os_netdev_bridge.priv_storage alignment mismatch");

static inline netdev_bridge_priv *bridge_priv(os_netdev_bridge *bridge)
{
  return (netdev_bridge_priv *)(uintptr_t)bridge->priv_storage;
}

static inline netdev_bridge_priv *bridge_from_lower(
  FAR struct netdev_lowerhalf_s *dev)
{
  return OS_CONTAINER_OF(dev, netdev_bridge_priv, lower);
}

static inline bool bridge_try_claim_state(os_netdev_bridge *bridge,
                                          uint8_t expected)
{
  return __atomic_compare_exchange_n(&bridge->reg_state, &expected,
                                     (uint8_t)OS_NETDEV_BRIDGE_BUSY, false,
                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

static inline void bridge_store_state_rel(os_netdev_bridge *bridge,
                                          uint8_t state)
{
  __atomic_store_n(&bridge->reg_state, state, __ATOMIC_RELEASE);
}

static inline void bridge_zero_payload(os_netdev_bridge *bridge)
{
  bridge->ops = NULL;
  memset(bridge->ifname, 0, sizeof(bridge->ifname));
  memset(bridge_priv(bridge), 0, offsetof(netdev_bridge_priv, lock_ready));
}

static inline bool bridge_is_reg_locked(const os_netdev_bridge *bridge,
                                        const netdev_bridge_priv *b)
{
  return bridge != NULL && b->bridge == bridge &&
         __atomic_load_n(&bridge->reg_state, __ATOMIC_ACQUIRE) ==
           (uint8_t)OS_NETDEV_BRIDGE_REGISTERED &&
         !b->unregistered;
}

static int bridge_enter_cb(FAR struct netdev_lowerhalf_s *dev,
                           netdev_bridge_priv **out_b,
                           os_netdev_bridge **out_bridge,
                           const os_netdev_bridge_ops **out_ops)
{
  netdev_bridge_priv *b;
  os_netdev_bridge *br;
  irqstate_t flags;

  if (dev == NULL)
    {
      return -EINVAL;
    }

  b = bridge_from_lower(dev);
  flags = spin_lock_irqsave(&b->lock);
  br = b->bridge;
  if (!bridge_is_reg_locked(br, b) || br->ops == NULL)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      return -ENODEV;
    }
  if (!os_typed_drain_try_enter_locked(&b->cb_ref))
    {
      spin_unlock_irqrestore(&b->lock, flags);
      return -EBUSY;
    }
  *out_b = b;
  *out_bridge = br;
  *out_ops = br->ops;
  spin_unlock_irqrestore(&b->lock, flags);
  return OK;
}

static void bridge_carrier_worker(FAR void *arg);

static void bridge_queue_carrier_work(netdev_bridge_priv *b)
{
#ifdef CONFIG_SCHED_HPWORK
  if (b->lower.priority == HPWORK)
    {
      (void)work_queue(HPWORK, &b->carrier_work, bridge_carrier_worker, b, 0);
    }
#  ifdef CONFIG_SCHED_LPWORK
  else
#  endif
#endif
#ifdef CONFIG_SCHED_LPWORK
  if (b->lower.priority == LPWORK)
    {
      (void)work_queue(LPWORK, &b->carrier_work, bridge_carrier_worker, b, 0);
    }
#endif
#if !defined(CONFIG_SCHED_HPWORK) && !defined(CONFIG_SCHED_LPWORK)
  (void)b;
#endif
}

static void bridge_cancel_carrier_work_sync(netdev_bridge_priv *b)
{
#ifdef CONFIG_SCHED_HPWORK
  if (b->lower.priority == HPWORK)
    {
      (void)work_cancel_sync(HPWORK, &b->carrier_work);
    }
#  ifdef CONFIG_SCHED_LPWORK
  else
#  endif
#endif
#ifdef CONFIG_SCHED_LPWORK
  if (b->lower.priority == LPWORK)
    {
      (void)work_cancel_sync(LPWORK, &b->carrier_work);
    }
#endif
#if !defined(CONFIG_SCHED_HPWORK) && !defined(CONFIG_SCHED_LPWORK)
  (void)b;
#endif
}

static inline void bridge_advance_tx_done_locked(netdev_bridge_priv *b,
                                                 uint32_t count)
{
  if (count > 0u && b->tx_count > b->tx_done_ready)
    {
      uint32_t avail = (uint32_t)(b->tx_count - b->tx_done_ready);
      uint32_t add = count < avail ? count : avail;
      b->tx_done_ready = (uint8_t)(b->tx_done_ready + add);
    }
}

static void bridge_free_tx_loop(netdev_bridge_priv *b,
                                bool drain_all,
                                uint32_t polled)
{
  for (; ; )
    {
      FAR netpkt_t *batch[NETDEV_BRIDGE_FREE_BATCH];
      uint32_t free_count = 0u;
      bool more;
      irqstate_t flags;
      uint32_t i;

      flags = spin_lock_irqsave(&b->lock);
      if (!drain_all)
        {
          bridge_advance_tx_done_locked(b, polled);
          polled = 0u;
        }

      while (b->tx_count > 0u &&
             (drain_all || b->tx_done_ready > 0u) &&
             free_count < NETDEV_BRIDGE_FREE_BATCH)
        {
          FAR netpkt_t *pkt = b->tx_ring[b->tx_head];
          b->tx_ring[b->tx_head] = NULL;
          b->tx_head = (uint8_t)((b->tx_head + 1u) %
                                 OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
          b->tx_count--;
          if (!drain_all)
            {
              b->tx_done_ready--;
            }
          if (pkt != NULL)
            {
              batch[free_count++] = pkt;
            }
        }

      more = drain_all ? (b->tx_count > 0u)
                       : (b->tx_done_ready > 0u && b->tx_count > 0u);
      if (drain_all && !more)
        {
          b->tx_head = 0u;
          b->tx_tail = 0u;
          b->tx_done_ready = 0u;
        }
      spin_unlock_irqrestore(&b->lock, flags);

      /* Free netpkt outside spinlock to avoid re-entering IOB allocator */
      for (i = 0u; i < free_count; i++)
        {
          netpkt_free(&b->lower, batch[i], NETPKT_TX);
        }

      if (!more)
        {
          break;
        }
    }
}

static void bridge_reclaim_pinned(netdev_bridge_priv *b,
                                  os_netdev_bridge *br,
                                  const os_netdev_bridge_ops *ops)
{
  uint32_t polled = 0u;

  if (ops->tx_reclaim_poll != NULL)
    {
      polled = ops->tx_reclaim_poll(br);
    }
  bridge_free_tx_loop(b, false, polled);
}

static void bridge_lower_reclaim(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = NULL;
  os_netdev_bridge *br = NULL;
  const os_netdev_bridge_ops *ops = NULL;

  if (bridge_enter_cb(dev, &b, &br, &ops) != OK)
    {
      return;
    }

  bridge_reclaim_pinned(b, br, ops);
  os_typed_drain_leave(&b->cb_ref, &b->lock);
}

static int bridge_lower_ifup(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = NULL;
  os_netdev_bridge *br = NULL;
  const os_netdev_bridge_ops *ops = NULL;
  os_result res;
  bool need_sync;
  irqstate_t flags;
  int ret;

  ret = bridge_enter_cb(dev, &b, &br, &ops);
  if (ret != OK)
    {
      return ret;
    }

  res = (ops->ifup != NULL) ? ops->ifup(br) : OS_RESULT_OK;
  if (res.code != OS_OK)
    {
      os_typed_drain_leave(&b->cb_ref, &b->lock);
      if (res.code == OS_NO_MEMORY)
        {
          return -ENOMEM;
        }
      if (res.code == OS_BUSY)
        {
          return -EBUSY;
        }
      return -EIO;
    }

  flags = spin_lock_irqsave(&b->lock);
  if (b->unregistered)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      if (ops->ifdown != NULL)
        {
          ops->ifdown(br);
        }
      os_typed_drain_leave(&b->cb_ref, &b->lock);
      return -ENODEV;
    }
  b->ifup = true;
  b->applied_carrier = true;
  need_sync = !b->desired_carrier;
  spin_unlock_irqrestore(&b->lock, flags);

  if (need_sync)
    {
      bridge_queue_carrier_work(b);
    }

  netdev_lower_rxready(&b->lower);
  os_typed_drain_leave(&b->cb_ref, &b->lock);
  return OK;
}

static int bridge_lower_ifdown(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = NULL;
  os_netdev_bridge *br = NULL;
  const os_netdev_bridge_ops *ops = NULL;
  bool was_up;
  irqstate_t flags;

  if (bridge_enter_cb(dev, &b, &br, &ops) != OK)
    {
      return OK;
    }

  flags = spin_lock_irqsave(&b->lock);
  was_up = b->ifup;
  b->ifup = false;
  b->applied_carrier = false;
  os_typed_drain_wait_locked(&b->tx_active, &b->lock, &flags);
  spin_unlock_irqrestore(&b->lock, flags);

  if (was_up && ops->ifdown != NULL)
    {
      ops->ifdown(br);
    }

  bridge_free_tx_loop(b, true, 0u);
  os_typed_drain_leave(&b->cb_ref, &b->lock);
  return OK;
}

static int map_tx_begin_error(uint16_t code)
{
  switch (code)
    {
      case OS_BUSY:
        return -EBUSY;
      case OS_INVALID_ARGUMENT:
        return -EMSGSIZE;
      case OS_DISCONNECTED:
      case OS_UNAVAILABLE:
        return -ENETDOWN;
      default:
        return -EIO;
    }
}

static int bridge_lower_transmit(FAR struct netdev_lowerhalf_s *dev,
                                 FAR netpkt_t *pkt)
{
  netdev_bridge_priv *b = NULL;
  os_netdev_bridge *br = NULL;
  const os_netdev_bridge_ops *ops = NULL;
  unsigned int frame_len;
  uint8_t *dst = NULL;
  uint32_t token = 0u;
  os_result res;
  irqstate_t flags;
  bool can_tx;
  int ret;

  if (dev == NULL || pkt == NULL)
    {
      return -EINVAL;
    }

  ret = bridge_enter_cb(dev, &b, &br, &ops);
  if (ret != OK)
    {
      return ret == -EBUSY ? -EBUSY : -ENODEV;
    }

  bridge_reclaim_pinned(b, br, ops);

  flags = spin_lock_irqsave(&b->lock);
  can_tx = bridge_is_reg_locked(br, b) && b->ifup &&
           b->tx_count < b->tx_quota &&
           os_typed_drain_try_enter_locked(&b->tx_active);
  spin_unlock_irqrestore(&b->lock, flags);
  if (!can_tx)
    {
      ret = -EBUSY;
      goto out_cb;
    }

  frame_len = netpkt_getdatalen(dev, pkt);
  res = ops->tx_begin(br, (uint32_t)frame_len, &dst, &token);
  if (res.code != OS_OK)
    {
      ret = map_tx_begin_error(res.code);
      goto out_tx;
    }
  if (dst == NULL)
    {
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(br, token);
        }
      ret = -EINVAL;
      goto out_tx;
    }

  ret = netpkt_copyout(dev, dst, pkt, frame_len, 0);
  if (ret < 0)
    {
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(br, token);
        }
      goto out_tx;
    }

  flags = spin_lock_irqsave(&b->lock);
  if (!bridge_is_reg_locked(br, b) || !b->ifup || b->tx_count >= b->tx_quota)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(br, token);
        }
      ret = -EBUSY;
      goto out_tx;
    }
  b->tx_ring[b->tx_tail] = pkt;
  b->tx_tail = (uint8_t)((b->tx_tail + 1u) % OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
  b->tx_count++;
  spin_unlock_irqrestore(&b->lock, flags);

  /* tx_commit() always consumes token regardless of return status. */
  res = ops->tx_commit(br, (uint32_t)frame_len, token);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&b->lock);
      if (b->tx_count > 0u)
        {
          uint8_t prev_tail = (uint8_t)((b->tx_tail +
                                         OS_NETDEV_BRIDGE_MAX_TX_SLOTS - 1u) %
                                        OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
          if (b->tx_ring[prev_tail] == pkt)
            {
              b->tx_ring[prev_tail] = NULL;
              b->tx_tail = prev_tail;
              b->tx_count--;
              if (b->tx_done_ready > b->tx_count)
                {
                  b->tx_done_ready = b->tx_count;
                }
            }
        }
      spin_unlock_irqrestore(&b->lock, flags);
      ret = -EBUSY;
      goto out_tx;
    }

  ret = OK;

out_tx:
  os_typed_drain_leave(&b->tx_active, &b->lock);
out_cb:
  os_typed_drain_leave(&b->cb_ref, &b->lock);
  return ret;
}

static FAR netpkt_t *bridge_lower_receive(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = NULL;
  os_netdev_bridge *br = NULL;
  const os_netdev_bridge_ops *ops = NULL;
  FAR netpkt_t *out_pkt = NULL;

  if (bridge_enter_cb(dev, &b, &br, &ops) != OK)
    {
      return NULL;
    }

  for (; ; )
    {
      const uint8_t *frame = NULL;
      uint16_t len = 0u;
      uint32_t token = 0u;
      FAR netpkt_t *pkt;
      int ret;

      if (!ops->rx_peek(br, &frame, &len, &token))
        {
          break;
        }

      if (frame == NULL || len == 0u)
        {
          (void)ops->rx_consume(br, token, false);
          continue;
        }

      pkt = netpkt_alloc(dev, NETPKT_RX);
      if (pkt == NULL)
        {
          (void)ops->rx_consume(br, token, false);
          continue;
        }

      ret = netpkt_copyin(dev, pkt, frame, (unsigned int)len, 0);
      if (ret < 0)
        {
          netpkt_free(dev, pkt, NETPKT_RX);
          (void)ops->rx_consume(br, token, false);
          continue;
        }

      if (!ops->rx_consume(br, token, true))
        {
          netpkt_free(dev, pkt, NETPKT_RX);
          continue;
        }

      out_pkt = pkt;
      break;
    }

  os_typed_drain_leave(&b->cb_ref, &b->lock);
  return out_pkt;
}

#ifdef CONFIG_NET_MCASTGROUP
static int bridge_lower_mcast(FAR struct netdev_lowerhalf_s *dev,
                              FAR const uint8_t *mac,
                              bool is_add)
{
  netdev_bridge_priv *b = NULL;
  os_netdev_bridge *br = NULL;
  const os_netdev_bridge_ops *ops = NULL;
  os_result (*fn)(os_netdev_bridge *, const uint8_t[6]);
  os_result res;
  int ret;

  if (mac == NULL)
    {
      return -EINVAL;
    }

  ret = bridge_enter_cb(dev, &b, &br, &ops);
  if (ret != OK)
    {
      return ret;
    }

  fn = is_add ? ops->addmac : ops->rmmac;
  if (fn == NULL)
    {
      os_typed_drain_leave(&b->cb_ref, &b->lock);
      return -ENOSYS;
    }

  res = fn(br, mac);
  os_typed_drain_leave(&b->cb_ref, &b->lock);
  return res.code == OS_OK ? OK : -EIO;
}

static int bridge_lower_addmac(FAR struct netdev_lowerhalf_s *dev,
                               FAR const uint8_t *mac)
{
  return bridge_lower_mcast(dev, mac, true);
}

static int bridge_lower_rmmac(FAR struct netdev_lowerhalf_s *dev,
                              FAR const uint8_t *mac)
{
  return bridge_lower_mcast(dev, mac, false);
}
#endif

static const struct netdev_ops_s g_netdev_bridge_lower_ops =
{
  .ifup     = bridge_lower_ifup,
  .ifdown   = bridge_lower_ifdown,
  .transmit = bridge_lower_transmit,
  .receive  = bridge_lower_receive,
#ifdef CONFIG_NET_MCASTGROUP
  .addmac   = bridge_lower_addmac,
  .rmmac    = bridge_lower_rmmac,
#endif
  .reclaim  = bridge_lower_reclaim,
};

static void bridge_carrier_worker(FAR void *arg)
{
  netdev_bridge_priv *b = (netdev_bridge_priv *)arg;

  for (; ; )
    {
      bool desired;
      bool applied;
      irqstate_t flags;

      flags = spin_lock_irqsave(&b->lock);
      desired = b->desired_carrier;
      applied = b->applied_carrier;
      if (!bridge_is_reg_locked(b->bridge, b) || desired == applied)
        {
          spin_unlock_irqrestore(&b->lock, flags);
          return;
        }
      b->applied_carrier = desired;
      spin_unlock_irqrestore(&b->lock, flags);

      if (desired)
        {
          netdev_lower_carrier_on(&b->lower);
        }
      else
        {
          netdev_lower_carrier_off(&b->lower);
        }
    }
}

os_result os_netdev_bridge_register(os_netdev_bridge *bridge,
                                    const os_netdev_bridge_ops *ops,
                                    const os_netdev_bridge_config *cfg)
{
  netdev_bridge_priv *b;
  uint8_t dom = bridge_err_domain(cfg);
  uint16_t eff_mtu;
  irqstate_t flags;
  int ret;

  if (!bridge_is_valid_args(bridge, ops, cfg))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  eff_mtu = (cfg->mtu == 0u) ? NETDEV_BRIDGE_DEFAULT_MTU : cfg->mtu;
  if ((uint32_t)eff_mtu + (uint32_t)ETH_HDRLEN >
      (uint32_t)CONFIG_NET_ETH_PKTSIZE)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  if (cfg->work_queue == OS_NETDEV_BRIDGE_WQ_HPWORK)
    {
#ifndef CONFIG_SCHED_HPWORK
      return os_typed_res(OS_UNSUPPORTED, dom, 0u, 0u);
#endif
    }
  else
    {
#ifndef CONFIG_SCHED_LPWORK
      return os_typed_res(OS_UNSUPPORTED, dom, 0u, 0u);
#endif
    }

  if (!bridge_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE))
    {
      return os_typed_res(OS_BUSY, dom, 0u, 0u);
    }

  b = bridge_priv(bridge);
  if (!b->lock_ready)
    {
      spin_lock_init(&b->lock);
      b->lock_ready = true;
    }

  flags = spin_lock_irqsave(&b->lock);
  bridge_zero_payload(bridge);
  os_typed_drain_init(&b->notify_ref);
  os_typed_drain_init(&b->cb_ref);
  os_typed_drain_init(&b->tx_active);
  bridge->ops = ops;
  b->bridge = bridge;
  b->tx_quota = cfg->tx_quota;
  b->desired_carrier = false;
  b->applied_carrier = false;
  b->ifup = false;
  b->unregistered = false;
  spin_unlock_irqrestore(&b->lock, flags);

  snprintf(b->lower.netdev.d_ifname, IFNAMSIZ, "%s%%d", cfg->ifname_prefix);
  b->lower.netdev.d_pktsize = (uint16_t)(eff_mtu + (uint16_t)ETH_HDRLEN);
  b->lower.ops = &g_netdev_bridge_lower_ops;
  atomic_set(&b->lower.quota[NETPKT_TX], (int)cfg->tx_quota);
  atomic_set(&b->lower.quota[NETPKT_RX], (int)cfg->rx_quota);
  b->lower.rxtype = NETDEV_RX_WORK;
  if (cfg->work_queue == OS_NETDEV_BRIDGE_WQ_HPWORK)
    {
#ifdef CONFIG_SCHED_HPWORK
      b->lower.priority = HPWORK;
#endif
    }
  else
    {
#ifdef CONFIG_SCHED_LPWORK
      b->lower.priority = LPWORK;
#endif
    }
  memcpy(b->lower.netdev.d_mac.ether.ether_addr_octet, cfg->mac, 6u);

  ret = netdev_lower_register(&b->lower, NET_LL_ETHERNET);
  if (ret < 0)
    {
      flags = spin_lock_irqsave(&b->lock);
      b->unregistered = true;
      bridge->ops = NULL;
      spin_unlock_irqrestore(&b->lock, flags);
      bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE);
      return os_typed_res(OS_IO_ERROR, dom, 0u, (uint32_t)(-ret));
    }

  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s",
           b->lower.netdev.d_ifname);

  flags = spin_lock_irqsave(&b->lock);
  b->desired_carrier = false;
  b->applied_carrier = false;
  b->unregistered = false;
  bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED);
  spin_unlock_irqrestore(&b->lock, flags);

  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  netdev_bridge_priv *b;
  const os_netdev_bridge_ops *ops;
  bool was_up;
  irqstate_t flags;

  if (bridge == NULL ||
      !bridge_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED))
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  b->unregistered = true;
  ops = bridge->ops;
  os_typed_drain_wait_locked(&b->notify_ref, &b->lock, &flags);
  os_typed_drain_wait_locked(&b->cb_ref, &b->lock, &flags);
  was_up = b->ifup;
  b->ifup = false;
  os_typed_drain_wait_locked(&b->tx_active, &b->lock, &flags);
  spin_unlock_irqrestore(&b->lock, flags);

  bridge_cancel_carrier_work_sync(b);
  netdev_lower_carrier_off(&b->lower);

  if (was_up && ops != NULL && ops->ifdown != NULL)
    {
      ops->ifdown(bridge);
    }

  (void)netdev_ifdown(&b->lower.netdev);
  if (b->lower.netdev.d_ifdown != NULL)
    {
      (void)b->lower.netdev.d_ifdown(&b->lower.netdev);
    }

  (void)netdev_lower_unregister(&b->lower);
  bridge_free_tx_loop(b, true, 0u);

  flags = spin_lock_irqsave(&b->lock);
  bridge->ifname[0] = '\0';
  bridge->ops = NULL;
  spin_unlock_irqrestore(&b->lock, flags);
  bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE);
}

void os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (!os_netdev_bridge_is_registered(bridge))
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (!bridge_is_reg_locked(bridge, b) ||
      !os_typed_drain_try_enter_locked(&b->notify_ref))
    {
      spin_unlock_irqrestore(&b->lock, flags);
      return;
    }
  b->desired_carrier = up;
  spin_unlock_irqrestore(&b->lock, flags);

  bridge_queue_carrier_work(b);
  os_typed_drain_leave(&b->notify_ref, &b->lock);
}

void os_netdev_bridge_rxready(os_netdev_bridge *bridge)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (!os_netdev_bridge_is_registered(bridge))
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (!bridge_is_reg_locked(bridge, b) || !b->ifup ||
      !os_typed_drain_try_enter_locked(&b->notify_ref))
    {
      spin_unlock_irqrestore(&b->lock, flags);
      return;
    }
  spin_unlock_irqrestore(&b->lock, flags);

  netdev_lower_rxready(&b->lower);
  os_typed_drain_leave(&b->notify_ref, &b->lock);
}

void os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (!os_netdev_bridge_is_registered(bridge))
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (!bridge_is_reg_locked(bridge, b) || !b->ifup ||
      !os_typed_drain_try_enter_locked(&b->notify_ref))
    {
      spin_unlock_irqrestore(&b->lock, flags);
      return;
    }
  bridge_advance_tx_done_locked(b, count);
  spin_unlock_irqrestore(&b->lock, flags);

  netdev_lower_txdone(&b->lower);
  os_typed_drain_leave(&b->notify_ref, &b->lock);
}

void os_netdev_bridge_txdone(os_netdev_bridge *bridge)
{
  os_netdev_bridge_txdone_n(bridge, 1u);
}

#else

os_result os_netdev_bridge_register(os_netdev_bridge *bridge,
                                    const os_netdev_bridge_ops *ops,
                                    const os_netdev_bridge_config *cfg)
{
  uint8_t dom = bridge_err_domain(cfg);

  if (!bridge_is_valid_args(bridge, ops, cfg))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  bridge->ops = NULL;
  memset(bridge->ifname, 0, sizeof(bridge->ifname));
  memset(bridge->priv_storage, 0, sizeof(bridge->priv_storage));
  __atomic_store_n(&bridge->reg_state, (uint8_t)OS_NETDEV_BRIDGE_IDLE,
                   __ATOMIC_RELEASE);
  return os_typed_res(OS_UNSUPPORTED, dom, 0u, 0u);
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  (void)bridge;
}

void os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up)
{
  (void)bridge;
  (void)up;
}

void os_netdev_bridge_rxready(os_netdev_bridge *bridge)
{
  (void)bridge;
}

void os_netdev_bridge_txdone(os_netdev_bridge *bridge)
{
  (void)bridge;
}

void os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count)
{
  (void)bridge;
  (void)count;
}

#endif
