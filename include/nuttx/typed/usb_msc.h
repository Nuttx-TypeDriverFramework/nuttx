#ifndef __INCLUDE_NUTTX_TYPED_USB_MSC_H
#define __INCLUDE_NUTTX_TYPED_USB_MSC_H

#include <nuttx/typed/block.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_usb_msc
{
  uint32_t v;
} os_usb_msc;

_Static_assert(sizeof(os_usb_msc) == 4u,
               "os_usb_msc handle must be 4 bytes");

#define OS_USB_MSC_INVALID ((os_usb_msc){ 0u })

typedef struct os_usb_msc_alias
{
  const char *name;
  bool optional;
} os_usb_msc_alias;

typedef enum os_usb_msc_event_mask
{
  OS_USB_MSC_EV_ATTACHED     = 1u << 0,
  OS_USB_MSC_EV_DETACHED     = 1u << 1,
  OS_USB_MSC_EV_EJECTED      = 1u << 2,
  OS_USB_MSC_EV_MEDIA_LOST   = 1u << 3,
  OS_USB_MSC_EV_DISCONNECTED = 1u << 4
} os_usb_msc_event_mask;

#define OS_USB_MSC_EV_ALL \
  (OS_USB_MSC_EV_ATTACHED | OS_USB_MSC_EV_DETACHED | \
   OS_USB_MSC_EV_EJECTED | OS_USB_MSC_EV_MEDIA_LOST | \
   OS_USB_MSC_EV_DISCONNECTED)

/* Static USB Mass Storage (BOT) endpoint, inquiry, and buffer snapshot */

typedef struct os_usb_msc_info
{
  uint32_t io_buf_bytes;
  uint32_t bot_buf_bytes;
  uint16_t max_packet_size;
  uint8_t  interface_number;
  uint8_t  in_ep;       /* Bulk IN bEndpointAddress (0x80 | ep_num) */
  uint8_t  out_ep;      /* Bulk OUT bEndpointAddress (ep_num) */
  uint8_t  lun_count;
  char     vendor[9];   /* NUL-terminated ASCII Inquiry Vendor (max 8 chars) */
  char     product[17]; /* NUL-terminated ASCII Inquiry Product (max 16 chars) */
  char     revision[5]; /* NUL-terminated ASCII Inquiry Revision (max 4 chars) */
} os_usb_msc_info;

typedef struct os_usb_msc_state
{
  bool     configured;
  bool     media_attached;
  bool     read_only;
  bool     host_ejected;
  bool     service_running;
  uint16_t active_mps;
  uint64_t sector_count;
  uint32_t sector_bytes;
  uint64_t read_sectors;
  uint64_t write_sectors;
  uint32_t cmd_count;
  uint32_t error_count;
  uint32_t reset_count;
} os_usb_msc_state;

typedef struct os_usb_msc_listener
{
  void (*on_event)(struct os_usb_msc_listener *self, uint32_t events);
} os_usb_msc_listener;

typedef struct os_usb_msc_service_config
{
  int      priority;    /* 0 -> CONFIG_OS_USB_MSC_DEFAULT_SVC_PRIO (120) */
  uint32_t stack_bytes; /* 0 -> CONFIG_OS_USB_MSC_DEFAULT_SVC_STACK (4096) */
} os_usb_msc_service_config;

os_result os_usb_msc_open(const os_usb_msc_alias *alias, os_usb_msc *out);
os_result os_usb_msc_open_path(const char *path, os_usb_msc *out);
os_result os_usb_msc_open_device(const struct os_device_desc *dev,
                                 os_usb_msc *out);
os_result os_usb_msc_close(os_usb_msc msc, os_deadline deadline);

os_result os_usb_msc_attach_media(os_usb_msc msc,
                                  const os_block_alias *block_alias,
                                  bool read_only);
os_result os_usb_msc_attach_media_path(os_usb_msc msc,
                                       const char *block_path,
                                       bool read_only);
os_result os_usb_msc_detach_media(os_usb_msc msc, os_deadline deadline);

os_result os_usb_msc_poll_step(os_usb_msc msc, os_deadline deadline);
/* ISR-safe: cancels pending BOT waits and aborts any active block I/O. */
os_result os_usb_msc_abort(os_usb_msc msc);

os_result os_usb_msc_service_start(os_usb_msc msc,
                                   const os_usb_msc_service_config *cfg);
os_result os_usb_msc_service_stop(os_usb_msc msc, os_deadline deadline);

os_result os_usb_msc_get_info(os_usb_msc msc, os_usb_msc_info *out);
os_result os_usb_msc_get_state(os_usb_msc msc, os_usb_msc_state *out);

os_result os_usb_msc_set_listener(os_usb_msc msc,
                                  os_usb_msc_listener *listener,
                                  uint32_t event_mask);

os_result os_usb_msc_wait_event(os_usb_msc msc,
                                uint32_t event_mask,
                                os_deadline deadline,
                                uint32_t *out_events);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_USB_MSC_H */
