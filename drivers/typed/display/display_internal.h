#ifndef __DRIVERS_TYPED_DISPLAY_DISPLAY_INTERNAL_H
#define __DRIVERS_TYPED_DISPLAY_DISPLAY_INTERNAL_H

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/compiler.h>
#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/backend/display_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/display.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/surface.h>
#include <string.h>

#ifndef CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS
#  define CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS 16u
#endif

typedef struct display_seq_waiter
{
  os_typed_waiter base;
  uint64_t        target_seq;
  uint64_t        reached_seq;
  uint16_t        result_code;
} display_seq_waiter;

typedef struct display_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       op_lock;
  os_typed_wait_queue    reload_waiters;
  os_typed_wait_queue    vsync_waiters;
  bool                   scanout_running;
} display_sync_priv;

typedef void (*display_on_event_fn)(os_display_listener *listener,
                                    uint32_t events);

typedef struct display_listener_snap
{
  os_display_listener *listener;
  display_on_event_fn  on_event;
  uint32_t             matched;
} display_listener_snap;

_Static_assert(offsetof(display_sync_priv, sync) == 0u,
               "display_sync_priv.sync must sit at offset 0");
_Static_assert(sizeof(display_sync_priv) <=
               sizeof(((struct os_display_dev *)0)->sync_storage),
               "os_display_dev.sync_storage too small for display_sync_priv");
_Static_assert(_Alignof(display_sync_priv) <= _Alignof(uint64_t),
               "os_display_dev.sync_storage alignment mismatch");
_Static_assert((size_t)OS_DISPLAY_MAX_LAYERS_ABI <=
                 (SIZE_MAX / sizeof(os_display_layer_state)),
               "os_display_layer_state allocation size overflow");
_Static_assert((size_t)OS_DISPLAY_MAX_LAYERS_ABI <=
                 (SIZE_MAX / sizeof(os_display_layer_hw)),
               "os_display_layer_hw allocation size overflow");
_Static_assert((size_t)OS_DISPLAY_MAX_LAYERS_ABI *
                   sizeof(os_display_layer_hw) <=
                 SIZE_MAX - ((size_t)OS_DISPLAY_MAX_LAYERS_ABI *
                             sizeof(os_display_layer_state)),
               "os_display merged layer allocation total overflow");

extern os_typed_registry g_display_reg;

static inline os_result disp_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_DISPLAY, 0u, 0u);
}

static inline os_result disp_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
}

static inline display_sync_priv *dev_priv(os_display_dev *d)
{
  return (display_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline const display_sync_priv *dev_priv_const(const os_display_dev *d)
{
  return (const display_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_display_dev *display_from_sync(os_typed_dev_sync *sync)
{
  display_sync_priv *priv = OS_CONTAINER_OF(sync, display_sync_priv, sync);
  return (os_display_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(os_display_dev, sync_storage));
}

static inline bool disp_is_ready_acq(const os_display_dev *d)
{
  return d != NULL &&
         os_typed_dev_is_ready_acq(&dev_priv_const(d)->sync.slot_state);
}

static inline bool disp_is_live_locked(const display_sync_priv *priv)
{
  return os_typed_dev_is_ready_acq(&priv->sync.slot_state) &&
         priv->sync.session.slot != 0u &&
         !os_typed_session_is_resetting_locked(&priv->sync.session);
}

static inline bool disp_scanout_active_locked(const os_display_dev *d,
                                              const display_sync_priv *priv)
{
  return priv->scanout_running || d->power != OS_DISPLAY_POWER_OFF;
}

static inline bool fb_is_display_eligible(const os_surface *fb)
{
  return fb != NULL &&
         (fb->flags & ~OS_SURFACE_VALID_FLAGS) == 0u &&
         (fb->flags & (OS_SURFACE_DEVICE_MANAGED | OS_SURFACE_EXTERNAL)) != 0u;
}

static inline bool fb_slot_valid(const os_display_layer_slot *slot)
{
  return slot->op == (uint8_t)OS_DISPLAY_SLOT_ENABLE &&
         os_surface_cpu_addr_uptr(&slot->surf) != 0u;
}

static inline void layer_slot_clear(os_display_layer_slot *slot)
{
  memset(slot, 0, sizeof(*slot));
}

static inline void display_release_active_op(os_display_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->sync.session);
}

/* Shared helpers in display_core.c */
void display_clear_all_stage_slots(os_display_dev *d);
void display_clear_all_queued_slots(os_display_dev *d);
void display_clear_all_pending_slots(os_display_dev *d);
void display_clear_all_runtime_slots(os_display_dev *d);
void display_recompute_queued_active(os_display_dev *d);
void display_slot_to_hw(uint8_t layer_index,
                        const os_display_layer_slot *slot,
                        os_display_layer_hw *out);
os_typed_pi_lock *display_get_op_lock(os_typed_dev_sync *sync);
os_result display_acquire_active_op(os_display handle,
                                    bool allow_isr,
                                    bool cancel_on_close,
                                    uint32_t *out_abort_seq,
                                    os_display_dev **out_dev);
void display_acquire_listener_locked(os_display_dev *d,
                                     uint32_t raw_ev,
                                     display_listener_snap *out_snap);
void display_invoke_listener(os_display_dev *d,
                             const display_listener_snap *snap);
os_typed_waiter *display_detach_seq_waiters_locked(os_typed_wait_queue *q,
                                                   bool wake_all,
                                                   uint64_t current_seq,
                                                   uint16_t fail_code);
os_typed_waiter *display_detach_all_seq_waiters_locked(display_sync_priv *priv,
                                                       uint16_t fail_code);
os_result display_wait_linked_seq_waiter(os_display_dev *d,
                                         os_typed_wait_queue *q,
                                         display_seq_waiter *w,
                                         uint64_t *out_seq,
                                         os_deadline deadline);
os_result display_wait_vsync_internal(os_display_dev *d,
                                      uint32_t start_epoch,
                                      bool allow_powering_on,
                                      uint64_t *out_vsync_seq,
                                      os_deadline deadline);

/* Shared helpers in display_fb.c */
bool display_fb_matches_latched_l0(const os_display_dev *d,
                                   const os_surface *fb);
os_result display_stage_and_validate(os_display_dev *d,
                                     const os_display_layer_cfg *layers,
                                     uint32_t layer_count);

#endif /* __DRIVERS_TYPED_DISPLAY_DISPLAY_INTERNAL_H */
