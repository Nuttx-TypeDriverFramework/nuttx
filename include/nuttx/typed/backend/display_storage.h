#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/display_storage.h> may only be included by generated firmware code or the kernel display family runtime."
#endif

#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/surface.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* By-value scanout mailbox slot pairing a snapshot of the surface descriptor
 * with its display-master-resolved hardware bus address. Storing the value
 * snapshot prevents dangling-pointer UAF when callers present stack-local
 * descriptors asynchronously.
 */
typedef struct os_display_scanout_slot
{
  os_surface surf;
  uintptr_t  dma_addr;
} os_display_scanout_slot;

struct os_display_dev
{
  const os_device_desc       *dev;
  os_display_backend         *hw;
  os_display_family_config_t  config;
  os_display_info             info;

  bool                        initialized;
  bool                        registered;
  bool                        faulted;

  os_display_power_state      power;
  uint32_t                    brightness_ppm;

  /* 3-slot hardware scanout mailbox (slot valid iff cpu addr != 0).
   * While power == OS_DISPLAY_POWER_OFF, fb_queued holds the optional
   * preloaded initial frame; while power != OFF, fb_queued holds the
   * latest ASYNC mailbox frame awaiting hardware shadow reload.
   * Active latched geometry/format is read directly from fb_front / fb_pending.
   */
  os_display_scanout_slot     fb_front;
  os_display_scanout_slot     fb_pending;
  os_display_scanout_slot     fb_queued;

  /* Deferred CRefNode handles opened in os_display_open() and closed in
   * os_display_close() (valid iff .v != 0u).
   */
  os_gpio                     reset_gpio;
  os_pwm                      bl_pwm;
  os_gpio                     bl_gpio;

  /* Sequences, counters, and lifecycle drain */
  uint64_t                    reload_seq;
  uint64_t                    vsync_seq;
  uint64_t                    frame_count;
  uint64_t                    vsync_count;
  uint32_t                    underrun_count;
  uint32_t                    tx_error_count;
  uint32_t                    present_drops;

  os_display_listener        *listener;
  uint32_t                    listener_mask;

  _Alignas(uint64_t) uint64_t sync_storage[32];
};

_Static_assert(sizeof(((struct os_display_dev *)0)->sync_storage) ==
                 32u * sizeof(uint64_t),
               "os_display_dev.sync_storage must be 256 bytes");
_Static_assert((offsetof(struct os_display_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_display_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_DISPLAY_STORAGE_H */
