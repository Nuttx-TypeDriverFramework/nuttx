#ifdef __NuttX__
#  include <nuttx/config.h>
#  include <syslog.h>
#  include <time.h>
#endif

#if defined(CONFIG_OS_RTC) && defined(CONFIG_RTC)
#  error "CONFIG_OS_RTC (OS_FAMILY_RTC) cannot be enabled together with legacy CONFIG_RTC"
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/rtc.h>
#include <nuttx/typed/backend/rtc_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/rtc.h>
#include <string.h>

#define RTC_MIN_YEAR UINT16_C(1970)
#define RTC_MAX_YEAR UINT16_C(9999)
#define RTC_MAX_UNIX_SEC INT64_C(253402300799) /* 9999-12-31T23:59:59Z */
#define RTC_MAX_NSEC UINT32_C(999999999)

#define RTC_KNOWN_CAPS \
  ((uint32_t)OS_RTC_CAP_SUBSECOND | \
   (uint32_t)OS_RTC_CAP_ALARM | \
   (uint32_t)OS_RTC_CAP_WAKEUP_TIMER | \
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

typedef struct rtc_close_waiter
{
  sem_t sem;
  bool  poster_claiming;
} rtc_close_waiter;

struct os_rtc_session
{
  struct os_rtc_session *next;
  rtc_close_waiter      *close_waiter;
  uint32_t               active_ops;
  uint32_t               abort_seq;
  uint32_t               watcher_count;
  uint16_t               session_id;
  uint16_t               generation;
  bool                   open;
  bool                   closing;
  bool                   close_in_progress;
};

typedef struct rtc_alarm_waiter
{
  struct rtc_alarm_waiter *next;
  struct rtc_alarm_waiter *wake_next;
  sem_t                    sem;
  const os_rtc_session    *session;
  uint32_t                 alarm_mask;
  os_rtc_alarm_event       event;
  bool                     linked;
  bool                     has_event;
  bool                     aborted;
} rtc_alarm_waiter;

/* Strict monotone lock hierarchy:
 *   lifecycle_lock (os_typed_pi_lock)
 *     < hw_lock (os_typed_pi_lock)
 *       < g_rtc_registry.lock (spinlock)
 *         < priv->lock (spinlock)
 *           < backend->lock (spinlock)
 */
typedef struct rtc_sync_priv
{
  spinlock_t            lock;
  os_typed_pi_lock      lifecycle_lock;
  os_typed_pi_lock      hw_lock;
  os_typed_reg_node     reg_node;
  os_typed_watcher_list watchers;
  rtc_alarm_waiter     *waiters_head;
} rtc_sync_priv;

_Static_assert(sizeof(rtc_sync_priv) <=
                 sizeof(((struct os_rtc_dev *)0)->sync_storage),
               "os_rtc_dev.sync_storage too small for rtc_sync_priv");
_Static_assert(_Alignof(rtc_sync_priv) <= _Alignof(uint64_t),
               "os_rtc_dev.sync_storage alignment mismatch");

static os_typed_registry g_rtc_registry = OS_TYPED_REGISTRY_INIT;
static uint16_t g_rtc_next_session_id;
static uint16_t g_rtc_next_session_gen;

#ifndef __NuttX__
static os_rtc_host_clock_settime_fn g_rtc_host_clock_hook;

void os_rtc_host_set_clock_hook(os_rtc_host_clock_settime_fn fn)
{
  g_rtc_host_clock_hook = fn;
}
#endif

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

static inline os_rtc_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  rtc_sync_priv *priv = OS_CONTAINER_OF(node, rtc_sync_priv, reg_node);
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

  if (t->weekday > 7u || t->subsec_ns > RTC_MAX_NSEC)
    {
      return false;
    }

  return true;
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

static void os_rtc_wallclock_apply(int64_t unix_sec, uint32_t subsec_ns)
{
#ifdef __NuttX__
  struct timespec ts;

  if (sizeof(time_t) < 8u && unix_sec > (int64_t)INT32_MAX)
    {
      syslog(LOG_WARNING,
             "os_rtc: unix_sec exceeds 32-bit time_t; skipping CLOCK_REALTIME sync\n");
      return;
    }

  ts.tv_sec = (time_t)unix_sec;
  ts.tv_nsec = (long)subsec_ns;
  if (clock_settime(CLOCK_REALTIME, &ts) != 0)
    {
      syslog(LOG_WARNING,
             "os_rtc: clock_settime(CLOCK_REALTIME) failed\n");
    }
#else
  if (g_rtc_host_clock_hook != NULL)
    {
      (void)g_rtc_host_clock_hook(unix_sec, subsec_ns);
    }
#endif
}

/* =========================================================================
 * Session Registry, Waiter & Alarm Dispatch Helpers
 * =========================================================================
 */

static os_rtc_session *find_session_locked(uint16_t session_id,
                                           uint16_t gen,
                                           os_rtc_dev **out_dev)
{
  os_typed_reg_node *node = g_rtc_registry.head;

  while (node != NULL)
    {
      os_rtc_dev *d = dev_from_reg_node(node);
      if (d->initialized)
        {
          os_rtc_session *s = d->sessions_head;
          while (s != NULL)
            {
              if (s->session_id == session_id && s->generation == gen)
                {
                  if (out_dev != NULL)
                    {
                      *out_dev = d;
                    }
                  return s;
                }
              s = s->next;
            }
        }
      node = node->next;
    }

  return NULL;
}

static os_result acquire_session_op(os_rtc rtc,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_rtc_dev **out_dev,
                                    os_rtc_session **out_session)
{
  uint16_t session_id = 0u;
  uint16_t gen = 0u;
  os_rtc_dev *d = NULL;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t list_flags;
  irqstate_t flags;

  *out_dev = NULL;
  *out_session = NULL;

  if (!allow_isr && up_interrupt_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(rtc.v, &session_id, &gen))
    {
      return rtc_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  session = find_session_locked(session_id, gen, &d);
  if (session == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      return rtc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing || session->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      return rtc_res(OS_NOT_FOUND);
    }

  if (session->active_ops == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      return rtc_res(OS_BUSY);
    }

  session->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = session->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

  *out_dev = d;
  *out_session = session;
  return OS_RESULT_OK;
}

static void release_session_op(os_rtc_dev *d, os_rtc_session *session)
{
  rtc_sync_priv *priv = dev_priv(d);
  rtc_close_waiter *wake_cw = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (session->active_ops > 0u)
    {
      session->active_ops--;
    }

  if (session->closing && session->active_ops == 0u &&
      session->close_waiter != NULL)
    {
      wake_cw = session->close_waiter;
      session->close_waiter = NULL;
      wake_cw->poster_claiming = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_cw != NULL)
    {
      (void)nxsem_post(&wake_cw->sem);
    }
}

static rtc_alarm_waiter *detach_session_waiters_locked(
  rtc_sync_priv *priv,
  const os_rtc_session *session)
{
  rtc_alarm_waiter **pp = &priv->waiters_head;
  rtc_alarm_waiter *wake_head = NULL;
  rtc_alarm_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      rtc_alarm_waiter *w = *pp;
      if (session == NULL || w->session == session)
        {
          *pp = w->next;
          w->next = NULL;
          w->linked = false;
          w->aborted = true;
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

static void post_detached_waiters(rtc_alarm_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      /* MUST read wake_next BEFORE nxsem_post to prevent stack-waiter UAF. */
      rtc_alarm_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static void rtc_dispatch_alarm_event_gen(os_rtc_dev *d,
                                         uint8_t alarm_id,
                                         uint32_t expected_gen)
{
  rtc_sync_priv *priv;
  rtc_alarm_waiter **pp;
  rtc_alarm_waiter *wake_head = NULL;
  rtc_alarm_waiter **wake_tail = &wake_head;
  os_typed_watcher_cursor cursor;
  os_rtc_alarm_event ev;
  uint32_t bit;
  bool consumed_by_waiter = false;
  bool has_batch = false;
  irqstate_t flags;

  if (d == NULL)
    {
      return;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);

  if (!d->initialized || alarm_id >= d->info.alarm_count ||
      alarm_id >= OS_RTC_MAX_ALARMS)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  if (expected_gen != 0u &&
      (d->alarm_gen[alarm_id] != expected_gen ||
       d->alarm_fired_in_gen[alarm_id]))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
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

  pp = &priv->waiters_head;
  while (*pp != NULL)
    {
      rtc_alarm_waiter *w = *pp;
      if ((w->alarm_mask & bit) != 0u)
        {
          *pp = w->next;
          w->next = NULL;
          w->linked = false;
          w->event = ev;
          w->has_event = true;
          w->wake_next = NULL;
          *wake_tail = w;
          wake_tail = &w->wake_next;
          consumed_by_waiter = true;
        }
      else
        {
          pp = &w->next;
        }
    }

  if (!consumed_by_waiter)
    {
      d->alarm_fired_mask |= bit;
      d->last_alarm_event[alarm_id] = ev;
    }

  has_batch = os_typed_watcher_cursor_begin_locked(&priv->watchers,
                                                   &cursor,
                                                   bit);
  spin_unlock_irqrestore(&priv->lock, flags);

  post_detached_waiters(wake_head);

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

      flags = spin_lock_irqsave(&priv->lock);
      if (!d->initialized)
        {
          os_typed_watcher_cursor_end_unlock(&priv->watchers,
                                             &cursor,
                                             &priv->lock,
                                             flags);
          break;
        }

      has_batch = os_typed_watcher_cursor_next_unlock(&priv->watchers,
                                                      &cursor,
                                                      &priv->lock,
                                                      flags);
    }
}

void os_rtc_backend_on_alarm(os_rtc_backend *backend, uint8_t alarm_id)
{
  if (backend == NULL || backend->owner == NULL)
    {
      return;
    }

  rtc_dispatch_alarm_event_gen(backend->owner, alarm_id, 0u);
}

/* =========================================================================
 * Backend Registration, Family Reset & Post-Boot Wall-Clock Sync
 * =========================================================================
 */

os_result os_rtc_register_device(const os_device_desc *dev,
                                 os_rtc_backend *backend)
{
  os_rtc_dev *d;
  const os_rtc_family_config_t *fcfg;
  const os_rtc_backend_ops *ops;
  const os_rtc_info *bi;
  rtc_sync_priv *priv;
  os_result res;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_RTC || backend == NULL || backend->ops == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  ops = backend->ops;
  bi = &backend->info;

  if (ops->get_time == NULL || ops->set_time == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if ((bi->caps & ~RTC_KNOWN_CAPS) != 0u)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (bi->min_year < RTC_MIN_YEAR || bi->max_year > RTC_MAX_YEAR ||
      bi->min_year > bi->max_year)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if ((bi->caps & OS_RTC_CAP_ALARM) != 0u)
    {
      if (bi->alarm_count == 0u || bi->alarm_count > OS_RTC_MAX_ALARMS ||
          ops->set_alarm == NULL || ops->cancel_alarm == NULL)
        {
          return rtc_res(OS_INVALID_ARGUMENT);
        }
    }
  else if (bi->alarm_count != 0u)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if ((bi->caps & OS_RTC_CAP_BACKUP_REG) != 0u)
    {
      if (bi->backup_reg_count == 0u ||
          ops->backup_read == NULL || ops->backup_write == NULL)
        {
          return rtc_res(OS_INVALID_ARGUMENT);
        }
    }
  else if (bi->backup_reg_count != 0u)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if ((bi->caps & OS_RTC_CAP_CALIBRATION) != 0u)
    {
      if (bi->min_calib_ppb > 0 || bi->max_calib_ppb < 0 ||
          bi->min_calib_ppb > bi->max_calib_ppb ||
          ops->set_calibration_ppb == NULL ||
          ops->get_calibration_ppb == NULL)
        {
          return rtc_res(OS_INVALID_ARGUMENT);
        }
    }
  else if (bi->min_calib_ppb != 0 || bi->max_calib_ppb != 0)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  d = (os_rtc_dev *)(uintptr_t)dev->runtime;
  if (backend->owner != NULL)
    {
      return rtc_res(OS_BUSY);
    }

  if (d->registered || (d->initialized && d->open_count > 0u))
    {
      return rtc_res(OS_BUSY);
    }

  fcfg = (const os_rtc_family_config_t *)(uintptr_t)dev->family_config;

  memset(d, 0, sizeof(*d));
  priv = dev_priv(d);
  spin_lock_init(&priv->lock);

  res = os_typed_pi_lock_init(&priv->lifecycle_lock);
  if (res.code != OS_OK)
    {
      return rtc_res(res.code);
    }

  res = os_typed_pi_lock_init(&priv->hw_lock);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      return rtc_res(res.code);
    }

  os_typed_watcher_list_init(&priv->watchers);
  priv->waiters_head = NULL;

  d->dev = dev;
  d->hw = backend;
  d->config = *fcfg;
  d->info = *bi;
  d->info.sync_wall_clock = fcfg->sync_wall_clock;
  d->info.reserved = 0u;
  d->calendar_valid = backend->initial_calendar_valid;
  d->clock_fallback_active = backend->clock_fallback_active;
  d->initialized = true;

  res = os_typed_reg_add(&g_rtc_registry, &priv->reg_node);
  if (res.code != OS_OK)
    {
      os_typed_watcher_list_destroy(&priv->watchers);
      os_typed_pi_lock_destroy(&priv->hw_lock);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      d->initialized = false;
      d->hw = NULL;
      return rtc_res(res.code);
    }

  d->registered = true;
  backend->owner = d;
  return OS_RESULT_OK;
}

void os_rtc_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_rtc_registry);
  irqstate_t rflags = spin_lock_irqsave(&g_rtc_registry.lock);

  g_rtc_next_session_id = 0u;
  g_rtc_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_rtc_registry.lock, rflags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_rtc_dev *d = dev_from_reg_node(cur);
      rtc_sync_priv *priv = dev_priv(d);

      cur->next = NULL;
      cur->slot = 0u;

      if (d->initialized)
        {
          os_rtc_backend *hw = d->hw;
          uint32_t armed_mask;
          uint8_t alarm_count;
          uint8_t id;
          rtc_alarm_waiter *wake_head;
          os_rtc_session *sessions;
          os_rtc_session *s;
          os_typed_watcher_cursor cursor;
          bool has_batch;
          bool lc_locked;
          bool hw_locked;
          irqstate_t flags;

          /* Step 1: Abort all active sessions and wake alarm waiters BEFORE
           * taking lifecycle_lock so any concurrent close() finishes cleanly.
           */
          flags = spin_lock_irqsave(&priv->lock);
          for (s = d->sessions_head; s != NULL; s = s->next)
            {
              s->closing = true;
              s->abort_seq++;
            }
          wake_head = detach_session_waiters_locked(priv, NULL);
          spin_unlock_irqrestore(&priv->lock, flags);

          post_detached_waiters(wake_head);

          /* Step 2: Serialize against open/close via lifecycle_lock and block
           * any further opens, then wait for all session active_ops to drain.
           */
          lc_locked =
            os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_RTC).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          d->initialized = false;
          d->registered = false;
          for (s = d->sessions_head; s != NULL; s = s->next)
            {
              s->closing = true;
              s->abort_seq++;
            }
          wake_head = detach_session_waiters_locked(priv, NULL);
          spin_unlock_irqrestore(&priv->lock, flags);

          post_detached_waiters(wake_head);

          for (;;)
            {
              os_rtc_session *busy_s = NULL;
              rtc_close_waiter cw;
              bool cw_inited = false;
              bool armed_cw = false;

              flags = spin_lock_irqsave(&priv->lock);
              for (s = d->sessions_head; s != NULL; s = s->next)
                {
                  if (s->active_ops > 0u)
                    {
                      busy_s = s;
                      break;
                    }
                }
              spin_unlock_irqrestore(&priv->lock, flags);

              if (busy_s == NULL)
                {
                  break;
                }

              memset(&cw, 0, sizeof(cw));
              if (nxsem_init(&cw.sem, 0, 0) == 0)
                {
                  (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
                  cw_inited = true;
                }

              flags = spin_lock_irqsave(&priv->lock);
              if (cw_inited && busy_s->active_ops > 0u &&
                  busy_s->close_waiter == NULL)
                {
                  busy_s->close_waiter = &cw;
                  armed_cw = true;
                }
              spin_unlock_irqrestore(&priv->lock, flags);

              if (armed_cw)
                {
                  (void)os_typed_sem_wait_deadline(&cw.sem,
                                                   OS_DEADLINE_INFINITE,
                                                   OS_DOMAIN_RTC);
                }
              else
                {
                  os_typed_sleep_us(1000u);
                }

              if (cw_inited)
                {
                  (void)nxsem_destroy(&cw.sem);
                }
            }

          /* Step 3: Serialize against hw_lock, drain all watchers strictly
           * BEFORE clearing owner_id, and detach all sessions.
           */
          hw_locked =
            os_typed_pi_lock_acquire(&priv->hw_lock,
                                     OS_DEADLINE_INFINITE,
                                     OS_DOMAIN_RTC).code == OS_OK;

          flags = spin_lock_irqsave(&priv->lock);
          armed_mask = d->alarm_armed_mask;
          alarm_count = d->info.alarm_count;
          d->alarm_armed_mask = 0u;
          d->alarm_fired_mask = 0u;
          has_batch = os_typed_watcher_cursor_begin_locked(&priv->watchers,
                                                           &cursor,
                                                           OS_RTC_EV_ALL_ALARMS);
          while (has_batch)
            {
              os_rtc_watcher *batch[OS_TYPED_WATCHER_BATCH];
              uint32_t count = cursor.count;
              uint32_t i;

              for (i = 0u; i < count; i++)
                {
                  batch[i] =
                    OS_CONTAINER_OF(cursor.batch[i], os_rtc_watcher, node);
                  (void)os_typed_watcher_list_detach_locked(&priv->watchers,
                                                            cursor.batch[i]);
                }

              has_batch = os_typed_watcher_cursor_next_unlock(&priv->watchers,
                                                              &cursor,
                                                              &priv->lock,
                                                              flags);
              flags = spin_lock_irqsave(&priv->lock);
              for (i = 0u; i < count; i++)
                {
                  os_typed_watcher_list_drain_node_locked(&priv->watchers,
                                                          &batch[i]->node,
                                                          &priv->lock,
                                                          &flags);
                  batch[i]->owner_id = 0u;
                }
            }

          os_typed_watcher_list_drain_all_locked(&priv->watchers,
                                                 &priv->lock,
                                                 &flags);
          sessions = d->sessions_head;
          d->sessions_head = NULL;
          d->open_count = 0u;
          spin_unlock_irqrestore(&priv->lock, flags);

          if (hw != NULL)
            {
              if (hw->ops != NULL && hw->ops->cancel_alarm != NULL &&
                  armed_mask != 0u)
                {
                  for (id = 0u; id < alarm_count && id < OS_RTC_MAX_ALARMS; id++)
                    {
                      if ((armed_mask & OS_RTC_EV_ALARM(id)) != 0u)
                        {
                          (void)hw->ops->cancel_alarm(hw, id, OS_DEADLINE_MS(50));
                        }
                    }
                }
              hw->owner = NULL;
            }

          if (hw_locked)
            {
              os_typed_pi_lock_release(&priv->hw_lock);
            }
          if (lc_locked)
            {
              os_typed_pi_lock_release(&priv->lifecycle_lock);
            }

          while (sessions != NULL)
            {
              os_rtc_session *s_next = sessions->next;
              os_typed_free(sessions);
              sessions = s_next;
            }

          os_typed_watcher_list_destroy(&priv->watchers);
          os_typed_pi_lock_destroy(&priv->hw_lock);
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          priv->waiters_head = NULL;
          d->hw = NULL;
        }

      cur = next;
    }
}

void os_rtc_post_boot(void)
{
  const os_device_desc *chosen_dev = NULL;
  uint16_t best_slot = UINT16_MAX;
  uint32_t sync_sources = 0u;
  irqstate_t list_flags;
  os_typed_reg_node *node;

  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  node = g_rtc_registry.head;
  while (node != NULL)
    {
      os_rtc_dev *d = dev_from_reg_node(node);
      if (d->initialized && d->registered && d->config.sync_wall_clock &&
          d->dev != NULL)
        {
          rtc_sync_priv *priv = dev_priv(d);
          irqstate_t flags = spin_lock_irqsave(&priv->lock);
          bool valid = d->calendar_valid;
          spin_unlock_irqrestore(&priv->lock, flags);

          sync_sources++;
          if (valid && node->slot <= best_slot)
            {
              best_slot = node->slot;
              chosen_dev = d->dev;
            }
        }
      node = node->next;
    }
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

#ifdef __NuttX__
  if (sync_sources > 1u)
    {
      syslog(LOG_WARNING,
             "os_rtc: DTB declares %u sync_wall_clock RTCs; using first valid source\n",
             (unsigned int)sync_sources);
    }
#else
  (void)sync_sources;
#endif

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
        os_rtc_wallclock_apply(unix_sec, subsec_ns);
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
  os_rtc_session *session;
  uint16_t session_id;
  uint16_t gen;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RTC_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_RTC)
    {
      return rtc_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return rtc_res(OS_UNAVAILABLE);
    }

  d = (os_rtc_dev *)(uintptr_t)dev->runtime;
  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      return rtc_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (!d->initialized || !d->registered || d->hw == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rtc_res(OS_UNAVAILABLE);
    }

  session = (os_rtc_session *)os_typed_zalloc(sizeof(*session));
  if (session == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rtc_res(OS_NO_MEMORY);
    }

  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  do
    {
      session_id = g_rtc_next_session_id++;
      g_rtc_next_session_gen = os_handle_next_gen(g_rtc_next_session_gen);
      gen = g_rtc_next_session_gen;
    }
  while (find_session_locked(session_id, gen, NULL) != NULL);

  session->session_id = session_id;
  session->generation = gen;
  session->open = true;
  session->next = d->sessions_head;
  d->sessions_head = session;
  d->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = os_handle_pack(session_id, gen);
  return OS_RESULT_OK;
}

os_result os_rtc_open(const os_rtc_alias *alias, os_rtc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RTC_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_RTC, &dev);
  if (res.code != OS_OK)
    {
      return rtc_res(res.code);
    }

  return os_rtc_open_device(dev, out);
}

os_result os_rtc_open_path(const char *path, os_rtc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_RTC_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_RTC, &dev);
  if (res.code != OS_OK)
    {
      return rtc_res(res.code);
    }

  return os_rtc_open_device(dev, out);
}

os_result os_rtc_abort(os_rtc rtc)
{
  uint16_t session_id = 0u;
  uint16_t gen = 0u;
  os_rtc_dev *d = NULL;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  rtc_alarm_waiter *wake_head;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(rtc.v, &session_id, &gen))
    {
      return rtc_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  session = find_session_locked(session_id, gen, &d);
  if (session == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      return rtc_res(OS_NOT_FOUND);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing || session->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      return rtc_res(OS_NOT_FOUND);
    }

  session->abort_seq++;
  wake_head = detach_session_waiters_locked(priv, session);
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

  post_detached_waiters(wake_head);
  return OS_RESULT_OK;
}

os_result os_rtc_close(os_rtc rtc, os_deadline deadline)
{
  uint16_t session_id = 0u;
  uint16_t gen = 0u;
  os_rtc_dev *d = NULL;
  os_rtc_session *session = NULL;
  os_rtc_session **pp;
  rtc_sync_priv *priv;
  rtc_alarm_waiter *wake_head = NULL;
  rtc_close_waiter cw;
  bool need_wait = false;
  bool cw_inited = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return rtc_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(rtc.v, &session_id, &gen))
    {
      return rtc_res(OS_NOT_FOUND);
    }

  /* Step 1: Locate owning static os_rtc_dev without holding registry lock
   * across lifecycle_lock (enforces lifecycle_lock < g_rtc_registry.lock).
   */
  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  session = find_session_locked(session_id, gen, &d);
  if (session == NULL || d == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      return rtc_res(OS_NOT_FOUND);
    }
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Pre-initialize close waiter semaphore before taking spinlocks */
  memset(&cw, 0, sizeof(cw));
  if (nxsem_init(&cw.sem, 0, 0) == 0)
    {
      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
      cw_inited = true;
    }

  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  session = find_session_locked(session_id, gen, NULL);
  if (session == NULL || !d->initialized)
    {
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rtc_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing || session->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rtc_res(OS_NOT_FOUND);
    }

  if (session->watcher_count > 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
        }
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rtc_res(OS_BUSY);
    }

  need_wait = (session->active_ops > 0u);
  if (need_wait && !cw_inited)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return rtc_res(OS_NO_MEMORY);
    }

  session->closing = true;
  session->close_in_progress = true;
  session->abort_seq++;
  wake_head = detach_session_waiters_locked(priv, session);
  if (need_wait)
    {
      session->close_waiter = &cw;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

  post_detached_waiters(wake_head);

  if (need_wait)
    {
      os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                  deadline,
                                                  OS_DOMAIN_RTC);
      bool rollback = false;
      bool drain_sem = false;

      flags = spin_lock_irqsave(&priv->lock);
      if (!cw.poster_claiming)
        {
          if (session->close_waiter == &cw)
            {
              session->close_waiter = NULL;
            }
          if (session->active_ops > 0u)
            {
              session->closing = false;
              session->close_in_progress = false;
              rollback = true;
            }
        }
      else if (wres.code != OS_OK)
        {
          drain_sem = true;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (drain_sem)
        {
          (void)nxsem_wait_uninterruptible(&cw.sem);
        }

      if (cw_inited)
        {
          (void)nxsem_destroy(&cw.sem);
          cw_inited = false;
        }

      if (rollback)
        {
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return wres.code != OS_OK ? wres : rtc_res(OS_TIMEOUT);
        }
    }
  else if (cw_inited)
    {
      (void)nxsem_destroy(&cw.sem);
      cw_inited = false;
    }

  list_flags = spin_lock_irqsave(&g_rtc_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  pp = &d->sessions_head;
  while (*pp != NULL)
    {
      if (*pp == session)
        {
          *pp = session->next;
          session->next = NULL;
          break;
        }
      pp = &(*pp)->next;
    }
  session->open = false;
  session->closing = false;
  session->close_in_progress = false;
  if (d->open_count > 0u)
    {
      d->open_count--;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_rtc_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  os_typed_free(session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Metadata & State Snapshots (ISR-Safe)
 * =========================================================================
 */

os_result os_rtc_get_info(os_rtc rtc, os_rtc_info *out)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, true, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  *out = d->info;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(d, session);
  return OS_RESULT_OK;
}

os_result os_rtc_get_state(os_rtc rtc, os_rtc_state *out)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, true, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  out->alarm_armed_mask = d->alarm_armed_mask;
  out->alarm_fired_mask = d->alarm_fired_mask;
  out->alarm_fire_count = d->alarm_fire_count;
  out->alarm_seq = d->alarm_seq;
  out->set_time_count = d->set_time_count;
  out->error_count = d->error_count;
  out->calendar_valid = d->calendar_valid;
  out->clock_fallback_active = d->clock_fallback_active;
  out->open_sessions = (d->open_count > 255u) ? 255u : (uint8_t)d->open_count;
  out->reserved = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(d, session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Calendar Time Read / Write
 * =========================================================================
 */

os_result os_rtc_get_time(os_rtc rtc, os_rtc_time *out, os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  os_rtc_time t;
  bool cal_valid;
  irqstate_t flags;
  os_result res;

  if (out == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  cal_valid = d->calendar_valid;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!cal_valid)
    {
      os_typed_pi_lock_release(&priv->hw_lock);
      release_session_op(d, session);
      return rtc_err(OS_UNAVAILABLE, OS_RTC_ERR_UNINITIALIZED);
    }

  memset(&t, 0, sizeof(t));
  res = d->hw->ops->get_time(d->hw, &t, deadline);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->hw_lock);
      release_session_op(d, session);
      return os_typed_norm_res(res, OS_DOMAIN_RTC);
    }

  os_typed_pi_lock_release(&priv->hw_lock);

  if ((d->info.caps & OS_RTC_CAP_SUBSECOND) == 0u)
    {
      t.subsec_ns = 0u;
    }

  if (!os_rtc_time_is_valid(&t))
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_err(OS_IO_ERROR, OS_RTC_ERR_INVALID_TIME);
    }

  t.weekday = os_rtc_weekday(t.year, t.month, t.day);
  *out = t;
  release_session_op(d, session);
  return OS_RESULT_OK;
}

os_result os_rtc_set_time(os_rtc rtc,
                          const os_rtc_time *time,
                          os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  os_rtc_time norm;
  int64_t unix_sec = 0;
  bool sync_wc;
  irqstate_t flags;
  os_result res;

  if (time == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  if (!os_rtc_time_is_valid(time))
    {
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_INVALID_TIME);
    }

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (time->year < d->info.min_year || time->year > d->info.max_year)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_YEAR_RANGE);
    }

  /* Whole-second contract: derive ISO weekday and clear subsec_ns to 0 */
  norm = *time;
  norm.weekday = os_rtc_weekday(norm.year, norm.month, norm.day);
  norm.subsec_ns = 0u;
  (void)os_rtc_time_to_unix(&norm, &unix_sec, NULL);

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  res = d->hw->ops->set_time(d->hw, &norm, deadline);
  flags = spin_lock_irqsave(&priv->lock);
  if (res.code == OS_OK)
    {
      d->calendar_valid = true;
      d->set_time_count = os_typed_sat_add_u32(d->set_time_count, 1u);
    }
  else
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
  sync_wc = (res.code == OS_OK) && d->config.sync_wall_clock;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_pi_lock_release(&priv->hw_lock);

  if (sync_wc)
    {
      os_rtc_wallclock_apply(unix_sec, 0u);
    }

  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}

/* =========================================================================
 * Hardware Alarms, Lost-Wakeup-Free Waiter & Multi-Watcher APIs
 * =========================================================================
 */

os_result os_rtc_set_alarm(os_rtc rtc,
                           uint8_t alarm_id,
                           const os_rtc_alarm_config *cfg,
                           os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  os_rtc_alarm_config norm_cfg;
  int64_t target_sec = 0;
  uint32_t bit;
  uint32_t arm_gen;
  bool was_armed;
  bool already_due = false;
  irqstate_t flags;
  os_result res;

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  if (cfg == NULL || alarm_id >= d->info.alarm_count)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
    }

  norm_cfg = *cfg;

  if (cfg->mode == OS_RTC_ALARM_ONCE_AT)
    {
      if (cfg->match_mask != 0u)
        {
          release_session_op(d, session);
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }

      if (!os_rtc_time_is_valid(&cfg->time))
        {
          release_session_op(d, session);
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_INVALID_TIME);
        }

      if (cfg->time.year < d->info.min_year ||
          cfg->time.year > d->info.max_year)
        {
          release_session_op(d, session);
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_YEAR_RANGE);
        }

      if ((d->info.caps & OS_RTC_CAP_SUBSECOND) == 0u &&
          cfg->time.subsec_ns != 0u)
        {
          release_session_op(d, session);
          return rtc_res(OS_UNSUPPORTED);
        }

      norm_cfg.time.weekday = os_rtc_weekday(cfg->time.year,
                                             cfg->time.month,
                                             cfg->time.day);
      (void)os_rtc_time_to_unix(&norm_cfg.time, &target_sec, NULL);
    }
  else if (cfg->mode == OS_RTC_ALARM_MATCH)
    {
      uint32_t mm = cfg->match_mask;

      if (mm == 0u || (mm & ~RTC_KNOWN_MATCH_MASK) != 0u)
        {
          release_session_op(d, session);
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }

      if ((mm & (OS_RTC_MATCH_DAY | OS_RTC_MATCH_WEEKDAY)) ==
          (OS_RTC_MATCH_DAY | OS_RTC_MATCH_WEEKDAY))
        {
          release_session_op(d, session);
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }

      if ((mm & OS_RTC_MATCH_SUBSECOND) != 0u &&
          (d->info.caps & OS_RTC_CAP_SUBSECOND) == 0u)
        {
          release_session_op(d, session);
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
          release_session_op(d, session);
          return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
        }
    }
  else
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  if (norm_cfg.mode == OS_RTC_ALARM_ONCE_AT)
    {
      os_rtc_time now;
      int64_t now_sec = 0;
      uint32_t now_ns = 0u;
      bool cal_valid;

      flags = spin_lock_irqsave(&priv->lock);
      cal_valid = d->calendar_valid;
      spin_unlock_irqrestore(&priv->lock, flags);

      if (!cal_valid)
        {
          os_typed_pi_lock_release(&priv->hw_lock);
          release_session_op(d, session);
          return rtc_err(OS_UNAVAILABLE, OS_RTC_ERR_UNINITIALIZED);
        }

      memset(&now, 0, sizeof(now));
      res = d->hw->ops->get_time(d->hw, &now, deadline);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->hw_lock);
          release_session_op(d, session);
          return os_typed_norm_res(res, OS_DOMAIN_RTC);
        }

      if ((d->info.caps & OS_RTC_CAP_SUBSECOND) == 0u)
        {
          now.subsec_ns = 0u;
        }

      res = os_rtc_time_to_unix(&now, &now_sec, &now_ns);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->hw_lock);
          release_session_op(d, session);
          return rtc_err(OS_IO_ERROR, OS_RTC_ERR_INVALID_TIME);
        }

      if ((d->info.caps & OS_RTC_CAP_SUBSECOND) == 0u)
        {
          if (target_sec <= now_sec)
            {
              os_typed_pi_lock_release(&priv->hw_lock);
              release_session_op(d, session);
              return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_IN_PAST);
            }
        }
      else
        {
          if (target_sec < now_sec ||
              (target_sec == now_sec && norm_cfg.time.subsec_ns <= now_ns))
            {
              os_typed_pi_lock_release(&priv->hw_lock);
              release_session_op(d, session);
              return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_IN_PAST);
            }
        }
    }

  bit = OS_RTC_EV_ALARM(alarm_id);

  flags = spin_lock_irqsave(&priv->lock);
  was_armed = (d->alarm_armed_mask & bit) != 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_armed)
    {
      (void)d->hw->ops->cancel_alarm(d->hw, alarm_id, deadline);
    }

  flags = spin_lock_irqsave(&priv->lock);
  d->alarm_mode[alarm_id] = (uint8_t)norm_cfg.mode;
  d->alarm_armed_mask |= bit;
  d->alarm_fired_mask &= ~bit;
  arm_gen = ++d->alarm_gen[alarm_id];
  if (arm_gen == 0u)
    {
      arm_gen = ++d->alarm_gen[alarm_id];
    }
  d->alarm_fired_in_gen[alarm_id] = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = d->hw->ops->set_alarm(d->hw, alarm_id, &norm_cfg, deadline, &already_due);

  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->alarm_armed_mask &= ~bit;
      if (!d->alarm_fired_in_gen[alarm_id])
        {
          d->alarm_fired_mask &= ~bit;
        }
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->hw_lock);

  if (res.code == OS_OK && already_due)
    {
      rtc_dispatch_alarm_event_gen(d, alarm_id, arm_gen);
    }

  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}

os_result os_rtc_cancel_alarm(os_rtc rtc,
                              uint8_t alarm_id,
                              os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  uint32_t bit;
  irqstate_t flags;
  os_result res;

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  if (alarm_id >= d->info.alarm_count)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  res = d->hw->ops->cancel_alarm(d->hw, alarm_id, deadline);

  bit = OS_RTC_EV_ALARM(alarm_id);
  flags = spin_lock_irqsave(&priv->lock);
  if (res.code == OS_OK)
    {
      d->alarm_armed_mask &= ~bit;
      d->alarm_fired_mask &= ~bit;
      d->alarm_gen[alarm_id]++;
      if (d->alarm_gen[alarm_id] == 0u)
        {
          d->alarm_gen[alarm_id]++;
        }
    }
  else
    {
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_pi_lock_release(&priv->hw_lock);
  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}

os_result os_rtc_wait_alarm(os_rtc rtc,
                            uint32_t alarm_mask,
                            os_rtc_alarm_event *out_event,
                            os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  rtc_alarm_waiter w;
  uint32_t start_abort_seq = 0u;
  uint32_t valid_mask;
  uint32_t hit;
  irqstate_t flags;
  os_result res;
  os_result wait_res;

  res = acquire_session_op(rtc, false, &start_abort_seq, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  valid_mask = rtc_valid_alarm_mask(d);
  if (alarm_mask == 0u || (alarm_mask & ~valid_mask) != 0u)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
    }

  priv = dev_priv(d);

  /* Fast path: check already-latched alarm event */
  flags = spin_lock_irqsave(&priv->lock);
  if (session->closing || session->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_res(OS_CANCELLED);
    }

  hit = d->alarm_fired_mask & alarm_mask;
  if (hit != 0u)
    {
      uint8_t id = 0u;
      os_rtc_alarm_event ev;

      while (((hit >> id) & UINT32_C(1)) == 0u)
        {
          id++;
        }

      d->alarm_fired_mask &= ~OS_RTC_EV_ALARM(id);
      ev = d->last_alarm_event[id];
      spin_unlock_irqrestore(&priv->lock, flags);

      if (out_event != NULL)
        {
          *out_event = ev;
        }
      release_session_op(d, session);
      return OS_RESULT_OK;
    }

  if (deadline.monotonic_ns == 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_res(OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Slow path: init stack waiter sem outside spinlock, then recheck & link */
  memset(&w, 0, sizeof(w));
  if (nxsem_init(&w.sem, 0, 0) != 0)
    {
      release_session_op(d, session);
      return rtc_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
  w.session = session;
  w.alarm_mask = alarm_mask;

  flags = spin_lock_irqsave(&priv->lock);
  if (session->closing || session->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      release_session_op(d, session);
      return rtc_res(OS_CANCELLED);
    }

  hit = d->alarm_fired_mask & alarm_mask;
  if (hit != 0u)
    {
      uint8_t id = 0u;
      os_rtc_alarm_event ev;

      while (((hit >> id) & UINT32_C(1)) == 0u)
        {
          id++;
        }

      d->alarm_fired_mask &= ~OS_RTC_EV_ALARM(id);
      ev = d->last_alarm_event[id];
      spin_unlock_irqrestore(&priv->lock, flags);

      (void)nxsem_destroy(&w.sem);
      if (out_event != NULL)
        {
          *out_event = ev;
        }
      release_session_op(d, session);
      return OS_RESULT_OK;
    }

  w.linked = true;
  w.next = priv->waiters_head;
  priv->waiters_head = &w;
  spin_unlock_irqrestore(&priv->lock, flags);

  wait_res = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_RTC);

  flags = spin_lock_irqsave(&priv->lock);
  if (w.linked)
    {
      rtc_alarm_waiter **pp = &priv->waiters_head;
      while (*pp != NULL)
        {
          if (*pp == &w)
            {
              *pp = w.next;
              w.next = NULL;
              break;
            }
          pp = &(*pp)->next;
        }
      w.linked = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      release_session_op(d, session);
      return wait_res.code != OS_OK ? wait_res : rtc_res(OS_TIMEOUT);
    }

  /* Waker already detached w and either posted or is posting w.sem */
  {
    bool got_event = w.has_event;
    os_rtc_alarm_event ev = w.event;
    spin_unlock_irqrestore(&priv->lock, flags);

    if (wait_res.code != OS_OK)
      {
        /* Drain the guaranteed post before destroying stack-local w.sem */
        (void)nxsem_wait_uninterruptible(&w.sem);
      }

    (void)nxsem_destroy(&w.sem);
    release_session_op(d, session);

    if (got_event)
      {
        if (out_event != NULL)
          {
            *out_event = ev;
          }
        return OS_RESULT_OK;
      }

    return rtc_res(OS_CANCELLED);
  }
}

os_result os_rtc_add_watcher(os_rtc rtc,
                             os_rtc_watcher *watcher,
                             uint32_t alarm_mask)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  uint32_t valid_mask;
  irqstate_t flags;
  os_result res;

  if (watcher == NULL || watcher->on_alarm == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_ALARM) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  valid_mask = rtc_valid_alarm_mask(d);
  if (alarm_mask == 0u || (alarm_mask & ~valid_mask) != 0u)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_ALARM_INVALID);
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing || session->close_in_progress)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_res(OS_CANCELLED);
    }

  /* Reject duplicate / cross-device watcher reuse */
  if (watcher->owner_id != 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_res(OS_ALREADY_EXISTS);
    }

  res = os_typed_watcher_list_add_locked(&priv->watchers,
                                         &watcher->node,
                                         alarm_mask,
                                         OS_DOMAIN_RTC);
  if (res.code == OS_OK)
    {
      watcher->owner_id = rtc.v;
      session->watcher_count++;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(d, session);
  return res;
}

os_result os_rtc_remove_watcher(os_rtc rtc, os_rtc_watcher *watcher)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  bool detached;
  irqstate_t flags;
  os_result res;

  if (watcher == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = dev_priv(d);
  flags = spin_lock_irqsave(&priv->lock);
  if (watcher->owner_id != rtc.v)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_res(OS_NOT_FOUND);
    }

  detached = os_typed_watcher_list_detach_locked(&priv->watchers,
                                                 &watcher->node);
  if (!detached)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(d, session);
      return rtc_res(OS_NOT_FOUND);
    }

  os_typed_watcher_list_drain_node_locked(&priv->watchers,
                                          &watcher->node,
                                          &priv->lock,
                                          &flags);
  watcher->owner_id = 0u;
  if (session->watcher_count > 0u)
    {
      session->watcher_count--;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(d, session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Battery-Backed 32-Bit Registers
 * =========================================================================
 */

os_result os_rtc_backup_read(os_rtc rtc,
                             uint32_t index,
                             uint32_t *out_value,
                             os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out_value == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_BACKUP_REG) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  if (index >= d->info.backup_reg_count)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_BACKUP_OOB);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  res = d->hw->ops->backup_read(d->hw, index, out_value, deadline);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->hw_lock);
  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}

os_result os_rtc_backup_write(os_rtc rtc,
                              uint32_t index,
                              uint32_t value,
                              os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_BACKUP_REG) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  if (index >= d->info.backup_reg_count)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_BACKUP_OOB);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  res = d->hw->ops->backup_write(d->hw, index, value, deadline);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->hw_lock);
  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}

/* =========================================================================
 * Smooth Frequency Calibration (ppb)
 * =========================================================================
 */

os_result os_rtc_set_calibration_ppb(os_rtc rtc,
                                     int32_t ppb,
                                     os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_CALIBRATION) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  if (ppb < d->info.min_calib_ppb || ppb > d->info.max_calib_ppb)
    {
      release_session_op(d, session);
      return rtc_err(OS_INVALID_ARGUMENT, OS_RTC_ERR_CALIB_RANGE);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  res = d->hw->ops->set_calibration_ppb(d->hw, ppb, deadline);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->hw_lock);
  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}

os_result os_rtc_get_calibration_ppb(os_rtc rtc,
                                     int32_t *out_ppb,
                                     os_deadline deadline)
{
  os_rtc_dev *d;
  os_rtc_session *session;
  rtc_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (out_ppb == NULL)
    {
      return rtc_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(rtc, false, NULL, &d, &session);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((d->info.caps & OS_RTC_CAP_CALIBRATION) == 0u)
    {
      release_session_op(d, session);
      return rtc_res(OS_UNSUPPORTED);
    }

  priv = dev_priv(d);
  res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RTC);
  if (res.code != OS_OK)
    {
      release_session_op(d, session);
      return res;
    }

  res = d->hw->ops->get_calibration_ppb(d->hw, out_ppb, deadline);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      d->error_count = os_typed_sat_add_u32(d->error_count, 1u);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_pi_lock_release(&priv->hw_lock);
  release_session_op(d, session);
  return os_typed_norm_res(res, OS_DOMAIN_RTC);
}
