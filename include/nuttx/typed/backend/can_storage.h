#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CAN_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CAN_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/can_storage.h> may only be included by generated firmware code or the kernel CAN family runtime."
#endif

#include <nuttx/typed/backend/can.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_can_dev
{
  const os_device_desc   *dev;
  os_can_backend         *hw;
  os_can_family_config_t  config;
  os_can_frame           *rx_ring;
  uint32_t                rx_ring_frames;
  uint32_t                rx_head;
  uint32_t                rx_tail;
  uint32_t                rx_count;
  uint16_t                slot_index;
  uint16_t                generation;
  uint64_t                rx_frames;
  uint64_t                tx_frames;
  uint32_t                rx_hw_overrun_count;
  uint32_t                rx_sw_drop_count;
  uint32_t                tx_abort_count;
  uint32_t                error_warning_count;
  uint32_t                error_passive_count;
  uint32_t                bus_off_count;
  uint32_t                active_ops;
  uint32_t                active_callbacks;
  uint32_t                listener_drain_waiters;
  uint32_t                abort_seq;
  uint32_t                tx_space_seq;
  os_can_listener        *listener;
  uint32_t                listener_mask;
  os_can_mode             current_mode;
  bool                    bus_off;
  bool                    reader_busy;
  bool                    reader_waiting;
  bool                    tx_waiting;
  bool                    active;
  bool                    initialized;
  bool                    registered;
  bool                    open;
  bool                    closing;
  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_can_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_can_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_can_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_can_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_CAN_STORAGE_H */
