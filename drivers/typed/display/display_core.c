#include <nuttx/config.h>

#include "display_internal.h"

os_typed_registry g_display_reg = OS_TYPED_REGISTRY_INIT;

typedef struct display_listener_ctx
{
  os_typed_cb_ctx      base;
  os_display_listener *listener;
  uint32_t             event_mask;
} display_listener_ctx;

typedef struct display_reg_ctx
{
  os_typed_cb_ctx                   base;
  os_display_backend               *backend;
  const os_display_family_config_t *fcfg;
  os_display_layer_state           *new_layers;
  os_display_layer_state           *old_layers;
  uint8_t                           layer_count;
} display_reg_ctx;

/* =========================================================================
 * Mailbox Slot Helpers & Shared Sync Primitives
 * =========================================================================
 */

void display_clear_all_stage_slots(os_display_dev *d)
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

void display_clear_all_queued_slots(os_display_dev *d)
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

void display_clear_all_pending_slots(os_display_dev *d)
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

void display_clear_all_runtime_slots(os_display_dev *d)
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

void display_recompute_queued_active(os_display_dev *d)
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

void display_slot_to_hw(uint8_t layer_index,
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

os_typed_pi_lock *display_get_op_lock(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, display_sync_priv, sync)->op_lock;
}

os_result display_acquire_active_op(os_display handle,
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

static void display_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);

  d->listener = NULL;
  d->listener_mask = 0u;
}

static os_typed_listener_slot *display_get_listener_slot(
  os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, display_sync_priv, sync)->listener_slot;
}

static void display_install_listener_locked(os_typed_dev_sync *sync,
                                            os_typed_cb_ctx *base)
{
  const display_listener_ctx *ctx =
    OS_CONTAINER_OF(base, display_listener_ctx, base);
  os_display_dev *d = display_from_sync(sync);

  d->listener = ctx->listener;
  d->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_display_listener_ops =
{
  .get_slot             = display_get_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = display_detach_listener_locked,
  .install_locked       = display_install_listener_locked,
  .post_change_unlocked = NULL,
};

void display_acquire_listener_locked(os_display_dev *d,
                                     uint32_t raw_ev,
                                     display_listener_snap *out_snap)
{
  display_sync_priv *priv = dev_priv(d);
  os_display_listener *listener = NULL;
  display_on_event_fn on_event = NULL;
  uint32_t matched;

  out_snap->listener = NULL;
  out_snap->on_event = NULL;
  out_snap->matched = 0u;

  if (!os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      return;
    }

  OS_TYPED_LISTENER_SNAPSHOT(listener, on_event, d->listener, on_event);
  matched = raw_ev & d->listener_mask;
  if (on_event == NULL || matched == 0u ||
      !os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                  &priv->listener_slot))
    {
      return;
    }

  out_snap->listener = listener;
  out_snap->on_event = on_event;
  out_snap->matched = matched;
}

void display_invoke_listener(os_display_dev *d,
                             const display_listener_snap *snap)
{
  display_sync_priv *priv = dev_priv(d);

  if (snap->on_event == NULL || snap->matched == 0u)
    {
      return;
    }

  snap->on_event(snap->listener, snap->matched);
  os_typed_session_leave_listener(&priv->sync.session, &priv->listener_slot);
}

os_typed_waiter *display_detach_seq_waiters_locked(os_typed_wait_queue *q,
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
      bool reached = (current_seq >= w->target_seq);
      if (reached || wake_all)
        {
          *pp = bw->next;
          bw->next = NULL;
          bw->linked = false;
          bw->outcome = (uint8_t)(reached ? OS_TYPED_WAIT_WOKEN
                                          : OS_TYPED_WAIT_CANCELLED);
          w->reached_seq = current_seq;
          w->result_code = reached ? OS_OK : fail_code;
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

os_typed_waiter *display_detach_all_seq_waiters_locked(display_sync_priv *priv,
                                                       uint16_t fail_code)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  os_typed_wq_splice(&tail,
                     display_detach_seq_waiters_locked(&priv->reload_waiters,
                                                       true, 0u, fail_code));
  os_typed_wq_splice(&tail,
                     display_detach_seq_waiters_locked(&priv->vsync_waiters,
                                                       true, 0u, fail_code));
  return ready;
}

os_result display_wait_linked_seq_waiter(os_display_dev *d,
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

os_result display_wait_vsync_internal(os_display_dev *d,
                                      uint32_t start_epoch,
                                      bool allow_powering_on,
                                      uint64_t *out_vsync_seq,
                                      os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  display_seq_waiter w;
  irqstate_t flags;
  bool power_ok;

  w.target_seq = 0u;
  w.reached_seq = 0u;
  w.result_code = 0u;
  if (!os_typed_waiter_init(&w.base, 0u))
    {
      return disp_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  power_ok = allow_powering_on
               ? priv->scanout_running
               : (priv->scanout_running && d->power != OS_DISPLAY_POWER_OFF);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_epoch) ||
      !power_ok)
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

  return display_wait_linked_seq_waiter(d, &priv->vsync_waiters, &w,
                                        out_vsync_seq, deadline);
}

/* =========================================================================
 * Auxiliary PWM / GPIO Backlight & Reset Helpers
 * =========================================================================
 */

#ifdef CONFIG_OS_PWM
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

#ifdef CONFIG_OS_GPIO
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

static os_result display_sleep_abortable(os_display_dev *d,
                                         uint32_t start_epoch,
                                         uint16_t duration_ms,
                                         os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  display_seq_waiter w;
  uint64_t now_ns;
  uint64_t dur_ns;
  uint64_t target_ns;
  bool caller_earlier;
  os_deadline step_dl;
  irqstate_t flags;
  os_result wres;

  if (duration_ms == 0u)
    {
      return OS_RESULT_OK;
    }

  if (deadline.monotonic_ns == 0u)
    {
      return disp_res(OS_TIMEOUT);
    }

  now_ns = os_typed_now_ns();
  dur_ns = (uint64_t)duration_ms * UINT64_C(1000000);
  target_ns = (dur_ns > UINT64_MAX - now_ns) ? UINT64_MAX : (now_ns + dur_ns);
  caller_earlier = (deadline.monotonic_ns < target_ns);
  step_dl = os_typed_poll_slice_deadline(deadline, dur_ns);

  w.target_seq = UINT64_MAX;
  w.reached_seq = 0u;
  w.result_code = 0u;
  if (!os_typed_waiter_init(&w.base, 0u))
    {
      return disp_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_epoch))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_waiter_destroy(&w.base);
      return disp_res(OS_CANCELLED);
    }

  os_typed_wq_push_head_locked(&priv->vsync_waiters, &w.base);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  wres = display_wait_linked_seq_waiter(d, &priv->vsync_waiters, &w,
                                        NULL, step_dl);
  if (wres.code == OS_TIMEOUT)
    {
      return caller_earlier ? disp_res(OS_TIMEOUT) : OS_RESULT_OK;
    }

  return wres;
}

static os_result display_pulse_reset(os_display_dev *d,
                                     uint32_t start_epoch,
                                     os_deadline deadline)
{
  os_result res;

  if (d->reset_gpio.v == 0u)
    {
      return OS_RESULT_OK;
    }

  res = display_gpio_set(d->reset_gpio, OS_GPIO_ACTIVE);
  if (res.code == OS_OK)
    {
      res = display_sleep_abortable(d, start_epoch, d->config.reset_pulse_ms,
                                    deadline);
    }

  if (res.code == OS_OK)
    {
      res = display_gpio_set(d->reset_gpio, OS_GPIO_INACTIVE);
    }

  if (res.code == OS_OK)
    {
      res = display_sleep_abortable(d, start_epoch, d->config.reset_settle_ms,
                                    deadline);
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
 * Backend Scanout Control Helpers
 * =========================================================================
 */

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
      os_result res = os_surface_sync_for_cpu_read(
        &d->layers[0].stage.surf, 0u, d->layers[0].stage.surf.height,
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
 * Transitions power -> OFF, clears queued slots, wakes blocked reload/vsync
 * waiters before stop_scanout(), and retains front/pending + scanout_running
 * + faulted whenever stop_scanout() fails so hardware-scanned buffers cannot
 * be freed prematurely.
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
  was_active = disp_scanout_active_locked(d, priv) || d->faulted;
  d->power = OS_DISPLAY_POWER_OFF;
  display_clear_all_queued_slots(d);
  priv->sync.session.abort_seq++;
  wake = display_detach_all_seq_waiters_locked(priv, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);

  if (was_active)
    {
      stop_res = call_stop_scanout(d, deadline);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  d->power = OS_DISPLAY_POWER_OFF;
  if (stop_res.code == OS_OK)
    {
      display_clear_all_runtime_slots(d);
      priv->scanout_running = false;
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
    }
  else
    {
      priv->scanout_running = true;
      d->faulted = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  return stop_res;
}

/* =========================================================================
 * Family Registration & Two-Pass Reset
 * =========================================================================
 */

static size_t display_layers_alloc_bytes(uint8_t n)
{
  return (size_t)n * (sizeof(os_display_layer_state) +
                      sizeof(os_display_layer_hw));
}

static os_result display_validate_reg(const os_device_desc *dev,
                                      const os_display_backend *backend,
                                      const os_display_family_config_t **out_cfg)
{
  const os_display_family_config_t *fcfg;
  const os_display_backend_ops *ops;
  uint8_t n;
  bool hw_scanout;

  if (dev == NULL || backend == NULL || backend->ops == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_DISPLAY, OS_DOMAIN_DISPLAY));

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
      !os_typed_is_pow2_or_zero_u16(backend->info.fb_align_bytes) ||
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

  *out_cfg = fcfg;
  return OS_RESULT_OK;
}

static os_result display_reg_init_inplace(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *base)
{
  display_sync_priv *priv = OS_CONTAINER_OF(sync, display_sync_priv, sync);
  display_reg_ctx *ctx = OS_CONTAINER_OF(base, display_reg_ctx, base);

  if (ctx->new_layers == NULL)
    {
      ctx->new_layers = (os_display_layer_state *)
        os_typed_zalloc(display_layers_alloc_bytes(ctx->layer_count));
      if (ctx->new_layers == NULL)
        {
          return disp_res(OS_NO_MEMORY);
        }
    }

  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      return disp_res(OS_NO_MEMORY);
    }

  if (os_typed_pi_lock_init(&priv->op_lock).code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return disp_res(OS_NO_MEMORY);
    }

  os_typed_wq_init(&priv->reload_waiters);
  os_typed_wq_init(&priv->vsync_waiters);
  priv->scanout_running = false;
  return OS_RESULT_OK;
}

static void display_reg_destroy_inplace(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *base)
{
  display_sync_priv *priv = OS_CONTAINER_OF(sync, display_sync_priv, sync);

  (void)base;
  os_typed_pi_lock_destroy(&priv->op_lock);
  os_typed_listener_slot_destroy(&priv->listener_slot);
}

static bool display_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                       const os_typed_cb_ctx *base)
{
  const display_sync_priv *priv =
    OS_CONTAINER_OF(sync, display_sync_priv, sync);

  (void)base;
  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot);
}

static os_result display_reg_apply_locked(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *base,
                                          bool is_rereg)
{
  os_display_dev *d = display_from_sync(sync);
  display_sync_priv *priv = dev_priv(d);
  display_reg_ctx *ctx = OS_CONTAINER_OF(base, display_reg_ctx, base);
  os_display_backend *backend = ctx->backend;
  const os_display_family_config_t *fcfg = ctx->fcfg;
  os_display_dev *cur_owner = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  uint8_t n = ctx->layer_count;

  if (cur_owner != NULL && cur_owner != d)
    {
      return disp_res(OS_BUSY);
    }

  if (is_rereg)
    {
      if (ctx->new_layers == NULL && (d->layers == NULL || d->layer_count != n))
        {
          return disp_res(OS_BUSY);
        }
      if (d->hw != NULL && d->hw != backend)
        {
          __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      if (ctx->new_layers == NULL)
        {
          return disp_res(OS_NO_MEMORY);
        }
      memset(d, 0, offsetof(os_display_dev, sync_storage));
    }

  if (ctx->new_layers != NULL)
    {
      ctx->old_layers = d->layers;
      d->layers = ctx->new_layers;
      d->submit_buf = (os_display_layer_hw *)(ctx->new_layers + n);
      d->layer_count = n;
      ctx->new_layers = NULL;
    }
  else
    {
      memset(d->layers, 0, (size_t)n * sizeof(os_display_layer_state));
      memset(d->submit_buf, 0, (size_t)n * sizeof(os_display_layer_hw));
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
  priv->scanout_running = false;
  __atomic_store_n(&backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_display_reg_ops =
{
  .init_inplace    = display_reg_init_inplace,
  .destroy_inplace = display_reg_destroy_inplace,
  .is_busy_locked  = display_reg_is_busy_locked,
  .apply_locked    = display_reg_apply_locked,
};

static os_typed_waiter *display_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);
  display_sync_priv *priv = dev_priv(d);

  d->listener = NULL;
  d->listener_mask = 0u;
  return display_detach_all_seq_waiters_locked(priv, OS_CANCELLED);
}

static void display_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);

  if (!disp_is_ready_acq(d))
    {
      return;
    }

  os_typed_reg_reset_pass1_drain(sync, &dev_priv(d)->listener_slot);
}

static void display_reset_pass2(os_typed_dev_sync *sync)
{
  os_display_dev *d = display_from_sync(sync);
  display_sync_priv *priv = dev_priv(d);
  os_display_layer_state *old_layers = NULL;
  irqstate_t flags;
  bool was_open;
  bool was_active;
  bool was_quarantined;
  bool teardown_ok = true;

  if (!disp_is_ready_acq(d))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);
  os_typed_pi_lock_acquire_force(&priv->op_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_state_locked(&sync->session) !=
             OS_TYPED_SESS_CLOSED;
  was_active = disp_scanout_active_locked(d, priv) || d->faulted;
  was_quarantined = os_typed_sync_is_quarantined(sync);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (was_open || was_quarantined)
    {
      os_result stop_res = OS_RESULT_OK;

      (void)display_apply_backlight(d, false, 0u);
      if (d->hw != NULL && d->hw->ops != NULL)
        {
          if (was_active || was_quarantined)
            {
              stop_res = call_stop_scanout(d, OS_DEADLINE_IMMEDIATE);
              if (stop_res.code != OS_OK)
                {
                  teardown_ok = false;
                }
            }
          if (teardown_ok && d->hw->ops->session_close != NULL)
            {
              d->hw->ops->session_close(d->hw);
            }
        }
      if (was_open)
        {
          display_close_aux_devices(d, OS_DEADLINE_IMMEDIATE);
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  if (teardown_ok && d->hw != NULL)
    {
      __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_pi_lock_release(&priv->op_lock);
  os_typed_reg_reset_pass2_destroy_listener(sync, &priv->listener_slot);

  flags = spin_lock_irqsave(&sync->session.lock);
  if (teardown_ok)
    {
      old_layers = d->layers;
      d->layers = NULL;
      d->submit_buf = NULL;
      d->layer_count = 0u;
      priv->scanout_running = false;
    }
  else
    {
      d->power = OS_DISPLAY_POWER_OFF;
      priv->scanout_running = true;
      d->faulted = true;
    }
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_pi_lock_destroy(&priv->op_lock);
  if (teardown_ok)
    {
      if (old_layers != NULL)
        {
          os_typed_free(old_layers);
        }

      /* Preserve sync_storage (including hw_quarantined and spinlock). */
      memset(d, 0, offsetof(os_display_dev, sync_storage));
    }
  os_typed_session_destroy(&sync->session);
}

void os_display_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_display_reg,
                              display_reset_pass1_locked,
                              display_reset_pass1_drain,
                              display_reset_pass2,
                              NULL);
}

os_result os_display_register_device(const os_device_desc *dev,
                                     os_display_backend *backend)
{
  const os_display_family_config_t *fcfg = NULL;
  os_display_dev *d;
  display_sync_priv *priv;
  display_reg_ctx ctx;
  bool need_prealloc = true;
  irqstate_t rflags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(display_validate_reg(dev, backend, &fcfg));

  d = (os_display_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  memset(&ctx, 0, sizeof(ctx));
  ctx.backend = backend;
  ctx.fcfg = fcfg;
  ctx.layer_count = backend->info.max_layers;

  rflags = spin_lock_irqsave(&g_display_reg.lock);
  if (disp_is_ready_acq(d) && priv->sync.lock_ready)
    {
      irqstate_t sflags = spin_lock_irqsave(&priv->sync.session.lock);
      need_prealloc = (d->layers == NULL || d->layer_count != ctx.layer_count);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }
  spin_unlock_irqrestore(&g_display_reg.lock, rflags);

  if (need_prealloc)
    {
      ctx.new_layers = (os_display_layer_state *)
        os_typed_zalloc(display_layers_alloc_bytes(ctx.layer_count));
      if (ctx.new_layers == NULL)
        {
          return disp_res(OS_NO_MEMORY);
        }
    }

  res = os_typed_reg_register_or_update(&g_display_reg, &priv->sync,
                                        OS_DOMAIN_DISPLAY, &g_display_reg_ops,
                                        &ctx.base);
  if (ctx.old_layers != NULL)
    {
      os_typed_free(ctx.old_layers);
    }
  if (ctx.new_layers != NULL)
    {
      os_typed_free(ctx.new_layers);
    }
  return res;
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

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_DISPLAY,
                                      OS_DOMAIN_DISPLAY,
                                      out != NULL ? &handle_u32 : NULL));

  d = (os_display_dev *)(uintptr_t)dev->runtime;
  if (!disp_is_ready_acq(d))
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
  if (!disp_is_live_locked(priv) || d->hw == NULL || d->hw->ops == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = disp_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }

  d->faulted = false;
  d->power = OS_DISPLAY_POWER_OFF;
  priv->scanout_running = false;
  d->brightness_ppm = d->config.default_brightness_ppm;
  display_clear_all_runtime_slots(d);
  d->listener = NULL;
  d->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  display_clear_all_stage_slots(d);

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
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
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
  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL || out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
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

  OS_TRY(display_acquire_active_op(disp, true, false, NULL, &d));

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  wake = display_detach_all_seq_waiters_locked(priv, OS_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  display_release_active_op(d);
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
  bool was_active;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                  NULL, &sync));

  d = display_from_sync(sync);
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&sync->session.lock);
  wake = display_detach_all_seq_waiters_locked(priv, OS_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(wake);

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

  flags = spin_lock_irqsave(&sync->session.lock);
  was_active = disp_scanout_active_locked(d, priv) || d->faulted;
  display_clear_all_queued_slots(d);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  (void)display_apply_backlight(d, false, 0u);
  if (was_active)
    {
      stop_res = call_stop_scanout(d, deadline);
      if (stop_res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&sync->session.lock);
          d->power = OS_DISPLAY_POWER_OFF;
          priv->scanout_running = true;
          d->faulted = true;
          spin_unlock_irqrestore(&sync->session.lock, flags);
          os_typed_pi_lock_release(&priv->op_lock);
          os_typed_session_cancel_close(&sync->session);
          return stop_res;
        }
    }
  if (d->hw->ops->session_close != NULL)
    {
      d->hw->ops->session_close(d->hw);
    }
  display_close_aux_devices(d, deadline);

  flags = spin_lock_irqsave(&sync->session.lock);
  d->listener = NULL;
  d->listener_mask = 0u;
  d->power = OS_DISPLAY_POWER_OFF;
  priv->scanout_running = false;
  display_clear_all_runtime_slots(d);
  d->faulted = false;
  spin_unlock_irqrestore(&sync->session.lock, flags);
  display_clear_all_stage_slots(d);

  os_typed_pi_lock_release(&priv->op_lock);
  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Info, State, Power, Brightness & Listener
 * =========================================================================
 */

os_result os_display_get_info(os_display disp, os_display_info *out)
{
  os_display_dev *d = NULL;
  uint32_t eff_align;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }
  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(display_acquire_active_op(disp, true, false, NULL, &d));
  *out = d->info;
  eff_align = os_surface_effective_align((uint32_t)d->info.fb_align_bytes);
  if (eff_align > 0u && eff_align <= (uint32_t)UINT16_MAX)
    {
      out->fb_align_bytes = (uint16_t)eff_align;
    }
  display_release_active_op(d);
  return OS_RESULT_OK;
}

os_result os_display_get_state(os_display disp, os_display_state *out)
{
  os_display_dev *d = NULL;
  display_sync_priv *priv;
  irqstate_t flags;
  uint32_t active_mask = 0u;
  uint8_t i;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }
  if (out == NULL)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(display_acquire_active_op(disp, true, false, NULL, &d));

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
                      (disp_scanout_active_locked(d, priv) && d->queued_active);
  out->frame_count = d->frame_count;
  out->vsync_count = d->vsync_count;
  out->underrun_count = d->underrun_count;
  out->tx_error_count = d->tx_error_count;
  out->present_drops = d->present_drops;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  display_release_active_op(d);
  return OS_RESULT_OK;
}

/* Caller holds priv->op_lock. */
static os_result display_power_on_from_off(os_display_dev *d,
                                           uint32_t start_epoch,
                                           uint32_t brightness_ppm,
                                           os_deadline deadline)
{
  display_sync_priv *priv = dev_priv(d);
  uint32_t init_count = 0u;
  uint8_t idx;
  irqstate_t flags;
  os_result res;

  display_clear_all_stage_slots(d);
  (void)display_apply_backlight(d, false, 0u);
  res = display_pulse_reset(d, start_epoch, deadline);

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
                  display_slot_to_hw(idx, &d->layers[idx].stage,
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
      priv->scanout_running = true;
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
      display_recompute_queued_active(d);
      if (d->faulted)
        {
          res = disp_res(OS_IO_ERROR);
        }
      else if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                  start_epoch))
        {
          res = disp_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (res.code == OS_OK &&
          (d->info.caps & OS_DISPLAY_CAP_VSYNC) != 0u &&
          d->config.power_on_blank_frames > 0u)
        {
          uint8_t bf;
          for (bf = 0u; bf < d->config.power_on_blank_frames; bf++)
            {
              res = display_wait_vsync_internal(d, start_epoch, true,
                                                NULL, deadline);
              if (res.code != OS_OK)
                {
                  break;
                }
            }
        }

      if (res.code == OS_OK)
        {
          res = display_apply_backlight(d, true, brightness_ppm);
        }

      if (res.code == OS_OK)
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                 start_epoch))
            {
              res = disp_res(OS_CANCELLED);
            }
          else if (d->faulted)
            {
              res = disp_res(OS_IO_ERROR);
            }
          else
            {
              d->power = OS_DISPLAY_POWER_ON;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }

      if (res.code != OS_OK)
        {
          (void)display_apply_backlight(d, false, 0u);
          (void)abort_and_stop_scanout(d, deadline, false, init_count > 0u);
        }
    }

  display_clear_all_stage_slots(d);
  return res;
}

os_result os_display_set_power(os_display disp,
                               os_display_power_state state,
                               os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_display_dev *d;
  display_sync_priv *priv;
  irqstate_t flags;
  uint32_t start_epoch = 0u;
  uint32_t cur_brightness;
  bool is_faulted;
  bool cur_scanout;
  os_display_power_state cur_power;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (state != OS_DISPLAY_POWER_OFF && state != OS_DISPLAY_POWER_STANDBY &&
      state != OS_DISPLAY_POWER_ON)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                    display_get_op_lock, deadline,
                                    &start_epoch, &sync));
  d = display_from_sync(sync);
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  is_faulted = d->faulted;
  cur_power = d->power;
  cur_scanout = priv->scanout_running;
  cur_brightness = d->brightness_ppm;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (state == OS_DISPLAY_POWER_OFF)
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
      if (cur_power == OS_DISPLAY_POWER_OFF && !cur_scanout)
        {
          res = disp_res(OS_BUSY);
        }
      else
        {
          res = display_apply_backlight(d, false, 0u);
          if (res.code == OS_OK)
            {
              flags = spin_lock_irqsave(&priv->sync.session.lock);
              d->power = OS_DISPLAY_POWER_STANDBY;
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
            }
        }
    }
  else if (cur_power == OS_DISPLAY_POWER_ON)
    {
      res = display_apply_backlight(d, true, cur_brightness);
    }
  else if (cur_power == OS_DISPLAY_POWER_STANDBY && cur_scanout)
    {
      res = display_apply_backlight(d, true, cur_brightness);
      if (res.code == OS_OK)
        {
          bool revert_bl = false;

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                 start_epoch))
            {
              res = disp_res(OS_CANCELLED);
              revert_bl = true;
            }
          else if (d->faulted)
            {
              res = disp_res(OS_IO_ERROR);
              revert_bl = true;
            }
          else
            {
              d->power = OS_DISPLAY_POWER_ON;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          if (revert_bl)
            {
              (void)display_apply_backlight(d, false, 0u);
            }
        }
    }
  else
    {
      res = display_power_on_from_off(d, start_epoch, cur_brightness, deadline);
    }

  os_typed_pi_lock_release(&priv->op_lock);
  display_release_active_op(d);
  return res;
}

os_result os_display_set_brightness(os_display disp, uint32_t brightness_ppm)
{
  os_typed_dev_sync *sync = NULL;
  os_display_dev *d;
  display_sync_priv *priv;
  irqstate_t flags;
  bool is_on;
  os_result res = OS_RESULT_OK;

  if (os_typed_in_bad_thread_context())
    {
      return disp_res(OS_INVALID_CONTEXT);
    }
  if (brightness_ppm > OS_DISPLAY_BRIGHTNESS_MAX_PPM)
    {
      return disp_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                    display_get_op_lock, OS_DEADLINE_INFINITE,
                                    NULL, &sync));
  d = display_from_sync(sync);
  priv = dev_priv(d);

  if ((d->info.caps & OS_DISPLAY_CAP_BACKLIGHT) == 0u)
    {
      os_typed_pi_lock_release(&priv->op_lock);
      display_release_active_op(d);
      return disp_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  is_on = (d->power == OS_DISPLAY_POWER_ON);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (is_on)
    {
      res = display_apply_backlight(d, true, brightness_ppm);
    }

  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      d->brightness_ppm = brightness_ppm;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->op_lock);
  display_release_active_op(d);
  return res;
}

os_result os_display_set_listener(os_display disp,
                                  os_display_listener *listener,
                                  uint32_t event_mask)
{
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
  return os_typed_reg_set_listener(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                   event_mask, (uint32_t)OS_DISPLAY_EV_ALL,
                                   listener != NULL, &g_display_listener_ops,
                                   &ctx.base);
}
