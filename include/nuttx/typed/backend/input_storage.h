#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_INPUT_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_INPUT_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/input_storage.h> may only be included by generated firmware code or the kernel input family runtime."
#endif

#include <nuttx/typed/backend/input.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_INPUT_SYNC_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 32u : 40u)

struct os_input_dev
{
  const os_device_desc    *dev;
  os_input_backend        *hw;
  os_input_family_config_t config;
  os_input_info            info;

  /* DTB-sliced static event ring (zero heap, 8-byte aligned) */
  os_input_event          *ring;
  uint32_t                 ring_cap;
  uint32_t                 ring_head;
  uint32_t                 ring_tail;
  uint32_t                 ring_count;

  /* Frame sequence & telemetry (guarded by priv->session.lock) */
  uint32_t                 frame_seq;
  uint64_t                 event_count;
  uint64_t                 frame_count;
  uint32_t                 overflow_count;
  uint32_t                 error_count;
  uint32_t                 recovery_count;

  /* Single-reader exclusion & intrusive listener bookkeeping */
  uint32_t                 listener_mask;
  os_input_listener       *listener;

  /* Canonical atomic multi-touch state (96 B; dense prefix [0..count-1], tail zeroed) */
  os_input_touch_snapshot  touch_snap;

  /* Mutable runtime flags (guarded by priv->session.lock) */
  uint8_t                  active_transform_flags;
  uint8_t                  power_state;
  bool                     reader_busy;
  bool                     reader_waiting;
  bool                     overflow_latched;
  bool                     initialized;
  bool                     registered;
  bool                     resetting;
  bool                     faulted;
  uint8_t                  reserved[3];

  /* Opaque kernel sync primitives:
   * os_typed_reg_node + os_typed_session + os_typed_listener_slot +
   * os_typed_pi_lock ctrl_lock + sem_t rx_sem
   * (256 B on 32-bit, 320 B on 64-bit — ample margin for LP64 NuttX PI sem_t)
   */
  _Alignas(uint64_t) uint64_t sync_storage[OS_INPUT_SYNC_STORAGE_WORDS];
};

_Static_assert(sizeof(((struct os_input_dev *)0)->sync_storage) ==
                 OS_INPUT_SYNC_STORAGE_WORDS * sizeof(uint64_t),
               "os_input_dev.sync_storage size mismatch");
_Static_assert((offsetof(struct os_input_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_input_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_INPUT_STORAGE_H */
