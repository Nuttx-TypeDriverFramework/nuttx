#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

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

#define INPUT_MAX_RAW_EXTENT 32768u
#define INPUT_MAX_SLOT_ID    16u

/* Lock hierarchy (strictly monotone across all paths):
 *   priv->ctrl_lock (os_typed_pi_lock, thread-only)
 *     < backend bus/GPIO locks (inside hw->ops->*)
 *       < priv->session.lock (leaf spinlock, ISR-safe, zero blocking/callbacks)
 */

typedef struct input_sync_priv
{
  os_typed_reg_node      reg_node;
  os_typed_session       session;
  os_typed_listener_slot listener_slot;
  os_typed_pi_lock       ctrl_lock;
  sem_t                  rx_sem;
} input_sync_priv;

_Static_assert(sizeof(input_sync_priv) <=
                 sizeof(((struct os_input_dev *)0)->sync_storage),
               "os_input_dev.sync_storage too small for input_sync_priv");
_Static_assert(_Alignof(input_sync_priv) <= _Alignof(uint64_t),
               "os_input_dev.sync_storage alignment mismatch");

static os_typed_registry g_input_reg = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Result, Container & Session Helpers
 * =========================================================================
 */

static inline os_result input_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_INPUT, 0u, 0u);
}

static inline input_sync_priv *dev_priv(os_input_dev *d)
{
  return (input_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline os_input_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  input_sync_priv *priv = OS_CONTAINER_OF(node, input_sync_priv, reg_node);
  return (os_input_dev *)(uintptr_t)(
      (uintptr_t)priv - offsetof(struct os_input_dev, sync_storage));
}

static os_input_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_input_reg, slot);
  return (node != NULL) ? dev_from_reg_node(node) : NULL;
}

static os_result acquire_session_op(os_input handle,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_input_dev **out_dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_input_dev *d;
  os_result res;

  *out_dev = NULL;
  if (!allow_isr && up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return input_res(OS_NOT_FOUND);
    }

  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return input_res(OS_NOT_FOUND);
    }

  res = os_typed_session_acquire_op(&dev_priv(d)->session,
                                    handle.v,
                                    OS_DOMAIN_INPUT,
                                    allow_isr,
                                    out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_dev = d;
  return OS_RESULT_OK;
}

static void release_session_op(os_input_dev *d)
{
  os_typed_session_release_op(&dev_priv(d)->session);
}

/* =========================================================================
 * D4 Coordinate Transform, Whole-Frame Ring & Notification Primitives
 * =========================================================================
 */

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
  d->ring[d->ring_tail] = *ev;
  d->ring_tail = (d->ring_tail + 1u) % d->ring_cap;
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
          frame_end = (d->ring[d->ring_head].flags &
                       (uint8_t)OS_INPUT_EV_FLAG_FRAME_END) != 0u;
          d->ring_head = (d->ring_head + 1u) % d->ring_cap;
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
                                    uint32_t *out_hits)
{
  input_sync_priv *priv = dev_priv(d);
  uint32_t hits;

  *out_cb = NULL;
  *out_hits = 0u;

  if (notify_events == 0u ||
      d->listener == NULL ||
      d->listener->on_event == NULL)
    {
      return;
    }

  hits = notify_events & d->listener_mask;
  if (hits == 0u)
    {
      return;
    }

  if (!os_typed_session_try_enter_op_locked(&priv->session))
    {
      return;
    }

  if (!os_typed_listener_slot_enter_locked(&priv->listener_slot))
    {
      (void)os_typed_session_leave_op_locked(&priv->session);
      return;
    }

  *out_cb = d->listener;
  *out_hits = hits;
}

static void finish_notify_unlocked(os_input_dev *d,
                                   bool need_wake,
                                   os_input_listener *cb,
                                   uint32_t hits)
{
  input_sync_priv *priv = dev_priv(d);

  if (need_wake)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  if (cb != NULL)
    {
      irqstate_t flags;
      uint32_t wake_listener;
      uint32_t wake_session;

      cb->on_event(cb, hits);

      flags = spin_lock_irqsave(&priv->session.lock);
      wake_listener = os_typed_listener_slot_leave_locked(&priv->listener_slot);
      wake_session = os_typed_session_leave_op_locked(&priv->session);
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_typed_listener_slot_notify_quiesce(&priv->listener_slot,
                                            wake_listener);
      os_typed_session_notify_quiesce(&priv->session, wake_session);
    }
}

static uint32_t cancel_all_touches_locked(os_input_dev *d,
                                          uint64_t ts_us,
                                          bool *out_need_wake)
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

  if (ts_us == 0u)
    {
      ts_us = os_typed_now_ns() / UINT64_C(1000);
    }

  ring_drop_for_space_locked(d, (uint32_t)prev_count, &overflowed);

  d->frame_seq++;
  fseq = d->frame_seq;

  for (i = 0u; i < prev_count; i++)
    {
      const os_input_touch_point *pt = &d->touch_snap.points[i];
      os_input_event ev;

      ev.ts_us = ts_us;
      ev.frame_seq = fseq;
      ev.x = pt->x;
      ev.y = pt->y;
      ev.code = (uint16_t)pt->slot_id;
      ev.kind = (uint8_t)OS_INPUT_KIND_TOUCH;
      ev.action = (uint8_t)OS_INPUT_ACTION_CANCEL;
      ev.pressure = 0u;
      ev.area = 0u;
      ev.flags = (i + 1u == (uint32_t)prev_count)
                   ? (uint8_t)OS_INPUT_EV_FLAG_FRAME_END
                   : (uint8_t)OS_INPUT_EV_FLAG_NONE;
      ev.reserved = 0u;

      ring_push_locked(d, &ev);
    }

  d->event_count += (uint64_t)prev_count;
  d->frame_count++;

  d->touch_snap.ts_us = ts_us;
  d->touch_snap.frame_seq = fseq;
  d->touch_snap.count = 0u;
  memset(d->touch_snap.reserved, 0, sizeof(d->touch_snap.reserved));
  memset(d->touch_snap.points, 0, sizeof(d->touch_snap.points));

  notify_events = OS_INPUT_EV_DATA;
  if (overflowed)
    {
      notify_events |= OS_INPUT_EV_OVERFLOW;
    }

  if (d->reader_waiting)
    {
      d->reader_waiting = false;
      if (out_need_wake != NULL)
        {
          *out_need_wake = true;
        }
    }

  return notify_events;
}

/* =========================================================================
 * Backend Registration & Family Reset
 * =========================================================================
 */

void os_input_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_input_reg);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_input_dev *d = dev_from_reg_node(cur);
      input_sync_priv *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          bool was_open;
          bool wake_reader;
          bool ctrl_locked;
          irqstate_t flags;

          flags = spin_lock_irqsave(&priv->session.lock);
          d->resetting = true;
          priv->session.closing = true;
          priv->session.abort_seq++;
          was_open = priv->session.open;
          d->listener = NULL;
          d->listener_mask = OS_INPUT_EV_NONE;
          wake_reader = d->reader_waiting;
          d->reader_waiting = false;
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (wake_reader)
            {
              (void)nxsem_post(&priv->rx_sem);
            }

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_INPUT);

          ctrl_locked =
            os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_INPUT).code == OS_OK;

          flags = spin_lock_irqsave(&priv->session.lock);
          was_open = was_open || priv->session.open;
          priv->session.open = false;
          priv->session.closing = false;
          d->reader_busy = false;
          d->reader_waiting = false;
          d->overflow_latched = false;
          d->faulted = false;
          d->power_state = (uint8_t)OS_INPUT_POWER_OFF;
          d->ring_head = 0u;
          d->ring_tail = 0u;
          d->ring_count = 0u;
          memset(&d->touch_snap, 0, sizeof(d->touch_snap));
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (was_open && d->hw != NULL && d->hw->ops != NULL &&
              d->hw->ops->stop != NULL)
            {
              (void)d->hw->ops->stop(d->hw);
            }

          if (d->hw != NULL)
            {
              d->hw->owner = NULL;
            }

          if (ctrl_locked)
            {
              os_typed_pi_lock_release(&priv->ctrl_lock);
            }

          (void)nxsem_destroy(&priv->rx_sem);
          os_typed_pi_lock_destroy(&priv->ctrl_lock);
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);

          d->initialized = false;
          d->registered = false;
          d->resetting = false;
        }

      cur = next;
    }
}

os_result os_input_register_device(const os_device_desc *dev,
                                   os_input_backend *backend)
{
  const os_input_family_config_t *fcfg;
  const os_input_backend_ops *ops;
  os_input_dev *d;
  input_sync_priv *priv;
  uint32_t ring_cap;
  uint32_t caps;
  uint32_t kinds;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      backend == NULL || backend->ops == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != OS_FAMILY_INPUT)
    {
      return input_res(OS_TYPE_MISMATCH);
    }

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

  if ((caps & (uint32_t)OS_INPUT_CAP_SLEEP) != 0u && ops->set_power == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((caps & (uint32_t)OS_INPUT_CAP_HW_RESET) != 0u && ops->hw_reset == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((caps & (uint32_t)OS_INPUT_CAP_MULTI_TOUCH) != 0u &&
      ((caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u || fcfg->max_contacts < 2u))
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((caps & (uint32_t)OS_INPUT_CAP_TOUCH) != 0u)
    {
      if (fcfg->max_contacts < 1u ||
          fcfg->raw_width < 1u ||
          fcfg->raw_height < 1u ||
          fcfg->raw_width > INPUT_MAX_RAW_EXTENT ||
          fcfg->raw_height > INPUT_MAX_RAW_EXTENT ||
          ring_cap < 2u * (uint32_t)fcfg->max_contacts)
        {
          return input_res(OS_INVALID_ARGUMENT);
        }
    }

  d = (os_input_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);

  if (d->initialized && d->registered)
    {
      return input_res(OS_ALREADY_EXISTS);
    }

  if (!d->initialized)
    {
      memset(d, 0, sizeof(*d));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return input_res(OS_NO_MEMORY);
        }
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return input_res(OS_NO_MEMORY);
        }
      if (os_typed_pi_lock_init(&priv->ctrl_lock).code != OS_OK)
        {
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          return input_res(OS_NO_MEMORY);
        }
      if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
        {
          os_typed_pi_lock_destroy(&priv->ctrl_lock);
          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_session_destroy(&priv->session);
          return input_res(OS_NO_MEMORY);
        }
      (void)nxsem_set_protocol(&priv->rx_sem, SEM_PRIO_NONE);
      d->initialized = true;
      newly_init = true;
    }

  d->dev = dev;
  d->hw = backend;
  d->config = *fcfg;
  d->ring = (os_input_event *)(uintptr_t)fcfg->event_ring;
  d->ring_cap = ring_cap;
  d->ring_head = 0u;
  d->ring_tail = 0u;
  d->ring_count = 0u;
  d->active_transform_flags = fcfg->transform_flags;
  d->power_state = (uint8_t)OS_INPUT_POWER_OFF;

  memset(&d->info, 0, sizeof(d->info));
  d->info.caps = caps;
  d->info.kinds = kinds;
  d->info.event_queue_capacity = ring_cap;
  d->info.firmware_version = backend->info.firmware_version;
  d->info.raw_width = fcfg->raw_width;
  d->info.raw_height = fcfg->raw_height;
  d->info.vendor_id = backend->info.vendor_id;
  d->info.product_id = backend->info.product_id;
  d->info.max_contacts = fcfg->max_contacts;
  d->info.default_transform_flags = fcfg->transform_flags;
  d->info.reserved = 0u;
  backend->info = d->info;

  if (!d->registered)
    {
      irqstate_t flags;
      os_result rres = os_typed_reg_add(&g_input_reg, &priv->reg_node);

      if (rres.code != OS_OK)
        {
          if (newly_init)
            {
              (void)nxsem_destroy(&priv->rx_sem);
              os_typed_pi_lock_destroy(&priv->ctrl_lock);
              os_typed_listener_slot_destroy(&priv->listener_slot);
              os_typed_session_destroy(&priv->session);
              d->initialized = false;
            }
          return input_res(rres.code);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      d->registered = true;
    }

  backend->owner = d;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend Non-Blocking Event Submission Hooks (ISR-Safe & Thread-Safe)
 * =========================================================================
 */

void os_input_backend_submit_touch_frame(os_input_dev *dev,
                                         const os_input_raw_touch_frame *frame)
{
  os_input_touch_point new_pts[OS_INPUT_MAX_TOUCH_POINTS];
  input_sync_priv *priv;
  irqstate_t flags;
  uint8_t raw_cnt;
  uint8_t valid_new = 0u;
  uint8_t prev_count;
  uint16_t seen_mask = 0u;
  uint16_t prev_mask = 0u;
  uint32_t up_count = 0u;
  uint32_t emit_count;
  uint32_t written = 0u;
  uint32_t fseq;
  uint32_t i;
  uint64_t ts_us;
  bool overflowed = false;
  bool need_wake = false;
  uint32_t notify_events;
  os_input_listener *cb = NULL;
  uint32_t hits = 0u;

  if (dev == NULL || frame == NULL || !dev->initialized)
    {
      return;
    }

  if ((dev->info.caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing || dev->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  raw_cnt = frame->count;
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
      while (pos > 0u && new_pts[pos - 1u].slot_id > pt.slot_id)
        {
          new_pts[pos] = new_pts[pos - 1u];
          pos--;
        }
      new_pts[pos] = pt;
      valid_new++;
    }

  prev_count = dev->touch_snap.count;
  if (prev_count > OS_INPUT_MAX_TOUCH_POINTS)
    {
      prev_count = OS_INPUT_MAX_TOUCH_POINTS;
    }

  /* Suppress silent empty-to-empty frames */
  if (prev_count == 0u && valid_new == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  /* Pass 1: compute disappeared slots and drop whole oldest frames if needed */
  for (i = 0u; i < (uint32_t)prev_count; i++)
    {
      uint8_t sid = dev->touch_snap.points[i].slot_id;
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

  emit_count = up_count + (uint32_t)valid_new;
  if (emit_count == 0u || emit_count > dev->ring_cap)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  ring_drop_for_space_locked(dev, emit_count, &overflowed);

  /* Pass 2: emit UP for disappeared contacts, then DOWN/MOVE for active ones */
  dev->frame_seq++;
  fseq = dev->frame_seq;
  ts_us = frame->ts_us;
  if (ts_us == 0u)
    {
      ts_us = os_typed_now_ns() / UINT64_C(1000);
    }

  for (i = 0u; i < (uint32_t)prev_count; i++)
    {
      const os_input_touch_point *old_pt = &dev->touch_snap.points[i];
      if (old_pt->slot_id < INPUT_MAX_SLOT_ID &&
          (seen_mask & (uint16_t)(1u << old_pt->slot_id)) == 0u)
        {
          os_input_event ev;

          written++;
          ev.ts_us = ts_us;
          ev.frame_seq = fseq;
          ev.x = old_pt->x;
          ev.y = old_pt->y;
          ev.code = (uint16_t)old_pt->slot_id;
          ev.kind = (uint8_t)OS_INPUT_KIND_TOUCH;
          ev.action = (uint8_t)OS_INPUT_ACTION_UP;
          ev.pressure = 0u;
          ev.area = 0u;
          ev.flags = (written == emit_count)
                       ? (uint8_t)OS_INPUT_EV_FLAG_FRAME_END
                       : (uint8_t)OS_INPUT_EV_FLAG_NONE;
          ev.reserved = 0u;

          ring_push_locked(dev, &ev);
        }
    }

  for (i = 0u; i < (uint32_t)valid_new; i++)
    {
      const os_input_touch_point *pt = &new_pts[i];
      bool existed = (prev_mask & (uint16_t)(1u << pt->slot_id)) != 0u;
      os_input_event ev;

      written++;
      ev.ts_us = ts_us;
      ev.frame_seq = fseq;
      ev.x = pt->x;
      ev.y = pt->y;
      ev.code = (uint16_t)pt->slot_id;
      ev.kind = (uint8_t)OS_INPUT_KIND_TOUCH;
      ev.action = existed ? (uint8_t)OS_INPUT_ACTION_MOVE
                          : (uint8_t)OS_INPUT_ACTION_DOWN;
      ev.pressure = pt->pressure;
      ev.area = pt->area;
      ev.flags = (written == emit_count)
                   ? (uint8_t)OS_INPUT_EV_FLAG_FRAME_END
                   : (uint8_t)OS_INPUT_EV_FLAG_NONE;
      ev.reserved = 0u;

      ring_push_locked(dev, &ev);
    }

  dev->event_count += (uint64_t)emit_count;
  dev->frame_count++;

  /* Atomically update canonical snapshot with deterministic zero-filled tail */
  dev->touch_snap.ts_us = ts_us;
  dev->touch_snap.frame_seq = fseq;
  dev->touch_snap.count = valid_new;
  memset(dev->touch_snap.reserved, 0, sizeof(dev->touch_snap.reserved));
  if (valid_new > 0u)
    {
      memcpy(dev->touch_snap.points,
             new_pts,
             (size_t)valid_new * sizeof(os_input_touch_point));
    }
  if (valid_new < OS_INPUT_MAX_TOUCH_POINTS)
    {
      memset(&dev->touch_snap.points[valid_new],
             0,
             (size_t)(OS_INPUT_MAX_TOUCH_POINTS - valid_new) *
               sizeof(os_input_touch_point));
    }

  notify_events = OS_INPUT_EV_DATA;
  if (overflowed)
    {
      notify_events |= OS_INPUT_EV_OVERFLOW;
    }

  if (dev->reader_waiting)
    {
      dev->reader_waiting = false;
      need_wake = true;
    }

  capture_listener_locked(dev, notify_events, &cb, &hits);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  finish_notify_unlocked(dev, need_wake, cb, hits);
}

void os_input_backend_cancel_all_touches(os_input_dev *dev, uint64_t ts_us)
{
  input_sync_priv *priv;
  irqstate_t flags;
  bool need_wake = false;
  uint32_t notify_events = 0u;
  os_input_listener *cb = NULL;
  uint32_t hits = 0u;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing && !dev->resetting)
    {
      notify_events = cancel_all_touches_locked(dev, ts_us, &need_wake);
      if (notify_events != 0u)
        {
          capture_listener_locked(dev, notify_events, &cb, &hits);
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  finish_notify_unlocked(dev, need_wake, cb, hits);
}

void os_input_backend_submit_event(os_input_dev *dev,
                                   const os_input_event *event)
{
  input_sync_priv *priv;
  irqstate_t flags;
  os_input_event norm;
  bool overflowed = false;
  bool need_wake = false;
  uint32_t notify_events;
  os_input_listener *cb = NULL;
  uint32_t hits = 0u;

  if (dev == NULL || event == NULL || !dev->initialized)
    {
      return;
    }

  if ((event->kind != (uint8_t)OS_INPUT_KIND_KEY &&
       event->kind != (uint8_t)OS_INPUT_KIND_RELATIVE) ||
      event->action == (uint8_t)OS_INPUT_ACTION_NONE ||
      event->action > (uint8_t)OS_INPUT_ACTION_DELTA)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing || dev->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  ring_drop_for_space_locked(dev, 1u, &overflowed);

  norm = *event;
  if (norm.ts_us == 0u)
    {
      norm.ts_us = os_typed_now_ns() / UINT64_C(1000);
    }
  dev->frame_seq++;
  norm.frame_seq = dev->frame_seq;
  norm.flags = (uint8_t)OS_INPUT_EV_FLAG_FRAME_END;
  norm.reserved = 0u;

  ring_push_locked(dev, &norm);
  dev->event_count++;
  dev->frame_count++;

  notify_events = OS_INPUT_EV_DATA;
  if (overflowed)
    {
      notify_events |= OS_INPUT_EV_OVERFLOW;
    }

  if (dev->reader_waiting)
    {
      dev->reader_waiting = false;
      need_wake = true;
    }

  capture_listener_locked(dev, notify_events, &cb, &hits);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  finish_notify_unlocked(dev, need_wake, cb, hits);
}

void os_input_backend_report_error(os_input_dev *dev,
                                   os_input_error_event event)
{
  input_sync_priv *priv;
  irqstate_t flags;
  os_input_listener *cb = NULL;
  uint32_t hits = 0u;

  if (dev == NULL || !dev->initialized)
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
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing && !dev->resetting)
    {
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
            break;
        }

      capture_listener_locked(dev, OS_INPUT_EV_ERROR, &cb, &hits);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  finish_notify_unlocked(dev, false, cb, hits);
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
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_INPUT_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_INPUT)
    {
      return input_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return input_res(OS_UNAVAILABLE);
    }

  d = (os_input_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered ||
      d->hw == NULL || d->hw->ops == NULL || d->hw->ops->start == NULL)
    {
      return input_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  OS_TRY(os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_INPUT));

  res = os_typed_session_try_open(&priv->session, &handle_u32, OS_DOMAIN_INPUT);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  d->ring_head = 0u;
  d->ring_tail = 0u;
  d->ring_count = 0u;
  d->frame_seq = 0u;
  d->event_count = 0u;
  d->frame_count = 0u;
  d->overflow_count = 0u;
  d->error_count = 0u;
  d->recovery_count = 0u;
  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
  memset(&d->touch_snap, 0, sizeof(d->touch_snap));
  d->active_transform_flags = d->config.transform_flags;
  d->power_state = (uint8_t)OS_INPUT_POWER_ACTIVE;
  d->reader_busy = false;
  d->reader_waiting = false;
  d->overflow_latched = false;
  d->resetting = false;
  d->faulted = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->rx_sem);

  res = d->hw->ops->start(d->hw);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      d->ring_head = 0u;
      d->ring_tail = 0u;
      d->ring_count = 0u;
      memset(&d->touch_snap, 0, sizeof(d->touch_snap));
      d->power_state = (uint8_t)OS_INPUT_POWER_OFF;
      d->faulted = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_typed_session_finish_close(&priv->session);
      os_typed_pi_lock_release(&priv->ctrl_lock);
      return os_typed_norm_res(res, OS_DOMAIN_INPUT);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_input_open(const os_input_alias *alias, os_input *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_INPUT_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_INPUT, &dev);
  if (res.code != OS_OK)
    {
      return input_res(res.code);
    }

  return os_input_open_device(dev, out);
}

os_result os_input_open_path(const char *path, os_input *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_INPUT_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_INPUT, &dev);
  if (res.code != OS_OK)
    {
      return input_res(res.code);
    }

  return os_input_open_device(dev, out);
}

os_result os_input_close(os_input input, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_input_dev *d;
  input_sync_priv *priv;
  bool need_wake = false;
  irqstate_t flags;
  os_result wres;

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(input.v, &slot, &gen))
    {
      return input_res(OS_NOT_FOUND);
    }

  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return input_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);

  /* Step 1: mark session closing before touching ctrl_lock (zero AB-BA) */
  OS_TRY(os_typed_session_begin_close(&priv->session, input.v, OS_DOMAIN_INPUT));

  /* Step 2: wake any blocked reader immediately so it exits with OS_CANCELLED */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (d->reader_waiting)
    {
      d->reader_waiting = false;
      need_wake = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (need_wake)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  /* Step 3: drain all in-flight ops and listener callbacks BEFORE ctrl_lock.
   * On timeout, os_typed_session_wait_quiesce atomically cancels close.
   */
  wres = os_typed_session_wait_quiesce(&priv->session,
                                       deadline,
                                       OS_DOMAIN_INPUT);
  if (wres.code != OS_OK)
    {
      return wres;
    }

  /* Step 4: active_ops == 0; serialize stop() under ctrl_lock */
  wres = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                  OS_DEADLINE_INFINITE,
                                  OS_DOMAIN_INPUT);
  if (wres.code != OS_OK)
    {
      os_typed_session_cancel_close(&priv->session);
      return wres;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (d->hw != NULL && d->hw->ops != NULL && d->hw->ops->stop != NULL)
    {
      (void)d->hw->ops->stop(d->hw);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  d->ring_head = 0u;
  d->ring_tail = 0u;
  d->ring_count = 0u;
  d->reader_busy = false;
  d->reader_waiting = false;
  d->overflow_latched = false;
  d->faulted = false;
  d->power_state = (uint8_t)OS_INPUT_POWER_OFF;
  memset(&d->touch_snap, 0, sizeof(d->touch_snap));
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
  os_typed_pi_lock_release(&priv->ctrl_lock);
  return OS_RESULT_OK;
}

os_result os_input_abort(os_input input)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_input_dev *d;
  input_sync_priv *priv;
  bool need_wake = false;
  irqstate_t flags;

  if (!os_handle_unpack(input.v, &slot, &gen))
    {
      return input_res(OS_NOT_FOUND);
    }

  d = find_dev_by_slot(slot);
  if (d == NULL || !d->initialized)
    {
      return input_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  OS_TRY(os_typed_session_abort(&priv->session, input.v, OS_DOMAIN_INPUT));

  flags = spin_lock_irqsave(&priv->session.lock);
  if (d->reader_waiting)
    {
      d->reader_waiting = false;
      need_wake = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (need_wake)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Dual Consumption API (read / get_touch_state / flush)
 * =========================================================================
 */

os_result os_input_read(os_input input,
                        os_input_event *events,
                        uint32_t capacity,
                        uint32_t *out_count,
                        os_deadline deadline)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;
  uint32_t popped = 0u;

  if (out_count != NULL)
    {
      *out_count = 0u;
    }

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (events == NULL || out_count == NULL || capacity == 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(input, false, &start_abort_seq, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(d);
      return input_res(OS_CANCELLED);
    }

  if (d->reader_busy)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(d);
      return input_res(OS_BUSY);
    }

  d->reader_busy = true;
  d->reader_waiting = false;

  for (; ; )
    {
      os_result wres;

      if (d->ring_count > 0u)
        {
          uint32_t n = (d->ring_count < capacity) ? d->ring_count : capacity;
          uint32_t i;

          for (i = 0u; i < n; i++)
            {
              events[i] = d->ring[d->ring_head];
              d->ring_head = (d->ring_head + 1u) % d->ring_cap;
            }
          d->ring_count -= n;

          if (d->overflow_latched)
            {
              events[0].flags |= (uint8_t)OS_INPUT_EV_FLAG_OVERFLOW;
              d->overflow_latched = false;
            }

          popped = n;
          res = OS_RESULT_OK;
          d->reader_busy = false;
          d->reader_waiting = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = input_res(OS_CANCELLED);
          d->reader_busy = false;
          d->reader_waiting = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      if (os_typed_deadline_expired(deadline))
        {
          res = input_res(OS_TIMEOUT);
          d->reader_busy = false;
          d->reader_waiting = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      d->reader_waiting = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->rx_sem,
                                        deadline,
                                        OS_DOMAIN_INPUT);

      flags = spin_lock_irqsave(&priv->session.lock);
      d->reader_waiting = false;

      if (d->ring_count > 0u)
        {
          continue;
        }

      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = input_res(OS_CANCELLED);
          d->reader_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      if (wres.code != OS_OK)
        {
          res = wres;
          d->reader_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
    }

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
  OS_TRY(acquire_session_op(input, true, NULL, &d));

  if ((d->info.caps & (uint32_t)OS_INPUT_CAP_TOUCH) == 0u)
    {
      release_session_op(d);
      return input_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->session.lock);
  *out = d->touch_snap;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_session_op(d);
  return OS_RESULT_OK;
}

os_result os_input_flush(os_input input)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  irqstate_t flags;

  OS_TRY(acquire_session_op(input, true, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->session.lock);
  d->ring_head = 0u;
  d->ring_tail = 0u;
  d->ring_count = 0u;
  d->overflow_latched = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
  OS_TRY(acquire_session_op(input, true, NULL, &d));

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
  OS_TRY(acquire_session_op(input, true, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->session.lock);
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
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
  OS_TRY(acquire_session_op(input, true, NULL, &d));
  priv = dev_priv(d);

  flags = spin_lock_irqsave(&priv->session.lock);
  xflags = d->active_transform_flags;
  spin_unlock_irqrestore(&priv->session.lock, flags);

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
  bool need_wake = false;
  os_input_listener *cb = NULL;
  uint32_t hits = 0u;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (transform == NULL || transform->reserved != 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(input, false, NULL, &d));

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
  flags = spin_lock_irqsave(&priv->session.lock);
  if (new_flags != d->active_transform_flags)
    {
      if (d->touch_snap.count > 0u)
        {
          uint32_t notify_events =
            cancel_all_touches_locked(d, 0u, &need_wake);
          if (notify_events != 0u)
            {
              capture_listener_locked(d, notify_events, &cb, &hits);
            }
        }
      d->active_transform_flags = new_flags;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  finish_notify_unlocked(d, need_wake, cb, hits);
  release_session_op(d);
  return OS_RESULT_OK;
}

os_result os_input_set_power(os_input input, os_input_power_state state)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  irqstate_t flags;
  os_result res;
  bool same_state;

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (state != OS_INPUT_POWER_ACTIVE && state != OS_INPUT_POWER_SLEEP)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(input, false, NULL, &d));
  priv = dev_priv(d);

  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_INPUT);
  if (res.code != OS_OK)
    {
      release_session_op(d);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  same_state = (d->power_state == (uint8_t)state);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (same_state)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      release_session_op(d);
      return OS_RESULT_OK;
    }

  if ((d->info.caps & (uint32_t)OS_INPUT_CAP_SLEEP) == 0u ||
      d->hw == NULL || d->hw->ops == NULL || d->hw->ops->set_power == NULL)
    {
      os_typed_pi_lock_release(&priv->ctrl_lock);
      release_session_op(d);
      return input_res(OS_UNSUPPORTED);
    }

  res = d->hw->ops->set_power(d->hw, state);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      d->power_state = (uint8_t)state;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
  else
    {
      res = os_typed_norm_res(res, OS_DOMAIN_INPUT);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  release_session_op(d);
  return res;
}

os_result os_input_hw_reset(os_input input)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(input, false, NULL, &d));

  if ((d->info.caps & (uint32_t)OS_INPUT_CAP_HW_RESET) == 0u ||
      d->hw == NULL || d->hw->ops == NULL || d->hw->ops->hw_reset == NULL)
    {
      release_session_op(d);
      return input_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->ctrl_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_INPUT);
  if (res.code != OS_OK)
    {
      release_session_op(d);
      return res;
    }

  res = d->hw->ops->hw_reset(d->hw);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      d->power_state = (uint8_t)OS_INPUT_POWER_ACTIVE;
      d->faulted = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
  else
    {
      res = os_typed_norm_res(res, OS_DOMAIN_INPUT);
    }

  os_typed_pi_lock_release(&priv->ctrl_lock);
  release_session_op(d);
  return res;
}

os_result os_input_set_listener(os_input input,
                                os_input_listener *listener,
                                uint32_t event_mask)
{
  os_input_dev *d = NULL;
  input_sync_priv *priv;
  uint32_t new_mask;
  irqstate_t flags = 0u;
  os_result res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return input_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  if ((event_mask & ~(uint32_t)OS_INPUT_EV_ALL) != 0u)
    {
      return input_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(input, false, NULL, &d));
  priv = dev_priv(d);
  new_mask = (listener != NULL) ? event_mask : OS_INPUT_EV_NONE;

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &d->resetting,
                                           &flags))
    {
      release_session_op(d);
      return input_res(OS_CANCELLED);
    }

  /* Step 1: Detach old listener so no new callbacks can enter */
  d->listener = NULL;
  d->listener_mask = OS_INPUT_EV_NONE;

  /* Step 2: Drain any in-flight callback referencing the old listener */
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  /* Step 3: Install new listener if session is still active */
  if (priv->session.closing || d->resetting)
    {
      res = input_res(OS_CANCELLED);
    }
  else
    {
      d->listener = listener;
      d->listener_mask = new_mask;
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);
  release_session_op(d);
  return res;
}
