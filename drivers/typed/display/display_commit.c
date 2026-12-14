#include <nuttx/config.h>

#include "display_internal.h"

/* =========================================================================
 * Multi-Layer Atomic Commit & Mailbox Helpers
 * =========================================================================
 */

static uint32_t stage_to_pending_locked(os_display_dev *d)
{
  uint32_t k = 0u;
  uint8_t idx;

  for (idx = 0u; idx < d->layer_count; idx++)
    {
      if (d->layers[idx].stage.op != (uint8_t)OS_DISPLAY_SLOT_NONE)
        {
          d->layers[idx].pending = d->layers[idx].stage;
          display_slot_to_hw(idx, &d->layers[idx].pending, &d->submit_buf[k]);
          k++;
        }
    }

  return k;
}

static void latch_submit_io_fault_locked(os_display_dev *d,
                                         os_typed_waiter **out_wake,
                                         display_listener_snap *out_snap)
{
  display_sync_priv *priv = dev_priv(d);

  d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count, 1u);
  d->faulted = true;
  *out_wake = display_detach_all_seq_waiters_locked(priv, OS_IO_ERROR);
  display_acquire_listener_locked(d, OS_DISPLAY_EV_ERROR, out_snap);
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
  if (disp_scanout_active_locked(d, priv))
    {
      if (d->layers[0].stage.op == (uint8_t)OS_DISPLAY_SLOT_ENABLE &&
          !display_fb_matches_latched_l0(d, &d->layers[0].stage.surf))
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

static noinline_function os_result display_clean_layer_caches(
  os_display_dev *d,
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
  display_listener_snap *out_err_snap,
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
      display_clear_all_pending_slots(d);
      if (res.code == OS_IO_ERROR)
        {
          latch_submit_io_fault_locked(d, out_err_wake, out_err_snap);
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

  display_recompute_queued_active(d);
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

static noinline_function os_result display_commit_mailbox(
  os_display_dev *d,
  const os_display_layer_cfg *layer0,
  uint32_t start_epoch,
  bool hw_scanout,
  os_display_present_mode mode,
  os_deadline deadline,
  bool *out_op_released)
{
  display_sync_priv *priv = dev_priv(d);
  display_seq_waiter sync_waiter;
  display_listener_snap err_snap;
  bool sync_waiter_inited = false;
  os_typed_waiter *err_wake = NULL;
  bool fault_woke = false;
  irqstate_t flags;
  os_result res;

  err_snap.listener = NULL;
  err_snap.on_event = NULL;
  err_snap.matched = 0u;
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

  if (!disp_scanout_active_locked(d, priv))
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
          res = display_submit_staged_locked(d, &err_wake, &err_snap,
                                             &fault_woke);
        }
      else
        {
          display_queue_mailbox_async_locked(d);
          res = OS_RESULT_OK;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      goto out_cleanup;
    }

  {
    uint64_t target_seq = d->reload_seq + 1u;

    res = display_submit_staged_locked(d, &err_wake, &err_snap, &fault_woke);
    if (res.code != OS_OK)
      {
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        goto out_cleanup;
      }

    sync_waiter.target_seq = target_seq;
    os_typed_wq_push_head_locked(&priv->reload_waiters, &sync_waiter.base);
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    display_clear_all_stage_slots(d);
    os_typed_pi_lock_release(&priv->op_lock);
    *out_op_released = true;
    return display_wait_linked_seq_waiter(d, &priv->reload_waiters,
                                          &sync_waiter, NULL, deadline);
  }

out_cleanup:
  if (sync_waiter_inited)
    {
      os_typed_waiter_destroy(&sync_waiter.base);
    }
  display_clear_all_stage_slots(d);
  os_typed_pi_lock_release(&priv->op_lock);
  *out_op_released = true;
  if (fault_woke)
    {
      os_typed_wq_post(err_wake);
      display_invoke_listener(d, &err_snap);
    }
  return res;
}

os_result os_display_commit(os_display disp,
                            const os_display_layer_cfg *layers,
                            uint32_t layer_count,
                            os_display_present_mode mode,
                            os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_display_dev *d;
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

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_display_reg, disp.v, OS_DOMAIN_DISPLAY,
                                    display_get_op_lock, deadline,
                                    &start_epoch, &sync));
  d = display_from_sync(sync);
  priv = dev_priv(d);
  hw_scanout = (d->info.caps & OS_DISPLAY_CAP_HW_SCANOUT) != 0u;

  display_clear_all_stage_slots(d);
  if (!hw_scanout && mode == OS_DISPLAY_PRESENT_ASYNC)
    {
      res = disp_res(OS_UNSUPPORTED);
      goto out_unlock;
    }

  res = display_stage_and_validate(d, layers, layer_count);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = display_check_commit_state_locked(d, start_epoch, hw_scanout, mode);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  if (hw_scanout)
    {
      res = display_clean_layer_caches(d, layers, layer_count);
      if (res.code != OS_OK)
        {
          goto out_unlock;
        }
    }

  res = display_commit_mailbox(d, &layers[0], start_epoch, hw_scanout, mode,
                               deadline, &op_released);

out_unlock:
  if (!op_released)
    {
      display_clear_all_stage_slots(d);
      os_typed_pi_lock_release(&priv->op_lock);
    }
  display_release_active_op(d);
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

  if (out_vsync_seq != NULL)
    {
      *out_vsync_seq = 0u;
    }

  OS_TRY(display_acquire_active_op(disp, false, false, &start_epoch, &d));
  if ((d->info.caps & OS_DISPLAY_CAP_VSYNC) == 0u)
    {
      display_release_active_op(d);
      return disp_res(OS_UNSUPPORTED);
    }

  res = display_wait_vsync_internal(d, start_epoch, false,
                                    out_vsync_seq, deadline);
  display_release_active_op(d);
  return res;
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
  if (!disp_is_ready_acq(d))
    {
      return NULL;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!disp_is_live_locked(priv) || d->hw != backend)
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
  display_listener_snap snap;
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
  vsync_wake = display_detach_seq_waiters_locked(&priv->vsync_waiters,
                                                 false, d->vsync_seq, OS_OK);
  display_acquire_listener_locked(d, OS_DISPLAY_EV_VSYNC, &snap);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(vsync_wake);
  display_invoke_listener(d, &snap);
}

void os_display_backend_on_reload_done(os_display_backend *backend)
{
  os_display_dev *d;
  display_sync_priv *priv;
  display_listener_snap snap;
  uint32_t ev = 0u;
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

      ev = OS_DISPLAY_EV_RELOAD_DONE;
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
          !os_typed_session_is_teardown_locked(&priv->sync.session) &&
          !d->faulted && disp_scanout_active_locked(d, priv) &&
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
                  display_slot_to_hw(idx, &d->layers[idx].pending,
                                     &d->submit_buf[k]);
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
                  display_clear_all_pending_slots(d);
                  d->tx_error_count = os_typed_sat_add_u32(d->tx_error_count,
                                                           1u);
                  ev |= OS_DISPLAY_EV_ERROR;
                  if (sub_res.code == OS_IO_ERROR)
                    {
                      d->faulted = true;
                      vsync_wake = display_detach_seq_waiters_locked(
                        &priv->vsync_waiters, true, 0u, OS_IO_ERROR);
                    }
                }
            }
        }
    }

  display_acquire_listener_locked(d, ev, &snap);
  reload_wake = display_detach_seq_waiters_locked(&priv->reload_waiters,
                                                  d->faulted,
                                                  d->reload_seq,
                                                  OS_IO_ERROR);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(reload_wake);
  os_typed_wq_post(vsync_wake);
  display_invoke_listener(d, &snap);
}

void os_display_backend_on_error(os_display_backend *backend,
                                 bool underrun,
                                 bool transfer_error)
{
  os_display_dev *d;
  display_sync_priv *priv;
  display_listener_snap snap;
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
      wake = display_detach_all_seq_waiters_locked(priv, OS_IO_ERROR);
    }

  display_acquire_listener_locked(d, ev, &snap);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  display_invoke_listener(d, &snap);
}
