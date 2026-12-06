#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/backend/display_storage.h>
#include <nuttx/typed/display.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <string.h>

#ifndef CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS
#  define CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS 16u
#endif

typedef struct display_sync_state
{
  mutex_t         op_mutex;
  sem_t           reload_sem;
  sem_t           vsync_sem;
  sem_t           quiesce_sem;
  spinlock_t      irq_lock;
  os_display_dev *next_dev;
  uint32_t        abort_epoch;
  uint32_t        reload_waiters;
  uint32_t        vsync_waiters;
} display_sync_state;

_Static_assert(sizeof(display_sync_state) <=
               sizeof(((struct os_display_dev *)0)->sync_storage),
               "os_display_dev.sync_storage too small for display_sync_state");
_Static_assert(_Alignof(display_sync_state) <= _Alignof(uint64_t),
               "os_display_dev.sync_storage alignment mismatch");

static spinlock_t g_display_list_lock = SP_UNLOCKED;
static os_display_dev *g_display_head;
static uint16_t g_next_display_slot;

/* =========================================================================
 * Core Inline Helpers & Mailbox Slot Management
 * =========================================================================
 */

static inline os_result disp_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_DISPLAY, 0u, 0u);
}

static inline display_sync_state *dev_priv(os_display_dev *d)
{
  return (display_sync_state *)(uintptr_t)d->sync_storage;
}

static inline bool fb_slot_valid(const os_display_fb *slot)
{
  return slot->_cpu_addr != NULL;
}

static inline void fb_slot_clear(os_display_fb *slot)
{
  memset(slot, 0, sizeof(*slot));
}

static inline void fb_clear_all_slots(os_display_dev *d)
{
  fb_slot_clear(&d->fb_front);
  fb_slot_clear(&d->fb_pending);
  fb_slot_clear(&d->fb_queued);
}

static inline const os_display_fb *active_latched_fb(const os_display_dev *d)
{
  if (fb_slot_valid(&d->fb_front))
    {
      return &d->fb_front;
    }
  return fb_slot_valid(&d->fb_pending) ? &d->fb_pending : NULL;
}

static bool fb_matches_latched(const os_display_dev *d, const os_display_fb *fb)
{
  const os_display_fb *latched = active_latched_fb(d);

  return latched == NULL ||
         (fb->width == latched->width &&
          fb->height == latched->height &&
          fb->stride_bytes == latched->stride_bytes &&
          fb->format == latched->format);
}

static bool fb_slot_matches(const os_display_fb *slot, const os_display_fb *fb)
{
  return fb_slot_valid(slot) && fb != NULL && fb->_cpu_addr != NULL &&
         (slot->_cpu_addr == fb->_cpu_addr ||
          (fb->_dma_addr != 0u && slot->_dma_addr == fb->_dma_addr));
}

static bool fb_in_use_locked(const os_display_dev *d, const os_display_fb *fb)
{
  return fb_slot_matches(&d->fb_front, fb) ||
         fb_slot_matches(&d->fb_pending, fb) ||
         fb_slot_matches(&d->fb_queued, fb);
}

static void fb_fill_desc(os_display_fb *out_fb,
                         uint8_t *cpu_addr,
                         uintptr_t dma_addr,
                         uint32_t size_bytes,
                         uint32_t stride_bytes,
                         uint16_t width,
                         uint16_t height,
                         os_display_pixel_format fmt,
                         uint8_t flags)
{
  out_fb->_cpu_addr = cpu_addr;
  out_fb->_dma_addr = dma_addr;
  out_fb->size_bytes = size_bytes;
  out_fb->stride_bytes = stride_bytes;
  out_fb->width = width;
  out_fb->height = height;
  out_fb->format = fmt;
  out_fb->flags = flags;
  out_fb->_domain = OS_DISPLAY_FB_DOMAIN_CLEAN;
  out_fb->_cpu_mapped = false;
}

static uint32_t display_effective_align(const os_display_dev *d)
{
  uint32_t align = d->info.fb_align_bytes > 1u ? (uint32_t)d->info.fb_align_bytes : 1u;
  uint32_t dma_align = os_typed_dma_align_bytes();
  uint32_t p = 1u;

  if (dma_align > align)
    {
      align = dma_align;
    }
  if (align <= 1u || (align & (align - 1u)) == 0u)
    {
      return align;
    }
  while (p < align && p <= (UINT32_MAX / 2u))
    {
      p <<= 1u;
    }
  return p >= align ? p : 0u;
}

/* =========================================================================
 * Device Lookup, Locking, Active-Op Tracking & Unified Waiters
 * =========================================================================
 */

static os_display_dev *find_dev_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_display_list_lock);
  os_display_dev *cur = g_display_head;

  while (cur != NULL && cur->slot_index != slot)
    {
      cur = dev_priv(cur)->next_dev;
    }
  spin_unlock_irqrestore(&g_display_list_lock, flags);
  return cur;
}

static os_display_dev *lock_open_dev(os_display handle,
                                     bool allow_closing,
                                     irqstate_t *out_flags)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_display_dev *d;
  display_sync_state *priv;
  irqstate_t flags;

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return NULL;
    }
  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return NULL;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  if (!d->open || (!allow_closing && d->closing) || d->generation != gen)
    {
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      return NULL;
    }
  *out_flags = flags;
  return d;
}

static os_result acquire_active_op(os_display handle,
                                   bool allow_isr,
                                   os_display_dev **out_dev)
{
  irqstate_t flags;
  os_display_dev *d;

  *out_dev = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  d = lock_open_dev(handle, false, &flags);
  if (d == NULL)
    {
      return disp_res(OS_NOT_FOUND);
    }
  d->active_ops++;
  spin_unlock_irqrestore(&dev_priv(d)->irq_lock, flags);
  *out_dev = d;
  return OS_RESULT_OK;
}

static void release_active_op(os_display_dev *d)
{
  display_sync_state *priv = dev_priv(d);
  irqstate_t flags = spin_lock_irqsave(&priv->irq_lock);
  uint32_t waiters = 0u;

  if (d->active_ops > 0u)
    {
      d->active_ops--;
    }
  if (d->active_ops == 0u && d->quiesce_waiters > 0u)
    {
      waiters = d->quiesce_waiters;
      d->quiesce_waiters = 0u;
    }
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  if (waiters > 0u)
    {
      os_typed_sem_post_n(&priv->quiesce_sem, waiters);
    }
}

static void wake_waiters(display_sync_state *priv,
                         uint32_t reload_w,
                         uint32_t vsync_w)
{
  if (reload_w > 0u)
    {
      os_typed_sem_post_n(&priv->reload_sem, reload_w);
    }
  if (vsync_w > 0u)
    {
      os_typed_sem_post_n(&priv->vsync_sem, vsync_w);
    }
}

static os_result wait_seq_loop(os_display_dev *d,
                               sem_t *sem,
                               uint32_t *waiters_ptr,
                               const uint64_t *seq_ptr,
                               uint64_t target_seq,
                               uint32_t start_epoch,
                               uint64_t *out_seq,
                               os_deadline deadline)
{
  display_sync_state *priv = dev_priv(d);
  os_result res;

  for (;;)
    {
      os_result wait_res = os_typed_sem_wait_deadline(sem, deadline,
                                                      OS_DOMAIN_DISPLAY);
      irqstate_t flags = spin_lock_irqsave(&priv->irq_lock);

      if (d->closing || priv->abort_epoch != start_epoch ||
          d->power == OS_DISPLAY_POWER_OFF)
        {
          res = disp_res(OS_CANCELLED);
        }
      else if (d->faulted)
        {
          res = disp_res(OS_IO_ERROR);
        }
      else if (*seq_ptr >= target_seq)
        {
          if (out_seq != NULL)
            {
              *out_seq = *seq_ptr;
            }
          res = OS_RESULT_OK;
        }
      else if (wait_res.code != OS_OK)
        {
          res = os_typed_norm_res(wait_res, OS_DOMAIN_DISPLAY);
        }
      else
        {
          spin_unlock_irqrestore(&priv->irq_lock, flags);
          continue;
        }

      if (*waiters_ptr > 0u)
        {
          (*waiters_ptr)--;
        }
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      return res;
    }
}

static os_result wait_vsync_internal(os_display_dev *d,
                                     uint32_t start_epoch,
                                     uint64_t *out_vsync_seq,
                                     os_deadline deadline)
{
  display_sync_state *priv = dev_priv(d);
  irqstate_t flags = spin_lock_irqsave(&priv->irq_lock);
  uint64_t target_seq;

  if (d->closing || priv->abort_epoch != start_epoch ||
      d->power == OS_DISPLAY_POWER_OFF)
    {
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      return disp_res(OS_CANCELLED);
    }
  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      return disp_res(OS_IO_ERROR);
    }
  if (priv->vsync_waiters == 0u)
    {
      os_typed_sem_drain(&priv->vsync_sem);
    }
  target_seq = d->vsync_seq + 1u;
  priv->vsync_waiters++;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  return wait_seq_loop(d, &priv->vsync_sem, &priv->vsync_waiters,
                       &d->vsync_seq, target_seq, start_epoch,
                       out_vsync_seq, deadline);
}

/* =========================================================================
 * Auxiliary PWM / GPIO Backlight & Reset Helpers (2 Consolidated Guards)
 * =========================================================================
 */

#if !defined(__NuttX__) || defined(CONFIG_OS_PWM)
static os_result display_pwm_open(os_display_dev *d)
{
  os_result res = os_typed_norm_res(
      os_pwm_open_device(d->config.backlight_dev, &d->bl_pwm),
      OS_DOMAIN_DISPLAY);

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
  if (!enable || brightness_ppm == 0u)
    {
      (void)os_pwm_set_duty_ppm(d->bl_pwm, 0u);
      return os_typed_norm_res(os_pwm_stop(d->bl_pwm), OS_DOMAIN_DISPLAY);
    }
  os_result res = os_pwm_set_duty_ppm(d->bl_pwm, brightness_ppm);
  return res.code != OS_OK
           ? os_typed_norm_res(res, OS_DOMAIN_DISPLAY)
           : os_typed_norm_res(os_pwm_start(d->bl_pwm), OS_DOMAIN_DISPLAY);
}

static void display_pwm_close(os_display_dev *d)
{
  if (d->bl_pwm.v != 0u)
    {
      (void)os_pwm_close(d->bl_pwm);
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

static void display_pwm_close(os_display_dev *d)
{
  (void)d;
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_GPIO)
static os_result display_gpio_open(const os_device_desc *dev, os_gpio *out)
{
  return os_typed_norm_res(os_gpio_open_device(dev, out), OS_DOMAIN_DISPLAY);
}

static os_result display_gpio_set(os_gpio h, os_gpio_level lvl)
{
  return os_typed_norm_res(os_gpio_write(h, lvl), OS_DOMAIN_DISPLAY);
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
      os_typed_sleep_us((uint32_t)d->config.reset_pulse_ms * 1000u);
    }
  if (res.code == OS_OK)
    {
      res = display_gpio_set(d->reset_gpio, OS_GPIO_INACTIVE);
    }
  if (res.code == OS_OK && d->config.reset_settle_ms > 0u)
    {
      os_typed_sleep_us((uint32_t)d->config.reset_settle_ms * 1000u);
    }
  return res;
}

static void display_close_aux_devices(os_display_dev *d, os_deadline deadline)
{
  (void)display_apply_backlight(d, false, 0u);
  display_pwm_close(d);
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
                                      const uint8_t *cpu_addr,
                                      uint32_t size_bytes,
                                      uint32_t stride_bytes,
                                      uint16_t width,
                                      uint16_t height,
                                      os_display_pixel_format fmt,
                                      uint32_t *out_eff_align)
{
  uint32_t bpp = os_display_format_bpp(fmt);
  uint32_t eff_align;

  if (cpu_addr == NULL || size_bytes == 0u || stride_bytes == 0u ||
      width == 0u || height == 0u)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (bpp == 0u || (d->info.supported_formats & OS_DISPLAY_FMT_BIT(fmt)) == 0u)
    {
      return disp_res(OS_UNSUPPORTED);
    }
  if (width > d->info.width || height > d->info.height ||
      stride_bytes < (uint32_t)width * bpp ||
      stride_bytes > (UINT32_MAX / (uint32_t)height) ||
      size_bytes < stride_bytes * (uint32_t)height)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  eff_align = display_effective_align(d);
  if (eff_align == 0u)
    {
      return disp_res(OS_NO_MEMORY);
    }
  if (((uintptr_t)cpu_addr % (uintptr_t)eff_align) != 0u ||
      (stride_bytes % eff_align) != 0u)
    {
      return disp_res(OS_ALIGNMENT_ERROR);
    }
  if (out_eff_align != NULL)
    {
      *out_eff_align = eff_align;
    }
  return OS_RESULT_OK;
}

static os_result validate_dirty_rects(const os_display_fb *fb,
                                      const os_display_rect *dirty_rects,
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
      const os_display_rect *r = &dirty_rects[i];
      if (r->width == 0u || r->height == 0u ||
          (uint32_t)r->x + (uint32_t)r->width > (uint32_t)fb->width ||
          (uint32_t)r->y + (uint32_t)r->height > (uint32_t)fb->height)
        {
          return disp_res(OS_INVALID_ARGUMENT);
        }
    }
  return OS_RESULT_OK;
}

static os_result sync_fb_cpu_dirty_for_scanout(os_display_fb *fb,
                                               const os_display_rect *dirty_rects,
                                               uint32_t dirty_count)
{
  os_result res;

  if (!fb->_cpu_mapped && fb->_domain != OS_DISPLAY_FB_DOMAIN_CPU_DIRTY)
    {
      return OS_RESULT_OK;
    }
  if (dirty_count == 0u || dirty_count > (uint32_t)CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS)
    {
      size_t frame_bytes = (size_t)fb->stride_bytes * (size_t)fb->height;
      res = os_dma_sync_range((uintptr_t)fb->_cpu_addr, frame_bytes, OS_DMA_SYNC_CLEAN);
      if (res.code != OS_OK)
        {
          return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
        }
    }
  else
    {
      uint32_t i;
      for (i = 0u; i < dirty_count; i++)
        {
          uintptr_t addr = (uintptr_t)fb->_cpu_addr +
                           (size_t)dirty_rects[i].y * (size_t)fb->stride_bytes;
          size_t len = (size_t)dirty_rects[i].height * (size_t)fb->stride_bytes;
          res = os_dma_sync_range(addr, len, OS_DMA_SYNC_CLEAN);
          if (res.code != OS_OK)
            {
              return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
            }
        }
    }

  if (!fb->_cpu_mapped)
    {
      fb->_domain = OS_DISPLAY_FB_DOMAIN_CLEAN;
    }
  return OS_RESULT_OK;
}

static os_result sync_fb_hw_dirty_for_cpu_read(os_display_fb *fb)
{
  if (!fb->_cpu_mapped && fb->_domain == OS_DISPLAY_FB_DOMAIN_HW_DIRTY)
    {
      size_t frame_bytes = (size_t)fb->stride_bytes * (size_t)fb->height;
      os_result res = os_dma_sync_range((uintptr_t)fb->_cpu_addr, frame_bytes,
                                        OS_DMA_SYNC_INVALIDATE);
      if (res.code != OS_OK)
        {
          return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
        }
      fb->_domain = OS_DISPLAY_FB_DOMAIN_CLEAN;
    }
  return OS_RESULT_OK;
}

static os_result call_stop_scanout(os_display_dev *d, os_deadline deadline)
{
  if (d->hw->ops->stop_scanout == NULL)
    {
      return OS_RESULT_OK;
    }
  return os_typed_norm_res(d->hw->ops->stop_scanout(d->hw, deadline),
                           OS_DOMAIN_DISPLAY);
}

static os_result call_start_scanout(os_display_dev *d,
                                    os_display_fb *initial_fb,
                                    os_deadline deadline)
{
  bool hw_scanout = (d->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;

  if (!hw_scanout && initial_fb != NULL)
    {
      os_result res = sync_fb_hw_dirty_for_cpu_read(initial_fb);
      if (res.code != OS_OK)
        {
          return res;
        }
    }
  if (d->hw->ops->start_scanout != NULL)
    {
      return os_typed_norm_res(
          d->hw->ops->start_scanout(d->hw, initial_fb, d->config.default_bg_rgb888),
          OS_DOMAIN_DISPLAY);
    }
  if (initial_fb != NULL && d->hw->ops->push_frame != NULL)
    {
      return os_typed_norm_res(
          d->hw->ops->push_frame(d->hw, initial_fb, NULL, 0u, deadline),
          OS_DOMAIN_DISPLAY);
    }
  return OS_RESULT_OK;
}

/* Shared power-OFF & power-ON rollback sequence (caller holds op_mutex):
 * Transitions power -> OFF, wakes all blocked reload/vsync waiters BEFORE
 * stop_scanout(), clears all slots, and optionally restores preloaded_fb.
 */
static os_result abort_and_stop_scanout(os_display_dev *d,
                                        os_deadline deadline,
                                        bool clear_fault,
                                        const os_display_fb *restore_preload)
{
  display_sync_state *priv = dev_priv(d);
  irqstate_t flags;
  bool was_active;
  uint32_t reload_w;
  uint32_t vsync_w;
  os_result stop_res = OS_RESULT_OK;

  flags = spin_lock_irqsave(&priv->irq_lock);
  was_active = (d->power != OS_DISPLAY_POWER_OFF || d->faulted);
  d->power = OS_DISPLAY_POWER_OFF;
  fb_slot_clear(&d->fb_queued);
  priv->abort_epoch++;
  reload_w = priv->reload_waiters;
  vsync_w = priv->vsync_waiters;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  wake_waiters(priv, reload_w, vsync_w);

  if (was_active)
    {
      stop_res = call_stop_scanout(d, deadline);
    }

  flags = spin_lock_irqsave(&priv->irq_lock);
  d->power = OS_DISPLAY_POWER_OFF;
  fb_clear_all_slots(d);
  if (clear_fault)
    {
      d->faulted = false;
    }
  if (restore_preload != NULL)
    {
      d->fb_queued = *restore_preload;
    }
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  return stop_res;
}

/* =========================================================================
 * Family Registration & Boot Reset
 * =========================================================================
 */

void os_display_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_display_list_lock);
  os_display_dev *cur = g_display_head;

  g_display_head = NULL;
  g_next_display_slot = 0u;
  spin_unlock_irqrestore(&g_display_list_lock, flags);

  while (cur != NULL)
    {
      display_sync_state *priv = dev_priv(cur);
      os_display_dev *next = priv->next_dev;

      if (cur->initialized)
        {
          if (cur->open)
            {
              (void)display_apply_backlight(cur, false, 0u);
              if (cur->hw != NULL && cur->hw->ops != NULL)
                {
                  if (cur->power != OS_DISPLAY_POWER_OFF || cur->faulted)
                    {
                      (void)call_stop_scanout(cur, OS_DEADLINE_IMMEDIATE);
                    }
                  if (cur->hw->ops->session_close != NULL)
                    {
                      cur->hw->ops->session_close(cur->hw);
                    }
                }
              display_close_aux_devices(cur, OS_DEADLINE_IMMEDIATE);
            }
          if (cur->hw != NULL)
            {
              cur->hw->owner = NULL;
            }
          nxsem_destroy(&priv->reload_sem);
          nxsem_destroy(&priv->vsync_sem);
          nxsem_destroy(&priv->quiesce_sem);
          nxmutex_destroy(&priv->op_mutex);

          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
          cur->closing = false;
          cur->faulted = false;
          cur->power = OS_DISPLAY_POWER_OFF;
          fb_clear_all_slots(cur);
          cur->listener = NULL;
          cur->listener_mask = 0u;
          priv->next_dev = NULL;
        }
      cur = next;
    }
}

os_result os_display_register_device(const os_device_desc *dev,
                                     os_display_backend *backend)
{
  os_display_dev *d;
  const os_display_family_config_t *fcfg;
  const os_display_backend_ops *ops;
  display_sync_state *priv;
  irqstate_t flags;
  bool hw_scanout;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_DISPLAY || backend == NULL || backend->ops == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  ops = backend->ops;
  hw_scanout = (backend->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;
  if (hw_scanout
        ? (ops->start_scanout == NULL || ops->stop_scanout == NULL ||
           ops->submit_scanout == NULL)
        : (ops->push_frame == NULL))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_display_family_config_t *)(uintptr_t)dev->family_config;
  if (backend->info.width == 0u || backend->info.height == 0u ||
      os_display_format_bpp(backend->info.default_format) == 0u ||
      (backend->info.supported_formats &
       OS_DISPLAY_FMT_BIT(backend->info.default_format)) == 0u ||
      backend->info.max_layers == 0u ||
      (backend->info.fb_align_bytes != 0u &&
       (backend->info.fb_align_bytes & (backend->info.fb_align_bytes - 1u)) != 0u) ||
      backend->dma_master_id >= 64u ||
      fcfg->default_brightness_ppm > OS_DISPLAY_BRIGHTNESS_MAX_PPM ||
      (fcfg->reset_gpio_dev != NULL && fcfg->reset_gpio_dev->family != OS_FAMILY_GPIO) ||
      (fcfg->backlight_dev != NULL &&
       fcfg->backlight_dev->family != OS_FAMILY_PWM &&
       fcfg->backlight_dev->family != OS_FAMILY_GPIO))
    {
      return disp_res(OS_CONFIG_CONFLICT);
    }

  d = (os_display_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      nxmutex_init(&priv->op_mutex);
      nxsem_init(&priv->reload_sem, 0, 0);
      nxsem_init(&priv->vsync_sem, 0, 0);
      nxsem_init(&priv->quiesce_sem, 0, 0);
      nxsem_set_protocol(&priv->reload_sem, SEM_PRIO_NONE);
      nxsem_set_protocol(&priv->vsync_sem, SEM_PRIO_NONE);
      nxsem_set_protocol(&priv->quiesce_sem, SEM_PRIO_NONE);
      spin_lock_init(&priv->irq_lock);
      d->generation = 1u;
      d->initialized = true;
    }

  d->dev = dev;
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
  d->brightness_ppm = fcfg->default_brightness_ppm;
  d->power = OS_DISPLAY_POWER_OFF;
  backend->owner = d;

  flags = spin_lock_irqsave(&g_display_list_lock);
  if (!d->registered)
    {
      os_display_dev *it = g_display_head;
      while (it != NULL && it != d)
        {
          it = dev_priv(it)->next_dev;
        }
      if (it == NULL)
        {
          d->slot_index = g_next_display_slot++;
          priv->next_dev = g_display_head;
          g_display_head = d;
        }
      d->registered = true;
    }
  spin_unlock_irqrestore(&g_display_list_lock, flags);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Lifecycle: open / open_path / open_device / close / abort
 * =========================================================================
 */

os_result os_display_open_device(const struct os_device_desc *dev,
                                 os_display *out)
{
  os_display_dev *d;
  display_sync_state *priv;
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
  if (up_interrupt_context())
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
  if (!d->initialized || !d->registered || d->hw == NULL || d->hw->ops == NULL)
    {
      return disp_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  nxmutex_lock(&priv->op_mutex);

  flags = spin_lock_irqsave(&priv->irq_lock);
  if (d->open || d->closing)
    {
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      nxmutex_unlock(&priv->op_mutex);
      return disp_res(OS_BUSY);
    }
  d->open = true;
  d->closing = true;
  d->faulted = false;
  d->power = OS_DISPLAY_POWER_OFF;
  d->brightness_ppm = d->config.default_brightness_ppm;
  fb_clear_all_slots(d);
  d->listener = NULL;
  d->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  /* Deferred CRefNode open of backlight and reset GPIO (never in probe!) */
  res = display_open_aux_devices(d);
  if (res.code == OS_OK && d->hw->ops->session_open != NULL)
    {
      res = os_typed_norm_res(d->hw->ops->session_open(d->hw), OS_DOMAIN_DISPLAY);
      if (res.code != OS_OK)
        {
          display_close_aux_devices(d, OS_DEADLINE_IMMEDIATE);
        }
    }

  flags = spin_lock_irqsave(&priv->irq_lock);
  d->closing = false;
  if (res.code != OS_OK)
    {
      d->open = false;
    }
  else
    {
      if (d->generation == 0u)
        {
          d->generation = 1u;
        }
      out->v = os_handle_pack(d->slot_index, d->generation);
    }
  spin_unlock_irqrestore(&priv->irq_lock, flags);
  nxmutex_unlock(&priv->op_mutex);
  return res;
}

os_result os_display_open(const os_display_alias *alias, os_display *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_DISPLAY_INVALID;
    }
  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_DISPLAY, &dev);
  return res.code != OS_OK ? disp_res(res.code) : os_display_open_device(dev, out);
}

os_result os_display_open_path(const char *path, os_display *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_DISPLAY_INVALID;
    }
  if (path == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_DISPLAY, &dev);
  return res.code != OS_OK ? disp_res(res.code) : os_display_open_device(dev, out);
}

os_result os_display_abort(os_display disp)
{
  irqstate_t flags;
  os_display_dev *d = lock_open_dev(disp, false, &flags);
  display_sync_state *priv;
  uint32_t reload_w;
  uint32_t vsync_w;

  if (d == NULL)
    {
      return disp_res(OS_NOT_FOUND);
    }
  priv = dev_priv(d);
  priv->abort_epoch++;
  reload_w = priv->reload_waiters;
  vsync_w = priv->vsync_waiters;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  wake_waiters(priv, reload_w, vsync_w);
  return OS_RESULT_OK;
}

os_result os_display_close(os_display disp, os_deadline deadline)
{
  irqstate_t flags;
  os_display_dev *d;
  display_sync_state *priv;
  uint32_t reload_w;
  uint32_t vsync_w;
  os_result stop_res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  d = lock_open_dev(disp, false, &flags);
  if (d == NULL)
    {
      return disp_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  d->closing = true;
  priv->abort_epoch++;
  fb_slot_clear(&d->fb_queued);
  d->listener = NULL;
  d->listener_mask = 0u;
  reload_w = priv->reload_waiters;
  vsync_w = priv->vsync_waiters;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  wake_waiters(priv, reload_w, vsync_w);

  /* Drain active ops before tearing down handle */
  for (;;)
    {
      bool busy;
      os_result wres;

      flags = spin_lock_irqsave(&priv->irq_lock);
      busy = (d->active_ops > 0u);
      if (busy)
        {
          d->quiesce_waiters++;
        }
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      if (!busy)
        {
          break;
        }

      wres = os_typed_sem_wait_deadline(&priv->quiesce_sem, deadline,
                                        OS_DOMAIN_DISPLAY);
      if (wres.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->irq_lock);
          if (d->quiesce_waiters > 0u)
            {
              d->quiesce_waiters--;
            }
          busy = (d->active_ops > 0u);
          if (busy)
            {
              d->closing = false;
            }
          spin_unlock_irqrestore(&priv->irq_lock, flags);
          if (busy)
            {
              return os_typed_norm_res(wres, OS_DOMAIN_DISPLAY);
            }
          break;
        }
    }

  nxmutex_lock(&priv->op_mutex);
  (void)display_apply_backlight(d, false, 0u);
  if (d->power != OS_DISPLAY_POWER_OFF || d->faulted)
    {
      stop_res = call_stop_scanout(d, deadline);
    }
  if (d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }
  display_close_aux_devices(d, deadline);

  flags = spin_lock_irqsave(&priv->irq_lock);
  d->power = OS_DISPLAY_POWER_OFF;
  fb_clear_all_slots(d);
  d->faulted = false;
  d->open = false;
  d->closing = false;
  d->generation = os_handle_next_gen(d->generation);
  spin_unlock_irqrestore(&priv->irq_lock, flags);
  nxmutex_unlock(&priv->op_mutex);
  return stop_res;
}

/* =========================================================================
 * Info, State, Power & Brightness Orchestration
 * =========================================================================
 */

os_result os_display_get_info(os_display disp, os_display_info *out)
{
  os_display_dev *d = NULL;
  os_result res;

  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, true, &d);
  if (res.code == OS_OK)
    {
      *out = d->info;
      release_active_op(d);
    }
  return res;
}

os_result os_display_get_state(os_display disp, os_display_state *out)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, true, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  out->power = d->power;
  out->brightness_ppm = d->brightness_ppm;
  out->flip_pending = fb_slot_valid(&d->fb_pending) ||
                      (d->power != OS_DISPLAY_POWER_OFF &&
                       fb_slot_valid(&d->fb_queued));
  out->frame_count = d->frame_count;
  out->vsync_count = d->vsync_count;
  out->underrun_count = d->underrun_count;
  out->tx_error_count = d->tx_error_count;
  out->present_drops = d->present_drops;
  spin_unlock_irqrestore(&priv->irq_lock, flags);
  release_active_op(d);
  return OS_RESULT_OK;
}

os_result os_display_set_power(os_display disp,
                               os_display_power_state state,
                               os_deadline deadline)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  uint32_t start_epoch;
  os_result res;

  if (state != OS_DISPLAY_POWER_OFF && state != OS_DISPLAY_POWER_STANDBY &&
      state != OS_DISPLAY_POWER_ON)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  start_epoch = priv->abort_epoch;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  nxmutex_lock(&priv->op_mutex);

  if (d->closing)
    {
      res = disp_res(OS_CANCELLED);
    }
  else if (state == OS_DISPLAY_POWER_OFF)
    {
      (void)display_apply_backlight(d, false, 0u);
      res = abort_and_stop_scanout(d, deadline, true, NULL);
    }
  else if (d->faulted)
    {
      res = disp_res(OS_IO_ERROR);
    }
  else if (state == OS_DISPLAY_POWER_STANDBY)
    {
      res = display_apply_backlight(d, false, 0u);
      if (res.code == OS_OK)
        {
          flags = spin_lock_irqsave(&priv->irq_lock);
          d->power = OS_DISPLAY_POWER_STANDBY;
          spin_unlock_irqrestore(&priv->irq_lock, flags);
        }
    }
  else if (d->power == OS_DISPLAY_POWER_ON)
    {
      res = display_apply_backlight(d, true, d->brightness_ppm);
    }
  else if (d->power == OS_DISPLAY_POWER_STANDBY && active_latched_fb(d) != NULL)
    {
      flags = spin_lock_irqsave(&priv->irq_lock);
      d->power = OS_DISPLAY_POWER_ON;
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      res = display_apply_backlight(d, true, d->brightness_ppm);
    }
  else /* OFF (or unlatched STANDBY) -> ON */
    {
      os_display_fb preloaded_fb;
      bool has_preloaded = false;

      memset(&preloaded_fb, 0, sizeof(preloaded_fb));
      (void)display_apply_backlight(d, false, 0u);
      res = display_pulse_reset(d);

      if (res.code == OS_OK)
        {
          flags = spin_lock_irqsave(&priv->irq_lock);
          preloaded_fb = d->fb_queued;
          has_preloaded = fb_slot_valid(&preloaded_fb);
          spin_unlock_irqrestore(&priv->irq_lock, flags);
          res = call_start_scanout(d, has_preloaded ? &preloaded_fb : NULL, deadline);
        }

      if (res.code == OS_OK)
        {
          flags = spin_lock_irqsave(&priv->irq_lock);
          d->power = OS_DISPLAY_POWER_ON;
          d->faulted = false;
          if (has_preloaded)
            {
              d->fb_front = preloaded_fb;
              fb_slot_clear(&d->fb_queued);
            }
          spin_unlock_irqrestore(&priv->irq_lock, flags);

          if ((d->info.caps & OS_DISPLAY_CAP_VSYNC) != 0u &&
              d->config.power_on_blank_frames > 0u)
            {
              uint8_t n;
              for (n = 0u; n < d->config.power_on_blank_frames; n++)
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
                                           has_preloaded ? &preloaded_fb : NULL);
            }
        }
    }

  nxmutex_unlock(&priv->op_mutex);
  release_active_op(d);
  return res;
}

os_result os_display_set_brightness(os_display disp, uint32_t brightness_ppm)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  os_result res;

  if (brightness_ppm > OS_DISPLAY_BRIGHTNESS_MAX_PPM)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }
  if ((d->info.caps & OS_DISPLAY_CAP_BACKLIGHT) == 0u)
    {
      release_active_op(d);
      return disp_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  nxmutex_lock(&priv->op_mutex);
  d->brightness_ppm = brightness_ppm;
  if (d->power == OS_DISPLAY_POWER_ON)
    {
      res = display_apply_backlight(d, true, brightness_ppm);
    }
  nxmutex_unlock(&priv->op_mutex);
  release_active_op(d);
  return res;
}

/* =========================================================================
 * Framebuffer Allocation, Wrapping, Free, In-Use, and Write-Domain Gates
 * =========================================================================
 */

os_result os_display_fb_alloc(os_display disp,
                              const os_display_fb_spec *spec,
                              os_display_fb *out_fb)
{
  os_display_dev *d = NULL;
  uint16_t width;
  uint16_t height;
  os_display_pixel_format fmt;
  uint32_t bpp;
  uint32_t row_bytes;
  uint32_t eff_align;
  uint32_t stride_bytes;
  uint32_t size_bytes;
  uint8_t *cpu_addr = NULL;
  uintptr_t dma_addr = 0u;
  os_result res;

  if (out_fb != NULL)
    {
      memset(out_fb, 0, sizeof(*out_fb));
    }
  if (out_fb == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  width = (spec != NULL && spec->width != 0u) ? spec->width : d->info.width;
  height = (spec != NULL && spec->height != 0u) ? spec->height : d->info.height;
  fmt = (spec != NULL && (uint32_t)spec->format != 0u)
          ? spec->format
          : d->info.default_format;
  bpp = os_display_format_bpp(fmt);
  eff_align = display_effective_align(d);

  if (bpp == 0u || (d->info.supported_formats & OS_DISPLAY_FMT_BIT(fmt)) == 0u)
    {
      res = disp_res(OS_UNSUPPORTED);
      goto release_out;
    }
  if (width == 0u || height == 0u || width > d->info.width || height > d->info.height)
    {
      res = disp_res(OS_INVALID_ARGUMENT);
      goto release_out;
    }

  row_bytes = (uint32_t)width * bpp;
  if (eff_align == 0u || row_bytes > UINT32_MAX - (eff_align - 1u))
    {
      res = disp_res(OS_NO_MEMORY);
      goto release_out;
    }
  stride_bytes = (row_bytes + (eff_align - 1u)) & ~(eff_align - 1u);
  if (stride_bytes > (UINT32_MAX / (uint32_t)height))
    {
      res = disp_res(OS_NO_MEMORY);
      goto release_out;
    }
  size_bytes = stride_bytes * (uint32_t)height;

  res = os_typed_norm_res(
      os_dma_alloc(d->hw->dma_master_id, OS_DMA_ALLOC_LARGE,
                   (size_t)size_bytes, (size_t)eff_align,
                   &cpu_addr, &dma_addr),
      OS_DOMAIN_DISPLAY);
  if (res.code == OS_OK)
    {
      fb_fill_desc(out_fb, cpu_addr, dma_addr, size_bytes, stride_bytes,
                   width, height, fmt, (uint8_t)OS_DISPLAY_FB_OWNED);
    }

release_out:
  release_active_op(d);
  return res;
}

os_result os_display_fb_wrap(os_display disp,
                             uint8_t *cpu_addr,
                             uint32_t size_bytes,
                             uint32_t stride_bytes,
                             const os_display_fb_spec *spec,
                             os_display_fb *out_fb)
{
  os_display_dev *d = NULL;
  uint32_t eff_align = 1u;
  uintptr_t dma_addr = 0u;
  os_result res;

  if (out_fb != NULL)
    {
      memset(out_fb, 0, sizeof(*out_fb));
    }
  if (spec == NULL || out_fb == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = validate_fb_geometry(d, cpu_addr, size_bytes, stride_bytes,
                             spec->width, spec->height, spec->format, &eff_align);
  if (res.code == OS_OK)
    {
      res = os_typed_norm_res(
          os_dma_resolve_range(d->hw->dma_master_id, (uintptr_t)cpu_addr,
                               (size_t)size_bytes, OS_MEMORY_ACCESS_READ,
                               &dma_addr),
          OS_DOMAIN_DISPLAY);
    }
  release_active_op(d);
  if (res.code != OS_OK)
    {
      return res;
    }
  if ((dma_addr % (uintptr_t)eff_align) != 0u)
    {
      return disp_res(OS_ALIGNMENT_ERROR);
    }

  /* Initial full-frame clean over exact aligned frame_bytes (no-op on RO/WT) */
  res = os_dma_sync_range((uintptr_t)cpu_addr,
                          (size_t)stride_bytes * (size_t)spec->height,
                          OS_DMA_SYNC_CLEAN);
  if (res.code != OS_OK)
    {
      return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
    }

  fb_fill_desc(out_fb, cpu_addr, dma_addr, size_bytes, stride_bytes,
               spec->width, spec->height, spec->format,
               (uint8_t)OS_DISPLAY_FB_EXTERNAL);
  return OS_RESULT_OK;
}

bool os_display_fb_in_use(os_display disp, const os_display_fb *fb)
{
  irqstate_t flags;
  os_display_dev *d;
  bool in_use;

  if (fb == NULL || fb->_cpu_addr == NULL)
    {
      return false;
    }
  d = lock_open_dev(disp, true, &flags);
  if (d == NULL)
    {
      return false;
    }
  in_use = fb_in_use_locked(d, fb);
  spin_unlock_irqrestore(&dev_priv(d)->irq_lock, flags);
  return in_use;
}

os_result os_display_fb_free(os_display disp, os_display_fb *fb)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  bool in_use;
  os_result res;

  if (fb == NULL || fb->_cpu_addr == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (fb->_cpu_mapped)
    {
      return disp_res(OS_BUSY);
    }
  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  in_use = fb_in_use_locked(d, fb);
  spin_unlock_irqrestore(&priv->irq_lock, flags);
  release_active_op(d);

  if (in_use)
    {
      return disp_res(OS_BUSY);
    }
  if ((fb->flags & OS_DISPLAY_FB_EXTERNAL) == 0u)
    {
      res = os_dma_free(fb->_cpu_addr);
      if (res.code != OS_OK)
        {
          return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
        }
    }
  memset(fb, 0, sizeof(*fb));
  return OS_RESULT_OK;
}

os_result os_display_fb_map_cpu(os_display_fb *fb,
                                os_display_map_mode mode,
                                uint8_t **out_ptr)
{
  if (out_ptr != NULL)
    {
      *out_ptr = NULL;
    }
  if (fb == NULL || fb->_cpu_addr == NULL || fb->size_bytes == 0u ||
      out_ptr == NULL ||
      (mode != OS_DISPLAY_MAP_READ_WRITE && mode != OS_DISPLAY_MAP_WRITE_DISCARD))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (fb->_cpu_mapped)
    {
      return disp_res(OS_BUSY);
    }
  if (mode == OS_DISPLAY_MAP_READ_WRITE)
    {
      os_result res = sync_fb_hw_dirty_for_cpu_read(fb);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  fb->_domain = OS_DISPLAY_FB_DOMAIN_CPU_DIRTY;
  fb->_cpu_mapped = true;
  *out_ptr = fb->_cpu_addr;
  return OS_RESULT_OK;
}

os_result os_display_fb_unmap_cpu(os_display_fb *fb)
{
  if (fb == NULL || fb->_cpu_addr == NULL || !fb->_cpu_mapped)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  fb->_cpu_mapped = false;
  return OS_RESULT_OK;
}

os_result os_display_fb_begin_hw_write(os_display_fb *fb)
{
  if (fb == NULL || fb->_cpu_addr == NULL || fb->size_bytes == 0u)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (fb->_cpu_mapped)
    {
      return disp_res(OS_BUSY);
    }
  if (fb->_domain == OS_DISPLAY_FB_DOMAIN_CPU_DIRTY)
    {
      os_result res = os_dma_sync_range((uintptr_t)fb->_cpu_addr,
                                        (size_t)fb->stride_bytes * (size_t)fb->height,
                                        OS_DMA_SYNC_CLEAN_INVALIDATE);
      if (res.code != OS_OK)
        {
          return os_typed_norm_res(res, OS_DOMAIN_DISPLAY);
        }
      fb->_domain = OS_DISPLAY_FB_DOMAIN_CLEAN;
    }
  return OS_RESULT_OK;
}

void os_display_fb_end_hw_write(os_display_fb *fb)
{
  if (fb != NULL && !fb->_cpu_mapped)
    {
      fb->_domain = OS_DISPLAY_FB_DOMAIN_HW_DIRTY;
    }
}

/* =========================================================================
 * Frame Presentation, VSYNC Wait, and Listener
 * =========================================================================
 */

os_result os_display_present(os_display disp,
                             os_display_fb *fb,
                             const os_display_rect *dirty_rects,
                             uint32_t dirty_count,
                             os_display_present_mode mode,
                             os_deadline deadline)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  uint32_t start_epoch;
  bool hw_scanout;
  os_result res;

  if (fb == NULL ||
      (mode != OS_DISPLAY_PRESENT_SYNC && mode != OS_DISPLAY_PRESENT_ASYNC))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  hw_scanout = (d->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;

  res = validate_fb_geometry(d, fb->_cpu_addr, fb->size_bytes,
                             fb->stride_bytes, fb->width, fb->height,
                             fb->format, NULL);
  if (res.code == OS_OK)
    {
      res = validate_dirty_rects(fb, dirty_rects, dirty_count);
    }
  if (res.code == OS_OK && !hw_scanout && mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      res = disp_res(OS_UNSUPPORTED);
    }
  if (res.code == OS_OK && hw_scanout)
    {
      res = sync_fb_cpu_dirty_for_scanout(fb, dirty_rects, dirty_count);
    }
  if (res.code != OS_OK)
    {
      goto release_out;
    }

  flags = spin_lock_irqsave(&priv->irq_lock);
  start_epoch = priv->abort_epoch;

  if (d->closing)
    {
      res = disp_res(OS_CANCELLED);
      goto unlock_out;
    }
  if (d->faulted)
    {
      res = disp_res(OS_IO_ERROR);
      goto unlock_out;
    }
  if (d->power == OS_DISPLAY_POWER_OFF)
    {
      /* Preload first frame while powered OFF (stored in fb_queued while OFF) */
      d->fb_queued = *fb;
      res = OS_RESULT_OK;
      goto unlock_out;
    }
  if (!fb_matches_latched(d, fb))
    {
      res = disp_res(OS_CONFIG_CONFLICT);
      goto unlock_out;
    }

  /* Non-HW_SCANOUT backend (e.g. SPI/I2C command-mode LCD): blocking push_frame */
  if (!hw_scanout)
    {
      spin_unlock_irqrestore(&priv->irq_lock, flags);
      nxmutex_lock(&priv->op_mutex);

      /* Re-check power/closing/faulted AFTER acquiring op_mutex (zero TOCTOU) */
      flags = spin_lock_irqsave(&priv->irq_lock);
      if (d->closing || d->power == OS_DISPLAY_POWER_OFF ||
          priv->abort_epoch != start_epoch)
        {
          res = disp_res(OS_CANCELLED);
        }
      else if (d->faulted)
        {
          res = disp_res(OS_IO_ERROR);
        }
      else if (!fb_matches_latched(d, fb))
        {
          res = disp_res(OS_CONFIG_CONFLICT);
        }
      else
        {
          res = OS_RESULT_OK;
        }
      spin_unlock_irqrestore(&priv->irq_lock, flags);

      if (res.code == OS_OK)
        {
          res = sync_fb_hw_dirty_for_cpu_read(fb);
        }
      if (res.code == OS_OK)
        {
          res = os_typed_norm_res(
              d->hw->ops->push_frame(d->hw, fb, dirty_rects, dirty_count, deadline),
              OS_DOMAIN_DISPLAY);
        }
      if (res.code == OS_OK)
        {
          flags = spin_lock_irqsave(&priv->irq_lock);
          d->fb_front = *fb;
          d->frame_count++;
          spin_unlock_irqrestore(&priv->irq_lock, flags);
        }

      nxmutex_unlock(&priv->op_mutex);
      goto release_out;
    }

  /* HW_SCANOUT 3-slot software mailbox (fb_front / fb_pending / fb_queued) */
  if (mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      if (!fb_slot_valid(&d->fb_pending))
        {
          d->fb_pending = *fb;
          res = os_typed_norm_res(d->hw->ops->submit_scanout(d->hw, &d->fb_pending),
                                  OS_DOMAIN_DISPLAY);
          if (res.code != OS_OK)
            {
              fb_slot_clear(&d->fb_pending);
            }
        }
      else
        {
          if (fb_slot_valid(&d->fb_queued))
            {
              d->present_drops = os_typed_sat_add_u32(d->present_drops, 1u);
            }
          d->fb_queued = *fb;
          res = OS_RESULT_OK;
        }
      goto unlock_out;
    }

  /* HW_SCANOUT OS_DISPLAY_PRESENT_SYNC */
  if (fb_slot_valid(&d->fb_pending) || fb_slot_valid(&d->fb_queued))
    {
      res = disp_res(OS_BUSY);
      goto unlock_out;
    }

  {
    uint64_t target_seq = d->reload_seq + 1u;

    if (priv->reload_waiters == 0u)
      {
        os_typed_sem_drain(&priv->reload_sem);
      }
    d->fb_pending = *fb;
    res = os_typed_norm_res(d->hw->ops->submit_scanout(d->hw, &d->fb_pending),
                            OS_DOMAIN_DISPLAY);
    if (res.code != OS_OK)
      {
        fb_slot_clear(&d->fb_pending);
        goto unlock_out;
      }

    priv->reload_waiters++;
    spin_unlock_irqrestore(&priv->irq_lock, flags);
    res = wait_seq_loop(d, &priv->reload_sem, &priv->reload_waiters,
                        &d->reload_seq, target_seq, start_epoch, NULL, deadline);
    goto release_out;
  }

unlock_out:
  spin_unlock_irqrestore(&priv->irq_lock, flags);
release_out:
  release_active_op(d);
  return res;
}

os_result os_display_wait_vsync(os_display disp,
                                uint64_t *out_vsync_seq,
                                os_deadline deadline)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  uint32_t start_epoch;
  os_result res;

  res = acquire_active_op(disp, false, &d);
  if (res.code != OS_OK)
    {
      return res;
    }
  if ((d->info.caps & OS_DISPLAY_CAP_VSYNC) == 0u)
    {
      release_active_op(d);
      return disp_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  start_epoch = priv->abort_epoch;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  res = wait_vsync_internal(d, start_epoch, out_vsync_seq, deadline);
  release_active_op(d);
  return res;
}

os_result os_display_set_listener(os_display disp,
                                  os_display_listener *listener,
                                  uint32_t event_mask)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  os_result res;

  if (listener != NULL && listener->on_event == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, true, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  d->listener = listener;
  d->listener_mask = listener != NULL ? (event_mask & (uint32_t)OS_DISPLAY_EV_ALL) : 0u;
  spin_unlock_irqrestore(&priv->irq_lock, flags);
  release_active_op(d);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend ISR Notification Hooks (Zero-Blocking)
 * =========================================================================
 */

static inline void snapshot_listener_locked(const os_display_dev *d,
                                            os_display_listener **out_l,
                                            uint32_t *out_mask)
{
  if (d->open && !d->closing)
    {
      *out_l = d->listener;
      *out_mask = d->listener_mask;
    }
}

static inline void notify_listener(os_display_listener *l,
                                   uint32_t mask,
                                   uint32_t ev)
{
  if (l != NULL && (mask & ev) != 0u)
    {
      l->on_event(l, mask & ev);
    }
}

void os_display_backend_on_vsync(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_state *priv;
  os_display_listener *listener = NULL;
  uint32_t mask = 0u;
  uint32_t vsync_w;
  irqstate_t flags;

  if (backend == NULL || backend->owner == NULL || !backend->owner->initialized)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  d->vsync_seq++;
  d->vsync_count++;
  vsync_w = priv->vsync_waiters;
  snapshot_listener_locked(d, &listener, &mask);
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  wake_waiters(priv, 0u, vsync_w);
  notify_listener(listener, mask, OS_DISPLAY_EV_VSYNC);
}

void os_display_backend_on_reload_done(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_state *priv;
  os_display_listener *listener = NULL;
  uint32_t mask = 0u;
  uint32_t reload_w;
  irqstate_t flags;

  if (backend == NULL || backend->owner == NULL || !backend->owner->initialized)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
  if (fb_slot_valid(&d->fb_pending))
    {
      d->fb_front = d->fb_pending;
      fb_slot_clear(&d->fb_pending);
      d->reload_seq++;
      d->frame_count++;

      if (fb_slot_valid(&d->fb_queued) && !d->closing && !d->faulted &&
          d->power != OS_DISPLAY_POWER_OFF && d->hw->ops->submit_scanout != NULL)
        {
          d->fb_pending = d->fb_queued;
          fb_slot_clear(&d->fb_queued);
          if (d->hw->ops->submit_scanout(d->hw, &d->fb_pending).code != OS_OK)
            {
              fb_slot_clear(&d->fb_pending);
              d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count, 1u);
            }
        }
    }
  snapshot_listener_locked(d, &listener, &mask);
  reload_w = priv->reload_waiters;
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  wake_waiters(priv, reload_w, 0u);
  notify_listener(listener, mask, OS_DISPLAY_EV_RELOAD_DONE);
}

void os_display_backend_on_error(os_display_backend *backend,
                                 bool underrun,
                                 bool transfer_error)
{
  os_display_dev *d;
  display_sync_state *priv;
  os_display_listener *listener = NULL;
  uint32_t mask = 0u;
  uint32_t ev = 0u;
  uint32_t reload_w = 0u;
  uint32_t vsync_w = 0u;
  irqstate_t flags;

  if (backend == NULL || backend->owner == NULL || !backend->owner->initialized)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->irq_lock);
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
      reload_w = priv->reload_waiters;
      vsync_w = priv->vsync_waiters;
    }
  snapshot_listener_locked(d, &listener, &mask);
  spin_unlock_irqrestore(&priv->irq_lock, flags);

  if (transfer_error)
    {
      wake_waiters(priv, reload_w, vsync_w);
    }
  notify_listener(listener, mask, ev);
}
