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

OS_DRIVER_DECLARE_NO_CONFIG(os_usb_bulk_driver);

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
  os_usb_dev_port             *parent;
  os_usb_function              fn;
  os_usb_bulk_family_config_t  config;

  uint16_t                     active_mps;

  bool                         configured;

  /* Packet-framed RX state (pre-armed for EV_RX_READY) */
  bool                         rx_armed;
  bool                         rx_pkt_ready;
  uint32_t                     rx_pkt_len;
  uint32_t                     rx_error_count;
  uint64_t                     rx_bytes;

  /* Packet-framed TX state */
  bool                         tx_ep_busy;
  bool                         tx_completed;
  bool                         tx_disconnected;
  os_result                    tx_status;
  uint64_t                     tx_bytes;

  /* Connection and endpoint open epochs */
  uint32_t                     conn_gen;
  uint32_t                     ep_in_gen;
  uint32_t                     ep_out_gen;

  os_usb_bulk_listener        *listener;
  uint32_t                     listener_mask;

  /* Preserved across reset: opaque kernel synchronization storage */
  _Alignas(uint64_t) uint64_t  sync_storage[sizeof(uintptr_t) == 4u ? 24u : 28u];
};

_Static_assert(sizeof(((struct os_usb_bulk_port *)0)->sync_storage) ==
                 (sizeof(uintptr_t) == 4u ? 24u : 28u) * sizeof(uint64_t),
               "os_usb_bulk_port.sync_storage size mismatch");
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
