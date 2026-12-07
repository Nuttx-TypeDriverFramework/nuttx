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

typedef enum os_display_slot_op
{
  OS_DISPLAY_SLOT_NONE    = 0u, /* No pending/queued update (or layer inactive in front) */
  OS_DISPLAY_SLOT_ENABLE  = 1u, /* Layer active / scheduled to enable or update with surf + attrs */
  OS_DISPLAY_SLOT_DISABLE = 2u  /* Layer scheduled to disable on next shadow reload */
} os_display_slot_op;

/* By-value per-layer mailbox slot pairing a snapshot of the surface descriptor
 * with its display-master-resolved hardware bus address and layer attributes.
 * Storing the value snapshot prevents dangling-pointer UAF when callers submit
 * stack-local descriptors asynchronously.
 */
typedef struct os_display_layer_slot
{
  os_surface            surf;             /* By-value surface snapshot */
  uintptr_t             dma_addr;         /* Resolved display-master bus address */
  os_rect               dst;              /* Resolved panel destination rect */
  uint32_t              color_key_rgb888; /* 24-bit 0x00RRGGBB */
  os_display_blend_mode blend;
  uint8_t               op;               /* os_display_slot_op */
  uint8_t               opacity;
  bool                  color_key_enable;
} os_display_layer_slot;

/* Per-layer 3-slot mailbox + thread-only op_lock scratch */
typedef struct os_display_layer_state
{
  os_display_layer_slot front;   /* Currently scanned by hardware (op == ENABLE or NONE) */
  os_display_layer_slot pending; /* Armed in hardware shadow regs awaiting reload completion */
  os_display_layer_slot queued;  /* Waiting in software mailbox (or OFF-state preload) */
  os_display_layer_slot stage;   /* Thread-only scratch strictly protected by priv->op_lock */
} os_display_layer_state;

/* Ensure merged boot allocation (layers[n] followed by submit_buf[n]) is naturally aligned */
_Static_assert((sizeof(os_display_layer_state) % _Alignof(os_display_layer_hw)) == 0u,
               "os_display_layer_state size must preserve os_display_layer_hw alignment");

struct os_display_dev
{
  const os_device_desc       *dev;
  os_display_backend         *hw;
  os_display_family_config_t  config;
  os_display_info             info;

  bool                        initialized;
  bool                        registered;
  bool                        faulted;
  bool                        pending_active; /* True iff hardware shadow-reload transaction is in flight */
  bool                        queued_active;  /* True iff >= 1 layer has queued.op != NONE */
  uint8_t                     layer_count;    /* == info.max_layers (1..OS_DISPLAY_MAX_LAYERS_ABI) */

  os_display_power_state      power;
  uint32_t                    brightness_ppm;

  /* Merged boot-time allocation via os_typed_zalloc() sized to layer_count:
   * - layers[0..layer_count-1]: per-layer 3-slot mailbox + op_lock stage
   * - submit_buf[0..layer_count-1]: tail of layers block, protected by
   *   session.lock (or op_lock while scanout is stopped in start_scanout)
   */
  os_display_layer_state     *layers;
  os_display_layer_hw        *submit_buf;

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
