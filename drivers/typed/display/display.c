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
  struct display_seq_waiter *next;
  struct display_seq_waiter *wake_next;
  sem_t                      sem;
  uint64_t                   target_seq;
  uint64_t                   reached_seq;
  uint16_t                   result_code;
  bool                       linked;
  bool                       done;
} display_seq_waiter;

typedef struct display_sync_state
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       op_lock;
  display_seq_waiter    *reload_waiters_head;
  display_seq_waiter    *vsync_waiters_head;
} display_sync_state;

_Static_assert(sizeof(display_sync_state) <=
               sizeof(((struct os_display_dev *)0)->sync_storage),
               "os_display_dev.sync_storage too small for display_sync_state");
_Static_assert(_Alignof(display_sync_state) <= _Alignof(uint64_t),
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

static inline display_sync_state *dev_priv(os_display_dev *d)
{
  return (display_sync_state *)(uintptr_t)d->sync_storage;
}

static inline os_display_dev *display_from_reg_node(os_typed_reg_node *node)
{
  display_sync_state *priv =
    OS_CONTAINER_OF(node, display_sync_state, reg_node);
  return (os_display_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(os_display_dev, sync_storage));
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

static os_display_listener *acquire_listener_locked(os_display_dev *d,
                                                    uint32_t raw_ev,
                                                    uint32_t *out_matched);
static void invoke_acquired_listener(os_display_dev *d,
                                     os_display_listener *l,
                                     uint32_t matched);

static display_seq_waiter *detach_seq_waiters_locked(
    display_seq_waiter **head,
    bool wake_all,
    uint64_t current_seq,
    uint16_t fail_code);

static void latch_submit_io_fault_locked(os_display_dev *d,
                                         display_seq_waiter **out_reload_wake,
                                         display_seq_waiter **out_vsync_wake,
                                         os_display_listener **out_listener,
                                         uint32_t *out_matched)
{
  display_sync_state *priv = dev_priv(d);

  d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count, 1u);
  d->faulted = true;
  *out_reload_wake = detach_seq_waiters_locked(&priv->reload_waiters_head,
                                               true, 0u, OS_IO_ERROR);
  *out_vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                              true, 0u, OS_IO_ERROR);
  *out_listener = acquire_listener_locked(d, OS_DISPLAY_EV_ERROR, out_matched);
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
  return fb_slot_valid(&d->layers[0].pending) ? &d->layers[0].pending.surf : NULL;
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

  if (fb == NULL || master_id >= 64u)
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
 * Device Lookup, Active-Op Tracking & Unified Waiters
 * =========================================================================
 */

static os_display_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_display_reg, slot);
  return node != NULL ? display_from_reg_node(node) : NULL;
}

static os_result acquire_active_op(os_display handle,
                                   bool allow_isr,
                                   uint32_t *out_abort_seq,
                                   os_display_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_display_dev *d;
  os_result res;

  *out_dev = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return disp_res(OS_NOT_FOUND);
    }

  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return disp_res(OS_NOT_FOUND);
    }

  res = os_typed_session_acquire_op(&dev_priv(d)->session,
                                    handle.v,
                                    OS_DOMAIN_DISPLAY,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_dev = d;
  return OS_RESULT_OK;
}

static void release_active_op(os_display_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->session);
}

static display_seq_waiter *detach_seq_waiters_locked(
    display_seq_waiter **head,
    bool wake_all,
    uint64_t current_seq,
    uint16_t fail_code)
{
  display_seq_waiter **pp = head;
  display_seq_waiter *wake_head = NULL;
  display_seq_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      display_seq_waiter *w = *pp;
      if (wake_all || current_seq >= w->target_seq)
        {
          *pp = w->next;
          w->next = NULL;
          w->linked = false;
          w->done = true;
          w->reached_seq = current_seq;
          w->result_code = wake_all ? fail_code : OS_OK;
          w->wake_next = NULL;
          *wake_tail = w;
          wake_tail = &w->wake_next;
        }
      else
        {
          pp = &w->next;
        }
    }

  return wake_head;
}

static void post_seq_waiters(display_seq_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      /* MUST save wake_next BEFORE nxsem_post to prevent stack-waiter UAF. */
      display_seq_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static os_result wait_linked_seq_waiter(os_display_dev *d,
                                        display_seq_waiter **head,
                                        display_seq_waiter *w,
                                        uint64_t *out_seq,
                                        os_deadline deadline)
{
  display_sync_state *priv = dev_priv(d);
  os_result wait_res;
  irqstate_t flags;

  wait_res = os_typed_sem_wait_deadline(&w->sem, deadline, OS_DOMAIN_DISPLAY);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (w->linked)
    {
      display_seq_waiter **pp = head;
      while (*pp != NULL)
        {
          if (*pp == w)
            {
              *pp = w->next;
              w->next = NULL;
              break;
            }
          pp = &(*pp)->next;
        }
      w->linked = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)nxsem_destroy(&w->sem);
      return wait_res.code != OS_OK
               ? os_typed_norm_res(wait_res, OS_DOMAIN_DISPLAY)
               : disp_res(OS_TIMEOUT);
    }

  /* Waker already detached w and either posted or is posting w->sem */
  {
    uint16_t code = w->result_code;
    uint64_t reached = w->reached_seq;
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (wait_res.code != OS_OK)
      {
        /* Drain the guaranteed post before destroying stack-local w->sem */
        (void)nxsem_wait_uninterruptible(&w->sem);
      }

    (void)nxsem_destroy(&w->sem);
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
}

static os_result wait_vsync_internal(os_display_dev *d,
                                     uint32_t start_epoch,
                                     uint64_t *out_vsync_seq,
                                     os_deadline deadline)
{
  display_sync_state *priv = dev_priv(d);
  display_seq_waiter w;
  irqstate_t flags;

  memset(&w, 0, sizeof(w));
  if (nxsem_init(&w.sem, 0, 0) != 0)
    {
      return disp_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_epoch) ||
      d->power == OS_DISPLAY_POWER_OFF)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)nxsem_destroy(&w.sem);
      return disp_res(OS_CANCELLED);
    }
  if (d->faulted)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)nxsem_destroy(&w.sem);
      return disp_res(OS_IO_ERROR);
    }

  w.target_seq = d->vsync_seq + 1u;
  w.linked = true;
  w.next = priv->vsync_waiters_head;
  priv->vsync_waiters_head = &w;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return wait_linked_seq_waiter(d, &priv->vsync_waiters_head, &w,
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
  os_result res;

  if (!enable || brightness_ppm == 0u)
    {
      (void)os_pwm_set_duty_ppm(d->bl_pwm, 0u);
      return os_typed_norm_res(os_pwm_stop(d->bl_pwm), OS_DOMAIN_DISPLAY);
    }
  res = os_pwm_set_duty_ppm(d->bl_pwm, brightness_ppm);
  return res.code != OS_OK
           ? os_typed_norm_res(res, OS_DOMAIN_DISPLAY)
           : os_typed_norm_res(os_pwm_start(d->bl_pwm), OS_DOMAIN_DISPLAY);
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
                                      uint32_t *out_eff_align)
{
  uintptr_t cpu_addr;
  uint32_t bpp;
  uint32_t eff_align;

  if (!fb_is_display_eligible(fb))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  cpu_addr = os_surface_cpu_addr_uptr(fb);
  bpp = os_pixel_format_bpp(fb->format);
  if (cpu_addr == 0u || fb->size_bytes == 0u || fb->stride_bytes == 0u ||
      fb->width == 0u || fb->height == 0u ||
      fb->_map_state > OS_SURFACE_MAP_STATE_RO)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  if (bpp == 0u || (d->info.supported_formats & OS_PIXEL_FMT_BIT(fb->format)) == 0u)
    {
      return disp_res(OS_UNSUPPORTED);
    }
  if (fb->width > d->info.width || fb->height > d->info.height ||
      fb->stride_bytes < (uint32_t)fb->width * bpp ||
      fb->stride_bytes > (UINT32_MAX / (uint32_t)fb->height) ||
      fb->size_bytes < fb->stride_bytes * (uint32_t)fb->height)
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
  return os_typed_norm_res(d->hw->ops->stop_scanout(d->hw, deadline),
                           OS_DOMAIN_DISPLAY);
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
      return os_typed_norm_res(
          d->hw->ops->start_scanout(
              d->hw,
              init_count > 0u ? d->submit_buf : NULL,
              init_count,
              d->config.default_bg_rgb888),
          OS_DOMAIN_DISPLAY);
    }
  if (init_count > 0u && d->hw->ops->push_frame != NULL)
    {
      return os_typed_norm_res(
          d->hw->ops->push_frame(d->hw, &d->layers[0].stage.surf, NULL, 0u,
                                 deadline),
          OS_DOMAIN_DISPLAY);
    }
  return OS_RESULT_OK;
}

/* Shared power-OFF & power-ON rollback sequence (caller holds op_lock):
 * Transitions power -> OFF, wakes all blocked reload/vsync waiters BEFORE
 * stop_scanout(), clears all runtime slots, and optionally restores preloaded
 * slots from d->layers[i].stage without any stack buffer.
 */
static os_result abort_and_stop_scanout(
    os_display_dev *d,
    os_deadline deadline,
    bool clear_fault,
    bool restore_from_stage)
{
  display_sync_state *priv = dev_priv(d);
  irqstate_t flags;
  bool was_active;
  display_seq_waiter *reload_wake;
  display_seq_waiter *vsync_wake;
  os_result stop_res = OS_RESULT_OK;

  flags = spin_lock_irqsave(&priv->session.lock);
  was_active = (d->power != OS_DISPLAY_POWER_OFF || d->faulted);
  d->power = OS_DISPLAY_POWER_OFF;
  clear_all_queued_slots(d);
  priv->session.abort_seq++;
  reload_wake = detach_seq_waiters_locked(&priv->reload_waiters_head,
                                          true, 0u, OS_CANCELLED);
  vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                         true, 0u, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_seq_waiters(reload_wake);
  post_seq_waiters(vsync_wake);

  if (was_active)
    {
      stop_res = call_stop_scanout(d, deadline);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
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
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return stop_res;
}

/* =========================================================================
 * Family Registration & Boot Reset
 * =========================================================================
 */

void os_display_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_display_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_display_dev *d = display_from_reg_node(cur);
      display_sync_state *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          irqstate_t flags;
          display_seq_waiter *reload_wake;
          display_seq_waiter *vsync_wake;
          bool was_open;
          bool was_active;
          bool op_locked;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          d->listener = NULL;
          d->listener_mask = 0u;
          reload_wake = detach_seq_waiters_locked(&priv->reload_waiters_head,
                                                  true, 0u, OS_CANCELLED);
          vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                                 true, 0u, OS_CANCELLED);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          post_seq_waiters(reload_wake);
          post_seq_waiters(vsync_wake);

          flags = spin_lock_irqsave(&priv->session.lock);
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_DISPLAY);

          op_locked =
            os_typed_pi_lock_acquire(&priv->op_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_DISPLAY).code == OS_OK;

          flags = spin_lock_irqsave(&priv->session.lock);
          was_open = priv->session.open;
          was_active = (d->power != OS_DISPLAY_POWER_OFF || d->faulted);
          spin_unlock_irqrestore(&priv->session.lock, flags);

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
              d->hw->owner = NULL;
            }

          if (op_locked)
            {
              os_typed_pi_lock_release(&priv->op_lock);
            }

          os_typed_pi_lock_destroy(&priv->op_lock);
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);

          if (d->layers != NULL)
            {
              os_typed_free(d->layers);
            }
          d->layers = NULL;
          d->submit_buf = NULL;
          d->layer_count = 0u;
          d->pending_active = false;
          d->queued_active = false;
          d->initialized = false;
          d->registered = false;
          d->faulted = false;
          d->power = OS_DISPLAY_POWER_OFF;
          d->listener = NULL;
          d->listener_mask = 0u;
          priv->reload_waiters_head = NULL;
          priv->vsync_waiters_head = NULL;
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
  os_display_layer_state *new_layers = NULL;
  uint8_t n;
  bool hw_scanout;
  bool need_alloc;
  bool newly_init = false;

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
      backend->dma_master_id >= 64u ||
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
  if (backend->owner != NULL && backend->owner != d)
    {
      return disp_res(OS_BUSY);
    }

  priv = dev_priv(d);
  if (d->initialized)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->session.lock);
      bool is_open = priv->session.open;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (is_open)
        {
          return disp_res(OS_BUSY);
        }
    }

  need_alloc = (!d->initialized || d->layers == NULL || d->layer_count != n);
  if (need_alloc)
    {
      size_t total_bytes =
          (size_t)n * (sizeof(os_display_layer_state) +
                       sizeof(os_display_layer_hw));

      new_layers = (os_display_layer_state *)os_typed_zalloc(total_bytes);
      if (new_layers == NULL)
        {
          return disp_res(OS_NO_MEMORY);
        }
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          os_typed_free(new_layers);
          return disp_res(OS_NO_MEMORY);
        }
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          os_typed_free(new_layers);
          return disp_res(OS_NO_MEMORY);
        }
      if (os_typed_pi_lock_init(&priv->op_lock).code != OS_OK)
        {
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          os_typed_free(new_layers);
          return disp_res(OS_NO_MEMORY);
        }
      priv->reload_waiters_head = NULL;
      priv->vsync_waiters_head = NULL;
      d->initialized = true;
      newly_init = true;
    }

  if (!d->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_display_reg, &priv->reg_node).code != OS_OK)
        {
          if (new_layers != NULL)
            {
              os_typed_free(new_layers);
            }
          if (newly_init)
            {
              os_typed_pi_lock_destroy(&priv->op_lock);
              os_typed_listener_slot_destroy(&priv->listener_slot);
              os_typed_session_destroy(&priv->session);
              d->initialized = false;
            }
          return disp_res(OS_NO_MEMORY);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      d->registered = true;
    }

  /* All fallible steps succeeded: swap in merged layer storage under lock */
  {
    os_display_layer_state *old_layers = NULL;
    irqstate_t flags = spin_lock_irqsave(&priv->session.lock);

    if (d->hw != NULL && d->hw != backend)
      {
        d->hw->owner = NULL;
      }

    if (need_alloc)
      {
        old_layers = d->layers;
        d->layers = new_layers;
        d->submit_buf = (os_display_layer_hw *)(new_layers + n);
        d->layer_count = n;
      }
    else
      {
        memset(d->layers, 0, (size_t)n * sizeof(os_display_layer_state));
        memset(d->submit_buf, 0, (size_t)n * sizeof(os_display_layer_hw));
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
    if (n >= 2u)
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
    backend->owner = d;
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (old_layers != NULL)
      {
        os_typed_free(old_layers);
      }
  }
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
  uint32_t handle_u32 = 0u;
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
  OS_TRY(os_typed_pi_lock_acquire(&priv->op_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DISPLAY));

  res = os_typed_session_try_open(&priv->session, &handle_u32,
                                  OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->op_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  d->faulted = false;
  d->power = OS_DISPLAY_POWER_OFF;
  d->brightness_ppm = d->config.default_brightness_ppm;
  clear_all_runtime_slots(d);
  d->listener = NULL;
  d->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);
  clear_all_stage_slots(d);

  /* Deferred CRefNode open of backlight and reset GPIO (never in probe!) */
  res = display_open_aux_devices(d);
  if (res.code == OS_OK && d->hw->ops->session_open != NULL)
    {
      res = os_typed_norm_res(d->hw->ops->session_open(d->hw),
                              OS_DOMAIN_DISPLAY);
      if (res.code != OS_OK)
        {
          display_close_aux_devices(d, OS_DEADLINE_IMMEDIATE);
        }
    }

  if (res.code != OS_OK)
    {
      os_typed_session_finish_close(&priv->session);
    }
  else
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.closing = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      out->v = handle_u32;
    }

  os_typed_pi_lock_release(&priv->op_lock);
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
  return res.code != OS_OK
           ? disp_res(res.code)
           : os_display_open_device(dev, out);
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
  return res.code != OS_OK
           ? disp_res(res.code)
           : os_display_open_device(dev, out);
}

os_result os_display_abort(os_display disp)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_display_dev *d;
  display_sync_state *priv;
  display_seq_waiter *reload_wake;
  display_seq_waiter *vsync_wake;
  irqstate_t flags;

  if (!os_handle_unpack(disp.v, &slot, &gen))
    {
      return disp_res(OS_NOT_FOUND);
    }
  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return disp_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  OS_TRY(os_typed_session_abort(&priv->session, disp.v, OS_DOMAIN_DISPLAY));

  flags = spin_lock_irqsave(&priv->session.lock);
  reload_wake = detach_seq_waiters_locked(&priv->reload_waiters_head,
                                          true, 0u, OS_CANCELLED);
  vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                         true, 0u, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_seq_waiters(reload_wake);
  post_seq_waiters(vsync_wake);
  return OS_RESULT_OK;
}

os_result os_display_close(os_display disp, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_display_dev *d;
  display_sync_state *priv;
  display_seq_waiter *reload_wake;
  display_seq_waiter *vsync_wake;
  irqstate_t flags;
  os_result stop_res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (!os_handle_unpack(disp.v, &slot, &gen))
    {
      return disp_res(OS_NOT_FOUND);
    }
  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return disp_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  OS_TRY(os_typed_session_begin_close(&priv->session, disp.v,
                                      OS_DOMAIN_DISPLAY));

  flags = spin_lock_irqsave(&priv->session.lock);
  reload_wake = detach_seq_waiters_locked(&priv->reload_waiters_head,
                                          true, 0u, OS_CANCELLED);
  vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                         true, 0u, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_seq_waiters(reload_wake);
  post_seq_waiters(vsync_wake);

  /* Drain active ops and in-flight listener callbacks before tearing down
   * handle state (so on OS_TIMEOUT, listener & fb_queued roll back intact).
   */
  OS_TRY(os_typed_session_wait_quiesce(&priv->session, deadline,
                                       OS_DOMAIN_DISPLAY));

  OS_TRY(os_typed_pi_lock_acquire(&priv->op_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_DISPLAY));
  flags = spin_lock_irqsave(&priv->session.lock);
  clear_all_queued_slots(d);
  d->listener = NULL;
  d->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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

  flags = spin_lock_irqsave(&priv->session.lock);
  d->power = OS_DISPLAY_POWER_OFF;
  clear_all_runtime_slots(d);
  d->faulted = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);
  clear_all_stage_slots(d);

  os_typed_session_finish_close(&priv->session);
  os_typed_pi_lock_release(&priv->op_lock);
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
  res = acquire_active_op(disp, true, NULL, &d);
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
  uint32_t active_mask = 0u;
  uint8_t i;
  os_result res;

  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, true, NULL, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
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
  spin_unlock_irqrestore(&priv->session.lock, flags);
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
  uint32_t start_epoch = 0u;
  os_result res;

  if (state != OS_DISPLAY_POWER_OFF && state != OS_DISPLAY_POWER_STANDBY &&
      state != OS_DISPLAY_POWER_ON)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, &start_epoch, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (priv->session.closing)
        {
          res = disp_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_active_op(d);
      return res;
    }

  if (priv->session.closing)
    {
      res = disp_res(OS_CANCELLED);
    }
  else if (state == OS_DISPLAY_POWER_OFF)
    {
      (void)display_apply_backlight(d, false, 0u);
      res = abort_and_stop_scanout(d, deadline, true, false);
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
          flags = spin_lock_irqsave(&priv->session.lock);
          d->power = OS_DISPLAY_POWER_STANDBY;
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
    }
  else if (d->power == OS_DISPLAY_POWER_ON)
    {
      res = display_apply_backlight(d, true, d->brightness_ppm);
    }
  else
    {
      bool resumed_standby = false;

      if (d->power == OS_DISPLAY_POWER_STANDBY)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          if (any_layer_active_locked(d))
            {
              d->power = OS_DISPLAY_POWER_ON;
              resumed_standby = true;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }

      if (resumed_standby)
        {
          res = display_apply_backlight(d, true, d->brightness_ppm);
        }
      else /* OFF (or unlatched STANDBY) -> ON */
        {
          uint32_t init_count = 0u;
          uint8_t idx;

          clear_all_stage_slots(d);
          (void)display_apply_backlight(d, false, 0u);
          res = display_pulse_reset(d);

          if (res.code == OS_OK)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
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
              spin_unlock_irqrestore(&priv->session.lock, flags);
              res = call_start_scanout(d, init_count, deadline);
            }

          if (res.code == OS_OK)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              d->power = OS_DISPLAY_POWER_ON;
              d->faulted = false;
              if (d->layers != NULL)
                {
                  for (idx = 0u; idx < d->layer_count; idx++)
                    {
                      if (d->layers[idx].stage.op ==
                          (uint8_t)OS_DISPLAY_SLOT_ENABLE)
                        {
                          d->layers[idx].front = d->layers[idx].stage;
                          layer_slot_clear(&d->layers[idx].queued);
                        }
                    }
                }
              recompute_queued_active(d);
              spin_unlock_irqrestore(&priv->session.lock, flags);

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
                  (void)abort_and_stop_scanout(
                      d, OS_DEADLINE_IMMEDIATE, false, init_count > 0u);
                }
            }

          clear_all_stage_slots(d);
        }
    }

  os_typed_pi_lock_release(&priv->op_lock);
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
  res = acquire_active_op(disp, false, NULL, &d);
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
  res = os_typed_pi_lock_acquire(&priv->op_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      release_active_op(d);
      return res;
    }
  d->brightness_ppm = brightness_ppm;
  if (d->power == OS_DISPLAY_POWER_ON)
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
  res = acquire_active_op(disp, false, NULL, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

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
  res = acquire_active_op(disp, false, NULL, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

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
  os_display_dev *d;
  display_sync_state *priv;
  irqstate_t flags;
  uint8_t master_id = OS_DMA_MASTER_CPU;
  uintptr_t fb_dma_addr;
  bool in_use;

  if (fb == NULL || os_surface_cpu_addr_uptr(fb) == 0u)
    {
      return false;
    }
  if (!os_handle_unpack(disp.v, &slot, &gen))
    {
      return false;
    }
  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return false;
    }
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.generation != gen || d->hw == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return false;
    }
  master_id = d->hw->dma_master_id;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Resolve bus address outside session.lock to preserve lock ordering. */
  fb_dma_addr = try_resolve_fb_dma_addr(master_id, fb);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.generation != gen)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return false;
    }
  in_use = fb_in_use_locked(d, fb, fb_dma_addr);
  spin_unlock_irqrestore(&priv->session.lock, flags);
  return in_use;
}

os_result os_display_fb_free(os_display disp, os_surface *fb)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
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
  res = acquire_active_op(disp, false, NULL, &d);
  if (res.code != OS_OK)
    {
      return res;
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

  if (fb->_map_state != OS_SURFACE_MAP_STATE_NONE)
    {
      os_typed_pi_lock_release(&priv->op_lock);
      release_active_op(d);
      return disp_res(OS_BUSY);
    }

  fb_dma_addr = try_resolve_fb_dma_addr(d->hw->dma_master_id, fb);

  flags = spin_lock_irqsave(&priv->session.lock);
  in_use = fb_in_use_locked(d, fb, fb_dma_addr);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (in_use)
    {
      os_typed_pi_lock_release(&priv->op_lock);
      release_active_op(d);
      return disp_res(OS_BUSY);
    }

  res = os_surface_free_internal(fb, OS_DOMAIN_DISPLAY);

  os_typed_pi_lock_release(&priv->op_lock);
  release_active_op(d);
  return res;
}

/* =========================================================================
 * Multi-Layer Atomic Commit, Single-Layer Present, VSYNC Wait, and Listener
 * =========================================================================
 */

os_result os_display_commit(os_display disp,
                            const os_display_layer_cfg *layers,
                            uint32_t layer_count,
                            os_display_present_mode mode,
                            os_deadline deadline)
{
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags;
  uint32_t start_epoch = 0u;
  uint32_t i;
  bool hw_scanout;
  os_display_listener *err_listener = NULL;
  uint32_t err_matched = 0u;
  display_seq_waiter *err_reload_wake = NULL;
  display_seq_waiter *err_vsync_wake = NULL;
  display_seq_waiter sync_waiter;
  bool sync_waiter_inited = false;
  bool fault_woke = false;
  os_result res;

  if (up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (layers == NULL || layer_count == 0u ||
      (mode != OS_DISPLAY_PRESENT_SYNC && mode != OS_DISPLAY_PRESENT_ASYNC))
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_active_op(disp, false, &start_epoch, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  hw_scanout = (d->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;

  res = os_typed_pi_lock_acquire(&priv->op_lock, deadline, OS_DOMAIN_DISPLAY);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_epoch))
        {
          res = disp_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      goto release_out;
    }

  clear_all_stage_slots(d);

  if (!hw_scanout && mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      res = disp_res(OS_UNSUPPORTED);
      goto stage_unlock_out;
    }

  /* Phase 1: Full-batch atomic pre-validation & staging (zero side effects) */
  for (i = 0u; i < layer_count; i++)
    {
      const os_display_layer_cfg *cfg = &layers[i];
      os_display_layer_slot *st;

      if (cfg->layer_index >= 1u &&
          (d->layer_count <= 1u ||
           (d->info.caps & OS_DISPLAY_CAP_OVERLAY) == 0u))
        {
          res = disp_res(OS_UNSUPPORTED);
          goto stage_unlock_out;
        }
      if (cfg->layer_index >= d->layer_count)
        {
          res = disp_res(OS_INVALID_ARGUMENT);
          goto stage_unlock_out;
        }

      st = &d->layers[cfg->layer_index].stage;
      if (st->op != (uint8_t)OS_DISPLAY_SLOT_NONE)
        {
          res = disp_res(OS_INVALID_ARGUMENT);
          goto stage_unlock_out;
        }

      if (cfg->surface == NULL)
        {
          if (cfg->layer_index == 0u || cfg->dirty_count > 0u)
            {
              res = disp_res(OS_INVALID_ARGUMENT);
              goto stage_unlock_out;
            }
          st->op = (uint8_t)OS_DISPLAY_SLOT_DISABLE;
          continue;
        }

      if (cfg->blend != OS_DISPLAY_BLEND_PIXEL_ALPHA &&
          cfg->blend != OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA &&
          cfg->blend != OS_DISPLAY_BLEND_CONST_ALPHA)
        {
          res = disp_res(OS_INVALID_ARGUMENT);
          goto stage_unlock_out;
        }

      if (cfg->layer_index == 0u &&
          (cfg->dst.x != 0u || cfg->dst.y != 0u ||
           cfg->blend != OS_DISPLAY_BLEND_PIXEL_ALPHA ||
           cfg->color_key_enable))
        {
          res = disp_res(OS_UNSUPPORTED);
          goto stage_unlock_out;
        }

      if (cfg->color_key_enable)
        {
          if (cfg->color_key_rgb888 > 0x00FFFFFFu)
            {
              res = disp_res(OS_INVALID_ARGUMENT);
              goto stage_unlock_out;
            }
          if ((d->info.caps & OS_DISPLAY_CAP_COLOR_KEY) == 0u)
            {
              res = disp_res(OS_UNSUPPORTED);
              goto stage_unlock_out;
            }
        }

      {
        uint32_t eff_align = 1u;
        uintptr_t dma_addr = 0u;
        size_t frame_bytes;
        os_rect resolved_dst;

        res = validate_fb_geometry(d, cfg->surface, &eff_align);
        if (res.code != OS_OK)
          {
            goto stage_unlock_out;
          }

        res = validate_dirty_rects(cfg->surface, cfg->dirty_rects,
                                   cfg->dirty_count);
        if (res.code != OS_OK)
          {
            goto stage_unlock_out;
          }

        if ((cfg->dst.width == 0u) != (cfg->dst.height == 0u))
          {
            res = disp_res(OS_INVALID_ARGUMENT);
            goto stage_unlock_out;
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
                res = disp_res(OS_UNSUPPORTED);
                goto stage_unlock_out;
              }
            resolved_dst.width = cfg->dst.width;
            resolved_dst.height = cfg->dst.height;
          }

        if ((uint32_t)resolved_dst.x + (uint32_t)resolved_dst.width >
              (uint32_t)d->info.width ||
            (uint32_t)resolved_dst.y + (uint32_t)resolved_dst.height >
              (uint32_t)d->info.height)
          {
            res = disp_res(OS_INVALID_ARGUMENT);
            goto stage_unlock_out;
          }

        frame_bytes = (size_t)cfg->surface->stride_bytes *
                      (size_t)cfg->surface->height;
        res = os_typed_norm_res(
            os_dma_resolve_range(d->hw->dma_master_id,
                                 os_surface_cpu_addr_uptr(cfg->surface),
                                 frame_bytes,
                                 OS_MEMORY_ACCESS_READ,
                                 &dma_addr),
            OS_DOMAIN_DISPLAY);
        if (res.code != OS_OK)
          {
            goto stage_unlock_out;
          }
        if ((dma_addr % (uintptr_t)eff_align) != 0u)
          {
            res = disp_res(OS_ALIGNMENT_ERROR);
            goto stage_unlock_out;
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
            res = os_typed_norm_res(d->hw->ops->validate_layer(d->hw, &hw_check),
                                    OS_DOMAIN_DISPLAY);
            if (res.code != OS_OK)
              {
                goto stage_unlock_out;
              }
          }
      }
    }

  /* Phase 2: Fast state pre-check under session.lock BEFORE D-Cache clean */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_epoch))
    {
      res = disp_res(OS_CANCELLED);
    }
  else if (d->faulted)
    {
      res = disp_res(OS_IO_ERROR);
    }
  else if (d->power != OS_DISPLAY_POWER_OFF)
    {
      if (d->layers[0].stage.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE &&
          !fb_matches_latched_l0(d, &d->layers[0].stage.surf))
        {
          res = disp_res(OS_CONFIG_CONFLICT);
        }
      else if (hw_scanout && mode == OS_DISPLAY_PRESENT_SYNC &&
               (d->pending_active || d->queued_active))
        {
          res = disp_res(OS_BUSY);
        }
      else
        {
          res = OS_RESULT_OK;
        }
    }
  else
    {
      res = OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);
  if (res.code != OS_OK)
    {
      goto stage_unlock_out;
    }

  /* Phase 3: Deduplicated D-Cache clean outside session.lock (holding op_lock) */
  if (hw_scanout)
    {
      for (i = 0u; i < layer_count; i++)
        {
          os_surface *s = layers[i].surface;
          uint32_t j;
          bool seen_before = false;
          bool shared_later = false;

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

          if (shared_later)
            {
              /* Shared surface in batch: clean full pending CPU band once */
              res = os_surface_clean_cpu_band(
                  s, NULL, 0u,
                  (uint32_t)CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS,
                  OS_DOMAIN_DISPLAY);
            }
          else
            {
              res = os_surface_clean_cpu_band(
                  s, layers[i].dirty_rects, layers[i].dirty_count,
                  (uint32_t)CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS,
                  OS_DOMAIN_DISPLAY);
            }
          if (res.code != OS_OK)
            {
              goto stage_unlock_out;
            }
        }

      /* Refresh staged surface snapshots indexed by layers[i].layer_index */
      for (i = 0u; i < layer_count; i++)
        {
          if (layers[i].surface != NULL)
            {
              d->layers[layers[i].layer_index].stage.surf = *layers[i].surface;
            }
        }
    }

  /* Phase 4: Re-check under session.lock and commit atomically */
  if (hw_scanout && mode == OS_DISPLAY_PRESENT_SYNC)
    {
      memset(&sync_waiter, 0, sizeof(sync_waiter));
      if (nxsem_init(&sync_waiter.sem, 0, 0) != 0)
        {
          res = disp_res(OS_NO_MEMORY);
          goto stage_unlock_out;
        }
      (void)nxsem_set_protocol(&sync_waiter.sem, SEM_PRIO_NONE);
      sync_waiter_inited = true;
    }

  flags = spin_lock_irqsave(&priv->session.lock);

  if (os_typed_session_is_aborted_locked(&priv->session, start_epoch))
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
      res = OS_RESULT_OK;
      goto unlock_out;
    }
  if (d->layers[0].stage.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE &&
      !fb_matches_latched_l0(d, &d->layers[0].stage.surf))
    {
      res = disp_res(OS_CONFIG_CONFLICT);
      goto unlock_out;
    }

  /* Non-HW_SCANOUT backend (single-layer command-mode panel): blocking push */
  if (!hw_scanout)
    {
      os_surface *fb = layers[0].surface;

      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = os_surface_sync_for_cpu_read(fb, 0u, fb->height, OS_DOMAIN_DISPLAY);
      if (res.code == OS_OK)
        {
          res = os_typed_norm_res(
              d->hw->ops->push_frame(d->hw, fb, layers[0].dirty_rects,
                                     layers[0].dirty_count, deadline),
              OS_DOMAIN_DISPLAY);
        }
      if (res.code == OS_OK)
        {
          d->layers[0].stage.surf = *fb;
          flags = spin_lock_irqsave(&priv->session.lock);
          d->layers[0].front = d->layers[0].stage;
          d->frame_count++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
      goto stage_unlock_out;
    }

  /* HW_SCANOUT 3-slot multi-layer software mailbox */
  if (mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      if (!d->pending_active)
        {
          uint32_t k = stage_to_pending_locked(d);

          if (k > 0u)
            {
              d->pending_active = true;
              res = os_typed_norm_res(
                  d->hw->ops->submit_layers(d->hw, d->submit_buf, k),
                  OS_DOMAIN_DISPLAY);
              if (res.code != OS_OK)
                {
                  clear_all_pending_slots(d);
                  if (res.code == OS_IO_ERROR)
                    {
                      latch_submit_io_fault_locked(d, &err_reload_wake,
                                                   &err_vsync_wake,
                                                   &err_listener,
                                                   &err_matched);
                      fault_woke = true;
                    }
                }
            }
          else
            {
              res = OS_RESULT_OK;
            }
        }
      else
        {
          uint8_t idx;

          for (idx = 0u; idx < d->layer_count; idx++)
            {
              if (d->layers[idx].stage.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
                {
                  if (d->layers[idx].queued.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
                    {
                      d->present_drops = os_typed_sat_add_u32(d->present_drops,
                                                              1u);
                    }
                  d->layers[idx].queued = d->layers[idx].stage;
                  d->queued_active = true;
                }
            }
          res = OS_RESULT_OK;
        }
      goto unlock_out;
    }

  /* HW_SCANOUT OS_DISPLAY_PRESENT_SYNC */
  if (d->pending_active || d->queued_active)
    {
      res = disp_res(OS_BUSY);
      goto unlock_out;
    }

  {
    uint64_t target_seq = d->reload_seq + 1u;
    uint32_t k;

    k = stage_to_pending_locked(d);
    d->pending_active = true;
    res = os_typed_norm_res(
        d->hw->ops->submit_layers(d->hw, d->submit_buf, k),
        OS_DOMAIN_DISPLAY);
    if (res.code != OS_OK)
      {
        clear_all_pending_slots(d);
        if (res.code == OS_IO_ERROR)
          {
            latch_submit_io_fault_locked(d, &err_reload_wake, &err_vsync_wake,
                                         &err_listener, &err_matched);
            fault_woke = true;
          }
        goto unlock_out;
      }

    sync_waiter.target_seq = target_seq;
    sync_waiter.linked = true;
    sync_waiter.next = priv->reload_waiters_head;
    priv->reload_waiters_head = &sync_waiter;
    sync_waiter_inited = false;
    spin_unlock_irqrestore(&priv->session.lock, flags);
    clear_all_stage_slots(d);
    os_typed_pi_lock_release(&priv->op_lock);
    res = wait_linked_seq_waiter(d, &priv->reload_waiters_head, &sync_waiter,
                                 NULL, deadline);
    goto release_out;
  }

unlock_out:
  spin_unlock_irqrestore(&priv->session.lock, flags);
stage_unlock_out:
  if (sync_waiter_inited)
    {
      (void)nxsem_destroy(&sync_waiter.sem);
    }
  clear_all_stage_slots(d);
  os_typed_pi_lock_release(&priv->op_lock);
  if (fault_woke)
    {
      post_seq_waiters(err_reload_wake);
      post_seq_waiters(err_vsync_wake);
      invoke_acquired_listener(d, err_listener, err_matched);
    }
release_out:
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

  if (up_interrupt_context())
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

  res = acquire_active_op(disp, false, &start_epoch, &d);
  if (res.code != OS_OK)
    {
      return res;
    }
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
  os_display_dev *d = NULL;
  display_sync_state *priv;
  irqstate_t flags = 0u;
  os_result res;

  if (up_interrupt_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (listener != NULL && listener->on_event == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  res = acquire_active_op(disp, false, NULL, &d);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           NULL,
                                           &flags))
    {
      release_active_op(d);
      return disp_res(OS_CANCELLED);
    }

  d->listener = NULL;
  d->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing)
    {
      d->listener = listener;
      d->listener_mask =
        listener != NULL ? (event_mask & (uint32_t)OS_DISPLAY_EV_ALL) : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = disp_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  release_active_op(d);
  return res;
}

/* =========================================================================
 * Backend ISR Notification Hooks (Zero-Blocking)
 * =========================================================================
 */

static os_display_listener *acquire_listener_locked(
    os_display_dev *d,
    uint32_t raw_ev,
    uint32_t *out_matched)
{
  display_sync_state *priv = dev_priv(d);
  uint32_t matched;

  if (!priv->session.open || priv->session.closing ||
      d->listener == NULL || d->listener->on_event == NULL)
    {
      return NULL;
    }

  matched = raw_ev & d->listener_mask;
  if (matched == 0u || priv->session.active_ops == UINT32_MAX ||
      !os_typed_listener_slot_enter_locked(&priv->listener_slot))
    {
      return NULL;
    }

  priv->session.active_ops++;
  *out_matched = matched;
  return d->listener;
}

static void invoke_acquired_listener(os_display_dev *d,
                                     os_display_listener *l,
                                     uint32_t matched)
{
  display_sync_state *priv = dev_priv(d);

  if (l == NULL || matched == 0u)
    {
      return;
    }

  l->on_event(l, matched);
  os_typed_listener_slot_leave(&priv->listener_slot, &priv->session.lock);
  os_typed_session_release_op(&priv->session);
}

void os_display_backend_on_vsync(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_state *priv;
  os_display_listener *listener = NULL;
  uint32_t matched = 0u;
  display_seq_waiter *vsync_wake;
  irqstate_t flags;

  if (backend == NULL || backend->owner == NULL || !backend->owner->initialized)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
  d->vsync_seq++;
  d->vsync_count++;
  vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                         false, d->vsync_seq, OS_OK);
  listener = acquire_listener_locked(d, OS_DISPLAY_EV_VSYNC, &matched);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_seq_waiters(vsync_wake);
  invoke_acquired_listener(d, listener, matched);
}

void os_display_backend_on_reload_done(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_state *priv;
  os_display_listener *listener = NULL;
  uint32_t matched = 0u;
  uint32_t ev = OS_DISPLAY_EV_RELOAD_DONE;
  display_seq_waiter *reload_wake;
  display_seq_waiter *vsync_wake = NULL;
  irqstate_t flags;

  if (backend == NULL || backend->owner == NULL || !backend->owner->initialized)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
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

      if (d->queued_active && !priv->session.closing &&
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
                          &priv->vsync_waiters_head, true, 0u, OS_IO_ERROR);
                    }
                }
            }
        }
    }
  listener = acquire_listener_locked(d, ev, &matched);
  reload_wake = detach_seq_waiters_locked(
      &priv->reload_waiters_head,
      d->faulted,
      d->reload_seq,
      OS_IO_ERROR);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_seq_waiters(reload_wake);
  post_seq_waiters(vsync_wake);
  invoke_acquired_listener(d, listener, matched);
}

void os_display_backend_on_error(os_display_backend *backend,
                                 bool underrun,
                                 bool transfer_error)
{
  os_display_dev *d;
  display_sync_state *priv;
  os_display_listener *listener = NULL;
  uint32_t matched = 0u;
  uint32_t ev = 0u;
  display_seq_waiter *reload_wake = NULL;
  display_seq_waiter *vsync_wake = NULL;
  irqstate_t flags;

  if (backend == NULL || backend->owner == NULL || !backend->owner->initialized)
    {
      return;
    }

  d = backend->owner;
  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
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
      reload_wake = detach_seq_waiters_locked(&priv->reload_waiters_head,
                                              true, 0u, OS_IO_ERROR);
      vsync_wake = detach_seq_waiters_locked(&priv->vsync_waiters_head,
                                             true, 0u, OS_IO_ERROR);
    }
  listener = acquire_listener_locked(d, ev, &matched);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (transfer_error)
    {
      post_seq_waiters(reload_wake);
      post_seq_waiters(vsync_wake);
    }
  invoke_acquired_listener(d, listener, matched);
}
