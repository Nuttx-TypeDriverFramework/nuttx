#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/usb_dev_storage.h> may only be included by generated firmware code or the kernel USB_DEV family runtime."
#endif

#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/dma.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Single authoritative monotonic lifecycle phase (zero-init == UNINIT) */

typedef enum os_usb_dev_phase
{
  OS_USB_DEV_PHASE_UNINIT    = 0u, /* Zero-initialized state; sync primitives uninit/destroyed */
  OS_USB_DEV_PHASE_STOPPED   = 1u, /* Registered and parked (clocks gated, no EP0 DMA) */
  OS_USB_DEV_PHASE_STARTING  = 2u, /* connect() in progress: clock -> EP0 DMA -> start */
  OS_USB_DEV_PHASE_CONNECTED = 3u, /* Online: ISR upcalls and non-EP0 transfers enabled */
  OS_USB_DEV_PHASE_STOPPING  = 4u, /* disconnect() in progress: IRQ off -> drain -> stop */
  OS_USB_DEV_PHASE_RESETTING = 5u  /* Terminal family_reset() drain until UNINIT */
} os_usb_dev_phase;

_Static_assert(OS_USB_DEV_PHASE_UNINIT == 0u,
               "OS_USB_DEV_PHASE_UNINIT must match zero-initialized bundle storage");
_Static_assert(sizeof(os_usb_dev_phase) == 1u ||
               sizeof(os_usb_dev_phase) == 2u ||
               sizeof(os_usb_dev_phase) == 4u,
               "os_usb_dev_phase must support lock-free __atomic ops");

typedef enum os_usb_ep0_stage
{
  OS_USB_EP0_IDLE       = 0u,
  OS_USB_EP0_DATA_IN    = 1u,
  OS_USB_EP0_DATA_OUT   = 2u,
  OS_USB_EP0_STATUS_IN  = 3u,
  OS_USB_EP0_STATUS_OUT = 4u
} os_usb_ep0_stage;

/* Cohesive non-EP0 endpoint slot.
 * Invariant: owner != NULL <=> hw_open == true.
 */
typedef struct os_usb_ep_slot
{
  os_usb_function *owner;
  os_dma_mapping   dma;
  bool             hw_open;
  bool             xfer_active;
  uint8_t          aborting;
  uint32_t         xfer_len;
  uint32_t         open_gen;
  uint32_t         halt_seq;
} os_usb_ep_slot;

struct os_usb_dev_port
{
  const os_device_desc      *dev;
  os_usb_udc_backend        *hw;
  os_usb_dev_family_config_t config;

  /* USB 2.0 device state */
  os_usb_device_state        pre_suspend_state;
  uint8_t                    configuration;
  uint8_t                    address;
  uint8_t                    i_serial_number;
  uint8_t                    function_count;
  bool                       use_dma;
  bool                       remote_wakeup_enabled;
  bool                       self_powered;
  uint8_t                    pending_address;
  bool                       has_pending_address;

  /* Connection-scoped persistent DMA mappings (bound once in connect()) */
  os_dma_mapping             setup_dma_map;
  os_dma_mapping             ep0_dma_map;
  uintptr_t                  setup_dma_addr;
  uintptr_t                  ep0_dma_addr;

  /* EP0 epoch generation (read by usb_dev_bus_reset_common re-arm guard) */
  uint32_t                   ep0_gen;

  /* Diagnostic telemetry counters (read by get_state_info) */
  uint32_t                   event_seq;
  uint32_t                   reset_count;
  uint32_t                   ep0_setup_count;
  uint32_t                   ep0_stall_count;
  uint32_t                   ep_error_count;

  /* Composite functions & unified endpoint slots (index 0 unused; EP0 dedicated) */
  os_usb_function           *functions[OS_USB_DEV_MAX_FUNCTIONS];
  os_usb_ep_slot             ep_in[OS_USB_DEV_MAX_ENDPOINTS];
  os_usb_ep_slot             ep_out[OS_USB_DEV_MAX_ENDPOINTS];

  /* EP0 control transfer state machine (guarded by priv->lock) */
  os_usb_ep0_stage           ep0_stage;
  os_usb_setup_packet        ep0_setup;
  const uint8_t             *ep0_in_ptr;
  uint32_t                   ep0_in_rem;
  uint32_t                   ep0_out_expected;
  uint32_t                   ep0_out_received;
  os_usb_function           *ep0_out_fn;
  bool                       ep0_in_need_zlp;
  bool                       ep0_in_other_speed;
  bool                       ep0_setup_armed;

  /* Dynamic UTF-16LE serial string descriptor override */
  _Alignas(4) uint8_t        serial_desc[2u + OS_USB_DEV_MAX_SERIAL_LEN * 2u];
  uint8_t                    serial_desc_len;

  /* Preserved across reset; always accessed via __atomic helpers */
  os_usb_dev_phase           phase;
  os_usb_device_state        state;
  os_usb_speed               speed;

  /* Opaque kernel synchronization storage (size/align checked by _Static_assert) */
  _Alignas(uint64_t) uint64_t sync_storage[32];
};

_Static_assert(offsetof(struct os_usb_dev_port, phase) <
                 offsetof(struct os_usb_dev_port, state) &&
               offsetof(struct os_usb_dev_port, state) <
                 offsetof(struct os_usb_dev_port, speed) &&
               offsetof(struct os_usb_dev_port, speed) <
                 offsetof(struct os_usb_dev_port, sync_storage),
               "os_usb_dev_port atomic tail fields must precede sync_storage");
_Static_assert(sizeof(((struct os_usb_dev_port *)0)->sync_storage) ==
                 32u * sizeof(uint64_t),
               "os_usb_dev_port.sync_storage must be 256 bytes");
_Static_assert((offsetof(struct os_usb_dev_port, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_usb_dev_port.sync_storage must be 8-byte aligned");

typedef struct os_usb_dev_instance
{
  struct os_usb_dev_port port;
} os_usb_dev_instance;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_STORAGE_H */
