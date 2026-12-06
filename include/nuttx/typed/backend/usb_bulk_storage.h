#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_BULK_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_BULK_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/usb_bulk_storage.h> may only be included by generated firmware code or the kernel USB_BULK family runtime."
#endif

#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_bulk.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_usb_bulk_hw_config
{
  uint8_t reserved;
} os_usb_bulk_hw_config;

OS_DRIVER_DECLARE(os_usb_bulk_driver, os_usb_bulk_hw_config);

typedef struct os_usb_bulk_family_config_t
{
  uint8_t *rx_buf;          /* CRefStorage: cache-line-aligned, max(hs_mps, cache_line) multiple */
  uint32_t rx_buf_bytes;
  uint8_t *tx_buf;          /* CRefStorage: cache-line-aligned */
  uint32_t tx_buf_bytes;
  uint16_t fs_mps;
  uint16_t hs_mps;
  uint8_t  first_interface;
  uint8_t  ep_bulk_in;
  uint8_t  ep_bulk_out;
} os_usb_bulk_family_config_t;

struct os_usb_bulk_port
{
  const os_device_desc        *dev;
  os_usb_dev_port             *parent;
  os_usb_function              fn;
  os_usb_bulk_family_config_t  config;

  uint16_t                     slot_index;
  uint16_t                     generation;
  uint16_t                     active_mps;

  bool                         initialized;
  bool                         registered;
  bool                         open;
  bool                         closing;
  bool                         resetting;
  bool                         configured;

  /* Packet-framed RX state (pre-armed for EV_RX_READY) */
  bool                         rx_in_progress;
  bool                         rx_armed;
  bool                         rx_pkt_ready;
  uint32_t                     rx_pkt_len;
  uint64_t                     rx_bytes;

  /* Packet-framed TX state */
  bool                         tx_in_progress;
  bool                         tx_ep_busy;
  bool                         tx_completed;
  bool                         tx_disconnected;
  uint32_t                     tx_last_xferred;
  uint64_t                     tx_bytes;

  /* Synchronization & lifecycle tracking */
  uint32_t                     conn_gen;
  uint32_t                     abort_seq;
  uint32_t                     active_ops;
  uint32_t                     rx_waiters;
  uint32_t                     tx_waiters;
  uint32_t                     callback_running;
  uint32_t                     quiesce_waiters;

  os_usb_bulk_listener        *listener;
  uint32_t                     listener_mask;

  _Alignas(uint64_t) uint64_t  sync_storage[24];
};

_Static_assert(sizeof(((struct os_usb_bulk_port *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_usb_bulk_port.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_usb_bulk_port, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_usb_bulk_port.sync_storage must be 8-byte aligned");

typedef struct os_usb_bulk_instance
{
  struct os_usb_bulk_port port;
} os_usb_bulk_instance;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_USB_BULK_STORAGE_H */
