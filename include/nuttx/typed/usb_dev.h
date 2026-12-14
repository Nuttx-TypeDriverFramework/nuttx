#ifndef __INCLUDE_NUTTX_TYPED_USB_DEV_H
#define __INCLUDE_NUTTX_TYPED_USB_DEV_H

#include <nuttx/typed/types.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_usb_dev
{
  uint32_t v;
} os_usb_dev;

_Static_assert(sizeof(os_usb_dev) == 4u,
               "os_usb_dev handle must be 4 bytes");

#define OS_USB_DEV_INVALID ((os_usb_dev){ 0u })

typedef struct os_usb_dev_alias
{
  const char *name;
  bool optional;
} os_usb_dev_alias;

typedef enum os_usb_dev_event_mask
{
  OS_USB_DEV_EV_CONNECTED    = 1u << 0,
  OS_USB_DEV_EV_RESET        = 1u << 1,
  OS_USB_DEV_EV_CONFIGURED   = 1u << 2,
  OS_USB_DEV_EV_DISCONNECTED = 1u << 3,
  OS_USB_DEV_EV_SUSPENDED    = 1u << 4,
  OS_USB_DEV_EV_RESUMED      = 1u << 5
} os_usb_dev_event_mask;

#define OS_USB_DEV_EV_ALL \
  (OS_USB_DEV_EV_CONNECTED | OS_USB_DEV_EV_RESET | \
   OS_USB_DEV_EV_CONFIGURED | OS_USB_DEV_EV_DISCONNECTED | \
   OS_USB_DEV_EV_SUSPENDED | OS_USB_DEV_EV_RESUMED)

/* Static USB device descriptor and controller capability snapshot */

typedef struct os_usb_dev_info
{
  uint16_t     vid;
  uint16_t     pid;
  uint16_t     bcd_device;
  uint16_t     ep0_mps;
  os_usb_speed max_speed;
  uint8_t      max_endpoints;
  uint8_t      num_functions;
  bool         self_powered;
  bool         remote_wakeup_capable;
  bool         dma_enabled;
} os_usb_dev_info;

typedef struct os_usb_dev_state_info
{
  os_usb_device_state state;
  os_usb_speed speed;
  bool soft_connected;
  uint8_t configuration;
  uint8_t function_count;
  uint32_t event_seq;
  uint32_t reset_count;
  uint32_t ep0_setup_count;
  uint32_t ep0_stall_count;
  uint32_t ep_error_count;
} os_usb_dev_state_info;

typedef struct os_usb_dev_listener
{
  /* Invoked strictly non-blocking and non-reentrant with respect to
   * os_usb_dev_{watch,unwatch,open,close,connect,disconnect}.
   */
  void (*on_event)(struct os_usb_dev_listener *self, uint32_t events);
  os_watcher_node node; /* Framework-managed; zero-init before watch */
} os_usb_dev_listener;

os_result os_usb_dev_open(const os_usb_dev_alias *alias, os_usb_dev *out);
os_result os_usb_dev_open_path(const char *path, os_usb_dev *out);
os_result os_usb_dev_open_device(const struct os_device_desc *dev,
                                 os_usb_dev *out);
os_result os_usb_dev_close(os_usb_dev dev, os_deadline deadline);

os_result os_usb_dev_get_info(os_usb_dev dev, os_usb_dev_info *out);

os_result os_usb_dev_connect(os_usb_dev dev);
os_result os_usb_dev_disconnect(os_usb_dev dev);

/* Override USB serial string descriptor while disconnected (otherwise OS_BUSY).
 * Pass NULL to restore the DTB DefaultSerial. Printable ASCII (0x20..0x7E),
 * 1..CONFIG_OS_USB_DEV_MAX_SERIAL_LEN bytes; invalid characters or length
 * return OS_INVALID_ARGUMENT.
 */
os_result os_usb_dev_set_serial_string(os_usb_dev dev,
                                       const char *ascii_serial);

os_result os_usb_dev_get_state(const os_usb_dev_alias *alias,
                               os_usb_dev_state_info *out);
os_result os_usb_dev_get_state_path(const char *path,
                                    os_usb_dev_state_info *out);
os_result os_usb_dev_get_state_device(const struct os_device_desc *dev,
                                      os_usb_dev_state_info *out);

os_result os_usb_dev_watch(const os_usb_dev_alias *alias,
                           os_usb_dev_listener *listener,
                           uint32_t event_mask,
                           os_usb_dev_state_info *out_initial);
os_result os_usb_dev_watch_path(const char *path,
                                os_usb_dev_listener *listener,
                                uint32_t event_mask,
                                os_usb_dev_state_info *out_initial);
os_result os_usb_dev_watch_device(const struct os_device_desc *dev,
                                  os_usb_dev_listener *listener,
                                  uint32_t event_mask,
                                  os_usb_dev_state_info *out_initial);
os_result os_usb_dev_unwatch(const os_usb_dev_alias *alias,
                             os_usb_dev_listener *listener);
os_result os_usb_dev_unwatch_path(const char *path,
                                  os_usb_dev_listener *listener);
os_result os_usb_dev_unwatch_device(const struct os_device_desc *dev,
                                    os_usb_dev_listener *listener);

os_result os_usb_dev_wait_event(const os_usb_dev_alias *alias,
                                uint32_t event_mask,
                                uint32_t *inout_seq,
                                os_deadline deadline,
                                uint32_t *out_events);
os_result os_usb_dev_wait_event_path(const char *path,
                                     uint32_t event_mask,
                                     uint32_t *inout_seq,
                                     os_deadline deadline,
                                     uint32_t *out_events);
os_result os_usb_dev_wait_event_device(const struct os_device_desc *dev,
                                       uint32_t event_mask,
                                       uint32_t *inout_seq,
                                       os_deadline deadline,
                                       uint32_t *out_events);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_USB_DEV_H */
