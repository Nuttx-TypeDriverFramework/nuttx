#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/usb_dev_storage.h> may only be included by generated firmware code or the kernel USB_DEV family runtime."
#endif

#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/dma.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum os_usb_ep0_stage
{
  OS_USB_EP0_IDLE       = 0u,
  OS_USB_EP0_DATA_IN    = 1u,
  OS_USB_EP0_DATA_OUT   = 2u,
  OS_USB_EP0_STATUS_IN  = 3u,
  OS_USB_EP0_STATUS_OUT = 4u
} os_usb_ep0_stage;

struct os_usb_dev_port
{
  const os_device_desc *dev;
  os_usb_udc_backend *hw;
  os_usb_dev_family_config_t config;
  uint16_t slot_index;
  uint16_t generation;

  /* Device & connection state */
  os_usb_device_state state;
  os_usb_device_state pre_suspend_state;
  os_usb_speed speed;
  uint8_t configuration;
  uint8_t address;
  uint8_t i_serial_number;
  uint8_t function_count;
  bool initialized;
  bool registered;
  bool open;
  bool soft_connected;
  bool use_dma;
  bool remote_wakeup_enabled;
  bool self_powered;
  bool resetting;
  bool setup_dma_active;
  os_dma_mapping setup_dma_map;
  uintptr_t setup_dma_addr;

  /* Diagnostics & synchronization counters */
  uint32_t event_seq;
  uint32_t conn_generation;
  uint32_t reset_count;
  uint32_t ep0_setup_count;
  uint32_t ep0_stall_count;
  uint32_t callback_running;
  uint32_t unwatch_waiters;

  /* Composite functions and endpoint ownership / DMA mapping slots */
  os_usb_function *functions[OS_USB_DEV_MAX_FUNCTIONS];
  os_usb_function *ep_in_owner[OS_USB_DEV_MAX_ENDPOINTS];
  os_usb_function *ep_out_owner[OS_USB_DEV_MAX_ENDPOINTS];
  bool ep_in_open[OS_USB_DEV_MAX_ENDPOINTS];
  bool ep_out_open[OS_USB_DEV_MAX_ENDPOINTS];
  os_dma_mapping ep_in_dma[OS_USB_DEV_MAX_ENDPOINTS];
  os_dma_mapping ep_out_dma[OS_USB_DEV_MAX_ENDPOINTS];

  /* EP0 control transfer state machine */
  os_usb_ep0_stage ep0_stage;
  os_usb_setup_packet ep0_setup;
  const uint8_t *ep0_in_ptr;
  uint32_t ep0_in_rem;
  uint32_t ep0_in_sent;
  bool ep0_in_need_zlp;
  bool ep0_in_other_speed;
  uint32_t ep0_out_expected;
  uint32_t ep0_out_received;
  os_usb_function *ep0_out_fn;

  /* Dynamic UTF-16LE serial string descriptor override (2 + 32*2 = 66B) */
  _Alignas(4) uint8_t serial_desc[2u + OS_USB_DEV_MAX_SERIAL_LEN * 2u];
  uint8_t serial_desc_len;

  /* Private kernel synchronization primitives (spinlock, mutex, semaphores, lists) */
  _Alignas(uintptr_t) uintptr_t sync_storage[64];
};

typedef struct os_usb_dev_instance
{
  struct os_usb_dev_port port;
} os_usb_dev_instance;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_STORAGE_H */
