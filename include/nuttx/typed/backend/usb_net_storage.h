#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_NET_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_NET_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/usb_net_storage.h> may only be included by generated firmware code or the kernel USB_NET family runtime."
#endif

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <nuttx/typed/backend/netdev_bridge.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_net.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CONFIG_OS_USB_NET_MAX_RX_DATAGRAMS
#  define CONFIG_OS_USB_NET_MAX_RX_DATAGRAMS 16
#endif

#define OS_USB_NET_MAX_RX_DATAGRAMS ((uint32_t)CONFIG_OS_USB_NET_MAX_RX_DATAGRAMS)

typedef struct os_usb_net_hw_config
{
  uint8_t reserved;
} os_usb_net_hw_config;

OS_DRIVER_DECLARE(os_usb_net_driver, os_usb_net_hw_config);

typedef struct os_usb_net_family_config_t
{
  const char  *netif_prefix;     /* 1..10 ASCII letters [A-Za-z], e.g. "usb" */
  os_dtb_bytes mac;              /* CBytes (MaxBytes=6), locally administered unicast */
  uint8_t     *ntb_rx_buf;       /* CRefStorage: cache-line-aligned, >= AlignUp(ntb_out_max_bytes, max_mps) */
  uint32_t     ntb_rx_bytes;
  uint8_t     *ntb_tx_buf;       /* CRefStorage: cache-line-aligned, >= AlignUp(ntb_in_max_bytes, max_mps) */
  uint32_t     ntb_tx_bytes;
  uint8_t     *notify_buf;       /* CRefStorage: cache-line-aligned, >= cache_line for Interrupt IN notifications */
  uint32_t     notify_buf_bytes;
  uint32_t     ntb_in_max_bytes;
  uint32_t     ntb_out_max_bytes;
  uint16_t     fs_mps;
  uint16_t     hs_mps;
  uint8_t      first_interface;
  uint8_t      interface_count;  /* always 2 (Comm IF + Data IF Alt 0/1) */
  uint8_t      ep_int_in;
  uint8_t      ep_bulk_in;
  uint8_t      ep_bulk_out;
} os_usb_net_family_config_t;

typedef struct os_usb_net_rx_dgram
{
  uint16_t offset;
  uint16_t length;
} os_usb_net_rx_dgram;

struct os_usb_net_port
{
  const os_device_desc       *dev;
  os_usb_dev_port            *parent;
  os_usb_function             fn;
  os_usb_net_family_config_t  config;

  uint16_t                    slot_index;
  uint16_t                    generation;
  uint16_t                    active_mps;
  os_usb_speed                speed;

  bool                        initialized;
  bool                        registered;
  bool                        open;
  bool                        closing;
  bool                        resetting;
  bool                        configured;
  bool                        link_up;
  bool                        netdev_registered;
  bool                        if_up;

  uint8_t                     data_alt;
  uint8_t                     notify_stage;
  uint16_t                    tx_seq;
  uint16_t                    packet_filter;
  uint32_t                    active_ntb_in_max;

  uint8_t                     mac[6];

  /* Bulk TX state */
  bool                        tx_busy;
  bool                        tx_need_zlp;
  uint16_t                    tx_pending_mps;
  uint32_t                    tx_pending_max_in;
  uint32_t                    tx_frame_bytes;

  /* Bulk RX NTB assembly & parsed datagrams */
  bool                        rx_armed;
  uint8_t                     rx_dgram_head;
  uint8_t                     rx_dgram_count;
  uint32_t                    rx_accum_len;
  uint32_t                    rx_expected_len;
  os_usb_net_rx_dgram         rx_dgrams[OS_USB_NET_MAX_RX_DATAGRAMS];

  /* Statistics */
  uint64_t                    rx_frames;
  uint64_t                    rx_bytes;
  uint64_t                    tx_frames;
  uint64_t                    tx_bytes;
  uint32_t                    rx_ntb_count;
  uint32_t                    tx_ntb_count;
  uint32_t                    rx_malformed_ntb;
  uint32_t                    rx_dropped_frames;
  uint32_t                    tx_dropped_frames;
  uint32_t                    tx_busy_count;
  uint32_t                    link_changes;

  /* Lifecycle & callback synchronization */
  uint32_t                    conn_gen;
  uint32_t                    active_ops;
  uint32_t                    callback_running;
  uint32_t                    quiesce_waiters;

  os_usb_net_listener        *listener;
  uint32_t                    listener_mask;

  os_netdev_bridge            bridge;
  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_usb_net_port *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_usb_net_port.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_usb_net_port, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_usb_net_port.sync_storage must be 8-byte aligned");

typedef struct os_usb_net_instance
{
  struct os_usb_net_port port;
} os_usb_net_instance;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_USB_NET_STORAGE_H */
