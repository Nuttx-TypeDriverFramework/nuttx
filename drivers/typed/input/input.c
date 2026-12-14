#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/input.h>
#include <nuttx/typed/backend/input_storage.h>
#include <nuttx/typed/input.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#define INPUT_KNOWN_KINDS \
  (OS_INPUT_KIND_BIT(OS_INPUT_KIND_TOUCH) | \
   OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY) | \
   OS_INPUT_KIND_BIT(OS_INPUT_KIND_RELATIVE))

#define INPUT_KNOWN_CAPS \
  ((uint32_t)OS_INPUT_CAP_TOUCH | \
   (uint32_t)OS_INPUT_CAP_MULTI_TOUCH | \
   (uint32_t)OS_INPUT_CAP_PRESSURE | \
   (uint32_t)OS_INPUT_CAP_AREA | \
   (uint32_t)OS_INPUT_CAP_KEY | \
   (uint32_t)OS_INPUT_CAP_RELATIVE | \
   (uint32_t)OS_INPUT_CAP_IRQ_DRIVEN | \
   (uint32_t)OS_INPUT_CAP_SLEEP | \
   (uint32_t)OS_INPUT_CAP_HW_RESET)

#define INPUT_MAX_RAW_EXTENT    32768u
#define INPUT_MAX_SLOT_ID       16u

/* Lock hierarchy (strictly monotone across all paths):
 *   priv->ctrl_lock (os_typed_pi_lock, thread-only)
 *     < backend bus/GPIO locks (inside hw->ops->*)
 *       < g_input_reg.lock (spinlock)
 *         < priv->sync.session.lock (leaf spinlock, ISR-safe, zero blocking)
 */

typedef struct input_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       ctrl_lock;
  os_typed_wait_queue    rx_waiters;
} input_sync_priv;

typedef struct input_reg_ctx
{
  os_typed_cb_ctx                 base;
  os_input_backend               *backend;
  const os_input_family_config_t *fcfg;
  uint32_t                        ring_cap;
  uint32_t                        caps;
  uint32_t                        kinds;
} input_reg_ctx;

typedef struct input_listener_ctx
{
  os_typed_cb_ctx    base;
  os_input_listener *listener;
  uint32_t           event_mask;
} input_listener_ctx;

typedef struct input_read_wait_ctx
{
  os_input_dev *dev;
  uint32_t      start_abort_seq;
} input_read_wait_ctx;

_Static_assert(offsetof(input_sync_priv, sync) == 0u,
               "input_sync_priv.sync must sit at offset 0");
_Static_assert(sizeof(input_sync_priv) <=
                 sizeof(((struct os_input_dev *)0)->sync_storage),
               "os_input_dev.sync_storage too small for input_sync_priv");
_Static_assert(_Alignof(input_sync_priv) <= _Alignof(uint64_t),
               "os_input_dev.sync_storage alignment mismatch");

static os_typed_registry g_input_reg = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Result, Container, Initialization & Session Helpers
 * =========================================================================
 */

static inline os_result input_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_INPUT, 0u, 0u);
}

static inline os_result input_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_INPUT);
}

static inline input_sync_priv *dev_priv(os_input_dev *d)
{
  return (input_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline const input_sync_priv *dev_priv_const(const os_input_dev *d)
{
  return (const input_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_input_dev *dev_from_sync(os_typed_dev_sync *sync)
{
  input_sync_priv *priv = OS_CONTAINER_OF(sync, input_sync_priv, sync);
  return (os_input_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_input_dev, sync_storage));
}

static inline const os_input_dev *dev_from_sync_const(
  const os_typed_dev_sync *sync)
{
  const input_sync_priv *priv =
    OS_CONTAINER_OF(sync, const input_sync_priv, sync);
  return (const os_input_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_input_dev, sync_storage));
}

static inline bool input_is_initialized_acq(const os_input_dev *d)
{
  return d != NULL &&
         os_typed_dev_is_ready_acq(&dev_priv_const(d)->sync.slot_state);
}

static inline bool input_is_live_locked(const input_sync_priv *priv)
{
  return os_typed_dev_is_ready_acq(&priv->sync.slot_state) &&
         priv->sync.session.slot != 0u &&
         !os_typed_session_is_resetting_locked(&priv->sync.session);
}

static os_result acquire_session_op(os_input handle,
                                    bool allow_isr,
                                    bool cancel_on_close,
                                    uint32_t *out_abort_seq,
                                    os_input_dev **out_dev)
{
  os_typed_dev_sync *sync = NULL;

  *out_dev = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_acquire_op(&g_input_reg, handle.v, OS_DOMAIN_INPUT,
                                 allow_isr, cancel_on_close, out_abort_seq,
                                 &sync));
  *out_dev = dev_from_sync(sync);
  return OS_RESULT_OK;
}

static inline void release_session_op(os_input_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->sync.session);
}

static os_typed_listener_slot *input_get_listener_slot(
  os_typed_dev_sync *sync)
{
  return &dev_priv(dev_from_sync(sync))->listener_slot;
}

static void input_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_input_dev *d = dev_from_sync(sync);

  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
}

static void input_install_listener_locked(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *ctx)
{
  input_listener_ctx *ictx = OS_CONTAINER_OF(ctx, input_listener_ctx, base);
  os_input_dev *d = dev_from_sync(sync);

  d->listener = ictx->listener;
  d->listener_mask = ictx->event_mask;
}

static const os_typed_listener_update_ops g_input_listener_ops =
{
  .get_slot             = input_get_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = input_detach_listener_locked,
  .install_locked       = input_install_listener_locked,
  .post_change_unlocked = NULL
};

/* =========================================================================
 * Ring Buffer, Snapshot, D4 Transform & Notification Primitives
 * =========================================================================
 */

static inline uint64_t input_resolve_ts_us(uint64_t ts_us)
{
  return ts_us != 0u ? ts_us : (os_typed_now_ns() / UINT64_C(1000));
}

static void input_reset_ring_locked(os_input_dev *d)
{
  d->ring_head = 0u;
  d->ring_tail = 0u;
  d->ring_count = 0u;
  d->overflow_latched = false;
}

static void input_reset_buffers_locked(os_input_dev *d)
{
  input_reset_ring_locked(d);
  memset(&d->touch_snap, 0, sizeof(d->touch_snap));
  d->power_state = (uint8_t)OS_INPUT_POWER_OFF;
  d->faulted = false;
}

static inline os_typed_waiter *input_wake_reader_locked(
  os_input_dev *d,
  os_typed_wait_outcome outcome)
{
  return os_typed_wq_harvest_all_locked(&dev_priv(d)->rx_waiters, outcome);
}

static void input_make_touch_event(uint64_t ts_us,
                                   uint32_t frame_seq,
                                   const os_input_touch_point *pt,
                                   os_input_action action,
                                   bool zero_contact_metrics,
                                   bool frame_end,
                                   os_input_event *out_ev)
{
  out_ev->ts_us = ts_us;
  out_ev->frame_seq = frame_seq;
  out_ev->x = pt->x;
  out_ev->y = pt->y;
  out_ev->code = (uint16_t)pt->slot_id;
  out_ev->kind = (uint8_t)OS_INPUT_KIND_TOUCH;
  out_ev->action = (uint8_t)action;
  out_ev->pressure = zero_contact_metrics ? 0u : pt->pressure;
  out_ev->area = zero_contact_metrics ? 0u : pt->area;
  out_ev->flags = frame_end ? (uint8_t)OS_INPUT_EV_FLAG_FRAME_END
                            : (uint8_t)OS_INPUT_EV_FLAG_NONE;
  out_ev->reserved = 0u;
}

static void input_store_touch_snapshot_locked(
  os_input_dev *d,
  const os_input_touch_point *pts,
  uint8_t count,
  uint64_t ts_us,
  uint32_t frame_seq)
{
  d->touch_snap.ts_us = ts_us;
  d->touch_snap.frame_seq = frame_seq;
  d->touch_snap.count = count;
  memset(d->touch_snap.reserved, 0, sizeof(d->touch_snap.reserved));
  if (count > 0u && pts != NULL)
    {
      memcpy(d->touch_snap.points, pts,
             (size_t)count * sizeof(os_input_touch_point));
    }
  if (count < OS_INPUT_MAX_TOUCH_POINTS)
    {
      memset(&d->touch_snap.points[count], 0,
             (size_t)(OS_INPUT_MAX_TOUCH_POINTS - count) *
               sizeof(os_input_touch_point));
    }
}

static void transform_touch_point(uint16_t raw_w,
                                  uint16_t raw_h,
                                  uint8_t xform_flags,
                                  uint16_t raw_x,
                                  uint16_t raw_y,
                                  int16_t *out_x,
                                  int16_t *out_y)
{
  uint16_t rx = (raw_x >= raw_w) ? (uint16_t)(raw_w - 1u) : raw_x;
  uint16_t ry = (raw_y >= raw_h) ? (uint16_t)(raw_h - 1u) : raw_y;
  uint16_t x1;
  uint16_t y1;
  uint16_t out_w;
  uint16_t out_h;

  if ((xform_flags & (uint8_t)OS_INPUT_XFORM_SWAP_XY) != 0u)
    {
      x1 = ry;
      y1 = rx;
      out_w = raw_h;
      out_h = raw_w;
    }
  else
    {
      x1 = rx;
      y1 = ry;
      out_w = raw_w;
      out_h = raw_h;
    }

  if ((xform_flags & (uint8_t)OS_INPUT_XFORM_INVERT_X) != 0u)
    {
      x1 = (uint16_t)((out_w - 1u) - x1);
    }

  if ((xform_flags & (uint8_t)OS_INPUT_XFORM_INVERT_Y) != 0u)
    {
      y1 = (uint16_t)((out_h - 1u) - y1);
    }

  *out_x = (int16_t)x1;
  *out_y = (int16_t)y1;
}

static inline void ring_push_locked(os_input_dev *d, const os_input_event *ev)
{
  uint32_t next = d->ring_tail + 1u;

  d->ring[d->ring_tail] = *ev;
  d->ring_tail = (next >= d->ring_cap) ? 0u : next;
  d->ring_count++;
}

static void ring_drop_for_space_locked(os_input_dev *d,
                                       uint32_t need,
                                       bool *out_overflowed)
{
  bool overflowed = false;

  /* Guarantee free >= need by dropping whole oldest frames only */
  while ((d->ring_cap - d->ring_count) < need && d->ring_count > 0u)
    {
      bool frame_end = false;
      while (d->ring_count > 0u && !frame_end)
        {
          uint32_t next = d->ring_head + 1u;
          frame_end = (d->ring[d->ring_head].flags &
                       (uint8_t)OS_INPUT_EV_FLAG_FRAME_END) != 0u;
          d->ring_head = (next >= d->ring_cap) ? 0u : next;
          d->ring_count--;
          d->overflow_count = os_typed_sat_add_u32(d->overflow_count, 1u);
          d->overflow_latched = true;
          overflowed = true;
        }
    }

  if (out_overflowed != NULL)
    {
      *out_overflowed = overflowed;
    }
}

static void capture_listener_locked(os_input_dev *d,
                                    uint32_t notify_events,
                                    os_input_listener **out_cb,
                                    void (**out_fn)(os_input_listener *self,
                                                    uint32_t events),
                                    uint32_t *out_hits)
{
  input_sync_priv *priv = dev_priv(d);
  uint32_t hits;

  *out_cb = NULL;
  *out_fn = NULL;
  *out_hits = 0u;

  hits = notify_events & d->listener_mask;
  if (hits == 0u ||
      d->listener == NULL ||
      d->listener->on_event == NULL ||
      !os_typed_session_accepts_user_io_locked(&priv->sync.session))
    {
      return;
    }

  if (!os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                  &priv->listener_slot))
    {
      return;
    }

  OS_TYPED_LISTENER_SNAPSHOT(*out_cb, *out_fn, d->listener, on_event);
  *out_hits = hits;
}

static void finish_notify_unlocked(os_input_dev *d,
                                   os_typed_waiter *rx_wake,
                                   os_input_listener *cb,
                                   void (*fn)(os_input_listener *self,
                                              uint32_t events),
                                   uint32_t hits)
{
  input_sync_priv *priv = dev_priv(d);

  os_typed_wq_post(rx_wake);

  if (cb != NULL && fn != NULL)
    {
      fn(cb, hits);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

static uint32_t cancel_all_touches_locked(os_input_dev *d,
                                          uint64_t ts_us,
                                          os_typed_waiter **out_rx_wake)
{
  uint8_t prev_count = d->touch_snap.count;
  uint32_t i;
  uint32_t fseq;
  bool overflowed = false;
  uint32_t notify_events;

  if (prev_count == 0u)
    {
      return 0u;
    }

  if (prev_count > OS_INPUT_MAX_TOUCH_POINTS)
    {
      prev_count = OS_INPUT_MAX_TOUCH_POINTS;
    }

  if ((uint32_t)prev_count > d->ring_cap)
    {
      return 0u;
    }

  ts_us = input_resolve_ts_us(ts_us);
  ring_drop_for_space_locked(d, (uint32_t)prev_count, &overflowed);

  d->frame_seq++;
  fseq = d->frame_seq;

  for (i = 0u; i < (uint32_t)prev_count; i++)
    {
      os_input_event ev;
      input_make_touch_event(ts_us, fseq, &d->touch_snap.points[i],
                             OS_INPUT_ACTION_CANCEL, true,
                             (i + 1u) == (uint32_t)prev_count, &ev);
      ring_push_locked(d, &ev);
    }

  d->event_count += (uint64_t)prev_count;
  d->frame_count++;
  input_store_touch_snapshot_locked(d, NULL, 0u, ts_us, fseq);

  notify_events = OS_INPUT_EV_DATA;
  if (overflowed)
    {
      notify_events |= OS_INPUT_EV_OVERFLOW;
    }

  if (out_rx_wake != NULL)
    {
      *out_rx_wake = input_wake_reader_locked(d, OS_TYPED_WAIT_WOKEN);
    }

  return notify_events;
}

/* =========================================================================
 * Backend Registration & Two-Pass Family Reset
 * =========================================================================
 */

static os_typed_waiter *input_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_input_dev *d = dev_from_sync(sync);

  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
  return input_wake_reader_locked(d, OS_TYPED_WAIT_CANCELLED);
}

static void input_reset_pass1_drain(os_typed_dev_sync *sync)
{
  input_sync_priv *priv = OS_CONTAINER_OF(sync, input_sync_priv, sync);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void input_reset_pass2(os_typed_dev_sync *sync)
{
  os_input_dev *d = dev_from_sync(sync);
  input_sync_priv *priv = OS_CONTAINER_OF(sync, input_sync_priv, sync);
  os_input_backend *hw;
  bool was_open;
  bool was_quarantined;
  bool stop_ok = true;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  /* Single quiesce guarantees OPENING == CLOSING == false and active_ops == 0,
   * so no concurrent ctrl_lock holders or backend submitters remain.
   */
  os_typed_session_wait_quiesce_force(&sync->session);
  os_typed_pi_lock_acquire_force(&priv->ctrl_lock);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_state_locked(&sync->session) !=
             OS_TYPED_SESS_CLOSED;
  was_quarantined = os_typed_sync_is_quarantined(sync);
  hw = d->hw;
  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
  d->reader_busy = false;
  input_reset_buffers_locked(d);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if ((was_open || was_quarantined) && hw != NULL && hw->ops != NULL &&
      hw->ops->stop != NULL)
    {
      if (input_norm_res(hw->ops->stop(hw)).code != OS_OK)
        {
          stop_ok = false;
        }
    }

  os_typed_sync_set_quarantined(sync, !stop_ok);
  if (hw != NULL && stop_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_pi_lock_destroy(&priv->ctrl_lock);
  os_typed_reg_reset_pass2_destroy_listener(sync, &priv->listener_slot);
  os_typed_session_destroy(&sync->session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(d, 0, offsetof(struct os_input_dev, sync_storage));
}

void os_input_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_input_reg,
                              input_reset_pass1_locked,
                              input_reset_pass1_drain,
                              input_reset_pass2,
                              NULL);
}

static os_result input_reg_init_inplace(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *base)
{
  input_sync_priv *priv = OS_CONTAINER_OF(sync, input_sync_priv, sync);
  os_result res;
  (void)base;

  res = os_typed_listener_slot_init(&priv->listener_slot);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_pi_lock_init(&priv->ctrl_lock);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      return res;
    }

  os_typed_wq_init(&priv->rx_waiters);
  return OS_RESULT_OK;
}

static void input_reg_destroy_inplace(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *base)
{
  input_sync_priv *priv = OS_CONTAINER_OF(sync, input_sync_priv, sync);
  (void)base;

  os_typed_pi_lock_destroy(&priv->ctrl_lock);
  os_typed_listener_slot_destroy(&priv->listener_slot);
}

static bool input_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                     const os_typed_cb_ctx *base)
{
  const input_sync_priv *priv =
    OS_CONTAINER_OF(sync, const input_sync_priv, sync);
  const os_input_dev *d = dev_from_sync_const(sync);
  (void)base;

  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot) ||
         d->reader_busy ||
         !os_typed_wq_empty_locked(&priv->rx_waiters);
}

static os_result input_reg_apply_locked(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *base,
                                        bool is_rereg)
{
  os_input_dev *d = dev_from_sync(sync);
  input_reg_ctx *ctx = OS_CONTAINER_OF(base, input_reg_ctx, base);
  os_input_dev *cur_owner;

  cur_owner = __atomic_load_n(&ctx->backend->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != d)
    {
      return input_res(OS_BUSY);
    }

  if (is_rereg && d->hw != NULL && d->hw != ctx->backend)
    {
      __atomic_store_n(&d->hw->owner, NULL, __ATOMIC_RELEASE);
    }

  memset(d, 0, offsetof(struct os_input_dev, sync_storage));
  d->hw = ctx->backend;
  d->config = *ctx->fcfg;
  d->ring = (os_input_event *)(uintptr_t)ctx->fcfg->event_ring;
  d->ring_cap = ctx->ring_cap;
  d->active_transform_flags = ctx->fcfg->transform_flags;
  d->power_state = (uint8_t)OS_INPUT_POWER_OFF;

  d->info.caps = ctx->caps;
  d->info.kinds = ctx->kinds;
  d->info.event_queue_capacity = ctx->ring_cap;
  d->info.firmware_version = ctx->backend->info.firmware_version;
  d->info.raw_width = ctx->fcfg->raw_width;
  d->info.raw_height = ctx->fcfg->raw_height;
  d->info.vendor_id = ctx->backend->info.vendor_id;
  d->info.product_id = ctx->backend->info.product_id;
  d->info.max_contacts = ctx->fcfg->max_contacts;
  d->info.default_transform_flags = ctx->fcfg->transform_flags;
  d->info.reserved = 0u;

  __atomic_store_n(&ctx->backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_input_reg_ops =
{
  .init_inplace    = input_reg_init_inplace,
  .destroy_inplace = input_reg_destroy_inplace,
  .is_busy_locked  = input_reg_is_busy_locked,
  .apply_locked    = input_reg_apply_locked
};

os_result os_input_register_device(const os_device_desc *dev,
                                   os_input_backend *backend)
{
  const os_input_family_config_t *fcfg;
  const os_input_backend_ops *ops;
  os_input_dev *d;
  input_sync_priv *priv;
  input_reg_ctx ctx;
  uint32_t ring_cap;
  uint32_t caps;
  uint32_t kinds;

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || backend == NULL || backend->ops == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_INPUT, OS_DOMAIN_INPUT));

  ops = backend->ops;
  if (ops->start == NULL || ops->stop == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_input_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->event_ring == NULL ||
      ((uintptr_t)fcfg->event_ring % _Alignof(os_input_event)) != 0u ||
      fcfg->event_ring_bytes < 2u * (uint32_t)sizeof(os_input_event) ||
      (fcfg->event_ring_bytes % (uint32_t)sizeof(os_input_event)) != 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  ring_cap = fcfg->event_ring_bytes / (uint32_t)sizeof(os_input_event);
  caps = backend->info.caps;
  kinds = backend->info.kinds;

  if (fcfg->max_contacts > OS_INPUT_MAX_TOUCH_POINTS ||
      (fcfg->transform_flags & ~(uint8_t)OS_INPUT_XFORM_MASK) != 0u ||
      kinds == 0u ||
      (kinds & ~INPUT_KNOWN_KINDS) != 0u ||
      (caps & ~INPUT_KNOWN_CAPS) != 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((((kinds & OS_INPUT_KIND_BIT(OS_INPUT_KIND_TOUCH)) != 0u) !=
       ((caps & (uint32_t)OS_INPUT_CAP_TOUCH) != 0u)) ||
      (((kinds & OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY)) != 0u) !=
       ((caps & (uint32_t)OS_INPUT_CAP_KEY) != 0u)) ||
      (((kinds & OS_INPUT_KIND_BIT(OS_INPUT_KIND_RELATIVE)) != 0u) !=
       ((caps & (uint32_t)OS_INPUT_CAP_RELATIVE) != 0u)))
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if (((caps & (uint32_t)OS_INPUT_CAP_SLEEP) != 0u && ops->set_power == NULL) ||
      ((caps & (uint32_t)OS_INPUT_CAP_HW_RESET) != 0u && ops->hw_reset == NULL))
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((caps & (uint32_t)OS_INPUT_CAP_MULTI_TOUCH) != 0u &&
      ((caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u || fcfg->max_contacts < 2u))
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((caps & (uint32_t)OS_INPUT_CAP_TOUCH) != 0u &&
      (fcfg->max_contacts < 1u ||
       fcfg->raw_width < 1u ||
       fcfg->raw_height < 1u ||
       fcfg->raw_width > INPUT_MAX_RAW_EXTENT ||
       fcfg->raw_height > INPUT_MAX_RAW_EXTENT ||
       ring_cap < 2u * (uint32_t)fcfg->max_contacts))
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  d = (os_input_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  ctx.base._tag = 0u;
  ctx.backend = backend;
  ctx.fcfg = fcfg;
  ctx.ring_cap = ring_cap;
  ctx.caps = caps;
  ctx.kinds = kinds;

  return os_typed_reg_register_or_update(&g_input_reg, &priv->sync,
                                         OS_DOMAIN_INPUT, &g_input_reg_ops,
                                         &ctx.base);
}

/* =========================================================================
 * Backend Non-Blocking Event Submission Hooks (ISR-Safe & Thread-Safe)
 * =========================================================================
 */

static uint8_t input_parse_sort_touch_points(
  const os_input_dev *dev,
  const os_input_raw_touch_frame *frame,
  os_input_touch_point *out_pts,
  uint16_t *out_seen_mask)
{
  uint8_t raw_cnt = frame->count;
  uint8_t valid_new = 0u;
  uint16_t seen_mask = 0u;
  uint32_t i;

  if (raw_cnt > dev->config.max_contacts)
    {
      raw_cnt = dev->config.max_contacts;
    }
  if (raw_cnt > OS_INPUT_MAX_TOUCH_POINTS)
    {
      raw_cnt = OS_INPUT_MAX_TOUCH_POINTS;
    }

  /* Parse, deduplicate, transform via D4, and sort by ascending slot_id */
  for (i = 0u; i < (uint32_t)raw_cnt; i++)
    {
      const os_input_raw_touch_point *rp = &frame->points[i];
      uint16_t bit;
      os_input_touch_point pt;
      uint8_t pos;

      if (rp->slot_id >= INPUT_MAX_SLOT_ID)
        {
          continue;
        }

      bit = (uint16_t)(1u << rp->slot_id);
      if ((seen_mask & bit) != 0u)
        {
          continue;
        }
      seen_mask |= bit;

      transform_touch_point(dev->config.raw_width,
                            dev->config.raw_height,
                            dev->active_transform_flags,
                            rp->raw_x,
                            rp->raw_y,
                            &pt.x,
                            &pt.y);
      pt.slot_id = rp->slot_id;
      pt.pressure = rp->pressure;
      pt.area = rp->area;
      pt.active = 1u;

      pos = valid_new;
      while (pos > 0u && out_pts[pos - 1u].slot_id > pt.slot_id)
        {
          out_pts[pos] = out_pts[pos - 1u];
          pos--;
        }
      out_pts[pos] = pt;
      valid_new++;
    }

  *out_seen_mask = seen_mask;
  return valid_new;
}

static uint32_t input_count_disappeared_slots(
  const os_input_touch_snapshot *snap,
  uint8_t prev_count,
  uint16_t seen_mask,
  uint16_t *out_prev_mask)
{
  uint16_t prev_mask = 0u;
  uint32_t up_count = 0u;
  uint32_t i;

  for (i = 0u; i < (uint32_t)prev_count; i++)
    {
      uint8_t sid = snap->points[i].slot_id;
      if (sid < INPUT_MAX_SLOT_ID)
        {
          uint16_t bit = (uint16_t)(1u << sid);
          prev_mask |= bit;
          if ((seen_mask & bit) == 0u)
            {
              up_count++;
            }
        }
    }

  *out_prev_mask = prev_mask;
  return up_count;
}

static void input_emit_touch_diff_locked(
  os_input_dev *dev,
  const os_input_touch_point *new_pts,
  uint8_t valid_new,
  uint8_t prev_count,
  uint16_t seen_mask,
  uint16_t prev_mask,
  uint32_t emit_count,
  uint64_t ts_us,
  uint32_t fseq)
{
  uint32_t written = 0u;
  uint32_t i;

  /* Emit UP for disappeared contacts first, then DOWN/MOVE for active ones */
  for (i = 0u; i < (uint32_t)prev_count; i++)
    {
      const os_input_touch_point *old_pt = &dev->touch_snap.points[i];
      if (old_pt->slot_id < INPUT_MAX_SLOT_ID &&
          (seen_mask & (uint16_t)(1u << old_pt->slot_id)) == 0u)
        {
          os_input_event ev;
          written++;
          input_make_touch_event(ts_us, fseq, old_pt, OS_INPUT_ACTION_UP,
                                 true, written == emit_count, &ev);
          ring_push_locked(dev, &ev);
        }
    }

  for (i = 0u; i < (uint32_t)valid_new; i++)
    {
      const os_input_touch_point *pt = &new_pts[i];
      bool existed = (prev_mask & (uint16_t)(1u << pt->slot_id)) != 0u;
      os_input_event ev;

      written++;
      input_make_touch_event(ts_us, fseq, pt,
                             existed ? OS_INPUT_ACTION_MOVE
                                     : OS_INPUT_ACTION_DOWN,
                             false, written == emit_count, &ev);
      ring_push_locked(dev, &ev);
    }
}

void os_input_backend_submit_touch_frame(os_input_dev *dev,
                                         const os_input_raw_touch_frame *frame)
{
  os_input_touch_point new_pts[OS_INPUT_MAX_TOUCH_POINTS];
  input_sync_priv *priv;
  irqstate_t flags;
  uint8_t valid_new;
  uint8_t prev_count;
  uint16_t seen_mask = 0u;
  uint16_t prev_mask = 0u;
  uint32_t up_count;
  uint32_t emit_count;
  uint32_t fseq;
  uint64_t ts_us;
  bool overflowed = false;
  uint32_t notify_events;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;

  if (frame == NULL || !input_is_initialized_acq(dev))
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!input_is_live_locked(priv) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      (dev->info.caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  valid_new = input_parse_sort_touch_points(dev, frame, new_pts, &seen_mask);
  prev_count = dev->touch_snap.count;
  if (prev_count > OS_INPUT_MAX_TOUCH_POINTS)
    {
      prev_count = OS_INPUT_MAX_TOUCH_POINTS;
    }

  /* Suppress silent empty-to-empty frames */
  if (prev_count == 0u && valid_new == 0u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  up_count = input_count_disappeared_slots(&dev->touch_snap, prev_count,
                                           seen_mask, &prev_mask);
  emit_count = up_count + (uint32_t)valid_new;
  if (emit_count == 0u || emit_count > dev->ring_cap)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  ring_drop_for_space_locked(dev, emit_count, &overflowed);

  dev->frame_seq++;
  fseq = dev->frame_seq;
  ts_us = input_resolve_ts_us(frame->ts_us);

  input_emit_touch_diff_locked(dev, new_pts, valid_new, prev_count,
                               seen_mask, prev_mask, emit_count, ts_us, fseq);
  dev->event_count += (uint64_t)emit_count;
  dev->frame_count++;
  input_store_touch_snapshot_locked(dev, new_pts, valid_new, ts_us, fseq);

  notify_events = OS_INPUT_EV_DATA |
                  (overflowed ? OS_INPUT_EV_OVERFLOW : 0u);
  rx_wake = input_wake_reader_locked(dev, OS_TYPED_WAIT_WOKEN);
  capture_listener_locked(dev, notify_events, &cb, &fn, &hits);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  finish_notify_unlocked(dev, rx_wake, cb, fn, hits);
}

void os_input_backend_cancel_all_touches(os_input_dev *dev, uint64_t ts_us)
{
  input_sync_priv *priv;
  irqstate_t flags;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;

  if (!input_is_initialized_acq(dev))
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (input_is_live_locked(priv) &&
      os_typed_session_tracks_hw_locked(&priv->sync.session))
    {
      uint32_t notify_events = cancel_all_touches_locked(dev, ts_us, &rx_wake);
      if (notify_events != 0u)
        {
          capture_listener_locked(dev, notify_events, &cb, &fn, &hits);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  finish_notify_unlocked(dev, rx_wake, cb, fn, hits);
}

static bool input_event_action_valid(uint8_t kind, uint8_t action)
{
  if (kind == (uint8_t)OS_INPUT_KIND_KEY)
    {
      return action == (uint8_t)OS_INPUT_ACTION_DOWN ||
             action == (uint8_t)OS_INPUT_ACTION_UP ||
             action == (uint8_t)OS_INPUT_ACTION_REPEAT ||
             action == (uint8_t)OS_INPUT_ACTION_CANCEL;
    }

  if (kind == (uint8_t)OS_INPUT_KIND_RELATIVE)
    {
      return action == (uint8_t)OS_INPUT_ACTION_DELTA;
    }

  return false;
}

void os_input_backend_submit_event(os_input_dev *dev,
                                   const os_input_event *event)
{
  input_sync_priv *priv;
  irqstate_t flags;
  os_input_event norm;
  bool overflowed = false;
  uint32_t notify_events;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;

  if (event == NULL || !input_is_initialized_acq(dev))
    {
      return;
    }

  if (!input_event_action_valid(event->kind, event->action))
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!input_is_live_locked(priv) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      (dev->info.kinds & OS_INPUT_KIND_BIT(event->kind)) == 0u)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  ring_drop_for_space_locked(dev, 1u, &overflowed);

  norm = *event;
  norm.ts_us = input_resolve_ts_us(norm.ts_us);
  dev->frame_seq++;
  norm.frame_seq = dev->frame_seq;
  norm.flags = (uint8_t)OS_INPUT_EV_FLAG_FRAME_END;
  norm.reserved = 0u;

  ring_push_locked(dev, &norm);
  dev->event_count++;
  dev->frame_count++;

  notify_events = OS_INPUT_EV_DATA |
                  (overflowed ? OS_INPUT_EV_OVERFLOW : 0u);
  rx_wake = input_wake_reader_locked(dev, OS_TYPED_WAIT_WOKEN);
  capture_listener_locked(dev, notify_events, &cb, &fn, &hits);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  finish_notify_unlocked(dev, rx_wake, cb, fn, hits);
}

void os_input_backend_report_error(os_input_dev *dev,
                                   os_input_error_event event)
{
  input_sync_priv *priv;
  irqstate_t flags;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;

  if (!input_is_initialized_acq(dev))
    {
      return;
    }

  if (event != OS_INPUT_ERR_EV_TRANSIENT &&
      event != OS_INPUT_ERR_EV_RECOVERED &&
      event != OS_INPUT_ERR_EV_FATAL)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (input_is_live_locked(priv) &&
      os_typed_session_tracks_hw_locked(&priv->sync.session))
    {
      uint32_t notify_events = OS_INPUT_EV_ERROR;
      switch (event)
        {
          case OS_INPUT_ERR_EV_TRANSIENT:
            dev->error_count = os_typed_sat_add_u32(dev->error_count, 1u);
            break;

          case OS_INPUT_ERR_EV_RECOVERED:
            dev->recovery_count = os_typed_sat_add_u32(dev->recovery_count, 1u);
            dev->faulted = false;
            break;

          case OS_INPUT_ERR_EV_FATAL:
            dev->error_count = os_typed_sat_add_u32(dev->error_count, 1u);
            dev->faulted = true;
            notify_events |= cancel_all_touches_locked(dev, 0u, &rx_wake);
            break;
        }

      capture_listener_locked(dev, notify_events, &cb, &fn, &hits);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  finish_notify_unlocked(dev, rx_wake, cb, fn, hits);
}

/* =========================================================================
 * Exclusive Single-Session Lifecycle (open / close / abort)
 * =========================================================================
 */

os_result os_input_open_device(const struct os_device_desc *dev,
                               os_input *out)
{
  os_input_dev *d;
  input_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  bool hw_started = false;
  irqstate_t flags;
  os_result res;

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_INPUT, OS_DOMAIN_INPUT,
                                      out != NULL ? &out->v : NULL));

  d = (os_input_dev *)(uintptr_t)dev->runtime;
  if (!input_is_initialized_acq(d))
    {
      return input_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_reg_begin_open(&g_input_reg, &priv->sync,
                                OS_DOMAIN_INPUT, &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? input_res(OS_UNAVAILABLE) : res;
    }

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_INPUT);
  if (res.code != OS_OK)
    {
      os_typed_session_abort_open(&priv->sync.session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!input_is_live_locked(priv) || d->hw == NULL ||
      d->hw->ops == NULL || d->hw->ops->start == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = input_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }
  input_reset_buffers_locked(d);
  d->frame_seq = 0u;
  d->event_count = 0u;
  d->frame_count = 0u;
  d->overflow_count = 0u;
  d->error_count = 0u;
  d->recovery_count = 0u;
  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
  d->active_transform_flags = d->config.transform_flags;
  d->power_state = (uint8_t)OS_INPUT_POWER_ACTIVE;
  d->reader_busy = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = d->hw->ops->start(d->hw);
  if (res.code != OS_OK)
    {
      res = input_norm_res(res);
      goto fail_unlock;
    }
  hw_started = true;

  /* Release ctrl_lock strictly BEFORE leaving OPENING so Pass 2
   * wait_quiesce_force guarantees ctrl_lock has no active holder once
   * commit_open publishes OPEN.
   */
  os_typed_pi_lock_release(&priv->ctrl_lock);
  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      os_typed_pi_lock_acquire_force(&priv->ctrl_lock);
      res = input_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_unlock:
  if (hw_started && d->hw != NULL && d->hw->ops != NULL &&
      d->hw->ops->stop != NULL)
    {
      if (input_norm_res(d->hw->ops->stop(d->hw)).code != OS_OK)
        {
          os_typed_sync_set_quarantined(&priv->sync, true);
        }
    }
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  input_reset_buffers_locked(d);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_input_open(const os_input_alias *alias, os_input *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_INPUT_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_INPUT, OS_DOMAIN_INPUT,
                                        &dev));
  return os_input_open_device(dev, out);
}

os_result os_input_open_path(const char *path, os_input *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_INPUT_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_INPUT, OS_DOMAIN_INPUT,
                                       &dev));
  return os_input_open_device(dev, out);
}

os_result os_input_close(os_input input, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_input_dev *d;
  input_sync_priv *priv;
  os_typed_waiter *rx_wake;
  irqstate_t flags;
  os_result wres;

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  /* Step 1: mark session closing before touching ctrl_lock (zero AB-BA) */
  OS_TRY(os_typed_reg_begin_close(&g_input_reg, input.v, OS_DOMAIN_INPUT,
                                  NULL, &sync));

  d = dev_from_sync(sync);
  priv = dev_priv(d);

  /* Step 2: wake any blocked reader immediately so it exits with OS_CANCELLED */
  flags = spin_lock_irqsave(&sync->session.lock);
  rx_wake = input_wake_reader_locked(d, OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(rx_wake);

  /* Step 3: drain all in-flight ops and listener callbacks BEFORE ctrl_lock.
   * On timeout, os_typed_session_wait_quiesce atomically cancels close.
   */
  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_INPUT));

  /* Step 4: active_ops == 0; serialize stop() under ctrl_lock */
  wres = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_INPUT);
  if (wres.code != OS_OK)
    {
      os_typed_session_cancel_close(&sync->session);
      return wres;
    }

  if (d->hw != NULL && d->hw->ops != NULL && d->hw->ops->stop != NULL)
    {
      os_result stop_res = os_typed_norm_res(d->hw->ops->stop(d->hw),
                                             OS_DOMAIN_INPUT);
      if (stop_res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->ctrl_lock);
          os_typed_session_cancel_close(&sync->session);
          return stop_res;
        }
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
  d->reader_busy = false;
  input_reset_buffers_locked(d);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_pi_lock_release(&priv->ctrl_lock);
  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

os_result os_input_abort(os_input input)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  os_typed_waiter *rx_wake;
  irqstate_t flags;

  OS_TRY(acquire_session_op(input, true, false, NULL, &d));

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  rx_wake = input_wake_reader_locked(d, OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(rx_wake);
  release_session_op(d);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Dual Consumption API (read / get_touch_state / flush)
 * =========================================================================
 */

static bool input_read_still_empty_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const input_read_wait_ctx *ctx = (const input_read_wait_ctx *)arg;
  (void)q;
  return ctx->dev->ring_count == 0u &&
         !os_typed_session_is_aborted_locked(&dev_priv(ctx->dev)->sync.session,
                                             ctx->start_abort_seq);
}

os_result os_input_read(os_input input,
                        os_input_event *events,
                        uint32_t capacity,
                        uint32_t *out_count,
                        os_deadline deadline)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  input_read_wait_ctx wctx;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result wres = OS_RESULT_OK;
  os_result res;
  uint32_t popped = 0u;

  if (out_count != NULL)
    {
      *out_count = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (events == NULL || out_count == NULL || capacity == 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(input, false, false, &start_abort_seq, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_session_op(d);
      return input_res(OS_CANCELLED);
    }

  if (d->reader_busy)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_session_op(d);
      return input_res(OS_BUSY);
    }

  d->reader_busy = true;
  if (d->ring_count == 0u)
    {
      wctx.dev = d;
      wctx.start_abort_seq = start_abort_seq;
      wres = os_typed_wq_wait_deadline_locked(&priv->rx_waiters,
                                              &priv->sync.session.lock,
                                              &flags,
                                              0u,
                                              input_read_still_empty_locked,
                                              (uintptr_t)&wctx,
                                              deadline,
                                              OS_DOMAIN_INPUT);
    }

  if (d->ring_count > 0u)
    {
      uint32_t n = (d->ring_count < capacity) ? d->ring_count : capacity;
      uint32_t head = d->ring_head;
      uint32_t first = d->ring_cap - head;

      if (first >= n)
        {
          memcpy(events, &d->ring[head], (size_t)n * sizeof(os_input_event));
          head += n;
          if (head == d->ring_cap)
            {
              head = 0u;
            }
        }
      else
        {
          uint32_t second = n - first;
          memcpy(events, &d->ring[head],
                 (size_t)first * sizeof(os_input_event));
          memcpy(&events[first], d->ring,
                 (size_t)second * sizeof(os_input_event));
          head = second;
        }
      d->ring_head = head;
      d->ring_count -= n;

      if (d->overflow_latched)
        {
          events[0].flags |= (uint8_t)OS_INPUT_EV_FLAG_OVERFLOW;
          d->overflow_latched = false;
        }

      popped = n;
      res = OS_RESULT_OK;
    }
  else if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                              start_abort_seq))
    {
      res = input_res(OS_CANCELLED);
    }
  else
    {
      res = (wres.code != OS_OK) ? wres : input_res(OS_TIMEOUT);
    }

  d->reader_busy = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  *out_count = popped;
  release_session_op(d);
  return res;
}

os_result os_input_get_touch_state(os_input input,
                                   os_input_touch_snapshot *out)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(input, true, false, NULL, &d));

  if ((d->info.caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u)
    {
      release_session_op(d);
      return input_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  *out = d->touch_snap;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_session_op(d);
  return OS_RESULT_OK;
}

os_result os_input_flush(os_input input)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  irqstate_t flags;

  OS_TRY(acquire_session_op(input, true, false, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  input_reset_ring_locked(d);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_session_op(d);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Info, Telemetry, Transform, Power, Reset & Intrusive Listener
 * =========================================================================
 */

os_result os_input_get_info(os_input input, os_input_info *out)
{
  os_input_dev *d = NULL;

  if (out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(input, true, false, NULL, &d));
  *out = d->info;
  release_session_op(d);
  return OS_RESULT_OK;
}

os_result os_input_get_state(os_input input, os_input_state *out)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(input, true, false, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->event_count = d->event_count;
  out->frame_count = d->frame_count;
  out->overflow_count = d->overflow_count;
  out->error_count = d->error_count;
  out->recovery_count = d->recovery_count;
  out->queued_events = d->ring_count;
  if ((d->active_transform_flags & (uint8_t)OS_INPUT_XFORM_SWAP_XY) != 0u)
    {
      out->logical_width = d->config.raw_height;
      out->logical_height = d->config.raw_width;
    }
  else
    {
      out->logical_width = d->config.raw_width;
      out->logical_height = d->config.raw_height;
    }
  out->active_contacts = d->touch_snap.count;
  out->transform_flags = d->active_transform_flags;
  out->power_state = d->power_state;
  out->faulted = d->faulted;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_session_op(d);
  return OS_RESULT_OK;
}

os_result os_input_get_transform(os_input input, os_input_transform *out)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  uint8_t xflags;
  irqstate_t flags;

  if (out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(input, true, false, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  xflags = d->active_transform_flags;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  out->swap_xy = (xflags & (uint8_t)OS_INPUT_XFORM_SWAP_XY) != 0u;
  out->invert_x = (xflags & (uint8_t)OS_INPUT_XFORM_INVERT_X) != 0u;
  out->invert_y = (xflags & (uint8_t)OS_INPUT_XFORM_INVERT_Y) != 0u;
  out->reserved = 0u;

  release_session_op(d);
  return OS_RESULT_OK;
}

os_result os_input_set_transform(os_input input,
                                 const os_input_transform *transform)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  uint8_t new_flags = (uint8_t)OS_INPUT_XFORM_NONE;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (transform == NULL || transform->reserved != 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(input, false, false, NULL, &d));

  if ((d->info.caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u)
    {
      release_session_op(d);
      return input_res(OS_UNSUPPORTED);
    }

  if (transform->swap_xy)
    {
      new_flags |= (uint8_t)OS_INPUT_XFORM_SWAP_XY;
    }
  if (transform->invert_x)
    {
      new_flags |= (uint8_t)OS_INPUT_XFORM_INVERT_X;
    }
  if (transform->invert_y)
    {
      new_flags |= (uint8_t)OS_INPUT_XFORM_INVERT_Y;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (new_flags != d->active_transform_flags)
    {
      if (d->touch_snap.count > 0u)
        {
          uint32_t notify_events =
            cancel_all_touches_locked(d, 0u, &rx_wake);
          if (notify_events != 0u)
            {
              capture_listener_locked(d, notify_events, &cb, &fn, &hits);
            }
        }
      d->active_transform_flags = new_flags;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  finish_notify_unlocked(d, rx_wake, cb, fn, hits);
  release_session_op(d);
  return OS_RESULT_OK;
}

static os_typed_pi_lock *input_get_ctrl_lock(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, input_sync_priv, sync)->ctrl_lock;
}

os_result os_input_set_power(os_input input, os_input_power_state state)
{
  os_typed_dev_sync *sync = NULL;
  os_input_dev *d;
  input_sync_priv *priv;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;
  irqstate_t flags;
  os_result res;
  bool same_state;

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (state != OS_INPUT_POWER_ACTIVE && state != OS_INPUT_POWER_SLEEP)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_input_reg, input.v, OS_DOMAIN_INPUT,
                                    input_get_ctrl_lock,
                                    OS_DEADLINE_INFINITE, NULL, &sync));
  d = dev_from_sync(sync);
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  same_state = (d->power_state == (uint8_t)state);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (same_state)
    {
      res = OS_RESULT_OK;
    }
  else if ((d->info.caps & (uint32_t)OS_INPUT_CAP_SLEEP) == 0u ||
           d->hw == NULL || d->hw->ops == NULL ||
           d->hw->ops->set_power == NULL)
    {
      res = input_res(OS_UNSUPPORTED);
    }
  else
    {
      res = input_norm_res(d->hw->ops->set_power(d->hw, state));
      if (res.code == OS_OK)
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          d->power_state = (uint8_t)state;
          if (state == OS_INPUT_POWER_SLEEP)
            {
              uint32_t notify_events =
                cancel_all_touches_locked(d, 0u, &rx_wake);
              if (notify_events != 0u)
                {
                  capture_listener_locked(d, notify_events, &cb, &fn, &hits);
                }
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  finish_notify_unlocked(d, rx_wake, cb, fn, hits);
  release_session_op(d);
  return res;
}

os_result os_input_hw_reset(os_input input)
{
  os_typed_dev_sync *sync = NULL;
  os_input_dev *d;
  input_sync_priv *priv;
  os_typed_waiter *rx_wake = NULL;
  os_input_listener *cb = NULL;
  void (*fn)(os_input_listener *self, uint32_t events) = NULL;
  uint32_t hits = 0u;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_enter_ctrl_op(&g_input_reg, input.v, OS_DOMAIN_INPUT,
                                    input_get_ctrl_lock,
                                    OS_DEADLINE_INFINITE, NULL, &sync));
  d = dev_from_sync(sync);
  priv = dev_priv(d);

  if ((d->info.caps & (uint32_t)OS_INPUT_CAP_HW_RESET) == 0u ||
      d->hw == NULL || d->hw->ops == NULL || d->hw->ops->hw_reset == NULL)
    {
      res = input_res(OS_UNSUPPORTED);
    }
  else
    {
      res = input_norm_res(d->hw->ops->hw_reset(d->hw));
      if (res.code == OS_OK)
        {
          uint32_t notify_events;
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          d->power_state = (uint8_t)OS_INPUT_POWER_ACTIVE;
          d->faulted = false;
          notify_events = cancel_all_touches_locked(d, 0u, &rx_wake);
          if (notify_events != 0u)
            {
              capture_listener_locked(d, notify_events, &cb, &fn, &hits);
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  finish_notify_unlocked(d, rx_wake, cb, fn, hits);
  release_session_op(d);
  return res;
}

os_result os_input_set_listener(os_input input,
                                os_input_listener *listener,
                                uint32_t event_mask)
{
  input_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;

  return os_typed_reg_set_listener(&g_input_reg, input.v, OS_DOMAIN_INPUT,
                                   event_mask, (uint32_t)OS_INPUT_EV_ALL,
                                   listener != NULL, &g_input_listener_ops,
                                   &ctx.base);
}
