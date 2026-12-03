#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_net_internal.h>
#include <nuttx/typed/backend/usb_net_storage.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#if defined(__NuttX__) && defined(CONFIG_NET) && \
    defined(CONFIG_NET_ETHERNET) && defined(CONFIG_MM_IOB)

#include <net/if.h>
#include <nuttx/net/netdev_lowerhalf.h>
#include <nuttx/wqueue.h>

typedef struct usb_net_bridge_priv
{
  struct netdev_lowerhalf_s lower;
  struct work_s             carrier_work;
  struct os_usb_net_port   *port;
  FAR netpkt_t             *tx_inflight_pkt;
  spinlock_t                lock;
  bool                      registered;
  bool                      desired_carrier;
  bool                      applied_carrier;
  bool                      tx_reclaim_ready;
} usb_net_bridge_priv;

_Static_assert(sizeof(usb_net_bridge_priv) <=
               sizeof(((struct os_usb_net_port *)0)->bridge_storage),
               "os_usb_net_port.bridge_storage too small for netdev_lowerhalf_s");
_Static_assert(_Alignof(usb_net_bridge_priv) <= 8u,
               "os_usb_net_port.bridge_storage alignment mismatch");

static inline usb_net_bridge_priv *bridge_from_port(
    struct os_usb_net_port *port)
{
  return (usb_net_bridge_priv *)(uintptr_t)port->bridge_storage;
}

static inline usb_net_bridge_priv *bridge_from_lower(
    FAR struct netdev_lowerhalf_s *dev)
{
  return OS_CONTAINER_OF(dev, usb_net_bridge_priv, lower);
}

static void usb_net_lower_reclaim(FAR struct netdev_lowerhalf_s *dev)
{
  usb_net_bridge_priv *b;
  FAR netpkt_t *pkt = NULL;
  irqstate_t flags;

  if (dev == NULL)
    {
      return;
    }

  b = bridge_from_lower(dev);
  flags = spin_lock_irqsave(&b->lock);
  if (b->tx_reclaim_ready && b->tx_inflight_pkt != NULL)
    {
      pkt = b->tx_inflight_pkt;
      b->tx_inflight_pkt = NULL;
      b->tx_reclaim_ready = false;
    }
  spin_unlock_irqrestore(&b->lock, flags);

  if (pkt != NULL)
    {
      netpkt_free(dev, pkt, NETPKT_TX);
    }
}

static int usb_net_lower_ifup(FAR struct netdev_lowerhalf_s *dev)
{
  usb_net_bridge_priv *b = bridge_from_lower(dev);
  os_usb_net_core_set_ifup(b->port, true);
  return OK;
}

static int usb_net_lower_ifdown(FAR struct netdev_lowerhalf_s *dev)
{
  usb_net_bridge_priv *b = bridge_from_lower(dev);
  os_usb_net_core_set_ifup(b->port, false);
  usb_net_lower_reclaim(dev);
  return OK;
}

static int usb_net_lower_transmit(FAR struct netdev_lowerhalf_s *dev,
                                  FAR netpkt_t *pkt)
{
  usb_net_bridge_priv *b = bridge_from_lower(dev);
  unsigned int frame_len;
  uint8_t *dst = NULL;
  uint32_t conn_gen = 0u;
  uint16_t mps = 0u;
  uint32_t max_in = 0u;
  os_result res;
  irqstate_t flags;
  int ret;

  if (dev == NULL || pkt == NULL || b->port == NULL)
    {
      return -EINVAL;
    }

  /* Reclaim any completed previous TX packet before starting a new transfer */
  usb_net_lower_reclaim(dev);

  frame_len = netpkt_getdatalen(dev, pkt);
  res = os_usb_net_core_tx_begin(b->port, (uint32_t)frame_len,
                                 &dst, &conn_gen, &mps, &max_in);
  if (res.code == OS_BUSY)
    {
      /* MUST return -EBUSY without freeing pkt so upper half retries later */
      return -EBUSY;
    }
  if (res.code != OS_OK)
    {
      return -EMSGSIZE;
    }

  ret = netpkt_copyout(dev, dst, pkt, frame_len, 0);
  if (ret < 0)
    {
      os_usb_net_core_tx_abort_begin(b->port, conn_gen);
      return ret;
    }

  flags = spin_lock_irqsave(&b->lock);
  if (b->tx_inflight_pkt != NULL)
    {
      spin_unlock_irqrestore(&b->lock, flags);
      os_usb_net_core_tx_abort_begin(b->port, conn_gen);
      return -EBUSY;
    }
  b->tx_inflight_pkt = pkt;
  b->tx_reclaim_ready = false;
  spin_unlock_irqrestore(&b->lock, flags);

  res = os_usb_net_core_tx_commit(b->port, (uint32_t)frame_len,
                                  conn_gen, mps, max_in);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&b->lock);
      if (b->tx_inflight_pkt == pkt)
        {
          b->tx_inflight_pkt = NULL;
          b->tx_reclaim_ready = false;
        }
      spin_unlock_irqrestore(&b->lock, flags);
      /* Still owned by upper half on non-OK return */
      return -EBUSY;
    }

  /* Ownership stays with lower half until Bulk IN completes and reclaim()
   * returns the packet & TX quota (quota[NETPKT_TX] == 1) in thread context.
   */
  return OK;
}

static FAR netpkt_t *usb_net_lower_receive(FAR struct netdev_lowerhalf_s *dev)
{
  usb_net_bridge_priv *b = bridge_from_lower(dev);

  if (dev == NULL || b->port == NULL)
    {
      return NULL;
    }

  for (;;)
    {
      const uint8_t *frame = NULL;
      uint16_t len = 0u;
      uint32_t conn_gen = 0u;
      FAR netpkt_t *pkt;
      int ret;

      if (!os_usb_net_core_rx_peek(b->port, &frame, &len, &conn_gen))
        {
          return NULL;
        }

      pkt = netpkt_alloc(dev, NETPKT_RX);
      if (pkt == NULL)
        {
          os_usb_net_core_rx_consume(b->port, conn_gen, false);
          continue;
        }

      ret = netpkt_copyin(dev, pkt, frame, (unsigned int)len, 0);
      if (ret < 0)
        {
          netpkt_free(dev, pkt, NETPKT_RX);
          os_usb_net_core_rx_consume(b->port, conn_gen, false);
          continue;
        }

      os_usb_net_core_rx_consume(b->port, conn_gen, true);
      return pkt;
    }
}

static const struct netdev_ops_s g_usb_net_lower_ops =
{
  .ifup     = usb_net_lower_ifup,
  .ifdown   = usb_net_lower_ifdown,
  .transmit = usb_net_lower_transmit,
  .receive  = usb_net_lower_receive,
  .reclaim  = usb_net_lower_reclaim,
};

static void usb_net_carrier_worker(FAR void *arg)
{
  usb_net_bridge_priv *b = (usb_net_bridge_priv *)arg;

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

os_result os_usb_net_bridge_register(struct os_usb_net_port *port)
{
  usb_net_bridge_priv *b = bridge_from_port(port);
  int ret;

  memset(b, 0, sizeof(*b));
  spin_lock_init(&b->lock);
  b->port = port;

  snprintf(b->lower.netdev.d_ifname, IFNAMSIZ, "%s%%d",
           port->config.netif_prefix);
  b->lower.ops = &g_usb_net_lower_ops;
  atomic_set(&b->lower.quota[NETPKT_TX], 1);
  atomic_set(&b->lower.quota[NETPKT_RX], 4);
  b->lower.rxtype = NETDEV_RX_WORK;
  memcpy(b->lower.netdev.d_mac.ether.ether_addr_octet, port->mac, 6u);

  ret = netdev_lower_register(&b->lower, NET_LL_ETHERNET);
  if (ret < 0)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, (uint32_t)(-ret));
    }

  b->registered = true;
  b->desired_carrier = false;
  b->applied_carrier = false;
  b->tx_inflight_pkt = NULL;
  b->tx_reclaim_ready = false;
  port->netdev_registered = true;
  snprintf(port->netif_name, sizeof(port->netif_name), "%s",
           b->lower.netdev.d_ifname);

  return OS_RESULT_OK;
}

void os_usb_net_bridge_unregister(struct os_usb_net_port *port)
{
  usb_net_bridge_priv *b = bridge_from_port(port);
  FAR netpkt_t *inflight = NULL;
  bool was_reg;
  irqstate_t flags;

  flags = spin_lock_irqsave(&b->lock);
  was_reg = b->registered;
  b->registered = false;
  inflight = b->tx_inflight_pkt;
  b->tx_inflight_pkt = NULL;
  b->tx_reclaim_ready = false;
  spin_unlock_irqrestore(&b->lock, flags);

  if (!was_reg)
    {
      return;
    }

  (void)work_cancel_sync(LPWORK, &b->carrier_work);
  if (inflight != NULL)
    {
      netpkt_free(&b->lower, inflight, NETPKT_TX);
    }
  (void)netdev_lower_unregister(&b->lower);
  port->netdev_registered = false;
  port->netif_name[0] = '\0';
}

void os_usb_net_bridge_carrier(struct os_usb_net_port *port, bool up)
{
  usb_net_bridge_priv *b = bridge_from_port(port);
  bool registered;
  irqstate_t flags;

  flags = spin_lock_irqsave(&b->lock);
  registered = b->registered;
  b->desired_carrier = up;
  spin_unlock_irqrestore(&b->lock, flags);

  if (registered)
    {
      (void)work_queue(LPWORK, &b->carrier_work, usb_net_carrier_worker, b, 0);
    }
}

void os_usb_net_bridge_rxready(struct os_usb_net_port *port)
{
  usb_net_bridge_priv *b = bridge_from_port(port);

  if (b->registered)
    {
      netdev_lower_rxready(&b->lower);
    }
}

void os_usb_net_bridge_txdone(struct os_usb_net_port *port)
{
  usb_net_bridge_priv *b = bridge_from_port(port);
  bool registered;
  irqstate_t flags;

  flags = spin_lock_irqsave(&b->lock);
  registered = b->registered;
  if (b->tx_inflight_pkt != NULL)
    {
      b->tx_reclaim_ready = true;
    }
  spin_unlock_irqrestore(&b->lock, flags);

  if (registered)
    {
      netdev_lower_txdone(&b->lower);
    }
}

#elif defined(OS_USB_NET_HOST_TEST)

/* =========================================================================
 * Host Unit-Test Netdev Bridge (Clang + ASan)
 * Exercises exact transmit (-EBUSY without freeing pkt), txdone, receive,
 * carrier_on/off, and "%s%%d" naming semantics.
 * ========================================================================= */

typedef struct usb_net_host_bridge
{
  struct os_usb_net_port *port;
  os_usb_net_host_pkt    *tx_inflight_pkt;
  int                     tx_quota;
  bool                    registered;
  bool                    carrier_on;
  bool                    tx_reclaim_ready;
  char                    ifname[16];
  uint8_t                 mac[6];
  uint32_t                carrier_on_count;
  uint32_t                carrier_off_count;
  uint32_t                rxready_count;
  uint32_t                txdone_count;
  uint32_t                tx_pkt_freed_count;
  uint32_t                tx_reclaim_count;
  uint32_t                fail_next_rx_alloc;
} usb_net_host_bridge;

_Static_assert(sizeof(usb_net_host_bridge) <=
               sizeof(((struct os_usb_net_port *)0)->bridge_storage),
               "os_usb_net_port.bridge_storage too small for host bridge");

static uint32_t g_host_if_counter;

static inline usb_net_host_bridge *host_bridge(struct os_usb_net_port *port)
{
  return (usb_net_host_bridge *)(uintptr_t)port->bridge_storage;
}

static struct os_usb_net_port *host_port_from_dev(const os_device_desc *dev)
{
  os_usb_net_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_NET || dev->runtime == NULL)
    {
      return NULL;
    }

  inst = (os_usb_net_instance *)(uintptr_t)dev->runtime;
  return inst->port.initialized ? &inst->port : NULL;
}

static void host_reclaim_port(struct os_usb_net_port *port)
{
  usb_net_host_bridge *b = host_bridge(port);

  if (b->tx_reclaim_ready && b->tx_inflight_pkt != NULL)
    {
      os_usb_net_host_pkt *pkt = b->tx_inflight_pkt;
      b->tx_inflight_pkt = NULL;
      b->tx_reclaim_ready = false;
      pkt->freed = true;
      b->tx_pkt_freed_count++;
      b->tx_reclaim_count++;
      b->tx_quota++;
    }
}

os_result os_usb_net_bridge_register(struct os_usb_net_port *port)
{
  usb_net_host_bridge *b = host_bridge(port);
  char fmt[16];

  memset(b, 0, sizeof(*b));
  b->port = port;
  b->tx_quota = 1;
  snprintf(fmt, sizeof(fmt), "%s%%d", port->config.netif_prefix);
  snprintf(b->ifname, sizeof(b->ifname), "%s%u",
           port->config.netif_prefix, (unsigned int)g_host_if_counter++);
  memcpy(b->mac, port->mac, 6u);
  b->registered = true;
  b->carrier_on = false;

  port->netdev_registered = true;
  snprintf(port->netif_name, sizeof(port->netif_name), "%s", b->ifname);
  return OS_RESULT_OK;
}

void os_usb_net_bridge_unregister(struct os_usb_net_port *port)
{
  usb_net_host_bridge *b = host_bridge(port);

  if (b->tx_inflight_pkt != NULL)
    {
      b->tx_inflight_pkt->freed = true;
      b->tx_inflight_pkt = NULL;
      b->tx_reclaim_ready = false;
      b->tx_pkt_freed_count++;
      b->tx_quota++;
    }

  b->registered = false;
  b->carrier_on = false;
  port->netdev_registered = false;
  port->netif_name[0] = '\0';
  g_host_if_counter = 0u;
}

void os_usb_net_bridge_carrier(struct os_usb_net_port *port, bool up)
{
  usb_net_host_bridge *b = host_bridge(port);

  if (!b->registered)
    {
      return;
    }

  b->carrier_on = up;
  if (up)
    {
      b->carrier_on_count++;
    }
  else
    {
      b->carrier_off_count++;
    }
}

void os_usb_net_bridge_rxready(struct os_usb_net_port *port)
{
  usb_net_host_bridge *b = host_bridge(port);

  if (b->registered)
    {
      b->rxready_count++;
    }
}

void os_usb_net_bridge_txdone(struct os_usb_net_port *port)
{
  usb_net_host_bridge *b = host_bridge(port);

  if (b->tx_inflight_pkt != NULL)
    {
      b->tx_reclaim_ready = true;
    }

  if (b->registered)
    {
      b->txdone_count++;
    }
}

void os_usb_net_host_reclaim(const os_device_desc *dev)
{
  struct os_usb_net_port *port = host_port_from_dev(dev);

  if (port != NULL)
    {
      host_reclaim_port(port);
    }
}

int os_usb_net_host_transmit(const os_device_desc *dev,
                             os_usb_net_host_pkt *pkt)
{
  struct os_usb_net_port *port = host_port_from_dev(dev);
  usb_net_host_bridge *b;
  uint8_t *dst = NULL;
  uint32_t conn_gen = 0u;
  uint16_t mps = 0u;
  uint32_t max_in = 0u;
  os_result res;

  if (port == NULL || pkt == NULL)
    {
      return -EINVAL;
    }

  b = host_bridge(port);
  host_reclaim_port(port);

  if (b->tx_quota <= 0)
    {
      /* Quota exhausted (matching quota[NETPKT_TX] == 1 while TX in-flight) */
      return -EBUSY;
    }

  res = os_usb_net_core_tx_begin(port, pkt->len,
                                 &dst, &conn_gen, &mps, &max_in);
  if (res.code == OS_BUSY)
    {
      /* Must NOT mark pkt->freed on -EBUSY! */
      return -EBUSY;
    }
  if (res.code != OS_OK)
    {
      return -EMSGSIZE;
    }

  memcpy(dst, pkt->data, pkt->len);

  b->tx_inflight_pkt = pkt;
  b->tx_reclaim_ready = false;
  b->tx_quota--;

  res = os_usb_net_core_tx_commit(port, pkt->len, conn_gen, mps, max_in);
  if (res.code != OS_OK)
    {
      if (b->tx_inflight_pkt == pkt)
        {
          b->tx_inflight_pkt = NULL;
          b->tx_reclaim_ready = false;
          b->tx_quota++;
        }
      return -EBUSY;
    }

  /* Hold pkt until Bulk IN completion + reclaim() */
  return 0;
}

bool os_usb_net_host_receive(const os_device_desc *dev,
                             os_usb_net_host_pkt *out_pkt)
{
  struct os_usb_net_port *port = host_port_from_dev(dev);
  usb_net_host_bridge *b;

  if (port == NULL || out_pkt == NULL)
    {
      return false;
    }

  b = host_bridge(port);
  for (;;)
    {
      const uint8_t *frame = NULL;
      uint16_t len = 0u;
      uint32_t conn_gen = 0u;

      if (!os_usb_net_core_rx_peek(port, &frame, &len, &conn_gen))
        {
          return false;
        }

      if (b->fail_next_rx_alloc > 0u)
        {
          b->fail_next_rx_alloc--;
          os_usb_net_core_rx_consume(port, conn_gen, false);
          continue;
        }

      if (len > sizeof(out_pkt->data))
        {
          os_usb_net_core_rx_consume(port, conn_gen, false);
          continue;
        }

      memcpy(out_pkt->data, frame, len);
      out_pkt->len = len;
      out_pkt->freed = false;
      os_usb_net_core_rx_consume(port, conn_gen, true);
      return true;
    }
}

void os_usb_net_host_fail_next_rx_alloc(const os_device_desc *dev,
                                        uint32_t count)
{
  struct os_usb_net_port *port = host_port_from_dev(dev);

  if (port != NULL)
    {
      host_bridge(port)->fail_next_rx_alloc = count;
    }
}

bool os_usb_net_host_get_bridge_stats(const os_device_desc *dev,
                                      os_usb_net_host_bridge_stats *out)
{
  struct os_usb_net_port *port = host_port_from_dev(dev);
  usb_net_host_bridge *b;

  if (port == NULL || out == NULL)
    {
      return false;
    }

  b = host_bridge(port);
  memset(out, 0, sizeof(*out));
  out->registered = b->registered;
  out->carrier_on = b->carrier_on;
  out->tx_inflight = (b->tx_inflight_pkt != NULL);
  out->tx_reclaim_ready = b->tx_reclaim_ready;
  out->tx_quota = b->tx_quota;
  snprintf(out->ifname, sizeof(out->ifname), "%s", b->ifname);
  memcpy(out->mac, b->mac, 6u);
  out->carrier_on_count = b->carrier_on_count;
  out->carrier_off_count = b->carrier_off_count;
  out->rxready_count = b->rxready_count;
  out->txdone_count = b->txdone_count;
  out->tx_pkt_freed_count = b->tx_pkt_freed_count;
  out->tx_reclaim_count = b->tx_reclaim_count;
  return true;
}

void os_usb_net_host_set_ifup(const os_device_desc *dev, bool up)
{
  struct os_usb_net_port *port = host_port_from_dev(dev);

  if (port != NULL)
    {
      os_usb_net_core_set_ifup(port, up);
      if (!up)
        {
          host_reclaim_port(port);
        }
    }
}

#else

os_result os_usb_net_bridge_register(struct os_usb_net_port *port)
{
  snprintf(port->netif_name, sizeof(port->netif_name), "%s0",
           port->config.netif_prefix);
  port->netdev_registered = false;
  return OS_RESULT_OK;
}

void os_usb_net_bridge_unregister(struct os_usb_net_port *port)
{
  port->netdev_registered = false;
  port->netif_name[0] = '\0';
}

void os_usb_net_bridge_carrier(struct os_usb_net_port *port, bool up)
{
  (void)port;
  (void)up;
}

void os_usb_net_bridge_rxready(struct os_usb_net_port *port)
{
  (void)port;
}

void os_usb_net_bridge_txdone(struct os_usb_net_port *port)
{
  (void)port;
}

#endif
