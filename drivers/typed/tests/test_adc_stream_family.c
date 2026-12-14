#ifndef _WIN32
#  ifndef _POSIX_C_SOURCE
#    define _POSIX_C_SOURCE 200809L
#  endif
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/adc_stream.h>
#include <nuttx/typed/backend/adc_stream.h>
#include <nuttx/typed/backend/adc_stream_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <sched.h>
#  include <time.h>
#endif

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

#define TEST_CH_COUNT    2u
#define TEST_RING_FRAMES 64u
#define TEST_RING_SAMPS  (TEST_RING_FRAMES * TEST_CH_COUNT)
#define TEST_HALF_SAMPS  (TEST_RING_SAMPS / 2u)

#ifdef _WIN32
typedef HANDLE adcs_thread_t;
typedef DWORD adcs_thread_ret_t;
#  define ADCS_THREAD_CALL WINAPI

static bool adcs_thread_start(adcs_thread_t *t,
                              LPTHREAD_START_ROUTINE fn,
                              void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static void adcs_thread_join(adcs_thread_t t)
{
  (void)WaitForSingleObject(t, INFINITE);
  CloseHandle(t);
}

static bool adcs_thread_wait_timeout(adcs_thread_t t, uint32_t ms)
{
  return WaitForSingleObject(t, ms) == WAIT_TIMEOUT;
}

static void adcs_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}

static void adcs_yield(void)
{
  SwitchToThread();
}
#else
typedef struct adcs_posix_thread
{
  pthread_t       tid;
  pthread_mutex_t mu;
  pthread_cond_t  cv;
  void           *(*fn)(void *);
  void           *arg;
  bool            exited;
} adcs_posix_thread;

typedef adcs_posix_thread *adcs_thread_t;
typedef void *adcs_thread_ret_t;
#  define ADCS_THREAD_CALL

static void *adcs_posix_trampoline(void *param)
{
  adcs_posix_thread *pt = (adcs_posix_thread *)param;
  void *ret = pt->fn(pt->arg);

  (void)pthread_mutex_lock(&pt->mu);
  pt->exited = true;
  (void)pthread_cond_broadcast(&pt->cv);
  (void)pthread_mutex_unlock(&pt->mu);
  return ret;
}

static bool adcs_thread_start(adcs_thread_t *t, void *(*fn)(void *), void *arg)
{
  adcs_posix_thread *pt = (adcs_posix_thread *)calloc(1u, sizeof(*pt));
  if (pt == NULL)
    {
      return false;
    }
  if (pthread_mutex_init(&pt->mu, NULL) != 0)
    {
      free(pt);
      return false;
    }
  if (pthread_cond_init(&pt->cv, NULL) != 0)
    {
      (void)pthread_mutex_destroy(&pt->mu);
      free(pt);
      return false;
    }
  pt->fn = fn;
  pt->arg = arg;
  pt->exited = false;
  if (pthread_create(&pt->tid, NULL, adcs_posix_trampoline, pt) != 0)
    {
      (void)pthread_cond_destroy(&pt->cv);
      (void)pthread_mutex_destroy(&pt->mu);
      free(pt);
      return false;
    }
  *t = pt;
  return true;
}

static void adcs_thread_join(adcs_thread_t t)
{
  if (t == NULL)
    {
      return;
    }
  (void)pthread_join(t->tid, NULL);
  (void)pthread_cond_destroy(&t->cv);
  (void)pthread_mutex_destroy(&t->mu);
  free(t);
}

static void adcs_sleep_ms(uint32_t ms)
{
  struct timespec ts;
  ts.tv_sec = (time_t)(ms / 1000u);
  ts.tv_nsec = (long)((ms % 1000u) * 1000000u);
  (void)nanosleep(&ts, NULL);
}

static bool adcs_thread_wait_timeout(adcs_thread_t t, uint32_t ms)
{
  struct timespec ts;
  bool timed_out = false;

  if (t == NULL)
    {
      return false;
    }
  (void)clock_gettime(CLOCK_REALTIME, &ts);
  ts.tv_sec += (time_t)(ms / 1000u);
  ts.tv_nsec += (long)((ms % 1000u) * 1000000u);
  if (ts.tv_nsec >= 1000000000L)
    {
      ts.tv_sec += 1;
      ts.tv_nsec -= 1000000000L;
    }

  (void)pthread_mutex_lock(&t->mu);
  while (!t->exited)
    {
      int rc = pthread_cond_timedwait(&t->cv, &t->mu, &ts);
      if (rc == ETIMEDOUT)
        {
          timed_out = !t->exited;
          break;
        }
      if (rc != 0 && rc != EINTR)
        {
          timed_out = !t->exited;
          break;
        }
    }
  (void)pthread_mutex_unlock(&t->mu);
  return timed_out;
}

static void adcs_yield(void)
{
  (void)sched_yield();
}
#endif

typedef struct mock_adcs_hw
{
  os_adc_stream_backend base;
  os_adc_stream_dev    *dev;
  spinlock_t            lock;
  _Alignas(64) uint16_t ring[TEST_RING_SAMPS];
  uint32_t              open_ok_calls;
  uint32_t              start_calls;
  uint32_t              close_calls;
  uint32_t              shutdown_calls;
  uint32_t              double_close;
  uint32_t              shutdown_during_start;
  bool                  is_open;
  bool                  fire_ht_in_start;
  bool                  fail_next_start;
  os_result             start_err;
  atomic_bool           block_in_start;
  atomic_bool           in_start;
  atomic_bool           release_start;
  atomic_bool           block_in_get_cal;
  atomic_bool           in_get_cal;
  atomic_bool           release_get_cal;
} mock_adcs_hw;

static void fill_half(uint16_t *ring, bool second_half, uint16_t base_val)
{
  uint32_t off = second_half ? TEST_HALF_SAMPS : 0u;
  uint32_t i;

  for (i = 0u; i < TEST_HALF_SAMPS; i++)
    {
      ring[off + i] = (uint16_t)(base_val + i);
    }
}

static os_result mock_open(os_adc_stream_backend *b,
                           uint16_t **out_buf,
                           uint32_t *out_samples)
{
  mock_adcs_hw *m = OS_CONTAINER_OF(b, mock_adcs_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->open_ok_calls++;
  m->is_open = true;
  *out_buf = m->ring;
  *out_samples = TEST_RING_SAMPS;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_start(os_adc_stream_backend *b)
{
  mock_adcs_hw *m = OS_CONTAINER_OF(b, mock_adcs_hw, base);
  bool fire_ht;
  bool fail;
  os_result err;
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->start_calls++;
  fire_ht = m->fire_ht_in_start;
  fail = m->fail_next_start;
  err = m->start_err;
  m->fail_next_start = false;
  spin_unlock_irqrestore(&m->lock, flags);

  if (fire_ht)
    {
      fill_half(m->ring, false, 1200u);
      os_adc_stream_backend_notify_half(m->dev, false);
    }

  if (atomic_load(&m->block_in_start))
    {
      atomic_store(&m->in_start, true);
      while (!atomic_load(&m->release_start))
        {
          adcs_yield();
        }
      atomic_store(&m->in_start, false);
    }

  return fail ? err : OS_RESULT_OK;
}

static os_result mock_close(os_adc_stream_backend *b, os_deadline deadline)
{
  mock_adcs_hw *m = OS_CONTAINER_OF(b, mock_adcs_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  (void)deadline;
  m->close_calls++;
  if (!m->is_open)
    {
      m->double_close++;
    }
  m->is_open = false;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_get_cal(os_adc_stream_backend *b, bool *out_cal)
{
  mock_adcs_hw *m = OS_CONTAINER_OF(b, mock_adcs_hw, base);

  if (atomic_load(&m->block_in_get_cal))
    {
      atomic_store(&m->in_get_cal, true);
      while (!atomic_load(&m->release_get_cal))
        {
          adcs_yield();
        }
    }

  *out_cal = true;
  return OS_RESULT_OK;
}

static os_result mock_shutdown(os_adc_stream_backend *b)
{
  mock_adcs_hw *m = OS_CONTAINER_OF(b, mock_adcs_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->shutdown_calls++;
  if (atomic_load(&m->in_start))
    {
      m->shutdown_during_start++;
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_adc_stream_backend_ops g_mock_ops =
{
  .open           = mock_open,
  .start          = mock_start,
  .close          = mock_close,
  .get_calibrated = mock_get_cal,
  .shutdown       = mock_shutdown
};

static void install_stream_dma_win(const void *buf, size_t len)
{
  static os_memory_window s_win;
  static os_memory_topology s_topo;

  os_dma_reset();
  memset(&s_win, 0, sizeof(s_win));
  memset(&s_topo, 0, sizeof(s_topo));
  s_win.name = "ADCS_HOST_RING";
  s_win.cpu_base = (uintptr_t)buf;
  s_win.dma_base = (uintptr_t)buf;
  s_win.size = len;
  s_win.master_mask = UINT64_C(1) << 1;
  s_win.access = OS_MEMORY_ACCESS_RW;
  s_win.cache_policy = OS_CACHE_POLICY_NONE;
  s_win.cache_line_bytes = 0u;
  s_topo.windows = &s_win;
  s_topo.window_count = 1u;
  (void)os_dma_set_memory_topology(&s_topo);
}

static os_adc_stream_family_config_t make_fcfg(void)
{
  os_adc_stream_family_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.resolution_bits = 12u;
  cfg.channel_count = TEST_CH_COUNT;
  cfg.dma_master_id = 1u;
  cfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
  cfg.full_scale_code = 4095u;
  cfg.vref_uv = 3300000u;
  cfg.actual_sample_hz = 20000u;
  cfg.ring_frames = TEST_RING_FRAMES;
  return cfg;
}

static void init_fixture(os_device_desc *desc,
                         os_adc_stream_family_config_t *cfg,
                         os_adc_stream_dev *rt,
                         mock_adcs_hw *hw,
                         const char *name)
{
  memset(desc, 0, sizeof(*desc));
  memset(rt, 0, sizeof(*rt));
  memset(hw, 0, sizeof(*hw));
  spin_lock_init(&hw->lock);
  hw->base.ops = &g_mock_ops;
  *cfg = make_fcfg();
  desc->name = name;
  desc->compatible = "test,adc-stream";
  desc->family = OS_FAMILY_ADC_STREAM;
  desc->init_level = OS_INIT_LEVEL_BUS;
  desc->state = OS_DEVICE_STATE_READY;
  desc->family_config = (uint8_t *)cfg;
  desc->runtime = (uint8_t *)rt;
  install_stream_dma_win(hw->ring, sizeof(hw->ring));
}

/* =========================================================================
 * Test 1 [T-W3-ADCS-1]: High-frequency notify_half / notify_error ISR vs
 *                       os_adc_stream_family_reset (single-lock anti-UAF)
 * =========================================================================
 */

typedef struct canary_listener
{
  os_adc_stream_listener base;
  atomic_uint            canary;
  atomic_uint            calls;
  atomic_bool            block;
  sem_t                  entered;
  sem_t                  release;
} canary_listener;

static void on_canary_event(os_adc_stream_listener *self, uint32_t events)
{
  canary_listener *cl = OS_CONTAINER_OF(self, canary_listener, base);

  (void)events;
  atomic_fetch_add(&cl->calls, 1u);
  if (atomic_load(&cl->block))
    {
      (void)nxsem_post(&cl->entered);
      (void)nxsem_wait(&cl->release);
    }
  if (atomic_load(&cl->canary) == UINT32_C(0xA55A1234))
    {
      atomic_store(&cl->canary, UINT32_C(0x5AA54321));
    }
}

typedef struct isr_spam_arg
{
  os_adc_stream_dev *dev;
  bool               errors_only;
  atomic_bool        stop;
} isr_spam_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL isr_spam_worker(void *arg)
{
  isr_spam_arg *a = (isr_spam_arg *)arg;
  bool second = false;

  while (!atomic_load(&a->stop))
    {
      if (a->errors_only)
        {
          os_adc_stream_backend_notify_error(a->dev, OS_ADC_STREAM_HW_ERROR);
        }
      else
        {
          os_adc_stream_backend_notify_half(a->dev, second);
          second = !second;
        }
    }

  return (adcs_thread_ret_t)0;
}

typedef struct reader_worker_arg
{
  os_adc_stream h;
  bool          inject_cancel;
  uint32_t      worker_hits;
  atomic_bool   started;
  os_result     res;
} reader_worker_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL reader_worker(void *arg)
{
  reader_worker_arg *a = (reader_worker_arg *)arg;
  uint16_t buf[TEST_HALF_SAMPS];
  os_adc_stream_rx_info info;

  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_adc_stream_read(a->h, buf, TEST_HALF_SAMPS,
                              OS_DEADLINE_MS(200), &info);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }

  return (adcs_thread_ret_t)0;
}

static int test_w3_adcs_1_isr_notify_vs_family_reset_no_uaf(void)
{
  uint32_t iter;
  uint32_t total_reader_hits = 0u;

  for (iter = 0u; iter < 20u; iter++)
    {
      os_device_desc desc;
      os_adc_stream_family_config_t cfg;
      os_adc_stream_dev rt;
      mock_adcs_hw hw;
      os_adc_stream h = OS_ADC_STREAM_INVALID;
      canary_listener *cl;
      isr_spam_arg s_half;
      isr_spam_arg s_err;
      reader_worker_arg rarg;
      adcs_thread_t th_half;
      adcs_thread_t th_err;
      adcs_thread_t th_read;

      os_adc_stream_family_reset();
      init_fixture(&desc, &cfg, &rt, &hw, "adcs_w3_1");
      TEST_CHECK(os_adc_stream_register_device(&desc, &hw.base).code == OS_OK);
      hw.dev = hw.base.owner;
      TEST_CHECK(hw.dev == &rt);
      TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

      cl = (canary_listener *)calloc(1u, sizeof(*cl));
      TEST_CHECK(cl != NULL);
      cl->base.on_event = on_canary_event;
      atomic_store(&cl->canary, UINT32_C(0xA55A1234));
      TEST_CHECK(os_adc_stream_set_listener(h, &cl->base,
                                            OS_ADC_STREAM_EV_ALL).code == OS_OK);

      /* First run a reader blocked on empty ring with TLS -ECANCELED */
      memset(&rarg, 0, sizeof(rarg));
      rarg.h = h;
      rarg.inject_cancel = true;
      TEST_CHECK(adcs_thread_start(&th_read, reader_worker, &rarg));
      adcs_thread_join(th_read);
      total_reader_hits += rarg.worker_hits;

      /* Spam notify_half + notify_error across os_adc_stream_family_reset() */
      memset(&s_half, 0, sizeof(s_half));
      memset(&s_err, 0, sizeof(s_err));
      s_half.dev = hw.dev;
      s_err.dev = hw.dev;
      s_err.errors_only = true;
      TEST_CHECK(adcs_thread_start(&th_half, isr_spam_worker, &s_half));
      TEST_CHECK(adcs_thread_start(&th_err, isr_spam_worker, &s_err));
      adcs_sleep_ms(2u);

      os_adc_stream_family_reset();
      /* Listener MUST be fully drained on reset return; ASan flags any UAF */
      free(cl);

      atomic_store(&s_half.stop, true);
      atomic_store(&s_err.stop, true);
      adcs_thread_join(th_half);
      adcs_thread_join(th_err);

      TEST_CHECK(hw.double_close == 0u);
      TEST_CHECK(hw.open_ok_calls == hw.close_calls);
      TEST_CHECK(hw.shutdown_calls == 1u);
      TEST_CHECK(rt.hw == NULL && hw.base.owner == NULL && !rt.stream_active);
    }

  TEST_CHECK(total_reader_hits > 0u);
  return 0;
}

/* =========================================================================
 * Test 2 [T-W3-ADCS-2]: OPENING isolation during hw->ops->start() + rollback
 * =========================================================================
 */

typedef struct open_worker_arg
{
  const os_device_desc *desc;
  os_adc_stream         h;
  os_result             res;
} open_worker_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL open_worker(void *arg)
{
  open_worker_arg *a = (open_worker_arg *)arg;
  a->res = os_adc_stream_open_device(a->desc, &a->h);
  return (adcs_thread_ret_t)0;
}

static adcs_thread_ret_t ADCS_THREAD_CALL reset_worker(void *arg)
{
  (void)arg;
  os_adc_stream_family_reset();
  return (adcs_thread_ret_t)0;
}

static int test_w3_adcs_2_opening_isolation_during_start_and_rollback(void)
{
  os_device_desc desc;
  os_adc_stream_family_config_t cfg;
  os_adc_stream_dev rt;
  mock_adcs_hw hw;
  mock_adcs_hw alt_hw;
  open_worker_arg oarg;
  adcs_thread_t ot;
  os_adc_stream guessed_h = { (1u << 16) | 1u };
  os_adc_stream h2 = OS_ADC_STREAM_INVALID;
  os_adc_stream_info info;
  os_adc_stream_state st;
  os_adc_stream_rx_info rx;
  uint16_t buf[TEST_HALF_SAMPS];
  os_result res;

  /* Part A: early ISR accepted while start() is blocked; external ops isolated */
  os_adc_stream_family_reset();
  init_fixture(&desc, &cfg, &rt, &hw, "adcs_w3_2a");
  memset(&alt_hw, 0, sizeof(alt_hw));
  spin_lock_init(&alt_hw.lock);
  alt_hw.base.ops = &g_mock_ops;

  TEST_CHECK(os_adc_stream_register_device(&desc, &hw.base).code == OS_OK);
  hw.dev = hw.base.owner;
  TEST_CHECK(hw.dev == &rt);
  hw.fire_ht_in_start = true;
  atomic_store(&hw.block_in_start, true);

  memset(&oarg, 0, sizeof(oarg));
  oarg.desc = &desc;
  TEST_CHECK(adcs_thread_start(&ot, open_worker, &oarg));
  while (!atomic_load(&hw.in_start))
    {
      adcs_yield();
    }

  /* Snapshot the live in-flight OPENING handle (generation is monotonic across reset) */
  {
    os_typed_dev_sync *sync = (os_typed_dev_sync *)(uintptr_t)rt.sync_storage;
    irqstate_t sflags = spin_lock_irqsave(&sync->session.lock);
    guessed_h.v = ((uint32_t)sync->session.generation << 16) |
                  (uint32_t)sync->session.slot;
    spin_unlock_irqrestore(&sync->session.lock, sflags);
  }

  /* Guessed in-flight handle MUST NOT be visible during OPENING */
  TEST_CHECK(os_adc_stream_read(guessed_h, buf, TEST_HALF_SAMPS,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_get_info(guessed_h, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_get_state(guessed_h, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_set_listener(guessed_h, NULL, 0u).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_abort(guessed_h).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_close(guessed_h, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
  /* Concurrent open -> OS_BUSY; concurrent re-register -> NULL */
  TEST_CHECK(os_adc_stream_open_device(&desc, &h2).code == OS_BUSY && h2.v == 0u);
  TEST_CHECK(os_adc_stream_register_device(&desc, &alt_hw.base).code == OS_BUSY);

  atomic_store(&hw.release_start, true);
  adcs_thread_join(ot);
  TEST_CHECK(oarg.res.code == OS_OK && oarg.h.v == guessed_h.v);

  /* Early HT half delivered during start() is intact with zero dropped frames */
  TEST_CHECK(os_adc_stream_read(oarg.h, buf, TEST_HALF_SAMPS,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.samples_read == TEST_HALF_SAMPS && rx.dropped_frames == 0u &&
             buf[0] == 1200u && buf[TEST_HALF_SAMPS - 1u] == 1200u + TEST_HALF_SAMPS - 1u);
  TEST_CHECK(os_adc_stream_close(oarg.h, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Part B: start() fires HT then fails with domain=0 -> normalized + rolled back */
  atomic_store(&hw.block_in_start, false);
  hw.fire_ht_in_start = true;
  hw.fail_next_start = true;
  hw.start_err = (os_result){ OS_IO_ERROR, 0u, 0u, 0x77u };
  h2.v = UINT32_C(0xDEADBEEF);
  res = os_adc_stream_open_device(&desc, &h2);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC &&
             res.detail == 0x77u && h2.v == 0u);
  TEST_CHECK(!rt.stream_active && rt.ring_buf == NULL && rt.ring_samples == 0u);
  TEST_CHECK(hw.open_ok_calls == hw.close_calls && hw.double_close == 0u);

  /* Subsequent clean open observes zero stale startup samples */
  hw.fire_ht_in_start = false;
  TEST_CHECK(os_adc_stream_open_device(&desc, &h2).code == OS_OK);
  TEST_CHECK(os_adc_stream_read(h2, buf, TEST_HALF_SAMPS,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_TIMEOUT);
  TEST_CHECK(os_adc_stream_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Part C: family_reset while blocked in start() waits for rollback */
  atomic_store(&hw.block_in_start, true);
  atomic_store(&hw.release_start, false);
  memset(&oarg, 0, sizeof(oarg));
  oarg.desc = &desc;
  TEST_CHECK(adcs_thread_start(&ot, open_worker, &oarg));
  while (!atomic_load(&hw.in_start))
    {
      adcs_yield();
    }

  /* Start family_reset while start() is blocked; verify reset waits until rollback */
  {
    adcs_thread_t rth;
    TEST_CHECK(adcs_thread_start(&rth, reset_worker, NULL));
    TEST_CHECK(adcs_thread_wait_timeout(rth, 25u));
    TEST_CHECK(hw.shutdown_calls == 0u && hw.shutdown_during_start == 0u);
    atomic_store(&hw.release_start, true);
    adcs_thread_join(rth);
  }
  adcs_thread_join(ot);
  TEST_CHECK(oarg.res.code == OS_UNAVAILABLE && oarg.h.v == 0u);
  TEST_CHECK(hw.open_ok_calls == hw.close_calls);
  TEST_CHECK(hw.double_close == 0u);
  TEST_CHECK(hw.shutdown_calls == 1u && hw.shutdown_during_start == 0u);
  TEST_CHECK(rt.hw == NULL && hw.base.owner == NULL && !rt.stream_active);
  return 0;
}

/* =========================================================================
 * Test 3 [T-W3-ADCS-3]: set_listener(h, &cb, 0) teardown drain, rereg busy,
 *                       bad context guard, and close -ECANCELED rollback
 * =========================================================================
 */

typedef struct isr_once_arg
{
  os_adc_stream_dev *dev;
} isr_once_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL isr_once_worker(void *arg)
{
  isr_once_arg *a = (isr_once_arg *)arg;
  os_adc_stream_backend_notify_half(a->dev, false);
  return (adcs_thread_ret_t)0;
}

typedef struct close_worker_arg
{
  os_adc_stream h;
  os_deadline   dl;
  bool          inject_cancel;
  uint32_t      worker_hits;
  atomic_bool   started;
  os_result     res;
} close_worker_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL close_worker(void *arg)
{
  close_worker_arg *a = (close_worker_arg *)arg;

  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_adc_stream_close(a->h, a->dl);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return (adcs_thread_ret_t)0;
}

typedef struct mask0_worker_arg
{
  os_adc_stream           h;
  os_adc_stream_listener *cb;
  os_result               res;
} mask0_worker_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL mask0_worker(void *arg)
{
  mask0_worker_arg *a = (mask0_worker_arg *)arg;
  a->res = os_adc_stream_set_listener(a->h, a->cb, 0u);
  return (adcs_thread_ret_t)0;
}

typedef struct state_worker_arg
{
  os_adc_stream h;
  os_result     res;
} state_worker_arg;

static adcs_thread_ret_t ADCS_THREAD_CALL state_worker(void *arg)
{
  state_worker_arg *a = (state_worker_arg *)arg;
  os_adc_stream_state st;
  a->res = os_adc_stream_get_state(a->h, &st);
  return (adcs_thread_ret_t)0;
}

static int test_w3_adcs_3_mask0_drain_rereg_and_bad_ctx(void)
{
  os_device_desc desc;
  os_adc_stream_family_config_t cfg;
  os_adc_stream_dev rt;
  mock_adcs_hw hw;
  mock_adcs_hw alt_hw;
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_adc_stream h2 = OS_ADC_STREAM_INVALID;
  os_adc_stream_info info;
  os_adc_stream_state st;
  os_adc_stream_rx_info rx;
  uint16_t buf[TEST_HALF_SAMPS];
  canary_listener *cl;
  isr_once_arg iarg;
  close_worker_arg carg;
  mask0_worker_arg marg;
  adcs_thread_t th_isr;
  adcs_thread_t th_close;
  adcs_thread_t th_mask0;
  os_result res;

  /* Part A: set_listener(h, &cb, 0) drains in-flight callback during close */
  os_adc_stream_family_reset();
  init_fixture(&desc, &cfg, &rt, &hw, "adcs_w3_3a");
  TEST_CHECK(os_adc_stream_register_device(&desc, &hw.base).code == OS_OK);
  hw.dev = hw.base.owner;
  TEST_CHECK(hw.dev == &rt);
  TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

  cl = (canary_listener *)calloc(1u, sizeof(*cl));
  TEST_CHECK(cl != NULL);
  cl->base.on_event = on_canary_event;
  atomic_store(&cl->canary, UINT32_C(0xA55A1234));
  atomic_store(&cl->block, true);
  TEST_CHECK(nxsem_init(&cl->entered, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&cl->release, 0, 0) == 0);
  TEST_CHECK(os_adc_stream_set_listener(h, &cl->base,
                                        OS_ADC_STREAM_EV_DATA_READY).code == OS_OK);

  iarg.dev = hw.dev;
  TEST_CHECK(adcs_thread_start(&th_isr, isr_once_worker, &iarg));
  TEST_CHECK(nxsem_wait(&cl->entered) == 0);

  memset(&carg, 0, sizeof(carg));
  carg.h = h;
  carg.dl = OS_DEADLINE_MS(3000);
  TEST_CHECK(adcs_thread_start(&th_close, close_worker, &carg));
  while (os_adc_stream_abort(h).code == OS_OK)
    {
      adcs_yield();
    }

  marg.h = h;
  marg.cb = &cl->base;
  marg.res = OS_RESULT_OK;
  TEST_CHECK(adcs_thread_start(&th_mask0, mask0_worker, &marg));
  TEST_CHECK(adcs_thread_wait_timeout(th_mask0, 100u));

  (void)nxsem_post(&cl->release);
  adcs_thread_join(th_mask0);
  adcs_thread_join(th_close);
  adcs_thread_join(th_isr);
  TEST_CHECK(marg.res.code == OS_CANCELLED);
  TEST_CHECK(carg.res.code == OS_OK);
  TEST_CHECK(atomic_load(&cl->canary) == UINT32_C(0x5AA54321));
  (void)nxsem_destroy(&cl->entered);
  (void)nxsem_destroy(&cl->release);
  free(cl);

  /* Part A2: set_listener(h, &cb, 0) drains in-flight callback during family_reset */
  TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);
  cl = (canary_listener *)calloc(1u, sizeof(*cl));
  TEST_CHECK(cl != NULL);
  cl->base.on_event = on_canary_event;
  atomic_store(&cl->canary, UINT32_C(0xA55A1234));
  atomic_store(&cl->block, true);
  TEST_CHECK(nxsem_init(&cl->entered, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&cl->release, 0, 0) == 0);
  TEST_CHECK(os_adc_stream_set_listener(h, &cl->base,
                                        OS_ADC_STREAM_EV_DATA_READY).code == OS_OK);
  TEST_CHECK(adcs_thread_start(&th_isr, isr_once_worker, &iarg));
  TEST_CHECK(nxsem_wait(&cl->entered) == 0);

  TEST_CHECK(adcs_thread_start(&th_close, reset_worker, NULL));
  while (os_adc_stream_abort(h).code == OS_OK)
    {
      adcs_yield();
    }

  marg.h = h;
  marg.cb = &cl->base;
  marg.res = OS_RESULT_OK;
  TEST_CHECK(adcs_thread_start(&th_mask0, mask0_worker, &marg));
  TEST_CHECK(adcs_thread_wait_timeout(th_mask0, 40u));

  (void)nxsem_post(&cl->release);
  adcs_thread_join(th_mask0);
  adcs_thread_join(th_close);
  adcs_thread_join(th_isr);
  TEST_CHECK(marg.res.code == OS_UNAVAILABLE);
  TEST_CHECK(atomic_load(&cl->canary) == UINT32_C(0x5AA54321));
  (void)nxsem_destroy(&cl->entered);
  (void)nxsem_destroy(&cl->release);
  free(cl);

  /* Re-register for Parts B..E */
  init_fixture(&desc, &cfg, &rt, &hw, "adcs_w3_3b");
  TEST_CHECK(os_adc_stream_register_device(&desc, &hw.base).code == OS_OK);
  hw.dev = hw.base.owner;
  TEST_CHECK(hw.dev == &rt);
  iarg.dev = hw.dev;

  /* Part B: set_listener(h, &cb, 0) in OPEN state drains and returns OS_OK */
  TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);
  cl = (canary_listener *)calloc(1u, sizeof(*cl));
  TEST_CHECK(cl != NULL);
  cl->base.on_event = on_canary_event;
  atomic_store(&cl->canary, UINT32_C(0xA55A1234));
  atomic_store(&cl->block, true);
  TEST_CHECK(nxsem_init(&cl->entered, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&cl->release, 0, 0) == 0);
  TEST_CHECK(os_adc_stream_set_listener(h, &cl->base,
                                        OS_ADC_STREAM_EV_DATA_READY).code == OS_OK);
  TEST_CHECK(adcs_thread_start(&th_isr, isr_once_worker, &iarg));
  TEST_CHECK(nxsem_wait(&cl->entered) == 0);

  marg.h = h;
  marg.cb = &cl->base;
  TEST_CHECK(adcs_thread_start(&th_mask0, mask0_worker, &marg));
  TEST_CHECK(adcs_thread_wait_timeout(th_mask0, 40u));
  (void)nxsem_post(&cl->release);
  adcs_thread_join(th_mask0);
  adcs_thread_join(th_isr);
  TEST_CHECK(marg.res.code == OS_OK);
  TEST_CHECK(atomic_load(&cl->canary) == UINT32_C(0x5AA54321));
  (void)nxsem_destroy(&cl->entered);
  (void)nxsem_destroy(&cl->release);
  free(cl);

  /* Part C: active-session re-registration rejected; succeeds after close */
  memset(&alt_hw, 0, sizeof(alt_hw));
  spin_lock_init(&alt_hw.lock);
  alt_hw.base.ops = &g_mock_ops;
  TEST_CHECK(os_adc_stream_register_device(&desc, &alt_hw.base).code == OS_BUSY);

  /* Part D: close -ECANCELED rollback inside worker thread restores stream_active */
  {
    state_worker_arg sarg;
    adcs_thread_t th_st;

    atomic_store(&hw.block_in_get_cal, true);
    atomic_store(&hw.in_get_cal, false);
    atomic_store(&hw.release_get_cal, false);
    sarg.h = h;
    TEST_CHECK(adcs_thread_start(&th_st, state_worker, &sarg));
    while (!atomic_load(&hw.in_get_cal))
      {
        adcs_yield();
      }

    memset(&carg, 0, sizeof(carg));
    carg.h = h;
    carg.dl = OS_DEADLINE_MS(200);
    carg.inject_cancel = true;
    TEST_CHECK(adcs_thread_start(&th_close, close_worker, &carg));
    adcs_thread_join(th_close);
    TEST_CHECK(carg.worker_hits > 0u && carg.res.code != OS_OK);
    TEST_CHECK(rt.stream_active);

    atomic_store(&hw.release_get_cal, true);
    adcs_thread_join(th_st);
    atomic_store(&hw.block_in_get_cal, false);
  }

  /* Part E: bad context (ISR) rejects thread-only APIs and clears *out */
  g_host_in_isr = true;
  TEST_CHECK(os_adc_stream_get_info(h, &info).code == OS_OK);
  TEST_CHECK(os_adc_stream_get_state(h, &st).code == OS_OK);
  TEST_CHECK(os_adc_stream_abort(h).code == OS_OK);
  {
    static const os_adc_stream_alias k_alias = { "wave_in", false };
    h2.v = UINT32_C(0xDEADBEEF);
    res = os_adc_stream_open(&k_alias, &h2);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC && h2.v == 0u);
    h2.v = UINT32_C(0xDEADBEEF);
    res = os_adc_stream_open_path("/dev/typed/wave_in", &h2);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC && h2.v == 0u);
    h2.v = UINT32_C(0xDEADBEEF);
    res = os_adc_stream_open_device(&desc, &h2);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC && h2.v == 0u);
    TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_adc_stream_set_listener(h, NULL, 0u).code == OS_INVALID_CONTEXT);
    rx.samples_read = 99u;
    res = os_adc_stream_read(h, buf, TEST_HALF_SAMPS, OS_DEADLINE_IMMEDIATE, &rx);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && rx.samples_read == 0u);
  }
  g_host_in_isr = false;

  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_adc_stream_register_device(&desc, &alt_hw.base).code == OS_OK);
  TEST_CHECK(alt_hw.base.owner == &rt);
  TEST_CHECK(hw.base.owner == NULL);
  install_stream_dma_win(alt_hw.ring, sizeof(alt_hw.ring));
  TEST_CHECK(os_adc_stream_open_device(&desc, &h2).code == OS_OK);
  TEST_CHECK(alt_hw.open_ok_calls == 1u);
  TEST_CHECK(os_adc_stream_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);

  os_adc_stream_family_reset();
  return 0;
}

static uint32_t g_adcs_ci_calls;
static uint32_t g_adcs_inv_calls;

static void adcs_test_clean(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static void adcs_test_inv(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  g_adcs_inv_calls++;
}

static void adcs_test_clean_inv(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  g_adcs_ci_calls++;
}

static int test_d1_f02_circular_rx_cache_ops_fail_closed(void)
{
  static const os_cache_ops k_inv_only =
  {
    .clean            = NULL,
    .invalidate       = adcs_test_inv,
    .clean_invalidate = NULL
  };
  static const os_cache_ops k_ci_only =
  {
    .clean            = NULL,
    .invalidate       = NULL,
    .clean_invalidate = adcs_test_clean_inv
  };
  static const os_cache_ops k_full_ops =
  {
    .clean            = adcs_test_clean,
    .invalidate       = adcs_test_inv,
    .clean_invalidate = adcs_test_clean_inv
  };
  os_device_desc desc;
  os_adc_stream_family_config_t cfg;
  os_adc_stream_dev rt;
  mock_adcs_hw hw;
  os_memory_window win;
  os_memory_topology topo;
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_result res;
  uint32_t c;

  os_adc_stream_family_reset();
  init_fixture(&desc, &cfg, &rt, &hw, "adcs_d1_f02");
  TEST_CHECK(os_adc_stream_register_device(&desc, &hw.base).code == OS_OK);

  /* Cases 0..3 MUST fail closed with OS_CONFIG_CONFLICT:
   *  0: WB + cache_ops == NULL
   *  1: WB + missing clean/clean_invalidate (invalidate-only)
   *  2: WB + missing invalidate (clean_invalidate-only)
   *  3: WT + cache_ops == NULL
   */
  for (c = 0u; c < 4u; c++)
    {
      os_dma_reset();
      memset(&win, 0, sizeof(win));
      win.name = "ADCS_CACHED_RING";
      win.cpu_base = (uintptr_t)hw.ring;
      win.dma_base = (uintptr_t)hw.ring;
      win.size = sizeof(hw.ring);
      win.master_mask = UINT64_C(1) << 1;
      win.access = OS_MEMORY_ACCESS_RW;
      win.cache_policy = (c == 3u) ? OS_CACHE_POLICY_WRITE_THROUGH
                                   : OS_CACHE_POLICY_WRITE_BACK;
      win.cache_line_bytes = 32u;

      memset(&topo, 0, sizeof(topo));
      topo.windows = &win;
      topo.window_count = 1u;
      topo.cache_ops = (c == 1u) ? &k_inv_only
                     : (c == 2u) ? &k_ci_only
                                 : NULL;
      TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

      h = OS_ADC_STREAM_INVALID;
      res = os_adc_stream_open_device(&desc, &h);
      TEST_CHECK(res.code == OS_CONFIG_CONFLICT &&
                 res.domain == OS_DOMAIN_MEMORY &&
                 h.v == 0u);
      TEST_CHECK(hw.start_calls == 0u);
      TEST_CHECK(hw.close_calls == hw.open_ok_calls && !hw.is_open);
    }

  /* Positive: WB + complete cache_ops opens cleanly & performs clean_inv */
  os_dma_reset();
  memset(&win, 0, sizeof(win));
  win.name = "ADCS_CACHED_RING";
  win.cpu_base = (uintptr_t)hw.ring;
  win.dma_base = (uintptr_t)hw.ring;
  win.size = sizeof(hw.ring);
  win.master_mask = UINT64_C(1) << 1;
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  win.cache_line_bytes = 32u;
  memset(&topo, 0, sizeof(topo));
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = &k_full_ops;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  g_adcs_ci_calls = 0u;
  TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(g_adcs_ci_calls == 1u && hw.start_calls == 1u);
  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  os_adc_stream_family_reset();
  os_dma_reset();
  return 0;
}

int main(void)
{
  if (test_w3_adcs_1_isr_notify_vs_family_reset_no_uaf() != 0)
    {
      return 1;
    }

  if (test_w3_adcs_2_opening_isolation_during_start_and_rollback() != 0)
    {
      return 1;
    }

  if (test_w3_adcs_3_mask0_drain_rereg_and_bad_ctx() != 0)
    {
      return 1;
    }

  if (test_d1_f02_circular_rx_cache_ops_fail_closed() != 0)
    {
      return 1;
    }

  printf("PASS: test_adc_stream_family\n");
  return 0;
}
