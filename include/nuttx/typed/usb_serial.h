#ifndef __INCLUDE_NUTTX_TYPED_USB_SERIAL_H
#define __INCLUDE_NUTTX_TYPED_USB_SERIAL_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_usb_serial
{
  uint32_t v;
} os_usb_serial;

_Static_assert(sizeof(os_usb_serial) == 4u,
               "os_usb_serial handle must be 4 bytes");

#define OS_USB_SERIAL_INVALID ((os_usb_serial){ 0u })

typedef struct os_usb_serial_alias
{
  const char *name;
  bool optional;
} os_usb_serial_alias;

typedef enum os_usb_serial_parity
{
  OS_USB_SERIAL_PARITY_NONE  = 0u,
  OS_USB_SERIAL_PARITY_ODD   = 1u,
  OS_USB_SERIAL_PARITY_EVEN  = 2u,
  OS_USB_SERIAL_PARITY_MARK  = 3u,
  OS_USB_SERIAL_PARITY_SPACE = 4u
} os_usb_serial_parity;

typedef struct os_usb_serial_line_coding
{
  uint32_t             baudrate;
  uint8_t              stop_bits; /* CDC bCharFormat: 0=1, 1=1.5, 2=2 */
  os_usb_serial_parity parity;
  uint8_t              data_bits; /* 5, 6, 7, 8 or 16 */
} os_usb_serial_line_coding;

typedef enum os_usb_serial_event_mask
{
  OS_USB_SERIAL_EV_RX_READY     = 1u << 0,
  OS_USB_SERIAL_EV_TX_DONE      = 1u << 1,
  OS_USB_SERIAL_EV_LINE_STATE   = 1u << 2,
  OS_USB_SERIAL_EV_LINE_CODING  = 1u << 3,
  OS_USB_SERIAL_EV_CONNECTED    = 1u << 4,
  OS_USB_SERIAL_EV_DISCONNECTED = 1u << 5,
  OS_USB_SERIAL_EV_ERROR        = 1u << 6
} os_usb_serial_event_mask;

#define OS_USB_SERIAL_EV_ALL \
  (OS_USB_SERIAL_EV_RX_READY | OS_USB_SERIAL_EV_TX_DONE | \
   OS_USB_SERIAL_EV_LINE_STATE | OS_USB_SERIAL_EV_LINE_CODING | \
   OS_USB_SERIAL_EV_CONNECTED | OS_USB_SERIAL_EV_DISCONNECTED | \
   OS_USB_SERIAL_EV_ERROR)

/* Static USB CDC-ACM endpoint and buffer configuration snapshot */

typedef struct os_usb_serial_info
{
  uint32_t rx_ring_bytes;
  uint32_t tx_buf_bytes;
  uint16_t max_packet_size;
  uint8_t  interface_number;
  uint8_t  in_ep;   /* Bulk IN bEndpointAddress (0x80 | ep_num) */
  uint8_t  out_ep;  /* Bulk OUT bEndpointAddress (ep_num) */
  uint8_t  int_ep;  /* Interrupt IN bEndpointAddress (0x80 | ep_num) */
  bool     require_dtr;
} os_usb_serial_info;

typedef struct os_usb_serial_state
{
  bool                      configured;
  bool                      dtr;
  bool                      rts;
  os_usb_serial_line_coding line;
  uint32_t                  rx_buffered;
  uint32_t                  rx_backpressure_count;
  uint32_t                  rx_error_count;
  uint64_t                  rx_bytes;
  uint64_t                  tx_bytes;
} os_usb_serial_state;

typedef struct os_usb_serial_listener
{
  void (*on_event)(struct os_usb_serial_listener *self, uint32_t events);
} os_usb_serial_listener;

os_result os_usb_serial_open(const os_usb_serial_alias *alias,
                             os_usb_serial *out);
os_result os_usb_serial_open_path(const char *path, os_usb_serial *out);
os_result os_usb_serial_open_device(const struct os_device_desc *dev,
                                    os_usb_serial *out);
os_result os_usb_serial_close(os_usb_serial ser, os_deadline deadline);

os_result os_usb_serial_read(os_usb_serial ser,
                             uint8_t *buf,
                             uint32_t cap,
                             os_deadline deadline,
                             uint32_t *out_read);
os_result os_usb_serial_write(os_usb_serial ser,
                              const uint8_t *buf,
                              uint32_t len,
                              os_deadline deadline,
                              uint32_t *out_written);
os_result os_usb_serial_drain(os_usb_serial ser, os_deadline deadline);
/* ISR-safe: wakes waiting threads and requests non-blocking Bulk IN abort. */
os_result os_usb_serial_abort(os_usb_serial ser);
os_result os_usb_serial_get_info(os_usb_serial ser,
                                 os_usb_serial_info *out);
os_result os_usb_serial_get_state(os_usb_serial ser,
                                  os_usb_serial_state *out);
os_result os_usb_serial_set_listener(os_usb_serial ser,
                                     os_usb_serial_listener *listener,
                                     uint32_t event_mask);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_USB_SERIAL_H */
