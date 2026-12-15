#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ETH_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ETH_H

#include <nuttx/config.h>
#include <nuttx/typed/eth.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_eth_family_config_t
{
  const char  *netif_prefix;
  os_dtb_bytes mac;
  bool         has_mac;
  bool         rmii;
  uint16_t     mtu;
  uint8_t      tx_desc_count;
  uint8_t      rx_desc_count;
} os_eth_family_config_t;

typedef struct os_eth_dev os_eth_dev;
typedef struct os_eth_backend os_eth_backend;
typedef struct os_phy_backend os_phy_backend;

typedef struct os_phy_link_status
{
  bool     link_up;
  bool     full_duplex;
  uint16_t speed_mbps;
} os_phy_link_status;

typedef struct os_phy_info
{
  uint8_t  phy_addr;
  uint32_t phy_id;
  uint32_t poll_interval_ms;
} os_phy_info;

typedef struct os_phy_backend_ops
{
  os_result (*poll_link)(os_phy_backend *phy, os_phy_link_status *out_status);
  os_result (*shutdown)(os_phy_backend *phy);
} os_phy_backend_ops;

struct os_phy_backend
{
  const os_phy_backend_ops *ops;
};

/* All non-ISR backend callbacks and MDIO operations are serialized by the ETH
 * family mac_lock. Buffers returned by tx_begin() must remain valid across a
 * concurrent set_link() call until tx_commit() or tx_abort() completes.
 * SMP Backend IRQ-Quiesce Contract (see platform.h): thread-context ifdown()
 * and shutdown() MUST mask affected MAC/DMA interrupt source(s) and invoke
 * os_device_irq_synchronize_all(dev) before returning.
 */
typedef struct os_eth_backend_ops
{
  os_result (*ifup)(os_eth_backend *hw);
  void      (*ifdown)(os_eth_backend *hw);
  os_result (*set_link)(os_eth_backend *hw, const os_phy_link_status *status);
  os_result (*tx_begin)(os_eth_backend *hw, uint32_t frame_len,
                        uint8_t **out_dst, uint32_t *out_token);
  os_result (*tx_commit)(os_eth_backend *hw, uint32_t frame_len,
                         uint32_t token);
  void      (*tx_abort)(os_eth_backend *hw, uint32_t token);
  uint32_t  (*tx_reclaim_poll)(os_eth_backend *hw);
  bool      (*rx_peek)(os_eth_backend *hw, const uint8_t **out_frame,
                       uint16_t *out_len, uint32_t *out_token);
  void      (*rx_consume)(os_eth_backend *hw, uint32_t token, bool delivered);
  os_result (*mdio_read)(os_eth_backend *hw, uint8_t phy_addr,
                         uint8_t reg, uint16_t *out_val);
  os_result (*mdio_write)(os_eth_backend *hw, uint8_t phy_addr,
                          uint8_t reg, uint16_t val);
  os_result (*get_mac)(os_eth_backend *hw, uint8_t out_mac[6]);
#ifdef CONFIG_NET_MCASTGROUP
  os_result (*addmac)(os_eth_backend *hw, const uint8_t mac[6]);
  os_result (*rmmac)(os_eth_backend *hw, const uint8_t mac[6]);
#endif
  os_result (*shutdown)(os_eth_backend *hw);
} os_eth_backend_ops;

struct os_eth_backend
{
  const os_eth_backend_ops *ops;
  os_eth_dev               *owner;
};

os_result   os_eth_register_device(const os_device_desc *dev,
                                   os_eth_backend *hw);
os_eth_dev *os_eth_find_by_device(const os_device_desc *dev);
os_result   os_eth_mdio_read(os_eth_dev *eth_dev, uint8_t phy_addr,
                             uint8_t reg, uint16_t *out_val);
os_result   os_eth_mdio_write(os_eth_dev *eth_dev, uint8_t phy_addr,
                              uint8_t reg, uint16_t val);
os_result   os_eth_attach_phy(os_eth_dev *eth_dev,
                              os_phy_backend *phy,
                              const os_phy_info *info);
void        os_eth_family_reset(void);

void os_eth_backend_notify_rx(os_eth_dev *dev);
void os_eth_backend_notify_tx_done(os_eth_dev *dev, uint32_t completed_count);
void os_eth_backend_record_rx_drop(os_eth_dev *dev);
void os_eth_backend_record_tx_error(os_eth_dev *dev);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ETH_H */
