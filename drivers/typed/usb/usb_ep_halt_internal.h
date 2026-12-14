#ifndef __DRIVERS_TYPED_USB_USB_EP_HALT_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_EP_HALT_INTERNAL_H

#include <nuttx/typed/backend/usb_dev.h>
#include <stdbool.h>
#include <stdint.h>

uint32_t usb_dev_ep_halt_seq_acq(const os_usb_dev_port *port, uint8_t ep_addr);
void usb_dev_ep_bump_halt_seq(os_usb_dev_port *port, uint8_t ep_addr);
os_result usb_dev_ep_set_stall_if_seq(os_usb_dev_port *port,
                                      uint8_t ep_addr,
                                      uint32_t ep_gen,
                                      uint32_t expected_halt_seq);
os_result usb_dev_ep_abort_if_seq(os_usb_dev_port *port,
                                  uint8_t ep_addr,
                                  uint32_t ep_gen,
                                  uint32_t expected_halt_seq);
os_result usb_dev_ep_tx_if_seq(os_usb_dev_port *port,
                               uint8_t ep_in,
                               uint32_t ep_gen,
                               const uint8_t *buf,
                               uint32_t len,
                               uint32_t expected_halt_seq);
os_result usb_dev_ep_rx_if_seq(os_usb_dev_port *port,
                               uint8_t ep_out,
                               uint32_t ep_gen,
                               uint8_t *buf,
                               uint32_t max_len,
                               uint32_t expected_halt_seq);

#endif /* __DRIVERS_TYPED_USB_USB_EP_HALT_INTERNAL_H */
