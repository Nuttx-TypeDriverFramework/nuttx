#ifndef __NETDEV_BRIDGE_HOST_INCLUDE_NUTTX_NET_NETDEV_LOWERHALF_H
#define __NETDEV_BRIDGE_HOST_INCLUDE_NUTTX_NET_NETDEV_LOWERHALF_H

#include <net/if.h>
#include <nuttx/compiler.h>
#include <stdbool.h>
#include <stdint.h>

#ifndef OK
#  define OK 0
#endif

#ifndef ETH_HDRLEN
#  define ETH_HDRLEN 14u
#endif

#ifndef CONFIG_NET_ETH_PKTSIZE
#  define CONFIG_NET_ETH_PKTSIZE 1514u
#endif

#define NET_LL_ETHERNET 1
#define NETDEV_RX_WORK  1
#define NETPKT_TX       0
#define NETPKT_RX       1

static inline void atomic_set(volatile int *addr, int val)
{
  __atomic_store_n(addr, val, __ATOMIC_RELEASE);
}

struct net_driver_s
{
  char     d_ifname[IFNAMSIZ];
  uint16_t d_pktsize;
  uint16_t d_flags;
  union
  {
    struct
    {
      uint8_t ether_addr_octet[6];
    } ether;
  } d_mac;
  int (*d_ifdown)(FAR struct net_driver_s *dev);
};

typedef struct netpkt_s
{
  uint8_t      data[1600];
  unsigned int len;
  bool         freed;
} netpkt_t;

struct netdev_lowerhalf_s;

struct netdev_ops_s
{
  int (*ifup)(FAR struct netdev_lowerhalf_s *dev);
  int (*ifdown)(FAR struct netdev_lowerhalf_s *dev);
  int (*transmit)(FAR struct netdev_lowerhalf_s *dev, FAR netpkt_t *pkt);
  FAR netpkt_t *(*receive)(FAR struct netdev_lowerhalf_s *dev);
#ifdef CONFIG_NET_MCASTGROUP
  int (*addmac)(FAR struct netdev_lowerhalf_s *dev, FAR const uint8_t *mac);
  int (*rmmac)(FAR struct netdev_lowerhalf_s *dev, FAR const uint8_t *mac);
#endif
  void (*reclaim)(FAR struct netdev_lowerhalf_s *dev);
};

struct netdev_lowerhalf_s
{
  FAR const struct netdev_ops_s *ops;
  int                            quota[2];
  int                            rxtype;
  int                            priority;
  struct net_driver_s            netdev;
};

int netdev_lower_register(FAR struct netdev_lowerhalf_s *dev, int lltype);
int netdev_lower_unregister(FAR struct netdev_lowerhalf_s *dev);
void netdev_lower_carrier_on(FAR struct netdev_lowerhalf_s *dev);
void netdev_lower_carrier_off(FAR struct netdev_lowerhalf_s *dev);
void netdev_lower_rxready(FAR struct netdev_lowerhalf_s *dev);
void netdev_lower_txdone(FAR struct netdev_lowerhalf_s *dev);
int netdev_ifdown(FAR struct net_driver_s *dev);

FAR netpkt_t *netpkt_alloc(FAR struct netdev_lowerhalf_s *dev, int type);
void netpkt_free(FAR struct netdev_lowerhalf_s *dev, FAR netpkt_t *pkt,
                 int type);
unsigned int netpkt_getdatalen(FAR struct netdev_lowerhalf_s *dev,
                               FAR netpkt_t *pkt);
int netpkt_copyout(FAR struct netdev_lowerhalf_s *dev, FAR uint8_t *dest,
                   FAR const netpkt_t *src, unsigned int len,
                   unsigned int offset);
int netpkt_copyin(FAR struct netdev_lowerhalf_s *dev, FAR netpkt_t *dest,
                  FAR const uint8_t *src, unsigned int len,
                  unsigned int offset);

#endif /* __NETDEV_BRIDGE_HOST_INCLUDE_NUTTX_NET_NETDEV_LOWERHALF_H */
