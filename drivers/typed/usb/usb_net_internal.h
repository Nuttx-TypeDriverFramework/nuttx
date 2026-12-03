#ifndef __DRIVERS_TYPED_USB_USB_NET_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_NET_INTERNAL_H

#include <nuttx/typed/backend/usb_net_storage.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_USB_NET_ETH_MIN_LEN     14u
#define OS_USB_NET_ETH_MAX_LEN     1514u
#define OS_USB_NET_ETH_MTU         1500u
#define OS_USB_NET_NTB_MIN_BYTES   2048u
#define OS_USB_NET_NTB_HDR_TOTAL   28u  /* NTH16 (12B) + NDP16 (16B) */

/* Core NCM engine hooks invoked by usb_net_netdev.c */

os_result os_usb_net_core_tx_begin(struct os_usb_net_port *port,
                                   uint32_t frame_len,
                                   uint8_t **out_frame_dst,
                                   uint32_t *out_conn_gen,
                                   uint16_t *out_mps,
                                   uint32_t *out_max_in);

os_result os_usb_net_core_tx_commit(struct os_usb_net_port *port,
                                    uint32_t frame_len,
                                    uint32_t conn_gen,
                                    uint16_t mps,
                                    uint32_t max_in);

void os_usb_net_core_tx_abort_begin(struct os_usb_net_port *port,
                                    uint32_t conn_gen);

bool os_usb_net_core_rx_peek(struct os_usb_net_port *port,
                             const uint8_t **out_frame,
                             uint16_t *out_len,
                             uint32_t *out_conn_gen);

void os_usb_net_core_rx_consume(struct os_usb_net_port *port,
                                uint32_t conn_gen,
                                bool delivered);

void os_usb_net_core_set_ifup(struct os_usb_net_port *port, bool up);

/* Bridge hooks invoked by usb_net.c -> usb_net_netdev.c */

os_result os_usb_net_bridge_register(struct os_usb_net_port *port);
void os_usb_net_bridge_unregister(struct os_usb_net_port *port);
void os_usb_net_bridge_carrier(struct os_usb_net_port *port, bool up);
void os_usb_net_bridge_rxready(struct os_usb_net_port *port);
void os_usb_net_bridge_txdone(struct os_usb_net_port *port);

#ifdef OS_USB_NET_HOST_TEST
/* Host unit-test netdev harness (exercises real usb_net_netdev.c transmit/
 * -EBUSY/txdone/receive/carrier paths under Clang + ASan without upstream
 * NuttX networking stack).
 */
typedef struct os_usb_net_host_pkt
{
  uint8_t  data[1600];
  uint32_t len;
  bool     freed;
} os_usb_net_host_pkt;

typedef struct os_usb_net_host_bridge_stats
{
  bool     registered;
  bool     carrier_on;
  bool     tx_inflight;
  bool     tx_reclaim_ready;
  int      tx_quota;
  char     ifname[16];
  uint8_t  mac[6];
  uint32_t carrier_on_count;
  uint32_t carrier_off_count;
  uint32_t rxready_count;
  uint32_t txdone_count;
  uint32_t tx_pkt_freed_count;
  uint32_t tx_reclaim_count;
} os_usb_net_host_bridge_stats;

int os_usb_net_host_transmit(const os_device_desc *dev,
                             os_usb_net_host_pkt *pkt);
void os_usb_net_host_reclaim(const os_device_desc *dev);
bool os_usb_net_host_receive(const os_device_desc *dev,
                             os_usb_net_host_pkt *out_pkt);
void os_usb_net_host_fail_next_rx_alloc(const os_device_desc *dev,
                                        uint32_t count);
bool os_usb_net_host_get_bridge_stats(const os_device_desc *dev,
                                      os_usb_net_host_bridge_stats *out);
void os_usb_net_host_set_ifup(const os_device_desc *dev, bool up);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __DRIVERS_TYPED_USB_USB_NET_INTERNAL_H */
