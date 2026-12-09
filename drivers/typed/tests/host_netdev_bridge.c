/* =========================================================================
 * Unified Host ASan Netdev Bridge Simulation
 * Shared by OS_FAMILY_USB_NET, OS_FAMILY_ETH, waitset, and redteam host tests.
 * Mounted in place of nuttx/drivers/typed/net/netdev_bridge.c by
 * nuttx/drivers/typed/tests/CMakeLists.txt so production netdev_bridge.c
 * contains zero test code.
 * =========================================================================
 */

#include <drivers/typed/core/internal.h>
#include <drivers/typed/net/netdev_bridge_test.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define NETDEV_BRIDGE_FREE_BATCH 8u
#define HOST_PREFIX_SLOTS        8u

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
_Static_assert(_Alignof(netdev_host_bridge_priv) <= _Alignof(uint64_t),
               "os_netdev_bridge.priv_storage alignment mismatch for host bridge");

static spinlock_t g_host_if_lock = SP_UNLOCKED;
static uint32_t g_host_active_bridges;
static host_prefix_counter g_host_prefixes[HOST_PREFIX_SLOTS];

static inline uint8_t host_err_domain(const os_netdev_bridge_config *cfg)
{
  return (cfg != NULL && cfg->err_domain != 0u)
           ? cfg->err_domain
           : OS_DOMAIN_NET;
}

static inline void host_set_registered_rel(os_netdev_bridge *bridge, bool reg)
{
  __atomic_store_n(&bridge->registered, reg, __ATOMIC_RELEASE);
}

static inline bool host_try_claim_state(os_netdev_bridge *bridge,
                                        uint8_t expected)
{
  return __atomic_compare_exchange_n(&bridge->reg_state, &expected,
                                     (uint8_t)OS_NETDEV_BRIDGE_BUSY, false,
                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

static inline void host_store_state_rel(os_netdev_bridge *bridge,
                                        uint8_t state)
{
  __atomic_store_n(&bridge->reg_state, state, __ATOMIC_RELEASE);
}

static inline netdev_host_bridge_priv *host_priv(os_netdev_bridge *bridge)
{
  return (netdev_host_bridge_priv *)(uintptr_t)bridge->priv_storage;
}

static inline bool host_is_reg_locked(const netdev_host_bridge_priv *b)
{
  return b->bridge != NULL &&
         __atomic_load_n(&b->bridge->registered, __ATOMIC_RELAXED);
}

static inline void host_advance_tx_done_locked(netdev_host_bridge_priv *b,
                                               uint32_t count)
{
  if (count > 0u && b->tx_count > b->tx_done_ready)
    {
      uint32_t avail = (uint32_t)(b->tx_count - b->tx_done_ready);
      uint32_t add = count < avail ? count : avail;
      b->tx_done_ready = (uint8_t)(b->tx_done_ready + add);
    }
}

static bool is_valid_host_bridge_args(const os_netdev_bridge *bridge,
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

static uint32_t host_alloc_if_index_locked(const char *prefix)
{
  uint32_t i;

  g_host_active_bridges++;
  for (i = 0u; i < HOST_PREFIX_SLOTS; i++)
    {
      if (g_host_prefixes[i].prefix[0] != '\0' &&
          strcmp(g_host_prefixes[i].prefix, prefix) == 0)
        {
          return g_host_prefixes[i].next_index++;
        }
    }

  for (i = 0u; i < HOST_PREFIX_SLOTS; i++)
    {
      if (g_host_prefixes[i].prefix[0] == '\0')
        {
          snprintf(g_host_prefixes[i].prefix,
                   sizeof(g_host_prefixes[i].prefix), "%s", prefix);
          g_host_prefixes[i].next_index = 1u;
          return 0u;
        }
    }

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

static void host_free_tx_loop(netdev_host_bridge_priv *b,
                              bool drain_all,
                              uint32_t polled)
{
  for (;;)
    {
      os_netdev_host_pkt *batch[NETDEV_BRIDGE_FREE_BATCH];
      uint32_t free_count = 0u;
      bool more;
      irqstate_t flags;
      uint32_t i;

      flags = spin_lock_irqsave(&b->lock);
      if (!drain_all)
        {
          host_advance_tx_done_locked(b, polled);
          polled = 0u;
        }

      while (b->tx_count > 0u &&
             (drain_all || b->tx_done_ready > 0u) &&
             free_count < NETDEV_BRIDGE_FREE_BATCH)
        {
          os_netdev_host_pkt *pkt = b->tx_ring[b->tx_head];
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

      /* Free packets strictly outside b->lock */
      for (i = 0u; i < free_count; i++)
        {
          batch[i]->freed = true;
          flags = spin_lock_irqsave(&b->lock);
          b->tx_pkt_freed_count++;
          if (!drain_all)
            {
              b->tx_reclaim_count++;
            }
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
  uint8_t dom = host_err_domain(cfg);
  uint32_t idx;
  irqstate_t flags;

  if (!is_valid_host_bridge_args(bridge, ops, cfg))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, dom, 0u, 0u);
    }

  if (!host_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE))
    {
      return os_typed_res(OS_BUSY, dom, 0u, 0u);
    }

  bridge->ops = NULL;
  memset(bridge->ifname, 0, sizeof(bridge->ifname));
  __atomic_store_n(&bridge->registered, false, __ATOMIC_RELAXED);
  memset(bridge->priv_storage, 0, sizeof(bridge->priv_storage));
  bridge->ops = ops;

  b = host_priv(bridge);
  spin_lock_init(&b->lock);
  b->bridge = bridge;
  b->tx_quota = (int)cfg->tx_quota;
  b->tx_quota_max = cfg->tx_quota;
  b->rx_quota_max = cfg->rx_quota;
  b->work_queue = cfg->work_queue;

  flags = spin_lock_irqsave(&g_host_if_lock);
  idx = host_alloc_if_index_locked(cfg->ifname_prefix);
  spin_unlock_irqrestore(&g_host_if_lock, flags);

  snprintf(b->ifname, sizeof(b->ifname), "%s%u",
           cfg->ifname_prefix, (unsigned int)idx);
  memcpy(b->mac, cfg->mac, 6u);
  snprintf(bridge->ifname, sizeof(bridge->ifname), "%s", b->ifname);
  flags = spin_lock_irqsave(&b->lock);
  host_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED);
  host_set_registered_rel(bridge, true);
  spin_unlock_irqrestore(&b->lock, flags);
  return OS_RESULT_OK;
}

void os_netdev_bridge_unregister(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL ||
      !host_try_claim_state(bridge, (uint8_t)OS_NETDEV_BRIDGE_REGISTERED))
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  host_set_registered_rel(bridge, false);
  b->ifup = false;
  b->desired_carrier = false;
  b->applied_carrier = false;
  spin_unlock_irqrestore(&b->lock, flags);

  host_free_tx_loop(b, true, 0u);
  bridge->ifname[0] = '\0';
  bridge->ops = NULL;
  host_release_if_counter();
  host_store_state_rel(bridge, (uint8_t)OS_NETDEV_BRIDGE_IDLE);
}

void os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge))
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (host_is_reg_locked(b))
    {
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
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_rxready(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge))
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  if (host_is_reg_locked(b))
    {
      b->rxready_count++;
    }
  spin_unlock_irqrestore(&b->lock, flags);
}

void os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count)
{
  netdev_host_bridge_priv *b;
  irqstate_t flags;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge))
    {
      return;
    }

  b = host_priv(bridge);
  flags = spin_lock_irqsave(&b->lock);
  host_advance_tx_done_locked(b, count);
  if (host_is_reg_locked(b))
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
  const os_netdev_bridge_ops *ops;
  os_result res;
  irqstate_t flags;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge) || bridge->ops == NULL)
    {
      return -EINVAL;
    }

  b = host_priv(bridge);
  ops = bridge->ops;
  if (ops->ifup != NULL)
    {
      res = ops->ifup(bridge);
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
  if (host_is_reg_locked(b))
    {
      b->ifup = true;
    }
  spin_unlock_irqrestore(&b->lock, flags);
  return 0;
}

void os_netdev_bridge_host_ifdown(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  const os_netdev_bridge_ops *ops;
  irqstate_t flags;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge) || bridge->ops == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  ops = bridge->ops;
  flags = spin_lock_irqsave(&b->lock);
  b->ifup = false;
  spin_unlock_irqrestore(&b->lock, flags);

  if (ops->ifdown != NULL)
    {
      ops->ifdown(bridge);
    }

  host_free_tx_loop(b, true, 0u);
}

void os_netdev_bridge_host_reclaim(os_netdev_bridge *bridge)
{
  netdev_host_bridge_priv *b;
  uint32_t polled = 0u;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge) || bridge->ops == NULL)
    {
      return;
    }

  b = host_priv(bridge);
  if (bridge->ops->tx_reclaim_poll != NULL)
    {
      polled = bridge->ops->tx_reclaim_poll(bridge);
    }

  host_free_tx_loop(b, false, polled);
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

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge) ||
      bridge->ops == NULL || pkt == NULL)
    {
      return -EINVAL;
    }

  b = host_priv(bridge);
  ops = bridge->ops;

  os_netdev_bridge_host_reclaim(bridge);

  flags = spin_lock_irqsave(&b->lock);
  busy = (!host_is_reg_locked(b) || b->tx_quota <= 0 ||
          b->tx_count >= b->tx_quota_max);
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
  if (!host_is_reg_locked(b) || b->tx_quota <= 0 ||
      b->tx_count >= b->tx_quota_max)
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

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge) ||
      bridge->ops == NULL || out_pkt == NULL)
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
      bool drop_alloc = false;
      irqstate_t flags;

      if (!ops->rx_peek(bridge, &frame, &len, &token))
        {
          return false;
        }

      flags = spin_lock_irqsave(&b->lock);
      if (b->fail_next_rx_alloc > 0u)
        {
          b->fail_next_rx_alloc--;
          drop_alloc = true;
        }
      spin_unlock_irqrestore(&b->lock, flags);

      if (drop_alloc || frame == NULL || len == 0u ||
          len > sizeof(out_pkt->data))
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
  if (bridge != NULL && os_netdev_bridge_is_registered(bridge))
    {
      netdev_host_bridge_priv *b = host_priv(bridge);
      irqstate_t flags = spin_lock_irqsave(&b->lock);
      b->fail_next_rx_alloc = count;
      spin_unlock_irqrestore(&b->lock, flags);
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
  out->registered = host_is_reg_locked(b);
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
static int host_bridge_mcast(os_netdev_bridge *bridge,
                             const uint8_t mac[6],
                             bool is_add)
{
  os_result (*fn)(os_netdev_bridge *, const uint8_t[6]);
  os_result res;

  if (bridge == NULL || !os_netdev_bridge_is_registered(bridge) ||
      bridge->ops == NULL || mac == NULL)
    {
      return -EINVAL;
    }

  fn = is_add ? bridge->ops->addmac : bridge->ops->rmmac;
  if (fn == NULL)
    {
      return -ENOSYS;
    }

  res = fn(bridge, mac);
  return res.code == OS_OK ? 0 : -EIO;
}

int os_netdev_bridge_host_addmac(os_netdev_bridge *bridge,
                                 const uint8_t mac[6])
{
  return host_bridge_mcast(bridge, mac, true);
}

int os_netdev_bridge_host_rmmac(os_netdev_bridge *bridge,
                                const uint8_t mac[6])
{
  return host_bridge_mcast(bridge, mac, false);
}
#endif
