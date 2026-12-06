#ifndef __DRIVERS_TYPED_NET_NETDEV_BRIDGE_TEST_H
#define __DRIVERS_TYPED_NET_NETDEV_BRIDGE_TEST_H

#ifdef OS_NETDEV_BRIDGE_HOST_TEST

#include <nuttx/typed/backend/eth.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_netdev_host_pkt
{
  uint8_t  data[1600];
  uint32_t len;
  bool     freed;
} os_netdev_host_pkt;

typedef struct os_netdev_host_bridge_stats
{
  bool     registered;
  bool     carrier_on;
  bool     ifup;
  uint32_t tx_inflight_count;
  uint32_t tx_reclaim_pending;
  int      tx_quota;
  uint8_t  tx_quota_max;
  uint8_t  rx_quota_max;
  uint8_t  work_queue;
  char     ifname[16];
  uint8_t  mac[6];
  uint32_t carrier_on_count;
  uint32_t carrier_off_count;
  uint32_t rxready_count;
  uint32_t txdone_count;
  uint32_t tx_pkt_freed_count;
  uint32_t tx_reclaim_count;
} os_netdev_host_bridge_stats;

int  os_netdev_bridge_host_ifup(os_netdev_bridge *bridge);
void os_netdev_bridge_host_ifdown(os_netdev_bridge *bridge);
int  os_netdev_bridge_host_transmit(os_netdev_bridge *bridge,
                                    os_netdev_host_pkt *pkt);
void os_netdev_bridge_host_reclaim(os_netdev_bridge *bridge);
bool os_netdev_bridge_host_receive(os_netdev_bridge *bridge,
                                   os_netdev_host_pkt *out_pkt);
void os_netdev_bridge_host_fail_next_rx_alloc(os_netdev_bridge *bridge,
                                              uint32_t count);
bool os_netdev_bridge_host_get_stats(os_netdev_bridge *bridge,
                                     os_netdev_host_bridge_stats *out);
#ifdef CONFIG_NET_MCASTGROUP
int  os_netdev_bridge_host_addmac(os_netdev_bridge *bridge,
                                  const uint8_t mac[6]);
int  os_netdev_bridge_host_rmmac(os_netdev_bridge *bridge,
                                 const uint8_t mac[6]);
#endif

void os_eth_host_poll_link_once(os_eth_dev *eth_dev);

#ifdef __cplusplus
}
#endif

#endif /* OS_NETDEV_BRIDGE_HOST_TEST */

#endif /* __DRIVERS_TYPED_NET_NETDEV_BRIDGE_TEST_H */
