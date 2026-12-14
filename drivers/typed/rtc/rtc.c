#include <nuttx/config.h>
#include <syslog.h>
#include <time.h>

#if defined(CONFIG_OS_RTC) && defined(CONFIG_RTC)
#  error "CONFIG_OS_RTC (OS_FAMILY_RTC) cannot be enabled together with legacy CONFIG_RTC"
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/multi_session.h>
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/rtc.h>
#include <nuttx/typed/backend/rtc_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/rtc.h>
#include <string.h>

#define RTC_MIN_YEAR     UINT16_C(1970)
#define RTC_MAX_YEAR     UINT16_C(9999)
#define RTC_MAX_UNIX_SEC INT64_C(253402300799) /* 9999-12-31T23:59:59Z */
#define RTC_MAX_NSEC     UINT32_C(999999999)

#define RTC_KNOWN_CAPS \
  ((uint32_t)OS_RTC_CAP_SUBSECOND | \
   (uint32_t)OS_RTC_CAP_ALARM | \
   (uint32_t)OS_RTC_CAP_BACKUP_REG | \
   (uint32_t)OS_RTC_CAP_CALIBRATION | \
   (uint32_t)OS_RTC_CAP_EXTERNAL_I2C)

#define RTC_KNOWN_MATCH_MASK \
  ((uint32_t)OS_RTC_MATCH_SECOND | \
   (uint32_t)OS_RTC_MATCH_MINUTE | \
   (uint32_t)OS_RTC_MATCH_HOUR | \
   (uint32_t)OS_RTC_MATCH_DAY | \
   (uint32_t)OS_RTC_MATCH_WEEKDAY | \
   (uint32_t)OS_RTC_MATCH_SUBSECOND)

struct os_rtc_session
{
  os_typed_msess_node base;
  uint32_t            watcher_count;
};

typedef struct rtc_alarm_waiter
{
  os_typed_waiter    base; /* tag = (uintptr_t)session node */
  uint32_t           alarm_mask;
  os_rtc_alarm_event event;
} rtc_alarm_waiter;

/* Strict monotone lock hierarchy:
 *   msess.lifecycle_lock (pi_lock)
 *     < hw_lock (pi_lock)
 *       < g_rtc_registry.reg.lock (spinlock)
 *         < msess.lock (spinlock)
 *           < backend->lock (spinlock)
 */
typedef struct rtc_sync_priv
{
  os_typed_msess_dev    msess;
  os_typed_pi_lock      hw_lock;
  os_typed_watcher_list watchers;
  os_typed_wait_queue   alarm_waiters;
} rtc_sync_priv;

typedef struct rtc_reg_ctx
{
  os_typed_cb_ctx       base;
  const os_device_desc *desc;
  os_rtc_dev           *dev;
  os_rtc_backend       *backend;
  bool                  sync_wall_clock;
} rtc_reg_ctx;

typedef enum rtc_hw_op_kind
{
  RTC_OP_BACKUP_READ = 0u,
  RTC_OP_BACKUP_WRITE,
  RTC_OP_CALIB_SET,
  RTC_OP_CALIB_GET
} rtc_hw_op_kind;

typedef struct rtc_hw_op
{
  rtc_hw_op_kind kind;
  uint32_t       index;
  uint32_t       u32_val;
  uint32_t      *u32_out;
  int32_t        i32_val;
  int32_t       *i32_out;
} rtc_hw_op;

_Static_assert(offsetof(struct os_rtc_session, base) == 0u,
               "os_rtc_session.base must be first member");
_Static_assert(offsetof(rtc_alarm_waiter, base) == 0u,
               "rtc_alarm_waiter.base must be first member");
_Static_assert(offsetof(rtc_sync_priv, msess) == 0u,
               "rtc_sync_priv.msess must be first member");
_Static_assert(sizeof(rtc_sync_priv) <=
                 sizeof(((struct os_rtc_dev *)0)->sync_storage),
               "os_rtc_dev.sync_storage too small for rtc_sync_priv");
_Static_assert(_Alignof(rtc_sync_priv) <= _Alignof(uint64_t),
               "os_rtc_dev.sync_storage alignment mismatch");

static os_typed_msess_registry g_rtc_registry = OS_TYPED_MSESS_REGISTRY_INIT;

/* =========================================================================
 * Container, Result & Internal Alarm / Telemetry Helpers
 * =========================================================================
 */

static inline os_result rtc_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_RTC, 0u, 0u);
}

static inline os_result rtc_err(uint16_t code, os_rtc_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_RTC, 0u, (uint32_t)detail);
}

static inline rtc_sync_priv *dev_priv(os_rtc_dev *d)
{
  return (rtc_sync_priv *)(uintptr_t)d->sync_storage;
}

static inline rtc_sync_priv *priv_from_msess(os_typed_msess_dev *msess)
{
  return OS_CONTAINER_OF(msess, rtc_sync_priv, msess);
}

static inline os_rtc_dev *dev_from_msess(os_typed_msess_dev *msess)
{
  rtc_sync_priv *priv = priv_from_msess(msess);
  return (os_rtc_dev *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_rtc_dev, sync_storage));
}

static inline uint32_t rtc_valid_alarm_mask(const os_rtc_dev *d)
{
  if (d->info.alarm_count == 0u || d->info.alarm_count > OS_RTC_MAX_ALARMS)
    {
      return 0u;
    }

  return (UINT32_C(1) << d->info.alarm_count) - UINT32_C(1);
}

static inline uint32_t rtc_bump_alarm_gen_locked(os_rtc_dev *d,
                                                 uint8_t alarm_id)
{
  uint32_t gen = ++d->alarm_gen[alarm_id];

  if (gen == 0u)
    {
      gen = ++d->alarm_gen[alarm_id];
    }

  return gen;
}

static void rtc_bump_error(os_rtc_dev *d, os_typed_msess_dev *msess)
{
  irqstate_t flags = spin_lock_irqsave(&msess->lock);
  d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
  spin_unlock_irqrestore(&msess->lock, flags);
}

static bool rtc_pop_latched_alarm_locked(os_rtc_dev *d,
                                         uint32_t alarm_mask,
                                         os_rtc_alarm_event *out_ev)
{
  uint32_t hit = d->alarm_fired_mask & alarm_mask;
  uint8_t id = 0u;

  if (hit == 0u)
    {
      return false;
    }

  while (((hit >> id) & UINT32_C(1)) == 0u)
    {
      id++;
    }

  d->alarm_fired_mask &= ~OS_RTC_EV_ALARM(id);
  *out_ev = d->last_alarm_event[id];
  return true;
}

static os_result rtc_acquire_thread_op(os_rtc rtc,
                                       bool cancel_on_close,
                                       uint32_t *out_abort_seq,
                                       os_typed_msess_dev **out_msess,
                                       os_typed_msess_node **out_node)
{
  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  return os_typed_msess_acquire_op(&g_rtc_registry, rtc.v, OS_DOMAIN_RTC,
                                   false, cancel_on_close, out_abort_seq,
                                   out_msess, out_node);
}

/* =========================================================================
 * Pure-C Lossless UTC Calendar <-> 64-bit Unix Epoch Math (1970..9999)
 * =========================================================================
 */

bool os_rtc_is_leap_year(uint16_t year)
{
  return (((year % 4u) == 0u) && ((year % 100u) != 0u)) ||
         ((year % 400u) == 0u);
}

uint8_t os_rtc_days_in_month(uint16_t year, uint8_t month)
{
  static const uint8_t k_days[12] =
  {
    31u, 28u, 31u, 30u, 31u, 30u, 31u, 31u, 30u, 31u, 30u, 31u
  };

  if (year < RTC_MIN_YEAR || year > RTC_MAX_YEAR ||
      month < 1u || month > 12u)
    {
      return 0u;
    }

  if (month == 2u && os_rtc_is_leap_year(year))
    {
      return 29u;
    }

  return k_days[month - 1u];
}

/* Howard Hinnant civil-to-days algorithm (0 = 1970-01-01) */
static int64_t rtc_days_from_civil(uint16_t year, uint8_t month, uint8_t day)
{
  int64_t y = (int64_t)year - (month <= 2u ? 1 : 0);
  int64_t era = (y >= 0 ? y : y - 399) / 400;
  uint32_t yoe = (uint32_t)(y - era * 400);
  uint32_t mp = (uint32_t)(month > 2u ? (month - 3u) : (month + 9u));
  uint32_t doy = (153u * mp + 2u) / 5u + (uint32_t)day - 1u;
  uint32_t doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;

  return era * INT64_C(146097) + (int64_t)doe - INT64_C(719468);
}

uint8_t os_rtc_weekday(uint16_t year, uint8_t month, uint8_t day)
{
  uint8_t dim = os_rtc_days_in_month(year, month);
  int64_t days;

  if (dim == 0u || day < 1u || day > dim)
    {
      return 0u;
    }

  /* 1970-01-01 (days == 0) was Thursday (ISO weekday 4). */
  days = rtc_days_from_civil(year, month, day);
  return (uint8_t)(((days + INT64_C(3)) % INT64_C(7)) + INT64_C(1));
}

bool os_rtc_time_is_valid(const os_rtc_time *t)
{
  uint8_t dim;

  if (t == NULL)
    {
      return false;
    }

  dim = os_rtc_days_in_month(t->year, t->month);
  if (dim == 0u || t->day < 1u || t->day > dim)
    {
      return false;
    }

  if (t->hour > 23u || t->minute > 59u || t->second > 59u)
    {
      return false;
    }

  return t->weekday <= 7u && t->subsec_ns <= RTC_MAX_NSEC;
}

os_result os_rtc_time_to_unix(const os_rtc_time *t,
                              int64_t *out_unix_sec,
                              uint32_t *out_nsec)
{
  int64_t days;

  if (t == NULL || out_unix_sec == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (!os_rtc_time_is_valid(t))
    {
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_INVALID_TIME);
    }

  days = rtc_days_from_civil(t->year, t->month, t->day);
  *out_unix_sec = days * INT64_C(86400) +
                  (int64_t)t->hour * INT64_C(3600) +
                  (int64_t)t->minute * INT64_C(60) +
                  (int64_t)t->second;

  if (out_nsec != NULL)
    {
      *out_nsec = t->subsec_ns;
    }

  return OS_RESULT_OK;
}

os_result os_rtc_unix_to_time(int64_t unix_sec,
                              uint32_t nsec,
                              os_rtc_time *out)
{
  int64_t days;
  uint32_t rem;
  int64_t z;
  int64_t era;
  uint32_t doe;
  uint32_t yoe;
  int64_t y;
  uint32_t doy;
  uint32_t mp;
  uint32_t d;
  uint32_t m;

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (unix_sec < 0 || unix_sec > RTC_MAX_UNIX_SEC || nsec > RTC_MAX_NSEC)
    {
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_INVALID_TIME);
    }

  days = unix_sec / INT64_C(86400);
  rem = (uint32_t)(unix_sec % INT64_C(86400));

  /* Howard Hinnant days-to-civil algorithm */
  z = days + INT64_C(719468);
  era = z / INT64_C(146097);
  doe = (uint32_t)(z - era * INT64_C(146097));
  yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  y = (int64_t)yoe + era * 400;
  doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  mp = (5u * doy + 2u) / 153u;
  d = doy - (153u * mp + 2u) / 5u + 1u;
  m = (mp < 10u) ? (mp + 3u) : (mp - 9u);
  y += (m <= 2u ? 1 : 0);

  out->year = (uint16_t)y;
  out->month = (uint8_t)m;
  out->day = (uint8_t)d;
  out->hour = (uint8_t)(rem / 3600u);
  out->minute = (uint8_t)((rem % 3600u) / 60u);
  out->second = (uint8_t)(rem % 60u);
  out->weekday = (uint8_t)(((days + INT64_C(3)) % INT64_C(7)) + INT64_C(1));
  out->subsec_ns = nsec;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Wall-Clock Sync Bridge (CLOCK_REALTIME, Non-Fatal)
 * =========================================================================
 */

static int rtc_wallclock_apply_locked(int64_t unix_sec, uint32_t subsec_ns)
{
  struct timespec ts;

  if (sizeof(time_t) < 8u && unix_sec > (int64_t)INT32_MAX)
    {
      return 1;
    }

  ts.tv_sec = (time_t)unix_sec;
  ts.tv_nsec = (long)subsec_ns;
  return (clock_settime(CLOCK_REALTIME, &ts) != 0) ? 2 : 0;
}

static void rtc_wallclock_log_result(int wc_rc)
{
  if (wc_rc == 1)
    {
      syslog(LOG_WARNING,
             "os_rtc: unix_sec exceeds 32-bit time_t; skipping CLOCK_REALTIME sync\n");
    }
  else if (wc_rc == 2)
    {
      syslog(LOG_WARNING,
             "os_rtc: clock_settime(CLOCK_REALTIME) failed\n");
    }
}

static os_result rtc_acquire_hw_lock(os_typed_msess_dev *msess,
                                     rtc_sync_priv *priv,
                                     const os_typed_msess_node *node,
                                     uint32_t start_abort_seq,
                                     os_deadline deadline)
{
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&msess->lock);
  if (!msess->registered ||
      os_typed_msess_is_aborted_locked(node, start_abort_seq))
    {
      spin_unlock_irqrestore(&msess->lock, flags);
      return rtc_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&msess->lock, flags);

  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&msess->lock);
      if (!msess->registered ||
          os_typed_msess_is_aborted_locked(node, start_abort_seq))
        {
          res = rtc_res(OS_CANCELLED);
        }
      spin_unlock_irqrestore(&msess->lock, flags);
      return res;
    }

  flags = spin_lock_irqsave(&msess->lock);
  if (!msess->registered ||
      os_typed_msess_is_aborted_locked(node, start_abort_seq))
    {
      spin_unlock_irqrestore(&msess->lock, flags);
      os_typed_pi_lock_release(&priv->hw_lock);
      return rtc_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&msess->lock, flags);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Hardware Read & Generic Serialized Backend Op Helpers
 * =========================================================================
 */

/* Caller MUST hold priv->hw_lock (no spinlock held). */
static os_result rtc_read_time_locked(os_rtc_dev *d,
                                      os_typed_msess_dev *msess,
                                      os_deadline deadline,
                                      os_rtc_time *out)
{
  os_rtc_time t;
  bool cal_valid;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&msess->lock);
  cal_valid = d->calendar_valid;
  spin_unlock_irqrestore(&msess->lock, flags);

  if (!cal_valid)
    {
      return rtc_err(OS_UNAVAILABLE, OS_RTC_ERR_UNINITIALIZED);
    }

  memset(&t, 0, sizeof(t));
  res = d->hw->ops->get_time(d->hw, &t, deadline);
  if (res.code != OS_OK)
    {
      rtc_bump_error(d, msess);
      return os_typed_norm_res(res, OS_DOMAIN_RTC);
    }

  if ((d->info.caps & OS_RTC_CAP_SUBSECOND) == 0u)
    {
      t.subsec_ns = 0u;
    }

  if (!os_rtc_time_is_valid(&t))
    {
      rtc_bump_error(d, msess);
      return rtc_err(OS_IO_ERROR, OS_RTC_ERR_INVALID_TIME);
    }

  t.weekday = os_rtc_weekday(t.year, t.month, t.day);
  *out = t;
  return OS_RESULT_OK;
}

static os_result rtc_exec_hw_op(os_rtc rtc,
                                uint32_t req_cap,
                                const rtc_hw_op *op,
                                os_deadline deadline)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  os_result res;

  OS_TRY(rtc_acquire_thread_op(rtc, false, &start_abort_seq, &msess, &node));
  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);

  if ((d->info.caps & req_cap) == 0u)
    {
      res = rtc_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if ((op->kind == RTC_OP_BACKUP_READ || op->kind == RTC_OP_BACKUP_WRITE) &&
      op->index >= d->info.backup_reg_count)
    {
      res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_BACKUP_OOB);
      goto out_release;
    }

  if (op->kind == RTC_OP_CALIB_SET &&
      (op->i32_val < d->info.min_calib_ppb ||
       op->i32_val > d->info.max_calib_ppb))
    {
      res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_CALIB_RANGE);
      goto out_release;
    }

  res = rtc_acquire_hw_lock(msess, priv, node, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  switch (op->kind)
    {
      case RTC_OP_BACKUP_READ:
        res = d->hw->ops->backup_read(d->hw, op->index, op->u32_out, deadline);
        break;

      case RTC_OP_BACKUP_WRITE:
        res = d->hw->ops->backup_write(d->hw, op->index, op->u32_val, deadline);
        break;

      case RTC_OP_CALIB_SET:
        res = d->hw->ops->set_calibration_ppb(d->hw, op->i32_val, deadline);
        break;

      case RTC_OP_CALIB_GET:
        res = d->hw->ops->get_calibration_ppb(d->hw, op->i32_out, deadline);
        break;

      default:
        res = rtc_res(OS_INVALID_ARGUMENT);
        break;
    }

  if (res.code != OS_OK)
    {
      rtc_bump_error(d, msess);
    }

  os_typed_pi_lock_release(&priv->hw_lock);
  res = os_typed_norm_res(res, OS_DOMAIN_RTC);

out_release:
  os_typed_msess_release_op(msess, node);
  return res;
}

/* =========================================================================
 * ISR-Safe Alarm Dispatch
 * =========================================================================
 */

static void rtc_dispatch_alarm_event_gen(os_rtc_dev *d,
                                         const os_rtc_backend *backend,
                                         uint8_t alarm_id,
                                         uint32_t expected_gen)
{
  rtc_sync_priv *priv;
  os_typed_waiter **pp;
  os_typed_waiter *wake_head = NULL;
  os_typed_watcher_cursor cursor;
  os_rtc_alarm_event ev;
  uint32_t bit;
  bool consumed_by_waiter = false;
  bool has_batch;
  irqstate_t flags;

  if (d == NULL || backend == NULL)
    {
      return;
    }

  priv = dev_priv(d);
  if (!os_typed_dev_is_ready_acq(&priv->msess.slot_state))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->msess.lock);
  if (!os_typed_dev_is_ready_acq(&priv->msess.slot_state) ||
      !priv->msess.registered ||
      d->hw != backend ||
      alarm_id >= d->info.alarm_count ||
      alarm_id >= OS_RTC_MAX_ALARMS)
    {
      spin_unlock_irqrestore(&priv->msess.lock, flags);
      return;
    }

  if (expected_gen != 0u &&
      (d->alarm_gen[alarm_id] != expected_gen ||
       d->alarm_fired_in_gen[alarm_id]))
    {
      spin_unlock_irqrestore(&priv->msess.lock, flags);
      return;
    }

  bit = OS_RTC_EV_ALARM(alarm_id);
  d->alarm_fired_in_gen[alarm_id] = true;
  d->alarm_seq++;
  d->alarm_fire_count = os_typed_sat_add_u32(d->alarm_fire_count, 1u);

  if (d->alarm_mode[alarm_id] == (uint8_t)OS_RTC_ALARM_ONCE_AT)
    {
      d->alarm_armed_mask &= ~bit;
    }

  ev.monotonic_ns = os_typed_now_ns();
  ev.seq = d->alarm_seq;
  ev.alarm_id = alarm_id;
  ev.reserved[0] = 0u;
  ev.reserved[1] = 0u;
  ev.reserved[2] = 0u;

  pp = &priv->alarm_waiters.head;
  while (*pp != NULL)
    {
      rtc_alarm_waiter *w = OS_CONTAINER_OF(*pp, rtc_alarm_waiter, base);
      if ((w->alarm_mask & bit) != 0u)
        {
          *pp = w->base.next;
          w->base.linked = false;
          w->base.outcome = (uint8_t)OS_TYPED_WAIT_WOKEN;
          w->event = ev;
          w->base.next = wake_head;
          wake_head = &w->base;
          consumed_by_waiter = true;
        }
      else
        {
          pp = &w->base.next;
        }
    }

  if (!consumed_by_waiter)
    {
      d->alarm_fired_mask |= bit;
      d->last_alarm_event[alarm_id] = ev;
    }

  has_batch = os_typed_watcher_cursor_begin_locked(&priv->watchers,
                                                   &cursor, bit);
  spin_unlock_irqrestore(&priv->msess.lock, flags);

  os_typed_wq_post(wake_head);

  while (has_batch)
    {
      uint32_t i;

      for (i = 0u; i < cursor.count; i++)
        {
          os_rtc_watcher *watcher =
            OS_CONTAINER_OF(cursor.batch[i], os_rtc_watcher, node);
          if (watcher->on_alarm != NULL)
            {
              watcher->on_alarm(watcher, &ev);
            }
        }

      flags = spin_lock_irqsave(&priv->msess.lock);
      if (!os_typed_dev_is_ready_acq(&priv->msess.slot_state) ||
          !priv->msess.registered)
        {
          os_typed_watcher_cursor_end_unlock(&priv->watchers, &cursor,
                                             &priv->msess.lock, flags);
          break;
        }

      has_batch = os_typed_watcher_cursor_next_unlock(&priv->watchers,
                                                      &cursor,
                                                      &priv->msess.lock,
                                                      flags);
    }
}

void os_rtc_backend_on_alarm(os_rtc_backend *backend, uint8_t alarm_id)
{
  os_rtc_dev *d;

  if (backend == NULL)
    {
      return;
    }

  d = __atomic_load_n(&backend->owner, __ATOMIC_ACQUIRE);
  if (d != NULL)
    {
      rtc_dispatch_alarm_event_gen(d, backend, alarm_id, 0u);
    }
}

/* =========================================================================
 * Multi-Session Lifecycle Callbacks
 * =========================================================================
 */

static os_result rtc_can_close_locked(os_typed_msess_dev *msess,
                                      os_typed_msess_node *node)
{
  const struct os_rtc_session *sess =
    OS_CONTAINER_OF(node, struct os_rtc_session, base);

  (void)msess;
  return (sess->watcher_count > 0u) ? rtc_res(OS_BUSY) : OS_RESULT_OK;
}

static os_typed_waiter *rtc_on_abort_session_locked(
  os_typed_msess_dev *msess,
  os_typed_msess_node *node,
  bool *out_need_post)
{
  rtc_sync_priv *priv = priv_from_msess(msess);
  os_typed_waiter *ready = NULL;

  (void)out_need_post;
  os_typed_wq_harvest_tag_locked(&priv->alarm_waiters, (uintptr_t)node,
                                 true, OS_TYPED_WAIT_CANCELLED, &ready);
  return ready;
}

/* Pass 1b runs while g_rtc_registry.slots and msess->initialized stay intact,
 * so concurrent os_rtc_remove_watcher() can locate the device, pin
 * lifecycle_ref, and drain active callbacks before returning (zero UAF).
 */
static void rtc_on_reset_pass1_drain(os_typed_msess_dev *msess)
{
  rtc_sync_priv *priv = priv_from_msess(msess);
  irqstate_t flags = spin_lock_irqsave(&msess->lock);

  os_typed_watcher_list_wait_idle_locked(&priv->watchers,
                                         &msess->lock, &flags);
  while (priv->watchers.head != NULL)
    {
      os_typed_watcher_node *wnode = priv->watchers.head;
      os_rtc_watcher *w = OS_CONTAINER_OF(wnode, os_rtc_watcher, node);

      (void)os_typed_watcher_list_detach_locked(&priv->watchers, wnode);
      w->owner_id = 0u;
    }

  spin_unlock_irqrestore(&msess->lock, flags);
}

/* Runs strictly after Phase B (all ops drained) and Phase C (initialized=false
 * and all lifecycle_ref drained, all sessions freed).
 */
static void rtc_on_reset_destroy(os_typed_msess_dev *msess)
{
  os_rtc_dev *d = dev_from_msess(msess);
  rtc_sync_priv *priv = priv_from_msess(msess);
  os_rtc_backend *hw = d->hw;
  uint32_t armed_mask = d->alarm_armed_mask;
  uint8_t alarm_count = d->info.alarm_count;
  uint8_t id;

  d->alarm_armed_mask = 0u;
  d->alarm_fired_mask = 0u;

  if (hw != NULL)
    {
      bool teardown_ok = true;

      if (hw->ops != NULL && hw->ops->cancel_alarm != NULL &&
          armed_mask != 0u)
        {
          for (id = 0u; id < alarm_count && id < OS_RTC_MAX_ALARMS; id++)
            {
              if ((armed_mask & OS_RTC_EV_ALARM(id)) != 0u)
                {
                  if (os_typed_norm_res(
                        hw->ops->cancel_alarm(hw, id, OS_DEADLINE_MS(50)),
                        OS_DOMAIN_RTC).code != OS_OK)
                    {
                      teardown_ok = false;
                    }
                }
            }
        }
      os_typed_msess_set_quarantined(msess, !teardown_ok);
      if (teardown_ok)
        {
          __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
          d->hw = NULL;
        }
    }

  os_typed_watcher_list_destroy(&priv->watchers);
  os_typed_pi_lock_destroy(&priv->hw_lock);
  os_typed_wq_init(&priv->alarm_waiters);
  d->dev = NULL;
}

static const os_typed_msess_ops g_rtc_msess_ops =
{
  .can_close_locked       = rtc_can_close_locked,
  .on_abort_session_locked = rtc_on_abort_session_locked,
  .on_reset_pass1_drain   = rtc_on_reset_pass1_drain,
  .on_reset_destroy       = rtc_on_reset_destroy,
  .timeout_policy         = OS_TYPED_MSESS_ROLLBACK
};

/* =========================================================================
 * Backend Validation, Registration, Family Reset & Post-Boot Sync
 * =========================================================================
 */

static bool rtc_backend_valid(const os_rtc_backend *backend)
{
  const os_rtc_backend_ops *ops = backend->ops;
  const os_rtc_info *bi = &backend->info;

  if (ops->get_time == NULL || ops->set_time == NULL ||
      (bi->caps & ~RTC_KNOWN_CAPS) != 0u ||
      bi->min_year < RTC_MIN_YEAR || bi->max_year > RTC_MAX_YEAR ||
      bi->min_year > bi->max_year)
    {
      return false;
    }

  if ((bi->caps & OS_RTC_CAP_ALARM) != 0u)
    {
      if (bi->alarm_count == 0u || bi->alarm_count > OS_RTC_MAX_ALARMS ||
          ops->set_alarm == NULL || ops->cancel_alarm == NULL)
        {
          return false;
        }
    }
  else if (bi->alarm_count != 0u)
    {
      return false;
    }

  if ((bi->caps & OS_RTC_CAP_BACKUP_REG) != 0u)
    {
      if (bi->backup_reg_count == 0u ||
          ops->backup_read == NULL || ops->backup_write == NULL)
        {
          return false;
        }
    }
  else if (bi->backup_reg_count != 0u)
    {
      return false;
    }

  if ((bi->caps & OS_RTC_CAP_CALIBRATION) != 0u)
    {
      if (bi->min_calib_ppb > 0 || bi->max_calib_ppb < 0 ||
          ops->set_calibration_ppb == NULL ||
          ops->get_calibration_ppb == NULL)
        {
          return false;
        }
    }
  else if (bi->min_calib_ppb != 0 || bi->max_calib_ppb != 0)
    {
      return false;
    }

  return true;
}

static os_result rtc_reg_init_inplace(os_typed_msess_dev *msess,
                                      os_typed_cb_ctx *ctx)
{
  rtc_sync_priv *priv = priv_from_msess(msess);

  (void)ctx;
  OS_TRY(os_typed_pi_lock_init(&priv->hw_lock));
  os_typed_watcher_list_init(&priv->watchers);
  os_typed_wq_init(&priv->alarm_waiters);
  return OS_RESULT_OK;
}

static void rtc_reg_destroy_inplace(os_typed_msess_dev *msess,
                                    os_typed_cb_ctx *ctx)
{
  rtc_sync_priv *priv = priv_from_msess(msess);

  (void)ctx;
  os_typed_watcher_list_destroy(&priv->watchers);
  os_typed_pi_lock_destroy(&priv->hw_lock);
}

static os_result rtc_reg_apply_locked(os_typed_msess_dev *msess,
                                      os_typed_cb_ctx *ctx,
                                      bool is_rereg)
{
  rtc_reg_ctx *p = OS_CONTAINER_OF(ctx, rtc_reg_ctx, base);
  os_rtc_dev *d = p->dev;
  os_rtc_dev *owner = __atomic_load_n(&p->backend->owner, __ATOMIC_ACQUIRE);
  os_rtc_backend *old_hw;
  uint32_t valid_mask;
  uint8_t id;

  (void)msess;
  if (owner != NULL && owner != d)
    {
      return rtc_res(OS_BUSY);
    }

  if (!is_rereg)
    {
      d->hw = NULL;
      d->alarm_armed_mask = 0u;
      d->alarm_fired_mask = 0u;
      d->alarm_fire_count = 0u;
      d->alarm_seq = 0u;
      d->set_time_count = 0u;
      d->error_count = 0u;
      memset(d->alarm_gen, 0, sizeof(d->alarm_gen));
      memset(d->alarm_mode, 0, sizeof(d->alarm_mode));
      memset(d->alarm_fired_in_gen, 0, sizeof(d->alarm_fired_in_gen));
      memset(d->last_alarm_event, 0, sizeof(d->last_alarm_event));
    }

  old_hw = d->hw;
  if (old_hw != NULL && old_hw != p->backend)
    {
      __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
      d->alarm_armed_mask = 0u;
      d->alarm_fired_mask = 0u;
      memset(d->alarm_mode, 0, sizeof(d->alarm_mode));
      memset(d->alarm_fired_in_gen, 0, sizeof(d->alarm_fired_in_gen));
    }

  d->dev = p->desc;
  d->hw = p->backend;
  d->info = p->backend->info;
  valid_mask = rtc_valid_alarm_mask(d);
  d->alarm_armed_mask &= valid_mask;
  d->alarm_fired_mask &= valid_mask;
  for (id = d->info.alarm_count; id < OS_RTC_MAX_ALARMS; id++)
    {
      d->alarm_mode[id] = 0u;
      d->alarm_fired_in_gen[id] = false;
    }
  d->info.sync_wall_clock = p->sync_wall_clock;
  d->info.reserved = 0u;
  d->calendar_valid = p->backend->initial_calendar_valid;
  d->clock_fallback_active = p->backend->clock_fallback_active;
  __atomic_store_n(&p->backend->owner, d, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_msess_reg_ops g_rtc_reg_ops =
{
  .init_inplace    = rtc_reg_init_inplace,
  .destroy_inplace = rtc_reg_destroy_inplace,
  .is_busy_locked  = NULL,
  .apply_locked    = rtc_reg_apply_locked
};

os_result os_rtc_register_device(const os_device_desc *dev,
                                 os_rtc_backend *backend)
{
  os_rtc_dev *d;
  const os_rtc_family_config_t *fcfg;
  rtc_reg_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || backend == NULL || backend->ops == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_RTC, OS_DOMAIN_RTC));
  if (!rtc_backend_valid(backend))
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  d = (os_rtc_dev *)(uintptr_t)dev->runtime;
  fcfg = (const os_rtc_family_config_t *)(uintptr_t)dev->family_config;
  ctx.base._tag = 0u;
  ctx.desc = dev;
  ctx.dev = d;
  ctx.backend = backend;
  ctx.sync_wall_clock = fcfg->sync_wall_clock;
  return os_typed_msess_register_or_update(&g_rtc_registry,
                                           &dev_priv(d)->msess,
                                           &g_rtc_msess_ops, 0u,
                                           OS_DOMAIN_RTC,
                                           &g_rtc_reg_ops,
                                           &ctx.base);
}

void os_rtc_family_reset(void)
{
  os_typed_msess_family_reset(&g_rtc_registry);
}

void os_rtc_post_boot(void)
{
  const os_device_desc *chosen_dev = NULL;
  uint16_t best_slot = UINT16_MAX;
  uint32_t sync_sources = 0u;
  os_typed_reg_node *node;
  irqstate_t rflags;

  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  rflags = spin_lock_irqsave(&g_rtc_registry.reg.lock);
  if (!g_rtc_registry.reg.resetting)
    {
      for (node = g_rtc_registry.reg.head; node != NULL; node = node->next)
        {
          os_typed_msess_dev *msess =
            OS_CONTAINER_OF(node, os_typed_msess_dev, reg_node);
          os_rtc_dev *d = dev_from_msess(msess);
          irqstate_t flags;
          bool sync_wc;
          bool valid;
          const os_device_desc *desc;

          if (!os_typed_dev_is_ready_acq(&msess->slot_state))
            {
              continue;
            }

          flags = spin_lock_irqsave(&msess->lock);
          sync_wc = msess->registered && d->info.sync_wall_clock;
          valid = d->calendar_valid;
          desc = d->dev;
          spin_unlock_irqrestore(&msess->lock, flags);

          if (sync_wc && desc != NULL)
            {
              sync_sources++;
              if (valid && node->slot <= best_slot)
                {
                  best_slot = node->slot;
                  chosen_dev = desc;
                }
            }
        }
    }
  spin_unlock_irqrestore(&g_rtc_registry.reg.lock, rflags);

  if (sync_sources > 1u)
    {
      syslog(LOG_WARNING,
             "os_rtc: DTB declares %u sync_wall_clock RTCs; using first valid source\n",
             (unsigned int)sync_sources);
    }

  if (chosen_dev == NULL)
    {
      return;
    }

  {
    os_rtc h = OS_RTC_INVALID;
    os_rtc_time now;
    int64_t unix_sec = 0;
    uint32_t subsec_ns = 0u;

    if (os_rtc_open_device(chosen_dev, &h).code != OS_OK)
      {
        return;
      }

    if (os_rtc_get_time(h, &now, OS_DEADLINE_MS(200)).code == OS_OK &&
        os_rtc_time_to_unix(&now, &unix_sec, &subsec_ns).code == OS_OK)
      {
        rtc_wallclock_log_result(rtc_wallclock_apply_locked(unix_sec,
                                                            subsec_ns));
      }

    (void)os_rtc_close(h, OS_DEADLINE_MS(200));
  }
}

/* =========================================================================
 * Lifecycle APIs (Shared Multi-Session)
 * =========================================================================
 */

os_result os_rtc_open_device(const struct os_device_desc *dev, os_rtc *out)
{
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  struct os_rtc_session *session;
  uint32_t handle_u32 = 0u;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RTC_INVALID;
    }

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_RTC, OS_DOMAIN_RTC,
                                      out != NULL ? &handle_u32 : NULL));

  d = (os_rtc_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(d);
  if (!os_typed_dev_is_ready_acq(&priv->msess.slot_state))
    {
      return rtc_res(OS_UNAVAILABLE);
    }

  session = (struct os_rtc_session *)os_typed_zalloc(sizeof(*session));
  if (session == NULL)
    {
      return rtc_res(OS_NO_MEMORY);
    }

  res = os_typed_msess_open(&g_rtc_registry, &priv->msess,
                            &session->base, &out->v);
  if (res.code != OS_OK)
    {
      os_typed_free(session);
    }

  return res;
}

os_result os_rtc_open(const os_rtc_alias *alias, os_rtc *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_RTC_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_RTC, OS_DOMAIN_RTC, &dev));
  return os_rtc_open_device(dev, out);
}

os_result os_rtc_open_path(const char *path, os_rtc *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_RTC_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_RTC,
                                       OS_DOMAIN_RTC, &dev));
  return os_rtc_open_device(dev, out);
}

os_result os_rtc_abort(os_rtc rtc)
{
  return os_typed_msess_abort(&g_rtc_registry, rtc.v, OS_DOMAIN_RTC);
}

os_result os_rtc_close(os_rtc rtc, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  return os_typed_msess_close(&g_rtc_registry, rtc.v, deadline, OS_DOMAIN_RTC);
}

/* =========================================================================
 * Metadata & State Snapshots (ISR-Safe)
 * =========================================================================
 */

os_result os_rtc_get_info(os_rtc rtc, os_rtc_info *out)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(os_typed_msess_acquire_op(&g_rtc_registry, rtc.v, OS_DOMAIN_RTC,
                                   true, false, NULL, &msess, &node));
  d = dev_from_msess(msess);
  *out = d->info;
  os_typed_msess_release_op(msess, node);
  return OS_RESULT_OK;
}

os_result os_rtc_get_state(os_rtc rtc, os_rtc_state *out)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;
  irqstate_t flags;

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(os_typed_msess_acquire_op(&g_rtc_registry, rtc.v, OS_DOMAIN_RTC,
                                   true, false, NULL, &msess, &node));
  d = dev_from_msess(msess);
  flags = spin_lock_irqsave(&msess->lock);
  out->alarm_armed_mask      = d->alarm_armed_mask;
  out->alarm_fired_mask      = d->alarm_fired_mask;
  out->alarm_fire_count      = d->alarm_fire_count;
  out->alarm_seq             = d->alarm_seq;
  out->set_time_count        = d->set_time_count;
  out->error_count           = d->error_count;
  out->calendar_valid        = d->calendar_valid;
  out->clock_fallback_active = d->clock_fallback_active;
  out->open_sessions         = (msess->open_count > 255u)
                                 ? 255u
                                 : (uint8_t)msess->open_count;
  out->reserved              = 0u;
  spin_unlock_irqrestore(&msess->lock, flags);
  os_typed_msess_release_op(msess, node);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Calendar Time Read / Write
 * =========================================================================
 */

os_result os_rtc_get_time(os_rtc rtc, os_rtc_time *out, os_deadline deadline)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  rtc_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  os_result res;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(rtc_acquire_thread_op(rtc, false, &start_abort_seq, &msess, &node));
  priv = priv_from_msess(msess);
  res = rtc_acquire_hw_lock(msess, priv, node, start_abort_seq, deadline);
  if (res.code == OS_OK)
    {
      res = rtc_read_time_locked(dev_from_msess(msess), msess, deadline, out);
      os_typed_pi_lock_release(&priv->hw_lock);
    }

  os_typed_msess_release_op(msess, node);
  return res;
}

os_result os_rtc_set_time(os_rtc rtc,
                          const os_rtc_time *time,
                          os_deadline deadline)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  os_rtc_time norm;
  int64_t unix_sec = 0;
  uint32_t start_abort_seq = 0u;
  int wc_rc = 0;
  bool sync_wc;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (time == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (!os_rtc_time_is_valid(time))
    {
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_INVALID_TIME);
    }

  OS_TRY(rtc_acquire_thread_op(rtc, false, &start_abort_seq, &msess, &node));
  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);

  if (time->year < d->info.min_year || time->year > d->info.max_year)
    {
      res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_YEAR_RANGE);
      goto out_release;
    }

  /* Whole-second contract: derive ISO weekday and clear subsec_ns to 0 */
  norm = *time;
  norm.weekday = os_rtc_weekday(norm.year, norm.month, norm.day);
  norm.subsec_ns = 0u;
  (void)os_rtc_time_to_unix(&norm, &unix_sec, NULL);

  res = rtc_acquire_hw_lock(msess, priv, node, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  res = d->hw->ops->set_time(d->hw, &norm, deadline);
  flags = spin_lock_irqsave(&msess->lock);
  if (res.code == OS_OK)
    {
      d->calendar_valid = true;
      d->set_time_count = os_typed_sat_add_u32(d->set_time_count, 1u);
    }
  else
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
  sync_wc = (res.code == OS_OK) && d->info.sync_wall_clock;
  spin_unlock_irqrestore(&msess->lock, flags);

  if (sync_wc)
    {
      wc_rc = rtc_wallclock_apply_locked(unix_sec, 0u);
    }

  os_typed_pi_lock_release(&priv->hw_lock);

  if (wc_rc != 0)
    {
      rtc_wallclock_log_result(wc_rc);
    }

  res = os_typed_norm_res(res, OS_DOMAIN_RTC);

out_release:
  os_typed_msess_release_op(msess, node);
  return res;
}

/* =========================================================================
 * Hardware Alarms, Lost-Wakeup-Free Waiter & Multi-Watcher APIs
 * =========================================================================
 */

static os_result rtc_validate_alarm_config(const os_rtc_info *info,
                                           uint8_t alarm_id,
                                           const os_rtc_alarm_config *cfg,
                                           os_rtc_alarm_config *out_norm,
                                           int64_t *out_target_sec)
{
  if (cfg == NULL || alarm_id >= info->alarm_count)
    {
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
    }

  *out_norm = *cfg;
  if (cfg->mode == OS_RTC_ALARM_ONCE_AT)
    {
      if (cfg->match_mask != 0u)
        {
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }

      if (!os_rtc_time_is_valid(&cfg->time))
        {
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_INVALID_TIME);
        }

      if (cfg->time.year < info->min_year || cfg->time.year > info->max_year)
        {
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_YEAR_RANGE);
        }

      if ((info->caps & OS_RTC_CAP_SUBSECOND) == 0u &&
          cfg->time.subsec_ns != 0u)
        {
          return rtc_res(OS_UNSUPPORTED);
        }

      out_norm->time.weekday = os_rtc_weekday(cfg->time.year,
                                              cfg->time.month,
                                              cfg->time.day);
      (void)os_rtc_time_to_unix(&out_norm->time, out_target_sec, NULL);
      return OS_RESULT_OK;
    }

  if (cfg->mode == OS_RTC_ALARM_MATCH)
    {
      uint32_t mm = cfg->match_mask;

      if (mm == 0u || (mm & ~RTC_KNOWN_MATCH_MASK) != 0u ||
          (mm & (OS_RTC_MATCH_DAY | OS_RTC_MATCH_WEEKDAY)) ==
            (OS_RTC_MATCH_DAY | OS_RTC_MATCH_WEEKDAY))
        {
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }

      if ((mm & OS_RTC_MATCH_SUBSECOND) != 0u &&
          (info->caps & OS_RTC_CAP_SUBSECOND) == 0u)
        {
          return rtc_res(OS_UNSUPPORTED);
        }

      /* Validate ONLY fields whose bit is set in match_mask */
      if (((mm & OS_RTC_MATCH_SECOND) != 0u && cfg->time.second > 59u) ||
          ((mm & OS_RTC_MATCH_MINUTE) != 0u && cfg->time.minute > 59u) ||
          ((mm & OS_RTC_MATCH_HOUR) != 0u && cfg->time.hour > 23u) ||
          ((mm & OS_RTC_MATCH_DAY) != 0u &&
           (cfg->time.day < 1u || cfg->time.day > 31u)) ||
          ((mm & OS_RTC_MATCH_WEEKDAY) != 0u &&
           (cfg->time.weekday < 1u || cfg->time.weekday > 7u)) ||
          ((mm & OS_RTC_MATCH_SUBSECOND) != 0u &&
           cfg->time.subsec_ns > RTC_MAX_NSEC))
        {
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }

      return OS_RESULT_OK;
    }

  return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
}

os_result os_rtc_set_alarm(os_rtc rtc,
                           uint8_t alarm_id,
                           const os_rtc_alarm_config *cfg,
                           os_deadline deadline)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  os_rtc_alarm_config norm_cfg;
  int64_t target_sec = 0;
  uint32_t bit;
  uint32_t arm_gen;
  uint32_t start_abort_seq = 0u;
  bool was_armed;
  bool already_due = false;
  irqstate_t flags;
  os_result res;

  OS_TRY(rtc_acquire_thread_op(rtc, false, &start_abort_seq, &msess, &node));
  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      res = rtc_res(OS_UNSUPPORTED);
      goto out_release;
    }

  res = rtc_validate_alarm_config(&d->info, alarm_id, cfg,
                                  &norm_cfg, &target_sec);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  res = rtc_acquire_hw_lock(msess, priv, node, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  if (norm_cfg.mode == OS_RTC_ALARM_ONCE_AT)
    {
      os_rtc_time now;
      int64_t now_sec = 0;
      uint32_t now_ns = 0u;

      res = rtc_read_time_locked(d, msess, deadline, &now);
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->hw_lock);
          goto out_release;
        }

      (void)os_rtc_time_to_unix(&now, &now_sec, &now_ns);
      if (target_sec < now_sec ||
          (target_sec == now_sec && norm_cfg.time.subsec_ns <= now_ns))
        {
          os_typed_pi_lock_release(&priv->hw_lock);
          res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_IN_PAST);
          goto out_release;
        }
    }

  bit = OS_RTC_EV_ALARM(alarm_id);
  flags = spin_lock_irqsave(&msess->lock);
  was_armed = (d->alarm_armed_mask & bit) != 0u;
  spin_unlock_irqrestore(&msess->lock, flags);

  if (was_armed)
    {
      res = d->hw->ops->cancel_alarm(d->hw, alarm_id, deadline);
      if (res.code != OS_OK)
        {
          rtc_bump_error(d, msess);
          os_typed_pi_lock_release(&priv->hw_lock);
          res = os_typed_norm_res(res, OS_DOMAIN_RTC);
          goto out_release;
        }
    }

  flags = spin_lock_irqsave(&msess->lock);
  d->alarm_mode[alarm_id] = (uint8_t)norm_cfg.mode;
  d->alarm_armed_mask |= bit;
  d->alarm_fired_mask &= ~bit;
  arm_gen = rtc_bump_alarm_gen_locked(d, alarm_id);
  d->alarm_fired_in_gen[alarm_id] = false;
  spin_unlock_irqrestore(&msess->lock, flags);

  res = d->hw->ops->set_alarm(d->hw, alarm_id, &norm_cfg,
                              deadline, &already_due);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&msess->lock);
      d->alarm_armed_mask &= ~bit;
      d->alarm_mode[alarm_id] = 0u;
      (void)rtc_bump_alarm_gen_locked(d, alarm_id);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&msess->lock, flags);
    }

  os_typed_pi_lock_release(&priv->hw_lock);

  if (res.code == OS_OK && already_due)
    {
      rtc_dispatch_alarm_event_gen(d, d->hw, alarm_id, arm_gen);
    }

  res = os_typed_norm_res(res, OS_DOMAIN_RTC);

out_release:
  os_typed_msess_release_op(msess, node);
  return res;
}

os_result os_rtc_cancel_alarm(os_rtc rtc,
                              uint8_t alarm_id,
                              os_deadline deadline)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res;

  OS_TRY(rtc_acquire_thread_op(rtc, false, &start_abort_seq, &msess, &node));
  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      res = rtc_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if (alarm_id >= d->info.alarm_count)
    {
      res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
      goto out_release;
    }

  res = rtc_acquire_hw_lock(msess, priv, node, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  res = d->hw->ops->cancel_alarm(d->hw, alarm_id, deadline);
  flags = spin_lock_irqsave(&msess->lock);
  if (res.code == OS_OK)
    {
      uint32_t bit = OS_RTC_EV_ALARM(alarm_id);
      d->alarm_armed_mask &= ~bit;
      d->alarm_fired_mask &= ~bit;
      (void)rtc_bump_alarm_gen_locked(d, alarm_id);
    }
  else
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
  spin_unlock_irqrestore(&msess->lock, flags);

  os_typed_pi_lock_release(&priv->hw_lock);
  res = os_typed_norm_res(res, OS_DOMAIN_RTC);

out_release:
  os_typed_msess_release_op(msess, node);
  return res;
}

static bool rtc_try_consume_alarm_locked(os_rtc_dev *d,
                                         const os_typed_msess_dev *msess,
                                         const os_typed_msess_node *node,
                                         uint32_t start_abort_seq,
                                         uint32_t alarm_mask,
                                         os_rtc_alarm_event *out_ev,
                                         os_result *out_res)
{
  if (!msess->registered ||
      os_typed_msess_is_aborted_locked(node, start_abort_seq))
    {
      *out_res = rtc_res(OS_CANCELLED);
      return true;
    }

  if (rtc_pop_latched_alarm_locked(d, alarm_mask, out_ev))
    {
      *out_res = OS_RESULT_OK;
      return true;
    }

  return false;
}

os_result os_rtc_wait_alarm(os_rtc rtc,
                            uint32_t alarm_mask,
                            os_rtc_alarm_event *out_event,
                            os_deadline deadline)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  rtc_alarm_waiter w;
  os_rtc_alarm_event ev;
  uint32_t start_abort_seq = 0u;
  uint8_t outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  bool harvested = false;
  bool consumed;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;
  os_result wait_res = OS_RESULT_OK;

  if (out_event != NULL)
    {
      memset(out_event, 0, sizeof(*out_event));
    }

  OS_TRY(rtc_acquire_thread_op(rtc, false, &start_abort_seq, &msess, &node));
  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      res = rtc_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if (alarm_mask == 0u || (alarm_mask & ~rtc_valid_alarm_mask(d)) != 0u)
    {
      res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
      goto out_release;
    }

  /* Fast path: consume already-latched alarm without creating a semaphore */
  flags = spin_lock_irqsave(&msess->lock);
  consumed = rtc_try_consume_alarm_locked(d, msess, node, start_abort_seq,
                                          alarm_mask, &ev, &res);
  if (!consumed &&
      (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline)))
    {
      consumed = true;
      res = rtc_res(OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&msess->lock, flags);
  if (consumed)
    {
      if (res.code == OS_OK && out_event != NULL)
        {
          *out_event = ev;
        }
      goto out_release;
    }

  /* Slow path: init stack waiter outside spinlock, recheck latched & link */
  if (!os_typed_waiter_init(&w.base, (uintptr_t)node))
    {
      res = rtc_res(OS_NO_MEMORY);
      goto out_release;
    }
  w.alarm_mask = alarm_mask;

  flags = spin_lock_irqsave(&msess->lock);
  consumed = rtc_try_consume_alarm_locked(d, msess, node, start_abort_seq,
                                          alarm_mask, &ev, &res);
  if (!consumed)
    {
      os_typed_wq_push_head_locked(&priv->alarm_waiters, &w.base);
    }
  spin_unlock_irqrestore(&msess->lock, flags);
  if (consumed)
    {
      os_typed_waiter_destroy(&w.base);
      if (res.code == OS_OK && out_event != NULL)
        {
          *out_event = ev;
        }
      goto out_release;
    }

  for (; ; )
    {
      wait_res = os_typed_sem_wait_deadline(&w.base.sem, deadline,
                                            OS_DOMAIN_RTC);
      flags = spin_lock_irqsave(&msess->lock);
      if (w.base.linked && wait_res.code == OS_OK)
        {
          spin_unlock_irqrestore(&msess->lock, flags);
          continue;
        }

      harvested = os_typed_wq_wait_finish_locked(&priv->alarm_waiters,
                                                 &w.base, &msess->lock,
                                                 &flags, wait_res);
      outcome = w.base.outcome;
      if (harvested && outcome == (uint8_t)OS_TYPED_WAIT_WOKEN)
        {
          ev = w.event;
        }
      spin_unlock_irqrestore(&msess->lock, flags);
      break;
    }

  os_typed_waiter_destroy(&w.base);

  if (!harvested)
    {
      res = (wait_res.code != OS_OK) ? wait_res : rtc_res(OS_TIMEOUT);
    }
  else if (outcome == (uint8_t)OS_TYPED_WAIT_WOKEN)
    {
      if (out_event != NULL)
        {
          *out_event = ev;
        }
      res = OS_RESULT_OK;
    }
  else
    {
      res = rtc_res(OS_CANCELLED);
    }

out_release:
  os_typed_msess_release_op(msess, node);
  return res;
}

os_result os_rtc_add_watcher(os_rtc rtc,
                             os_rtc_watcher *watcher,
                             uint32_t alarm_mask)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  struct os_rtc_session *session;
  os_rtc_dev *d;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (watcher == NULL || watcher->on_alarm == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(rtc_acquire_thread_op(rtc, true, NULL, &msess, &node));
  d = dev_from_msess(msess);
  priv = priv_from_msess(msess);
  session = OS_CONTAINER_OF(node, struct os_rtc_session, base);

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      res = rtc_res(OS_UNSUPPORTED);
      goto out_release;
    }

  if (alarm_mask == 0u || (alarm_mask & ~rtc_valid_alarm_mask(d)) != 0u)
    {
      res = rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
      goto out_release;
    }

  flags = spin_lock_irqsave(&msess->lock);
  if (!msess->registered || node->state != OS_TYPED_MSESS_OPEN)
    {
      res = rtc_res(OS_CANCELLED);
    }
  else if (watcher->owner_id != 0u)
    {
      /* Reject duplicate / cross-device watcher reuse */
      res = rtc_res(OS_ALREADY_EXISTS);
    }
  else
    {
      res = os_typed_watcher_list_add_locked(&priv->watchers, &watcher->node,
                                             alarm_mask, OS_DOMAIN_RTC);
      if (res.code == OS_OK)
        {
          watcher->owner_id = rtc.v;
          session->watcher_count++;
        }
    }
  spin_unlock_irqrestore(&msess->lock, flags);

out_release:
  os_typed_msess_release_op(msess, node);
  return res;
}

os_result os_rtc_remove_watcher(os_rtc rtc, os_rtc_watcher *watcher)
{
  os_typed_msess_dev *msess = NULL;
  os_typed_msess_node *node = NULL;
  struct os_rtc_session *session;
  rtc_sync_priv *priv;
  bool detached;
  irqstate_t rflags = 0u;
  irqstate_t dflags = 0u;

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (watcher == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  /* Allow !msess->registered and CLOSING while slot_state == READY so we can
   * locate the device during os_rtc_family_reset() Pass 1 and drain any
   * in-flight callback before returning (zero UAF).
   */
  if (!os_typed_msess_lookup_and_lock(&g_rtc_registry, rtc.v, true,
                                      &msess, &node, &rflags, &dflags))
    {
      return rtc_res(OS_NOT_FOUND);
    }

  session = OS_CONTAINER_OF(node, struct os_rtc_session, base);
  priv = priv_from_msess(msess);
  if (watcher->owner_id != rtc.v)
    {
      spin_unlock_irqrestore(&msess->lock, dflags);
      spin_unlock_irqrestore(&g_rtc_registry.reg.lock, rflags);
      return rtc_res(OS_NOT_FOUND);
    }

  if (!os_typed_drain_try_enter_locked(&msess->lifecycle_ref))
    {
      spin_unlock_irqrestore(&msess->lock, dflags);
      spin_unlock_irqrestore(&g_rtc_registry.reg.lock, rflags);
      return rtc_res(OS_BUSY);
    }

  detached = os_typed_watcher_list_detach_locked(&priv->watchers,
                                                 &watcher->node);
  spin_unlock_irqrestore(&msess->lock, dflags);
  spin_unlock_irqrestore(&g_rtc_registry.reg.lock, rflags);

  /* Winner drains watcher->node exclusively and clears owner_id.
   * Loser NEVER dereferences watcher again; waits for all active dispatches.
   */
  dflags = spin_lock_irqsave(&msess->lock);
  if (detached)
    {
      os_typed_watcher_list_drain_node_locked(&priv->watchers, &watcher->node,
                                              &msess->lock, &dflags);
      watcher->owner_id = 0u;
      if (session->watcher_count > 0u)
        {
          session->watcher_count--;
        }
    }
  else
    {
      os_typed_watcher_list_wait_idle_locked(&priv->watchers,
                                             &msess->lock, &dflags);
    }
  spin_unlock_irqrestore(&msess->lock, dflags);

  os_typed_drain_leave(&msess->lifecycle_ref, &msess->lock);
  return detached ? OS_RESULT_OK : rtc_res(OS_NOT_FOUND);
}

/* =========================================================================
 * Battery-Backed 32-Bit Registers & Smooth Frequency Calibration (ppb)
 * =========================================================================
 */

os_result os_rtc_backup_read(os_rtc rtc,
                             uint32_t index,
                             uint32_t *out_value,
                             os_deadline deadline)
{
  const rtc_hw_op op =
  {
    .kind    = RTC_OP_BACKUP_READ,
    .index   = index,
    .u32_out = out_value
  };

  if (out_value != NULL)
    {
      *out_value = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (out_value == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  return rtc_exec_hw_op(rtc, OS_RTC_CAP_BACKUP_REG, &op, deadline);
}

os_result os_rtc_backup_write(os_rtc rtc,
                              uint32_t index,
                              uint32_t value,
                              os_deadline deadline)
{
  const rtc_hw_op op =
  {
    .kind    = RTC_OP_BACKUP_WRITE,
    .index   = index,
    .u32_val = value
  };

  return rtc_exec_hw_op(rtc, OS_RTC_CAP_BACKUP_REG, &op, deadline);
}

os_result os_rtc_set_calibration_ppb(os_rtc rtc,
                                     int32_t ppb,
                                     os_deadline deadline)
{
  const rtc_hw_op op =
  {
    .kind    = RTC_OP_CALIB_SET,
    .i32_val = ppb
  };

  return rtc_exec_hw_op(rtc, OS_RTC_CAP_CALIBRATION, &op, deadline);
}

os_result os_rtc_get_calibration_ppb(os_rtc rtc,
                                     int32_t *out_ppb,
                                     os_deadline deadline)
{
  const rtc_hw_op op =
  {
    .kind    = RTC_OP_CALIB_GET,
    .i32_out = out_ppb
  };

  if (out_ppb != NULL)
    {
      *out_ppb = 0;
    }

  if (os_typed_in_bad_thread_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (out_ppb == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  return rtc_exec_hw_op(rtc, OS_RTC_CAP_CALIBRATION, &op, deadline);
}
