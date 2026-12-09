#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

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
  bool                   lock_ready;
} display_sync_priv;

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

static os_typed_registry g_display_reg = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Core Inline Helpers & Mailbox Slot Management
 * =========================================================================
 */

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

static inline os_display_dev *display_from_sync(os_typed_dev_sync *sync)
{
  display_sync_priv *priv = OS_CONTAINER_OF(sync, display_sync_priv, sync);
  return (os_display_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(os_display_dev, sync_storage));
}

static inline bool disp_is_initialized_acq(const os_display_dev *d)
{
  return d != NULL && __atomic_load_n(&d->initialized, __ATOMIC_ACQUIRE);
}

static inline void disp_set_initialized_rel(os_display_dev *d, bool val)
{
  __atomic_store_n(&d->initialized, val, __ATOMIC_RELEASE);
}

static inline bool disp_is_live_locked(const os_display_dev *d,
                                       const display_sync_priv *priv)
{
  return __atomic_load_n(&d->initialized, __ATOMIC_RELAXED) &&
         priv->sync.session.slot != 0u &&
         !os_typed_session_is_resetting_locked(&priv->sync.session);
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

static void clear_all_stage_slots(os_display_dev *d)
{
  uint8_t i;

  if (d->layers == NULL)
    {
      return;
    }
  for (i = 0u; i < d->layer_count; i++)
    {
      layer_slot_clear(&d->layers[i].stage);
    }
}

static void clear_all_queued_slots(os_display_dev *d)
{
  uint8_t i;

  if (d->layers != NULL)
    {
      for (i = 0u; i < d->layer_count; i++)
        {
          layer_slot_clear(&d->layers[i].queued);
        }
    }
  d->queued_active = false;
}

static void clear_all_pending_slots(os_display_dev *d)
{
  uint8_t i;

  if (d->layers != NULL)
    {
      for (i = 0u; i < d->layer_count; i++)
        {
          layer_slot_clear(&d->layers[i].pending);
        }
    }
  d->pending_active = false;
}

static void clear_all_runtime_slots(os_display_dev *d)
{
  uint8_t i;

  if (d->layers != NULL)
    {
      for (i = 0u; i < d->layer_count; i++)
        {
          layer_slot_clear(&d->layers[i].front);
          layer_slot_clear(&d->layers[i].pending);
          layer_slot_clear(&d->layers[i].queued);
        }
    }
  d->pending_active = false;
  d->queued_active = false;
}

static void recompute_queued_active(os_display_dev *d)
{
  uint8_t i;
  bool any = false;

  if (d->layers != NULL)
    {
      for (i = 0u; i < d->layer_count; i++)
        {
          if (d->layers[i].queued.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
            {
              any = true;
              break;
            }
        }
    }
  d->queued_active = any;
}

static void slot_to_hw(uint8_t layer_index,
                       const os_display_layer_slot *slot,
                       os_display_layer_hw *out)
{
  memset(out, 0, sizeof(*out));
  out->layer_index = layer_index;
  if (slot->op == (uint8_t)OS_DISPLAY_SLOT_ENABLE)
    {
      out->surface = &slot->surf;
      out->dma_addr = slot->dma_addr;
      out->dst = slot->dst;
      out->color_key_rgb888 = slot->color_key_rgb888;
      out->blend = slot->blend;
      out->opacity = slot->opacity;
      out->color_key_enable = slot->color_key_enable;
    }
}

static uint32_t stage_to_pending_locked(os_display_dev *d)
{
  uint32_t k = 0u;
  uint8_t idx;

  for (idx = 0u; idx < d->layer_count; idx++)
    {
      if (d->layers[idx].stage.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
        {
          d->layers[idx].pending = d->layers[idx].stage;
          slot_to_hw(idx, &d->layers[idx].pending, &d->submit_buf[k]);
          k++;
        }
    }
  return k;
}

static inline const os_surface *active_latched_l0(const os_display_dev *d)
{
  if (d->layers == NULL || d->layer_count == 0u)
    {
      return NULL;
    }
  if (fb_slot_valid(&d->layers[0].front))
    {
      return &d->layers[0].front.surf;
    }
  return fb_slot_valid(&d->layers[0].pending) ? &d->layers[0].pending.surf
                                              : NULL;
}

static bool any_layer_active_locked(const os_display_dev *d)
{
  uint8_t i;

  if (d->layers == NULL)
    {
      return false;
    }
  for (i = 0u; i < d->layer_count; i++)
    {
      if (fb_slot_valid(&d->layers[i].front) ||
          fb_slot_valid(&d->layers[i].pending))
        {
          return true;
        }
    }
  return false;
}

static bool fb_matches_latched_l0(const os_display_dev *d, const os_surface *fb)
{
  const os_surface *latched = active_latched_l0(d);

  return latched == NULL ||
         (fb->width == latched->width &&
          fb->height == latched->height &&
          fb->stride_bytes == latched->stride_bytes &&
          fb->format == latched->format);
}

static uintptr_t try_resolve_fb_dma_addr(uint8_t master_id,
                                         const os_surface *fb)
{
  uintptr_t cpu_addr;
  uintptr_t dma_addr = 0u;
  size_t len;

  if (fb == NULL || master_id >= OS_DMA_MAX_MASTERS)
    {
      return 0u;
    }

  cpu_addr = os_surface_cpu_addr_uptr(fb);
  if (cpu_addr == 0u || fb->stride_bytes == 0u || fb->height == 0u ||
      fb->stride_bytes > (UINT32_MAX / (uint32_t)fb->height))
    {
      return 0u;
    }

  len = (size_t)fb->stride_bytes * (size_t)fb->height;
  if (os_dma_resolve_range(master_id, cpu_addr, len,
                           OS_MEMORY_ACCESS_READ, &dma_addr).code != OS_OK)
    {
      return 0u;
    }

  return dma_addr;
}

static bool fb_slot_matches(const os_display_layer_slot *slot,
                            const os_surface *fb,
                            uintptr_t fb_dma_addr)
{
  uintptr_t fb_cpu;

  if (!fb_slot_valid(slot) || fb == NULL)
    {
      return false;
    }

  fb_cpu = os_surface_cpu_addr_uptr(fb);
  if (fb_cpu == 0u)
    {
      return false;
    }

  return os_surface_cpu_addr_uptr(&slot->surf) == fb_cpu ||
         (fb_dma_addr != 0u && slot->dma_addr != 0u &&
          slot->dma_addr == fb_dma_addr);
}

static bool fb_in_use_locked(const os_display_dev *d,
                             const os_surface *fb,
                             uintptr_t fb_dma_addr)
{
  uint8_t i;

  if (d->layers == NULL)
    {
      return false;
    }
  for (i = 0u; i < d->layer_count; i++)
    {
      if (fb_slot_matches(&d->layers[i].front, fb, fb_dma_addr) ||
          fb_slot_matches(&d->layers[i].pending, fb, fb_dma_addr) ||
          fb_slot_matches(&d->layers[i].queued, fb, fb_dma_addr))
        {
          return true;
        }
    }
  return false;
}

static uint32_t display_surface_align(const os_display_dev *d,
                                      os_pixel_format fmt)
{
  uint32_t eff_align =
      os_surface_effective_align((uint32_t)d->info.fb_align_bytes);
  uint32_t nat_align = os_pixel_format_natural_align(fmt);

  if (eff_align == 0u || nat_align == 0u)
    {
      return 0u;
    }

  return nat_align > eff_align ? nat_align : eff_align;
}

/* =========================================================================
 * Active-Op Tracking, Listener Helpers & os_typed_wait_queue Sequence Waiters
 * =========================================================================
 */

static os_result acquire_active_op(os_display handle,
                                   bool allow_isr,
                                   bool cancel_on_close,
                                   uint32_t *out_abort_seq,
                                   os_display_dev **out_dev)
{
  os_typed_dev_sync *sync = NULL;

  *out_dev = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_acquire_op(&g_display_reg, handle.v, OS_DOMAIN_DISPLAY,
                                 allow_isr, cancel_on_close, out_abort_seq,
                                 &sync));
  *out_dev = display_from_sync(sync);
  return OS_RESULT_OK;
}

static inline void release_active_op(os_display_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->sync.session);
}

static os_typed_listener_slot *display_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);

  d->listener = NULL;
  d->listener_mask = 0u;
  return &dev_priv(d)->listener_slot;
}

static os_typed_listener_slot *display_get_listener_slot(
  os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, display_sync_priv, sync)->listener_slot;
}

typedef struct display_listener_ctx
{
  os_typed_listener_update_ctx base;
  os_display_listener         *listener;
  uint32_t                     event_mask;
} display_listener_ctx;

static void display_install_listener_locked(os_typed_dev_sync *sync,
                                            os_typed_listener_update_ctx *base)
{
  const display_listener_ctx *ctx =
    OS_CONTAINER_OF(base, display_listener_ctx, base);
  os_display_dev *d = display_from_sync(sync);

  d->listener = ctx->listener;
  d->listener_mask = ctx->event_mask & (uint32_t)OS_DISPLAY_EV_ALL;
}

static const os_typed_listener_update_ops g_display_listener_ops =
{
  .get_slot       = display_get_listener_slot,
  .check_locked   = NULL,
  .detach_locked  = display_detach_listener_locked,
  .install_locked = display_install_listener_locked,
};

static os_display_listener *acquire_listener_locked(os_display_dev *d,
                                                    uint32_t raw_ev,
                                                    uint32_t *out_matched)
{
  display_sync_priv *priv = dev_priv(d);
  uint32_t matched;

  if (!os_typed_session_is_active_locked(&priv->sync.session) ||
      d->listener == NULL || d->listener->on_event == NULL)
    {
      return NULL;
    }

  matched = raw_ev & d->listener_mask;
  if (matched == 0u ||
      !os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                  &priv->listener_slot))
    {
      return NULL;
    }

  *out_matched = matched;
  return d->listener;
}

static void invoke_acquired_listener(os_display_dev *d,
                                     os_display_listener *l,
                                     uint32_t matched)
{
  display_sync_priv *priv = dev_priv(d);

  if (l == NULL || matched == 0u)
    {
      return;
    }

  l->on_event(l, matched);
  os_typed_session_leave_listener(&priv->sync.session, &priv->listener_slot);
}

static os_typed_waiter *detach_seq_waiters_locked(os_typed_wait_queue *q,
                                                  bool wake_all,
                                                  uint64_t current_seq,
                                                  uint16_t fail_code)
{
  os_typed_waiter **pp = &q->head;
  os_typed_waiter *ready = NULL;
  os_typed_waiter **ready_tail = &ready;

  while (*pp != NULL)
    {
      os_typed_waiter *bw = *pp;
      display_seq_waiter *w = OS_CONTAINER_OF(bw, display_seq_waiter, base);
      if (wake_all || current_seq >= w->target_seq)
        {
          *pp = bw->next;
          bw->next = NULL;
          bw->linked = false;
          bw->outcome = (uint8_t)(wake_all ? OS_TYPED_WAIT_CANCELLED
                                           : OS_TYPED_WAIT_WOKEN);
          w->reached_seq = current_seq;
          w->result_code = wake_all ? fail_code : OS_OK;
          *ready_tail = bw;
          ready_tail = &bw->next;
        }
      else
        {
          pp = &bw->next;
        }
    }

  return ready;
}

static os_typed_waiter *detach_all_seq_waiters_locked(display_sync_priv *priv,
                                                      uint16_t fail_code)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  os_typed_wq_splice(&tail,
                     detach_seq_waiters_locked(&priv->reload_waiters,
                                               true, 0u, fail_code));
  os_typed_wq_splice(&tail,
                     detach_seq_waiters_locked(&priv->vsync_waiters,
                                               true, 0u, fail_code));
  return ready;
}

static void latch_submit_io_fault_locked(os_display_dev *d,
                                         os_typed_waiter **out_wake,
                                         os_display_listener **out_listener,
                                         uint32_t *out_matched)
{
  display_sync_priv *priv = dev_priv(d);

  d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count, 1u);
  d->faulted = true;
  *out_wake = detach_all_seq_waiters_locked(priv, OS_IO_ERROR);
  *out_listener = acquire_listener_locked(d, OS_DISPLAY_EV_ERROR, out_matched);
}

static os_result wait_linked_seq_waiter(os_display_dev *d,
                                        os_typed_wait_queue *q,
                                        display_seq_waiter *w,
                                        uint64_t *out_seq,
                                        os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  os_result wait_res = os_typed_sem_wait_deadline(&w->base.sem, deadline,
                                                  OS_DOMAIN_DISPLAY);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
  bool harvested = os_typed_wq_wait_finish_locked(q, &w->base,
                                                  &priv->sync.session.lock,
                                                  &flags, wait_res);
  uint16_t code = w->result_code;
  uint64_t reached = w->reached_seq;

  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_waiter_destroy(&w->base);

  if (!harvested)
    {
      return wait_res.code != OS_OK ? disp_norm_res(wait_res)
                                    : disp_res(OS_TIMEOUT);
    }

  if (code == OS_OK)
    {
      if (out_seq != NULL)
        {
          *out_seq = reached;
        }
      return OS_RESULT_OK;
    }

  return disp_res(code);
}

static os_result wait_vsync_internal(os_display_dev *d,
                                     uint32_t start_epoch,
                                     uint64_t *out_vsync_seq,
                                     os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  display_seq_waiter w;
  irqstate_t flags;

  w.target_seq = 0u;
  w.reached_seq = 0u;
  w.result_code = 0u;
  if (!os_typed_waiter_init(&w.base, 0u))
    {
      return disp_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_epoch) ||
      d->power == OS_DISPLAY_POWER_OFF)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_waiter_destroy(&w.base);
      return disp_res(OS_CANCELLED);
    }
  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_waiter_destroy(&w.base);
      return disp_res(OS_IO_ERROR);
    }

  w.target_seq = d->vsync_seq + 1u;
  os_typed_wq_push_head_locked(&priv->vsync_waiters, &w.base);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  return wait_linked_seq_waiter(d, &priv->vsync_waiters, &w,
                                out_vsync_seq, deadline);
}

/* =========================================================================
 * Auxiliary PWM / GPIO Backlight & Reset Helpers
 * =========================================================================
 */

#if !defined(__NuttX__) || defined(CONFIG_OS_PWM)
static os_result display_pwm_open(os_display_dev *d)
{
  os_result res = disp_norm_res(
      os_pwm_open_device(d->config.backlight_dev, &d->bl_pwm));

  if (res.code == OS_OK)
    {
      (void)os_pwm_set_duty_ppm(d->bl_pwm, 0u);
      (void)os_pwm_stop(d->bl_pwm);
    }
  return res;
}

static os_result display_pwm_apply(os_display_dev *d,
                                   bool enable,
                                   uint32_t brightness_ppm)
{
  os_result res;

  if (!enable || brightness_ppm == 0u)
    {
      (void)os_pwm_set_duty_ppm(d->bl_pwm, 0u);
      return disp_norm_res(os_pwm_stop(d->bl_pwm));
    }
  res = os_pwm_set_duty_ppm(d->bl_pwm, brightness_ppm);
  return res.code != OS_OK ? disp_norm_res(res)
                           : disp_norm_res(os_pwm_start(d->bl_pwm));
}

static void display_pwm_close(os_display_dev *d, os_deadline deadline)
{
  if (d->bl_pwm.v != 0u)
    {
      (void)os_pwm_close(d->bl_pwm, deadline);
      d->bl_pwm = OS_PWM_INVALID;
    }
}
#else
static os_result display_pwm_open(os_display_dev *d)
{
  (void)d;
  return disp_res(OS_UNSUPPORTED);
}

static os_result display_pwm_apply(os_display_dev *d,
                                   bool enable,
                                   uint32_t brightness_ppm)
{
  (void)d;
  (void)enable;
  (void)brightness_ppm;
  return OS_RESULT_OK;
}

static void display_pwm_close(os_display_dev *d, os_deadline deadline)
{
  (void)d;
  (void)deadline;
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_GPIO)
static os_result display_gpio_open(const os_device_desc *dev, os_gpio *out)
{
  return disp_norm_res(os_gpio_open_device(dev, out));
}

static os_result display_gpio_set(os_gpio h, os_gpio_level lvl)
{
  return disp_norm_res(os_gpio_write(h, lvl));
}

static void display_gpio_close(os_gpio *h, os_deadline deadline)
{
  if (h->v != 0u)
    {
      (void)os_gpio_close(*h, deadline);
      *h = OS_GPIO_INVALID;
    }
}
#else
static os_result display_gpio_open(const os_device_desc *dev, os_gpio *out)
{
  (void)dev;
  (void)out;
  return disp_res(OS_UNSUPPORTED);
}

static os_result display_gpio_set(os_gpio h, os_gpio_level lvl)
{
  (void)h;
  (void)lvl;
  return OS_RESULT_OK;
}

static void display_gpio_close(os_gpio *h, os_deadline deadline)
{
  (void)h;
  (void)deadline;
}
#endif

static os_result display_apply_backlight(os_display_dev *d,
                                         bool enable,
                                         uint32_t brightness_ppm)
{
  if (d->bl_pwm.v != 0u)
    {
      return display_pwm_apply(d, enable, brightness_ppm);
    }
  if (d->bl_gpio.v != 0u)
    {
      os_gpio_level lvl = (enable && brightness_ppm > 0u)
                            ? OS_GPIO_ACTIVE
                            : OS_GPIO_INACTIVE;
      return display_gpio_set(d->bl_gpio, lvl);
    }
  return OS_RESULT_OK;
}

static os_result display_pulse_reset(os_display_dev *d)
{
  os_result res;

  if (d->reset_gpio.v == 0u)
    {
      return OS_RESULT_OK;
    }
  res = display_gpio_set(d->reset_gpio, OS_GPIO_ACTIVE);
  if (res.code == OS_OK && d->config.reset_pulse_ms > 0u)
    {
      /* Panel datasheet hardware reset pulse width */
      os_typed_sleep_us((uint32_t)d->config.reset_pulse_ms * 1000u);
    }
  if (res.code == OS_OK)
    {
      res = display_gpio_set(d->reset_gpio, OS_GPIO_INACTIVE);
    }
  if (res.code == OS_OK && d->config.reset_settle_ms > 0u)
    {
      /* Panel datasheet post-reset settle time */
      os_typed_sleep_us((uint32_t)d->config.reset_settle_ms * 1000u);
    }
  return res;
}

static void display_close_aux_devices(os_display_dev *d, os_deadline deadline)
{
  (void)display_apply_backlight(d, false, 0u);
  display_pwm_close(d, deadline);
  display_gpio_close(&d->bl_gpio, deadline);
  display_gpio_close(&d->reset_gpio, deadline);
}

static os_result display_open_aux_devices(os_display_dev *d)
{
  os_result res = OS_RESULT_OK;

  if (d->config.reset_gpio_dev != NULL)
    {
      res = display_gpio_open(d->config.reset_gpio_dev, &d->reset_gpio);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  if (d->config.backlight_dev != NULL)
    {
      if (d->config.backlight_dev->family == OS_FAMILY_PWM)
        {
          res = display_pwm_open(d);
        }
      else if (d->config.backlight_dev->family == OS_FAMILY_GPIO)
        {
          res = display_gpio_open(d->config.backlight_dev, &d->bl_gpio);
          if (res.code == OS_OK)
            {
              (void)display_gpio_set(d->bl_gpio, OS_GPIO_INACTIVE);
            }
        }
      else
        {
          res = disp_res(OS_CONFIG_CONFLICT);
        }

      if (res.code != OS_OK)
        {
          display_close_aux_devices(d, OS_DEADLINE_IMMEDIATE);
        }
    }
  return res;
}

/* =========================================================================
 * Geometry Validation, Write-Domain Cache Sync & Backend Control Helpers
 * =========================================================================
 */

static os_result validate_fb_geometry(const os_display_dev *d,
                                      const os_surface *fb,
                                      uintptr_t *out_cpu_addr,
                                      uint32_t *out_used_bytes,
                                      uint32_t *out_eff_align)
{
  uintptr_t cpu_addr = 0u;
  uint32_t used_bytes = 0u;
  uint32_t eff_align;

  if (!fb_is_display_eligible(fb))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if (!os_surface_desc_valid(fb, &cpu_addr, NULL, &used_bytes))
    {
      /* Gate A error-code precedence: cpu_addr == 0, zero geometry,
       * _map_state > RO, or RO without EXTERNAL return OS_INVALID_ARGUMENT;
       * unknown pixel format (bpp == 0) on an otherwise non-zero descriptor
       * returns OS_UNSUPPORTED.
       */
      if (os_surface_cpu_addr_uptr(fb) != 0u && fb->size_bytes != 0u &&
          fb->stride_bytes != 0u && fb->width != 0u && fb->height != 0u &&
          fb->_map_state <= OS_SURFACE_MAP_STATE_RO &&
          !((fb->flags & OS_SURFACE_READ_ONLY) != 0u &&
            (fb->flags & OS_SURFACE_EXTERNAL) == 0u) &&
          os_pixel_format_bpp(fb->format) == 0u)
        {
          return disp_res(OS_UNSUPPORTED);
        }
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if ((d->info.supported_formats & OS_PIXEL_FMT_BIT(fb->format)) == 0u)
    {
      return disp_res(OS_UNSUPPORTED);
    }
  if (fb->width > d->info.width || fb->height > d->info.height)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  eff_align = display_surface_align(d, fb->format);
  if (eff_align == 0u)
    {
      return disp_res(OS_NO_MEMORY);
    }
  if ((cpu_addr % (uintptr_t)eff_align) != 0u ||
      (fb->stride_bytes % eff_align) != 0u)
    {
      return disp_res(OS_ALIGNMENT_ERROR);
    }

  if (out_cpu_addr != NULL)
    {
      *out_cpu_addr = cpu_addr;
    }
  if (out_used_bytes != NULL)
    {
      *out_used_bytes = used_bytes;
    }
  if (out_eff_align != NULL)
    {
      *out_eff_align = eff_align;
    }
  return OS_RESULT_OK;
}

static os_result validate_dirty_rects(const os_surface *fb,
                                      const os_rect *dirty_rects,
                                      uint32_t dirty_count)
{
  uint32_t i;

  if (dirty_count == 0u)
    {
      return OS_RESULT_OK;
    }
  if (dirty_rects == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  for (i = 0u; i < dirty_count; i++)
    {
      const os_rect *r = &dirty_rects[i];
      if (r->width == 0u || r->height == 0u ||
          (uint32_t)r->x + (uint32_t)r->width > (uint32_t)fb->width ||
          (uint32_t)r->y + (uint32_t)r->height > (uint32_t)fb->height)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
    }
  return OS_RESULT_OK;
}

static os_result call_stop_scanout(os_display_dev *d, os_deadline deadline)
{
  if (d->hw->ops->stop_scanout == NULL)
    {
      return OS_RESULT_OK;
    }
  return disp_norm_res(d->hw->ops->stop_scanout(d->hw, deadline));
}

static os_result call_start_scanout(os_display_dev *d,
                                    uint32_t init_count,
                                    os_deadline deadline)
{
  bool hw_scanout = (d->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;

  if (!hw_scanout && init_count > 0u)
    {
      os_result res = os_surface_sync_for_cpu_read(&d->layers[0].stage.surf, 0u,
                                                   d->layers[0].stage.surf.height,
                                                   OS_DOMAIN_DISPLAY);
      if (res.code != OS_OK)
        {
          return res;
        }
    }
  if (d->hw->ops->start_scanout != NULL)
    {
      return disp_norm_res(
          d->hw->ops->start_scanout(
              d->hw,
              init_count > 0u ? d->submit_buf : NULL,
              init_count,
              d->config.default_bg_rgb888));
    }
  if (init_count > 0u && d->hw->ops->push_frame != NULL)
    {
      return disp_norm_res(
          d->hw->ops->push_frame(d->hw, &d->layers[0].stage.surf, NULL, 0u,
                                 deadline));
    }
  return OS_RESULT_OK;
}

/* Shared power-OFF & power-ON rollback sequence (caller holds op_lock):
 * Transitions power -> OFF, wakes all blocked reload/vsync waiters BEFORE
 * stop_scanout(), clears all runtime slots, and optionally restores preloaded
 * slots from d->layers[i].stage without any stack buffer.
 */
static os_result abort_and_stop_scanout(os_display_dev *d,
                                        os_deadline deadline,
                                        bool clear_fault,
                                        bool restore_from_stage)
{
  display_sync_priv *priv = dev_priv(d);
  irqstate_t flags;
  bool was_active;
  os_typed_waiter *wake;
  os_result stop_res = OS_RESULT_OK;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_active = (d->power != OS_DISPLAY_POWER_OFF || d->faulted);
  d->power = OS_DISPLAY_POWER_OFF;
  clear_all_queued_slots(d);
  priv->sync.session.abort_seq++;
  wake = detach_all_seq_waiters_locked(priv, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);

  if (was_active)
    {
      stop_res = call_stop_scanout(d, deadline);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  d->power = OS_DISPLAY_POWER_OFF;
  clear_all_runtime_slots(d);
  if (clear_fault)
    {
      d->faulted = false;
    }
  if (restore_from_stage && d->layers != NULL)
    {
      uint8_t i;
      bool any_queued = false;

      for (i = 0u; i < d->layer_count; i++)
        {
          if (d->layers[i].stage.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE)
            {
              d->layers[i].queued = d->layers[i].stage;
              any_queued = true;
            }
        }
      d->queued_active = any_queued;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  return stop_res;
}

/* =========================================================================
 * Family Registration & Two-Pass Reset
 * =========================================================================
 */

static void display_apply_backend_locked(os_display_dev *d,
                                         os_display_backend *backend,
                                         const os_display_family_config_t *fcfg,
                                         uint8_t layer_count,
                                         os_display_layer_state *new_layers,
                                         bool publish_owner,
                                         os_display_layer_state **out_old)
{
  if (out_old != NULL)
    {
      *out_old = NULL;
    }

  if (d->hw != NULL && d->hw != backend)
    {
      __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
    }

  if (new_layers != NULL)
    {
      if (out_old != NULL)
        {
          *out_old = d->layers;
        }
      d->layers = new_layers;
      d->submit_buf = (os_display_layer_hw *)(new_layers + layer_count);
      d->layer_count = layer_count;
    }
  else
    {
      memset(d->layers, 0,
             (size_t)layer_count * sizeof(os_display_layer_state));
      memset(d->submit_buf, 0,
             (size_t)layer_count * sizeof(os_display_layer_hw));
    }

  d->hw = backend;
  d->config = *fcfg;
  d->info = backend->info;
  d->info.caps &= ~((uint32_t)OS_DISPLAY_CAP_BACKLIGHT |
                    (uint32_t)OS_DISPLAY_CAP_BL_DIMMING);
  if (fcfg->backlight_dev != NULL)
    {
      d->info.caps |= OS_DISPLAY_CAP_BACKLIGHT;
      if (fcfg->backlight_dev->family == OS_FAMILY_PWM)
        {
          d->info.caps |= OS_DISPLAY_CAP_BL_DIMMING;
        }
    }
  if (layer_count >= 2u)
    {
      d->info.caps |= OS_DISPLAY_CAP_OVERLAY;
    }
  else
    {
      d->info.caps &= ~((uint32_t)OS_DISPLAY_CAP_OVERLAY |
                        (uint32_t)OS_DISPLAY_CAP_COLOR_KEY);
    }
  d->pending_active = false;
  d->queued_active = false;
  d->faulted = false;
  d->brightness_ppm = fcfg->default_brightness_ppm;
  d->power = OS_DISPLAY_POWER_OFF;

  if (publish_owner)
    {
      __atomic_store_n(&backend->owner, d, __ATOMIC_RELEASE);
    }
}

static os_typed_waiter *display_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);
  display_sync_priv *priv = dev_priv(d);

  d->listener = NULL;
  d->listener_mask = 0u;
  return detach_all_seq_waiters_locked(priv, OS_CANCELLED);
}

static void display_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);
  display_sync_priv *priv = dev_priv(d);
  irqstate_t flags;

  if (!disp_is_initialized_acq(d))
    {
      return;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &sync->session.lock,
                                      &flags);
  spin_unlock_irqrestore(&sync->session.lock, flags);
}

static void display_reset_pass2(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);
  display_sync_priv *priv = dev_priv(d);
  os_display_layer_state *old_layers;
  irqstate_t flags;
  bool was_open;
  bool was_active;

  if (!disp_is_initialized_acq(d))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);
  os_typed_pi_lock_acquire_force(&priv->op_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_has_handle_locked(&sync->session);
  was_active = (d->power != OS_DISPLAY_POWER_OFF || d->faulted);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (was_open)
    {
      (void)display_apply_backlight(d, false, 0u);
      if (d->hw != NULL && d->hw->ops != NULL)
        {
          if (was_active)
            {
              (void)call_stop_scanout(d, OS_DEADLINE_IMMEDIATE);
            }
          if (d->hw->ops->session_close != NULL)
            {
              d->hw->ops->session_close(d->hw);
            }
        }
      display_close_aux_devices(d, OS_DEADLINE_IMMEDIATE);
    }

  if (d->hw != NULL)
    {
      __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_pi_lock_release(&priv->op_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &sync->session.lock,
                                                   &flags);
  old_layers = d->layers;
  d->layers = NULL;
  d->submit_buf = NULL;
  d->layer_count = 0u;
  disp_set_initialized_rel(d, false);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_pi_lock_destroy(&priv->op_lock);
  os_typed_listener_slot_destroy(&priv->listener_slot);

  if (old_layers != NULL)
    {
      os_typed_free(old_layers);
    }

  /* Clear device fields strictly before session_destroy(), without touching
   * atomic initialized or sync_storage so late ISR readers never observe a
   * zeroed spinlock.
   */
  memset(d, 0, offsetof(os_display_dev, initialized));
  os_typed_session_destroy(&sync->session);
}

void os_display_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_display_reg,
                              display_reset_pass1_locked,
                              display_reset_pass1_drain,
                              display_reset_pass2);
}

static size_t display_layers_alloc_bytes(uint8_t n)
{
  return (size_t)n * (sizeof(os_display_layer_state) +
                      sizeof(os_display_layer_hw));
}

os_result os_display_register_device(const os_device_desc *dev,
                                     os_display_backend *backend)
{
  os_display_dev *d;
  const os_display_family_config_t *fcfg;
  const os_display_backend_ops *ops;
  display_sync_priv *priv;
  os_display_layer_state *new_layers = NULL;
  os_display_layer_state *old_layers = NULL;
  os_display_dev *cur_owner;
  uint8_t n;
  bool hw_scanout;
  bool is_rereg;
  bool need_alloc = true;
  irqstate_t rflags;
  irqstate_t sflags;
  os_result rres;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_DISPLAY || backend == NULL ||
      backend->ops == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  ops = backend->ops;
  hw_scanout = (backend->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;
  if (hw_scanout
        ? (ops->start_scanout == NULL || ops->stop_scanout == NULL ||
           ops->submit_layers == NULL)
        : (ops->push_frame == NULL))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_display_family_config_t *)(uintptr_t)dev->family_config;
  n = backend->info.max_layers;
  if (backend->info.width == 0u || backend->info.height == 0u ||
      os_pixel_format_bpp(backend->info.default_format) == 0u ||
      (backend->info.supported_formats &
       OS_PIXEL_FMT_BIT(backend->info.default_format)) == 0u ||
      n == 0u || n > OS_DISPLAY_MAX_LAYERS_ABI ||
      (!hw_scanout && n > 1u) ||
      (backend->info.fb_align_bytes != 0u &&
       (backend->info.fb_align_bytes &
        (backend->info.fb_align_bytes - 1u)) != 0u) ||
      backend->dma_master_id >= OS_DMA_MAX_MASTERS ||
      fcfg->default_brightness_ppm > OS_DISPLAY_BRIGHTNESS_MAX_PPM ||
      (fcfg->reset_gpio_dev != NULL &&
       fcfg->reset_gpio_dev->family != OS_FAMILY_GPIO) ||
      (fcfg->backlight_dev != NULL &&
       fcfg->backlight_dev->family != OS_FAMILY_PWM &&
       fcfg->backlight_dev->family != OS_FAMILY_GPIO))
    {
      return disp_res(OS_CONFIG_CONFLICT);
    }

  d = (os_display_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);

  rflags = spin_lock_irqsave(&g_display_reg.lock);
  cur_owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (g_display_reg.resetting || (cur_owner != NULL && cur_owner != d))
    {
      spin_unlock_irqrestore(&g_display_reg.lock, rflags);
      return disp_res(OS_BUSY);
    }

  is_rereg = disp_is_initialized_acq(d);
  if (is_rereg)
    {
      bool in_reg = priv->sync.reg_node.slot != 0u &&
                    os_typed_reg_find_locked(&g_display_reg,
                                             priv->sync.reg_node.slot) ==
                      &priv->sync.reg_node;
      if (!in_reg)
        {
          spin_unlock_irqrestore(&g_display_reg.lock, rflags);
          return disp_res(OS_BUSY);
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_display_reg.lock, rflags);
          return disp_res(OS_BUSY);
        }
      need_alloc = (d->layers == NULL || d->layer_count != n);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }
  spin_unlock_irqrestore(&g_display_reg.lock, rflags);

  if (need_alloc)
    {
      new_layers = (os_display_layer_state *)
        os_typed_zalloc(display_layers_alloc_bytes(n));
      if (new_layers == NULL)
        {
          return disp_res(OS_NO_MEMORY);
        }
    }

  if (is_rereg)
    {
      rflags = spin_lock_irqsave(&g_display_reg.lock);
      cur_owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
      if (g_display_reg.resetting || !disp_is_initialized_acq(d) ||
          (cur_owner != NULL && cur_owner != d) ||
          priv->sync.reg_node.slot == 0u ||
          os_typed_reg_find_locked(&g_display_reg,
                                   priv->sync.reg_node.slot) !=
            &priv->sync.reg_node)
        {
          spin_unlock_irqrestore(&g_display_reg.lock, rflags);
          os_typed_free(new_layers);
          return disp_res(OS_BUSY);
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          (!need_alloc && (d->layers == NULL || d->layer_count != n)))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_display_reg.lock, rflags);
          os_typed_free(new_layers);
          return disp_res(OS_BUSY);
        }

      display_apply_backend_locked(d, backend, fcfg, n,
                                   new_layers, true, &old_layers);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_display_reg.lock, rflags);

      os_typed_free(old_layers);
      return OS_RESULT_OK;
    }

  /* Fresh registration (or post-reset): claim slot atomically under reg lock */
  rflags = spin_lock_irqsave(&g_display_reg.lock);
  cur_owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (g_display_reg.resetting || disp_is_initialized_acq(d) ||
      (cur_owner != NULL && cur_owner != d))
    {
      spin_unlock_irqrestore(&g_display_reg.lock, rflags);
      os_typed_free(new_layers);
      return disp_res(OS_BUSY);
    }

  if (priv->lock_ready)
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_display_reg.lock, rflags);
          os_typed_free(new_layers);
          return disp_res(OS_BUSY);
        }
      memset(d, 0, offsetof(os_display_dev, initialized));
      priv->sync.reg_node.next = NULL;
      priv->sync.reg_node.slot = 0u;
      os_typed_session_reinit_locked(&priv->sync.session, 0u);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }
  else
    {
      memset(d, 0, offsetof(os_display_dev, initialized));
      priv->sync.reg_node.next = NULL;
      priv->sync.reg_node.slot = 0u;
      (void)os_typed_session_init(&priv->sync.session, 0u);
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      os_typed_session_mark_force_reset_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      priv->lock_ready = true;
    }

  disp_set_initialized_rel(d, true);
  __atomic_store_n(&backend->owner, d, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_display_reg.lock, rflags);

  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      rres = disp_res(OS_NO_MEMORY);
      goto fail_unclaim;
    }
  if (os_typed_pi_lock_init(&priv->op_lock).code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      rres = disp_res(OS_NO_MEMORY);
      goto fail_unclaim;
    }
  os_typed_wq_init(&priv->reload_waiters);
  os_typed_wq_init(&priv->vsync_waiters);

  display_apply_backend_locked(d, backend, fcfg, n,
                               new_layers, false, NULL);

  rres = os_typed_reg_publish(&g_display_reg, &priv->sync,
                              NULL, OS_DOMAIN_DISPLAY);
  if (rres.code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->op_lock);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      goto fail_unclaim;
    }

  return OS_RESULT_OK;

fail_unclaim:
  memset(d, 0, offsetof(os_display_dev, initialized));
  os_typed_session_destroy(&priv->sync.session);
  rflags = spin_lock_irqsave(&g_display_reg.lock);
  if (__atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE) == d)
    {
      __atomic_store_n(&backend->owner, NULL, __ATOMIC_RELEASE);
    }
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  disp_set_initialized_rel(d, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_display_reg.lock, rflags);
  os_typed_free(new_layers);
  return disp_norm_res(rres);
}

/* =========================================================================
 * Lifecycle: open / open_path / open_device / close / abort
 * =========================================================================
 */

os_result os_display_open_device(const struct os_device_desc *dev,
                                 os_display *out)
{
  os_display_dev *d;
  display_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  bool aux_opened = false;
  bool hw_opened = false;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_DISPLAY_INVALID;
    }
  if (dev == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (dev->family != OS_FAMILY_DISPLAY)
    {
      return disp_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return disp_res(OS_UNAVAILABLE);
    }

  d = (os_display_dev *)(uintptr_t)dev->runtime;
  if (!disp_is_initialized_acq(d))
    {
      return disp_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_reg_begin_open(&g_display_reg, &priv->sync,
                                OS_DOMAIN_DISPLAY, &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? disp_res(OS_UNAVAILABLE) : res;
    }

  res = os_typed_pi_lock_acquire(&priv->op_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      os_typed_session_abort_open(&priv->sync.session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!disp_is_live_locked(d, priv) || d->hw == NULL || d->hw->ops == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = disp_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }
  d->faulted = false;
  d->power = OS_DISPLAY_POWER_OFF;
  d->brightness_ppm = d->config.default_brightness_ppm;
  clear_all_runtime_slots(d);
  d->listener = NULL;
  d->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  clear_all_stage_slots(d);

  /* Deferred CRefNode open of backlight and reset GPIO (never in probe!) */
  res = display_open_aux_devices(d);
  if (res.code != OS_OK)
    {
      goto fail_unlock;
    }
  aux_opened = true;

  if (d->hw->ops->session_open != NULL)
    {
      res = disp_norm_res(d->hw->ops->session_open(d->hw));
      if (res.code != OS_OK)
        {
          goto fail_unlock;
        }
      hw_opened = true;
    }

  /* Release op_lock strictly before commit_open so no peer or reset path
   * observes OPEN with op_lock held; on commit failure session stays OPENING
   * (blocking display_reset_pass2 in wait_quiesce_force) so force re-acquire
   * for rollback is deadlock- and UAF-free.
   */
  os_typed_pi_lock_release(&priv->op_lock);
  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      os_typed_pi_lock_acquire_force(&priv->op_lock);
      res = disp_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_unlock:
  if (hw_opened && d->hw != NULL && d->hw->ops != NULL &&
      d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }
  if (aux_opened)
    {
      display_close_aux_devices(d, OS_DEADLINE_IMMEDIATE);
    }
  os_typed_pi_lock_release(&priv->op_lock);
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_display_open(const os_display_alias *alias, os_display *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_DISPLAY_INVALID;
    }
  if (alias == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_DISPLAY, OS_DOMAIN_DISPLAY,
                                        &dev));
  return os_display_open_device(dev, out);
}

os_result os_display_open_path(const char *path, os_display *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_DISPLAY_INVALID;
    }
  if (path == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_DISPLAY,
                                       OS_DOMAIN_DISPLAY, &dev));
  return os_display_open_device(dev, out);
}

os_result os_display_abort(os_display disp)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  os_typed_waiter *wake;
  irqstate_t flags;

  OS_TRY(acquire_active_op(disp, true, false, NULL, &d));

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  wake = detach_all_seq_waiters_locked(priv, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  release_active_op(d);
  return OS_RESULT_OK;
}

os_result os_display_close(os_display disp, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_display_dev *d;
  display_sync_priv *priv;
  os_typed_waiter *wake;
  irqstate_t flags;
  os_result lres;
  os_result stop_res = OS_RESULT_OK;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                  NULL, &sync));

  d = display_from_sync(sync);
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&sync->session.lock);
  wake = detach_all_seq_waiters_locked(priv, OS_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(wake);

  /* Drain active ops and in-flight listener callbacks before tearing down
   * handle state (so on OS_TIMEOUT, listener & fb_queued roll back intact).
   */
  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_DISPLAY));

  lres = os_typed_pi_lock_acquire(&priv->op_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DISPLAY);
  if (lres.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return lres;
    }

  {
    bool was_active;

    flags = spin_lock_irqsave(&sync->session.lock);
    was_active = (d->power != OS_DISPLAY_POWER_OFF || d->faulted);
    clear_all_queued_slots(d);
    d->listener = NULL;
    d->listener_mask = 0u;
    spin_unlock_irqrestore(&sync->session.lock, flags);

    (void)display_apply_backlight(d, false, 0u);
    if (was_active)
      {
        stop_res = call_stop_scanout(d, deadline);
      }
  }
  if (d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }
  display_close_aux_devices(d, deadline);

  flags = spin_lock_irqsave(&sync->session.lock);
  d->power = OS_DISPLAY_POWER_OFF;
  clear_all_runtime_slots(d);
  d->faulted = false;
  spin_unlock_irqrestore(&sync->session.lock, flags);
  clear_all_stage_slots(d);

  os_typed_pi_lock_release(&priv->op_lock);
  os_typed_session_finish_close(&sync->session);
  return stop_res;
}

/* =========================================================================
 * Info, State, Power & Brightness Orchestration
 * =========================================================================
 */

os_result os_display_get_info(os_display disp, os_display_info *out)
{
  os_display_dev *d = NULL;

  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(acquire_active_op(disp, true, false, NULL, &d));
  *out = d->info;
  release_active_op(d);
  return OS_RESULT_OK;
}

os_result os_display_get_state(os_display disp, os_display_state *out)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  irqstate_t flags;
  uint32_t active_mask = 0u;
  uint8_t i;

  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(acquire_active_op(disp, true, false, NULL, &d));

  memset(out, 0, sizeof(*out));
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (d->layers != NULL)
    {
      for (i = 0u; i < d->layer_count; i++)
        {
          if (d->layers[i].front.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE)
            {
              active_mask |= (UINT32_C(1) << i);
            }
        }
    }
  out->power = d->power;
  out->brightness_ppm = d->brightness_ppm;
  out->active_layers_mask = active_mask;
  out->flip_pending = d->pending_active ||
                      (d->power != OS_DISPLAY_POWER_OFF && d->queued_active);
  out->frame_count = d->frame_count;
  out->vsync_count = d->vsync_count;
  out->underrun_count = d->underrun_count;
  out->tx_error_count = d->tx_error_count;
  out->present_drops = d->present_drops;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  release_active_op(d);
  return OS_RESULT_OK;
}

/* Caller holds priv->op_lock. */
static os_result display_power_on_from_off(os_display_dev *d,
                                           uint32_t start_epoch,
                                           os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  uint32_t init_count = 0u;
  uint8_t idx;
  irqstate_t flags;
  os_result res;

  clear_all_stage_slots(d);
  (void)display_apply_backlight(d, false, 0u);
  res = display_pulse_reset(d);

  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (d->layers != NULL)
        {
          for (idx = 0u; idx < d->layer_count; idx++)
            {
              if (fb_slot_valid(&d->layers[idx].queued))
                {
                  d->layers[idx].stage = d->layers[idx].queued;
                  slot_to_hw(idx, &d->layers[idx].stage,
                             &d->submit_buf[init_count]);
                  init_count++;
                }
            }
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = call_start_scanout(d, init_count, deadline);
    }

  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      d->power = OS_DISPLAY_POWER_ON;
      d->faulted = false;
      if (d->layers != NULL)
        {
          for (idx = 0u; idx < d->layer_count; idx++)
            {
              if (d->layers[idx].stage.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE)
                {
                  d->layers[idx].front = d->layers[idx].stage;
                  layer_slot_clear(&d->layers[idx].queued);
                }
            }
        }
      recompute_queued_active(d);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if ((d->info.caps & OS_DISPLAY_CAP_VSYNC) != 0u &&
          d->config.power_on_blank_frames > 0u)
        {
          uint8_t bf;
          for (bf = 0u; bf < d->config.power_on_blank_frames; bf++)
            {
              res = wait_vsync_internal(d, start_epoch, NULL, deadline);
              if (res.code != OS_OK)
                {
                  break;
                }
            }
        }

      if (res.code == OS_OK)
        {
          res = display_apply_backlight(d, true, d->brightness_ppm);
        }
      else
        {
          (void)abort_and_stop_scanout(d, OS_DEADLINE_IMMEDIATE, false,
                                       init_count > 0u);
        }
    }

  clear_all_stage_slots(d);
  return res;
}

os_result os_display_set_power(os_display disp,
                               os_display_power_state state,
                               os_deadline deadline)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  irqstate_t flags;
  uint32_t start_epoch = 0u;
  bool is_closing;
  os_result res;

  if (state != OS_DISPLAY_POWER_OFF && state != OS_DISPLAY_POWER_STANDBY &&
      state != OS_DISPLAY_POWER_ON)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(acquire_active_op(disp, false, false, &start_epoch, &d));

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_closing_locked(&priv->sync.session))
        {
          res = disp_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_active_op(d);
      return res;
    }

  {
    bool is_faulted;
    os_display_power_state cur_power;

    flags = spin_lock_irqsave(&priv->sync.session.lock);
    is_closing = os_typed_session_is_closing_locked(&priv->sync.session);
    is_faulted = d->faulted;
    cur_power = d->power;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);

    if (is_closing)
      {
        res = disp_res(OS_CANCELLED);
      }
    else if (state == OS_DISPLAY_POWER_OFF)
      {
        (void)display_apply_backlight(d, false, 0u);
        res = abort_and_stop_scanout(d, deadline, true, false);
      }
    else if (is_faulted)
      {
        res = disp_res(OS_IO_ERROR);
      }
    else if (state == OS_DISPLAY_POWER_STANDBY)
      {
        res = display_apply_backlight(d, false, 0u);
        if (res.code == OS_OK)
          {
            flags = spin_lock_irqsave(&priv->sync.session.lock);
            d->power = OS_DISPLAY_POWER_STANDBY;
            spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          }
      }
    else if (cur_power == OS_DISPLAY_POWER_ON)
      {
        res = display_apply_backlight(d, true, d->brightness_ppm);
      }
    else
      {
        bool resumed_standby = false;

        if (cur_power == OS_DISPLAY_POWER_STANDBY)
          {
            flags = spin_lock_irqsave(&priv->sync.session.lock);
            if (any_layer_active_locked(d))
              {
                d->power = OS_DISPLAY_POWER_ON;
                resumed_standby = true;
              }
            spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          }

        res = resumed_standby
                ? display_apply_backlight(d, true, d->brightness_ppm)
                : display_power_on_from_off(d, start_epoch, deadline);
      }
  }

  os_typed_pi_lock_release(&priv->op_lock);
  release_active_op(d);
  return res;
}

os_result os_display_set_brightness(os_display disp, uint32_t brightness_ppm)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  irqstate_t flags;
  bool is_on;
  os_result res;

  if (brightness_ppm > OS_DISPLAY_BRIGHTNESS_MAX_PPM)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(acquire_active_op(disp, false, false, NULL, &d));

  if ((d->info.caps & OS_DISPLAY_CAP_BACKLIGHT) == 0u)
    {
      release_active_op(d);
      return disp_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->op_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      release_active_op(d);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  d->brightness_ppm = brightness_ppm;
  is_on = (d->power == OS_DISPLAY_POWER_ON);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (is_on)
    {
      res = display_apply_backlight(d, true, brightness_ppm);
    }
  os_typed_pi_lock_release(&priv->op_lock);
  release_active_op(d);
  return res;
}

/* =========================================================================
 * Framebuffer Allocation, Wrapping, Free, and In-Use Queries
 * =========================================================================
 */

os_result os_display_fb_alloc(os_display disp,
                              const os_surface_spec *spec,
                              os_surface *out_fb)
{
  os_display_dev *d = NULL;
  os_surface_spec resolved;
  os_result res;

  if (out_fb != NULL)
    {
      memset(out_fb, 0, sizeof(*out_fb));
    }
  if (out_fb == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(acquire_active_op(disp, false, false, NULL, &d));

  resolved.width = (spec != NULL && spec->width != 0u)
                     ? spec->width
                     : d->info.width;
  resolved.height = (spec != NULL && spec->height != 0u)
                      ? spec->height
                      : d->info.height;
  resolved.format = (spec != NULL && (uint32_t)spec->format != 0u)
                      ? spec->format
                      : d->info.default_format;

  if (os_pixel_format_bpp(resolved.format) == 0u ||
      (d->info.supported_formats & OS_PIXEL_FMT_BIT(resolved.format)) == 0u)
    {
      res = disp_res(OS_UNSUPPORTED);
    }
  else if (resolved.width == 0u || resolved.height == 0u ||
           resolved.width > d->info.width || resolved.height > d->info.height)
    {
      res = disp_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      res = os_surface_alloc_for_master(d->hw->dma_master_id,
                                        OS_DMA_ALLOC_LARGE,
                                        d->info.fb_align_bytes,
                                        &resolved,
                                        (uint8_t)OS_SURFACE_DEVICE_MANAGED,
                                        OS_DOMAIN_DISPLAY,
                                        out_fb);
    }

  release_active_op(d);
  return res;
}

os_result os_display_fb_wrap(os_display disp,
                             uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_surface_spec *spec,
                             os_surface *out_fb)
{
  os_display_dev *d = NULL;
  os_result res;

  if (out_fb != NULL)
    {
      memset(out_fb, 0, sizeof(*out_fb));
    }
  if (cpu_addr == NULL || size_bytes == 0u || stride_bytes == 0u ||
      spec == NULL || out_fb == NULL ||
      spec->width == 0u || spec->height == 0u)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(acquire_active_op(disp, false, false, NULL, &d));

  if (os_pixel_format_bpp(spec->format) == 0u ||
      (d->info.supported_formats & OS_PIXEL_FMT_BIT(spec->format)) == 0u)
    {
      res = disp_res(OS_UNSUPPORTED);
    }
  else if (spec->width > d->info.width || spec->height > d->info.height)
    {
      res = disp_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      res = os_surface_wrap_for_master(d->hw->dma_master_id,
                                       d->info.fb_align_bytes,
                                       cpu_addr,
                                       size_bytes,
                                       stride_bytes,
                                       spec,
                                       0u,
                                       OS_DOMAIN_DISPLAY,
                                       out_fb);
    }

  release_active_op(d);
  return res;
}

bool os_display_fb_in_use(os_display disp, const os_surface *fb)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  os_display_dev *d;
  display_sync_priv *priv;
  irqstate_t rflags;
  irqstate_t sflags;
  uint8_t master_id = OS_DMA_MASTER_CPU;
  uintptr_t fb_dma_addr;
  os_typed_waiter *wake;
  bool in_use = false;

  if (fb == NULL || os_surface_cpu_addr_uptr(fb) == 0u ||
      !os_handle_unpack(disp.v, &slot, &gen))
    {
      return false;
    }

  /* Hold reg.lock -> session.lock atomically to pin active_ops (including
   * during CLOSING) so close / re-register / family_reset cannot free
   * d->layers while resolving DMA addr and inspecting layer slots.
   */
  rflags = spin_lock_irqsave(&g_display_reg.lock);
  node = os_typed_reg_find_locked(&g_display_reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&g_display_reg.lock, rflags);
      return false;
    }

  d = display_from_sync(OS_CONTAINER_OF(node, os_typed_dev_sync, reg_node));
  priv = dev_priv(d);
  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!disp_is_live_locked(d, priv) ||
      !os_typed_session_has_handle_locked(&priv->sync.session) ||
      priv->sync.session.slot != slot ||
      priv->sync.session.generation != gen ||
      d->hw == NULL ||
      priv->sync.session.active_ops == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_display_reg.lock, rflags);
      return false;
    }
  priv->sync.session.active_ops++;
  master_id = d->hw->dma_master_id;
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_display_reg.lock, rflags);

  /* Resolve bus address outside session.lock to preserve lock ordering. */
  fb_dma_addr = try_resolve_fb_dma_addr(master_id, fb);

  sflags = spin_lock_irqsave(&priv->sync.session.lock);
  if (__atomic_load_n(&d->initialized, __ATOMIC_RELAXED) &&
      os_typed_session_has_handle_locked(&priv->sync.session) &&
      priv->sync.session.generation == gen)
    {
      in_use = fb_in_use_locked(d, fb, fb_dma_addr);
    }
  wake = os_typed_session_leave_op_locked(&priv->sync.session);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  os_typed_wq_post(wake);
  return in_use;
}

os_result os_display_fb_free(os_display disp, os_surface *fb)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  irqstate_t flags;
  uintptr_t fb_dma_addr;
  bool in_use;
  os_result res;

  if (!fb_is_display_eligible(fb) || os_surface_cpu_addr_uptr(fb) == 0u)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (fb->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      return disp_res(OS_BUSY);
    }
  OS_TRY(acquire_active_op(disp, false, false, NULL, &d));

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->op_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      release_active_op(d);
      return res;
    }

  if (fb->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      res = disp_res(OS_BUSY);
      goto out_unlock;
    }

  fb_dma_addr = try_resolve_fb_dma_addr(d->hw->dma_master_id, fb);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  in_use = fb_in_use_locked(d, fb, fb_dma_addr);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = in_use ? disp_res(OS_BUSY)
               : os_surface_free_internal(fb, OS_DOMAIN_DISPLAY);

out_unlock:
  os_typed_pi_lock_release(&priv->op_lock);
  release_active_op(d);
  return res;
}

/* =========================================================================
 * Multi-Layer Atomic Commit (Orthogonal Stage / Clean / Mailbox Helpers)
 * =========================================================================
 */

static os_result display_stage_one_layer(os_display_dev *d,
                                         const os_display_layer_cfg *cfg)
{
  os_display_layer_slot *st;
  uintptr_t cpu_addr = 0u;
  uint32_t used_bytes = 0u;
  uint32_t eff_align = 1u;
  uintptr_t dma_addr = 0u;
  os_rect resolved_dst;
  os_result res;

  if (cfg->layer_index >= 1u &&
      (d->layer_count <= 1u ||
       (d->info.caps & OS_DISPLAY_CAP_OVERLAY) == 0u))
    {
      return disp_res(OS_UNSUPPORTED);
    }
  if (cfg->layer_index >= d->layer_count)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  st = &d->layers[cfg->layer_index].stage;
  if (st->op != (uint8_t)OS_DISPLAY_SLOT_NONE)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->surface == NULL)
    {
      if (cfg->layer_index == 0u || cfg->dirty_count > 0u)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
      st->op = (uint8_t)OS_DISPLAY_SLOT_DISABLE;
      return OS_RESULT_OK;
    }

  if (cfg->blend != OS_DISPLAY_BLEND_PIXEL_ALPHA &&
      cfg->blend != OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA &&
      cfg->blend != OS_DISPLAY_BLEND_CONST_ALPHA)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->layer_index == 0u &&
      (cfg->dst.x != 0u || cfg->dst.y != 0u ||
       cfg->blend != OS_DISPLAY_BLEND_PIXEL_ALPHA ||
       cfg->color_key_enable))
    {
      return disp_res(OS_UNSUPPORTED);
    }

  if (cfg->color_key_enable)
    {
      if (cfg->color_key_rgb888 > 0x00FFFFFFu)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
      if ((d->info.caps & OS_DISPLAY_CAP_COLOR_KEY) == 0u)
        {
          return disp_res(OS_UNSUPPORTED);
        }
    }

  OS_TRY(validate_fb_geometry(d, cfg->surface, &cpu_addr, &used_bytes,
                              &eff_align));
  OS_TRY(validate_dirty_rects(cfg->surface, cfg->dirty_rects,
                              cfg->dirty_count));

  if ((cfg->dst.width == 0u) != (cfg->dst.height == 0u))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  resolved_dst.x = cfg->dst.x;
  resolved_dst.y = cfg->dst.y;
  if (cfg->dst.width == 0u)
    {
      resolved_dst.width = cfg->surface->width;
      resolved_dst.height = cfg->surface->height;
    }
  else
    {
      if (cfg->dst.width != cfg->surface->width ||
          cfg->dst.height != cfg->surface->height)
        {
          return disp_res(OS_UNSUPPORTED);
        }
      resolved_dst.width = cfg->dst.width;
      resolved_dst.height = cfg->dst.height;
    }

  if ((uint32_t)resolved_dst.x + (uint32_t)resolved_dst.width >
        (uint32_t)d->info.width ||
      (uint32_t)resolved_dst.y + (uint32_t)resolved_dst.height >
        (uint32_t)d->info.height)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  res = disp_norm_res(os_dma_resolve_range(d->hw->dma_master_id,
                                           cpu_addr,
                                           (size_t)used_bytes,
                                           OS_MEMORY_ACCESS_READ,
                                           &dma_addr));
  if (res.code != OS_OK)
    {
      return res;
    }
  if ((dma_addr % (uintptr_t)eff_align) != 0u)
    {
      return disp_res(OS_ALIGNMENT_ERROR);
    }

  st->surf = *cfg->surface;
  st->dma_addr = dma_addr;
  st->dst = resolved_dst;
  st->color_key_rgb888 = cfg->color_key_enable ? cfg->color_key_rgb888 : 0u;
  st->blend = cfg->blend;
  st->op = (uint8_t)OS_DISPLAY_SLOT_ENABLE;
  st->opacity = cfg->opacity;
  st->color_key_enable = cfg->color_key_enable;

  if (d->hw->ops->validate_layer != NULL)
    {
      os_display_layer_hw hw_check;
      slot_to_hw(cfg->layer_index, st, &hw_check);
      return disp_norm_res(d->hw->ops->validate_layer(d->hw, &hw_check));
    }

  return OS_RESULT_OK;
}

static os_result display_stage_and_validate(os_display_dev *d,
                                            const os_display_layer_cfg *layers,
                                            uint32_t layer_count)
{
  uint32_t i;

  for (i = 0u; i < layer_count; i++)
    {
      OS_TRY(display_stage_one_layer(d, &layers[i]));
    }
  return OS_RESULT_OK;
}

static os_result display_check_commit_state_locked(
  os_display_dev *d,
  uint32_t start_epoch,
  bool hw_scanout,
  os_display_present_mode mode)
{
  display_sync_priv *priv = dev_priv(d);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_epoch))
    {
      return disp_res(OS_CANCELLED);
    }
  if (d->faulted)
    {
      return disp_res(OS_IO_ERROR);
    }
  if (d->power != OS_DISPLAY_POWER_OFF)
    {
      if (d->layers[0].stage.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE &&
          !fb_matches_latched_l0(d, &d->layers[0].stage.surf))
        {
          return disp_res(OS_CONFIG_CONFLICT);
        }
      if (hw_scanout && mode == OS_DISPLAY_PRESENT_SYNC &&
          (d->pending_active || d->queued_active))
        {
          return disp_res(OS_BUSY);
        }
    }
  return OS_RESULT_OK;
}

/* Deduplicated D-Cache clean outside session.lock (preserves LVGL v9 dirty-band
 * cropping via os_surface_clean_cpu_band when a surface appears once in batch).
 */
static os_result display_clean_layer_caches(os_display_dev *d,
                                            const os_display_layer_cfg *layers,
                                            uint32_t layer_count)
{
  uint32_t i;

  for (i = 0u; i < layer_count; i++)
    {
      os_surface *s = layers[i].surface;
      uint32_t j;
      bool seen_before = false;
      bool shared_later = false;
      const os_rect *rects;
      uint32_t rect_count;
      os_result res;

      if (s == NULL)
        {
          continue;
        }
      for (j = 0u; j < i; j++)
        {
          if (layers[j].surface == s)
            {
              seen_before = true;
              break;
            }
        }
      if (seen_before)
        {
          continue;
        }
      for (j = i + 1u; j < layer_count; j++)
        {
          if (layers[j].surface == s)
            {
              shared_later = true;
              break;
            }
        }

      /* Shared surface in batch: clean full pending CPU band once */
      rects = shared_later ? NULL : layers[i].dirty_rects;
      rect_count = shared_later ? 0u : layers[i].dirty_count;
      res = os_surface_clean_cpu_band(
          s, rects, rect_count,
          (uint32_t)CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS,
          OS_DOMAIN_DISPLAY);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  /* Refresh staged surface snapshots after clean_cpu_band updates row bands */
  for (i = 0u; i < layer_count; i++)
    {
      if (layers[i].surface != NULL)
        {
          d->layers[layers[i].layer_index].stage.surf = *layers[i].surface;
        }
    }
  return OS_RESULT_OK;
}

static os_result display_submit_staged_locked(
  os_display_dev *d,
  os_typed_waiter **out_err_wake,
  os_display_listener **out_err_listener,
  uint32_t *out_err_matched,
  bool *out_fault_woke)
{
  uint32_t k = stage_to_pending_locked(d);
  os_result res;

  if (k == 0u)
    {
      return OS_RESULT_OK;
    }

  d->pending_active = true;
  res = disp_norm_res(d->hw->ops->submit_layers(d->hw, d->submit_buf, k));
  if (res.code != OS_OK)
    {
      clear_all_pending_slots(d);
      if (res.code == OS_IO_ERROR)
        {
          latch_submit_io_fault_locked(d, out_err_wake, out_err_listener,
                                       out_err_matched);
          *out_fault_woke = true;
        }
    }
  return res;
}

static void display_stage_preload_off_locked(os_display_dev *d)
{
  uint8_t idx;

  for (idx = 0u; idx < d->layer_count; idx++)
    {
      uint8_t sop = d->layers[idx].stage.op;
      if (sop == (uint8_t)OS_DISPLAY_SLOT_ENABLE)
        {
          d->layers[idx].queued = d->layers[idx].stage;
        }
      else if (sop == (uint8_t)OS_DISPLAY_SLOT_DISABLE)
        {
          layer_slot_clear(&d->layers[idx].queued);
        }
    }
  recompute_queued_active(d);
}

static void display_queue_mailbox_async_locked(os_display_dev *d)
{
  uint8_t idx;

  for (idx = 0u; idx < d->layer_count; idx++)
    {
      if (d->layers[idx].stage.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
        {
          if (d->layers[idx].queued.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
            {
              d->present_drops = os_typed_sat_add_u32(d->present_drops, 1u);
            }
          d->layers[idx].queued = d->layers[idx].stage;
          d->queued_active = true;
        }
    }
}

static os_result display_commit_push_frame(os_display_dev *d,
                                           const os_display_layer_cfg *layer0,
                                           os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  os_surface *fb = layer0->surface;
  os_result res = os_surface_sync_for_cpu_read(fb, 0u, fb->height,
                                               OS_DOMAIN_DISPLAY);

  if (res.code == OS_OK)
    {
      res = disp_norm_res(d->hw->ops->push_frame(d->hw, fb, layer0->dirty_rects,
                                                 layer0->dirty_count,
                                                 deadline));
    }
  if (res.code == OS_OK)
    {
      irqstate_t flags;
      d->layers[0].stage.surf = *fb;
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      d->layers[0].front = d->layers[0].stage;
      d->frame_count++;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
  return res;
}

static os_result display_commit_mailbox(os_display_dev *d,
                                        const os_display_layer_cfg *layer0,
                                        uint32_t start_epoch,
                                        bool hw_scanout,
                                        os_display_present_mode mode,
                                        os_deadline deadline,
                                        bool *out_op_released)
{
  display_sync_priv *priv = dev_priv(d);
  display_seq_waiter sync_waiter;
  bool sync_waiter_inited = false;
  os_display_listener *err_listener = NULL;
  uint32_t err_matched = 0u;
  os_typed_waiter *err_wake = NULL;
  bool fault_woke = false;
  irqstate_t flags;
  os_result res;

  *out_op_released = false;
  if (hw_scanout && mode == OS_DISPLAY_PRESENT_SYNC)
    {
      sync_waiter.target_seq = 0u;
      sync_waiter.reached_seq = 0u;
      sync_waiter.result_code = 0u;
      if (!os_typed_waiter_init(&sync_waiter.base, 0u))
        {
          return disp_res(OS_NO_MEMORY);
        }
      sync_waiter_inited = true;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = display_check_commit_state_locked(d, start_epoch, hw_scanout, mode);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      goto out_cleanup;
    }

  if (d->power == OS_DISPLAY_POWER_OFF)
    {
      display_stage_preload_off_locked(d);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      goto out_cleanup;
    }

  if (!hw_scanout)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = display_commit_push_frame(d, layer0, deadline);
      goto out_cleanup;
    }

  if (mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      if (!d->pending_active)
        {
          res = display_submit_staged_locked(d, &err_wake, &err_listener,
                                             &err_matched, &fault_woke);
        }
      else
        {
          display_queue_mailbox_async_locked(d);
          res = OS_RESULT_OK;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      goto out_cleanup;
    }

  /* HW_SCANOUT OS_DISPLAY_PRESENT_SYNC */
  {
    uint64_t target_seq = d->reload_seq + 1u;

    res = display_submit_staged_locked(d, &err_wake, &err_listener,
                                       &err_matched, &fault_woke);
    if (res.code != OS_OK)
      {
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        goto out_cleanup;
      }

    sync_waiter.target_seq = target_seq;
    os_typed_wq_push_head_locked(&priv->reload_waiters, &sync_waiter.base);
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    clear_all_stage_slots(d);
    os_typed_pi_lock_release(&priv->op_lock);
    *out_op_released = true;
    return wait_linked_seq_waiter(d, &priv->reload_waiters, &sync_waiter,
                                  NULL, deadline);
  }

out_cleanup:
  if (sync_waiter_inited)
    {
      os_typed_waiter_destroy(&sync_waiter.base);
    }
  clear_all_stage_slots(d);
  os_typed_pi_lock_release(&priv->op_lock);
  *out_op_released = true;
  if (fault_woke)
    {
      os_typed_wq_post(err_wake);
      invoke_acquired_listener(d, err_listener, err_matched);
    }
  return res;
}

os_result os_display_commit(os_display disp,
                            const os_display_layer_cfg *layers,
                            uint32_t layer_count,
                            os_display_present_mode mode,
                            os_deadline deadline)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  irqstate_t flags;
  uint32_t start_epoch = 0u;
  bool hw_scanout;
  bool op_released = false;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (layers == NULL || layer_count == 0u ||
      (mode != OS_DISPLAY_PRESENT_SYNC && mode != OS_DISPLAY_PRESENT_ASYNC))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_active_op(disp, false, false, &start_epoch, &d));

  priv = dev_priv(d);
  hw_scanout = (d->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;

  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_aborted_locked(&priv->sync.session, start_epoch))
        {
          res = disp_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_active_op(d);
      return res;
    }

  clear_all_stage_slots(d);
  if (!hw_scanout && mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      res = disp_res(OS_UNSUPPORTED);
      goto out_unlock;
    }

  /* Phase 1: Full-batch atomic pre-validation & staging (zero side effects) */
  res = display_stage_and_validate(d, layers, layer_count);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  /* Phase 2: Fast state pre-check under session.lock BEFORE D-Cache clean */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = display_check_commit_state_locked(d, start_epoch, hw_scanout, mode);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  /* Phase 3: Deduplicated D-Cache clean outside session.lock */
  if (hw_scanout)
    {
      res = display_clean_layer_caches(d, layers, layer_count);
      if (res.code != OS_OK)
        {
          goto out_unlock;
        }
    }

  /* Phase 4: Re-check under session.lock and commit atomically */
  res = display_commit_mailbox(d, &layers[0], start_epoch, hw_scanout, mode,
                               deadline, &op_released);

out_unlock:
  if (!op_released)
    {
      clear_all_stage_slots(d);
      os_typed_pi_lock_release(&priv->op_lock);
    }
  release_active_op(d);
  return res;
}

os_result os_display_present(os_display disp,
                             os_surface *fb,
                             const os_rect *dirty_rects,
                             uint32_t dirty_count,
                             os_display_present_mode mode,
                             os_deadline deadline)
{
  os_display_layer_cfg cfg;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (fb == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  memset(&cfg, 0, sizeof(cfg));
  cfg.surface = fb;
  cfg.dirty_rects = dirty_rects;
  cfg.dirty_count = dirty_count;
  cfg.layer_index = 0u;
  cfg.blend = OS_DISPLAY_BLEND_PIXEL_ALPHA;

  return os_display_commit(disp, &cfg, 1u, mode, deadline);
}

os_result os_display_wait_vsync(os_display disp,
                                uint64_t *out_vsync_seq,
                                os_deadline deadline)
{
  os_display_dev *d = NULL;
  uint32_t start_epoch = 0u;
  os_result res;

  OS_TRY(acquire_active_op(disp, false, false, &start_epoch, &d));
  if ((d->info.caps & OS_DISPLAY_CAP_VSYNC) == 0u)
    {
      release_active_op(d);
      return disp_res(OS_UNSUPPORTED);
    }

  res = wait_vsync_internal(d, start_epoch, out_vsync_seq, deadline);
  release_active_op(d);
  return res;
}

os_result os_display_set_listener(os_display disp,
                                  os_display_listener *listener,
                                  uint32_t event_mask)
{
  bool detach_only = (listener == NULL ||
                      (event_mask & (uint32_t)OS_DISPLAY_EV_ALL) == 0u);
  display_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (listener != NULL && listener->on_event == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_display_reg, disp.v, detach_only,
                                   OS_DOMAIN_DISPLAY, &g_display_listener_ops,
                                   &ctx.base);
}

/* =========================================================================
 * Backend ISR Notification Hooks (Zero-Blocking, Session-Lock Re-Checked)
 * =========================================================================
 */

static os_display_dev *display_isr_lock_backend(os_display_backend *backend,
                                                irqstate_t *out_flags)
{
  os_display_dev *d;
  display_sync_priv *priv;
  irqstate_t flags;

  if (backend == NULL)
    {
      return NULL;
    }

  d = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (!disp_is_initialized_acq(d))
    {
      return NULL;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!disp_is_live_locked(d, priv) || d->hw != backend)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return NULL;
    }

  *out_flags = flags;
  return d;
}

void os_display_backend_on_vsync(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_priv *priv;
  os_display_listener *listener;
  uint32_t matched = 0u;
  os_typed_waiter *vsync_wake;
  irqstate_t flags = 0u;

  d = display_isr_lock_backend(backend, &flags);
  if (d == NULL)
    {
      return;
    }

  priv = dev_priv(d);
  d->vsync_seq++;
  d->vsync_count++;
  vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters,
                                         false, d->vsync_seq, OS_OK);
  listener = acquire_listener_locked(d, OS_DISPLAY_EV_VSYNC, &matched);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(vsync_wake);
  invoke_acquired_listener(d, listener, matched);
}

void os_display_backend_on_reload_done(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_priv *priv;
  os_display_listener *listener;
  uint32_t matched = 0u;
  uint32_t ev = OS_DISPLAY_EV_RELOAD_DONE;
  os_typed_waiter *reload_wake;
  os_typed_waiter *vsync_wake = NULL;
  irqstate_t flags = 0u;

  d = display_isr_lock_backend(backend, &flags);
  if (d == NULL)
    {
      return;
    }

  priv = dev_priv(d);
  if (d->pending_active && d->layers != NULL)
    {
      uint8_t idx;

      for (idx = 0u; idx < d->layer_count; idx++)
        {
          uint8_t pop = d->layers[idx].pending.op;
          if (pop == (uint8_t)OS_DISPLAY_SLOT_ENABLE)
            {
              d->layers[idx].front = d->layers[idx].pending;
              layer_slot_clear(&d->layers[idx].pending);
            }
          else if (pop == (uint8_t)OS_DISPLAY_SLOT_DISABLE)
            {
              layer_slot_clear(&d->layers[idx].front);
              layer_slot_clear(&d->layers[idx].pending);
            }
        }
      d->pending_active = false;
      d->reload_seq++;
      d->frame_count++;

      if (d->queued_active &&
          !os_typed_session_is_closing_locked(&priv->sync.session) &&
          !d->faulted && d->power != OS_DISPLAY_POWER_OFF &&
          d->hw != NULL && d->hw->ops != NULL &&
          d->hw->ops->submit_layers != NULL)
        {
          uint32_t k = 0u;

          for (idx = 0u; idx < d->layer_count; idx++)
            {
              if (d->layers[idx].queued.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
                {
                  d->layers[idx].pending = d->layers[idx].queued;
                  layer_slot_clear(&d->layers[idx].queued);
                  slot_to_hw(idx, &d->layers[idx].pending, &d->submit_buf[k]);
                  k++;
                }
            }
          d->queued_active = false;

          if (k > 0u)
            {
              os_result sub_res;

              d->pending_active = true;
              sub_res = d->hw->ops->submit_layers(d->hw, d->submit_buf, k);
              if (sub_res.code != OS_OK)
                {
                  clear_all_pending_slots(d);
                  d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count,
                                                           1u);
                  if (sub_res.code == OS_IO_ERROR)
                    {
                      d->faulted = true;
                      ev |= OS_DISPLAY_EV_ERROR;
                      vsync_wake = detach_seq_waiters_locked(
                          &priv->vsync_waiters, true, 0u, OS_IO_ERROR);
                    }
                }
            }
        }
    }

  listener = acquire_listener_locked(d, ev, &matched);
  reload_wake = detach_seq_waiters_locked(&priv->reload_waiters,
                                          d->faulted,
                                          d->reload_seq,
                                          OS_IO_ERROR);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(reload_wake);
  os_typed_wq_post(vsync_wake);
  invoke_acquired_listener(d, listener, matched);
}

void os_display_backend_on_error(os_display_backend *backend,
                                 bool underrun,
                                 bool transfer_error)
{
  os_display_dev *d;
  display_sync_priv *priv;
  os_display_listener *listener;
  uint32_t matched = 0u;
  uint32_t ev = 0u;
  os_typed_waiter *wake = NULL;
  irqstate_t flags = 0u;

  d = display_isr_lock_backend(backend, &flags);
  if (d == NULL)
    {
      return;
    }

  priv = dev_priv(d);
  if (underrun)
    {
      d->underrun_count = os_typed_sat_add_u32(d->underrun_count, 1u);
      ev |= OS_DISPLAY_EV_UNDERRUN;
    }
  if (transfer_error)
    {
      d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count, 1u);
      d->faulted = true;
      ev |= OS_DISPLAY_EV_ERROR;
      wake = detach_all_seq_waiters_locked(priv, OS_IO_ERROR);
    }
  listener = acquire_listener_locked(d, ev, &matched);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  invoke_acquired_listener(d, listener, matched);
}
