#ifndef __DRIVERS_TYPED_USB_USB_NET_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_NET_INTERNAL_H

#include <nuttx/typed/backend/usb_net_storage.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_USB_NET_ETH_MIN_LEN       14u
#define OS_USB_NET_ETH_MAX_LEN       1514u
#define OS_USB_NET_ETH_MTU           1500u
#define OS_USB_NET_NTB_MIN_BYTES     2048u
#define OS_USB_NET_NTB_HDR_TOTAL     28u  /* NTH16 (12B) + NDP16 (16B) */
#define OS_USB_NET_NOTIFY_CONN_LEN   8u   /* NETWORK_CONNECTION (8B) */
#define OS_USB_NET_NOTIFY_SPEED_LEN  16u  /* CONNECTION_SPEED_CHANGE (16B) */
#define OS_USB_NET_NOTIFY_MAX_LEN    OS_USB_NET_NOTIFY_SPEED_LEN

#ifdef __cplusplus
}
#endif

#endif /* __DRIVERS_TYPED_USB_USB_NET_INTERNAL_H */
