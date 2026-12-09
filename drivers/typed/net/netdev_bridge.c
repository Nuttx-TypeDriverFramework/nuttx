#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define NETDEV_BRIDGE_FREE_BATCH 8u

static inline uint8_t bridge_err_domain(const os_netdev_bridge_config *cfg)
{
  return (cfg != NULL && cfg->err_domain != 0u)
           ? cfg->err_domain
           : OS_DOMAIN_NET;
}

static inline void bridge_set_registered_rel(os_netdev_bridge *bridge,
                                             bool reg)
{
  __atomic_store_n(&bridge->registered, reg, __ATOMIC_RELEASE);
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
  __atomic_store_n(&bridge->registered, false, __ATOMIC_RELAXED);
  memset(bridge->priv_storage, 0, sizeof(bridge->priv_storage));
}

static bool is_valid_bridge_args(const os_netdev_bridge *bridge,
                                 const os_netdev_bridge_ops *ops,
                                 const os_netdev_bridge_config *cfg)
{
  if (bridge == NULL || ops == NULL || cfg == NULL ||
      !os_netdev_bridge_is_valid_prefix(cfg->ifname_prefix) ||
      cfg->tx_quota == 0u || cfg->tx_quota > OS_NETDEV_BRIDGE_MAX_TX_SLOTS ||
      cfg->rx_quota == 0u || cfg->rx_quota > OS_NETDEV_BRIDGE_MAX_TX_SLOTS ||
      cfg->work_queue > 1u)
    {
      return false;
    }

  return ops->tx_begin != NULL && ops->tx_commit != NULL &&
         ops->rx_peek != NULL && ops->rx_consume != NULL;
}

#if defined(__NuttX__) && defined(CONFIG_NET) && \
    defined(CONFIG_NET_ETHERNET) && defined(CONFIG_MM_IOB)

#include <net/if.h>
#include <nuttx/net/netdev_lowerhalf.h>
#include <nuttx/wqueue.h>

typedef struct netdev_bridge_priv
{
  struct netdev_lowerhalf_s  lower;
  struct work_s              carrier_work;
  os_netdev_bridge          *bridge;
  FAR netpkt_t              *tx_ring[OS_NETDEV_BRIDGE_MAX_TX_SLOTS];
  uint8_t                    tx_head;
  uint8_t                    tx_tail;
  uint8_t                    tx_count;
  uint8_t                    tx_done_ready;
  uint8_t                    tx_quota;
  bool                       desired_carrier;
  bool                       applied_carrier;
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

static inline bool bridge_is_reg_locked(const netdev_bridge_priv *b)
{
  return b->bridge != NULL &&
         __atomic_load_n(&b->bridge->registered, __ATOMIC_RELAXED);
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
  for (;;)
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

/* Note: Upstream NuttX netdev_upper_can_tx() invokes lower->ops->reclaim()
 * lazily only when quota[NETPKT_TX] <= 0. With multi-slot TX (tx_quota > 1),
 * up to (tx_quota - 1) completed netpkt_t buffers may stay parked in tx_ring
 * during idle periods until the next bridge_lower_transmit(), ifdown(), or
 * unregister(), keeping the upper-half seam unmodified.
 */
static void bridge_lower_reclaim(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b;
  uint32_t polled = 0u;

  if (dev == NULL)
    {
      return;
    }

  b = bridge_from_lower(dev);
  if (b->bridge != NULL && b->bridge->ops != NULL &&
      b->bridge->ops->tx_reclaim_poll != NULL)
    {
      polled = b->bridge->ops->tx_reclaim_poll(b->bridge);
    }

  bridge_free_tx_loop(b, false, polled);
}

static int bridge_lower_ifup(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = bridge_from_lower(dev);
  os_result res;
  bool reg;
  irqstate_t flags;

  flags = spin_lock_irqsave(&b->lock);
  reg = bridge_is_reg_locked(b);
  spin_unlock_irqrestore(&b->lock, flags);
  if (!reg)
    {
      return -ENODEV;
    }

  if (b->bridge == NULL || b->bridge->ops == NULL)
    {
      return -EINVAL;
    }

  if (b->bridge->ops->ifup == NULL)
    {
      return OK;
    }

  res = b->bridge->ops->ifup(b->bridge);
  if (res.code == OS_OK)
    {
      return OK;
    }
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

static int bridge_lower_ifdown(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = bridge_from_lower(dev);

  if (b->bridge != NULL && b->bridge->ops != NULL &&
      b->bridge->ops->ifdown != NULL)
    {
      b->bridge->ops->ifdown(b->bridge);
    }

  bridge_free_tx_loop(b, true, 0u);
  return OK;
}

static int bridge_lower_transmit(FAR struct netdev_lowerhalf_s *dev,
                                 FAR netpkt_t *pkt)
{
  netdev_bridge_priv *b;
  const os_netdev_bridge_ops *ops;
  unsigned int frame_len;
  uint8_t *dst = NULL;
  uint32_t token = 0u;
  os_result res;
  irqstate_t flags;
  bool ring_full;
  int ret;

  if (dev == NULL || pkt == NULL)
    {
      return -EINVAL;
    }

  b = bridge_from_lower(dev);
  if (b->bridge == NULL || b->bridge->ops == NULL)
    {
      return -EINVAL;
    }
  ops = b->bridge->ops;

  bridge_lower_reclaim(dev);

  flags = spin_lock_irqsave(&b->lock);
  ring_full = (!bridge_is_reg_locked(b) || b->tx_count >= b->tx_quota);
  spin_unlock_irqrestore(&b->lock, flags);
  if (ring_full)
    {
      /* MUST return -EBUSY without freeing pkt so upper half retries later */
      return -EBUSY;
    }

  frame_len = netpkt_getdatalen(dev, pkt);
  res = ops->tx_begin(b->bridge, (uint32_t)frame_len, &dst, &token);
  if (res.code == OS_BUSY)
    {
      return -EBUSY;
    }
  if (res.code != OS_OK)
    {
      return -EMSGSIZE;
    }
  if (dst == NULL)
    {
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(b->bridge, token);
        }
      return -EINVAL;
    }

  ret = netpkt_copyout(dev, dst, pkt, frame_len, 0);
  if (ret < 0)
    {
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(b->bridge, token);
        }
      return ret;
    }

  flags = spin_lock_irqsave(&b->lock);
  if (!bridge_is_reg_locked(b) || b->tx_count >= b->tx_quota)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(b->bridge, token);
        }
      return -EBUSY;
    }
  b->tx_ring[b->tx_tail] = pkt;
  b->tx_tail = (uint8_t)((b->tx_tail + 1u) % OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
  b->tx_count++;
  spin_unlock_irqrestore(&b->lock, flags);

  res = ops->tx_commit(b->bridge, (uint32_t)frame_len, token);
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
      /* Upper half retains pkt ownership on non-OK return */
      return -EBUSY;
    }

  return OK;
}

static FAR netpkt_t *bridge_lower_receive(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b;
  const os_netdev_bridge_ops *ops;

  if (dev == NULL)
    {
      return NULL;
    }

  b = bridge_from_lower(dev);
  if (b->bridge == NULL || b->bridge->ops == NULL)
    {
      return NULL;
    }
  ops = b->bridge->ops;

  for (;;)
    {
      const uint8_t *frame = NULL;
      uint16_t len = 0u;
      uint32_t token = 0u;
      FAR netpkt_t *pkt;
      int ret;

      if (!ops->rx_peek(b->bridge, &frame, &len, &token))
        {
          return NULL;
        }

      if (frame == NULL || len == 0u)
        {
          ops->rx_consume(b->bridge, token, false);
          continue;
        }

      pkt = netpkt_alloc(dev, NETPKT_RX);
      if (pkt == NULL)
        {
          ops->rx_consume(b->bridge, token, false);
          continue;
        }

      ret = netpkt_copyin(dev, pkt, frame, (unsigned int)len, 0);
      if (ret < 0)
        {
          netpkt_free(dev, pkt, NETPKT_RX);
          ops->rx_consume(b->bridge, token, false);
          continue;
        }

      ops->rx_consume(b->bridge, token, true);
      return pkt;
    }
}

#ifdef CONFIG_NET_MCASTGROUP
static int bridge_lower_mcast(FAR struct netdev_lowerhalf_s *dev,
                              FAR const uint8_t *mac,
                              bool is_add)
{
  netdev_bridge_priv *b = bridge_from_lower(dev);
  os_result (*fn)(os_netdev_bridge *, const uint8_t[6]);
  os_result res;

  if (b->bridge == NULL || b->bridge->ops == NULL || mac == NULL)
    {
      return -EINVAL;
    }

  fn = is_add ? b->bridge->ops->addmac : b->bridge->ops->rmmac;
  if (fn == NULL)
    {
      return -ENOSYS;
    }

  res = fn(b->bridge, mac);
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

  for (;;)
    {
      bool registered;
      bool desired;
      bool applied;
      irqstate_t flags;

      flags = spin_lock_irqsave(&b->lock);
      registered = bridge_is_reg_locked(b);
      desired = b->desired_carrier;
      applied = b->applied_carrier;
      if (!registered || desired == applied)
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
  irqstate_t flags;
  int ret;

  if (!is_valid_bridge_args(bridge, ops, cfg))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  if (!bridge_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE))
    {
      return os_typed_res(OS_BUSY, dom, 0u, 0u);
    }

  bridge_zero_payload(bridge);
  bridge->ops = ops;

  b = bridge_priv(bridge);
  spin_lock_init(&b->lock);
  b->bridge = bridge;
  b->tx_quota = cfg->tx_quota;

  snprintf(b->lower.netdev.d_ifname, IFNAMSIZ, "%s%%d", cfg->ifname_prefix);
  b->lower.ops = &g_netdev_bridge_lower_ops;
  atomic_set(&b->lower.quota[NETPKT_TX], (int)cfg->tx_quota);
  atomic_set(&b->lower.quota[NETPKT_RX], (int)cfg->rx_quota);
  b->lower.rxtype = NETDEV_RX_WORK;
  b->lower.priority = (cfg->work_queue == 0u) ? HPWORK : LPWORK;
  memcpy(b->lower.netdev.d_mac.ether.ether_addr_octet, cfg->mac, 6u);

  ret = netdev_lower_register(&b->lower, NET_LL_ETHERNET);
  if (ret < 0)
    {
      bridge->ops = NULL;
      bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE);
      return os_typed_res(OS_IO_ERROR, dom, 0u, (uint32_t)(-ret));
    }

  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s",
           b->lower.netdev.d_ifname);

  flags = spin_lock_irqsave(&b->lock);
  b->desired_carrier = false;
  b->applied_carrier = false;
  bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED);
  bridge_set_registered_rel(bridge, true);
  spin_unlock_irqrestore(&b->lock, flags);

  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL ||
      !bridge_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED))
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  bridge_set_registered_rel(bridge, false);
  spin_unlock_irqrestore(&b->lock, flags);

  /* Single work_cancel_sync is exact: work_queue() in set_carrier() runs only
   * under b->lock while bridge->registered is true, and bridge_carrier_worker
   * loops internally without ever re-queuing itself.
   */
  (void)work_cancel_sync(LPWORK, &b->carrier_work);

  netdev_lower_carrier_off(&b->lower);
  (void)netdev_ifdown(&b->lower.netdev);
  (void)netdev_lower_unregister(&b->lower);

  bridge_free_tx_loop(b, true, 0u);
  bridge->ifname[0] = '\0';
  bridge->ops = NULL;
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
  b->desired_carrier = up;
  if (bridge_is_reg_locked(b))
    {
      (void)work_queue(LPWORK, &b->carrier_work, bridge_carrier_worker, b, 0);
    }
  spin_unlock_irqrestore(&b->lock, flags);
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
  if (bridge_is_reg_locked(b))
    {
      netdev_lower_rxready(&b->lower);
    }
  spin_unlock_irqrestore(&b->lock, flags);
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
  bridge_advance_tx_done_locked(b, count);
  if (bridge_is_reg_locked(b))
    {
      netdev_lower_txdone(&b->lower);
    }
  spin_unlock_irqrestore(&b->lock, flags);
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

  if (!is_valid_bridge_args(bridge, ops, cfg))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  if (!bridge_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE))
    {
      return os_typed_res(OS_BUSY, dom, 0u, 0u);
    }

  bridge_zero_payload(bridge);
  bridge->ops = ops;
  bridge_set_registered_rel(bridge, false);
  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s0", cfg->ifname_prefix);
  bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED);
  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  if (bridge == NULL ||
      !bridge_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED))
    {
      return;
    }

  bridge_set_registered_rel(bridge, false);
  bridge->ifname[0] = '\0';
  bridge->ops = NULL;
  bridge_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE);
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
