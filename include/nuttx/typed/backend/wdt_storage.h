#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_WDT_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_WDT_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/wdt_storage.h> may only be included by generated firmware code or the kernel wdt family runtime."
#endif

#include <nuttx/typed/backend/wdt.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_WDT_SYNC_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 32u : 40u)

struct os_wdt_dev
{
  const os_device_desc       *dev;
  os_wdt_backend             *hw;
  os_wdt_pretimeout_listener *listener;
  uint64_t                    last_feed_us;
  uint64_t                    feed_count;
  os_wdt_info                 info;
  os_wdt_family_config_t      config;
  uint32_t                    actual_timeout_us;
  uint32_t                    actual_window_min_us;
  uint32_t                    actual_pretimeout_us;
  uint32_t                    pretimeout_count;
  bool                        initialized;
  bool                        registered;
  bool                        running;
  bool                        hw_powered;
  bool                        reconfiguring;
  bool                        resetting;
  _Alignas(uint64_t) uint64_t sync_storage[OS_WDT_SYNC_STORAGE_WORDS];
};

typedef struct os_wdt_dev os_wdt_dev;

_Static_assert((offsetof(struct os_wdt_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_wdt_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_WDT_STORAGE_H */
