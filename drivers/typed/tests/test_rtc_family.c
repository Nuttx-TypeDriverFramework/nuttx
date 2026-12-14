#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/rtc.h>
#include <nuttx/typed/backend/rtc_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/rtc.h>
#include <nuttx/typed/types.h>

#include <errno.h>
#include <host_fault_inject.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          return 1; \
        } \
    } \
  while (0)

#ifdef _WIN32
typedef HANDLE test_thread_t;
typedef DWORD test_thread_ret_t;
#  define TEST_THREAD_CALL     WINAPI
#  define TEST_THREAD_RET_ZERO 0u

static bool test_thread_start(test_thread_t *t,
                              LPTHREAD_START_ROUTINE fn,
                              void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static bool test_thread_join(test_thread_t t)
{
  DWORD r = WaitForSingleObject(t, 10000u);
  CloseHandle(t);
  return r == WAIT_OBJECT_0;
}

static void test_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t test_thread_t;
typedef void *test_thread_ret_t;
#  define TEST_THREAD_CALL
#  define TEST_THREAD_RET_ZERO NULL

static bool test_thread_start(test_thread_t *t,
                              void *(*fn)(void *),
                              void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static bool test_thread_join(test_thread_t t)
{
  return pthread_join(t, NULL) == 0;
}

static void test_sleep_ms(uint32_t ms)
{
  usleep((useconds_t)ms * 1000u);
}
#endif

/* =========================================================================
 * Mock Wall-Clock Hook & Mock RTC Hardware Backend
 * =========================================================================
 */

static uint32_t g_wc_calls;
static int64_t  g_wc_last_sec;
static uint32_t g_wc_last_nsec;
static int      g_wc_ret;

static int mock_wallclock_hook(int64_t unix_sec, uint32_t nsec)
{
  g_wc_calls++;
  g_wc_last_sec = unix_sec;
  g_wc_last_nsec = nsec;
  return g_wc_ret;
}

static void reset_wallclock_hook(int ret)
{
  g_wc_calls = 0u;
  g_wc_last_sec = 0;
  g_wc_last_nsec = 0u;
  g_wc_ret = ret;
  host_set_clock_settime_hook(mock_wallclock_hook);
}

typedef struct mock_rtc_hw
{
  os_rtc_backend      base;
  spinlock_t          lock;
  os_rtc_time         now;
  uint32_t            backup[32];
  int32_t             calib_ppb;
  uint32_t            get_time_calls;
  uint32_t            set_time_calls;
  uint32_t            set_alarm_calls;
  uint32_t            cancel_alarm_calls;
  os_rtc_time         last_set_time;
  os_rtc_alarm_config last_alarm_cfg[OS_RTC_MAX_ALARMS];
  bool                alarm_armed[OS_RTC_MAX_ALARMS];
  bool                force_already_due;
  bool                fire_isr_inside_set_alarm;
  os_result           set_alarm_ret;
  os_result           get_time_ret;
  os_result           backup_ret;
  os_result           calib_ret;
  atomic_bool         hold_get_time;
  atomic_bool         in_get_time;
  atomic_bool         release_get_time;
} mock_rtc_hw;

static os_result mock_get_time(os_rtc_backend *backend,
                               os_rtc_time *out,
                               os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  irqstate_t flags;
  os_result ret;

  (void)deadline;
  atomic_store(&m->in_get_time, true);
  while (atomic_load(&m->hold_get_time) && !atomic_load(&m->release_get_time))
    {
      test_sleep_ms(1u);
    }

  flags = spin_lock_irqsave(&m->lock);
  m->get_time_calls++;
  ret = m->get_time_ret;
  if (ret.code == OS_OK)
    {
      *out = m->now;
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static os_result mock_set_time(os_rtc_backend *backend,
                               const os_rtc_time *time,
                               os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  m->set_time_calls++;
  m->last_set_time = *time;
  m->now = *time;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_set_alarm(os_rtc_backend *backend,
                                uint8_t alarm_id,
                                const os_rtc_alarm_config *cfg,
                                os_deadline deadline,
                                bool *out_already_due)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  bool fire_early;
  bool due;
  os_result ret;
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  m->set_alarm_calls++;
  ret = m->set_alarm_ret;
  fire_early = m->fire_isr_inside_set_alarm;
  due = m->force_already_due;
  if (ret.code == OS_OK)
    {
      m->last_alarm_cfg[alarm_id] = *cfg;
      m->alarm_armed[alarm_id] = !due;
    }
  spin_unlock_irqrestore(&m->lock, flags);

  if (ret.code != OS_OK)
    {
      *out_already_due = false;
      return ret;
    }

  if (fire_early)
    {
      os_rtc_backend_on_alarm(&m->base, alarm_id);
    }

  *out_already_due = due;
  return OS_RESULT_OK;
}

static os_result mock_cancel_alarm(os_rtc_backend *backend,
                                   uint8_t alarm_id,
                                   os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  m->cancel_alarm_calls++;
  m->alarm_armed[alarm_id] = false;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_backup_read(os_rtc_backend *backend,
                                  uint32_t index,
                                  uint32_t *out_value,
                                  os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  os_result ret;
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  ret = m->backup_ret;
  if (ret.code == OS_OK)
    {
      *out_value = m->backup[index];
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static os_result mock_backup_write(os_rtc_backend *backend,
                                   uint32_t index,
                                   uint32_t value,
                                   os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  os_result ret;
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  ret = m->backup_ret;
  if (ret.code == OS_OK)
    {
      m->backup[index] = value;
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static os_result mock_set_calib(os_rtc_backend *backend,
                                int32_t ppb,
                                os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  os_result ret;
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  ret = m->calib_ret;
  if (ret.code == OS_OK)
    {
      m->calib_ppb = ppb;
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static os_result mock_get_calib(os_rtc_backend *backend,
                                int32_t *out_ppb,
                                os_deadline deadline)
{
  mock_rtc_hw *m = OS_CONTAINER_OF(backend, mock_rtc_hw, base);
  os_result ret;
  irqstate_t flags;

  (void)deadline;
  flags = spin_lock_irqsave(&m->lock);
  ret = m->calib_ret;
  if (ret.code == OS_OK)
    {
      *out_ppb = m->calib_ppb;
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return ret;
}

static const os_rtc_backend_ops g_ops_full =
{
  .get_time            = mock_get_time,
  .set_time            = mock_set_time,
  .set_alarm           = mock_set_alarm,
  .cancel_alarm        = mock_cancel_alarm,
  .backup_read         = mock_backup_read,
  .backup_write        = mock_backup_write,
  .set_calibration_ppb = mock_set_calib,
  .get_calibration_ppb = mock_get_calib
};

static const os_rtc_backend_ops g_ops_minimal =
{
  .get_time = mock_get_time,
  .set_time = mock_set_time
};

typedef struct rtc_fixture
{
  os_rtc_dev             dev_storage;
  os_rtc_family_config_t fcfg;
  os_device_desc         desc;
  mock_rtc_hw            hw;
} rtc_fixture;

static void fixture_init(rtc_fixture *f,
                         const char *name,
                         bool sync_wall_clock,
                         bool initial_cal_valid,
                         bool full_caps)
{
  memset(f, 0, sizeof(*f));
  spin_lock_init(&f->hw.lock);
  f->hw.get_time_ret = OS_RESULT_OK;
  f->hw.set_alarm_ret = OS_RESULT_OK;
  f->hw.backup_ret = OS_RESULT_OK;
  f->hw.calib_ret = OS_RESULT_OK;
  atomic_store(&f->hw.hold_get_time, false);
  atomic_store(&f->hw.in_get_time, false);
  atomic_store(&f->hw.release_get_time, false);
  f->hw.base.initial_calendar_valid = initial_cal_valid;

  if (full_caps)
    {
      f->hw.base.ops = &g_ops_full;
      f->hw.base.info.caps = OS_RTC_CAP_SUBSECOND |
                             OS_RTC_CAP_ALARM |
                             OS_RTC_CAP_BACKUP_REG |
                             OS_RTC_CAP_CALIBRATION;
      f->hw.base.info.clock_source = OS_RTC_CLK_LSE;
      f->hw.base.info.clock_hz = 32768u;
      f->hw.base.info.subsec_res_ns = 3906250u;
      f->hw.base.info.min_calib_ppb = -487328;
      f->hw.base.info.max_calib_ppb = 488281;
      f->hw.base.info.min_year = 2000u;
      f->hw.base.info.max_year = 2099u;
      f->hw.base.info.alarm_count = 2u;
      f->hw.base.info.backup_reg_count = 32u;
    }
  else
    {
      f->hw.base.ops = &g_ops_minimal;
      f->hw.base.info.caps = OS_RTC_CAP_NONE;
      f->hw.base.info.clock_source = OS_RTC_CLK_EXTERNAL;
      f->hw.base.info.clock_hz = 32768u;
      f->hw.base.info.min_year = 2000u;
      f->hw.base.info.max_year = 2099u;
    }

  f->fcfg.sync_wall_clock = sync_wall_clock;

  f->desc.name = name;
  f->desc.family = OS_FAMILY_RTC;
  f->desc.state = OS_DEVICE_STATE_READY;
  f->desc.family_config = (uint8_t *)&f->fcfg;
  f->desc.runtime = (uint8_t *)&f->dev_storage;
}

/* =========================================================================
 * Test 1: Pure-C Calendar & Y2038-Proof Epoch Math
 * =========================================================================
 */

static int test_calendar_math(void)
{
  os_rtc_time t;
  os_rtc_time rt;
  int64_t sec = 0;
  uint32_t nsec = 0u;
  os_result res;

  /* Leap years */
  TEST_CHECK(os_rtc_is_leap_year(2000u));
  TEST_CHECK(os_rtc_is_leap_year(2024u));
  TEST_CHECK(os_rtc_is_leap_year(2400u));
  TEST_CHECK(!os_rtc_is_leap_year(1900u));
  TEST_CHECK(!os_rtc_is_leap_year(2100u));
  TEST_CHECK(!os_rtc_is_leap_year(2025u));

  /* days_in_month */
  TEST_CHECK(os_rtc_days_in_month(2024u, 2u) == 29u);
  TEST_CHECK(os_rtc_days_in_month(2025u, 2u) == 28u);
  TEST_CHECK(os_rtc_days_in_month(2100u, 2u) == 28u);
  TEST_CHECK(os_rtc_days_in_month(2000u, 2u) == 29u);
  TEST_CHECK(os_rtc_days_in_month(1969u, 12u) == 0u);
  TEST_CHECK(os_rtc_days_in_month(10000u, 1u) == 0u);
  TEST_CHECK(os_rtc_days_in_month(2024u, 0u) == 0u);
  TEST_CHECK(os_rtc_days_in_month(2024u, 13u) == 0u);

  /* ISO-8601 weekday (1=Mon .. 7=Sun; 0 on invalid) */
  TEST_CHECK(os_rtc_weekday(1970u, 1u, 1u) == 4u); /* Thursday */
  TEST_CHECK(os_rtc_weekday(1970u, 1u, 4u) == 7u); /* Sunday */
  TEST_CHECK(os_rtc_weekday(1970u, 1u, 5u) == 1u); /* Monday */
  TEST_CHECK(os_rtc_weekday(2000u, 1u, 1u) == 6u); /* Saturday */
  TEST_CHECK(os_rtc_weekday(2024u, 2u, 29u) == 4u); /* Thursday */
  TEST_CHECK(os_rtc_weekday(2038u, 1u, 19u) == 2u); /* Tuesday */
  TEST_CHECK(os_rtc_weekday(2025u, 2u, 29u) == 0u);
  TEST_CHECK(os_rtc_weekday(2100u, 2u, 29u) == 0u);

  /* Epoch 0 */
  memset(&t, 0, sizeof(t));
  t.year = 1970u;
  t.month = 1u;
  t.day = 1u;
  TEST_CHECK(os_rtc_time_to_unix(&t, &sec, NULL).code == OS_OK);
  TEST_CHECK(sec == 0);
  TEST_CHECK(os_rtc_unix_to_time(0, 123456789u, &rt).code == OS_OK);
  TEST_CHECK(rt.year == 1970u && rt.month == 1u && rt.day == 1u &&
             rt.hour == 0u && rt.minute == 0u && rt.second == 0u &&
             rt.weekday == 4u && rt.subsec_ns == 123456789u);

  /* Y2038 rollover boundary */
  TEST_CHECK(os_rtc_unix_to_time(INT64_C(2147483647), 0u, &rt).code == OS_OK);
  TEST_CHECK(rt.year == 2038u && rt.month == 1u && rt.day == 19u &&
             rt.hour == 3u && rt.minute == 14u && rt.second == 7u &&
             rt.weekday == 2u);
  TEST_CHECK(os_rtc_unix_to_time(INT64_C(2147483648), 500000000u, &rt).code == OS_OK);
  TEST_CHECK(rt.year == 2038u && rt.month == 1u && rt.day == 19u &&
             rt.hour == 3u && rt.minute == 14u && rt.second == 8u &&
             rt.subsec_ns == 500000000u);
  TEST_CHECK(os_rtc_time_to_unix(&rt, &sec, &nsec).code == OS_OK);
  TEST_CHECK(sec == INT64_C(2147483648) && nsec == 500000000u);

  /* Max year 9999-12-31T23:59:59Z */
  TEST_CHECK(os_rtc_unix_to_time(INT64_C(253402300799), 999999999u, &rt).code == OS_OK);
  TEST_CHECK(rt.year == 9999u && rt.month == 12u && rt.day == 31u &&
             rt.hour == 23u && rt.minute == 59u && rt.second == 59u &&
             rt.weekday == 5u && rt.subsec_ns == 999999999u);
  TEST_CHECK(os_rtc_time_to_unix(&rt, &sec, &nsec).code == OS_OK);
  TEST_CHECK(sec == INT64_C(253402300799) && nsec == 999999999u);

  /* Invalid bounds */
  res = os_rtc_unix_to_time(-1, 0u, &rt);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_INVALID_TIME);
  res = os_rtc_unix_to_time(INT64_C(253402300800), 0u, &rt);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_INVALID_TIME);
  res = os_rtc_unix_to_time(0, 1000000000u, &rt);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_INVALID_TIME);
  TEST_CHECK(os_rtc_unix_to_time(0, 0u, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rtc_time_to_unix(NULL, &sec, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rtc_time_to_unix(&rt, NULL, NULL).code == OS_INVALID_ARGUMENT);

  t = rt;
  t.weekday = 8u;
  TEST_CHECK(!os_rtc_time_is_valid(&t));
  t = rt;
  t.subsec_ns = 1000000000u;
  TEST_CHECK(!os_rtc_time_is_valid(&t));
  res = os_rtc_time_to_unix(&t, &sec, NULL);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_INVALID_TIME);

  return 0;
}

/* =========================================================================
 * Test 2: Fail-Closed Uninitialized, Caps, Ranges, Re-register & ISR Guard
 * =========================================================================
 */

static int test_uninit_caps_and_bounds(void)
{
  rtc_fixture f;
  rtc_fixture f_min;
  os_rtc h = OS_RTC_INVALID;
  os_rtc h2 = OS_RTC_INVALID;
  os_rtc h_min = OS_RTC_INVALID;
  os_rtc_info info;
  os_rtc_state st;
  os_rtc_time t;
  os_rtc_alarm_config acfg;
  uint32_t bval = 0u;
  int32_t ppb = 0;
  os_result res;

  os_rtc_family_reset();
  reset_wallclock_hook(0);

  fixture_init(&f, "rtc0", true, false, true);
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);

  /* Unified register_or_update contract (rtc.md §3.2):
   * idle re-registration succeeds atomically; cross-device reuse & active
   * session re-registration return OS_BUSY.
   */
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  fixture_init(&f_min, "rtc_other", false, true, false);
  TEST_CHECK(os_rtc_register_device(&f_min.desc, &f.hw.base).code == OS_BUSY);

  /* Multi-session open + active-session re-register rejection */
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);
  TEST_CHECK(os_rtc_register_device(&f.desc, &f_min.hw.base).code == OS_BUSY);
  TEST_CHECK(f_min.hw.base.owner == NULL);
  TEST_CHECK(os_rtc_open_device(&f.desc, &h2).code == OS_OK);
  TEST_CHECK(h.v != h2.v);

  TEST_CHECK(os_rtc_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.sync_wall_clock && info.alarm_count == 2u &&
             info.backup_reg_count == 32u);

  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(!st.calendar_valid && st.open_sessions == 2u);

  /* Fail-closed while !calendar_valid */
  res = os_rtc_get_time(h, &t, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_UNAVAILABLE &&
             os_rtc_result_detail(res) == OS_RTC_ERR_UNINITIALIZED);

  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_ONCE_AT;
  acfg.time.year = 2026u;
  acfg.time.month = 12u;
  acfg.time.day = 7u;
  acfg.time.hour = 10u;
  res = os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_UNAVAILABLE &&
             os_rtc_result_detail(res) == OS_RTC_ERR_UNINITIALIZED);

  /* Backup, calibration & MATCH alarm still work while !calendar_valid */
  TEST_CHECK(os_rtc_backup_write(h, 31u, 0xCAFEBABEu, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_backup_read(h, 31u, &bval, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(bval == 0xCAFEBABEu);
  res = os_rtc_backup_read(h, 32u, &bval, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_BACKUP_OOB);

  TEST_CHECK(os_rtc_set_calibration_ppb(h, -12345, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_get_calibration_ppb(h, &ppb, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(ppb == -12345);
  res = os_rtc_set_calibration_ppb(h, 500000, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_CALIB_RANGE);

  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_MATCH;
  acfg.match_mask = OS_RTC_MATCH_SECOND;
  acfg.time.second = 30u;
  TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_cancel_alarm(h, 0u, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Year range rejection */
  memset(&t, 0, sizeof(t));
  t.year = 1999u;
  t.month = 12u;
  t.day = 31u;
  res = os_rtc_set_time(h, &t, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_YEAR_RANGE);

  /* set_time clears subsec_ns to 0, derives weekday, sets calendar_valid,
   * and non-fatal wallclock failure does NOT break OS_OK.
   */
  reset_wallclock_hook(-1);
  memset(&t, 0, sizeof(t));
  t.year = 2026u;
  t.month = 12u;
  t.day = 7u;
  t.hour = 8u;
  t.minute = 30u;
  t.second = 15u;
  t.weekday = 0u;
  t.subsec_ns = 750000000u;
  TEST_CHECK(os_rtc_set_time(h, &t, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(f.hw.last_set_time.subsec_ns == 0u);
  TEST_CHECK(f.hw.last_set_time.weekday == 1u); /* 2026-12-07 is Monday */
  TEST_CHECK(g_wc_calls == 1u && g_wc_last_nsec == 0u);

  TEST_CHECK(os_rtc_get_time(h2, &t, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(t.year == 2026u && t.weekday == 1u);

  /* ONCE_AT in past rejected */
  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_ONCE_AT;
  acfg.time = t;
  res = os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_ALARM_IN_PAST);

  /* MATCH mutual exclusion DAY | WEEKDAY */
  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_MATCH;
  acfg.match_mask = OS_RTC_MATCH_DAY | OS_RTC_MATCH_WEEKDAY;
  acfg.time.day = 1u;
  acfg.time.weekday = 1u;
  res = os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_rtc_result_detail(res) == OS_RTC_ERR_ALARM_INVALID);

  /* ISR context guard */
  g_host_in_isr = true;
  TEST_CHECK(os_rtc_get_info(h, &info).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(os_rtc_abort(h).code == OS_OK);
  TEST_CHECK(os_rtc_get_time(h, &t, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_rtc_set_time(h, &t, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_rtc_backup_read(h, 0u, &bval, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Minimal backend (no alarm/backup/calib/subsec) returns OS_UNSUPPORTED */
  fixture_init(&f_min, "rtc_min", false, true, false);
  f_min.hw.now = t;
  TEST_CHECK(os_rtc_register_device(&f_min.desc, &f_min.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f_min.desc, &h_min).code == OS_OK);
  TEST_CHECK(os_rtc_backup_read(h_min, 0u, &bval, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_rtc_set_calibration_ppb(h_min, 0, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_rtc_cancel_alarm(h_min, 0u, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);

  TEST_CHECK(os_rtc_close(h_min, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  /* Double close rejected */
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);

  os_rtc_family_reset();
  return 0;
}

/* =========================================================================
 * Test 3: Alarm Generation Anti-Double-Fire, Watchers & Owner Guard
 * =========================================================================
 */

typedef struct test_watcher_ctx
{
  os_rtc_watcher     watcher;
  uint32_t           hits;
  os_rtc_alarm_event last_ev;
} test_watcher_ctx;

static void test_on_alarm(os_rtc_watcher *self, const os_rtc_alarm_event *ev)
{
  test_watcher_ctx *ctx = OS_CONTAINER_OF(self, test_watcher_ctx, watcher);
  ctx->hits++;
  ctx->last_ev = *ev;
}

static int test_alarm_gen_and_watchers(void)
{
  rtc_fixture f0;
  rtc_fixture f1;
  os_rtc h0a = OS_RTC_INVALID;
  os_rtc h0b = OS_RTC_INVALID;
  os_rtc h1 = OS_RTC_INVALID;
  test_watcher_ctx wctx;
  os_rtc_alarm_config acfg;
  os_rtc_alarm_event ev;
  os_rtc_state st;

  os_rtc_family_reset();
  fixture_init(&f0, "rtc0", false, true, true);
  fixture_init(&f1, "rtc1", false, true, true);
  f0.hw.now = (os_rtc_time){ 2026u, 12u, 7u, 12u, 0u, 0u, 1u, 0u };
  f1.hw.now = f0.hw.now;

  TEST_CHECK(os_rtc_register_device(&f0.desc, &f0.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_register_device(&f1.desc, &f1.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f0.desc, &h0a).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f0.desc, &h0b).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f1.desc, &h1).code == OS_OK);

  memset(&wctx, 0, sizeof(wctx));
  wctx.watcher.on_alarm = test_on_alarm;

  TEST_CHECK(os_rtc_add_watcher(h0a, &wctx.watcher, OS_RTC_EV_ALARM_0).code == OS_OK);
  /* Duplicate add on same session and cross-device hijack must fail */
  TEST_CHECK(os_rtc_add_watcher(h0a, &wctx.watcher, OS_RTC_EV_ALARM_0).code == OS_ALREADY_EXISTS);
  TEST_CHECK(os_rtc_add_watcher(h0b, &wctx.watcher, OS_RTC_EV_ALARM_0).code == OS_ALREADY_EXISTS);
  TEST_CHECK(os_rtc_add_watcher(h1, &wctx.watcher, OS_RTC_EV_ALARM_0).code == OS_ALREADY_EXISTS);
  /* Wrong session remove must fail */
  TEST_CHECK(os_rtc_remove_watcher(h0b, &wctx.watcher).code == OS_NOT_FOUND);
  TEST_CHECK(os_rtc_remove_watcher(h1, &wctx.watcher).code == OS_NOT_FOUND);
  /* Close with active watcher must return OS_BUSY */
  TEST_CHECK(os_rtc_close(h0a, OS_DEADLINE_MS(50)).code == OS_BUSY);

  /* Early ISR + already_due simultaneously -> MUST fire exactly ONCE! */
  f0.hw.fire_isr_inside_set_alarm = true;
  f0.hw.force_already_due = true;
  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_ONCE_AT;
  acfg.time = (os_rtc_time){ 2026u, 12u, 7u, 12u, 0u, 1u, 0u, 0u };
  TEST_CHECK(os_rtc_set_alarm(h0a, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(wctx.hits == 1u);

  TEST_CHECK(os_rtc_get_state(h0a, &st).code == OS_OK);
  TEST_CHECK(st.alarm_fire_count == 1u);
  TEST_CHECK((st.alarm_armed_mask & OS_RTC_EV_ALARM_0) == 0u);
  TEST_CHECK((st.alarm_fired_mask & OS_RTC_EV_ALARM_0) != 0u);

  /* Consume latched event with out_event == NULL, then second wait times out */
  TEST_CHECK(os_rtc_wait_alarm(h0b, OS_RTC_EV_ALL_ALARMS & 0x3u,
                               NULL, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(os_rtc_wait_alarm(h0b, OS_RTC_EV_ALARM_0,
                               &ev, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  /* Re-arming an already armed alarm cancels old alarm first */
  f0.hw.fire_isr_inside_set_alarm = false;
  f0.hw.force_already_due = false;
  acfg.time.second = 5u;
  TEST_CHECK(os_rtc_set_alarm(h0a, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(f0.hw.cancel_alarm_calls == 0u);
  acfg.time.second = 10u;
  TEST_CHECK(os_rtc_set_alarm(h0a, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(f0.hw.cancel_alarm_calls == 1u);

  /* Latch both alarm 1 and alarm 0, verify wait_alarm consumes lowest bit (0) first */
  os_rtc_backend_on_alarm(&f0.hw.base, 1u);
  os_rtc_backend_on_alarm(&f0.hw.base, 0u);
  TEST_CHECK(os_rtc_wait_alarm(h0b, OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1,
                               &ev, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.alarm_id == 0u);
  TEST_CHECK(os_rtc_wait_alarm(h0b, OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1,
                               &ev, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.alarm_id == 1u);

  /* family_reset cleans watcher owner_id & active sessions without leak */
  os_rtc_family_reset();
  TEST_CHECK(wctx.watcher.owner_id == 0u);
  TEST_CHECK(f0.hw.base.owner == NULL);
  TEST_CHECK(f1.hw.base.owner == NULL);
  return 0;
}

/* =========================================================================
 * Test 4: Concurrent Waiter Timeout / Wake Race & Abort (Zero UAF / ASan)
 * =========================================================================
 */

typedef struct waiter_race_ctx
{
  rtc_fixture *f;
  os_rtc       h;
  uint32_t     ok_count;
  uint32_t     to_count;
  uint32_t     err_count;
  sem_t        started;
  volatile bool stop;
} waiter_race_ctx;

static test_thread_ret_t TEST_THREAD_CALL isr_storm_thread(void *arg)
{
  waiter_race_ctx *ctx = (waiter_race_ctx *)arg;
  (void)nxsem_post(&ctx->started);
  while (!ctx->stop)
    {
      os_rtc_backend_on_alarm(&ctx->f->hw.base, 0u);
      test_sleep_ms(1u);
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct abort_waiter_ctx
{
  os_rtc    h;
  sem_t     ready;
  os_result res;
} abort_waiter_ctx;

static test_thread_ret_t TEST_THREAD_CALL abort_waiter_thread(void *arg)
{
  abort_waiter_ctx *ctx = (abort_waiter_ctx *)arg;
  os_rtc_alarm_event ev;
  (void)nxsem_post(&ctx->ready);
  ctx->res = os_rtc_wait_alarm(ctx->h, OS_RTC_EV_ALARM_0, &ev, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static int test_waiter_concurrency_and_abort(void)
{
  rtc_fixture f;
  os_rtc h = OS_RTC_INVALID;
  waiter_race_ctx rctx;
  abort_waiter_ctx actx;
  test_thread_t th;
  uint32_t i;

  os_rtc_family_reset();
  fixture_init(&f, "rtc0", false, true, true);
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);

  /* Stress timeout vs concurrent wake on stack-allocated rtc_alarm_waiter */
  memset(&rctx, 0, sizeof(rctx));
  rctx.f = &f;
  rctx.h = h;
  TEST_CHECK(nxsem_init(&rctx.started, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, isr_storm_thread, &rctx));
  (void)nxsem_wait_uninterruptible(&rctx.started);

  for (i = 0u; i < 60u; i++)
    {
      os_rtc_alarm_event ev;
      os_result r = os_rtc_wait_alarm(h, OS_RTC_EV_ALARM_0, &ev, OS_DEADLINE_MS(1));
      if (r.code == OS_OK)
        {
          TEST_CHECK(ev.alarm_id == 0u);
          rctx.ok_count++;
        }
      else if (r.code == OS_TIMEOUT)
        {
          rctx.to_count++;
        }
      else
        {
          rctx.err_count++;
        }
    }

  rctx.stop = true;
  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&rctx.started);
  TEST_CHECK(rctx.err_count == 0u && rctx.ok_count > 0u);

  /* Drain any final latched bit */
  (void)os_rtc_wait_alarm(h, OS_RTC_EV_ALARM_0, NULL, OS_DEADLINE_IMMEDIATE);

  /* os_rtc_abort wakes blocked wait_alarm with OS_CANCELLED */
  memset(&actx, 0, sizeof(actx));
  actx.h = h;
  TEST_CHECK(nxsem_init(&actx.ready, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, abort_waiter_thread, &actx));
  (void)nxsem_wait_uninterruptible(&actx.ready);
  test_sleep_ms(15u);
  TEST_CHECK(os_rtc_abort(h).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&actx.ready);
  TEST_CHECK(actx.res.code == OS_CANCELLED);

  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_rtc_family_reset();
  return 0;
}

/* =========================================================================
 * Test 5: Post-Boot Wall-Clock Sync (Uninitialized Skip & Multi-Source)
 * =========================================================================
 */

static int test_post_boot_wallclock(void)
{
  rtc_fixture f_uninit;
  rtc_fixture f_valid1;
  rtc_fixture f_valid2;
  int64_t expected_sec = 0;

  os_rtc_family_reset();
  reset_wallclock_hook(0);

  /* Case A: only uninitialized RTC with sync_wall_clock -> must skip */
  fixture_init(&f_uninit, "rtc_uninit", true, false, true);
  TEST_CHECK(os_rtc_register_device(&f_uninit.desc, &f_uninit.hw.base).code == OS_OK);
  os_rtc_post_boot();
  TEST_CHECK(g_wc_calls == 0u);

  /* Case B: multiple sync_wall_clock devices -> deterministic first registered valid */
  fixture_init(&f_valid1, "rtc_first", true, true, true);
  f_valid1.hw.now = (os_rtc_time){ 2026u, 12u, 7u, 14u, 0u, 0u, 1u, 250000000u };
  fixture_init(&f_valid2, "rtc_second", true, true, true);
  f_valid2.hw.now = (os_rtc_time){ 2030u, 1u, 1u, 0u, 0u, 0u, 2u, 0u };

  TEST_CHECK(os_rtc_register_device(&f_valid1.desc, &f_valid1.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_register_device(&f_valid2.desc, &f_valid2.hw.base).code == OS_OK);

  TEST_CHECK(os_rtc_time_to_unix(&f_valid1.hw.now, &expected_sec, NULL).code == OS_OK);
  os_rtc_post_boot();
  TEST_CHECK(g_wc_calls == 1u);
  TEST_CHECK(g_wc_last_sec == expected_sec);
  TEST_CHECK(g_wc_last_nsec == 250000000u);

  os_rtc_family_reset();
  host_set_clock_settime_hook(NULL);
  return 0;
}

/* =========================================================================
 * Test 6: Wave 2A [T-W2-RTC-1] close() Never Holds lifecycle_lock in Phase 2
 * =========================================================================
 */

typedef struct rtc_slow_op_ctx
{
  os_rtc      h;
  bool        do_close;
  atomic_bool started;
  atomic_bool done;
  os_result   res;
} rtc_slow_op_ctx;

static test_thread_ret_t TEST_THREAD_CALL rtc_slow_op_worker(void *arg)
{
  rtc_slow_op_ctx *ctx = (rtc_slow_op_ctx *)arg;
  atomic_store(&ctx->started, true);
  if (ctx->do_close)
    {
      ctx->res = os_rtc_close(ctx->h, OS_DEADLINE_MS(5000));
    }
  else
    {
      os_rtc_time t;
      memset(&t, 0, sizeof(t));
      ctx->res = os_rtc_get_time(ctx->h, &t, OS_DEADLINE_MS(5000));
    }
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rtc_reset_fault_ctx
{
  int         inject_err;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  atomic_bool done;
} rtc_reset_fault_ctx;

static test_thread_ret_t TEST_THREAD_CALL rtc_reset_fault_worker(void *arg)
{
  rtc_reset_fault_ctx *ctx = (rtc_reset_fault_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(ctx->inject_err, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  os_rtc_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_wave2a_close_no_lifecycle_starvation(void)
{
  rtc_fixture f;
  os_rtc ha = OS_RTC_INVALID;
  os_rtc hb = OS_RTC_INVALID;
  os_rtc_state st;
  rtc_slow_op_ctx gctx;
  rtc_slow_op_ctx cctx;
  rtc_reset_fault_ctx rctx;
  test_thread_t tg;
  test_thread_t tc;
  test_thread_t tr;
  uint32_t tries;

  os_rtc_family_reset();
  fixture_init(&f, "rtc0", false, true, true);
  f.hw.now = (os_rtc_time){ 2026u, 12u, 8u, 10u, 0u, 0u, 2u, 0u };
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f.desc, &ha).code == OS_OK);

  atomic_store(&f.hw.hold_get_time, true);
  atomic_store(&f.hw.in_get_time, false);
  atomic_store(&f.hw.release_get_time, false);

  memset(&gctx, 0, sizeof(gctx));
  gctx.h = ha;
  TEST_CHECK(test_thread_start(&tg, rtc_slow_op_worker, &gctx));
  while (!atomic_load(&f.hw.in_get_time))
    {
      test_sleep_ms(1u);
    }

  memset(&cctx, 0, sizeof(cctx));
  cctx.h = ha;
  cctx.do_close = true;
  TEST_CHECK(test_thread_start(&tc, rtc_slow_op_worker, &cctx));
  for (tries = 0u; tries < 200u; tries++)
    {
      if (os_rtc_get_state(ha, &st).code == OS_NOT_FOUND)
        {
          break;
        }
      test_sleep_ms(1u);
    }
  TEST_CHECK(tries < 200u);
  TEST_CHECK(!atomic_load(&cctx.done));

  /* Sibling open() & close() MUST NOT stall while ha waits in Phase 2 */
  TEST_CHECK(os_rtc_open_device(&f.desc, &hb).code == OS_OK);
  TEST_CHECK(os_rtc_close(hb, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Concurrent family_reset() with spurious OS_OK marks unregistered right away
   * instead of starving on lifecycle_lock held by close(ha).
   */
  memset(&rctx, 0, sizeof(rctx));
  rctx.inject_err = 0;
  rctx.inject_count = 3u;
  TEST_CHECK(test_thread_start(&tr, rtc_reset_fault_worker, &rctx));
  while (!atomic_load(&rctx.started))
    {
      test_sleep_ms(1u);
    }
  for (tries = 0u; tries < 200u; tries++)
    {
      os_rtc probe = OS_RTC_INVALID;
      if (os_rtc_open_device(&f.desc, &probe).code == OS_UNAVAILABLE)
        {
          break;
        }
      if (probe.v != 0u)
        {
          (void)os_rtc_close(probe, OS_DEADLINE_MS(100));
        }
      test_sleep_ms(1u);
    }
  TEST_CHECK(tries < 200u);
  test_sleep_ms(10u);
  TEST_CHECK(!atomic_load(&rctx.done));

  atomic_store(&f.hw.release_get_time, true);
  TEST_CHECK(test_thread_join(tg));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(test_thread_join(tr));
  TEST_CHECK(gctx.res.code == OS_OK);
  TEST_CHECK(cctx.res.code == OS_OK);
  TEST_CHECK(rctx.worker_hits == 3u);
  TEST_CHECK(f.hw.base.owner == NULL);
  return 0;
}

/* =========================================================================
 * Test 7: Wave 2A [T-W2-RTC-2] Watcher Drain + Spurious OS_OK Waiter
 * =========================================================================
 */

typedef struct rtc_blocking_watcher
{
  os_rtc_watcher watcher;
  atomic_bool    in_cb;
  atomic_bool    release_cb;
  atomic_bool    cb_exited;
} rtc_blocking_watcher;

static void blocking_on_alarm(os_rtc_watcher *self,
                              const os_rtc_alarm_event *ev)
{
  rtc_blocking_watcher *bw =
    OS_CONTAINER_OF(self, rtc_blocking_watcher, watcher);
  (void)ev;
  atomic_store(&bw->in_cb, true);
  while (!atomic_load(&bw->release_cb))
    {
      test_sleep_ms(1u);
    }
  atomic_store(&bw->cb_exited, true);
}

static test_thread_ret_t TEST_THREAD_CALL fire_alarm0_worker(void *arg)
{
  os_rtc_backend *hw = (os_rtc_backend *)arg;
  os_rtc_backend_on_alarm(hw, 0u);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rtc_rm_watcher_ctx
{
  os_rtc                h;
  rtc_blocking_watcher *bw;
  atomic_bool           started;
  atomic_bool           done;
  bool                  done_early;
  os_result             res;
} rtc_rm_watcher_ctx;

static test_thread_ret_t TEST_THREAD_CALL rm_watcher_worker(void *arg)
{
  rtc_rm_watcher_ctx *ctx = (rtc_rm_watcher_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_rtc_remove_watcher(ctx->h, &ctx->bw->watcher);
  ctx->done_early = !atomic_load(&ctx->bw->cb_exited);
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rtc_spurious_wait_ctx
{
  os_rtc             h;
  uint32_t           worker_hits;
  atomic_bool        started;
  atomic_bool        done;
  os_rtc_alarm_event ev;
  os_result          res;
} rtc_spurious_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL spurious_wait_alarm_worker(void *arg)
{
  rtc_spurious_wait_ctx *ctx = (rtc_spurious_wait_ctx *)arg;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(0, 2u);
  atomic_store(&ctx->started, true);
  ctx->res = os_rtc_wait_alarm(ctx->h, OS_RTC_EV_ALARM_0, &ctx->ev,
                               OS_DEADLINE_MS(2000));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_wave2a_watcher_close_and_reset_spurious(void)
{
  rtc_fixture f;
  os_rtc h = OS_RTC_INVALID;
  rtc_blocking_watcher *bw;
  rtc_reset_fault_ctx rctx;
  rtc_rm_watcher_ctx rmctx;
  rtc_spurious_wait_ctx wctx;
  test_thread_t tf;
  test_thread_t tr;
  test_thread_t trm;
  test_thread_t tw;

  os_rtc_family_reset();
  fixture_init(&f, "rtc0", false, true, true);
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);

  /* Subtest A: wait_alarm ignores spurious OS_OK while still linked */
  memset(&wctx, 0, sizeof(wctx));
  wctx.h = h;
  TEST_CHECK(test_thread_start(&tw, spurious_wait_alarm_worker, &wctx));
  while (!atomic_load(&wctx.started))
    {
      test_sleep_ms(1u);
    }
  test_sleep_ms(15u);
  TEST_CHECK(!atomic_load(&wctx.done));
  os_rtc_backend_on_alarm(&f.hw.base, 0u);
  TEST_CHECK(test_thread_join(tw));
  TEST_CHECK(wctx.res.code == OS_OK && wctx.ev.alarm_id == 0u);
  TEST_CHECK(wctx.worker_hits == 2u);

  /* Subtest B: watcher_count > 0 rejects close, and 2-pass reset drains
   * watcher safely under spurious OS_OK while racing remove_watcher().
   */
  bw = (rtc_blocking_watcher *)malloc(sizeof(*bw));
  TEST_CHECK(bw != NULL);
  memset(bw, 0, sizeof(*bw));
  bw->watcher.on_alarm = blocking_on_alarm;
  TEST_CHECK(os_rtc_add_watcher(h, &bw->watcher, OS_RTC_EV_ALARM_0).code ==
             OS_OK);
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(50)).code == OS_BUSY);

  TEST_CHECK(test_thread_start(&tf, fire_alarm0_worker, &f.hw.base));
  while (!atomic_load(&bw->in_cb))
    {
      test_sleep_ms(1u);
    }

  memset(&rctx, 0, sizeof(rctx));
  rctx.inject_err = 0;
  rctx.inject_count = 3u;
  TEST_CHECK(test_thread_start(&tr, rtc_reset_fault_worker, &rctx));
  while (!atomic_load(&rctx.started))
    {
      test_sleep_ms(1u);
    }
  test_sleep_ms(10u);

  memset(&rmctx, 0, sizeof(rmctx));
  rmctx.h = h;
  rmctx.bw = bw;
  TEST_CHECK(test_thread_start(&trm, rm_watcher_worker, &rmctx));
  while (!atomic_load(&rmctx.started))
    {
      test_sleep_ms(1u);
    }
  test_sleep_ms(12u);
  TEST_CHECK(!atomic_load(&rctx.done));
  TEST_CHECK(!atomic_load(&rmctx.done));

  atomic_store(&bw->release_cb, true);
  TEST_CHECK(test_thread_join(tf));
  TEST_CHECK(test_thread_join(trm));
  TEST_CHECK(!rmctx.done_early);
  free(bw);
  TEST_CHECK(test_thread_join(tr));
  TEST_CHECK(rctx.worker_hits == 3u);
  TEST_CHECK(f.hw.base.owner == NULL);
  return 0;
}

/* =========================================================================
 * Test 8: Wave 2A [T-W2-RTC-3] Bounded Unique Session IDs & rtc_exec_hw_op
 * =========================================================================
 */

static int test_wave2a_session_ids_and_exec_hw_op(void)
{
  enum { k_sess_cnt = 72 };
  rtc_fixture f;
  os_rtc handles[k_sess_cnt];
  os_rtc_state st;
  uint32_t bval = 0u;
  int32_t ppb = 0;
  os_result res;
  size_t i;
  size_t j;

  os_rtc_family_reset();
  fixture_init(&f, "rtc0", false, true, true);
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);

  /* Distinct non-zero session_id for every live handle (no duplicate IDs) */
  for (i = 0u; i < (size_t)k_sess_cnt; i++)
    {
      TEST_CHECK(os_rtc_open_device(&f.desc, &handles[i]).code == OS_OK);
      TEST_CHECK((handles[i].v & 0xFFFFu) != 0u);
      TEST_CHECK((handles[i].v >> 16) != 0u);
      for (j = 0u; j < i; j++)
        {
          TEST_CHECK((handles[i].v & 0xFFFFu) != (handles[j].v & 0xFFFFu));
        }
    }

  TEST_CHECK(os_rtc_get_state(handles[0], &st).code == OS_OK);
  TEST_CHECK(st.open_sessions == (uint8_t)k_sess_cnt);

  /* Unified rtc_exec_hw_op error normalization & error_count accounting */
  TEST_CHECK(os_rtc_backup_read(handles[0], 0u, NULL,
                                OS_DEADLINE_MS(50)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rtc_get_calibration_ppb(handles[0], NULL,
                                        OS_DEADLINE_MS(50)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rtc_backup_write(handles[0], 32u, 1u,
                                 OS_DEADLINE_MS(50)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_rtc_set_calibration_ppb(handles[0], 999999,
                                        OS_DEADLINE_MS(50)).code ==
             OS_INVALID_ARGUMENT);

  TEST_CHECK(os_rtc_get_state(handles[0], &st).code == OS_OK);
  TEST_CHECK(st.error_count == 0u);

  f.hw.backup_ret = (os_result){ OS_IO_ERROR, 0u, 0u, OS_RTC_ERR_BUS_IO };
  res = os_rtc_backup_read(handles[0], 0u, &bval, OS_DEADLINE_MS(50));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_RTC &&
             os_rtc_result_detail(res) == OS_RTC_ERR_BUS_IO);
  res = os_rtc_backup_write(handles[0], 0u, 0x55u, OS_DEADLINE_MS(50));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_RTC);
  f.hw.backup_ret = OS_RESULT_OK;

  f.hw.calib_ret = (os_result){ OS_IO_ERROR, 0u, 0u, OS_RTC_ERR_BUS_IO };
  res = os_rtc_set_calibration_ppb(handles[0], 100, OS_DEADLINE_MS(50));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_RTC);
  res = os_rtc_get_calibration_ppb(handles[0], &ppb, OS_DEADLINE_MS(50));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_RTC);
  f.hw.calib_ret = OS_RESULT_OK;

  TEST_CHECK(os_rtc_get_state(handles[0], &st).code == OS_OK);
  TEST_CHECK(st.error_count == 4u);

  for (i = 0u; i < (size_t)k_sess_cnt; i++)
    {
      TEST_CHECK(os_rtc_close(handles[i], OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(os_rtc_close(handles[i], OS_DEADLINE_IMMEDIATE).code ==
                 OS_NOT_FOUND);
    }

  os_rtc_family_reset();
  return 0;
}

static int test_reregister_alarm_count_shrink_and_lazy_hw_lock(void)
{
  rtc_fixture f;
  os_rtc h = OS_RTC_INVALID;
  os_rtc_alarm_config acfg;
  os_rtc_state st;

  os_rtc_family_reset();
  fixture_init(&f, "rtc0", false, true, true);
  f.hw.now = (os_rtc_time){ 2026u, 12u, 7u, 12u, 0u, 0u, 1u, 0u };
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);

  /* Arm both alarm 0 and alarm 1, close, shrink alarm_count 2 -> 1 */
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);
  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_ONCE_AT;
  acfg.time = (os_rtc_time){ 2026u, 12u, 7u, 12u, 0u, 30u, 0u, 0u };
  TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_set_alarm(h, 1u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.alarm_armed_mask == (OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1));
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Same-backend idle re-register must skip nxsem_init and trim armed bit 1 */
  f.hw.base.info.alarm_count = 1u;
  host_fault_inject_reset();
  host_fault_inject_sem_init_err(-ENOMEM, 1u);
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(host_fault_inject_sem_init_hits() == 0u);
  host_fault_inject_reset();

  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.alarm_armed_mask == OS_RTC_EV_ALARM_0);
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Re-expand to 2 alarms, fire both, shrink 2 -> 1 -> fired bit 1 trimmed */
  f.hw.base.info.alarm_count = 2u;
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);
  TEST_CHECK(os_rtc_set_alarm(h, 1u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  os_rtc_backend_on_alarm(&f.hw.base, 0u);
  os_rtc_backend_on_alarm(&f.hw.base, 1u);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.alarm_fired_mask == (OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1));
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  f.hw.base.info.alarm_count = 1u;
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.alarm_armed_mask == 0u &&
             st.alarm_fired_mask == OS_RTC_EV_ALARM_0);
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Shrink to 0 alarms (drop OS_RTC_CAP_ALARM) -> all alarm bits cleared */
  f.hw.base.info.caps &= ~(uint32_t)OS_RTC_CAP_ALARM;
  f.hw.base.info.alarm_count = 0u;
  TEST_CHECK(os_rtc_register_device(&f.desc, &f.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f.desc, &h).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.alarm_armed_mask == 0u && st.alarm_fired_mask == 0u);
  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);

  os_rtc_family_reset();
  return 0;
}

/* [RTC-R2-P3-1]: Idle backend swap drops old_hw alarms (including delayed ISR
 * with pre-swap owner snapshot via d->hw != backend guard) and leaves old_hw
 * cleanly re-registrable onto a second os_rtc_dev.
 */
static int test_rtc_r2_p3_1_backend_swap_rejects_stale_alarm(void)
{
  rtc_fixture f1;
  rtc_fixture f2;
  mock_rtc_hw new_hw;
  mock_rtc_hw stale_hw;
  os_rtc h1 = OS_RTC_INVALID;
  os_rtc h2 = OS_RTC_INVALID;
  os_rtc_alarm_config acfg;
  os_rtc_state st;

  os_rtc_family_reset();
  fixture_init(&f1, "rtc_swap0", false, true, true);
  fixture_init(&f2, "rtc_swap1", false, true, true);
  f1.hw.now = (os_rtc_time){ 2026u, 12u, 8u, 12u, 0u, 0u, 2u, 0u };
  new_hw = f2.hw;
  spin_lock_init(&new_hw.lock);
  new_hw.now = f1.hw.now;

  TEST_CHECK(os_rtc_register_device(&f1.desc, &f1.hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&f1.desc, &h1).code == OS_OK);
  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_ONCE_AT;
  acfg.time = (os_rtc_time){ 2026u, 12u, 8u, 12u, 0u, 30u, 0u, 0u };
  TEST_CHECK(os_rtc_set_alarm(h1, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.alarm_armed_mask == OS_RTC_EV_ALARM_0);
  TEST_CHECK(os_rtc_close(h1, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Idle backend swap: old_hw (f1.hw) -> new_hw */
  TEST_CHECK(os_rtc_register_device(&f1.desc, &new_hw.base).code == OS_OK);
  TEST_CHECK(f1.hw.base.owner == NULL);
  TEST_CHECK(new_hw.base.owner == &f1.dev_storage);

  /* Post-swap alarm on old_hw leaves new_hw completely untouched */
  os_rtc_backend_on_alarm(&f1.hw.base, 0u);
  TEST_CHECK(os_rtc_open_device(&f1.desc, &h1).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.alarm_armed_mask == 0u &&
             st.alarm_fired_mask == 0u &&
             st.alarm_fire_count == 0u);

  /* Delayed ISR snapshot (owner still points to f1.dev_storage, backend != d->hw) */
  memset(&stale_hw, 0, sizeof(stale_hw));
  stale_hw.base.owner = &f1.dev_storage;
  os_rtc_backend_on_alarm(&stale_hw.base, 0u);
  TEST_CHECK(os_rtc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.alarm_fired_mask == 0u && st.alarm_fire_count == 0u);

  /* old_hw remains cleanly re-registrable onto a second os_rtc_dev */
  TEST_CHECK(os_rtc_register_device(&f2.desc, &f1.hw.base).code == OS_OK);
  TEST_CHECK(f1.hw.base.owner == &f2.dev_storage);
  TEST_CHECK(os_rtc_open_device(&f2.desc, &h2).code == OS_OK);

  os_rtc_backend_on_alarm(&f1.hw.base, 0u);
  TEST_CHECK(os_rtc_get_state(h2, &st).code == OS_OK);
  TEST_CHECK(st.alarm_fired_mask == OS_RTC_EV_ALARM_0 &&
             st.alarm_fire_count == 1u);
  TEST_CHECK(os_rtc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.alarm_fired_mask == 0u && st.alarm_fire_count == 0u);

  /* Active new_hw alarm and already_due path both still dispatch normally */
  os_rtc_backend_on_alarm(&new_hw.base, 0u);
  TEST_CHECK(os_rtc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.alarm_fired_mask == OS_RTC_EV_ALARM_0 &&
             st.alarm_fire_count == 1u);

  new_hw.force_already_due = true;
  TEST_CHECK(os_rtc_set_alarm(h1, 1u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK((st.alarm_fired_mask & OS_RTC_EV_ALARM_1) != 0u &&
             st.alarm_fire_count == 2u);

  TEST_CHECK(os_rtc_close(h1, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);
  os_rtc_family_reset();
  return 0;
}

typedef struct v3_rtc_mock
{
  os_rtc_backend base;
  bool           fail_cancel;
  bool           fail_set;
} v3_rtc_mock;

static os_result v3_rtc_get_time(os_rtc_backend *b, os_rtc_time *out, os_deadline dl)
{
  (void)b;
  (void)dl;
  memset(out, 0, sizeof(*out));
  out->year = 2026u;
  out->month = 6u;
  out->day = 1u;
  out->weekday = 1u;
  return OS_RESULT_OK;
}

static os_result v3_rtc_set_time(os_rtc_backend *b, const os_rtc_time *t, os_deadline dl)
{
  (void)b;
  (void)t;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result v3_rtc_set_alarm(os_rtc_backend *b, uint8_t id,
                                  const os_rtc_alarm_config *cfg,
                                  os_deadline dl, bool *out_due)
{
  v3_rtc_mock *m = OS_CONTAINER_OF(b, v3_rtc_mock, base);
  (void)id;
  (void)cfg;
  (void)dl;
  *out_due = false;
  return m->fail_set ? (os_result){ OS_IO_ERROR, OS_DOMAIN_RTC, 0u, 1u } : OS_RESULT_OK;
}

static os_result v3_rtc_cancel_alarm(os_rtc_backend *b, uint8_t id, os_deadline dl)
{
  v3_rtc_mock *m = OS_CONTAINER_OF(b, v3_rtc_mock, base);
  (void)id;
  (void)dl;
  return m->fail_cancel ? (os_result){ OS_IO_ERROR, OS_DOMAIN_RTC, 0u, 2u } : OS_RESULT_OK;
}

static int test_v3_rtc_alarm_rearm_failure_semantics(void)
{
  static const os_rtc_backend_ops k_ops =
  {
    .get_time     = v3_rtc_get_time,
    .set_time     = v3_rtc_set_time,
    .set_alarm    = v3_rtc_set_alarm,
    .cancel_alarm = v3_rtc_cancel_alarm
  };
  os_rtc_dev rt;
  os_rtc_family_config_t fcfg;
  os_device_desc desc;
  v3_rtc_mock hw;
  os_rtc h = OS_RTC_INVALID;
  os_rtc_alarm_config acfg;
  os_rtc_state st;

  os_rtc_family_reset();
  memset(&rt, 0, sizeof(rt));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&desc, 0, sizeof(desc));
  memset(&hw, 0, sizeof(hw));
  hw.base.ops = &k_ops;
  hw.base.info.caps = OS_RTC_CAP_ALARM;
  hw.base.info.min_year = 2000u;
  hw.base.info.max_year = 2099u;
  hw.base.info.alarm_count = 1u;
  desc.name = "v3_rtc";
  desc.family = OS_FAMILY_RTC;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&rt;
  desc.family_config = (uint8_t *)&fcfg;
  TEST_CHECK(os_rtc_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);

  {
    os_rtc_time now;
    memset(&now, 0, sizeof(now));
    now.year = 2026u;
    now.month = 6u;
    now.day = 1u;
    TEST_CHECK(os_rtc_set_time(h, &now, OS_DEADLINE_MS(100)).code == OS_OK);
  }

  memset(&acfg, 0, sizeof(acfg));
  acfg.mode = OS_RTC_ALARM_ONCE_AT;
  acfg.time.year = 2026u;
  acfg.time.month = 6u;
  acfg.time.day = 2u;
  TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK && st.alarm_armed_mask == 1u);

  /* C3-P1-6: failing cancel_alarm during re-arm leaves alarm_armed_mask intact */
  hw.fail_cancel = true;
  TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK && st.alarm_armed_mask == 1u);

  /* C3-P1-6: cancel succeeds then set_alarm fails -> alarm_armed_mask cleared */
  hw.fail_cancel = false;
  hw.fail_set = true;
  TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_rtc_get_state(h, &st).code == OS_OK && st.alarm_armed_mask == 0u);

  TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  os_rtc_family_reset();
  return 0;
}

int main(void)
{
  if (test_calendar_math() != 0)
    {
      return 1;
    }

  if (test_uninit_caps_and_bounds() != 0)
    {
      return 1;
    }

  if (test_alarm_gen_and_watchers() != 0)
    {
      return 1;
    }

  if (test_waiter_concurrency_and_abort() != 0)
    {
      return 1;
    }

  if (test_post_boot_wallclock() != 0)
    {
      return 1;
    }

  if (test_wave2a_close_no_lifecycle_starvation() != 0)
    {
      return 1;
    }

  if (test_wave2a_watcher_close_and_reset_spurious() != 0)
    {
      return 1;
    }

  if (test_wave2a_session_ids_and_exec_hw_op() != 0)
    {
      return 1;
    }

  if (test_reregister_alarm_count_shrink_and_lazy_hw_lock() != 0)
    {
      return 1;
    }

  if (test_rtc_r2_p3_1_backend_swap_rejects_stale_alarm() != 0)
    {
      return 1;
    }

  if (test_v3_rtc_alarm_rearm_failure_semantics() != 0)
    {
      return 1;
    }

  printf("test_rtc_family: ALL PASSED\n");
  return 0;
}
