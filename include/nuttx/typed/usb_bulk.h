#ifndef __INCLUDE_NUTTX_TYPED_USB_BULK_H
#define __INCLUDE_NUTTX_TYPED_USB_BULK_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_usb_bulk
{
  uint32_t v;
} os_usb_bulk;

_Static_assert(sizeof(os_usb_bulk) == 4u,
               "os_usb_bulk handle must be 4 bytes");

#define OS_USB_BULK_INVALID ((os_usb_bulk){ 0u })

typedef struct os_usb_bulk_alias
{
  const char *name;
  bool optional;
} os_usb_bulk_alias;

typedef enum os_usb_bulk_tx_flags
{
  OS_USB_BULK_TX_NONE     = 0u,
  OS_USB_BULK_TX_AUTO_ZLP = 1u << 0
} os_usb_bulk_tx_flags;

typedef enum os_usb_bulk_event_mask
{
  OS_USB_BULK_EV_RX_READY     = 1u << 0,
  OS_USB_BULK_EV_TX_DONE      = 1u << 1,
  OS_USB_BULK_EV_CONNECTED    = 1u << 2,
  OS_USB_BULK_EV_DISCONNECTED = 1u << 3,
  OS_USB_BULK_EV_ERROR        = 1u << 4
} os_usb_bulk_event_mask;

#define OS_USB_BULK_EV_ALL \
  (OS_USB_BULK_EV_RX_READY | OS_USB_BULK_EV_TX_DONE | \
   OS_USB_BULK_EV_CONNECTED | OS_USB_BULK_EV_DISCONNECTED | \
   OS_USB_BULK_EV_ERROR)

/* Static USB Vendor Bulk endpoint and buffer configuration snapshot */

typedef struct os_usb_bulk_info
{
  uint32_t rx_buf_bytes;
  uint32_t tx_buf_bytes;
  uint16_t max_packet_size;
  uint8_t  interface_number;
  uint8_t  in_ep;  /* Bulk IN bEndpointAddress (0x80 | ep_num) */
  uint8_t  out_ep; /* Bulk OUT bEndpointAddress (ep_num) */
} os_usb_bulk_info;

typedef struct os_usb_bulk_state
{
  bool     configured;
  bool     rx_packet_ready;
  uint16_t active_mps;
  uint32_t rx_packet_len;
  uint64_t rx_bytes;
  uint64_t tx_bytes;
  uint32_t rx_error_count;
} os_usb_bulk_state;

typedef struct os_usb_bulk_listener
{
  void (*on_event)(struct os_usb_bulk_listener *self, uint32_t events);
} os_usb_bulk_listener;

os_result os_usb_bulk_open(const os_usb_bulk_alias *alias, os_usb_bulk *out);
os_result os_usb_bulk_open_path(const char *path, os_usb_bulk *out);
os_result os_usb_bulk_open_device(const struct os_device_desc *dev,
                                  os_usb_bulk *out);
os_result os_usb_bulk_close(os_usb_bulk bulk, os_deadline deadline);

os_result os_usb_bulk_send_packet(os_usb_bulk bulk,
                                  const uint8_t *buf,
                                  uint32_t len,
                                  uint32_t flags,
                                  os_deadline deadline,
                                  uint32_t *out_sent);
os_result os_usb_bulk_recv_packet(os_usb_bulk bulk,
                                  uint8_t *buf,
                                  uint32_t cap,
                                  os_deadline deadline,
                                  uint32_t *out_len);
/* ISR-safe: wakes waiting threads and requests non-blocking Bulk IN abort. */
os_result os_usb_bulk_abort(os_usb_bulk bulk);
os_result os_usb_bulk_get_info(os_usb_bulk bulk, os_usb_bulk_info *out);
os_result os_usb_bulk_get_state(os_usb_bulk bulk, os_usb_bulk_state *out);
os_result os_usb_bulk_set_listener(os_usb_bulk bulk,
                                   os_usb_bulk_listener *listener,
                                   uint32_t event_mask);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_USB_BULK_H */
