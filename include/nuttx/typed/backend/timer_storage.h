#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/timer_storage.h> may only be included by generated firmware code or the kernel timer family runtime."
#endif

#include <nuttx/typed/backend/timer.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 256 B on 32-bit MCU, 320 B on 64-bit Host ASan (matches wdt_storage.h) */
#define OS_TIMER_SYNC_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 32u : 40u)

struct os_timer_dev
{
  const os_device_desc     *dev;
  os_timer_backend         *hw;
  os_timer_listener        *listener;
  os_timer_family_config_t  config;
  os_timer_info             info;
  os_timer_capture_sample   last_capture;
  os_timer_event            last_expire;
  uint64_t                  desired_period_ns;
  uint64_t                  actual_period_ns;
  uint64_t                  event_count;
  uint32_t                  listener_mask;
  uint32_t                  run_gen;
  uint32_t                  overflow_count;
  uint32_t                  overcapture_count;
  uint32_t                  error_count;
  uint32_t                  event_seq;
  uint32_t                  capture_seq;
  uint32_t                  cancel_count;
  uint32_t                  timeout_count;
  uint32_t                  consumed_capture_seq;
  uint32_t                  pending_expire_count;
  os_timer_mode             active_mode;
  bool                      initialized;
  bool                      registered;
  bool                      running;
  bool                      resetting;
  _Alignas(uint64_t) uint64_t sync_storage[OS_TIMER_SYNC_STORAGE_WORDS];
};

_Static_assert((offsetof(struct os_timer_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_timer_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_TIMER_STORAGE_H */
