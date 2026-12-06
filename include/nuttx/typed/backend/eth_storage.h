#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ETH_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ETH_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/eth_storage.h> may only be included by generated firmware code or the kernel ETH family runtime."
#endif

#include <nuttx/typed/backend/eth.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_eth_dev
{
  const os_device_desc   *dev;
  os_eth_backend         *hw;
  os_phy_backend         *phy;
  os_eth_family_config_t  config;
  os_phy_info             phy_info;
  os_netdev_bridge        bridge;

  uint16_t                slot_index;
  uint16_t                generation;

  uint8_t                 mac[6];
  bool                    initialized;
  bool                    registered;
  bool                    phy_attached;
  bool                    open;
  bool                    closing;
  bool                    resetting;

  /* Dynamic link & interface state */
  bool                    ifup;
  bool                    link_up;
  bool                    full_duplex;
  uint16_t                speed_mbps;

  /* Pending peeked RX length for rx_bytes accounting on rx_consume */
  bool                    rx_pending_valid;
  uint16_t                rx_pending_len;
  uint32_t                rx_pending_token;

  /* Statistics */
  uint64_t                rx_frames;
  uint64_t                rx_bytes;
  uint64_t                tx_frames;
  uint64_t                tx_bytes;
  uint32_t                rx_drops;
  uint32_t                tx_errors;
  uint32_t                link_changes;

  /* Lifecycle & callback drain */
  uint32_t                active_ops;
  uint32_t                active_callbacks;
  uint32_t                quiesce_waiters;

  os_eth_listener        *listener;
  uint32_t                listener_mask;

  _Alignas(uint64_t) uint64_t sync_storage[32];
};

_Static_assert(sizeof(((struct os_eth_dev *)0)->sync_storage) ==
                 32u * sizeof(uint64_t),
               "os_eth_dev.sync_storage must be 256 bytes");
_Static_assert((offsetof(struct os_eth_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_eth_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ETH_STORAGE_H */
