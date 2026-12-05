#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_NETDEV_BRIDGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_NETDEV_BRIDGE_H

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS
#  define CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS 16
#endif

#define OS_NETDEV_BRIDGE_MAX_TX_SLOTS ((uint32_t)CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS)

typedef struct os_netdev_bridge os_netdev_bridge;

typedef struct os_netdev_bridge_ops
{
  os_result (*ifup)(os_netdev_bridge *bridge);
  void      (*ifdown)(os_netdev_bridge *bridge);
  os_result (*tx_begin)(os_netdev_bridge *bridge, uint32_t frame_len,
                        uint8_t **out_dst, uint32_t *out_token);
  os_result (*tx_commit)(os_netdev_bridge *bridge, uint32_t frame_len,
                         uint32_t token);
  void      (*tx_abort)(os_netdev_bridge *bridge, uint32_t token);
  uint32_t  (*tx_reclaim_poll)(os_netdev_bridge *bridge); /* Returns newly completed TX frame count (optional, NULL = txdone only) */
  bool      (*rx_peek)(os_netdev_bridge *bridge, const uint8_t **out_frame,
                       uint16_t *out_len, uint32_t *out_token);
  void      (*rx_consume)(os_netdev_bridge *bridge, uint32_t token, bool delivered);
#ifdef CONFIG_NET_MCASTGROUP
  os_result (*addmac)(os_netdev_bridge *bridge, const uint8_t mac[6]);
  os_result (*rmmac)(os_netdev_bridge *bridge, const uint8_t mac[6]);
#endif
} os_netdev_bridge_ops;

typedef struct os_netdev_bridge_config
{
  const char *ifname_prefix;
  uint8_t     mac[6];
  uint8_t     tx_quota;      /* 1..16 (USB_NET=1, ETH=4) */
  uint8_t     rx_quota;      /* 1..16 (USB_NET=4, ETH=8) */
  uint8_t     work_queue;    /* 0 = HPWORK, 1 = LPWORK */
  uint8_t     err_domain;    /* OS_DOMAIN_NET or OS_DOMAIN_USB */
} os_netdev_bridge_config;

struct os_netdev_bridge
{
  const os_netdev_bridge_ops *ops;
  char                        ifname[16];
  bool                        registered;
  _Alignas(8) uint64_t        priv_storage[104u + OS_NETDEV_BRIDGE_MAX_TX_SLOTS]; /* _Static_assert verified */
};

os_result os_netdev_bridge_register(os_netdev_bridge *bridge,
                                    const os_netdev_bridge_ops *ops,
                                    const os_netdev_bridge_config *cfg);
void      os_netdev_bridge_unregister(os_netdev_bridge *bridge);
void      os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up);
void      os_netdev_bridge_rxready(os_netdev_bridge *bridge);
void      os_netdev_bridge_txdone(os_netdev_bridge *bridge);
void      os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count);

#ifdef OS_NETDEV_BRIDGE_HOST_TEST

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

#endif /* OS_NETDEV_BRIDGE_HOST_TEST */

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_NETDEV_BRIDGE_H */
