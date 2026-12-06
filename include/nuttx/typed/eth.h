#ifndef __INCLUDE_NUTTX_TYPED_ETH_H
#define __INCLUDE_NUTTX_TYPED_ETH_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_eth
{
  uint32_t v;
} os_eth;

_Static_assert(sizeof(os_eth) == 4u, "os_eth handle must be 4 bytes");
#define OS_ETH_INVALID ((os_eth){ 0u })

typedef struct os_eth_alias
{
  const char *name;
  bool        optional;
} os_eth_alias;

typedef enum os_eth_event_mask
{
  OS_ETH_EV_LINK_UP   = 1u << 0,
  OS_ETH_EV_LINK_DOWN = 1u << 1
} os_eth_event_mask;

#define OS_ETH_EV_ALL (OS_ETH_EV_LINK_UP | OS_ETH_EV_LINK_DOWN)

typedef struct os_eth_listener
{
  void (*on_event)(struct os_eth_listener *self, uint32_t events);
} os_eth_listener;

/* Static interface and hardware configuration snapshot */

typedef struct os_eth_info
{
  char     ifname[16];
  uint8_t  mac[6];
  uint8_t  phy_addr;
  bool     rmii;
  uint32_t phy_id;         /* (PHYID1 << 16) | PHYID2 */
  uint16_t mtu;
  uint8_t  tx_desc_count;
  uint8_t  rx_desc_count;
} os_eth_info;

/* Dynamic link status and traffic counters */

typedef struct os_eth_state
{
  bool     ifup;
  bool     link_up;
  bool     full_duplex;
  uint16_t speed_mbps;     /* 0 / 10 / 100 / 1000 */
  uint64_t rx_frames;
  uint64_t rx_bytes;
  uint64_t tx_frames;
  uint64_t tx_bytes;
  uint32_t rx_drops;
  uint32_t tx_errors;
  uint32_t link_changes;
} os_eth_state;

/* Lifecycle (observational/control handle; does not affect netdev traffic) */

os_result os_eth_open(const os_eth_alias *alias, os_eth *out);
os_result os_eth_open_path(const char *path, os_eth *out);
os_result os_eth_open_device(const struct os_device_desc *dev, os_eth *out);
os_result os_eth_close(os_eth eth, os_deadline deadline);

/* Queries, event listener, and bounded MDIO diagnostics */

os_result os_eth_get_info(os_eth eth, os_eth_info *out);
os_result os_eth_get_state(os_eth eth, os_eth_state *out);
os_result os_eth_set_listener(os_eth eth,
                              os_eth_listener *listener,
                              uint32_t event_mask);
os_result os_eth_phy_read(os_eth eth, uint8_t reg, uint16_t *out_val);
os_result os_eth_phy_write(os_eth eth, uint8_t reg, uint16_t val);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_ETH_H */
