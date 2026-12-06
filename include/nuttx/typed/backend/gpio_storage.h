#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/gpio_storage.h> may only be included by generated firmware code or the kernel GPIO family runtime."
#endif

#include <nuttx/typed/backend/gpio.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_gpio_dev
{
  const os_device_desc    *dev;
  os_gpio_backend         *hw;
  os_gpio_family_config_t  config;
  os_gpio_listener        *listener;
  uint32_t                 listener_mask;
  uint32_t                 wait_mask;
  uint32_t                 hw_phys_edge_mask;
  uint32_t                 irq_cfg_seq;
  uint32_t                 edge_count;
  uint32_t                 event_seq;
  uint32_t                 abort_seq;
  uint32_t                 active_ops;
  uint32_t                 active_callbacks;
  uint32_t                 listener_drain_waiters;
  os_gpio_event            pending_wait_event;
  uint64_t                 last_debounce_ns;
  uint16_t                 slot_index;
  uint16_t                 generation;
  bool                     initialized;
  bool                     registered;
  bool                     open;
  bool                     closing;
  bool                     wait_busy;
  bool                     wait_event_ready;
  bool                     stable_phys_high;
  bool                     debounce_pending;
  bool                     has_last_debounce;
  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_gpio_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_gpio_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_gpio_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_gpio_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_STORAGE_H */
