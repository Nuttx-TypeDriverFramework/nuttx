#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#ifdef OS_NETDEV_BRIDGE_HOST_TEST
#  include <drivers/typed/net/netdev_bridge_test.h>
#endif
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define NETDEV_BRIDGE_FREE_BATCH 8u

static bool is_valid_bridge_args(const os_netdev_bridge *bridge,
                                 const os_netdev_bridge_ops *ops,
                                 const os_netdev_bridge_config *cfg)
{
  if (bridge == NULL || ops == NULL || cfg == NULL ||
      cfg->ifname_prefix == NULL || cfg->ifname_prefix[0] == '\0' ||
      cfg->tx_quota == 0u || cfg->tx_quota > OS_NETDEV_BRIDGE_MAX_TX_SLOTS ||
      cfg->rx_quota == 0u || cfg->rx_quota > OS_NETDEV_BRIDGE_MAX_TX_SLOTS ||
      cfg->work_queue > 1u)
    {
      return false;
    }

  if (ops->tx_begin == NULL || ops->tx_commit == NULL ||
      ops->rx_peek == NULL || ops->rx_consume == NULL)
    {
      return false;
    }

  return true;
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
  uint8_t                    rx_quota;
  uint8_t                    err_domain;
  bool                       registered;
  bool                       desired_carrier;
  bool                       applied_carrier;
  spinlock_t                 lock;
} netdev_bridge_priv;

_Static_assert(sizeof(netdev_bridge_priv) <=
               sizeof(((os_netdev_bridge *)0)->priv_storage),
               "os_netdev_bridge.priv_storage too small for netdev_bridge_priv");
_Static_assert(_Alignof(netdev_bridge_priv) <= 8u,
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

static void bridge_drain_all_tx(netdev_bridge_priv *b)
{
  for (;;)
    {
      FAR netpkt_t *batch[NETDEV_BRIDGE_FREE_BATCH];
      uint32_t free_count = 0u;
      bool more;
      irqstate_t flags;
      uint32_t i;

      flags = spin_lock_irqsave(&b->lock);
      while (b->tx_count > 0u && free_count < NETDEV_BRIDGE_FREE_BATCH)
        {
          FAR netpkt_t *pkt = b->tx_ring[b->tx_head];
          b->tx_ring[b->tx_head] = NULL;
          b->tx_head = (uint8_t)((b->tx_head + 1u) %
                                 OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
          b->tx_count--;
          if (pkt != NULL)
            {
              batch[free_count++] = pkt;
            }
        }
      more = (b->tx_count > 0u);
      if (!more)
        {
          b->tx_head = 0u;
          b->tx_tail = 0u;
          b->tx_done_ready = 0u;
        }
      spin_unlock_irqrestore(&b->lock, flags);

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
 * lazily only when quota[NETPKT_TX] <= 0. Consequently, with multi-slot TX
 * (tx_quota > 1), up to (tx_quota - 1) completed netpkt_t buffers may remain
 * parked in tx_ring during idle periods until reclaimed at the entry of the
 * next bridge_lower_transmit() or drained on ifdown()/unregister(). With
 * CONFIG_IOB_NBUFFERS=96 (vs ETH tx_quota=4), this poses zero IOB starvation
 * risk while keeping the upper-half seam 100% unmodified.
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

  for (;;)
    {
      FAR netpkt_t *batch[NETDEV_BRIDGE_FREE_BATCH];
      uint32_t free_count = 0u;
      bool more;
      irqstate_t flags;
      uint32_t i;

      flags = spin_lock_irqsave(&b->lock);
      if (polled > 0u && b->tx_count > b->tx_done_ready)
        {
          uint32_t avail = (uint32_t)(b->tx_count - b->tx_done_ready);
          uint32_t add = polled < avail ? polled : avail;
          b->tx_done_ready = (uint8_t)(b->tx_done_ready + add);
        }
      polled = 0u;

      while (b->tx_done_ready > 0u && b->tx_count > 0u &&
             free_count < NETDEV_BRIDGE_FREE_BATCH)
        {
          FAR netpkt_t *pkt = b->tx_ring[b->tx_head];
          b->tx_ring[b->tx_head] = NULL;
          b->tx_head = (uint8_t)((b->tx_head + 1u) %
                                 OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
          b->tx_count--;
          b->tx_done_ready--;
          if (pkt != NULL)
            {
              batch[free_count++] = pkt;
            }
        }
      more = (b->tx_done_ready > 0u && b->tx_count > 0u);
      spin_unlock_irqrestore(&b->lock, flags);

      /* Free netpkt outside spinlock to avoid re-entering IOB allocator under lock */
      for (i = 0u; i < free_count; i++)
        {
          netpkt_free(dev, batch[i], NETPKT_TX);
        }

      if (!more)
        {
          break;
        }
    }
}

static int bridge_lower_ifup(FAR struct netdev_lowerhalf_s *dev)
{
  netdev_bridge_priv *b = bridge_from_lower(dev);
  os_result res;
  bool reg;
  irqstate_t flags;

  flags = spin_lock_irqsave(&b->lock);
  reg = b->registered;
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

  bridge_drain_all_tx(b);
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

  /* Reclaim any completed previous TX packets before checking ring capacity */
  bridge_lower_reclaim(dev);

  flags = spin_lock_irqsave(&b->lock);
  ring_full = (!b->registered || b->tx_count >= b->tx_quota);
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
  if (!b->registered || b->tx_count >= b->tx_quota)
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
static int bridge_lower_addmac(FAR struct netdev_lowerhalf_s *dev,
                               FAR const uint8_t *mac)
{
  netdev_bridge_priv *b = bridge_from_lower(dev);
  os_result res;

  if (b->bridge == NULL || b->bridge->ops == NULL || mac == NULL)
    {
      return -EINVAL;
    }

  if (b->bridge->ops->addmac == NULL)
    {
      return -ENOSYS;
    }

  res = b->bridge->ops->addmac(b->bridge, mac);
  return res.code == OS_OK ? OK : -EIO;
}

static int bridge_lower_rmmac(FAR struct netdev_lowerhalf_s *dev,
                              FAR const uint8_t *mac)
{
  netdev_bridge_priv *b = bridge_from_lower(dev);
  os_result res;

  if (b->bridge == NULL || b->bridge->ops == NULL || mac == NULL)
    {
      return -EINVAL;
    }

  if (b->bridge->ops->rmmac == NULL)
    {
      return -ENOSYS;
    }

  res = b->bridge->ops->rmmac(b->bridge, mac);
  return res.code == OS_OK ? OK : -EIO;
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
      registered = b->registered;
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
  int ret;

  if (!is_valid_bridge_args(bridge, ops, cfg))
    {
      uint8_t dom = (cfg != NULL && cfg->err_domain != 0u)
                      ? cfg->err_domain
                      : OS_DOMAIN_NET;
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  memset(bridge, 0, sizeof(*bridge));
  bridge->ops = ops;

  b = bridge_priv(bridge);
  spin_lock_init(&b->lock);
  b->bridge = bridge;
  b->tx_quota = cfg->tx_quota;
  b->rx_quota = cfg->rx_quota;
  b->err_domain = cfg->err_domain != 0u ? cfg->err_domain : OS_DOMAIN_NET;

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
      return os_typed_res(OS_IO_ERROR, b->err_domain, 0u, (uint32_t)(-ret));
    }

  b->registered = true;
  b->desired_carrier = false;
  b->applied_carrier = false;
  bridge->registered = true;
  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s",
           b->lower.netdev.d_ifname);

  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  netdev_bridge_priv *b;
  bool was_reg;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  was_reg = b->registered;
  b->registered = false;
  spin_unlock_irqrestore(&b->lock, flags);

  if (!was_reg)
    {
      return;
    }

  (void)work_cancel_sync(LPWORK, &b->carrier_work);
  (void)work_cancel_sync(LPWORK, &b->carrier_work);

  netdev_lower_carrier_off(&b->lower);

  (void)netdev_ifdown(&b->lower.netdev);

  (void)netdev_lower_unregister(&b->lower);

  bridge_drain_all_tx(b);
  bridge->registered = false;
  bridge->ifname[0] = '\0';
  bridge->ops = NULL;
}

void os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  b->desired_carrier = up;
  if (b->registered)
    {
      (void)work_queue(LPWORK, &b->carrier_work, bridge_carrier_worker, b, 0);
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_rxready(os_netdev_bridge *bridge)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (b->registered)
    {
      netdev_lower_rxready(&b->lower);
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count)
{
  netdev_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = bridge_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (count > 0u && b->tx_count > b->tx_done_ready)
    {
      uint32_t avail = (uint32_t)(b->tx_count - b->tx_done_ready);
      uint32_t add = count < avail ? count : avail;
      b->tx_done_ready = (uint8_t)(b->tx_done_ready + add);
    }
  if (b->registered)
    {
      netdev_lower_txdone(&b->lower);
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_txdone(os_netdev_bridge *bridge)
{
  os_netdev_bridge_txdone_n(bridge, 1u);
}

#elif defined(OS_NETDEV_BRIDGE_HOST_TEST)

/* =========================================================================
 * Unified Host ASan Netdev Bridge Simulation
 * Shared by both OS_FAMILY_USB_NET and OS_FAMILY_ETH tests.
 * Exercises multi-slot tx_ring, lock-free netpkt reclaim, -EBUSY zero-leak,
 * tx_commit rollback, rx_peek/rx_consume/alloc-fail drain, and coalesced
 * carrier state transitions.
 * ========================================================================= */

#define HOST_PREFIX_SLOTS 8u

typedef struct host_prefix_counter
{
  char     prefix[12];
  uint32_t next_index;
} host_prefix_counter;

typedef struct netdev_host_bridge_priv
{
  os_netdev_bridge    *bridge;
  os_netdev_host_pkt  *tx_ring[OS_NETDEV_BRIDGE_MAX_TX_SLOTS];
  uint8_t              tx_head;
  uint8_t              tx_tail;
  uint8_t              tx_count;
  uint8_t              tx_done_ready;
  int                  tx_quota;
  uint8_t              tx_quota_max;
  uint8_t              rx_quota_max;
  uint8_t              work_queue;
  uint8_t              err_domain;
  bool                 registered;
  bool                 ifup;
  bool                 desired_carrier;
  bool                 applied_carrier;
  char                 ifname[16];
  uint8_t              mac[6];
  uint32_t             carrier_on_count;
  uint32_t             carrier_off_count;
  uint32_t             rxready_count;
  uint32_t             txdone_count;
  uint32_t             tx_pkt_freed_count;
  uint32_t             tx_reclaim_count;
  uint32_t             fail_next_rx_alloc;
  spinlock_t           lock;
} netdev_host_bridge_priv;

_Static_assert(sizeof(netdev_host_bridge_priv) <=
               sizeof(((os_netdev_bridge *)0)->priv_storage),
               "os_netdev_bridge.priv_storage too small for host bridge");
_Static_assert(_Alignof(netdev_host_bridge_priv) <= 8u,
               "os_netdev_bridge.priv_storage alignment mismatch for host bridge");

static spinlock_t g_host_if_lock = SP_UNLOCKED;
static uint32_t g_host_active_bridges;
static host_prefix_counter g_host_prefixes[HOST_PREFIX_SLOTS];

static inline netdev_host_bridge_priv *host_priv(os_netdev_bridge *bridge)
{
  return (netdev_host_bridge_priv *)(uintptr_t)bridge->priv_storage;
}

static uint32_t host_alloc_if_index(const char *prefix)
{
  irqstate_t flags;
  uint32_t i;
  uint32_t idx = 0u;

  flags = spin_lock_irqsave(&g_host_if_lock);
  g_host_active_bridges++;
  for (i = 0u; i < HOST_PREFIX_SLOTS; i++)
    {
      if (g_host_prefixes[i].prefix[0] != '\0' &&
          strcmp(g_host_prefixes[i].prefix, prefix) == 0)
        {
          idx = g_host_prefixes[i].next_index++;
          spin_unlock_irqrestore(&g_host_if_lock, flags);
          return idx;
        }
    }

  for (i = 0u; i < HOST_PREFIX_SLOTS; i++)
    {
      if (g_host_prefixes[i].prefix[0] == '\0')
        {
          snprintf(g_host_prefixes[i].prefix,
                   sizeof(g_host_prefixes[i].prefix), "%s", prefix);
          g_host_prefixes[i].next_index = 1u;
          spin_unlock_irqrestore(&g_host_if_lock, flags);
          return 0u;
        }
    }

  spin_unlock_irqrestore(&g_host_if_lock, flags);
  return 0u;
}

static void host_release_if_counter(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_host_if_lock);
  if (g_host_active_bridges > 0u)
    {
      g_host_active_bridges--;
    }
  if (g_host_active_bridges == 0u)
    {
      memset(g_host_prefixes, 0, sizeof(g_host_prefixes));
    }
  spin_unlock_irqrestore(&g_host_if_lock, flags);
}

static void host_drain_all_tx(netdev_host_bridge_priv *b)
{
  for (;;)
    {
      os_netdev_host_pkt *batch[NETDEV_BRIDGE_FREE_BATCH];
      uint32_t free_count = 0u;
      bool more;
      irqstate_t flags;
      uint32_t i;

      flags = spin_lock_irqsave(&b->lock);
      while (b->tx_count > 0u && free_count < NETDEV_BRIDGE_FREE_BATCH)
        {
          os_netdev_host_pkt *pkt = b->tx_ring[b->tx_head];
          b->tx_ring[b->tx_head] = NULL;
          b->tx_head = (uint8_t)((b->tx_head + 1u) %
                                 OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
          b->tx_count--;
          if (pkt != NULL)
            {
              batch[free_count++] = pkt;
            }
        }
      more = (b->tx_count > 0u);
      if (!more)
        {
          b->tx_head = 0u;
          b->tx_tail = 0u;
          b->tx_done_ready = 0u;
        }
      spin_unlock_irqrestore(&b->lock, flags);

      for (i = 0u; i < free_count; i++)
        {
          batch[i]->freed = true;
          flags = spin_lock_irqsave(&b->lock);
          b->tx_pkt_freed_count++;
          b->tx_quota++;
          spin_unlock_irqrestore(&b->lock, flags);
        }

      if (!more)
        {
          break;
        }
    }
}

os_result os_netdev_bridge_register(os_netdev_bridge *bridge,
                                    const os_netdev_bridge_ops *ops,
                                    const os_netdev_bridge_config *cfg)
{
  netdev_host_bridge_priv *b;
  uint32_t idx;

  if (!is_valid_bridge_args(bridge, ops, cfg))
    {
      uint8_t dom = (cfg != NULL && cfg->err_domain != 0u)
                      ? cfg->err_domain
                      : OS_DOMAIN_NET;
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  memset(bridge, 0, sizeof(*bridge));
  bridge->ops = ops;

  b = host_priv(bridge);
  spin_lock_init(&b->lock);
  b->bridge = bridge;
  b->tx_quota = (int)cfg->tx_quota;
  b->tx_quota_max = cfg->tx_quota;
  b->rx_quota_max = cfg->rx_quota;
  b->work_queue = cfg->work_queue;
  b->err_domain = cfg->err_domain != 0u ? cfg->err_domain : OS_DOMAIN_NET;

  idx = host_alloc_if_index(cfg->ifname_prefix);
  snprintf(b->ifname, sizeof(b->ifname), "%s%u",
           cfg->ifname_prefix, (unsigned int)idx);
  memcpy(b->mac, cfg->mac, 6u);
  b->registered = true;
  b->ifup = false;
  b->desired_carrier = false;
  b->applied_carrier = false;

  bridge->registered = true;
  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s", b->ifname);
  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  bool was_reg;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  was_reg = b->registered;
  b->registered = false;
  b->ifup = false;
  b->desired_carrier = false;
  b->applied_carrier = false;
  spin_unlock_irqrestore(&b->lock, flags);

  if (!was_reg)
    {
      return;
    }

  host_drain_all_tx(b);
  bridge->registered = false;
  bridge->ifname[0] = '\0';
  bridge->ops = NULL;
  host_release_if_counter();
}

void os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (!b->registered)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      return;
    }

  b->desired_carrier = up;
  if (b->desired_carrier != b->applied_carrier)
    {
      b->applied_carrier = b->desired_carrier;
      if (b->applied_carrier)
        {
          b->carrier_on_count++;
        }
      else
        {
          b->carrier_off_count++;
        }
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_rxready(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (b->registered)
    {
      b->rxready_count++;
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (count > 0u && b->tx_count > b->tx_done_ready)
    {
      uint32_t avail = (uint32_t)(b->tx_count - b->tx_done_ready);
      uint32_t add = count < avail ? count : avail;
      b->tx_done_ready = (uint8_t)(b->tx_done_ready + add);
    }
  if (b->registered)
    {
      b->txdone_count++;
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_txdone(os_netdev_bridge *bridge)
{
  os_netdev_bridge_txdone_n(bridge, 1u);
}

int os_netdev_bridge_host_ifup(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  os_result res;
  irqstate_t flags;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL)
    {
      return -EINVAL;
    }

  b = host_priv(bridge);
  if (bridge->ops->ifup != NULL)
    {
      res = bridge->ops->ifup(bridge);
      if (res.code != OS_OK)
        {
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
    }

  flags = spin_lock_irqsave(&b->lock);
  b->ifup = true;
  spin_unlock_irqrestore(&b->lock, flags);
  return 0;
}

void os_netdev_bridge_host_ifdown(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  b->ifup = false;
  spin_unlock_irqrestore(&b->lock, flags);

  if (bridge->ops->ifdown != NULL)
    {
      bridge->ops->ifdown(bridge);
    }

  host_drain_all_tx(b);
}

void os_netdev_bridge_host_reclaim(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  uint32_t polled = 0u;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  if (bridge->ops->tx_reclaim_poll != NULL)
    {
      polled = bridge->ops->tx_reclaim_poll(bridge);
    }

  for (;;)
    {
      os_netdev_host_pkt *batch[NETDEV_BRIDGE_FREE_BATCH];
      uint32_t free_count = 0u;
      bool more;
      irqstate_t flags;
      uint32_t i;

      flags = spin_lock_irqsave(&b->lock);
      if (polled > 0u && b->tx_count > b->tx_done_ready)
        {
          uint32_t avail = (uint32_t)(b->tx_count - b->tx_done_ready);
          uint32_t add = polled < avail ? polled : avail;
          b->tx_done_ready = (uint8_t)(b->tx_done_ready + add);
        }
      polled = 0u;

      while (b->tx_done_ready > 0u && b->tx_count > 0u &&
             free_count < NETDEV_BRIDGE_FREE_BATCH)
        {
          os_netdev_host_pkt *pkt = b->tx_ring[b->tx_head];
          b->tx_ring[b->tx_head] = NULL;
          b->tx_head = (uint8_t)((b->tx_head + 1u) %
                                 OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
          b->tx_count--;
          b->tx_done_ready--;
          if (pkt != NULL)
            {
              batch[free_count++] = pkt;
            }
        }
      more = (b->tx_done_ready > 0u && b->tx_count > 0u);
      spin_unlock_irqrestore(&b->lock, flags);

      /* Free packets strictly outside b->lock */
      for (i = 0u; i < free_count; i++)
        {
          batch[i]->freed = true;
          flags = spin_lock_irqsave(&b->lock);
          b->tx_pkt_freed_count++;
          b->tx_reclaim_count++;
          b->tx_quota++;
          spin_unlock_irqrestore(&b->lock, flags);
        }

      if (!more)
        {
          break;
        }
    }
}

int os_netdev_bridge_host_transmit(os_netdev_bridge *bridge,
                                   os_netdev_host_pkt *pkt)
{
  netdev_host_bridge_priv *b;
  const os_netdev_bridge_ops *ops;
  uint8_t *dst = NULL;
  uint32_t token = 0u;
  os_result res;
  irqstate_t flags;
  bool busy;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL ||
      pkt == NULL)
    {
      return -EINVAL;
    }

  b = host_priv(bridge);
  ops = bridge->ops;

  os_netdev_bridge_host_reclaim(bridge);

  flags = spin_lock_irqsave(&b->lock);
  busy = (!b->registered || b->tx_quota <= 0 || b->tx_count >= b->tx_quota_max);
  spin_unlock_irqrestore(&b->lock, flags);
  if (busy)
    {
      return -EBUSY;
    }

  res = ops->tx_begin(bridge, pkt->len, &dst, &token);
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
          ops->tx_abort(bridge, token);
        }
      return -EINVAL;
    }

  memcpy(dst, pkt->data, pkt->len);

  flags = spin_lock_irqsave(&b->lock);
  if (!b->registered || b->tx_quota <= 0 || b->tx_count >= b->tx_quota_max)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      if (ops->tx_abort != NULL)
        {
          ops->tx_abort(bridge, token);
        }
      return -EBUSY;
    }
  b->tx_ring[b->tx_tail] = pkt;
  b->tx_tail = (uint8_t)((b->tx_tail + 1u) % OS_NETDEV_BRIDGE_MAX_TX_SLOTS);
  b->tx_count++;
  b->tx_quota--;
  spin_unlock_irqrestore(&b->lock, flags);

  res = ops->tx_commit(bridge, pkt->len, token);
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
              b->tx_quota++;
              if (b->tx_done_ready > b->tx_count)
                {
                  b->tx_done_ready = b->tx_count;
                }
            }
        }
      spin_unlock_irqrestore(&b->lock, flags);
      return -EBUSY;
    }

  return 0;
}

bool os_netdev_bridge_host_receive(os_netdev_bridge *bridge,
                                   os_netdev_host_pkt *out_pkt)
{
  netdev_host_bridge_priv *b;
  const os_netdev_bridge_ops *ops;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL ||
      out_pkt == NULL)
    {
      return false;
    }

  b = host_priv(bridge);
  ops = bridge->ops;

  for (;;)
    {
      const uint8_t *frame = NULL;
      uint16_t len = 0u;
      uint32_t token = 0u;

      if (!ops->rx_peek(bridge, &frame, &len, &token))
        {
          return false;
        }

      if (b->fail_next_rx_alloc > 0u)
        {
          b->fail_next_rx_alloc--;
          ops->rx_consume(bridge, token, false);
          continue;
        }

      if (frame == NULL || len == 0u || len > sizeof(out_pkt->data))
        {
          ops->rx_consume(bridge, token, false);
          continue;
        }

      memcpy(out_pkt->data, frame, len);
      out_pkt->len = len;
      out_pkt->freed = false;
      ops->rx_consume(bridge, token, true);
      return true;
    }
}

void os_netdev_bridge_host_fail_next_rx_alloc(os_netdev_bridge *bridge,
                                              uint32_t count)
{
  if (bridge != NULL && bridge->registered)
    {
      host_priv(bridge)->fail_next_rx_alloc = count;
    }
}

bool os_netdev_bridge_host_get_stats(os_netdev_bridge *bridge,
                                     os_netdev_host_bridge_stats *out)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL || out == NULL)
    {
      return false;
    }

  b = host_priv(bridge);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&b->lock);
  out->registered = b->registered;
  out->carrier_on = b->applied_carrier;
  out->ifup = b->ifup;
  out->tx_inflight_count = b->tx_count;
  out->tx_reclaim_pending = b->tx_done_ready;
  out->tx_quota = b->tx_quota;
  out->tx_quota_max = b->tx_quota_max;
  out->rx_quota_max = b->rx_quota_max;
  out->work_queue = b->work_queue;
  snprintf(out->ifname, sizeof(out->ifname), "%s", b->ifname);
  memcpy(out->mac, b->mac, 6u);
  out->carrier_on_count = b->carrier_on_count;
  out->carrier_off_count = b->carrier_off_count;
  out->rxready_count = b->rxready_count;
  out->txdone_count = b->txdone_count;
  out->tx_pkt_freed_count = b->tx_pkt_freed_count;
  out->tx_reclaim_count = b->tx_reclaim_count;
  spin_unlock_irqrestore(&b->lock, flags);
  return true;
}

#ifdef CONFIG_NET_MCASTGROUP
int os_netdev_bridge_host_addmac(os_netdev_bridge *bridge,
                                 const uint8_t mac[6])
{
  os_result res;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL ||
      mac == NULL)
    {
      return -EINVAL;
    }

  if (bridge->ops->addmac == NULL)
    {
      return -ENOSYS;
    }

  res = bridge->ops->addmac(bridge, mac);
  return res.code == OS_OK ? 0 : -EIO;
}

int os_netdev_bridge_host_rmmac(os_netdev_bridge *bridge,
                                const uint8_t mac[6])
{
  os_result res;

  if (bridge == NULL || !bridge->registered || bridge->ops == NULL ||
      mac == NULL)
    {
      return -EINVAL;
    }

  if (bridge->ops->rmmac == NULL)
    {
      return -ENOSYS;
    }

  res = bridge->ops->rmmac(bridge, mac);
  return res.code == OS_OK ? 0 : -EIO;
}
#endif

#else

os_result os_netdev_bridge_register(os_netdev_bridge *bridge,
                                    const os_netdev_bridge_ops *ops,
                                    const os_netdev_bridge_config *cfg)
{
  if (!is_valid_bridge_args(bridge, ops, cfg))
    {
      uint8_t dom = (cfg != NULL && cfg->err_domain != 0u)
                      ? cfg->err_domain
                      : OS_DOMAIN_NET;
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  memset(bridge, 0, sizeof(*bridge));
  bridge->ops = ops;
  bridge->registered = false;
  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s0", cfg->ifname_prefix);
  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  if (bridge != NULL)
    {
      bridge->registered = false;
      bridge->ifname[0] = '\0';
      bridge->ops = NULL;
    }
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
