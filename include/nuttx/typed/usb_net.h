#ifndef __INCLUDE_NUTTX_TYPED_USB_NET_H
#define __INCLUDE_NUTTX_TYPED_USB_NET_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_usb_net
{
  uint32_t v;
} os_usb_net;

_Static_assert(sizeof(os_usb_net) == 4u,
               "os_usb_net handle must be 4 bytes");

#define OS_USB_NET_INVALID ((os_usb_net){ 0u })

typedef struct os_usb_net_alias
{
  const char *name;
  bool optional;
} os_usb_net_alias;

typedef enum os_usb_net_event_mask
{
  OS_USB_NET_EV_LINK_UP   = 1u << 0,
  OS_USB_NET_EV_LINK_DOWN = 1u << 1
} os_usb_net_event_mask;

#define OS_USB_NET_EV_ALL \
  (OS_USB_NET_EV_LINK_UP | OS_USB_NET_EV_LINK_DOWN)

/* Static interface and USB NCM configuration snapshot */

typedef struct os_usb_net_info
{
  char     ifname[16];
  uint8_t  mac[6];
  uint16_t mtu;
  uint32_t ntb_in_max_bytes;
  uint32_t ntb_out_max_bytes;
} os_usb_net_info;

/* Dynamic link status, negotiated transfer parameters, and traffic counters */

typedef struct os_usb_net_state
{
  bool     configured;
  bool     link_up;
  bool     netdev_registered;
  uint16_t active_mps;
  uint32_t active_ntb_in_max;
  uint64_t rx_frames;
  uint64_t rx_bytes;
  uint64_t tx_frames;
  uint64_t tx_bytes;
  uint32_t rx_ntb_count;
  uint32_t tx_ntb_count;
  uint32_t rx_malformed_ntb;
  uint32_t rx_dropped_frames;
  uint32_t tx_dropped_frames;
  uint32_t tx_busy_count;
  uint32_t link_changes;
} os_usb_net_state;

typedef struct os_usb_net_listener
{
  void (*on_event)(struct os_usb_net_listener *self, uint32_t events);
} os_usb_net_listener;

os_result os_usb_net_open(const os_usb_net_alias *alias, os_usb_net *out);
os_result os_usb_net_open_path(const char *path, os_usb_net *out);
os_result os_usb_net_open_device(const struct os_device_desc *dev,
                                 os_usb_net *out);
os_result os_usb_net_close(os_usb_net net, os_deadline deadline);

os_result os_usb_net_get_info(os_usb_net net, os_usb_net_info *out);
os_result os_usb_net_get_state(os_usb_net net, os_usb_net_state *out);
os_result os_usb_net_set_listener(os_usb_net net,
                                  os_usb_net_listener *listener,
                                  uint32_t event_mask);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_USB_NET_H */
