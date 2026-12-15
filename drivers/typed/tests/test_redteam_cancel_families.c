/* Red-Team Cancel/Reset Regression Test Suite for Stateful Typed Families
 *
 * Covers 100% of Specialist #2's bugs (S2-BUG-01 .. S2-BUG-12) and
 * regression cases (REGR-01 .. REGR-03) under Clang ASan with deterministic
 * -ECANCELED semaphore/mutex fault injection (<host_fault_inject.h>).
 */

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
#include <drivers/typed/tests/host_netdev_bridge.h>
#include <drivers/typed/tests/host_wqueue.h>
#include <drivers/typed/tests/host_runtime.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/adc.h>
#include <nuttx/typed/adc_stream.h>
#include <nuttx/typed/backend/adc.h>
#include <nuttx/typed/backend/adc_storage.h>
#include <nuttx/typed/backend/adc_stream.h>
#include <nuttx/typed/backend/adc_stream_storage.h>
#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/backend/can_storage.h>
#include <nuttx/typed/backend/crc.h>
#include <nuttx/typed/backend/crc_storage.h>
#include <nuttx/typed/backend/dac.h>
#include <nuttx/typed/backend/dac_storage.h>
#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/backend/display_storage.h>
#include <nuttx/typed/backend/eth.h>
#include <nuttx/typed/backend/eth_storage.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <nuttx/typed/backend/gfx2d.h>
#include <nuttx/typed/backend/gfx2d_storage.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/backend/input.h>
#include <nuttx/typed/backend/input_storage.h>
#include <nuttx/typed/backend/jpeg.h>
#include <nuttx/typed/backend/jpeg_storage.h>
#include <nuttx/typed/backend/pwm.h>
#include <nuttx/typed/backend/pwm_storage.h>
#include <nuttx/typed/backend/rng.h>
#include <nuttx/typed/backend/rng_storage.h>
#include <nuttx/typed/backend/rtc.h>
#include <nuttx/typed/backend/rtc_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/timer_storage.h>
#include <nuttx/typed/backend/wdt.h>
#include <nuttx/typed/backend/wdt_storage.h>
#include <nuttx/typed/can.h>
#include <nuttx/typed/crc.h>
#include <nuttx/typed/dac.h>
#include <nuttx/typed/display.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/eth.h>
#include <nuttx/typed/gfx2d.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/input.h>
#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/rng.h>
#include <nuttx/typed/rtc.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/wdt.h>

#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef ECANCELED
#  define ECANCELED 105
#endif

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          host_fault_inject_reset(); \
          return 1; \
        } \
    } \
  while (0)

/* =========================================================================
 * Portable Host Threading & Lock-Free Test Barriers
 *
 * Test barriers intentionally avoid nxsem_wait* so they never consume
 * fault-injection tokens targeted at the driver under test.
 * =========================================================================
 */

#ifdef _WIN32
typedef HANDLE test_thread_t;
typedef DWORD  test_thread_ret_t;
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
  DWORD r = WaitForSingleObject(t, 15000u);
  CloseHandle(t);
  return r == WAIT_OBJECT_0;
}

static void test_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t test_thread_t;
typedef void     *test_thread_ret_t;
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

static bool wait_flag_true(const atomic_bool *flag, uint32_t timeout_ms)
{
  uint64_t end = os_typed_now_ns() + (uint64_t)timeout_ms * UINT64_C(1000000);
  uint32_t spins = 0u;
  while (!atomic_load(flag))
    {
      if (os_typed_now_ns() >= end)
        {
          return false;
        }
      if (spins < 4096u)
        {
          spins++;
#ifdef _WIN32
          SwitchToThread();
#else
          usleep(50u);
#endif
        }
      else
        {
          test_sleep_ms(1u);
        }
    }
  return true;
}

static os_device_desc make_dev_desc(const char *name,
                                    os_family_kind family,
                                    void *runtime,
                                    void *fcfg)
{
  os_device_desc d;
  memset(&d, 0, sizeof(d));
  d.name = name;
  d.compatible = "test,mock";
  d.family = family;
  d.state = OS_DEVICE_STATE_READY;
  d.runtime = (uint8_t *)runtime;
  d.family_config = (uint8_t *)fcfg;
  return d;
}

/* =========================================================================
 * Shared DMA Topology & Synthetic 8x8 Grayscale JPEG Builder
 * =========================================================================
 */

#define TEST_MASTER_DAC     1u
#define TEST_MASTER_DISPLAY 2u
#define TEST_MASTER_GFX2D   3u
#define TEST_MASTER_JPEG    4u
#define TEST_CACHE_LINE     32u

static _Alignas(64) uint8_t g_test_dma_arena[65536];

static void noop_cache_op(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static const os_cache_ops g_test_cache_ops =
{
  .clean            = noop_cache_op,
  .invalidate       = noop_cache_op,
  .clean_invalidate = noop_cache_op
};

static int setup_shared_dma_topology(void)
{
  static os_memory_window wins[1];
  static os_dma_heap_desc heaps[1];
  os_memory_topology topo;
  uint64_t mask = (UINT64_C(1) << TEST_MASTER_DAC) |
                  (UINT64_C(1) << TEST_MASTER_DISPLAY) |
                  (UINT64_C(1) << TEST_MASTER_GFX2D) |
                  (UINT64_C(1) << TEST_MASTER_JPEG);

  os_dma_reset();
  memset(wins, 0, sizeof(wins));
  memset(heaps, 0, sizeof(heaps));
  memset(&topo, 0, sizeof(topo));

  wins[0].name = "TEST_SRAM";
  wins[0].cpu_base = (uintptr_t)g_test_dma_arena;
  wins[0].dma_base = (uintptr_t)g_test_dma_arena;
  wins[0].size = sizeof(g_test_dma_arena);
  wins[0].master_mask = mask;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = TEST_CACHE_LINE;

  heaps[0].name = "test_heap";
  heaps[0].cpu_base = (uintptr_t)g_test_dma_arena;
  heaps[0].dma_base = (uintptr_t)g_test_dma_arena;
  heaps[0].size = sizeof(g_test_dma_arena);
  heaps[0].master_mask = mask;
  heaps[0].preference = (uint8_t)OS_DMA_HEAP_ONCHIP_FAST;

  topo.windows = wins;
  topo.window_count = 1u;
  topo.heaps = heaps;
  topo.heap_count = 1u;
  topo.cache_ops = &g_test_cache_ops;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

static size_t build_min_gray8x8_jpeg(uint8_t *out, size_t cap)
{
  size_t n = 0u;
  size_t i;

  if (cap < 160u)
    {
      return 0u;
    }

  /* SOI */
  out[n++] = 0xFFu;
  out[n++] = 0xD8u;

  /* DQT (8-bit, 64 bytes) */
  out[n++] = 0xFFu;
  out[n++] = 0xDBu;
  out[n++] = 0x00u;
  out[n++] = 67u;
  out[n++] = 0x00u;
  for (i = 0u; i < 64u; i++)
    {
      out[n++] = 16u;
    }

  /* SOF0: 8x8, 1 component (GRAY) */
  out[n++] = 0xFFu;
  out[n++] = 0xC0u;
  out[n++] = 0x00u;
  out[n++] = 11u;
  out[n++] = 8u;
  out[n++] = 0x00u;
  out[n++] = 8u;
  out[n++] = 0x00u;
  out[n++] = 8u;
  out[n++] = 1u;
  out[n++] = 1u;
  out[n++] = 0x11u;
  out[n++] = 0u;

  /* DHT (DC table 0 + AC table 0) */
  out[n++] = 0xFFu;
  out[n++] = 0xC4u;
  out[n++] = 0x00u;
  out[n++] = 38u;
  out[n++] = 0x00u;
  out[n++] = 1u;
  for (i = 0u; i < 15u; i++)
    {
      out[n++] = 0u;
    }
  out[n++] = 0x00u;
  out[n++] = 0x10u;
  out[n++] = 1u;
  for (i = 0u; i < 15u; i++)
    {
      out[n++] = 0u;
    }
  out[n++] = 0x00u;

  /* SOS */
  out[n++] = 0xFFu;
  out[n++] = 0xDAu;
  out[n++] = 0x00u;
  out[n++] = 8u;
  out[n++] = 1u;
  out[n++] = 1u;
  out[n++] = 0x00u;
  out[n++] = 0u;
  out[n++] = 63u;
  out[n++] = 0u;

  /* Payload + EOI */
  out[n++] = 0x12u;
  out[n++] = 0x34u;
  out[n++] = 0xFFu;
  out[n++] = 0xD9u;
  return n;
}

/* =========================================================================
 * SECTION 1: T2-STACK-WAITER (S2-BUG-01 .. S2-BUG-08)
 * Stack-local waiter drain under -ECANCELED injection (zero stack UAF).
 * =========================================================================
 */

/* --- S2-BUG-01: timer_wait_common stack-local waiter --- */

typedef struct s1_timer_mock
{
  os_timer_backend base;
  atomic_uint      open_count;
  atomic_uint      close_count;
  atomic_uint      start_count;
  atomic_uint      stop_count;
} s1_timer_mock;

static os_result s1_timer_open(os_timer_backend *hw)
{
  s1_timer_mock *m = OS_CONTAINER_OF(hw, s1_timer_mock, base);
  atomic_fetch_add(&m->open_count, 1u);
  return OS_RESULT_OK;
}

static os_result s1_timer_close(os_timer_backend *hw)
{
  s1_timer_mock *m = OS_CONTAINER_OF(hw, s1_timer_mock, base);
  atomic_fetch_add(&m->close_count, 1u);
  return OS_RESULT_OK;
}

static os_result s1_timer_start(os_timer_backend *hw,
                                os_timer_mode active_mode,
                                uint64_t period_ns,
                                uint64_t *out_actual_period_ns)
{
  s1_timer_mock *m = OS_CONTAINER_OF(hw, s1_timer_mock, base);
  (void)active_mode;
  atomic_fetch_add(&m->start_count, 1u);
  if (out_actual_period_ns != NULL)
    {
      *out_actual_period_ns = period_ns;
    }
  return OS_RESULT_OK;
}

static os_result s1_timer_stop(os_timer_backend *hw)
{
  s1_timer_mock *m = OS_CONTAINER_OF(hw, s1_timer_mock, base);
  atomic_fetch_add(&m->stop_count, 1u);
  return OS_RESULT_OK;
}

static os_result s1_timer_get_counter(os_timer_backend *hw,
                                      uint64_t *out_ticks,
                                      uint64_t *out_ns)
{
  (void)hw;
  if (out_ticks != NULL)
    {
      *out_ticks = 0u;
    }
  if (out_ns != NULL)
    {
      *out_ns = 0u;
    }
  return OS_RESULT_OK;
}

static const os_timer_backend_ops g_s1_timer_ops =
{
  .open        = s1_timer_open,
  .close       = s1_timer_close,
  .start       = s1_timer_start,
  .stop        = s1_timer_stop,
  .get_counter = s1_timer_get_counter
};

typedef struct s1_timer_wait_ctx
{
  os_timer    h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_timer_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_timer_wait_worker(void *arg)
{
  s1_timer_wait_ctx *ctx = (s1_timer_wait_ctx *)arg;
  os_timer_event ev;
  memset(&ev, 0, sizeof(ev));
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_timer_wait(ctx->h, &ev, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug01_timer_stack_waiter_cancel(void)
{
  os_timer_dev dev_store;
  os_timer_family_config_t fcfg;
  os_device_desc desc;
  s1_timer_mock mock;
  os_timer h = OS_TIMER_INVALID;
  uint32_t total_hits = 0u;
  uint32_t round;

  os_timer_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  fcfg.mode = OS_TIMER_MODE_PERIODIC;
  fcfg.initial_period_ns = UINT64_C(1000000);
  fcfg.trgo = OS_TIMER_TRGO_NONE;

  mock.base.ops = &g_s1_timer_ops;
  mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
  mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
  mock.base.info.timer_clk_hz = 1000000u;
  mock.base.info.tick_hz = 1000000u;
  mock.base.info.counter_bits = 32u;
  mock.base.info.trgo = OS_TIMER_TRGO_NONE;

  desc = make_dev_desc("timer0", OS_FAMILY_TIMER, &dev_store, &fcfg);
  TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_timer_start(h).code == OS_OK);

  /* Race stack-local waiter under -ECANCELED against expire ISR & abort */
  {
    uint32_t worker_hits = 0u;

    for (round = 0u; round < 16u; round++)
      {
        s1_timer_wait_ctx wctx;
        test_thread_t th;

        memset(&wctx, 0, sizeof(wctx));
        wctx.h = h;
        wctx.inject_count = 2u;
        atomic_store(&wctx.started, false);

        host_fault_inject_reset();
        TEST_CHECK(test_thread_start(&th, s1_timer_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        if ((round & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }

        if ((round & 1u) == 0u)
          {
            os_timer_hw_notify_expire(&mock.base, false);
          }
        else
          {
            (void)os_timer_abort(h);
          }

        TEST_CHECK(test_thread_join(th));
        worker_hits += wctx.worker_hits;
        host_fault_inject_reset();

        TEST_CHECK(wctx.res.code == OS_OK ||
                   wctx.res.code == OS_CANCELLED ||
                   wctx.res.code == OS_TIMEOUT ||
                   wctx.res.code == OS_IO_ERROR);
      }

    TEST_CHECK(worker_hits > 0u);
    total_hits += worker_hits;
  }

  /* Final round: family_reset while waiter blocked under -ECANCELED */
  {
    s1_timer_wait_ctx wctx;
    test_thread_t th;

    memset(&wctx, 0, sizeof(wctx));
    wctx.h = h;
    wctx.inject_count = 0u;
    atomic_store(&wctx.started, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&th, s1_timer_wait_worker, &wctx));
    TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
    test_sleep_ms(2u);
    host_fault_inject_sem_wait_err(-ECANCELED, 3u);
    os_timer_family_reset();
    TEST_CHECK(test_thread_join(th));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-02: CAN contended TX / ctrl quiesce / drain waiters --- */

typedef struct s1_can_mock
{
  os_can_backend base;
  os_can_dev    *dev;
  spinlock_t     lock;
  os_can_frame   rx_ring[8];
  atomic_bool    tx_full;
  atomic_bool    in_set_mode;
  atomic_bool    release_set_mode;
  atomic_uint    open_count;
  atomic_uint    close_count;
  atomic_uint    shutdown_count;
} s1_can_mock;

static os_result s1_can_open(os_can_backend *hw)
{
  s1_can_mock *m = OS_CONTAINER_OF(hw, s1_can_mock, base);
  atomic_fetch_add(&m->open_count, 1u);
  return OS_RESULT_OK;
}

static os_result s1_can_start(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s1_can_close(os_can_backend *hw, os_deadline deadline)
{
  s1_can_mock *m = OS_CONTAINER_OF(hw, s1_can_mock, base);
  (void)deadline;
  atomic_fetch_add(&m->close_count, 1u);
  return OS_RESULT_OK;
}

static os_result s1_can_tx_try_enqueue(os_can_backend *hw,
                                       const os_can_frame *frame)
{
  s1_can_mock *m = OS_CONTAINER_OF(hw, s1_can_mock, base);
  (void)frame;
  if (atomic_load(&m->tx_full))
    {
      return os_typed_res(OS_BUSY, OS_DOMAIN_CAN, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static bool s1_can_tx_is_idle(os_can_backend *hw)
{
  s1_can_mock *m = OS_CONTAINER_OF(hw, s1_can_mock, base);
  return !atomic_load(&m->tx_full);
}

static os_result s1_can_set_mode(os_can_backend *hw, os_can_mode mode)
{
  s1_can_mock *m = OS_CONTAINER_OF(hw, s1_can_mock, base);
  (void)mode;
  atomic_store(&m->in_set_mode, true);
  while (!atomic_load(&m->release_set_mode))
    {
      test_sleep_ms(1u);
    }
  return OS_RESULT_OK;
}

static os_result s1_can_shutdown(os_can_backend *hw)
{
  s1_can_mock *m = OS_CONTAINER_OF(hw, s1_can_mock, base);
  atomic_fetch_add(&m->shutdown_count, 1u);
  return OS_RESULT_OK;
}

static const os_can_backend_ops g_s1_can_ops =
{
  .open           = s1_can_open,
  .start          = s1_can_start,
  .close          = s1_can_close,
  .tx_try_enqueue = s1_can_tx_try_enqueue,
  .tx_is_idle     = s1_can_tx_is_idle,
  .set_mode       = s1_can_set_mode,
  .shutdown       = s1_can_shutdown
};

typedef struct s1_can_op_ctx
{
  os_can      h;
  int         kind; /* 0 = send, 1 = drain, 2 = set_mode */
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_can_op_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_can_op_worker(void *arg)
{
  s1_can_op_ctx *ctx = (s1_can_op_ctx *)arg;
  os_can_frame f;
  memset(&f, 0, sizeof(f));
  f.id = 0x123u;
  f.len = 4u;

  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      ctx->res = os_can_send(ctx->h, &f, OS_DEADLINE_MS(200));
    }
  else if (ctx->kind == 1)
    {
      ctx->res = os_can_drain(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      ctx->res = os_can_set_mode(ctx->h, OS_CAN_MODE_INTERNAL_LOOPBACK);
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug02_can_stack_waiter_cancel(void)
{
  os_can_dev dev_store;
  os_can_family_config_t fcfg;
  os_device_desc desc;
  s1_can_mock mock;
  os_can h = OS_CAN_INVALID;
  uint32_t total_hits = 0u;
  uint32_t round;

  os_can_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);

  fcfg.nominal_bps = 500000u;
  fcfg.rx_ring_buf = mock.rx_ring;
  fcfg.sw_rx_ring_frames = 8u;
  fcfg.max_payload_bytes = 8u;
  fcfg.initial_mode = OS_CAN_MODE_NORMAL;
  mock.base.ops = &g_s1_can_ops;

  desc = make_dev_desc("can0", OS_FAMILY_CAN, &dev_store, &fcfg);
  mock.dev = (os_can_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
  TEST_CHECK(mock.dev != NULL);
  TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

  /* (a) Contended TX lock waiter (tx_lock_waiters) + drain waiter under -ECANCELED */
  {
    uint32_t tx2_hits = 0u;
    uint32_t drn_hits = 0u;

    for (round = 0u; round < 6u; round++)
      {
        s1_can_op_ctx tx1;
        s1_can_op_ctx tx2;
        s1_can_op_ctx drn;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;

        memset(&tx1, 0, sizeof(tx1));
        memset(&tx2, 0, sizeof(tx2));
        memset(&drn, 0, sizeof(drn));
        tx1.h = h;
        tx1.kind = 0;
        tx1.inject_count = 0u;
        tx2.h = h;
        tx2.kind = 0;
        tx2.inject_count = 2u;
        drn.h = h;
        drn.kind = 1;
        drn.inject_count = 2u;
        atomic_store(&mock.tx_full, true);

        host_fault_inject_reset();
        TEST_CHECK(test_thread_start(&t1, s1_can_op_worker, &tx1));
        TEST_CHECK(wait_flag_true(&tx1.started, 1000u));
        test_sleep_ms(2u);

        /* Worker threads inject -ECANCELED into tx_lock_waiters and drain_waiters */
        TEST_CHECK(test_thread_start(&t2, s1_can_op_worker, &tx2));
        TEST_CHECK(test_thread_start(&t3, s1_can_op_worker, &drn));
        TEST_CHECK(wait_flag_true(&tx2.started, 1000u));
        TEST_CHECK(wait_flag_true(&drn.started, 1000u));
        test_sleep_ms(2u);

        atomic_store(&mock.tx_full, false);
        if ((round & 1u) == 0u)
          {
            os_can_backend_notify_tx_space(mock.dev, 1u);
          }
        else
          {
            (void)os_can_abort(h);
          }

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        tx2_hits += tx2.worker_hits;
        drn_hits += drn.worker_hits;
        host_fault_inject_reset();
      }

    TEST_CHECK(tx2_hits > 0u);
    TEST_CHECK(drn_hits > 0u);
    total_hits += tx2_hits + drn_hits;
  }

  /* (b) Contended ctrl_waiters under -ECANCELED + family_reset */
  {
    s1_can_op_ctx c1;
    s1_can_op_ctx c2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&c1, 0, sizeof(c1));
    memset(&c2, 0, sizeof(c2));
    c1.h = h;
    c1.kind = 2;
    c1.inject_count = 0u;
    c2.h = h;
    c2.kind = 2;
    c2.inject_count = 2u;
    atomic_store(&mock.in_set_mode, false);
    atomic_store(&mock.release_set_mode, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_can_op_worker, &c1));
    TEST_CHECK(wait_flag_true(&mock.in_set_mode, 1000u));

    TEST_CHECK(test_thread_start(&t2, s1_can_op_worker, &c2));
    TEST_CHECK(wait_flag_true(&c2.started, 1000u));
    test_sleep_ms(2u);

    atomic_store(&mock.release_set_mode, true);
    host_fault_inject_sem_wait_err(-ECANCELED, 3u);
    os_can_family_reset();

    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(c2.worker_hits > 0u);
    total_hits += c2.worker_hits + host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-03: display wait_linked_seq_waiter under -ECANCELED --- */

typedef struct s1_disp_mock
{
  os_display_backend base;
  atomic_bool        hold_start;
  atomic_bool        in_start;
  atomic_bool        release_start;
  atomic_uint        open_count;
  atomic_uint        close_count;
  atomic_uint        stop_count;
} s1_disp_mock;

static os_result s1_disp_session_open(os_display_backend *b)
{
  s1_disp_mock *m = OS_CONTAINER_OF(b, s1_disp_mock, base);
  atomic_fetch_add(&m->open_count, 1u);
  return OS_RESULT_OK;
}

static void s1_disp_session_close(os_display_backend *b)
{
  s1_disp_mock *m = OS_CONTAINER_OF(b, s1_disp_mock, base);
  atomic_fetch_add(&m->close_count, 1u);
}

static os_result s1_disp_start_scanout(os_display_backend *b,
                                       const os_display_layer_hw *layers,
                                       uint32_t layer_count,
                                       uint32_t bg)
{
  s1_disp_mock *m = OS_CONTAINER_OF(b, s1_disp_mock, base);
  (void)layers;
  (void)layer_count;
  (void)bg;
  if (atomic_load(&m->hold_start))
    {
      atomic_store(&m->in_start, true);
      while (!atomic_load(&m->release_start))
        {
          test_sleep_ms(1u);
        }
    }
  return OS_RESULT_OK;
}

static os_result s1_disp_stop_scanout(os_display_backend *b,
                                      os_deadline deadline)
{
  s1_disp_mock *m = OS_CONTAINER_OF(b, s1_disp_mock, base);
  (void)deadline;
  atomic_fetch_add(&m->stop_count, 1u);
  return OS_RESULT_OK;
}

static os_result s1_disp_submit_layers(os_display_backend *b,
                                       const os_display_layer_hw *layers,
                                       uint32_t layer_count)
{
  (void)b;
  (void)layers;
  (void)layer_count;
  return OS_RESULT_OK;
}

static const os_display_backend_ops g_s1_disp_ops =
{
  .session_open  = s1_disp_session_open,
  .session_close = s1_disp_session_close,
  .start_scanout = s1_disp_start_scanout,
  .stop_scanout  = s1_disp_stop_scanout,
  .submit_layers = s1_disp_submit_layers
};

static void init_s1_disp_mock(s1_disp_mock *m, os_display_family_config_t *fcfg)
{
  memset(m, 0, sizeof(*m));
  memset(fcfg, 0, sizeof(*fcfg));
  fcfg->default_brightness_ppm = OS_DISPLAY_BRIGHTNESS_MAX_PPM;
  fcfg->power_on_blank_frames = 0u;

  m->base.ops = &g_s1_disp_ops;
  m->base.dma_master_id = TEST_MASTER_DISPLAY;
  m->base.info.width = 64u;
  m->base.info.height = 64u;
  m->base.info.default_format = OS_PIXEL_FMT_RGB565;
  m->base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  m->base.info.max_layers = 1u;
  m->base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  m->base.info.fb_align_bytes = 32u;
}

typedef struct s1_disp_wait_ctx
{
  os_display  h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_disp_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_disp_wait_worker(void *arg)
{
  s1_disp_wait_ctx *ctx = (s1_disp_wait_ctx *)arg;
  uint64_t seq = 0u;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_display_wait_vsync(ctx->h, &seq, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug03_display_stack_waiter_cancel(void)
{
  os_display_dev dev_store;
  os_display_family_config_t fcfg;
  os_device_desc desc;
  s1_disp_mock mock;
  os_display h = OS_DISPLAY_INVALID;
  uint32_t total_hits = 0u;
  uint32_t round;

  os_display_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&dev_store, 0, sizeof(dev_store));
  init_s1_disp_mock(&mock, &fcfg);
  desc = make_dev_desc("disp0", OS_FAMILY_DISPLAY, &dev_store, &fcfg);

  TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(200)).code == OS_OK);

  {
    uint32_t worker_hits = 0u;

    for (round = 0u; round < 14u; round++)
      {
        s1_disp_wait_ctx wctx;
        test_thread_t th;

        memset(&wctx, 0, sizeof(wctx));
        wctx.h = h;
        wctx.inject_count = 2u;
        atomic_store(&wctx.started, false);

        host_fault_inject_reset();
        TEST_CHECK(test_thread_start(&th, s1_disp_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        if ((round & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }

        if ((round & 1u) == 0u)
          {
            os_display_backend_on_vsync(&mock.base);
          }
        else
          {
            (void)os_display_abort(h);
          }

        TEST_CHECK(test_thread_join(th));
        worker_hits += wctx.worker_hits;
        host_fault_inject_reset();

        TEST_CHECK(wctx.res.code == OS_OK ||
                   wctx.res.code == OS_CANCELLED ||
                   wctx.res.code == OS_TIMEOUT ||
                   wctx.res.code == OS_IO_ERROR);
      }

    TEST_CHECK(worker_hits > 0u);
    total_hits += worker_hits;
  }

  /* Final round: family_reset detaches waiter under -ECANCELED */
  {
    s1_disp_wait_ctx wctx;
    test_thread_t th;

    memset(&wctx, 0, sizeof(wctx));
    wctx.h = h;
    wctx.inject_count = 0u;
    atomic_store(&wctx.started, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&th, s1_disp_wait_worker, &wctx));
    TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
    test_sleep_ms(2u);
    host_fault_inject_sem_wait_err(-ECANCELED, 3u);
    os_display_family_reset();
    TEST_CHECK(test_thread_join(th));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-04: gfx2d contended HW owner / close waiter + family_reset --- */

typedef struct s1_gfx_mock
{
  os_gfx2d_backend base;
  atomic_bool      async_pending;
  atomic_bool      in_start;
  atomic_uint      abort_calls;
  atomic_uint      session_close_calls;
} s1_gfx_mock;

static os_result s1_gfx_session_open(os_gfx2d_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s1_gfx_session_close(os_gfx2d_backend *b)
{
  s1_gfx_mock *m = OS_CONTAINER_OF(b, s1_gfx_mock, base);
  atomic_fetch_add(&m->session_close_calls, 1u);
}

static os_result s1_gfx_start(os_gfx2d_backend *b, const os_gfx2d_hw_op *op)
{
  s1_gfx_mock *m = OS_CONTAINER_OF(b, s1_gfx_mock, base);
  (void)op;
  atomic_store(&m->in_start, true);
  if (atomic_load(&m->async_pending))
    {
      return os_typed_res(OS_PENDING, OS_DOMAIN_GFX2D, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result s1_gfx_abort_hw(os_gfx2d_backend *b)
{
  s1_gfx_mock *m = OS_CONTAINER_OF(b, s1_gfx_mock, base);
  atomic_fetch_add(&m->abort_calls, 1u);
  return OS_RESULT_OK;
}

static const os_gfx2d_backend_ops g_s1_gfx_ops =
{
  .session_open  = s1_gfx_session_open,
  .session_close = s1_gfx_session_close,
  .start         = s1_gfx_start,
  .abort_hw      = s1_gfx_abort_hw
};

typedef struct s1_gfx_fill_ctx
{
  os_gfx2d    h;
  os_surface *dst;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_gfx_fill_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_gfx_fill_worker(void *arg)
{
  s1_gfx_fill_ctx *ctx = (s1_gfx_fill_ctx *)arg;
  os_rect r = { 0u, 0u, 8u, 8u };
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_gfx2d_fill(ctx->h, ctx->dst, r, 0xFF112233u,
                           OS_DEADLINE_MS(300));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct s1_gfx_close_ctx
{
  os_gfx2d    h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_gfx_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_gfx_close_worker(void *arg)
{
  s1_gfx_close_ctx *ctx = (s1_gfx_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_gfx2d_close(ctx->h, OS_DEADLINE_MS(300));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug04_gfx2d_stack_waiter_cancel(void)
{
  os_gfx2d_dev dev_store;
  os_gfx2d_family_config_t fcfg;
  os_device_desc desc;
  s1_gfx_mock mock;
  os_gfx2d g1 = OS_GFX2D_INVALID;
  os_gfx2d g2 = OS_GFX2D_INVALID;
  os_surface surf;
  os_surface_spec spec;
  uint32_t total_hits = 0u;

  os_gfx2d_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  mock.base.ops = &g_s1_gfx_ops;
  mock.base.dma_master_id = TEST_MASTER_GFX2D;
  mock.base.info.caps = OS_GFX2D_CAP_FILL;
  mock.base.info.supported_src_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  mock.base.info.supported_dst_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  mock.base.info.clock_hz = 100000000u;
  mock.base.info.max_width = 256u;
  mock.base.info.max_height = 256u;
  mock.base.info.surface_align_bytes = 32u;
  mock.base.info.src_align_bytes = 4u;

  desc = make_dev_desc("gfx0", OS_FAMILY_GFX2D, &dev_store, &fcfg);
  TEST_CHECK(os_gfx2d_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&desc, &g1).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&desc, &g2).code == OS_OK);

  memset(&spec, 0, sizeof(spec));
  spec.width = 16u;
  spec.height = 16u;
  spec.format = OS_PIXEL_FMT_RGB565;
  TEST_CHECK(os_gfx2d_surface_wrap(g1, g_test_dma_arena, 2048u, 64u, &spec,
                                   &surf).code == OS_OK);

  /* Subtest A: Contended HW owner waiter (g2 waiting on g1) under -ECANCELED */
  {
    s1_gfx_fill_ctx f1;
    s1_gfx_fill_ctx f2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&f1, 0, sizeof(f1));
    memset(&f2, 0, sizeof(f2));
    f1.h = g1;
    f1.dst = &surf;
    f1.inject_count = 0u;
    f2.h = g2;
    f2.dst = &surf;
    f2.inject_count = 2u;
    atomic_store(&mock.async_pending, true);
    atomic_store(&mock.in_start, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_gfx_fill_worker, &f1));
    TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
    test_sleep_ms(2u);

    TEST_CHECK(test_thread_start(&t2, s1_gfx_fill_worker, &f2));
    TEST_CHECK(wait_flag_true(&f2.started, 1000u));
    test_sleep_ms(2u);

    /* Release g1 so hw_owner handover races with g2's -ECANCELED */
    atomic_store(&mock.async_pending, false);
    os_gfx2d_backend_on_done(&mock.base, OS_RESULT_OK);

    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(f2.worker_hits > 0u);
    total_hits += f2.worker_hits;
    host_fault_inject_reset();
  }

  /* Subtest B: close_waiter under -ECANCELED + rollback + family_reset cw drain */
  {
    s1_gfx_fill_ctx f1;
    s1_gfx_close_ctx c1;
    test_thread_t t1;
    test_thread_t tc;

    memset(&f1, 0, sizeof(f1));
    memset(&c1, 0, sizeof(c1));
    f1.h = g1;
    f1.dst = &surf;
    f1.inject_count = 0u;
    c1.h = g1;
    c1.inject_count = 2u;
    atomic_store(&mock.async_pending, true);
    atomic_store(&mock.in_start, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_gfx_fill_worker, &f1));
    TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
    test_sleep_ms(2u);

    TEST_CHECK(test_thread_start(&tc, s1_gfx_close_worker, &c1));
    TEST_CHECK(wait_flag_true(&c1.started, 1000u));
    test_sleep_ms(2u);

    os_gfx2d_backend_on_done(&mock.base, OS_RESULT_OK);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(tc));
    TEST_CHECK(c1.worker_hits > 0u);
    total_hits += c1.worker_hits;
    host_fault_inject_reset();

    /* Now exercise family_reset Phase B close_waiter under -ECANCELED */
    memset(&f1, 0, sizeof(f1));
    f1.h = g2;
    f1.dst = &surf;
    atomic_store(&mock.async_pending, true);
    atomic_store(&mock.in_start, false);
    TEST_CHECK(test_thread_start(&t1, s1_gfx_fill_worker, &f1));
    TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
    test_sleep_ms(2u);

    host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    os_gfx2d_family_reset();
    TEST_CHECK(test_thread_join(t1));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-05: jpeg contended HW owner / close waiter + family_reset --- */

typedef struct s1_jpeg_mock
{
  os_jpeg_backend base;
  atomic_bool     hold_decode;
  atomic_bool     in_decode;
  atomic_bool     release_decode;
  atomic_uint     abort_calls;
  atomic_uint     session_close_calls;
} s1_jpeg_mock;

static os_result s1_jpeg_session_open(os_jpeg_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s1_jpeg_session_close(os_jpeg_backend *b)
{
  s1_jpeg_mock *m = OS_CONTAINER_OF(b, s1_jpeg_mock, base);
  atomic_fetch_add(&m->session_close_calls, 1u);
}

static os_result s1_jpeg_decode_rgb(os_jpeg_backend *b,
                                    const os_jpeg_decode_rgb_req *req,
                                    os_deadline deadline)
{
  s1_jpeg_mock *m = OS_CONTAINER_OF(b, s1_jpeg_mock, base);
  (void)req;
  (void)deadline;

  if (atomic_load(&m->hold_decode))
    {
      atomic_store(&m->in_decode, true);
      while (!atomic_load(&m->release_decode))
        {
          if (os_jpeg_backend_is_cancelled(b))
            {
              test_sleep_ms(2u);
              return os_typed_res(OS_CANCELLED, OS_DOMAIN_JPEG, 0u, 0u);
            }
          test_sleep_ms(1u);
        }
    }
  return OS_RESULT_OK;
}

static os_result s1_jpeg_abort_hw(os_jpeg_backend *b)
{
  s1_jpeg_mock *m = OS_CONTAINER_OF(b, s1_jpeg_mock, base);
  atomic_fetch_add(&m->abort_calls, 1u);
  return OS_RESULT_OK;
}

static const os_jpeg_backend_ops g_s1_jpeg_ops =
{
  .session_open  = s1_jpeg_session_open,
  .session_close = s1_jpeg_session_close,
  .decode_rgb    = s1_jpeg_decode_rgb,
  .abort_hw      = s1_jpeg_abort_hw
};

typedef struct s1_jpeg_dec_ctx
{
  os_jpeg        h;
  const uint8_t *src;
  size_t         src_len;
  os_surface    *dst;
  uint32_t       inject_count;
  uint32_t       worker_hits;
  atomic_bool    started;
  os_result      res;
} s1_jpeg_dec_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_jpeg_dec_worker(void *arg)
{
  s1_jpeg_dec_ctx *ctx = (s1_jpeg_dec_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_jpeg_decode(ctx->h, ctx->src, ctx->src_len, ctx->dst, NULL,
                            OS_DEADLINE_MS(300));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct s1_jpeg_close_ctx
{
  os_jpeg     h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_jpeg_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_jpeg_close_worker(void *arg)
{
  s1_jpeg_close_ctx *ctx = (s1_jpeg_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_jpeg_close(ctx->h, OS_DEADLINE_MS(300));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug05_jpeg_stack_waiter_cancel(void)
{
  os_jpeg_dev dev_store;
  os_jpeg_family_config_t fcfg;
  os_device_desc desc;
  s1_jpeg_mock mock;
  os_jpeg j1 = OS_JPEG_INVALID;
  os_jpeg j2 = OS_JPEG_INVALID;
  os_surface surf;
  os_surface_spec spec;
  uint8_t jpg[160];
  size_t jpg_len;
  uint32_t total_hits = 0u;

  os_jpeg_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  jpg_len = build_min_gray8x8_jpeg(jpg, sizeof(jpg));
  TEST_CHECK(jpg_len > 0u);

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  mock.base.ops = &g_s1_jpeg_ops;
  mock.base.mode = OS_JPEG_BACKEND_DIRECT_RGB;
  mock.base.dma_master_id = TEST_MASTER_JPEG;
  mock.base.info.caps = OS_JPEG_CAP_DECODE | OS_JPEG_CAP_CHROMA_GRAY |
                        OS_JPEG_CAP_DIRECT_RGB_DMA;
  mock.base.info.supported_pixel_formats =
    OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  mock.base.info.clock_hz = 100000000u;
  mock.base.info.max_width = 256u;
  mock.base.info.max_height = 256u;
  mock.base.info.surface_align_bytes = 32u;
  mock.base.info.src_align_bytes = 1u;

  desc = make_dev_desc("jpeg0", OS_FAMILY_JPEG, &dev_store, &fcfg);
  TEST_CHECK(os_jpeg_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&desc, &j1).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&desc, &j2).code == OS_OK);

  memset(&spec, 0, sizeof(spec));
  spec.width = 8u;
  spec.height = 8u;
  spec.format = OS_PIXEL_FMT_RGB565;
  TEST_CHECK(os_jpeg_surface_wrap(j1, g_test_dma_arena, 2048u, 32u, &spec,
                                  &surf).code == OS_OK);

  /* Subtest A: Contended HW owner waiter (j2 waiting on j1) under -ECANCELED */
  {
    s1_jpeg_dec_ctx d1;
    s1_jpeg_dec_ctx d2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&d1, 0, sizeof(d1));
    memset(&d2, 0, sizeof(d2));
    d1.h = j1;
    d1.src = jpg;
    d1.src_len = jpg_len;
    d1.dst = &surf;
    d1.inject_count = 0u;
    d2 = d1;
    d2.h = j2;
    d2.inject_count = 2u;

    atomic_store(&mock.hold_decode, true);
    atomic_store(&mock.in_decode, false);
    atomic_store(&mock.release_decode, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_jpeg_dec_worker, &d1));
    TEST_CHECK(wait_flag_true(&mock.in_decode, 1000u));

    TEST_CHECK(test_thread_start(&t2, s1_jpeg_dec_worker, &d2));
    TEST_CHECK(wait_flag_true(&d2.started, 1000u));
    test_sleep_ms(2u);

    atomic_store(&mock.release_decode, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(d2.worker_hits > 0u);
    total_hits += d2.worker_hits;
    host_fault_inject_reset();
  }

  /* Subtest B: close_waiter under -ECANCELED + family_reset Phase B cw drain */
  {
    s1_jpeg_dec_ctx d1;
    s1_jpeg_close_ctx c1;
    test_thread_t t1;
    test_thread_t tc;

    memset(&d1, 0, sizeof(d1));
    memset(&c1, 0, sizeof(c1));
    d1.h = j1;
    d1.src = jpg;
    d1.src_len = jpg_len;
    d1.dst = &surf;
    d1.inject_count = 0u;
    c1.h = j1;
    c1.inject_count = 2u;

    atomic_store(&mock.hold_decode, true);
    atomic_store(&mock.in_decode, false);
    atomic_store(&mock.release_decode, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_jpeg_dec_worker, &d1));
    TEST_CHECK(wait_flag_true(&mock.in_decode, 1000u));

    TEST_CHECK(test_thread_start(&tc, s1_jpeg_close_worker, &c1));
    TEST_CHECK(wait_flag_true(&c1.started, 1000u));
    test_sleep_ms(2u);

    atomic_store(&mock.release_decode, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(tc));
    TEST_CHECK(c1.worker_hits > 0u);
    total_hits += c1.worker_hits;
    host_fault_inject_reset();

    /* Exercise family_reset Phase B close_waiter under -ECANCELED */
    d1.h = j2;
    atomic_store(&mock.hold_decode, true);
    atomic_store(&mock.in_decode, false);
    atomic_store(&mock.release_decode, false);
    TEST_CHECK(test_thread_start(&t1, s1_jpeg_dec_worker, &d1));
    TEST_CHECK(wait_flag_true(&mock.in_decode, 1000u));

    host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    os_jpeg_family_reset();
    TEST_CHECK(test_thread_join(t1));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-06: rtc wait_alarm + close_waiter + family_reset --- */

typedef struct s1_rtc_mock
{
  os_rtc_backend base;
  atomic_uint    delay_ms;
  atomic_bool    in_get_time;
  atomic_bool    hold_get_time;
  atomic_bool    release_get_time;
  atomic_uint    cancel_alarm_calls;
} s1_rtc_mock;

static os_result s1_rtc_get_time(os_rtc_backend *b,
                                 os_rtc_time *out,
                                 os_deadline deadline)
{
  s1_rtc_mock *m = OS_CONTAINER_OF(b, s1_rtc_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);
  (void)deadline;

  atomic_store(&m->in_get_time, true);
  if (atomic_load(&m->hold_get_time))
    {
      while (!atomic_load(&m->release_get_time))
        {
          test_sleep_ms(1u);
        }
    }
  else if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  memset(out, 0, sizeof(*out));
  out->year = 2026u;
  out->month = 12u;
  out->day = 8u;
  out->hour = 12u;
  out->minute = 0u;
  out->second = 0u;
  out->weekday = 2u;
  return OS_RESULT_OK;
}

static os_result s1_rtc_set_time(os_rtc_backend *b,
                                 const os_rtc_time *t,
                                 os_deadline deadline)
{
  (void)b;
  (void)t;
  (void)deadline;
  return OS_RESULT_OK;
}

static os_result s1_rtc_set_alarm(os_rtc_backend *b,
                                  uint8_t alarm_id,
                                  const os_rtc_alarm_config *cfg,
                                  os_deadline deadline,
                                  bool *out_already_due)
{
  (void)b;
  (void)alarm_id;
  (void)cfg;
  (void)deadline;
  if (out_already_due != NULL)
    {
      *out_already_due = false;
    }
  return OS_RESULT_OK;
}

static os_result s1_rtc_cancel_alarm(os_rtc_backend *b,
                                     uint8_t alarm_id,
                                     os_deadline deadline)
{
  s1_rtc_mock *m = OS_CONTAINER_OF(b, s1_rtc_mock, base);
  (void)alarm_id;
  (void)deadline;
  atomic_fetch_add(&m->cancel_alarm_calls, 1u);
  return OS_RESULT_OK;
}

static const os_rtc_backend_ops g_s1_rtc_ops =
{
  .get_time     = s1_rtc_get_time,
  .set_time     = s1_rtc_set_time,
  .set_alarm    = s1_rtc_set_alarm,
  .cancel_alarm = s1_rtc_cancel_alarm
};

typedef struct s1_rtc_worker_ctx
{
  os_rtc      h;
  int         kind; /* 0 = wait_alarm, 1 = get_time, 2 = close */
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_rtc_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_rtc_worker(void *arg)
{
  s1_rtc_worker_ctx *ctx = (s1_rtc_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      os_rtc_alarm_event ev;
      memset(&ev, 0, sizeof(ev));
      ctx->res = os_rtc_wait_alarm(ctx->h, OS_RTC_EV_ALARM_0, &ev,
                                   OS_DEADLINE_MS(200));
    }
  else if (ctx->kind == 1)
    {
      os_rtc_time t;
      memset(&t, 0, sizeof(t));
      ctx->res = os_rtc_get_time(ctx->h, &t, OS_DEADLINE_MS(300));
    }
  else
    {
      ctx->res = os_rtc_close(ctx->h, OS_DEADLINE_MS(300));
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct s1_reset_spurious_ctx
{
  void       (*reset_fn)(void);
  uint32_t     inject_count;
  uint32_t     worker_hits;
  atomic_bool  started;
  atomic_bool  done;
} s1_reset_spurious_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_reset_spurious_worker(void *arg)
{
  s1_reset_spurious_ctx *ctx = (s1_reset_spurious_ctx *)arg;
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(0, ctx->inject_count);
  atomic_store(&ctx->started, true);
  ctx->reset_fn();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug06_rtc_stack_waiter_cancel(void)
{
  os_rtc_dev dev_store;
  os_rtc_family_config_t fcfg;
  os_device_desc desc;
  s1_rtc_mock mock;
  os_rtc h = OS_RTC_INVALID;
  uint32_t total_hits = 0u;
  uint32_t round;

  os_rtc_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  mock.base.ops = &g_s1_rtc_ops;
  mock.base.info.caps = OS_RTC_CAP_ALARM;
  mock.base.info.clock_source = OS_RTC_CLK_LSE;
  mock.base.info.clock_hz = 32768u;
  mock.base.info.min_year = 2000u;
  mock.base.info.max_year = 2099u;
  mock.base.info.alarm_count = 1u;
  mock.base.initial_calendar_valid = true;

  desc = make_dev_desc("rtc0", OS_FAMILY_RTC, &dev_store, &fcfg);
  TEST_CHECK(os_rtc_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);

  /* Subtest A: wait_alarm stack waiter under -ECANCELED vs on_alarm / abort */
  {
    uint32_t alarm_hits = 0u;

    for (round = 0u; round < 10u; round++)
      {
        s1_rtc_worker_ctx wctx;
        test_thread_t th;

        memset(&wctx, 0, sizeof(wctx));
        wctx.h = h;
        wctx.kind = 0;
        wctx.inject_count = 2u;

        host_fault_inject_reset();
        TEST_CHECK(test_thread_start(&th, s1_rtc_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        if ((round & 1u) == 0u)
          {
            test_sleep_ms(1u);
            os_rtc_backend_on_alarm(&mock.base, 0u);
          }
        else
          {
            (void)os_rtc_abort(h);
          }

        TEST_CHECK(test_thread_join(th));
        alarm_hits += wctx.worker_hits;
        host_fault_inject_reset();
      }

    TEST_CHECK(alarm_hits > 0u);
    total_hits += alarm_hits;
  }

  /* Subtest B: close_waiter under -ECANCELED + family_reset close_waiter */
  {
    s1_rtc_worker_ctx gctx;
    s1_rtc_worker_ctx cctx;
    test_thread_t tg;
    test_thread_t tc;

    memset(&gctx, 0, sizeof(gctx));
    memset(&cctx, 0, sizeof(cctx));
    gctx.h = h;
    gctx.kind = 1;
    gctx.inject_count = 0u;
    cctx.h = h;
    cctx.kind = 2;
    cctx.inject_count = 2u;
    atomic_store(&mock.in_get_time, false);
    atomic_store(&mock.hold_get_time, true);
    atomic_store(&mock.release_get_time, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&tg, s1_rtc_worker, &gctx));
    TEST_CHECK(wait_flag_true(&mock.in_get_time, 1000u));

    TEST_CHECK(test_thread_start(&tc, s1_rtc_worker, &cctx));
    TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
    test_sleep_ms(2u);

    atomic_store(&mock.release_get_time, true);
    TEST_CHECK(test_thread_join(tg));
    TEST_CHECK(test_thread_join(tc));
    TEST_CHECK(cctx.worker_hits > 0u);
    total_hits += cctx.worker_hits;
    host_fault_inject_reset();

    /* Re-open if closed, then test family_reset close_waiter under -ECANCELED */
    if (cctx.res.code == OS_OK)
      {
        TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);
      }

    memset(&gctx, 0, sizeof(gctx));
    gctx.h = h;
    gctx.kind = 1;
    atomic_store(&mock.hold_get_time, false);
    atomic_store(&mock.delay_ms, 4u);
    atomic_store(&mock.in_get_time, false);

    TEST_CHECK(test_thread_start(&tg, s1_rtc_worker, &gctx));
    TEST_CHECK(wait_flag_true(&mock.in_get_time, 1000u));

    host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    os_rtc_family_reset();
    TEST_CHECK(test_thread_join(tg));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  /* Subtest C (W2-RTC-P2-1 / P2-2): Phase-B spurious OS_OK + non-blocking sibling open */
  {
    os_rtc hsib = OS_RTC_INVALID;
    s1_rtc_worker_ctx gctx;
    s1_rtc_worker_ctx cctx;
    test_thread_t tg;
    test_thread_t tc;
    uint32_t tries;

    mock.base.owner = NULL;
    memset(&dev_store, 0, sizeof(dev_store));
    atomic_store(&mock.delay_ms, 0u);
    atomic_store(&mock.hold_get_time, true);
    atomic_store(&mock.in_get_time, false);
    atomic_store(&mock.release_get_time, false);
    TEST_CHECK(os_rtc_register_device(&desc, &mock.base).code == OS_OK);
    TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);

    memset(&gctx, 0, sizeof(gctx));
    memset(&cctx, 0, sizeof(cctx));
    gctx.h = h;
    gctx.kind = 1;
    cctx.h = h;
    cctx.kind = 2;
    TEST_CHECK(test_thread_start(&tg, s1_rtc_worker, &gctx));
    TEST_CHECK(wait_flag_true(&mock.in_get_time, 1000u));
    TEST_CHECK(test_thread_start(&tc, s1_rtc_worker, &cctx));
    TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
    for (tries = 0u; tries < 200u; tries++)
      {
        os_rtc_state st;
        if (os_rtc_get_state(h, &st).code == OS_NOT_FOUND)
          {
            break;
          }
        test_sleep_ms(1u);
      }
    TEST_CHECK(tries < 200u);
    TEST_CHECK(os_rtc_open_device(&desc, &hsib).code == OS_OK);
    TEST_CHECK(os_rtc_close(hsib, OS_DEADLINE_MS(200)).code == OS_OK);
    atomic_store(&mock.release_get_time, true);
    TEST_CHECK(test_thread_join(tg));
    TEST_CHECK(test_thread_join(tc));

    TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);
    memset(&gctx, 0, sizeof(gctx));
    gctx.h = h;
    gctx.kind = 1;
    atomic_store(&mock.hold_get_time, true);
    atomic_store(&mock.delay_ms, 0u);
    atomic_store(&mock.in_get_time, false);
    atomic_store(&mock.release_get_time, false);
    TEST_CHECK(test_thread_start(&tg, s1_rtc_worker, &gctx));
    TEST_CHECK(wait_flag_true(&mock.in_get_time, 1000u));
    {
      s1_reset_spurious_ctx rctx;
      test_thread_t tr;

      memset(&rctx, 0, sizeof(rctx));
      rctx.reset_fn = os_rtc_family_reset;
      rctx.inject_count = 3u;
      TEST_CHECK(test_thread_start(&tr, s1_reset_spurious_worker, &rctx));
      TEST_CHECK(wait_flag_true(&rctx.started, 1000u));
      test_sleep_ms(12u);
      TEST_CHECK(!atomic_load(&rctx.done));
      atomic_store(&mock.release_get_time, true);
      TEST_CHECK(test_thread_join(tg));
      TEST_CHECK(test_thread_join(tr));
      TEST_CHECK(rctx.worker_hits == 3u);
      total_hits += rctx.worker_hits;
    }
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-07: crc close_waiter + family_reset under -ECANCELED --- */

typedef struct s1_crc_mock
{
  os_crc_backend base;
  atomic_uint    delay_ms;
  atomic_bool    in_op;
  atomic_bool    hold_op;
  atomic_bool    release_op;
  atomic_uint    session_close_calls;
} s1_crc_mock;

static os_result s1_crc_session_open(os_crc_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s1_crc_session_close(os_crc_backend *b)
{
  s1_crc_mock *m = OS_CONTAINER_OF(b, s1_crc_mock, base);
  atomic_fetch_add(&m->session_close_calls, 1u);
}

static os_result s1_crc_accumulate(os_crc_backend *b,
                                   const os_crc_config *cfg,
                                   uint32_t init_state,
                                   const uint8_t *data,
                                   size_t len,
                                   uint32_t *out_state)
{
  s1_crc_mock *m = OS_CONTAINER_OF(b, s1_crc_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);
  (void)cfg;
  (void)data;
  (void)len;

  atomic_store(&m->in_op, true);
  if (atomic_load(&m->hold_op))
    {
      while (!atomic_load(&m->release_op))
        {
          test_sleep_ms(1u);
        }
    }
  else if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  *out_state = init_state ^ 0xA5A5A5A5u;
  return OS_RESULT_OK;
}

static const os_crc_backend_ops g_s1_crc_ops =
{
  .session_open  = s1_crc_session_open,
  .session_close = s1_crc_session_close,
  .accumulate    = s1_crc_accumulate
};

typedef struct s1_crc_worker_ctx
{
  os_crc      h;
  int         kind; /* 0 = compute, 1 = close */
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_crc_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_crc_worker(void *arg)
{
  s1_crc_worker_ctx *ctx = (s1_crc_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      static const uint8_t payload[16] = { 1u, 2u, 3u, 4u };
      os_crc_config cfg;
      uint32_t out = 0u;
      (void)os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg);
      ctx->res = os_crc_compute_timed(ctx->h, &cfg, payload, sizeof(payload),
                                      &out, OS_DEADLINE_MS(300));
    }
  else
    {
      ctx->res = os_crc_close(ctx->h, OS_DEADLINE_MS(300));
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug07_crc_stack_waiter_cancel(void)
{
  os_crc_dev dev_store;
  os_crc_family_config_t fcfg;
  os_device_desc desc;
  s1_crc_mock mock;
  os_crc h = OS_CRC_INVALID;
  uint32_t total_hits = 0u;

  os_crc_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  mock.base.ops = &g_s1_crc_ops;
  mock.base.info.width_mask = OS_CRC_WIDTH_BIT(32);
  mock.base.info.caps = OS_CRC_CAP_CUSTOM_POLY | OS_CRC_CAP_CUSTOM_INIT |
                        OS_CRC_CAP_REFLECT_IN;
  mock.base.info.default_poly = UINT32_C(0x04C11DB7);
  mock.base.info.default_init = UINT32_C(0xFFFFFFFF);
  mock.base.info.clock_hz = 100000000u;

  desc = make_dev_desc("crc0", OS_FAMILY_CRC, &dev_store, &fcfg);
  TEST_CHECK(os_crc_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_crc_open_device(&desc, &h).code == OS_OK);

  /* Subtest A: os_crc_close close_waiter under -ECANCELED */
  {
    s1_crc_worker_ctx wop;
    s1_crc_worker_ctx wcl;
    test_thread_t t1;
    test_thread_t t2;

    memset(&wop, 0, sizeof(wop));
    memset(&wcl, 0, sizeof(wcl));
    wop.h = h;
    wop.kind = 0;
    wop.inject_count = 0u;
    wcl.h = h;
    wcl.kind = 1;
    wcl.inject_count = 2u;
    atomic_store(&mock.in_op, false);
    atomic_store(&mock.hold_op, true);
    atomic_store(&mock.release_op, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_crc_worker, &wop));
    TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));

    TEST_CHECK(test_thread_start(&t2, s1_crc_worker, &wcl));
    TEST_CHECK(wait_flag_true(&wcl.started, 1000u));
    test_sleep_ms(2u);

    atomic_store(&mock.release_op, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(wcl.worker_hits > 0u);
    total_hits += wcl.worker_hits;
    host_fault_inject_reset();

    if (wcl.res.code != OS_OK)
      {
        TEST_CHECK(os_crc_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      }
    TEST_CHECK(os_crc_open_device(&desc, &h).code == OS_OK);
  }

  /* Subtest B: os_crc_family_reset Phase B close_waiter under -ECANCELED */
  {
    s1_crc_worker_ctx wop;
    test_thread_t t1;

    memset(&wop, 0, sizeof(wop));
    wop.h = h;
    wop.kind = 0;
    atomic_store(&mock.hold_op, false);
    atomic_store(&mock.delay_ms, 4u);
    atomic_store(&mock.in_op, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_crc_worker, &wop));
    TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));

    host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    os_crc_family_reset();
    TEST_CHECK(test_thread_join(t1));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  /* Subtest C (W2-CRC-P2-1): Phase-B spurious OS_OK drain without stack UAF */
  {
    s1_crc_worker_ctx wop;
    s1_reset_spurious_ctx rctx;
    test_thread_t t1;
    test_thread_t tr;

    mock.base.owner = NULL;
    memset(&dev_store, 0, sizeof(dev_store));
    atomic_store(&mock.hold_op, true);
    atomic_store(&mock.delay_ms, 0u);
    atomic_store(&mock.in_op, false);
    atomic_store(&mock.release_op, false);
    TEST_CHECK(os_crc_register_device(&desc, &mock.base).code == OS_OK);
    TEST_CHECK(os_crc_open_device(&desc, &h).code == OS_OK);

    memset(&wop, 0, sizeof(wop));
    wop.h = h;
    wop.kind = 0;
    TEST_CHECK(test_thread_start(&t1, s1_crc_worker, &wop));
    TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));

    memset(&rctx, 0, sizeof(rctx));
    rctx.reset_fn = os_crc_family_reset;
    rctx.inject_count = 3u;
    TEST_CHECK(test_thread_start(&tr, s1_reset_spurious_worker, &rctx));
    TEST_CHECK(wait_flag_true(&rctx.started, 1000u));
    test_sleep_ms(12u);
    TEST_CHECK(!atomic_load(&rctx.done));
    atomic_store(&mock.release_op, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(tr));
    TEST_CHECK(rctx.worker_hits == 3u);
    total_hits += rctx.worker_hits;
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-08: rng close_waiter + family_reset under -ECANCELED --- */

typedef struct s1_rng_mock
{
  os_rng_backend base;
  atomic_uint    delay_ms;
  atomic_bool    in_op;
  atomic_bool    hold_op;
  atomic_bool    release_op;
  atomic_uint    session_close_calls;
} s1_rng_mock;

static os_result s1_rng_session_open(os_rng_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s1_rng_session_close(os_rng_backend *b)
{
  s1_rng_mock *m = OS_CONTAINER_OF(b, s1_rng_mock, base);
  atomic_fetch_add(&m->session_close_calls, 1u);
}

static os_result s1_rng_generate(os_rng_backend *b,
                                 uint8_t *buf,
                                 size_t len,
                                 os_deadline deadline,
                                 os_rng_slice_diag *diag)
{
  s1_rng_mock *m = OS_CONTAINER_OF(b, s1_rng_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);
  (void)deadline;
  if (diag != NULL)
    {
      diag->seed_errors = 0u;
      diag->clock_errors = 0u;
    }

  atomic_store(&m->in_op, true);
  if (atomic_load(&m->hold_op))
    {
      while (!atomic_load(&m->release_op))
        {
          test_sleep_ms(1u);
        }
    }
  else if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  memset(buf, 0x5Au, len);
  return OS_RESULT_OK;
}

static const os_rng_backend_ops g_s1_rng_ops =
{
  .session_open  = s1_rng_session_open,
  .session_close = s1_rng_session_close,
  .generate      = s1_rng_generate
};

typedef struct s1_rng_worker_ctx
{
  os_rng      h;
  int         kind; /* 0 = fill, 1 = close */
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s1_rng_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL s1_rng_worker(void *arg)
{
  s1_rng_worker_ctx *ctx = (s1_rng_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      uint8_t out[16];
      ctx->res = os_rng_fill(ctx->h, out, sizeof(out), OS_DEADLINE_MS(300));
    }
  else
    {
      ctx->res = os_rng_close(ctx->h, OS_DEADLINE_MS(300));
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug08_rng_stack_waiter_cancel(void)
{
  os_rng_dev dev_store;
  os_rng_family_config_t fcfg;
  os_device_desc desc;
  s1_rng_mock mock;
  os_rng h = OS_RNG_INVALID;
  uint32_t total_hits = 0u;

  os_rng_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  mock.base.ops = &g_s1_rng_ops;
  mock.base.info.caps = OS_RNG_CAP_TRNG;
  mock.base.info.clock_hz = 48000000u;
  mock.base.info.word_bytes = 4u;

  desc = make_dev_desc("rng0", OS_FAMILY_RNG, &dev_store, &fcfg);
  TEST_CHECK(os_rng_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_rng_open_device(&desc, &h).code == OS_OK);

  /* Subtest A: os_rng_close close_waiter under -ECANCELED */
  {
    s1_rng_worker_ctx wop;
    s1_rng_worker_ctx wcl;
    test_thread_t t1;
    test_thread_t t2;

    memset(&wop, 0, sizeof(wop));
    memset(&wcl, 0, sizeof(wcl));
    wop.h = h;
    wop.kind = 0;
    wop.inject_count = 0u;
    wcl.h = h;
    wcl.kind = 1;
    wcl.inject_count = 2u;
    atomic_store(&mock.in_op, false);
    atomic_store(&mock.hold_op, true);
    atomic_store(&mock.release_op, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_rng_worker, &wop));
    TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));

    TEST_CHECK(test_thread_start(&t2, s1_rng_worker, &wcl));
    TEST_CHECK(wait_flag_true(&wcl.started, 1000u));
    test_sleep_ms(2u);

    atomic_store(&mock.release_op, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(wcl.worker_hits > 0u);
    total_hits += wcl.worker_hits;
    host_fault_inject_reset();

    if (wcl.res.code != OS_OK)
      {
        TEST_CHECK(os_rng_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      }
    TEST_CHECK(os_rng_open_device(&desc, &h).code == OS_OK);
  }

  /* Subtest B: os_rng_family_reset Phase B close_waiter under -ECANCELED */
  {
    s1_rng_worker_ctx wop;
    test_thread_t t1;

    memset(&wop, 0, sizeof(wop));
    wop.h = h;
    wop.kind = 0;
    atomic_store(&mock.hold_op, false);
    atomic_store(&mock.delay_ms, 4u);
    atomic_store(&mock.in_op, false);

    host_fault_inject_reset();
    TEST_CHECK(test_thread_start(&t1, s1_rng_worker, &wop));
    TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));

    host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    os_rng_family_reset();
    TEST_CHECK(test_thread_join(t1));
    total_hits += host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
  }

  /* Subtest C (W2-RNG-P2-1): Phase-B spurious OS_OK drain without stack UAF */
  {
    s1_rng_worker_ctx wop;
    s1_reset_spurious_ctx rctx;
    test_thread_t t1;
    test_thread_t tr;

    mock.base.owner = NULL;
    memset(&dev_store, 0, sizeof(dev_store));
    atomic_store(&mock.hold_op, true);
    atomic_store(&mock.delay_ms, 0u);
    atomic_store(&mock.in_op, false);
    atomic_store(&mock.release_op, false);
    TEST_CHECK(os_rng_register_device(&desc, &mock.base).code == OS_OK);
    TEST_CHECK(os_rng_open_device(&desc, &h).code == OS_OK);

    memset(&wop, 0, sizeof(wop));
    wop.h = h;
    wop.kind = 0;
    TEST_CHECK(test_thread_start(&t1, s1_rng_worker, &wop));
    TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));

    memset(&rctx, 0, sizeof(rctx));
    rctx.reset_fn = os_rng_family_reset;
    rctx.inject_count = 3u;
    TEST_CHECK(test_thread_start(&tr, s1_reset_spurious_worker, &rctx));
    TEST_CHECK(wait_flag_true(&rctx.started, 1000u));
    test_sleep_ms(12u);
    TEST_CHECK(!atomic_load(&rctx.done));
    atomic_store(&mock.release_op, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(tr));
    TEST_CHECK(rctx.worker_hits == 3u);
    total_hits += rctx.worker_hits;
  }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* =========================================================================
 * SECTION 2: T2-DISPLAY-CLOSE (S2-BUG-09)
 * os_display_close() failure under -ECANCELED must roll back via
 * os_typed_session_cancel_close() rather than wedging in OS_CANCELLED.
 * =========================================================================
 */

typedef struct s2_disp_power_ctx
{
  os_display  h;
  atomic_bool started;
  os_result   res;
} s2_disp_power_ctx;

static test_thread_ret_t TEST_THREAD_CALL s2_disp_power_worker(void *arg)
{
  s2_disp_power_ctx *ctx = (s2_disp_power_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_display_set_power(ctx->h, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(500));
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug09_display_close_cancel_rollback(void)
{
  os_display_dev dev_store;
  os_display_family_config_t fcfg;
  os_device_desc desc;
  s1_disp_mock mock;
  os_display h = OS_DISPLAY_INVALID;
  os_display_state st;
  os_result res;
  uint32_t hits_a;
  uint32_t hits_b;

  os_display_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&dev_store, 0, sizeof(dev_store));
  init_s1_disp_mock(&mock, &fcfg);
  desc = make_dev_desc("disp_s2_09", OS_FAMILY_DISPLAY, &dev_store, &fcfg);

  TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);

  /* Subtest A: Directly inject -ECANCELED on op_lock acquire inside os_display_close()
   * (active_ops == 0 so wait_quiesce returns immediately and op_lock hits -ECANCELED).
   */
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 1u);
  res = os_display_close(h, OS_DEADLINE_MS(200));
  hits_a = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(res.code != OS_OK);
  TEST_CHECK(hits_a >= 1u);

  /* Must NOT be wedged in OS_CANCELLED: subsequent ops & close must succeed! */
  memset(&st, 0, sizeof(st));
  TEST_CHECK(os_display_get_state(h, &st).code == OS_OK);
  TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Subtest B: Hold op_lock via slow in-flight display op, cancel os_display_close()
   * under -ECANCELED, and verify session rolls back cleanly.
   */
  TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);
  {
    s2_disp_power_ctx pctx;
    test_thread_t th;

    memset(&pctx, 0, sizeof(pctx));
    pctx.h = h;
    atomic_store(&mock.hold_start, true);
    atomic_store(&mock.in_start, false);
    atomic_store(&mock.release_start, false);

    TEST_CHECK(test_thread_start(&th, s2_disp_power_worker, &pctx));
    TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 1u);
    res = os_display_close(h, OS_DEADLINE_MS(500));
    hits_b = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(res.code != OS_OK);
    TEST_CHECK(hits_b >= 1u);

    atomic_store(&mock.release_start, true);
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(pctx.res.code == OS_CANCELLED);
  }

  /* Verify rollback: subsequent op and normal close MUST succeed */
  TEST_CHECK(os_display_get_state(h, &st).code == OS_OK);
  TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  os_display_family_reset();
  return 0;
}

/* =========================================================================
 * SECTION 3: T2-DAC-RACE (S2-BUG-10A + REGR-01)
 * Strict mock state machine racing open_device (succeed & fail) +
 * stream_start + close against os_dac_family_reset() under -ECANCELED.
 * =========================================================================
 */

typedef struct s3_dac_mock
{
  os_dac_backend base;
  spinlock_t     lock;
  atomic_bool    fail_next_open;
  atomic_uint    open_delay_ms;
  atomic_bool    in_open;
  bool           is_open;
  bool           is_streaming;
  uint32_t       open_ok_count;
  uint32_t       open_fail_count;
  uint32_t       close_count;
  uint32_t       stream_start_count;
  uint32_t       stream_stop_count;
  uint32_t       close_after_failed_open;
  uint32_t       stop_after_close;
  uint32_t       double_close;
  uint32_t       double_stop;
  uint32_t       close_during_open;
} s3_dac_mock;

static os_result s3_dac_open(os_dac_backend *hw, uint8_t *out_cal_mask)
{
  s3_dac_mock *m = OS_CONTAINER_OF(hw, s3_dac_mock, base);
  uint32_t dms = atomic_load(&m->open_delay_ms);
  irqstate_t flags;

  atomic_store(&m->in_open, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_open, false);
  if (atomic_load(&m->fail_next_open))
    {
      m->open_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_DAC, 0u,
                          (uint32_t)OS_DAC_ERR_HW_FAULT);
    }

  m->is_open = true;
  m->open_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  if (out_cal_mask != NULL)
    {
      *out_cal_mask = 0u;
    }
  return OS_RESULT_OK;
}

static os_result s3_dac_close(os_dac_backend *hw, os_deadline deadline)
{
  s3_dac_mock *m = OS_CONTAINER_OF(hw, s3_dac_mock, base);
  irqstate_t flags;
  (void)deadline;

  flags = spin_lock_irqsave(&m->lock);
  if (atomic_load(&m->in_open))
    {
      m->close_during_open++;
    }
  if (!m->is_open)
    {
      if (m->close_count >= m->open_ok_count && m->open_fail_count > 0u)
        {
          m->close_after_failed_open++;
        }
      else
        {
          m->double_close++;
        }
    }
  else
    {
      m->is_open = false;
    }
  m->close_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s3_dac_write_raw(os_dac_backend *hw,
                                  uint8_t channel,
                                  uint32_t raw_code)
{
  (void)hw;
  (void)channel;
  (void)raw_code;
  return OS_RESULT_OK;
}

static os_result s3_dac_stream_start(os_dac_backend *hw,
                                     uint8_t channel,
                                     bool dual,
                                     uintptr_t bus_addr,
                                     uint32_t count,
                                     os_dac_stream_mode mode)
{
  s3_dac_mock *m = OS_CONTAINER_OF(hw, s3_dac_mock, base);
  irqstate_t flags;
  (void)channel;
  (void)dual;
  (void)bus_addr;
  (void)count;
  (void)mode;

  flags = spin_lock_irqsave(&m->lock);
  m->is_streaming = true;
  m->stream_start_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s3_dac_stream_stop(os_dac_backend *hw, os_deadline deadline)
{
  s3_dac_mock *m = OS_CONTAINER_OF(hw, s3_dac_mock, base);
  irqstate_t flags;
  (void)deadline;

  flags = spin_lock_irqsave(&m->lock);
  if (!m->is_open)
    {
      m->stop_after_close++;
    }
  if (!m->is_streaming)
    {
      m->double_stop++;
    }
  else
    {
      m->is_streaming = false;
    }
  m->stream_stop_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s3_dac_shutdown(os_dac_backend *hw)
{
  s3_dac_mock *m = OS_CONTAINER_OF(hw, s3_dac_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  if (atomic_load(&m->in_open))
    {
      m->close_during_open++;
    }
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_dac_backend_ops g_s3_dac_ops =
{
  .open         = s3_dac_open,
  .close        = s3_dac_close,
  .write_raw    = s3_dac_write_raw,
  .stream_start = s3_dac_stream_start,
  .stream_stop  = s3_dac_stream_stop,
  .shutdown     = s3_dac_shutdown
};

typedef struct s3_dac_open_ctx
{
  const os_device_desc *desc;
  os_dac                h;
  atomic_bool           started;
  os_result             res;
} s3_dac_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL s3_dac_open_worker(void *arg)
{
  s3_dac_open_ctx *ctx = (s3_dac_open_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_dac_open_device(ctx->desc, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct s3_dac_close_ctx
{
  os_dac      h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s3_dac_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s3_dac_close_worker(void *arg)
{
  s3_dac_close_ctx *ctx = (s3_dac_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_dac_close(ctx->h, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug10a_regr01_dac_open_stream_close_reset_race(void)
{
  os_dac_dev dev_store;
  os_dac_family_config_t fcfg;
  os_device_desc desc;
  s3_dac_mock mock;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_dac_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.full_scale_code = 4095u;
  fcfg.vref_mv = 3300u;
  fcfg.stream_sample_hz = 48000u;
  fcfg.max_stream_samples = 256u;
  fcfg.caps = OS_DAC_CAP_DMA_STREAM;
  fcfg.output_modes_packed = (uint32_t)OS_DAC_OUTPUT_BUFFERED;
  fcfg.resolution_bits = 12u;
  fcfg.channel_count = 1u;
  fcfg.stream_channel_mask = 1u;
  fcfg.dma_master_id = TEST_MASTER_DAC;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s3_dac_ops;

  /* Part (a): 40+ iterations of open_device (succeed & fail) vs family_reset */
  for (i = 0u; i < 44u; i++)
    {
      s3_dac_open_ctx octx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      desc = make_dev_desc("dac0", OS_FAMILY_DAC, &dev_store, &fcfg);
      TEST_CHECK(os_dac_register_device(&desc, &mock.base).code == OS_OK);

      memset(&octx, 0, sizeof(octx));
      octx.desc = &desc;
      octx.h = OS_DAC_INVALID;
      atomic_store(&mock.fail_next_open, (i & 1u) != 0u);
      atomic_store(&mock.open_delay_ms, 1u);
      atomic_store(&mock.in_open, false);

      host_fault_inject_reset();
      TEST_CHECK(test_thread_start(&th, s3_dac_open_worker, &octx));
      if ((i % 3u) != 0u)
        {
          (void)wait_flag_true(&mock.in_open, 100u);
        }
      else
        {
          TEST_CHECK(wait_flag_true(&octx.started, 1000u));
        }

      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_dac_family_reset();
      TEST_CHECK(test_thread_join(th));
      total_hits += host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }

  /* Part (b): 40+ iterations of stream_start + os_dac_close vs family_reset */
  {
    close_worker_hits = 0u;

    for (i = 0u; i < 44u; i++)
      {
        s3_dac_close_ctx cctx;
        test_thread_t th;
        os_dac h = OS_DAC_INVALID;

        memset(&dev_store, 0, sizeof(dev_store));
        desc = make_dev_desc("dac0", OS_FAMILY_DAC, &dev_store, &fcfg);
        TEST_CHECK(os_dac_register_device(&desc, &mock.base).code == OS_OK);

        atomic_store(&mock.fail_next_open, false);
        atomic_store(&mock.open_delay_ms, 0u);
        TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
        TEST_CHECK(os_dac_stream_start_u16(h, 0u,
                                           (const uint16_t *)g_test_dma_arena,
                                           64u,
                                           OS_DAC_STREAM_CIRCULAR).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.inject_count = 2u;

        host_fault_inject_reset();
        TEST_CHECK(test_thread_start(&th, s3_dac_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 8u)
          {
            test_sleep_ms(2u);
          }
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_dac_family_reset();
        TEST_CHECK(test_thread_join(th));
        close_worker_hits += cctx.worker_hits;
        total_hits += cctx.worker_hits + host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
      }

    TEST_CHECK(close_worker_hits > 0u);
  }

  TEST_CHECK(mock.close_after_failed_open == 0u);
  TEST_CHECK(mock.stop_after_close == 0u);
  TEST_CHECK(mock.double_close == 0u);
  TEST_CHECK(mock.double_stop == 0u);
  TEST_CHECK(mock.close_during_open == 0u);
  TEST_CHECK(mock.open_ok_count > 0u);
  TEST_CHECK(mock.open_ok_count == mock.close_count);
  TEST_CHECK(mock.stream_start_count == mock.stream_stop_count);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* =========================================================================
 * SECTION 4: T2-INPUT-RACE (REGR-02)
 * Tight multi-threaded stress racing os_input_open_device (succeed & fail,
 * delayed inside start()) + os_input_close() vs os_input_family_reset()
 * under -ECANCELED injection.
 * =========================================================================
 */

typedef struct s4_input_mock
{
  os_input_backend base;
  spinlock_t       lock;
  atomic_bool      fail_next_start;
  atomic_uint      start_delay_ms;
  atomic_bool      in_start;
  atomic_bool      reset_began;
  bool             is_started;
  uint32_t         start_ok_count;
  uint32_t         start_fail_count;
  uint32_t         stop_count;
  uint32_t         double_stop;
  uint32_t         stop_after_failed_start;
  uint32_t         stop_during_start;
} s4_input_mock;

static os_result s4_input_start(os_input_backend *hw)
{
  s4_input_mock *m = OS_CONTAINER_OF(hw, s4_input_mock, base);
  uint32_t dms = atomic_load(&m->start_delay_ms);
  irqstate_t flags;

  atomic_store(&m->in_start, true);
  if (dms > 0u)
    {
      uint32_t wait_i;
      for (wait_i = 0u; wait_i < 20u && !atomic_load(&m->reset_began); wait_i++)
        {
          test_sleep_ms(1u);
        }
      test_sleep_ms(dms);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_start, false);
  if (atomic_load(&m->fail_next_start))
    {
      m->start_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_INPUT, 0u, 0u);
    }

  m->is_started = true;
  m->start_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s4_input_stop(os_input_backend *hw)
{
  s4_input_mock *m = OS_CONTAINER_OF(hw, s4_input_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_start))
    {
      m->stop_during_start++;
    }
  if (!m->is_started)
    {
      if (m->stop_count >= m->start_ok_count && m->start_fail_count > 0u)
        {
          m->stop_after_failed_start++;
        }
      else
        {
          m->double_stop++;
        }
    }
  else
    {
      m->is_started = false;
    }
  m->stop_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_input_backend_ops g_s4_input_ops =
{
  .start = s4_input_start,
  .stop  = s4_input_stop
};

typedef struct s4_input_open_ctx
{
  const os_device_desc *desc;
  s4_input_mock        *mock;
  os_input              h;
  atomic_bool           started;
  os_result             res;
} s4_input_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL s4_input_open_worker(void *arg)
{
  s4_input_open_ctx *ctx = (s4_input_open_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_input_open_device(ctx->desc, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct s4_input_close_ctx
{
  os_input    h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s4_input_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s4_input_close_worker(void *arg)
{
  s4_input_close_ctx *ctx = (s4_input_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_input_close(ctx->h, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_regr02_input_open_close_reset_race(void)
{
  os_input_dev dev_store;
  _Alignas(8) os_input_event ring_buf[8];
  os_input_family_config_t fcfg;
  os_device_desc desc;
  s4_input_mock mock;
  uint32_t returned_ok_after_reset = 0u;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_input_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.event_ring = (uint8_t *)ring_buf;
  fcfg.event_ring_bytes = (uint32_t)sizeof(ring_buf);

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s4_input_ops;
  mock.base.info.caps = OS_INPUT_CAP_KEY;
  mock.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);

  /* Part (a): 44 iterations racing delayed open_device (succeed & fail) vs family_reset */
  for (i = 0u; i < 44u; i++)
    {
      s4_input_open_ctx octx;
      test_thread_t th;
      bool reset_after_in_start = false;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.base.owner = NULL;
      desc = make_dev_desc("input0", OS_FAMILY_INPUT, &dev_store, &fcfg);
      TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);

      memset(&octx, 0, sizeof(octx));
      octx.desc = &desc;
      octx.mock = &mock;
      octx.h = OS_INPUT_INVALID;
      atomic_store(&mock.fail_next_start, (i & 1u) != 0u);
      atomic_store(&mock.start_delay_ms, 2u);
      atomic_store(&mock.in_start, false);
      atomic_store(&mock.reset_began, false);

      host_fault_inject_reset();
      TEST_CHECK(test_thread_start(&th, s4_input_open_worker, &octx));
      if (wait_flag_true(&mock.in_start, 200u))
        {
          /* Reset is guaranteed to start while open_device is still inside start() */
          reset_after_in_start = true;
          atomic_store(&mock.reset_began, true);
        }

      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_input_family_reset();
      TEST_CHECK(test_thread_join(th));
      total_hits += host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();

      if (reset_after_in_start && octx.res.code == OS_OK)
        {
          returned_ok_after_reset++;
        }
    }

  /* Part (b): 24 iterations racing os_input_close() vs os_input_family_reset() */
  {
    close_worker_hits = 0u;

    for (i = 0u; i < 24u; i++)
      {
        s4_input_close_ctx cctx;
        test_thread_t th;
        os_input h = OS_INPUT_INVALID;

        memset(&dev_store, 0, sizeof(dev_store));
        mock.base.owner = NULL;
        desc = make_dev_desc("input0", OS_FAMILY_INPUT, &dev_store, &fcfg);
        TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);

        atomic_store(&mock.fail_next_start, false);
        atomic_store(&mock.start_delay_ms, 0u);
        TEST_CHECK(os_input_open_device(&desc, &h).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.inject_count = 2u;

        host_fault_inject_reset();
        TEST_CHECK(test_thread_start(&th, s4_input_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 8u)
          {
            test_sleep_ms(2u);
          }
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_input_family_reset();
        TEST_CHECK(test_thread_join(th));
        close_worker_hits += cctx.worker_hits;
        total_hits += cctx.worker_hits + host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
      }

    TEST_CHECK(close_worker_hits > 0u);
  }

  TEST_CHECK(mock.double_stop == 0u);
  TEST_CHECK(mock.stop_after_failed_start == 0u);
  TEST_CHECK(mock.stop_during_start == 0u);
  TEST_CHECK(returned_ok_after_reset == 0u);
  TEST_CHECK(mock.start_ok_count > 0u);
  TEST_CHECK(mock.start_ok_count == mock.stop_count);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* =========================================================================
 * SECTION 5: T2-OPEN-RESET-RACES (S2-BUG-10B + REGR-03)
 * Tight multi-threaded stress (30+ iterations each) for pwm, adc_stream,
 * can (S2-BUG-10B) and adc, gpio (REGR-03) racing delayed open/start/
 * set_irq_edge + close against *_family_reset() under -ECANCELED.
 * =========================================================================
 */

/* --- S2-BUG-10B (1/3): PWM --- */

typedef struct s5_pwm_mock
{
  os_pwm_backend base;
  spinlock_t     lock;
  atomic_bool    fail_next_open;
  atomic_uint    open_delay_ms;
  atomic_bool    in_open;
  atomic_bool    hold_start;
  atomic_bool    in_start;
  atomic_bool    release_start;
  bool           is_open;
  bool           is_shutdown;
  uint32_t       open_ok_count;
  uint32_t       open_fail_count;
  uint32_t       close_count;
  uint32_t       shutdown_count;
  uint32_t       double_close;
  uint32_t       double_shutdown;
  uint32_t       close_before_open_returns;
  uint32_t       close_after_failed_open;
  uint32_t       shutdown_before_open_returns;
} s5_pwm_mock;

static os_result s5_pwm_open(os_pwm_backend *hw)
{
  s5_pwm_mock *m = OS_CONTAINER_OF(hw, s5_pwm_mock, base);
  uint32_t dms = atomic_load(&m->open_delay_ms);
  irqstate_t flags;

  atomic_store(&m->in_open, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_open, false);
  if (atomic_load(&m->fail_next_open))
    {
      m->open_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_PWM, 0u, 0u);
    }
  m->is_open = true;
  m->open_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_pwm_close(os_pwm_backend *hw)
{
  s5_pwm_mock *m = OS_CONTAINER_OF(hw, s5_pwm_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_open))
    {
      m->close_before_open_returns++;
    }
  if (!m->is_open)
    {
      if (m->close_count >= m->open_ok_count && m->open_fail_count > 0u)
        {
          m->close_after_failed_open++;
        }
      else
        {
          m->double_close++;
        }
    }
  else
    {
      m->is_open = false;
    }
  m->close_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_pwm_start(os_pwm_backend *hw)
{
  s5_pwm_mock *m = OS_CONTAINER_OF(hw, s5_pwm_mock, base);
  if (atomic_load(&m->hold_start))
    {
      atomic_store(&m->in_start, true);
      while (!atomic_load(&m->release_start))
        {
          test_sleep_ms(1u);
        }
    }
  return OS_RESULT_OK;
}

static os_result s5_pwm_stop(os_pwm_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s5_pwm_set_duty(os_pwm_backend *hw, uint32_t duty_ppm)
{
  (void)hw;
  (void)duty_ppm;
  return OS_RESULT_OK;
}

static os_result s5_pwm_set_pulse(os_pwm_backend *hw, uint64_t pulse_ns)
{
  (void)hw;
  (void)pulse_ns;
  return OS_RESULT_OK;
}

static os_result s5_pwm_get_info(os_pwm_backend *hw, os_pwm_info *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  return OS_RESULT_OK;
}

static os_result s5_pwm_get_state(os_pwm_backend *hw, os_pwm_state *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  return OS_RESULT_OK;
}

static os_result s5_pwm_shutdown(os_pwm_backend *hw)
{
  s5_pwm_mock *m = OS_CONTAINER_OF(hw, s5_pwm_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_open))
    {
      m->shutdown_before_open_returns++;
    }
  if (m->is_shutdown)
    {
      m->double_shutdown++;
    }
  m->is_shutdown = true;
  m->shutdown_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_pwm_backend_ops g_s5_pwm_ops =
{
  .open         = s5_pwm_open,
  .close        = s5_pwm_close,
  .start        = s5_pwm_start,
  .stop         = s5_pwm_stop,
  .set_duty_ppm = s5_pwm_set_duty,
  .set_pulse_ns = s5_pwm_set_pulse,
  .get_info     = s5_pwm_get_info,
  .get_state    = s5_pwm_get_state,
  .shutdown     = s5_pwm_shutdown
};

typedef struct s5_pwm_worker_ctx
{
  const os_device_desc *desc;
  os_pwm                h;
  bool                  do_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} s5_pwm_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL s5_pwm_op_worker(void *arg)
{
  os_pwm h = *(os_pwm *)arg;
  (void)os_pwm_start(h);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL s5_pwm_worker(void *arg)
{
  s5_pwm_worker_ctx *ctx = (s5_pwm_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->do_close)
    {
      ctx->res = os_pwm_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      ctx->res = os_pwm_open_device(ctx->desc, &ctx->h);
      if (ctx->res.code == OS_OK)
        {
          (void)os_pwm_close(ctx->h, OS_DEADLINE_MS(50));
        }
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug10b_pwm_open_close_reset_race(void)
{
  os_pwm_dev dev_store;
  os_pwm_family_config_t fcfg;
  os_device_desc desc;
  s5_pwm_mock mock;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_pwm_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.initial_period_ns = UINT64_C(1000000);
  fcfg.initial_duty_ppm = 500000u;
  fcfg.polarity = OS_PWM_POLARITY_ACTIVE_HIGH;
  fcfg.idle_level = OS_PWM_IDLE_LOW;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s5_pwm_ops;

  for (i = 0u; i < 36u; i++)
    {
      s5_pwm_worker_ctx wctx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.is_shutdown = false;
      desc = make_dev_desc("pwm0", OS_FAMILY_PWM, &dev_store, &fcfg);
      TEST_CHECK(os_pwm_register_device(&desc, &mock.base).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.desc = &desc;
      wctx.h = OS_PWM_INVALID;

      if (i < 24u)
        {
          wctx.do_close = false;
          atomic_store(&mock.fail_next_open, (i & 1u) != 0u);
          atomic_store(&mock.open_delay_ms, 1u);
          atomic_store(&mock.in_open, false);

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_pwm_worker, &wctx));
          (void)wait_flag_true(&mock.in_open, 100u);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_pwm_family_reset();
          TEST_CHECK(test_thread_join(th));
          total_hits += host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
      else
        {
          test_thread_t top;
          os_pwm op_h;

          wctx.do_close = true;
          wctx.inject_count = 2u;
          atomic_store(&mock.fail_next_open, false);
          atomic_store(&mock.open_delay_ms, 0u);
          atomic_store(&mock.hold_start, true);
          atomic_store(&mock.in_start, false);
          atomic_store(&mock.release_start, false);
          TEST_CHECK(os_pwm_open_device(&desc, &wctx.h).code == OS_OK);
          op_h = wctx.h;

          TEST_CHECK(test_thread_start(&top, s5_pwm_op_worker, &op_h));
          TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_pwm_worker, &wctx));
          TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
          test_sleep_ms(1u);
          atomic_store(&mock.release_start, true);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_pwm_family_reset();
          TEST_CHECK(test_thread_join(th));
          TEST_CHECK(test_thread_join(top));
          atomic_store(&mock.hold_start, false);
          close_worker_hits += wctx.worker_hits;
          total_hits += wctx.worker_hits + host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
    }

  TEST_CHECK(close_worker_hits > 0u);
  TEST_CHECK(mock.double_close == 0u);
  TEST_CHECK(mock.double_shutdown == 0u);
  TEST_CHECK(mock.close_before_open_returns == 0u);
  TEST_CHECK(mock.close_after_failed_open == 0u);
  TEST_CHECK(mock.shutdown_before_open_returns == 0u);
  TEST_CHECK(mock.open_ok_count == mock.close_count);
  TEST_CHECK(mock.shutdown_count == 36u);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-10B (2/3): ADC_STREAM --- */

typedef struct s5_adcs_mock
{
  os_adc_stream_backend base;
  spinlock_t            lock;
  atomic_bool           fail_next_open;
  atomic_bool           fail_next_start;
  atomic_uint           delay_ms;
  atomic_bool           in_open_or_start;
  atomic_bool           hold_get_cal;
  atomic_bool           in_get_cal;
  atomic_bool           release_get_cal;
  bool                  is_open;
  bool                  is_shutdown;
  uint32_t              open_ok_count;
  uint32_t              open_fail_count;
  uint32_t              close_count;
  uint32_t              shutdown_count;
  uint32_t              double_close;
  uint32_t              double_shutdown;
  uint32_t              close_before_open_returns;
  uint32_t              close_after_failed_open;
  uint32_t              shutdown_before_open_returns;
} s5_adcs_mock;

static os_result s5_adcs_open(os_adc_stream_backend *hw,
                              uint16_t **out_ring_buf,
                              uint32_t *out_ring_samples)
{
  s5_adcs_mock *m = OS_CONTAINER_OF(hw, s5_adcs_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);
  irqstate_t flags;

  atomic_store(&m->in_open_or_start, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_open_or_start, false);
  if (atomic_load(&m->fail_next_open))
    {
      m->open_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u);
    }
  m->is_open = true;
  m->open_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);

  *out_ring_buf = (uint16_t *)(uintptr_t)g_test_dma_arena;
  *out_ring_samples = 128u;
  return OS_RESULT_OK;
}

static os_result s5_adcs_start(os_adc_stream_backend *hw)
{
  s5_adcs_mock *m = OS_CONTAINER_OF(hw, s5_adcs_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);

  atomic_store(&m->in_open_or_start, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }
  atomic_store(&m->in_open_or_start, false);

  if (atomic_load(&m->fail_next_start))
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result s5_adcs_close(os_adc_stream_backend *hw, os_deadline deadline)
{
  s5_adcs_mock *m = OS_CONTAINER_OF(hw, s5_adcs_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  (void)deadline;

  if (atomic_load(&m->in_open_or_start))
    {
      m->close_before_open_returns++;
    }
  if (!m->is_open)
    {
      if (m->close_count >= m->open_ok_count && m->open_fail_count > 0u)
        {
          m->close_after_failed_open++;
        }
      else
        {
          m->double_close++;
        }
    }
  else
    {
      m->is_open = false;
    }
  m->close_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_adcs_shutdown(os_adc_stream_backend *hw)
{
  s5_adcs_mock *m = OS_CONTAINER_OF(hw, s5_adcs_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_open_or_start))
    {
      m->shutdown_before_open_returns++;
    }
  if (m->is_shutdown)
    {
      m->double_shutdown++;
    }
  m->is_shutdown = true;
  m->shutdown_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_adcs_get_cal(os_adc_stream_backend *hw, bool *out_cal)
{
  s5_adcs_mock *m = OS_CONTAINER_OF(hw, s5_adcs_mock, base);
  if (atomic_load(&m->hold_get_cal))
    {
      atomic_store(&m->in_get_cal, true);
      while (!atomic_load(&m->release_get_cal))
        {
          test_sleep_ms(1u);
        }
    }
  if (out_cal != NULL)
    {
      *out_cal = true;
    }
  return OS_RESULT_OK;
}

static const os_adc_stream_backend_ops g_s5_adcs_ops =
{
  .open           = s5_adcs_open,
  .start          = s5_adcs_start,
  .close          = s5_adcs_close,
  .get_calibrated = s5_adcs_get_cal,
  .shutdown       = s5_adcs_shutdown
};

typedef struct s5_adcs_worker_ctx
{
  const os_device_desc *desc;
  os_adc_stream         h;
  bool                  do_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} s5_adcs_worker_ctx;

typedef struct s5_adcs_read_ctx
{
  os_adc_stream h;
  atomic_bool   started;
} s5_adcs_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL s5_adcs_read_worker(void *arg)
{
  s5_adcs_read_ctx *ctx = (s5_adcs_read_ctx *)arg;
  os_adc_stream_state st;
  memset(&st, 0, sizeof(st));
  atomic_store(&ctx->started, true);
  (void)os_adc_stream_get_state(ctx->h, &st);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL s5_adcs_worker(void *arg)
{
  s5_adcs_worker_ctx *ctx = (s5_adcs_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->do_close)
    {
      ctx->res = os_adc_stream_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      ctx->res = os_adc_stream_open_device(ctx->desc, &ctx->h);
      if (ctx->res.code == OS_OK)
        {
          (void)os_adc_stream_close(ctx->h, OS_DEADLINE_MS(50));
        }
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug10b_adc_stream_open_close_reset_race(void)
{
  os_adc_stream_dev dev_store;
  os_adc_stream_family_config_t fcfg;
  os_device_desc desc;
  s5_adcs_mock mock;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_adc_stream_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.resolution_bits = 12u;
  fcfg.channel_count = 2u;
  fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
  fcfg.full_scale_code = 4095u;
  fcfg.vref_uv = 3300000u;
  fcfg.actual_sample_hz = 10000u;
  fcfg.ring_frames = 64u;
  fcfg.dma_master_id = 1u;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s5_adcs_ops;

  for (i = 0u; i < 36u; i++)
    {
      s5_adcs_worker_ctx wctx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.is_shutdown = false;
      TEST_CHECK(setup_shared_dma_topology() == 0);
      desc = make_dev_desc("adcs0", OS_FAMILY_ADC_STREAM, &dev_store, &fcfg);
      TEST_CHECK(os_adc_stream_register_device(&desc, &mock.base).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.desc = &desc;
      wctx.h = OS_ADC_STREAM_INVALID;

      if (i < 24u)
        {
          wctx.do_close = false;
          atomic_store(&mock.fail_next_open, (i % 3u) == 1u);
          atomic_store(&mock.fail_next_start, (i % 3u) == 2u);
          atomic_store(&mock.delay_ms, 1u);
          atomic_store(&mock.in_open_or_start, false);

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_adcs_worker, &wctx));
          (void)wait_flag_true(&mock.in_open_or_start, 100u);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_adc_stream_family_reset();
          TEST_CHECK(test_thread_join(th));
          total_hits += host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
      else
        {
          s5_adcs_read_ctx rctx;
          test_thread_t tr;

          wctx.do_close = true;
          wctx.inject_count = 2u;
          atomic_store(&mock.fail_next_open, false);
          atomic_store(&mock.fail_next_start, false);
          atomic_store(&mock.delay_ms, 0u);
          atomic_store(&mock.hold_get_cal, true);
          atomic_store(&mock.in_get_cal, false);
          atomic_store(&mock.release_get_cal, false);
          TEST_CHECK(os_adc_stream_open_device(&desc, &wctx.h).code == OS_OK);

          memset(&rctx, 0, sizeof(rctx));
          rctx.h = wctx.h;
          TEST_CHECK(test_thread_start(&tr, s5_adcs_read_worker, &rctx));
          TEST_CHECK(wait_flag_true(&mock.in_get_cal, 1000u));

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_adcs_worker, &wctx));
          TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
          test_sleep_ms(1u);
          atomic_store(&mock.release_get_cal, true);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_adc_stream_family_reset();
          TEST_CHECK(test_thread_join(th));
          TEST_CHECK(test_thread_join(tr));
          atomic_store(&mock.hold_get_cal, false);
          close_worker_hits += wctx.worker_hits;
          total_hits += wctx.worker_hits + host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
    }

  TEST_CHECK(close_worker_hits > 0u);
  TEST_CHECK(mock.double_close == 0u);
  TEST_CHECK(mock.double_shutdown == 0u);
  TEST_CHECK(mock.close_before_open_returns == 0u);
  TEST_CHECK(mock.close_after_failed_open == 0u);
  TEST_CHECK(mock.shutdown_before_open_returns == 0u);
  TEST_CHECK(mock.open_ok_count == mock.close_count);
  TEST_CHECK(mock.shutdown_count == 36u);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- S2-BUG-10B (3/3): CAN --- */

typedef struct s5_can_mock
{
  os_can_backend base;
  spinlock_t     lock;
  os_can_frame   rx_ring[8];
  atomic_bool    fail_next_open;
  atomic_bool    fail_next_start;
  atomic_uint    delay_ms;
  atomic_bool    in_open_or_start;
  atomic_bool    hold_set_mode;
  atomic_bool    in_set_mode;
  atomic_bool    release_set_mode;
  bool           is_open;
  bool           is_shutdown;
  uint32_t       open_ok_count;
  uint32_t       open_fail_count;
  uint32_t       close_count;
  uint32_t       shutdown_count;
  uint32_t       double_close;
  uint32_t       double_shutdown;
  uint32_t       close_before_open_returns;
  uint32_t       close_after_failed_open;
  uint32_t       shutdown_before_open_returns;
} s5_can_mock;

static os_result s5_can_open(os_can_backend *hw)
{
  s5_can_mock *m = OS_CONTAINER_OF(hw, s5_can_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);
  irqstate_t flags;

  atomic_store(&m->in_open_or_start, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_open_or_start, false);
  if (atomic_load(&m->fail_next_open))
    {
      m->open_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_CAN, 0u, 0u);
    }
  m->is_open = true;
  m->open_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);

  return OS_RESULT_OK;
}

static os_result s5_can_start(os_can_backend *hw)
{
  s5_can_mock *m = OS_CONTAINER_OF(hw, s5_can_mock, base);
  uint32_t dms = atomic_load(&m->delay_ms);

  atomic_store(&m->in_open_or_start, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }
  atomic_store(&m->in_open_or_start, false);

  if (atomic_load(&m->fail_next_start))
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_CAN, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result s5_can_close(os_can_backend *hw, os_deadline deadline)
{
  s5_can_mock *m = OS_CONTAINER_OF(hw, s5_can_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  (void)deadline;

  if (atomic_load(&m->in_open_or_start))
    {
      m->close_before_open_returns++;
    }
  if (!m->is_open)
    {
      if (m->close_count >= m->open_ok_count && m->open_fail_count > 0u)
        {
          m->close_after_failed_open++;
        }
      else
        {
          m->double_close++;
        }
    }
  else
    {
      m->is_open = false;
    }
  m->close_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_can_tx_try_enqueue(os_can_backend *hw,
                                       const os_can_frame *frame)
{
  (void)hw;
  (void)frame;
  return OS_RESULT_OK;
}

static bool s5_can_tx_is_idle(os_can_backend *hw)
{
  (void)hw;
  return true;
}

static os_result s5_can_shutdown(os_can_backend *hw)
{
  s5_can_mock *m = OS_CONTAINER_OF(hw, s5_can_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_open_or_start))
    {
      m->shutdown_before_open_returns++;
    }
  if (m->is_shutdown)
    {
      m->double_shutdown++;
    }
  m->is_shutdown = true;
  m->shutdown_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_can_set_mode(os_can_backend *hw, os_can_mode mode)
{
  s5_can_mock *m = OS_CONTAINER_OF(hw, s5_can_mock, base);
  (void)mode;
  if (atomic_load(&m->hold_set_mode))
    {
      atomic_store(&m->in_set_mode, true);
      while (!atomic_load(&m->release_set_mode))
        {
          test_sleep_ms(1u);
        }
    }
  return OS_RESULT_OK;
}

static const os_can_backend_ops g_s5_can_ops =
{
  .open           = s5_can_open,
  .start          = s5_can_start,
  .close          = s5_can_close,
  .tx_try_enqueue = s5_can_tx_try_enqueue,
  .tx_is_idle     = s5_can_tx_is_idle,
  .set_mode       = s5_can_set_mode,
  .shutdown       = s5_can_shutdown
};

typedef struct s5_can_worker_ctx
{
  const os_device_desc *desc;
  os_can                h;
  bool                  do_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} s5_can_worker_ctx;

typedef struct s5_can_read_ctx
{
  os_can      h;
  atomic_bool started;
} s5_can_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL s5_can_read_worker(void *arg)
{
  s5_can_read_ctx *ctx = (s5_can_read_ctx *)arg;
  atomic_store(&ctx->started, true);
  (void)os_can_set_mode(ctx->h, OS_CAN_MODE_INTERNAL_LOOPBACK);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL s5_can_worker(void *arg)
{
  s5_can_worker_ctx *ctx = (s5_can_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->do_close)
    {
      ctx->res = os_can_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      ctx->res = os_can_open_device(ctx->desc, &ctx->h);
      if (ctx->res.code == OS_OK)
        {
          (void)os_can_close(ctx->h, OS_DEADLINE_MS(50));
        }
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_s2_bug10b_can_open_close_reset_race(void)
{
  os_can_dev dev_store;
  os_can_family_config_t fcfg;
  os_device_desc desc;
  s5_can_mock mock;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_can_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.nominal_bps = 500000u;
  fcfg.rx_ring_buf = mock.rx_ring;
  fcfg.sw_rx_ring_frames = 8u;
  fcfg.max_payload_bytes = 8u;
  fcfg.initial_mode = OS_CAN_MODE_NORMAL;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s5_can_ops;

  for (i = 0u; i < 36u; i++)
    {
      s5_can_worker_ctx wctx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.is_shutdown = false;
      desc = make_dev_desc("can0", OS_FAMILY_CAN, &dev_store, &fcfg);
      TEST_CHECK(os_can_register_device(&desc, &mock.base).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.desc = &desc;
      wctx.h = OS_CAN_INVALID;

      if (i < 24u)
        {
          wctx.do_close = false;
          atomic_store(&mock.fail_next_open, (i % 3u) == 1u);
          atomic_store(&mock.fail_next_start, (i % 3u) == 2u);
          atomic_store(&mock.delay_ms, 1u);
          atomic_store(&mock.in_open_or_start, false);

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_can_worker, &wctx));
          (void)wait_flag_true(&mock.in_open_or_start, 100u);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_can_family_reset();
          TEST_CHECK(test_thread_join(th));
          total_hits += host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
      else
        {
          s5_can_read_ctx rctx;
          test_thread_t tr;

          wctx.do_close = true;
          wctx.inject_count = 2u;
          atomic_store(&mock.fail_next_open, false);
          atomic_store(&mock.fail_next_start, false);
          atomic_store(&mock.delay_ms, 0u);
          atomic_store(&mock.hold_set_mode, true);
          atomic_store(&mock.in_set_mode, false);
          atomic_store(&mock.release_set_mode, false);
          TEST_CHECK(os_can_open_device(&desc, &wctx.h).code == OS_OK);

          memset(&rctx, 0, sizeof(rctx));
          rctx.h = wctx.h;
          TEST_CHECK(test_thread_start(&tr, s5_can_read_worker, &rctx));
          TEST_CHECK(wait_flag_true(&mock.in_set_mode, 1000u));

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_can_worker, &wctx));
          TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
          test_sleep_ms(1u);
          atomic_store(&mock.release_set_mode, true);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_can_family_reset();
          TEST_CHECK(test_thread_join(th));
          TEST_CHECK(test_thread_join(tr));
          atomic_store(&mock.hold_set_mode, false);
          close_worker_hits += wctx.worker_hits;
          total_hits += wctx.worker_hits + host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
    }

  TEST_CHECK(close_worker_hits > 0u);
  TEST_CHECK(mock.double_close == 0u);
  TEST_CHECK(mock.double_shutdown == 0u);
  TEST_CHECK(mock.close_before_open_returns == 0u);
  TEST_CHECK(mock.close_after_failed_open == 0u);
  TEST_CHECK(mock.shutdown_before_open_returns == 0u);
  TEST_CHECK(mock.open_ok_count == mock.close_count);
  TEST_CHECK(mock.shutdown_count == 36u);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- REGR-03 (1/2): ADC --- */

typedef struct s5_adc_mock
{
  os_adc_backend base;
  spinlock_t     lock;
  atomic_bool    fail_next_open;
  atomic_uint    open_delay_ms;
  atomic_bool    in_open;
  atomic_bool    hold_sample;
  atomic_bool    in_sample;
  atomic_bool    release_sample;
  bool           is_open;
  bool           is_shutdown;
  uint32_t       open_ok_count;
  uint32_t       open_fail_count;
  uint32_t       close_count;
  uint32_t       shutdown_count;
  uint32_t       double_close;
  uint32_t       double_shutdown;
  uint32_t       close_before_open_returns;
  uint32_t       close_after_failed_open;
  uint32_t       shutdown_before_open_returns;
} s5_adc_mock;

static os_result s5_adc_open(os_adc_backend *hw)
{
  s5_adc_mock *m = OS_CONTAINER_OF(hw, s5_adc_mock, base);
  uint32_t dms = atomic_load(&m->open_delay_ms);
  irqstate_t flags;

  atomic_store(&m->in_open, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_open, false);
  if (atomic_load(&m->fail_next_open))
    {
      m->open_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u);
    }
  m->is_open = true;
  m->open_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_adc_close(os_adc_backend *hw, os_deadline deadline)
{
  s5_adc_mock *m = OS_CONTAINER_OF(hw, s5_adc_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  (void)deadline;

  if (atomic_load(&m->in_open))
    {
      m->close_before_open_returns++;
    }
  if (!m->is_open)
    {
      if (m->close_count >= m->open_ok_count && m->open_fail_count > 0u)
        {
          m->close_after_failed_open++;
        }
      else
        {
          m->double_close++;
        }
    }
  else
    {
      m->is_open = false;
    }
  m->close_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result s5_adc_sample(os_adc_backend *hw,
                               int32_t *out_raw,
                               uint32_t count,
                               os_deadline deadline)
{
  s5_adc_mock *m = OS_CONTAINER_OF(hw, s5_adc_mock, base);
  uint32_t i;
  (void)deadline;
  if (atomic_load(&m->hold_sample))
    {
      atomic_store(&m->in_sample, true);
      while (!atomic_load(&m->release_sample))
        {
          test_sleep_ms(1u);
        }
    }
  for (i = 0u; i < count; i++)
    {
      out_raw[i] = 1000;
    }
  return OS_RESULT_OK;
}

static os_result s5_adc_shutdown(os_adc_backend *hw)
{
  s5_adc_mock *m = OS_CONTAINER_OF(hw, s5_adc_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_open))
    {
      m->shutdown_before_open_returns++;
    }
  if (m->is_shutdown)
    {
      m->double_shutdown++;
    }
  m->is_shutdown = true;
  m->shutdown_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_adc_backend_ops g_s5_adc_ops =
{
  .open     = s5_adc_open,
  .close    = s5_adc_close,
  .sample   = s5_adc_sample,
  .shutdown = s5_adc_shutdown
};

typedef struct s5_adc_worker_ctx
{
  const os_device_desc *desc;
  os_adc                h;
  bool                  do_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} s5_adc_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL s5_adc_worker(void *arg)
{
  s5_adc_worker_ctx *ctx = (s5_adc_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->do_close)
    {
      ctx->res = os_adc_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      ctx->res = os_adc_open_device(ctx->desc, &ctx->h);
      if (ctx->res.code == OS_OK)
        {
          (void)os_adc_close(ctx->h, OS_DEADLINE_MS(50));
        }
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL s5_adc_sample_worker(void *arg)
{
  os_adc h = *(const os_adc *)arg;
  int32_t raw = 0;
  (void)os_adc_read_raw(h, &raw, OS_DEADLINE_MS(200));
  return TEST_THREAD_RET_ZERO;
}

static int test_regr03_adc_open_close_reset_race(void)
{
  os_adc_dev dev_store;
  os_adc_family_config_t fcfg;
  os_device_desc desc;
  s5_adc_mock mock;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_adc_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.resolution_bits = 12u;
  fcfg.group_channel_count = 1u;
  fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
  fcfg.internal_kind = OS_ADC_INTERNAL_NONE;
  fcfg.full_scale_code = 4095u;
  fcfg.vref_uv = 3300000u;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s5_adc_ops;

  for (i = 0u; i < 36u; i++)
    {
      s5_adc_worker_ctx wctx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.is_shutdown = false;
      desc = make_dev_desc("adc0", OS_FAMILY_ADC, &dev_store, &fcfg);
      TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.desc = &desc;
      wctx.h = OS_ADC_INVALID;

      if (i < 24u)
        {
          wctx.do_close = false;
          atomic_store(&mock.fail_next_open, (i & 1u) != 0u);
          atomic_store(&mock.open_delay_ms, 1u);
          atomic_store(&mock.in_open, false);

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_adc_worker, &wctx));
          (void)wait_flag_true(&mock.in_open, 100u);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_adc_family_reset();
          TEST_CHECK(test_thread_join(th));
          total_hits += host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
      else
        {
          test_thread_t ts;
          os_adc sample_h;

          wctx.do_close = true;
          wctx.inject_count = 2u;
          atomic_store(&mock.fail_next_open, false);
          atomic_store(&mock.open_delay_ms, 0u);
          atomic_store(&mock.hold_sample, true);
          atomic_store(&mock.in_sample, false);
          atomic_store(&mock.release_sample, false);
          TEST_CHECK(os_adc_open_device(&desc, &wctx.h).code == OS_OK);
          sample_h = wctx.h;

          TEST_CHECK(test_thread_start(&ts, s5_adc_sample_worker, &sample_h));
          TEST_CHECK(wait_flag_true(&mock.in_sample, 1000u));

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_adc_worker, &wctx));
          TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
          test_sleep_ms(1u);
          atomic_store(&mock.release_sample, true);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_adc_family_reset();
          TEST_CHECK(test_thread_join(th));
          TEST_CHECK(test_thread_join(ts));
          atomic_store(&mock.hold_sample, false);
          close_worker_hits += wctx.worker_hits;
          total_hits += wctx.worker_hits + host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
    }

  TEST_CHECK(close_worker_hits > 0u);
  TEST_CHECK(mock.double_close == 0u);
  TEST_CHECK(mock.double_shutdown == 0u);
  TEST_CHECK(mock.close_before_open_returns == 0u);
  TEST_CHECK(mock.close_after_failed_open == 0u);
  TEST_CHECK(mock.shutdown_before_open_returns == 0u);
  TEST_CHECK(mock.open_ok_count == mock.close_count);
  TEST_CHECK(mock.shutdown_count == 36u);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* --- REGR-03 (2/2): GPIO --- */

typedef struct s5_gpio_mock
{
  os_gpio_backend base;
  spinlock_t      lock;
  atomic_bool     fail_next_irq_edge;
  atomic_uint     irq_edge_delay_ms;
  atomic_bool     in_set_irq_edge;
  atomic_bool     hold_read;
  atomic_bool     in_read;
  atomic_bool     release_read;
  bool            is_shutdown;
  uint32_t        shutdown_count;
  uint32_t        double_shutdown;
  uint32_t        shutdown_during_open;
} s5_gpio_mock;

static os_result s5_gpio_read_phys(os_gpio_backend *hw, bool *out_high)
{
  s5_gpio_mock *m = OS_CONTAINER_OF(hw, s5_gpio_mock, base);
  if (atomic_exchange(&m->hold_read, false))
    {
      atomic_store(&m->in_read, true);
      while (!atomic_load(&m->release_read))
        {
          test_sleep_ms(1u);
        }
    }
  if (out_high != NULL)
    {
      *out_high = false;
    }
  return OS_RESULT_OK;
}

static os_result s5_gpio_set_irq_edge(os_gpio_backend *hw, uint32_t edge_mask)
{
  s5_gpio_mock *m = OS_CONTAINER_OF(hw, s5_gpio_mock, base);
  uint32_t dms = atomic_load(&m->irq_edge_delay_ms);
  (void)edge_mask;

  atomic_store(&m->in_set_irq_edge, true);
  if (dms > 0u)
    {
      test_sleep_ms(dms);
    }
  atomic_store(&m->in_set_irq_edge, false);

  if (atomic_load(&m->fail_next_irq_edge))
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_GPIO, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result s5_gpio_shutdown(os_gpio_backend *hw)
{
  s5_gpio_mock *m = OS_CONTAINER_OF(hw, s5_gpio_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_set_irq_edge))
    {
      m->shutdown_during_open++;
    }
  if (m->is_shutdown)
    {
      m->double_shutdown++;
    }
  m->is_shutdown = true;
  m->shutdown_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_s5_gpio_ops =
{
  .read_phys    = s5_gpio_read_phys,
  .set_irq_edge = s5_gpio_set_irq_edge,
  .shutdown     = s5_gpio_shutdown
};

typedef struct s5_gpio_worker_ctx
{
  const os_device_desc *desc;
  os_gpio               h;
  bool                  do_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} s5_gpio_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL s5_gpio_worker(void *arg)
{
  s5_gpio_worker_ctx *ctx = (s5_gpio_worker_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->do_close)
    {
      ctx->res = os_gpio_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      ctx->res = os_gpio_open_device(ctx->desc, &ctx->h);
      if (ctx->res.code == OS_OK)
        {
          (void)os_gpio_close(ctx->h, OS_DEADLINE_MS(50));
        }
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL s5_gpio_read_worker(void *arg)
{
  os_gpio h = *(const os_gpio *)arg;
  os_gpio_level lvl = OS_GPIO_INACTIVE;
  (void)os_gpio_read(h, &lvl);
  return TEST_THREAD_RET_ZERO;
}

static int test_regr03_gpio_open_close_reset_race(void)
{
  os_gpio_dev dev_store;
  os_gpio_family_config_t fcfg;
  os_device_desc desc;
  s5_gpio_mock mock;
  uint32_t total_hits = 0u;
  uint32_t close_worker_hits = 0u;
  uint32_t i;

  os_gpio_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  fcfg.initial_direction = OS_GPIO_DIR_INPUT;
  fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
  fcfg.initial_pull = OS_GPIO_PULL_NONE;
  fcfg.initial_level = OS_GPIO_INACTIVE;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s5_gpio_ops;

  for (i = 0u; i < 36u; i++)
    {
      s5_gpio_worker_ctx wctx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.is_shutdown = false;
      desc = make_dev_desc("gpio0", OS_FAMILY_GPIO, &dev_store, &fcfg);
      TEST_CHECK(os_gpio_register_device(&desc, &mock.base).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.desc = &desc;
      wctx.h = OS_GPIO_INVALID;

      if (i < 24u)
        {
          wctx.do_close = false;
          atomic_store(&mock.fail_next_irq_edge, (i & 1u) != 0u);
          atomic_store(&mock.irq_edge_delay_ms, 1u);
          atomic_store(&mock.in_set_irq_edge, false);

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_gpio_worker, &wctx));
          (void)wait_flag_true(&mock.in_set_irq_edge, 100u);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_gpio_family_reset();
          TEST_CHECK(test_thread_join(th));
          total_hits += host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
      else
        {
          test_thread_t tr;
          os_gpio read_h;

          wctx.do_close = true;
          wctx.inject_count = 2u;
          atomic_store(&mock.fail_next_irq_edge, false);
          atomic_store(&mock.irq_edge_delay_ms, 0u);
          atomic_store(&mock.hold_read, false);
          TEST_CHECK(os_gpio_open_device(&desc, &wctx.h).code == OS_OK);
          read_h = wctx.h;

          atomic_store(&mock.hold_read, true);
          atomic_store(&mock.in_read, false);
          atomic_store(&mock.release_read, false);
          TEST_CHECK(test_thread_start(&tr, s5_gpio_read_worker, &read_h));
          TEST_CHECK(wait_flag_true(&mock.in_read, 1000u));

          host_fault_inject_reset();
          TEST_CHECK(test_thread_start(&th, s5_gpio_worker, &wctx));
          TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
          test_sleep_ms(1u);
          atomic_store(&mock.release_read, true);
          host_fault_inject_sem_wait_err(-ECANCELED, 2u);
          os_gpio_family_reset();
          TEST_CHECK(test_thread_join(th));
          TEST_CHECK(test_thread_join(tr));
          atomic_store(&mock.hold_read, false);
          close_worker_hits += wctx.worker_hits;
          total_hits += wctx.worker_hits + host_fault_inject_sem_wait_hits();
          host_fault_inject_reset();
        }
    }

  TEST_CHECK(close_worker_hits > 0u);
  TEST_CHECK(mock.double_shutdown == 0u);
  TEST_CHECK(mock.shutdown_during_open == 0u);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* =========================================================================
 * SECTION 6: T2-FAMILY-RESET-FORCE (S2-BUG-11)
 * Verify EVERY ONE of the 16 stateful families (gpio, pwm, adc, adc_stream,
 * dac, timer, can, eth, display, gfx2d, jpeg, input, rtc, wdt, crc, rng)
 * runs *_family_reset() under active -ECANCELED injection while an active
 * op / lock is held for ~3ms: asserts hits > 0 AND teardown/shutdown runs
 * STRICTLY AFTER the active op exits.
 * =========================================================================
 */

typedef struct s6_order_tracker
{
  atomic_bool in_op;
  atomic_bool reset_armed;
  atomic_bool op_exited;
  atomic_uint teardown_calls;
  atomic_uint premature_teardown;
} s6_order_tracker;

static void s6_tracker_reset(s6_order_tracker *tr)
{
  atomic_store(&tr->in_op, false);
  atomic_store(&tr->reset_armed, false);
  atomic_store(&tr->op_exited, false);
  atomic_store(&tr->teardown_calls, 0u);
  atomic_store(&tr->premature_teardown, 0u);
}

static void s6_tracker_run_slow_op(s6_order_tracker *tr)
{
  uint64_t end = os_typed_now_ns() + UINT64_C(100000000);

  atomic_store(&tr->in_op, true);
  while (!atomic_load(&tr->reset_armed) && os_typed_now_ns() < end)
    {
#ifdef _WIN32
      SwitchToThread();
#else
      usleep(100u);
#endif
    }
  test_sleep_ms(6u);
  atomic_store(&tr->op_exited, true);
}

static void s6_tracker_record_teardown(s6_order_tracker *tr)
{
  if (!atomic_load(&tr->op_exited))
    {
      atomic_fetch_add(&tr->premature_teardown, 1u);
    }
  atomic_fetch_add(&tr->teardown_calls, 1u);
}

/* 1/16: GPIO */
typedef struct s6_gpio_hw
{
  os_gpio_backend  base;
  s6_order_tracker tr;
  atomic_bool      slow_read;
} s6_gpio_hw;

static os_result s6_gpio_read(os_gpio_backend *hw, bool *out_high)
{
  s6_gpio_hw *m = OS_CONTAINER_OF(hw, s6_gpio_hw, base);
  if (atomic_load(&m->slow_read))
    {
      s6_tracker_run_slow_op(&m->tr);
    }
  if (out_high != NULL)
    {
      *out_high = false;
    }
  return OS_RESULT_OK;
}

static os_result s6_gpio_shutdown(os_gpio_backend *hw)
{
  s6_gpio_hw *m = OS_CONTAINER_OF(hw, s6_gpio_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_s6_gpio_ops =
{
  .read_phys = s6_gpio_read,
  .shutdown  = s6_gpio_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_gpio_worker(void *arg)
{
  os_gpio h = *(os_gpio *)arg;
  os_gpio_level lvl = OS_GPIO_INACTIVE;
  (void)os_gpio_read(h, &lvl);
  return TEST_THREAD_RET_ZERO;
}

/* 2/16: PWM */
typedef struct s6_pwm_hw
{
  os_pwm_backend   base;
  s6_order_tracker tr;
} s6_pwm_hw;

static os_result s6_pwm_start(os_pwm_backend *hw)
{
  s6_pwm_hw *m = OS_CONTAINER_OF(hw, s6_pwm_hw, base);
  s6_tracker_run_slow_op(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_pwm_stop(os_pwm_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_pwm_set_duty(os_pwm_backend *hw, uint32_t d)
{
  (void)hw;
  (void)d;
  return OS_RESULT_OK;
}

static os_result s6_pwm_set_pulse(os_pwm_backend *hw, uint64_t p)
{
  (void)hw;
  (void)p;
  return OS_RESULT_OK;
}

static os_result s6_pwm_get_info(os_pwm_backend *hw, os_pwm_info *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  return OS_RESULT_OK;
}

static os_result s6_pwm_get_state(os_pwm_backend *hw, os_pwm_state *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  return OS_RESULT_OK;
}

static os_result s6_pwm_shutdown(os_pwm_backend *hw)
{
  s6_pwm_hw *m = OS_CONTAINER_OF(hw, s6_pwm_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_pwm_backend_ops g_s6_pwm_ops =
{
  .start        = s6_pwm_start,
  .stop         = s6_pwm_stop,
  .set_duty_ppm = s6_pwm_set_duty,
  .set_pulse_ns = s6_pwm_set_pulse,
  .get_info     = s6_pwm_get_info,
  .get_state    = s6_pwm_get_state,
  .shutdown     = s6_pwm_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_pwm_worker(void *arg)
{
  os_pwm h = *(os_pwm *)arg;
  (void)os_pwm_start(h);
  return TEST_THREAD_RET_ZERO;
}

/* 3/16: ADC */
typedef struct s6_adc_hw
{
  os_adc_backend   base;
  s6_order_tracker tr;
} s6_adc_hw;

static os_result s6_adc_sample(os_adc_backend *hw,
                               int32_t *out_raw,
                               uint32_t count,
                               os_deadline dl)
{
  s6_adc_hw *m = OS_CONTAINER_OF(hw, s6_adc_hw, base);
  uint32_t i;
  (void)dl;
  s6_tracker_run_slow_op(&m->tr);
  for (i = 0u; i < count; i++)
    {
      out_raw[i] = 512;
    }
  return OS_RESULT_OK;
}

static os_result s6_adc_shutdown(os_adc_backend *hw)
{
  s6_adc_hw *m = OS_CONTAINER_OF(hw, s6_adc_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_adc_backend_ops g_s6_adc_ops =
{
  .sample   = s6_adc_sample,
  .shutdown = s6_adc_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_adc_worker(void *arg)
{
  os_adc h = *(os_adc *)arg;
  int32_t raw = 0;
  (void)os_adc_read_raw(h, &raw, OS_DEADLINE_MS(200));
  return TEST_THREAD_RET_ZERO;
}

/* 4/16: ADC_STREAM */
typedef struct s6_adcs_hw
{
  os_adc_stream_backend base;
  s6_order_tracker      tr;
} s6_adcs_hw;

static os_result s6_adcs_open(os_adc_stream_backend *hw,
                              uint16_t **out_buf,
                              uint32_t *out_samples)
{
  (void)hw;
  *out_buf = (uint16_t *)(uintptr_t)g_test_dma_arena;
  *out_samples = 128u;
  return OS_RESULT_OK;
}

static os_result s6_adcs_start(os_adc_stream_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_adcs_close(os_adc_stream_backend *hw, os_deadline dl)
{
  (void)hw;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s6_adcs_get_cal(os_adc_stream_backend *hw, bool *out_cal)
{
  s6_adcs_hw *m = OS_CONTAINER_OF(hw, s6_adcs_hw, base);
  s6_tracker_run_slow_op(&m->tr);
  if (out_cal != NULL)
    {
      *out_cal = true;
    }
  return OS_RESULT_OK;
}

static os_result s6_adcs_shutdown(os_adc_stream_backend *hw)
{
  s6_adcs_hw *m = OS_CONTAINER_OF(hw, s6_adcs_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_adc_stream_backend_ops g_s6_adcs_ops =
{
  .open           = s6_adcs_open,
  .start          = s6_adcs_start,
  .close          = s6_adcs_close,
  .get_calibrated = s6_adcs_get_cal,
  .shutdown       = s6_adcs_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_adcs_worker(void *arg)
{
  os_adc_stream h = *(os_adc_stream *)arg;
  os_adc_stream_state st;
  memset(&st, 0, sizeof(st));
  (void)os_adc_stream_get_state(h, &st);
  return TEST_THREAD_RET_ZERO;
}

/* 5/16: DAC */
typedef struct s6_dac_hw
{
  os_dac_backend   base;
  s6_order_tracker tr;
} s6_dac_hw;

static os_result s6_dac_open(os_dac_backend *hw, uint8_t *out_cal)
{
  (void)hw;
  if (out_cal != NULL)
    {
      *out_cal = 0u;
    }
  return OS_RESULT_OK;
}

static os_result s6_dac_close(os_dac_backend *hw, os_deadline dl)
{
  (void)hw;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s6_dac_write(os_dac_backend *hw, uint8_t ch, uint32_t code)
{
  s6_dac_hw *m = OS_CONTAINER_OF(hw, s6_dac_hw, base);
  (void)ch;
  (void)code;
  s6_tracker_run_slow_op(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_dac_shutdown(os_dac_backend *hw)
{
  s6_dac_hw *m = OS_CONTAINER_OF(hw, s6_dac_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_dac_backend_ops g_s6_dac_ops =
{
  .open      = s6_dac_open,
  .close     = s6_dac_close,
  .write_raw = s6_dac_write,
  .shutdown  = s6_dac_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_dac_worker(void *arg)
{
  os_dac h = *(os_dac *)arg;
  (void)os_dac_write_raw(h, 0u, 1024u);
  return TEST_THREAD_RET_ZERO;
}

/* 6/16: TIMER */
typedef struct s6_timer_hw
{
  os_timer_backend base;
  s6_order_tracker tr;
} s6_timer_hw;

static os_result s6_timer_open(os_timer_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_timer_close(os_timer_backend *hw)
{
  s6_timer_hw *m = OS_CONTAINER_OF(hw, s6_timer_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_timer_start(os_timer_backend *hw,
                                os_timer_mode mode,
                                uint64_t period_ns,
                                uint64_t *out_actual)
{
  s6_timer_hw *m = OS_CONTAINER_OF(hw, s6_timer_hw, base);
  (void)mode;
  s6_tracker_run_slow_op(&m->tr);
  if (out_actual != NULL)
    {
      *out_actual = period_ns;
    }
  return OS_RESULT_OK;
}

static os_result s6_timer_stop(os_timer_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_timer_get_counter(os_timer_backend *hw,
                                      uint64_t *t,
                                      uint64_t *ns)
{
  (void)hw;
  if (t != NULL)
    {
      *t = 0u;
    }
  if (ns != NULL)
    {
      *ns = 0u;
    }
  return OS_RESULT_OK;
}

static const os_timer_backend_ops g_s6_timer_ops =
{
  .open        = s6_timer_open,
  .close       = s6_timer_close,
  .start       = s6_timer_start,
  .stop        = s6_timer_stop,
  .get_counter = s6_timer_get_counter
};

static test_thread_ret_t TEST_THREAD_CALL s6_timer_worker(void *arg)
{
  os_timer h = *(os_timer *)arg;
  (void)os_timer_start(h);
  return TEST_THREAD_RET_ZERO;
}

/* 7/16: CAN */
typedef struct s6_can_hw
{
  os_can_backend   base;
  os_can_frame     rx_ring[8];
  s6_order_tracker tr;
} s6_can_hw;

static os_result s6_can_open(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_can_start(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_can_close(os_can_backend *hw, os_deadline dl)
{
  (void)hw;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s6_can_tx(os_can_backend *hw, const os_can_frame *f)
{
  (void)hw;
  (void)f;
  return OS_RESULT_OK;
}

static bool s6_can_idle(os_can_backend *hw)
{
  (void)hw;
  return true;
}

static os_result s6_can_set_mode(os_can_backend *hw, os_can_mode mode)
{
  s6_can_hw *m = OS_CONTAINER_OF(hw, s6_can_hw, base);
  (void)mode;
  s6_tracker_run_slow_op(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_can_shutdown(os_can_backend *hw)
{
  s6_can_hw *m = OS_CONTAINER_OF(hw, s6_can_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_can_backend_ops g_s6_can_ops =
{
  .open           = s6_can_open,
  .start          = s6_can_start,
  .close          = s6_can_close,
  .tx_try_enqueue = s6_can_tx,
  .tx_is_idle     = s6_can_idle,
  .set_mode       = s6_can_set_mode,
  .shutdown       = s6_can_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_can_worker(void *arg)
{
  os_can h = *(os_can *)arg;
  (void)os_can_set_mode(h, OS_CAN_MODE_INTERNAL_LOOPBACK);
  return TEST_THREAD_RET_ZERO;
}

/* 8/16: ETH */
typedef struct s6_eth_hw
{
  os_eth_backend   base;
  s6_order_tracker tr;
} s6_eth_hw;

static os_result s6_eth_ifup(os_eth_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static void s6_eth_ifdown(os_eth_backend *hw)
{
  (void)hw;
}

static os_result s6_eth_set_link(os_eth_backend *hw,
                                 const os_phy_link_status *st)
{
  (void)hw;
  (void)st;
  return OS_RESULT_OK;
}

static os_result s6_eth_tx_begin(os_eth_backend *hw,
                                 uint32_t len,
                                 uint8_t **dst,
                                 uint32_t *tok)
{
  (void)hw;
  (void)len;
  (void)dst;
  (void)tok;
  return os_typed_res(OS_BUSY, OS_DOMAIN_NET, 0u, 0u);
}

static os_result s6_eth_tx_commit(os_eth_backend *hw,
                                  uint32_t len,
                                  uint32_t tok)
{
  (void)hw;
  (void)len;
  (void)tok;
  return OS_RESULT_OK;
}

static void s6_eth_tx_abort(os_eth_backend *hw, uint32_t tok)
{
  (void)hw;
  (void)tok;
}

static bool s6_eth_rx_peek(os_eth_backend *hw,
                           const uint8_t **frame,
                           uint16_t *len,
                           uint32_t *tok)
{
  (void)hw;
  (void)frame;
  (void)len;
  (void)tok;
  return false;
}

static void s6_eth_rx_consume(os_eth_backend *hw, uint32_t tok, bool delivered)
{
  (void)hw;
  (void)tok;
  (void)delivered;
}

static os_result s6_eth_mdio_read(os_eth_backend *hw,
                                  uint8_t addr,
                                  uint8_t reg,
                                  uint16_t *val)
{
  s6_eth_hw *m = OS_CONTAINER_OF(hw, s6_eth_hw, base);
  (void)addr;
  (void)reg;
  s6_tracker_run_slow_op(&m->tr);
  if (val != NULL)
    {
      *val = 0x782Du;
    }
  return OS_RESULT_OK;
}

static os_result s6_eth_mdio_write(os_eth_backend *hw,
                                   uint8_t addr,
                                   uint8_t reg,
                                   uint16_t val)
{
  (void)hw;
  (void)addr;
  (void)reg;
  (void)val;
  return OS_RESULT_OK;
}

static os_result s6_eth_get_mac(os_eth_backend *hw, uint8_t out_mac[6])
{
  (void)hw;
  out_mac[0] = 0x02u;
  out_mac[1] = 0x11u;
  out_mac[2] = 0x22u;
  out_mac[3] = 0x33u;
  out_mac[4] = 0x44u;
  out_mac[5] = 0x55u;
  return OS_RESULT_OK;
}

static os_result s6_eth_shutdown(os_eth_backend *hw)
{
  s6_eth_hw *m = OS_CONTAINER_OF(hw, s6_eth_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_eth_backend_ops g_s6_eth_ops =
{
  .ifup       = s6_eth_ifup,
  .ifdown     = s6_eth_ifdown,
  .set_link   = s6_eth_set_link,
  .tx_begin   = s6_eth_tx_begin,
  .tx_commit  = s6_eth_tx_commit,
  .tx_abort   = s6_eth_tx_abort,
  .rx_peek    = s6_eth_rx_peek,
  .rx_consume = s6_eth_rx_consume,
  .mdio_read  = s6_eth_mdio_read,
  .mdio_write = s6_eth_mdio_write,
  .get_mac    = s6_eth_get_mac,
  .shutdown   = s6_eth_shutdown
};

static os_result s6_phy_poll_link(os_phy_backend *phy, os_phy_link_status *st)
{
  (void)phy;
  st->link_up = true;
  st->full_duplex = true;
  st->speed_mbps = 100u;
  return OS_RESULT_OK;
}

static os_result s6_phy_shutdown(os_phy_backend *phy)
{
  (void)phy;
  return OS_RESULT_OK;
}

static const os_phy_backend_ops g_s6_phy_ops =
{
  .poll_link = s6_phy_poll_link,
  .shutdown  = s6_phy_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL s6_eth_worker(void *arg)
{
  os_eth h = *(os_eth *)arg;
  uint16_t val = 0u;
  (void)os_eth_phy_read(h, 1u, &val);
  return TEST_THREAD_RET_ZERO;
}

/* 9/16: DISPLAY */
typedef struct s6_disp_hw
{
  os_display_backend base;
  s6_order_tracker   tr;
} s6_disp_hw;

static os_result s6_disp_open(os_display_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s6_disp_close(os_display_backend *b)
{
  s6_disp_hw *m = OS_CONTAINER_OF(b, s6_disp_hw, base);
  s6_tracker_record_teardown(&m->tr);
}

static os_result s6_disp_start(os_display_backend *b,
                               const os_display_layer_hw *layers,
                               uint32_t cnt,
                               uint32_t bg)
{
  s6_disp_hw *m = OS_CONTAINER_OF(b, s6_disp_hw, base);
  (void)layers;
  (void)cnt;
  (void)bg;
  s6_tracker_run_slow_op(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_disp_stop(os_display_backend *b, os_deadline dl)
{
  (void)b;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s6_disp_submit(os_display_backend *b,
                                const os_display_layer_hw *layers,
                                uint32_t cnt)
{
  (void)b;
  (void)layers;
  (void)cnt;
  return OS_RESULT_OK;
}

static const os_display_backend_ops g_s6_disp_ops =
{
  .session_open  = s6_disp_open,
  .session_close = s6_disp_close,
  .start_scanout = s6_disp_start,
  .stop_scanout  = s6_disp_stop,
  .submit_layers = s6_disp_submit
};

static test_thread_ret_t TEST_THREAD_CALL s6_disp_worker(void *arg)
{
  os_display h = *(os_display *)arg;
  (void)os_display_set_power(h, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

/* 10/16: GFX2D */
typedef struct s6_gfx_hw
{
  os_gfx2d_backend base;
  s6_order_tracker tr;
} s6_gfx_hw;

static os_result s6_gfx_open(os_gfx2d_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s6_gfx_close(os_gfx2d_backend *b)
{
  s6_gfx_hw *m = OS_CONTAINER_OF(b, s6_gfx_hw, base);
  s6_tracker_record_teardown(&m->tr);
}

static os_result s6_gfx_start(os_gfx2d_backend *b, const os_gfx2d_hw_op *op)
{
  s6_gfx_hw *m = OS_CONTAINER_OF(b, s6_gfx_hw, base);
  (void)op;
  /* Non-blocking under spinlock: hold active_ops via OS_PENDING */
  atomic_store(&m->tr.in_op, true);
  return os_typed_res(OS_PENDING, OS_DOMAIN_GFX2D, 0u, 0u);
}

static os_result s6_gfx_abort(os_gfx2d_backend *b)
{
  s6_gfx_hw *m = OS_CONTAINER_OF(b, s6_gfx_hw, base);
  /* Invoked in worker thread outside spinlock while active_ops == 1 */
  test_sleep_ms(3u);
  atomic_store(&m->tr.op_exited, true);
  return OS_RESULT_OK;
}

static const os_gfx2d_backend_ops g_s6_gfx_ops =
{
  .session_open  = s6_gfx_open,
  .session_close = s6_gfx_close,
  .start         = s6_gfx_start,
  .abort_hw      = s6_gfx_abort
};

typedef struct s6_gfx_ctx
{
  os_gfx2d    h;
  os_surface *dst;
} s6_gfx_ctx;

static test_thread_ret_t TEST_THREAD_CALL s6_gfx_worker(void *arg)
{
  s6_gfx_ctx *c = (s6_gfx_ctx *)arg;
  os_rect r = { 0u, 0u, 8u, 8u };
  (void)os_gfx2d_fill(c->h, c->dst, r, 0xFF00FF00u, OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

/* 11/16: JPEG */
typedef struct s6_jpeg_hw
{
  os_jpeg_backend  base;
  s6_order_tracker tr;
} s6_jpeg_hw;

static os_result s6_jpeg_open(os_jpeg_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s6_jpeg_close(os_jpeg_backend *b)
{
  s6_jpeg_hw *m = OS_CONTAINER_OF(b, s6_jpeg_hw, base);
  s6_tracker_record_teardown(&m->tr);
}

static os_result s6_jpeg_decode(os_jpeg_backend *b,
                                const os_jpeg_decode_rgb_req *req,
                                os_deadline dl)
{
  s6_jpeg_hw *m = OS_CONTAINER_OF(b, s6_jpeg_hw, base);
  (void)req;
  (void)dl;
  s6_tracker_run_slow_op(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_jpeg_abort(os_jpeg_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static const os_jpeg_backend_ops g_s6_jpeg_ops =
{
  .session_open  = s6_jpeg_open,
  .session_close = s6_jpeg_close,
  .decode_rgb    = s6_jpeg_decode,
  .abort_hw      = s6_jpeg_abort
};

typedef struct s6_jpeg_ctx
{
  os_jpeg        h;
  const uint8_t *src;
  size_t         len;
  os_surface    *dst;
} s6_jpeg_ctx;

static test_thread_ret_t TEST_THREAD_CALL s6_jpeg_worker(void *arg)
{
  s6_jpeg_ctx *c = (s6_jpeg_ctx *)arg;
  (void)os_jpeg_decode(c->h, c->src, c->len, c->dst, NULL, OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

/* 12/16: INPUT */
typedef struct s6_input_hw
{
  os_input_backend base;
  s6_order_tracker tr;
} s6_input_hw;

static os_result s6_input_start(os_input_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s6_input_stop(os_input_backend *hw)
{
  s6_input_hw *m = OS_CONTAINER_OF(hw, s6_input_hw, base);
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static os_result s6_input_set_power(os_input_backend *hw,
                                    os_input_power_state st)
{
  s6_input_hw *m = OS_CONTAINER_OF(hw, s6_input_hw, base);
  (void)st;
  s6_tracker_run_slow_op(&m->tr);
  return OS_RESULT_OK;
}

static const os_input_backend_ops g_s6_input_ops =
{
  .start     = s6_input_start,
  .stop      = s6_input_stop,
  .set_power = s6_input_set_power
};

static test_thread_ret_t TEST_THREAD_CALL s6_input_worker(void *arg)
{
  os_input h = *(os_input *)arg;
  (void)os_input_set_power(h, OS_INPUT_POWER_SLEEP);
  return TEST_THREAD_RET_ZERO;
}

/* 13/16: RTC */
typedef struct s6_rtc_hw
{
  os_rtc_backend   base;
  s6_order_tracker tr;
} s6_rtc_hw;

static os_result s6_rtc_get_time(os_rtc_backend *b,
                                 os_rtc_time *out,
                                 os_deadline dl)
{
  s6_rtc_hw *m = OS_CONTAINER_OF(b, s6_rtc_hw, base);
  (void)dl;
  s6_tracker_run_slow_op(&m->tr);
  memset(out, 0, sizeof(*out));
  out->year = 2026u;
  out->month = 12u;
  out->day = 8u;
  out->weekday = 2u;
  return OS_RESULT_OK;
}

static os_result s6_rtc_set_time(os_rtc_backend *b,
                                 const os_rtc_time *t,
                                 os_deadline dl)
{
  (void)b;
  (void)t;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s6_rtc_set_alarm(os_rtc_backend *b,
                                  uint8_t id,
                                  const os_rtc_alarm_config *cfg,
                                  os_deadline dl,
                                  bool *due)
{
  (void)b;
  (void)id;
  (void)cfg;
  (void)dl;
  if (due != NULL)
    {
      *due = false;
    }
  return OS_RESULT_OK;
}

static os_result s6_rtc_cancel_alarm(os_rtc_backend *b,
                                     uint8_t id,
                                     os_deadline dl)
{
  s6_rtc_hw *m = OS_CONTAINER_OF(b, s6_rtc_hw, base);
  (void)id;
  (void)dl;
  s6_tracker_record_teardown(&m->tr);
  return OS_RESULT_OK;
}

static const os_rtc_backend_ops g_s6_rtc_ops =
{
  .get_time     = s6_rtc_get_time,
  .set_time     = s6_rtc_set_time,
  .set_alarm    = s6_rtc_set_alarm,
  .cancel_alarm = s6_rtc_cancel_alarm
};

static test_thread_ret_t TEST_THREAD_CALL s6_rtc_worker(void *arg)
{
  os_rtc h = *(os_rtc *)arg;
  os_rtc_time t;
  memset(&t, 0, sizeof(t));
  (void)os_rtc_get_time(h, &t, OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

/* 14/16: WDT */
typedef struct s6_wdt_hw
{
  os_wdt_backend   base;
  s6_order_tracker tr;
} s6_wdt_hw;

static os_result s6_wdt_open(os_wdt_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s6_wdt_close(os_wdt_backend *b)
{
  s6_wdt_hw *m = OS_CONTAINER_OF(b, s6_wdt_hw, base);
  s6_tracker_record_teardown(&m->tr);
}

static os_result s6_wdt_start(os_wdt_backend *b,
                              const os_wdt_config *cfg,
                              os_wdt_hw_timing *out)
{
  s6_wdt_hw *m = OS_CONTAINER_OF(b, s6_wdt_hw, base);
  s6_tracker_run_slow_op(&m->tr);
  out->actual_timeout_us = cfg->timeout_us;
  out->actual_window_min_us = 0u;
  out->actual_pretimeout_us = 0u;
  return OS_RESULT_OK;
}

static os_result s6_wdt_feed(os_wdt_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static os_result s6_wdt_stop(os_wdt_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static const os_wdt_backend_ops g_s6_wdt_ops =
{
  .session_open  = s6_wdt_open,
  .session_close = s6_wdt_close,
  .start         = s6_wdt_start,
  .feed          = s6_wdt_feed,
  .stop          = s6_wdt_stop
};

static test_thread_ret_t TEST_THREAD_CALL s6_wdt_worker(void *arg)
{
  os_wdt h = *(os_wdt *)arg;
  os_wdt_config cfg = { 100000u, 0u, 0u };
  (void)os_wdt_start(h, &cfg);
  return TEST_THREAD_RET_ZERO;
}

/* 15/16: CRC */
typedef struct s6_crc_hw
{
  os_crc_backend   base;
  s6_order_tracker tr;
} s6_crc_hw;

static os_result s6_crc_open(os_crc_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s6_crc_close(os_crc_backend *b)
{
  s6_crc_hw *m = OS_CONTAINER_OF(b, s6_crc_hw, base);
  s6_tracker_record_teardown(&m->tr);
}

static os_result s6_crc_acc(os_crc_backend *b,
                            const os_crc_config *cfg,
                            uint32_t init_state,
                            const uint8_t *data,
                            size_t len,
                            uint32_t *out_state)
{
  s6_crc_hw *m = OS_CONTAINER_OF(b, s6_crc_hw, base);
  (void)cfg;
  (void)data;
  (void)len;
  s6_tracker_run_slow_op(&m->tr);
  *out_state = init_state;
  return OS_RESULT_OK;
}

static const os_crc_backend_ops g_s6_crc_ops =
{
  .session_open  = s6_crc_open,
  .session_close = s6_crc_close,
  .accumulate    = s6_crc_acc
};

static test_thread_ret_t TEST_THREAD_CALL s6_crc_worker(void *arg)
{
  os_crc h = *(os_crc *)arg;
  static const uint8_t buf[8] = { 1u, 2u, 3u, 4u };
  os_crc_config cfg;
  uint32_t out = 0u;
  (void)os_crc_config_from_preset(OS_CRC_PRESET_CRC32_IEEE, &cfg);
  (void)os_crc_compute_timed(h, &cfg, buf, sizeof(buf), &out,
                             OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

/* 16/16: RNG */
typedef struct s6_rng_hw
{
  os_rng_backend   base;
  s6_order_tracker tr;
} s6_rng_hw;

static os_result s6_rng_open(os_rng_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void s6_rng_close(os_rng_backend *b)
{
  s6_rng_hw *m = OS_CONTAINER_OF(b, s6_rng_hw, base);
  s6_tracker_record_teardown(&m->tr);
}

static os_result s6_rng_gen(os_rng_backend *b,
                            uint8_t *buf,
                            size_t len,
                            os_deadline dl,
                            os_rng_slice_diag *diag)
{
  s6_rng_hw *m = OS_CONTAINER_OF(b, s6_rng_hw, base);
  (void)dl;
  if (diag != NULL)
    {
      diag->seed_errors = 0u;
      diag->clock_errors = 0u;
    }
  s6_tracker_run_slow_op(&m->tr);
  memset(buf, 0x3Cu, len);
  return OS_RESULT_OK;
}

static const os_rng_backend_ops g_s6_rng_ops =
{
  .session_open  = s6_rng_open,
  .session_close = s6_rng_close,
  .generate      = s6_rng_gen
};

static test_thread_ret_t TEST_THREAD_CALL s6_rng_worker(void *arg)
{
  os_rng h = *(os_rng *)arg;
  uint8_t buf[8];
  (void)os_rng_fill(h, buf, sizeof(buf), OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

static int verify_s6_force_reset(s6_order_tracker *tr,
                                 void (*reset_fn)(void),
                                 test_thread_t th)
{
  uint32_t hits;

  TEST_CHECK(wait_flag_true(&tr->in_op, 1000u));
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 4u);
  atomic_store(&tr->reset_armed, true);
  reset_fn();
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  TEST_CHECK(test_thread_join(th));

  TEST_CHECK(hits > 0u);
  TEST_CHECK(atomic_load(&tr->op_exited));
  TEST_CHECK(atomic_load(&tr->teardown_calls) > 0u);
  TEST_CHECK(atomic_load(&tr->premature_teardown) == 0u);
  return 0;
}

static int test_s2_bug11_all_16_families_reset_force(void)
{
  TEST_CHECK(setup_shared_dma_topology() == 0);

  /* 1/16: gpio */
  {
    os_gpio_dev st;
    os_gpio_family_config_t fcfg;
    os_device_desc desc;
    s6_gpio_hw hw;
    os_gpio h = OS_GPIO_INVALID;
    test_thread_t th;

    os_gpio_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    atomic_store(&hw.slow_read, false);
    fcfg.caps = OS_GPIO_CAP_INPUT;
    fcfg.initial_direction = OS_GPIO_DIR_INPUT;
    fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
    fcfg.initial_pull = OS_GPIO_PULL_NONE;
    fcfg.initial_level = OS_GPIO_INACTIVE;
    hw.base.ops = &g_s6_gpio_ops;
    desc = make_dev_desc("s6_gpio", OS_FAMILY_GPIO, &st, &fcfg);
    TEST_CHECK(os_gpio_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
    atomic_store(&hw.slow_read, true);
    TEST_CHECK(test_thread_start(&th, s6_gpio_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_gpio_family_reset, th) == 0);
  }

  /* 2/16: pwm */
  {
    os_pwm_dev st;
    os_pwm_family_config_t fcfg;
    os_device_desc desc;
    s6_pwm_hw hw;
    os_pwm h = OS_PWM_INVALID;
    test_thread_t th;

    os_pwm_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.initial_period_ns = UINT64_C(1000000);
    fcfg.initial_duty_ppm = 500000u;
    fcfg.polarity = OS_PWM_POLARITY_ACTIVE_HIGH;
    fcfg.idle_level = OS_PWM_IDLE_LOW;
    hw.base.ops = &g_s6_pwm_ops;
    desc = make_dev_desc("s6_pwm", OS_FAMILY_PWM, &st, &fcfg);
    TEST_CHECK(os_pwm_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_pwm_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_pwm_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_pwm_family_reset, th) == 0);
  }

  /* 3/16: adc */
  {
    os_adc_dev st;
    os_adc_family_config_t fcfg;
    os_device_desc desc;
    s6_adc_hw hw;
    os_adc h = OS_ADC_INVALID;
    test_thread_t th;

    os_adc_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.resolution_bits = 12u;
    fcfg.group_channel_count = 1u;
    fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
    fcfg.internal_kind = OS_ADC_INTERNAL_NONE;
    fcfg.full_scale_code = 4095u;
    fcfg.vref_uv = 3300000u;
    hw.base.ops = &g_s6_adc_ops;
    desc = make_dev_desc("s6_adc", OS_FAMILY_ADC, &st, &fcfg);
    TEST_CHECK(os_adc_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_adc_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_adc_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_adc_family_reset, th) == 0);
  }

  /* 4/16: adc_stream */
  {
    os_adc_stream_dev st;
    os_adc_stream_family_config_t fcfg;
    os_device_desc desc;
    s6_adcs_hw hw;
    os_adc_stream h = OS_ADC_STREAM_INVALID;
    test_thread_t th;

    os_adc_stream_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.resolution_bits = 12u;
    fcfg.channel_count = 2u;
    fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
    fcfg.full_scale_code = 4095u;
    fcfg.vref_uv = 3300000u;
    fcfg.actual_sample_hz = 10000u;
    fcfg.ring_frames = 64u;
    fcfg.dma_master_id = 1u;
    hw.base.ops = &g_s6_adcs_ops;
    TEST_CHECK(setup_shared_dma_topology() == 0);
    desc = make_dev_desc("s6_adcs", OS_FAMILY_ADC_STREAM, &st, &fcfg);
    TEST_CHECK(os_adc_stream_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_adcs_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_adc_stream_family_reset, th) == 0);
  }

  /* 5/16: dac */
  {
    os_dac_dev st;
    os_dac_family_config_t fcfg;
    os_device_desc desc;
    s6_dac_hw hw;
    os_dac h = OS_DAC_INVALID;
    test_thread_t th;

    os_dac_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.full_scale_code = 4095u;
    fcfg.vref_mv = 3300u;
    fcfg.resolution_bits = 12u;
    fcfg.channel_count = 1u;
    fcfg.output_modes_packed = (uint32_t)OS_DAC_OUTPUT_BUFFERED;
    hw.base.ops = &g_s6_dac_ops;
    desc = make_dev_desc("s6_dac", OS_FAMILY_DAC, &st, &fcfg);
    TEST_CHECK(os_dac_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_dac_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_dac_family_reset, th) == 0);
  }

  /* 6/16: timer */
  {
    os_timer_dev st;
    os_timer_family_config_t fcfg;
    os_device_desc desc;
    s6_timer_hw hw;
    os_timer h = OS_TIMER_INVALID;
    test_thread_t th;

    os_timer_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.mode = OS_TIMER_MODE_PERIODIC;
    fcfg.initial_period_ns = UINT64_C(1000000);
    fcfg.trgo = OS_TIMER_TRGO_NONE;
    hw.base.ops = &g_s6_timer_ops;
    hw.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
    hw.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
    hw.base.info.timer_clk_hz = 1000000u;
    hw.base.info.tick_hz = 1000000u;
    hw.base.info.counter_bits = 32u;
    hw.base.info.trgo = OS_TIMER_TRGO_NONE;
    desc = make_dev_desc("s6_timer", OS_FAMILY_TIMER, &st, &fcfg);
    TEST_CHECK(os_timer_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_timer_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_timer_family_reset, th) == 0);
  }

  /* 7/16: can */
  {
    os_can_dev st;
    os_can_family_config_t fcfg;
    os_device_desc desc;
    s6_can_hw hw;
    os_can h = OS_CAN_INVALID;
    test_thread_t th;

    os_can_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.nominal_bps = 500000u;
    fcfg.rx_ring_buf = hw.rx_ring;
    fcfg.sw_rx_ring_frames = 8u;
    fcfg.max_payload_bytes = 8u;
    fcfg.initial_mode = OS_CAN_MODE_NORMAL;
    hw.base.ops = &g_s6_can_ops;
    desc = make_dev_desc("s6_can", OS_FAMILY_CAN, &st, &fcfg);
    TEST_CHECK(os_can_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_can_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_can_family_reset, th) == 0);
  }

  /* 8/16: eth */
  {
    os_eth_dev st;
    os_eth_family_config_t fcfg;
    os_device_desc desc;
    s6_eth_hw hw;
    os_phy_backend phy;
    os_phy_info pinfo;
    os_eth_dev *edev;
    os_eth h = OS_ETH_INVALID;
    test_thread_t th;

    os_eth_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    memset(&phy, 0, sizeof(phy));
    memset(&pinfo, 0, sizeof(pinfo));
    s6_tracker_reset(&hw.tr);
    fcfg.netif_prefix = "eth";
    fcfg.tx_desc_count = 4u;
    fcfg.rx_desc_count = 4u;
    hw.base.ops = &g_s6_eth_ops;
    phy.ops = &g_s6_phy_ops;
    pinfo.phy_addr = 1u;
    pinfo.phy_id = 0x12345678u;
    pinfo.poll_interval_ms = 100u;
    desc = make_dev_desc("s6_eth", OS_FAMILY_ETH, &st, &fcfg);
    edev = (os_eth_register_device(&desc, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
    TEST_CHECK(edev != NULL);
    TEST_CHECK(os_eth_attach_phy(edev, &phy, &pinfo).code == OS_OK);
    TEST_CHECK(os_eth_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_eth_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_eth_family_reset, th) == 0);
  }

  /* 9/16: display */
  {
    os_display_dev st;
    os_display_family_config_t fcfg;
    os_device_desc desc;
    s6_disp_hw hw;
    os_display h = OS_DISPLAY_INVALID;
    test_thread_t th;

    os_display_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.default_brightness_ppm = OS_DISPLAY_BRIGHTNESS_MAX_PPM;
    hw.base.ops = &g_s6_disp_ops;
    hw.base.dma_master_id = TEST_MASTER_DISPLAY;
    hw.base.info.width = 64u;
    hw.base.info.height = 64u;
    hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
    hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
    hw.base.info.max_layers = 1u;
    hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
    hw.base.info.fb_align_bytes = 32u;
    desc = make_dev_desc("s6_disp", OS_FAMILY_DISPLAY, &st, &fcfg);
    TEST_CHECK(os_display_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_disp_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_display_family_reset, th) == 0);
  }

  /* 10/16: gfx2d */
  {
    os_gfx2d_dev st;
    os_gfx2d_family_config_t fcfg;
    os_device_desc desc;
    s6_gfx_hw hw;
    os_gfx2d h = OS_GFX2D_INVALID;
    os_surface surf;
    os_surface_spec spec;
    s6_gfx_ctx ctx;
    test_thread_t th;

    os_gfx2d_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    hw.base.ops = &g_s6_gfx_ops;
    hw.base.dma_master_id = TEST_MASTER_GFX2D;
    hw.base.info.caps = OS_GFX2D_CAP_FILL;
    hw.base.info.supported_src_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
    hw.base.info.supported_dst_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
    hw.base.info.clock_hz = 100000000u;
    hw.base.info.max_width = 256u;
    hw.base.info.max_height = 256u;
    hw.base.info.surface_align_bytes = 32u;
    hw.base.info.src_align_bytes = 4u;
    desc = make_dev_desc("s6_gfx", OS_FAMILY_GFX2D, &st, &fcfg);
    TEST_CHECK(os_gfx2d_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_gfx2d_open_device(&desc, &h).code == OS_OK);
    memset(&spec, 0, sizeof(spec));
    spec.width = 16u;
    spec.height = 16u;
    spec.format = OS_PIXEL_FMT_RGB565;
    TEST_CHECK(os_gfx2d_surface_wrap(h, g_test_dma_arena, 2048u, 64u, &spec,
                                     &surf).code == OS_OK);
    ctx.h = h;
    ctx.dst = &surf;
    TEST_CHECK(test_thread_start(&th, s6_gfx_worker, &ctx));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_gfx2d_family_reset, th) == 0);
  }

  /* 11/16: jpeg */
  {
    os_jpeg_dev st;
    os_jpeg_family_config_t fcfg;
    os_device_desc desc;
    s6_jpeg_hw hw;
    os_jpeg h = OS_JPEG_INVALID;
    os_surface surf;
    os_surface_spec spec;
    uint8_t jpg[160];
    size_t jpg_len;
    s6_jpeg_ctx ctx;
    test_thread_t th;

    os_jpeg_family_reset();
    jpg_len = build_min_gray8x8_jpeg(jpg, sizeof(jpg));
    TEST_CHECK(jpg_len > 0u);
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    hw.base.ops = &g_s6_jpeg_ops;
    hw.base.mode = OS_JPEG_BACKEND_DIRECT_RGB;
    hw.base.dma_master_id = TEST_MASTER_JPEG;
    hw.base.info.caps = OS_JPEG_CAP_DECODE | OS_JPEG_CAP_CHROMA_GRAY |
                        OS_JPEG_CAP_DIRECT_RGB_DMA;
    hw.base.info.supported_pixel_formats =
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
    hw.base.info.clock_hz = 100000000u;
    hw.base.info.max_width = 256u;
    hw.base.info.max_height = 256u;
    hw.base.info.surface_align_bytes = 32u;
    hw.base.info.src_align_bytes = 1u;
    desc = make_dev_desc("s6_jpeg", OS_FAMILY_JPEG, &st, &fcfg);
    TEST_CHECK(os_jpeg_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_jpeg_open_device(&desc, &h).code == OS_OK);
    memset(&spec, 0, sizeof(spec));
    spec.width = 8u;
    spec.height = 8u;
    spec.format = OS_PIXEL_FMT_RGB565;
    TEST_CHECK(os_jpeg_surface_wrap(h, g_test_dma_arena, 2048u, 32u, &spec,
                                    &surf).code == OS_OK);
    ctx.h = h;
    ctx.src = jpg;
    ctx.len = jpg_len;
    ctx.dst = &surf;
    TEST_CHECK(test_thread_start(&th, s6_jpeg_worker, &ctx));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_jpeg_family_reset, th) == 0);
  }

  /* 12/16: input */
  {
    os_input_dev st;
    _Alignas(8) os_input_event ring[8];
    os_input_family_config_t fcfg;
    os_device_desc desc;
    s6_input_hw hw;
    os_input h = OS_INPUT_INVALID;
    test_thread_t th;

    os_input_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    fcfg.event_ring = (uint8_t *)ring;
    fcfg.event_ring_bytes = (uint32_t)sizeof(ring);
    hw.base.ops = &g_s6_input_ops;
    hw.base.info.caps = OS_INPUT_CAP_KEY | OS_INPUT_CAP_SLEEP;
    hw.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);
    desc = make_dev_desc("s6_input", OS_FAMILY_INPUT, &st, &fcfg);
    TEST_CHECK(os_input_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_input_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_input_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_input_family_reset, th) == 0);
  }

  /* 13/16: rtc */
  {
    os_rtc_dev st;
    os_rtc_family_config_t fcfg;
    os_device_desc desc;
    s6_rtc_hw hw;
    os_rtc h = OS_RTC_INVALID;
    os_rtc_alarm_config acfg;
    test_thread_t th;

    os_rtc_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    memset(&acfg, 0, sizeof(acfg));
    s6_tracker_reset(&hw.tr);
    hw.base.ops = &g_s6_rtc_ops;
    hw.base.info.caps = OS_RTC_CAP_ALARM;
    hw.base.info.clock_source = OS_RTC_CLK_LSE;
    hw.base.info.clock_hz = 32768u;
    hw.base.info.min_year = 2000u;
    hw.base.info.max_year = 2099u;
    hw.base.info.alarm_count = 1u;
    hw.base.initial_calendar_valid = true;
    desc = make_dev_desc("s6_rtc", OS_FAMILY_RTC, &st, &fcfg);
    TEST_CHECK(os_rtc_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);
    acfg.mode = OS_RTC_ALARM_MATCH;
    acfg.match_mask = OS_RTC_MATCH_SECOND;
    acfg.time.second = 30u;
    TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_rtc_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_rtc_family_reset, th) == 0);
  }

  /* 14/16: wdt */
  {
    os_wdt_dev st;
    os_wdt_family_config_t fcfg;
    os_device_desc desc;
    s6_wdt_hw hw;
    os_wdt h = OS_WDT_INVALID;
    test_thread_t th;

    os_wdt_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    hw.base.ops = &g_s6_wdt_ops;
    hw.base.info.min_timeout_us = 1000u;
    hw.base.info.max_timeout_us = 10000000u;
    hw.base.info.clock_hz = 32000u;
    hw.base.info.caps = OS_WDT_CAP_STOPPABLE;
    desc = make_dev_desc("s6_wdt", OS_FAMILY_WDT, &st, &fcfg);
    TEST_CHECK(os_wdt_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_wdt_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_wdt_family_reset, th) == 0);
  }

  /* 15/16: crc */
  {
    os_crc_dev st;
    os_crc_family_config_t fcfg;
    os_device_desc desc;
    s6_crc_hw hw;
    os_crc h = OS_CRC_INVALID;
    test_thread_t th;

    os_crc_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    hw.base.ops = &g_s6_crc_ops;
    hw.base.info.width_mask = OS_CRC_WIDTH_BIT(32);
    hw.base.info.caps = OS_CRC_CAP_CUSTOM_POLY | OS_CRC_CAP_CUSTOM_INIT |
                        OS_CRC_CAP_REFLECT_IN;
    hw.base.info.default_poly = UINT32_C(0x04C11DB7);
    hw.base.info.default_init = UINT32_C(0xFFFFFFFF);
    hw.base.info.clock_hz = 100000000u;
    desc = make_dev_desc("s6_crc", OS_FAMILY_CRC, &st, &fcfg);
    TEST_CHECK(os_crc_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_crc_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_crc_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_crc_family_reset, th) == 0);
  }

  /* 16/16: rng */
  {
    os_rng_dev st;
    os_rng_family_config_t fcfg;
    os_device_desc desc;
    s6_rng_hw hw;
    os_rng h = OS_RNG_INVALID;
    test_thread_t th;

    os_rng_family_reset();
    memset(&st, 0, sizeof(st));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&hw, 0, sizeof(hw));
    s6_tracker_reset(&hw.tr);
    hw.base.ops = &g_s6_rng_ops;
    hw.base.info.caps = OS_RNG_CAP_TRNG;
    hw.base.info.clock_hz = 48000000u;
    hw.base.info.word_bytes = 4u;
    desc = make_dev_desc("s6_rng", OS_FAMILY_RNG, &st, &fcfg);
    TEST_CHECK(os_rng_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_rng_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, s6_rng_worker, &h));
    TEST_CHECK(verify_s6_force_reset(&hw.tr, os_rng_family_reset, th) == 0);
  }

  return 0;
}

/* =========================================================================
 * SECTION 7: T2-RTC-WATCHER (S2-BUG-12)
 * os_rtc_add_watcher() while os_rtc_close() is blocked on an active op
 * (closing == true) MUST return OS_CANCELLED (matching os_rtc_remove_watcher).
 * =========================================================================
 */

static void s7_rtc_dummy_alarm(os_rtc_watcher *self,
                               const os_rtc_alarm_event *ev)
{
  (void)self;
  (void)ev;
}

static int test_s2_bug12_rtc_add_watcher_while_closing(void)
{
  os_rtc_dev dev_store;
  os_rtc_family_config_t fcfg;
  os_device_desc desc;
  s1_rtc_mock mock;
  os_rtc h = OS_RTC_INVALID;
  s1_rtc_worker_ctx gctx;
  s1_rtc_worker_ctx cctx;
  os_rtc_watcher w;
  test_thread_t tg;
  test_thread_t tc;
  os_result add_res;
  os_result rem_res;
  uint32_t tries;

  os_rtc_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));
  memset(&gctx, 0, sizeof(gctx));
  memset(&cctx, 0, sizeof(cctx));
  memset(&w, 0, sizeof(w));

  mock.base.ops = &g_s1_rtc_ops;
  mock.base.info.caps = OS_RTC_CAP_ALARM;
  mock.base.info.clock_source = OS_RTC_CLK_LSE;
  mock.base.info.clock_hz = 32768u;
  mock.base.info.min_year = 2000u;
  mock.base.info.max_year = 2099u;
  mock.base.info.alarm_count = 1u;
  mock.base.initial_calendar_valid = true;

  desc = make_dev_desc("rtc_s2_12", OS_FAMILY_RTC, &dev_store, &fcfg);
  TEST_CHECK(os_rtc_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);

  /* Hold an active op inside get_time so os_rtc_close() blocks with closing=true */
  gctx.h = h;
  gctx.kind = 1;
  cctx.h = h;
  cctx.kind = 2;
  atomic_store(&mock.in_get_time, false);
  atomic_store(&mock.hold_get_time, true);
  atomic_store(&mock.release_get_time, false);

  TEST_CHECK(test_thread_start(&tg, s1_rtc_worker, &gctx));
  TEST_CHECK(wait_flag_true(&mock.in_get_time, 1000u));

  TEST_CHECK(test_thread_start(&tc, s1_rtc_worker, &cctx));
  TEST_CHECK(wait_flag_true(&cctx.started, 1000u));

  /* Wait until os_rtc_close() has entered and marked session->closing = true */
  {
    os_rtc_state st;
    bool close_latched = false;
    for (tries = 0u; tries < 200u; tries++)
      {
        if (os_rtc_get_state(h, &st).code == OS_NOT_FOUND)
          {
            close_latched = true;
            break;
          }
        test_sleep_ms(1u);
      }
    TEST_CHECK(close_latched);
  }

  /* Unattached watcher remove_watcher returns OS_NOT_FOUND (drain-only path) */
  w.on_alarm = s7_rtc_dummy_alarm;
  rem_res = os_rtc_remove_watcher(h, &w);
  TEST_CHECK(rem_res.code == OS_NOT_FOUND);

  /* S2-BUG-12: os_rtc_add_watcher() MUST return OS_CANCELLED while closing */
  add_res = os_rtc_add_watcher(h, &w, OS_RTC_EV_ALARM_0);
  TEST_CHECK(add_res.code == OS_CANCELLED);

  atomic_store(&mock.release_get_time, true);
  TEST_CHECK(test_thread_join(tg));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(gctx.res.code == OS_OK);
  TEST_CHECK(cctx.res.code == OS_OK);

  os_rtc_family_reset();
  return 0;
}

/* =========================================================================
 * SECTION 8: ROUND-2 AUDITOR #2 CLOSURE REGRESSIONS
 * (A2-P0-2, A2-P0-3, A2-P1-1, A2-P1-2, A2-P1-3, A2-P1-4, A2-P1-5,
 *  A2-P2-1, A2-P2-2)
 * =========================================================================
 */

/* --- A2-P0-2: os_display_fb_in_use() vs os_display_family_reset() --- */

typedef struct s8_disp_fb_ctx
{
  os_display        h;
  const os_surface *fb;
  atomic_bool       started;
  atomic_bool       stop;
  atomic_uint       true_count;
  atomic_uint       false_count;
} s8_disp_fb_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_disp_fb_in_use_worker(void *arg)
{
  s8_disp_fb_ctx *ctx = (s8_disp_fb_ctx *)arg;
  atomic_store(&ctx->started, true);
  while (!atomic_load(&ctx->stop))
    {
      if (os_display_fb_in_use(ctx->h, ctx->fb))
        {
          atomic_fetch_add(&ctx->true_count, 1u);
        }
      else
        {
          atomic_fetch_add(&ctx->false_count, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_a2_p0_2_display_fb_in_use_vs_reset(void)
{
  os_display_dev dev_store;
  os_display_family_config_t fcfg;
  os_device_desc desc;
  s1_disp_mock mock;
  os_surface fb;
  os_surface_spec spec;
  uint32_t seen_true_total = 0u;
  uint32_t seen_false_total = 0u;
  uint32_t i;

  os_display_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&spec, 0, sizeof(spec));
  spec.width = 64u;
  spec.height = 64u;
  spec.format = OS_PIXEL_FMT_RGB565;

  for (i = 0u; i < 24u; i++)
    {
      os_display h = OS_DISPLAY_INVALID;
      s8_disp_fb_ctx ctx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      init_s1_disp_mock(&mock, &fcfg);
      desc = make_dev_desc("disp_a2_p0_2", OS_FAMILY_DISPLAY, &dev_store, &fcfg);

      TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);
      TEST_CHECK(os_display_fb_wrap(h, g_test_dma_arena, 64u * 128u, 128u,
                                    &spec, &fb).code == OS_OK);
      TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                      OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(os_display_present(h, &fb, NULL, 0u,
                                    OS_DISPLAY_PRESENT_ASYNC,
                                    OS_DEADLINE_MS(200)).code == OS_OK);
      os_display_backend_on_reload_done(&mock.base);
      TEST_CHECK(os_display_fb_in_use(h, &fb));

      memset(&ctx, 0, sizeof(ctx));
      ctx.h = h;
      ctx.fb = &fb;
      atomic_store(&ctx.started, false);
      atomic_store(&ctx.stop, false);

      TEST_CHECK(test_thread_start(&th, s8_disp_fb_in_use_worker, &ctx));
      TEST_CHECK(wait_flag_true(&ctx.started, 1000u));
      test_sleep_ms(1u);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_display_family_reset();
      host_fault_inject_reset();

      test_sleep_ms(1u);
      atomic_store(&ctx.stop, true);
      TEST_CHECK(test_thread_join(th));
      seen_true_total += atomic_load(&ctx.true_count);
      seen_false_total += atomic_load(&ctx.false_count);
      TEST_CHECK(!os_display_fb_in_use(h, &fb));
    }

  TEST_CHECK(seen_true_total > 0u);
  TEST_CHECK(seen_false_total > 0u);
  return 0;
}

/* --- A2-P0-3: os_rtc_open_device() / os_rtc_close() vs os_rtc_family_reset() --- */

typedef struct s8_rtc_open_close_ctx
{
  const os_device_desc *desc;
  os_rtc                close_h;
  bool                  do_open_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} s8_rtc_open_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_rtc_open_close_worker(void *arg)
{
  s8_rtc_open_close_ctx *ctx = (s8_rtc_open_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->do_open_close)
    {
      os_rtc h = OS_RTC_INVALID;
      ctx->res = os_rtc_open_device(ctx->desc, &h);
      if (ctx->res.code == OS_OK)
        {
          (void)os_rtc_close(h, OS_DEADLINE_MS(100));
        }
    }
  else
    {
      ctx->res = os_rtc_close(ctx->close_h, OS_DEADLINE_MS(200));
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_a2_p0_3_rtc_open_close_vs_reset(void)
{
  os_rtc_dev dev_store;
  os_rtc_family_config_t fcfg;
  os_device_desc desc;
  s1_rtc_mock mock;
  uint32_t worker_hits = 0u;
  uint32_t i;

  os_rtc_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));
  mock.base.ops = &g_s1_rtc_ops;
  mock.base.info.caps = OS_RTC_CAP_ALARM;
  mock.base.info.clock_source = OS_RTC_CLK_LSE;
  mock.base.info.clock_hz = 32768u;
  mock.base.info.min_year = 2000u;
  mock.base.info.max_year = 2099u;
  mock.base.info.alarm_count = 1u;
  mock.base.initial_calendar_valid = true;

  for (i = 0u; i < 32u; i++)
    {
      os_rtc h0 = OS_RTC_INVALID;
      s8_rtc_open_close_ctx wopen;
      s8_rtc_open_close_ctx wclose;
      s1_rtc_worker_ctx wop;
      test_thread_t t1;
      test_thread_t t2;
      test_thread_t t3;
      bool with_active_op = ((i & 1u) != 0u);

      memset(&dev_store, 0, sizeof(dev_store));
      mock.base.owner = NULL;
      atomic_store(&mock.delay_ms, 0u);
      atomic_store(&mock.hold_get_time, false);
      atomic_store(&mock.in_get_time, false);
      atomic_store(&mock.release_get_time, false);

      desc = make_dev_desc("rtc_a2_p0_3", OS_FAMILY_RTC, &dev_store, &fcfg);
      TEST_CHECK(os_rtc_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_rtc_open_device(&desc, &h0).code == OS_OK);

      if (with_active_op)
        {
          memset(&wop, 0, sizeof(wop));
          wop.h = h0;
          wop.kind = 1;
          atomic_store(&mock.delay_ms, 2u);
          TEST_CHECK(test_thread_start(&t3, s1_rtc_worker, &wop));
          TEST_CHECK(wait_flag_true(&mock.in_get_time, 1000u));
        }

      memset(&wopen, 0, sizeof(wopen));
      wopen.desc = &desc;
      wopen.do_open_close = true;
      wopen.inject_count = ((i & 1u) == 0u) ? 1u : 0u;

      memset(&wclose, 0, sizeof(wclose));
      wclose.close_h = h0;
      wclose.do_open_close = false;
      wclose.inject_count = ((i & 1u) != 0u) ? 1u : 0u;

      TEST_CHECK(test_thread_start(&t1, s8_rtc_open_close_worker, &wopen));
      TEST_CHECK(test_thread_start(&t2, s8_rtc_open_close_worker, &wclose));
      TEST_CHECK(wait_flag_true(&wopen.started, 1000u));
      TEST_CHECK(wait_flag_true(&wclose.started, 1000u));

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_rtc_family_reset();
      host_fault_inject_reset();

      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      if (with_active_op)
        {
          TEST_CHECK(test_thread_join(t3));
        }
      worker_hits += wopen.worker_hits + wclose.worker_hits;
    }

  TEST_CHECK(worker_hits > 0u);
  return 0;
}

/* --- A2-P1-1: os_*_close() vs *_family_reset() lock release order --- */

typedef struct s8_timer_close_ctx
{
  os_timer    h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s8_timer_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_timer_close_worker(void *arg)
{
  s8_timer_close_ctx *ctx = (s8_timer_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_timer_close(ctx->h, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct s8_wdt_close_ctx
{
  os_wdt      h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s8_wdt_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_wdt_close_worker(void *arg)
{
  s8_wdt_close_ctx *ctx = (s8_wdt_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_wdt_close(ctx->h, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct s8_disp_close_ctx
{
  os_display  h;
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} s8_disp_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_disp_close_worker(void *arg)
{
  s8_disp_close_ctx *ctx = (s8_disp_close_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  ctx->res = os_display_close(ctx->h, OS_DEADLINE_MS(200));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_a2_p1_1_close_vs_reset_lock_release_order(void)
{
  uint32_t i;

  TEST_CHECK(setup_shared_dma_topology() == 0);

  /* 1/7: timer (incl. memset(d, 0) in os_timer_family_reset!) */
  {
    os_timer_dev dev_store;
    os_timer_family_config_t fcfg;
    os_device_desc desc;
    s1_timer_mock mock;
    uint32_t hits = 0u;

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.mode = OS_TIMER_MODE_PERIODIC;
    fcfg.initial_period_ns = UINT64_C(1000000);
    fcfg.trgo = OS_TIMER_TRGO_NONE;

    for (i = 0u; i < 20u; i++)
      {
        os_timer h = OS_TIMER_INVALID;
        s8_timer_close_ctx cctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s1_timer_ops;
        mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
        mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
        mock.base.info.timer_clk_hz = 1000000u;
        mock.base.info.tick_hz = 1000000u;
        mock.base.info.counter_bits = 32u;
        mock.base.info.trgo = OS_TIMER_TRGO_NONE;

        desc = make_dev_desc("tmr_p1_1", OS_FAMILY_TIMER, &dev_store, &fcfg);
        TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.inject_count = ((i & 1u) == 0u) ? 1u : 0u;
        TEST_CHECK(test_thread_start(&th, s8_timer_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_timer_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += cctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  /* 2/7: wdt */
  {
    os_wdt_dev dev_store;
    os_wdt_family_config_t fcfg;
    os_device_desc desc;
    s6_wdt_hw mock;
    uint32_t hits = 0u;

    memset(&fcfg, 0, sizeof(fcfg));

    for (i = 0u; i < 20u; i++)
      {
        os_wdt h = OS_WDT_INVALID;
        s8_wdt_close_ctx cctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        s6_tracker_reset(&mock.tr);
        mock.base.ops = &g_s6_wdt_ops;
        mock.base.info.min_timeout_us = 1000u;
        mock.base.info.max_timeout_us = 10000000u;
        mock.base.info.clock_hz = 32000u;
        mock.base.info.caps = OS_WDT_CAP_STOPPABLE;

        desc = make_dev_desc("wdt_p1_1", OS_FAMILY_WDT, &dev_store, &fcfg);
        TEST_CHECK(os_wdt_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.inject_count = ((i & 1u) == 0u) ? 1u : 0u;
        TEST_CHECK(test_thread_start(&th, s8_wdt_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_wdt_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += cctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  /* 3/7: display */
  {
    os_display_dev dev_store;
    os_display_family_config_t fcfg;
    os_device_desc desc;
    s1_disp_mock mock;
    uint32_t hits = 0u;

    for (i = 0u; i < 20u; i++)
      {
        os_display h = OS_DISPLAY_INVALID;
        s8_disp_close_ctx cctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        init_s1_disp_mock(&mock, &fcfg);
        desc = make_dev_desc("disp_p1_1", OS_FAMILY_DISPLAY, &dev_store, &fcfg);
        TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.inject_count = ((i & 1u) == 0u) ? 1u : 0u;
        TEST_CHECK(test_thread_start(&th, s8_disp_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_display_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += cctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  /* 4/7..7/7: gpio, adc, dac, input close vs reset (non-injected + injected) */
  {
    os_gpio_dev dev_store;
    os_gpio_family_config_t fcfg;
    os_device_desc desc;
    s5_gpio_mock mock;
    uint32_t hits = 0u;

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
    fcfg.initial_direction = OS_GPIO_DIR_INPUT;
    fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
    fcfg.initial_pull = OS_GPIO_PULL_NONE;
    fcfg.initial_level = OS_GPIO_INACTIVE;

    for (i = 0u; i < 16u; i++)
      {
        s5_gpio_worker_ctx wctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s5_gpio_ops;
        desc = make_dev_desc("gpio_p1_1", OS_FAMILY_GPIO, &dev_store, &fcfg);
        TEST_CHECK(os_gpio_register_device(&desc, &mock.base).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.do_close = true;
        wctx.inject_count = 2u;
        TEST_CHECK(os_gpio_open_device(&desc, &wctx.h).code == OS_OK);
        TEST_CHECK(test_thread_start(&th, s5_gpio_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_gpio_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += wctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  {
    os_adc_dev dev_store;
    os_adc_family_config_t fcfg;
    os_device_desc desc;
    s5_adc_mock mock;
    uint32_t hits = 0u;

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.resolution_bits = 12u;
    fcfg.group_channel_count = 1u;
    fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
    fcfg.internal_kind = OS_ADC_INTERNAL_NONE;
    fcfg.full_scale_code = 4095u;
    fcfg.vref_uv = 3300000u;

    for (i = 0u; i < 16u; i++)
      {
        s5_adc_worker_ctx wctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s5_adc_ops;
        desc = make_dev_desc("adc_p1_1", OS_FAMILY_ADC, &dev_store, &fcfg);
        TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.do_close = true;
        wctx.inject_count = 2u;
        TEST_CHECK(os_adc_open_device(&desc, &wctx.h).code == OS_OK);
        TEST_CHECK(test_thread_start(&th, s5_adc_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_adc_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += wctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  {
    os_dac_dev dev_store;
    os_dac_family_config_t fcfg;
    os_device_desc desc;
    s3_dac_mock mock;
    uint32_t hits = 0u;

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.full_scale_code = 4095u;
    fcfg.vref_mv = 3300u;
    fcfg.resolution_bits = 12u;
    fcfg.channel_count = 1u;
    fcfg.output_modes_packed = (uint32_t)OS_DAC_OUTPUT_BUFFERED;

    for (i = 0u; i < 16u; i++)
      {
        s3_dac_close_ctx cctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s3_dac_ops;
        desc = make_dev_desc("dac_p1_1", OS_FAMILY_DAC, &dev_store, &fcfg);
        TEST_CHECK(os_dac_register_device(&desc, &mock.base).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.inject_count = 2u;
        TEST_CHECK(os_dac_open_device(&desc, &cctx.h).code == OS_OK);
        TEST_CHECK(test_thread_start(&th, s3_dac_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_dac_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += cctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  {
    os_input_dev dev_store;
    _Alignas(8) os_input_event ring_buf[8];
    os_input_family_config_t fcfg;
    os_device_desc desc;
    s4_input_mock mock;
    uint32_t hits = 0u;

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.event_ring = (uint8_t *)ring_buf;
    fcfg.event_ring_bytes = (uint32_t)sizeof(ring_buf);

    for (i = 0u; i < 16u; i++)
      {
        s4_input_close_ctx cctx;
        test_thread_t th;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s4_input_ops;
        mock.base.info.caps = OS_INPUT_CAP_KEY;
        mock.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);
        desc = make_dev_desc("inp_p1_1", OS_FAMILY_INPUT, &dev_store, &fcfg);
        TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);

        memset(&cctx, 0, sizeof(cctx));
        cctx.inject_count = 2u;
        TEST_CHECK(os_input_open_device(&desc, &cctx.h).code == OS_OK);
        TEST_CHECK(test_thread_start(&th, s4_input_close_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_input_family_reset();
        hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();
        TEST_CHECK(test_thread_join(th));
        hits += cctx.worker_hits;
      }
    TEST_CHECK(hits > 0u);
  }

  return 0;
}

/* --- A2-P1-2: adc_stream & gpio close timeout/-ECANCELED vs family_reset --- */

typedef struct s8_gpio_slow_mock
{
  os_gpio_backend base;
  atomic_bool     hold_read;
  atomic_bool     in_read;
  atomic_bool     release_read;
  atomic_uint     last_edge_mask;
} s8_gpio_slow_mock;

static os_result s8_gpio_read_phys(os_gpio_backend *hw, bool *out_high)
{
  s8_gpio_slow_mock *m = OS_CONTAINER_OF(hw, s8_gpio_slow_mock, base);
  if (atomic_exchange(&m->hold_read, false))
    {
      atomic_store(&m->in_read, true);
      while (!atomic_load(&m->release_read))
        {
          test_sleep_ms(1u);
        }
    }
  if (out_high != NULL)
    {
      *out_high = false;
    }
  return OS_RESULT_OK;
}

static os_result s8_gpio_set_irq_edge(os_gpio_backend *hw, uint32_t edge_mask)
{
  s8_gpio_slow_mock *m = OS_CONTAINER_OF(hw, s8_gpio_slow_mock, base);
  atomic_store(&m->last_edge_mask, edge_mask);
  return OS_RESULT_OK;
}

static os_result s8_gpio_shutdown(os_gpio_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_s8_gpio_ops =
{
  .read_phys    = s8_gpio_read_phys,
  .set_irq_edge = s8_gpio_set_irq_edge,
  .shutdown     = s8_gpio_shutdown
};

static void s8_gpio_dummy_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  (void)self;
  (void)ev;
}

static int test_a2_p1_2_adc_stream_gpio_close_cancel_vs_reset(void)
{
  uint32_t i;

  /* Subtest A: adc_stream close cancel/timeout vs family_reset */
  {
    os_adc_stream_dev dev_store;
    os_adc_stream_family_config_t fcfg;
    os_device_desc desc;
    s5_adcs_mock mock;
    uint32_t closer_hits = 0u;

    os_adc_stream_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.resolution_bits = 12u;
    fcfg.channel_count = 2u;
    fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
    fcfg.full_scale_code = 4095u;
    fcfg.vref_uv = 3300000u;
    fcfg.actual_sample_hz = 10000u;
    fcfg.ring_frames = 64u;
    fcfg.dma_master_id = 1u;

    /* Part 1: non-reset -ECANCELED rollback MUST restore stream_active = true */
    {
      os_adc_stream h = OS_ADC_STREAM_INVALID;
      s5_adcs_read_ctx rctx;
      test_thread_t tr;
      os_result cres;
      uint32_t hits;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      spin_lock_init(&mock.lock);
      mock.base.ops = &g_s5_adcs_ops;
      TEST_CHECK(setup_shared_dma_topology() == 0);
      desc = make_dev_desc("adcs_p1_2a", OS_FAMILY_ADC_STREAM, &dev_store, &fcfg);
      TEST_CHECK(os_adc_stream_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

      memset(&rctx, 0, sizeof(rctx));
      rctx.h = h;
      atomic_store(&mock.hold_get_cal, true);
      atomic_store(&mock.in_get_cal, false);
      atomic_store(&mock.release_get_cal, false);
      TEST_CHECK(test_thread_start(&tr, s5_adcs_read_worker, &rctx));
      TEST_CHECK(wait_flag_true(&mock.in_get_cal, 1000u));

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 1u);
      cres = os_adc_stream_close(h, OS_DEADLINE_MS(200));
      hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();

      TEST_CHECK(cres.code != OS_OK);
      TEST_CHECK(hits >= 1u);
      TEST_CHECK(dev_store.stream_active);
      atomic_store(&mock.release_get_cal, true);
      TEST_CHECK(test_thread_join(tr));
      TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      os_adc_stream_family_reset();
    }

    /* Part 2: 20 iterations racing -ECANCELED close vs os_adc_stream_family_reset */
    for (i = 0u; i < 20u; i++)
      {
        os_adc_stream h = OS_ADC_STREAM_INVALID;
        s5_adcs_read_ctx rctx;
        s5_adcs_worker_ctx cctx;
        test_thread_t tr;
        test_thread_t tc;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s5_adcs_ops;
        TEST_CHECK(setup_shared_dma_topology() == 0);
        desc = make_dev_desc("adcs_p1_2b", OS_FAMILY_ADC_STREAM, &dev_store, &fcfg);
        TEST_CHECK(os_adc_stream_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

        memset(&rctx, 0, sizeof(rctx));
        rctx.h = h;
        atomic_store(&mock.hold_get_cal, true);
        atomic_store(&mock.in_get_cal, false);
        atomic_store(&mock.release_get_cal, false);
        TEST_CHECK(test_thread_start(&tr, s5_adcs_read_worker, &rctx));
        TEST_CHECK(wait_flag_true(&mock.in_get_cal, 1000u));

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.do_close = true;
        cctx.inject_count = 2u;
        TEST_CHECK(test_thread_start(&tc, s5_adcs_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        if (i < 4u)
          {
            test_sleep_ms(1u);
          }

        atomic_store(&mock.release_get_cal, true);
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_adc_stream_family_reset();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(tc));
        TEST_CHECK(test_thread_join(tr));
        closer_hits += cctx.worker_hits;

        /* CRITICAL A2-P1-2 assertion: stream_active MUST NEVER be corrupted back to true! */
        TEST_CHECK(!dev_store.stream_active);
        TEST_CHECK(dev_store.hw == NULL);
      }

    TEST_CHECK(closer_hits > 0u);
  }

  /* Subtest B: gpio close timeout/-ECANCELED rollback vs os_gpio_family_reset */
  {
    os_gpio_dev dev_store;
    os_gpio_family_config_t fcfg;
    os_device_desc desc;
    s8_gpio_slow_mock mock;
    os_gpio_listener lst;
    uint32_t closer_hits = 0u;

    os_gpio_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
    fcfg.initial_direction = OS_GPIO_DIR_INPUT;
    fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
    fcfg.initial_pull = OS_GPIO_PULL_NONE;
    fcfg.initial_level = OS_GPIO_INACTIVE;
    memset(&lst, 0, sizeof(lst));
    lst.on_edge = s8_gpio_dummy_edge;

    /* Part 1: non-reset OS_TIMEOUT rollback re-arms EXTI edge intact */
    {
      os_gpio h = OS_GPIO_INVALID;
      test_thread_t tr;
      os_result cres;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_s8_gpio_ops;
      desc = make_dev_desc("gpio_p1_2a", OS_FAMILY_GPIO, &dev_store, &fcfg);
      TEST_CHECK(os_gpio_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
      TEST_CHECK(os_gpio_set_listener(h, &lst, OS_GPIO_EDGE_BOTH).code == OS_OK);
      TEST_CHECK(dev_store.hw_phys_edge_mask != OS_GPIO_PHYS_EDGE_NONE);

      atomic_store(&mock.hold_read, true);
      atomic_store(&mock.in_read, false);
      atomic_store(&mock.release_read, false);
      TEST_CHECK(test_thread_start(&tr, s6_gpio_worker, &h));
      TEST_CHECK(wait_flag_true(&mock.in_read, 1000u));

      cres = os_gpio_close(h, OS_DEADLINE_IMMEDIATE);
      TEST_CHECK(cres.code == OS_TIMEOUT);
      TEST_CHECK(dev_store.hw_phys_edge_mask != OS_GPIO_PHYS_EDGE_NONE);

      atomic_store(&mock.release_read, true);
      TEST_CHECK(test_thread_join(tr));
      TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      os_gpio_family_reset();
    }

    /* Part 2: 16 iterations racing -ECANCELED close vs os_gpio_family_reset */
    for (i = 0u; i < 16u; i++)
      {
        os_gpio h = OS_GPIO_INVALID;
        s5_gpio_worker_ctx cctx;
        test_thread_t tr;
        test_thread_t tc;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s8_gpio_ops;
        desc = make_dev_desc("gpio_p1_2b", OS_FAMILY_GPIO, &dev_store, &fcfg);
        TEST_CHECK(os_gpio_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
        TEST_CHECK(os_gpio_set_listener(h, &lst, OS_GPIO_EDGE_BOTH).code == OS_OK);

        atomic_store(&mock.hold_read, true);
        atomic_store(&mock.in_read, false);
        atomic_store(&mock.release_read, false);
        TEST_CHECK(test_thread_start(&tr, s6_gpio_worker, &h));
        TEST_CHECK(wait_flag_true(&mock.in_read, 1000u));

        memset(&cctx, 0, sizeof(cctx));
        cctx.h = h;
        cctx.do_close = true;
        cctx.inject_count = 2u;
        TEST_CHECK(test_thread_start(&tc, s5_gpio_worker, &cctx));
        TEST_CHECK(wait_flag_true(&cctx.started, 1000u));
        test_sleep_ms(1u);

        atomic_store(&mock.release_read, true);
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_gpio_family_reset();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(tc));
        TEST_CHECK(test_thread_join(tr));
        closer_hits += cctx.worker_hits;
        TEST_CHECK(dev_store.hw_phys_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
        TEST_CHECK(dev_store.hw == NULL);
      }

    TEST_CHECK(closer_hits > 0u);
  }

  return 0;
}

/* --- A2-P1-3 & A2-P2-2: display open vs reset + set_power vs close --- */

typedef struct s8_disp_open_mock
{
  os_display_backend base;
  spinlock_t         lock;
  atomic_bool        fail_next_open;
  atomic_bool        delay_open;
  atomic_bool        in_open;
  atomic_bool        reset_began;
  bool               is_open;
  uint32_t           open_ok_count;
  uint32_t           open_fail_count;
  uint32_t           close_count;
  uint32_t           double_close;
  uint32_t           close_after_failed_open;
  uint32_t           close_during_open;
} s8_disp_open_mock;

static os_result s8_disp_open(os_display_backend *b)
{
  s8_disp_open_mock *m = OS_CONTAINER_OF(b, s8_disp_open_mock, base);
  irqstate_t flags;

  atomic_store(&m->in_open, true);
  if (atomic_load(&m->delay_open))
    {
      uint32_t k;
      for (k = 0u; k < 20u && !atomic_load(&m->reset_began); k++)
        {
          test_sleep_ms(1u);
        }
      test_sleep_ms(2u);
    }

  flags = spin_lock_irqsave(&m->lock);
  atomic_store(&m->in_open, false);
  if (atomic_load(&m->fail_next_open))
    {
      m->open_fail_count++;
      spin_unlock_irqrestore(&m->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_DISPLAY, 0u, 0u);
    }
  m->is_open = true;
  m->open_ok_count++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static void s8_disp_close(os_display_backend *b)
{
  s8_disp_open_mock *m = OS_CONTAINER_OF(b, s8_disp_open_mock, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  if (atomic_load(&m->in_open))
    {
      m->close_during_open++;
    }
  if (!m->is_open)
    {
      if (m->close_count >= m->open_ok_count && m->open_fail_count > 0u)
        {
          m->close_after_failed_open++;
        }
      else
        {
          m->double_close++;
        }
    }
  else
    {
      m->is_open = false;
    }
  m->close_count++;
  spin_unlock_irqrestore(&m->lock, flags);
}

static os_result s8_disp_start(os_display_backend *b,
                               const os_display_layer_hw *layers,
                               uint32_t count,
                               uint32_t bg)
{
  (void)b;
  (void)layers;
  (void)count;
  (void)bg;
  return OS_RESULT_OK;
}

static os_result s8_disp_stop(os_display_backend *b, os_deadline dl)
{
  (void)b;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s8_disp_submit(os_display_backend *b,
                                const os_display_layer_hw *layers,
                                uint32_t count)
{
  (void)b;
  (void)layers;
  (void)count;
  return OS_RESULT_OK;
}

static const os_display_backend_ops g_s8_disp_open_ops =
{
  .session_open  = s8_disp_open,
  .session_close = s8_disp_close,
  .start_scanout = s8_disp_start,
  .stop_scanout  = s8_disp_stop,
  .submit_layers = s8_disp_submit
};

typedef struct s8_disp_open_ctx
{
  const os_device_desc *desc;
  os_display            h;
  atomic_bool           started;
  os_result             res;
} s8_disp_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_disp_open_worker(void *arg)
{
  s8_disp_open_ctx *ctx = (s8_disp_open_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_display_open_device(ctx->desc, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

static int test_a2_p1_3_p2_2_display_open_reset_and_set_power_close(void)
{
  os_display_dev dev_store;
  os_display_family_config_t fcfg;
  os_device_desc desc;
  s8_disp_open_mock mock;
  uint32_t returned_ok_after_reset = 0u;
  uint32_t i;

  os_display_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.default_brightness_ppm = OS_DISPLAY_BRIGHTNESS_MAX_PPM;

  memset(&mock, 0, sizeof(mock));
  spin_lock_init(&mock.lock);
  mock.base.ops = &g_s8_disp_open_ops;
  mock.base.dma_master_id = TEST_MASTER_DISPLAY;
  mock.base.info.width = 64u;
  mock.base.info.height = 64u;
  mock.base.info.default_format = OS_PIXEL_FMT_RGB565;
  mock.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  mock.base.info.max_layers = 1u;
  mock.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  mock.base.info.fb_align_bytes = 32u;

  /* Subtest A (A2-P1-3): delayed open_device vs os_display_family_reset */
  for (i = 0u; i < 24u; i++)
    {
      s8_disp_open_ctx octx;
      test_thread_t th;
      bool reset_after_in_open = false;

      memset(&dev_store, 0, sizeof(dev_store));
      mock.base.owner = NULL;
      desc = make_dev_desc("disp_p1_3", OS_FAMILY_DISPLAY, &dev_store, &fcfg);
      TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);

      memset(&octx, 0, sizeof(octx));
      octx.desc = &desc;
      octx.h = OS_DISPLAY_INVALID;
      atomic_store(&mock.fail_next_open, (i & 1u) != 0u);
      atomic_store(&mock.delay_open, true);
      atomic_store(&mock.in_open, false);
      atomic_store(&mock.reset_began, false);

      TEST_CHECK(test_thread_start(&th, s8_disp_open_worker, &octx));
      if (wait_flag_true(&mock.in_open, 200u))
        {
          reset_after_in_open = true;
          atomic_store(&mock.reset_began, true);
        }

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_display_family_reset();
      host_fault_inject_reset();

      TEST_CHECK(test_thread_join(th));
      if (reset_after_in_open && octx.res.code == OS_OK)
        {
          returned_ok_after_reset++;
        }
    }

  TEST_CHECK(returned_ok_after_reset == 0u);
  TEST_CHECK(mock.double_close == 0u);
  TEST_CHECK(mock.close_after_failed_open == 0u);
  TEST_CHECK(mock.close_during_open == 0u);
  TEST_CHECK(mock.open_ok_count > 0u);
  TEST_CHECK(mock.open_ok_count == mock.close_count);

  /* Subtest B (A2-P2-2): os_display_set_power() vs os_display_close() */
  atomic_store(&mock.fail_next_open, false);
  atomic_store(&mock.delay_open, false);
  memset(&dev_store, 0, sizeof(dev_store));
  mock.base.owner = NULL;
  desc = make_dev_desc("disp_p2_2", OS_FAMILY_DISPLAY, &dev_store, &fcfg);
  TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);

  for (i = 0u; i < 20u; i++)
    {
      os_display h = OS_DISPLAY_INVALID;
      s2_disp_power_ctx pctx;
      test_thread_t th;

      TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);
      memset(&pctx, 0, sizeof(pctx));
      pctx.h = h;
      TEST_CHECK(test_thread_start(&th, s2_disp_power_worker, &pctx));
      TEST_CHECK(wait_flag_true(&pctx.started, 1000u));
      TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(test_thread_join(th));
      TEST_CHECK(pctx.res.code == OS_OK ||
                 pctx.res.code == OS_CANCELLED ||
                 pctx.res.code == OS_NOT_FOUND);
    }

  os_display_family_reset();
  return 0;
}

/* --- A2-P1-4 & A2-P1-5: eth open_device & eth_bridge_ifup vs family_reset --- */

typedef struct s8_eth_mock
{
  os_eth_backend base;
  atomic_bool    delay_ifup;
  atomic_bool    in_ifup;
  atomic_bool    reset_began;
  atomic_bool    shutdown_called;
  atomic_uint    ifup_count;
  atomic_uint    ifdown_count;
  atomic_uint    ifdown_after_shutdown;
} s8_eth_mock;

static os_result s8_eth_ifup(os_eth_backend *hw)
{
  s8_eth_mock *m = OS_CONTAINER_OF(hw, s8_eth_mock, base);
  atomic_store(&m->in_ifup, true);
  if (atomic_load(&m->delay_ifup))
    {
      uint32_t k;
      for (k = 0u; k < 20u && !atomic_load(&m->reset_began); k++)
        {
          test_sleep_ms(1u);
        }
      test_sleep_ms(2u);
    }
  atomic_fetch_add(&m->ifup_count, 1u);
  return OS_RESULT_OK;
}

static void s8_eth_ifdown(os_eth_backend *hw)
{
  s8_eth_mock *m = OS_CONTAINER_OF(hw, s8_eth_mock, base);
  if (atomic_load(&m->shutdown_called))
    {
      atomic_fetch_add(&m->ifdown_after_shutdown, 1u);
    }
  atomic_fetch_add(&m->ifdown_count, 1u);
}

static os_result s8_eth_mdio_read(os_eth_backend *hw,
                                  uint8_t addr,
                                  uint8_t reg,
                                  uint16_t *val)
{
  (void)hw;
  (void)addr;
  (void)reg;
  if (val != NULL)
    {
      *val = 0x782Du;
    }
  return OS_RESULT_OK;
}

static os_result s8_eth_shutdown(os_eth_backend *hw)
{
  s8_eth_mock *m = OS_CONTAINER_OF(hw, s8_eth_mock, base);
  atomic_store(&m->shutdown_called, true);
  return OS_RESULT_OK;
}

static const os_eth_backend_ops g_s8_eth_ops =
{
  .ifup       = s8_eth_ifup,
  .ifdown     = s8_eth_ifdown,
  .set_link   = s6_eth_set_link,
  .tx_begin   = s6_eth_tx_begin,
  .tx_commit  = s6_eth_tx_commit,
  .tx_abort   = s6_eth_tx_abort,
  .rx_peek    = s6_eth_rx_peek,
  .rx_consume = s6_eth_rx_consume,
  .mdio_read  = s8_eth_mdio_read,
  .mdio_write = s6_eth_mdio_write,
  .get_mac    = s6_eth_get_mac,
  .shutdown   = s8_eth_shutdown
};

typedef struct s8_eth_open_ctx
{
  const os_device_desc *desc;
  os_eth                h;
  atomic_bool           started;
  os_result             res;
} s8_eth_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_eth_open_worker(void *arg)
{
  s8_eth_open_ctx *ctx = (s8_eth_open_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_eth_open_device(ctx->desc, &ctx->h);
  if (ctx->res.code == OS_OK)
    {
      (void)os_eth_close(ctx->h, OS_DEADLINE_MS(50));
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct s8_eth_ifup_ctx
{
  os_netdev_bridge *bridge;
  atomic_bool       started;
  int               rc;
} s8_eth_ifup_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_eth_ifup_worker(void *arg)
{
  s8_eth_ifup_ctx *ctx = (s8_eth_ifup_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->rc = os_netdev_bridge_host_ifup(ctx->bridge);
  return TEST_THREAD_RET_ZERO;
}

static int test_a2_p1_4_p1_5_eth_open_and_ifup_vs_reset(void)
{
  os_eth_dev dev_store;
  os_eth_family_config_t fcfg;
  os_device_desc desc;
  s8_eth_mock mock;
  os_phy_backend phy;
  os_phy_info pinfo;
  uint32_t reset_hits = 0u;
  uint32_t i;

  os_eth_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.netif_prefix = "eth";
  fcfg.tx_desc_count = 4u;
  fcfg.rx_desc_count = 4u;

  memset(&phy, 0, sizeof(phy));
  phy.ops = &g_s6_phy_ops;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x12345678u;
  pinfo.poll_interval_ms = 100u;

  /* Subtest A (A2-P1-4): os_eth_open_device() vs os_eth_family_reset() */
  for (i = 0u; i < 24u; i++)
    {
      os_eth_dev *edev;
      s8_eth_open_ctx octx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_s8_eth_ops;
      desc = make_dev_desc("eth_p1_4", OS_FAMILY_ETH, &dev_store, &fcfg);
      edev = (os_eth_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(edev != NULL);
      TEST_CHECK(os_eth_attach_phy(edev, &phy, &pinfo).code == OS_OK);

      memset(&octx, 0, sizeof(octx));
      octx.desc = &desc;
      octx.h = OS_ETH_INVALID;
      TEST_CHECK(test_thread_start(&th, s8_eth_open_worker, &octx));
      TEST_CHECK(wait_flag_true(&octx.started, 1000u));

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_eth_family_reset();
      host_fault_inject_reset();
      TEST_CHECK(test_thread_join(th));
    }

  /* Subtest B (A2-P1-5): eth_bridge_ifup() vs os_eth_family_reset() -> zero ifdown-after-shutdown! */
  memset(&mock, 0, sizeof(mock));
  mock.base.ops = &g_s8_eth_ops;

  for (i = 0u; i < 20u; i++)
    {
      os_eth_dev *edev;
      s8_eth_ifup_ctx ictx;
      test_thread_t th;

      memset(&dev_store, 0, sizeof(dev_store));
      atomic_store(&mock.delay_ifup, true);
      atomic_store(&mock.in_ifup, false);
      atomic_store(&mock.reset_began, false);
      atomic_store(&mock.shutdown_called, false);

      desc = make_dev_desc("eth_p1_5", OS_FAMILY_ETH, &dev_store, &fcfg);
      edev = (os_eth_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(edev != NULL);
      TEST_CHECK(os_eth_attach_phy(edev, &phy, &pinfo).code == OS_OK);

      memset(&ictx, 0, sizeof(ictx));
      ictx.bridge = &edev->bridge;
      TEST_CHECK(test_thread_start(&th, s8_eth_ifup_worker, &ictx));
      TEST_CHECK(wait_flag_true(&mock.in_ifup, 1000u));
      atomic_store(&mock.reset_began, true);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_eth_family_reset();
      reset_hits += host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();

      TEST_CHECK(test_thread_join(th));
    }

  TEST_CHECK(atomic_load(&mock.ifdown_after_shutdown) == 0u);
  TEST_CHECK(atomic_load(&mock.ifdown_count) > 0u);
  TEST_CHECK(reset_hits > 0u);
  return 0;
}

/* --- A2-P2-1: CAN polling-mode write/drain/read under -ECANCELED (zero busy-loop) --- */

typedef struct s8_can_poll_mock
{
  os_can_backend base;
  os_can_frame   rx_ring[8];
  atomic_uint    poll_calls;
} s8_can_poll_mock;

static os_result s8_can_poll_open(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s8_can_poll_start(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s8_can_poll_close(os_can_backend *hw, os_deadline dl)
{
  (void)hw;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result s8_can_poll_tx(os_can_backend *hw, const os_can_frame *f)
{
  (void)hw;
  (void)f;
  return os_typed_res(OS_BUSY, OS_DOMAIN_CAN, 0u, 0u);
}

static bool s8_can_poll_idle(os_can_backend *hw)
{
  (void)hw;
  return false;
}

static os_result s8_can_poll_rx(os_can_backend *hw)
{
  s8_can_poll_mock *m = OS_CONTAINER_OF(hw, s8_can_poll_mock, base);
  atomic_fetch_add(&m->poll_calls, 1u);
  return OS_RESULT_OK;
}

static os_result s8_can_poll_shutdown(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_can_backend_ops g_s8_can_poll_ops =
{
  .open           = s8_can_poll_open,
  .start          = s8_can_poll_start,
  .close          = s8_can_poll_close,
  .tx_try_enqueue = s8_can_poll_tx,
  .tx_is_idle     = s8_can_poll_idle,
  .poll_rx        = s8_can_poll_rx,
  .shutdown       = s8_can_poll_shutdown
};

typedef struct s8_can_poll_ctx
{
  os_can    h;
  int       kind; /* 0 = send, 1 = drain, 2 = read */
  uint32_t  worker_hits;
  os_result res;
} s8_can_poll_ctx;

static test_thread_ret_t TEST_THREAD_CALL s8_can_poll_worker(void *arg)
{
  s8_can_poll_ctx *ctx = (s8_can_poll_ctx *)arg;
  os_can_frame f;
  memset(&f, 0, sizeof(f));
  f.id = 0x321u;
  f.len = 4u;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 1u);
  if (ctx->kind == 0)
    {
      ctx->res = os_can_send(ctx->h, &f, OS_DEADLINE_INFINITE);
    }
  else if (ctx->kind == 1)
    {
      ctx->res = os_can_drain(ctx->h, OS_DEADLINE_INFINITE);
    }
  else
    {
      ctx->res = os_can_read(ctx->h, &f, OS_DEADLINE_INFINITE);
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_a2_p2_1_can_polling_cancel_no_busyloop(void)
{
  os_can_dev dev_store;
  os_can_family_config_t fcfg;
  os_device_desc desc;
  s8_can_poll_mock mock;
  os_can h = OS_CAN_INVALID;
  int kind;

  os_can_family_reset();
  host_fault_inject_reset();

  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&mock, 0, sizeof(mock));

  fcfg.nominal_bps = 500000u;
  fcfg.rx_ring_buf = mock.rx_ring;
  fcfg.sw_rx_ring_frames = 8u;
  fcfg.max_payload_bytes = 8u;
  fcfg.initial_mode = OS_CAN_MODE_NORMAL;
  mock.base.ops = &g_s8_can_poll_ops;

  desc = make_dev_desc("can_p2_1", OS_FAMILY_CAN, &dev_store, &fcfg);
  TEST_CHECK(os_can_register_device(&desc, &mock.base).code == OS_OK);
  TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

  for (kind = 0; kind < 3; kind++)
    {
      s8_can_poll_ctx wctx;
      test_thread_t th;

      memset(&wctx, 0, sizeof(wctx));
      wctx.h = h;
      wctx.kind = kind;
      atomic_store(&mock.poll_calls, 0u);

      TEST_CHECK(test_thread_start(&th, s8_can_poll_worker, &wctx));
      TEST_CHECK(test_thread_join(th));
      TEST_CHECK(wctx.res.code == OS_IO_ERROR);
      TEST_CHECK(wctx.worker_hits >= 1u);
      TEST_CHECK(atomic_load(&mock.poll_calls) <= 4u);
    }

  TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_can_family_reset();
  return 0;
}

/* =========================================================================
 * SECTION 9: ROUND-3 CLOSURE REGRESSIONS (R2-A2-P0-1..5, R2-A2-P1-1..2)
 * =========================================================================
 */

/* --- R2-A2-P0-1 & R2-A2-P0-2: timer & wdt contended locks vs family_reset --- */

typedef struct r3_timer_mock
{
  os_timer_backend base;
  atomic_bool      hold_start;
  atomic_bool      in_start;
  atomic_bool      release_start;
  atomic_uint      open_count;
  atomic_uint      close_count;
} r3_timer_mock;

static os_result r3_timer_open(os_timer_backend *hw)
{
  r3_timer_mock *m = OS_CONTAINER_OF(hw, r3_timer_mock, base);
  atomic_fetch_add(&m->open_count, 1u);
  return OS_RESULT_OK;
}

static os_result r3_timer_close(os_timer_backend *hw)
{
  r3_timer_mock *m = OS_CONTAINER_OF(hw, r3_timer_mock, base);
  atomic_fetch_add(&m->close_count, 1u);
  return OS_RESULT_OK;
}

static os_result r3_timer_start(os_timer_backend *hw,
                                os_timer_mode mode,
                                uint64_t period_ns,
                                uint64_t *out_actual_ns)
{
  r3_timer_mock *m = OS_CONTAINER_OF(hw, r3_timer_mock, base);
  (void)mode;
  if (atomic_load(&m->hold_start))
    {
      atomic_store(&m->in_start, true);
      while (!atomic_load(&m->release_start))
        {
          test_sleep_ms(1u);
        }
    }
  if (out_actual_ns != NULL)
    {
      *out_actual_ns = period_ns;
    }
  return OS_RESULT_OK;
}

static os_result r3_timer_stop(os_timer_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result r3_timer_get_counter(os_timer_backend *hw,
                                      uint64_t *out_ticks,
                                      uint64_t *out_ns)
{
  (void)hw;
  if (out_ticks != NULL)
    {
      *out_ticks = 0u;
    }
  if (out_ns != NULL)
    {
      *out_ns = 0u;
    }
  return OS_RESULT_OK;
}

static os_result r3_timer_set_period_ns(os_timer_backend *hw,
                                        uint64_t period_ns,
                                        uint64_t *out_actual_ns)
{
  (void)hw;
  if (out_actual_ns != NULL)
    {
      *out_actual_ns = period_ns;
    }
  return OS_RESULT_OK;
}

static const os_timer_backend_ops g_r3_timer_ops =
{
  .open          = r3_timer_open,
  .close         = r3_timer_close,
  .start         = r3_timer_start,
  .stop          = r3_timer_stop,
  .get_counter   = r3_timer_get_counter,
  .set_period_ns = r3_timer_set_period_ns
};

static void r3_timer_dummy_cb(os_timer_listener *self,
                              const os_timer_event *ev)
{
  (void)self;
  (void)ev;
}

typedef struct r3_timer_worker_ctx
{
  const os_device_desc *desc;
  os_timer              h;
  int                   kind; /* 0=start, 1=stop, 2=set_period, 3=close, 4=open, 5=set_listener */
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} r3_timer_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_timer_worker(void *arg)
{
  r3_timer_worker_ctx *ctx = (r3_timer_worker_ctx *)arg;
  os_timer_listener listener;

  memset(&listener, 0, sizeof(listener));
  listener.on_event = r3_timer_dummy_cb;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      ctx->res = os_timer_start(ctx->h);
    }
  else if (ctx->kind == 1)
    {
      ctx->res = os_timer_stop(ctx->h);
    }
  else if (ctx->kind == 2)
    {
      ctx->res = os_timer_set_period_ns(ctx->h, UINT64_C(2000000));
    }
  else if (ctx->kind == 3)
    {
      ctx->res = os_timer_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else if (ctx->kind == 4)
    {
      os_timer h2 = OS_TIMER_INVALID;
      ctx->res = os_timer_open_device(ctx->desc, &h2);
      if (ctx->res.code == OS_OK)
        {
          (void)os_timer_close(h2, OS_DEADLINE_MS(50));
        }
    }
  else
    {
      ctx->res = os_timer_set_listener(ctx->h, &listener, OS_TIMER_EV_EXPIRE);
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_wdt_mock
{
  os_wdt_backend base;
  atomic_bool    hold_start;
  atomic_bool    in_start;
  atomic_bool    release_start;
  atomic_uint    open_count;
  atomic_uint    close_count;
} r3_wdt_mock;

static os_result r3_wdt_session_open(os_wdt_backend *hw)
{
  r3_wdt_mock *m = OS_CONTAINER_OF(hw, r3_wdt_mock, base);
  atomic_fetch_add(&m->open_count, 1u);
  return OS_RESULT_OK;
}

static void r3_wdt_session_close(os_wdt_backend *hw)
{
  r3_wdt_mock *m = OS_CONTAINER_OF(hw, r3_wdt_mock, base);
  atomic_fetch_add(&m->close_count, 1u);
}

static os_result r3_wdt_start(os_wdt_backend *hw,
                              const os_wdt_config *cfg,
                              os_wdt_hw_timing *out_timing)
{
  r3_wdt_mock *m = OS_CONTAINER_OF(hw, r3_wdt_mock, base);
  if (atomic_load(&m->hold_start))
    {
      atomic_store(&m->in_start, true);
      while (!atomic_load(&m->release_start))
        {
          test_sleep_ms(1u);
        }
    }
  if (out_timing != NULL)
    {
      out_timing->actual_timeout_us = cfg->timeout_us;
      out_timing->actual_window_min_us = cfg->window_min_us;
      out_timing->actual_pretimeout_us = cfg->pretimeout_us;
    }
  return OS_RESULT_OK;
}

static os_result r3_wdt_feed(os_wdt_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result r3_wdt_stop(os_wdt_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_wdt_backend_ops g_r3_wdt_ops =
{
  .session_open  = r3_wdt_session_open,
  .session_close = r3_wdt_session_close,
  .start         = r3_wdt_start,
  .feed          = r3_wdt_feed,
  .stop          = r3_wdt_stop
};

static void r3_wdt_dummy_pretimeout(os_wdt_pretimeout_listener *self,
                                    const os_wdt_pretimeout_event *ev)
{
  (void)self;
  (void)ev;
}

typedef struct r3_wdt_worker_ctx
{
  const os_device_desc *desc;
  os_wdt                h;
  int                   kind; /* 0=start, 1=stop, 2=set_listener, 3=close, 4=open */
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} r3_wdt_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_wdt_worker(void *arg)
{
  r3_wdt_worker_ctx *ctx = (r3_wdt_worker_ctx *)arg;
  os_wdt_config cfg;
  os_wdt_pretimeout_listener listener;

  memset(&cfg, 0, sizeof(cfg));
  cfg.timeout_us = 100000u;
  memset(&listener, 0, sizeof(listener));
  listener.on_pretimeout = r3_wdt_dummy_pretimeout;

  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      ctx->res = os_wdt_start(ctx->h, &cfg);
    }
  else if (ctx->kind == 1)
    {
      ctx->res = os_wdt_stop(ctx->h);
    }
  else if (ctx->kind == 2)
    {
      ctx->res = os_wdt_set_pretimeout_listener(ctx->h, &listener);
    }
  else if (ctx->kind == 3)
    {
      ctx->res = os_wdt_close(ctx->h, OS_DEADLINE_MS(200));
    }
  else
    {
      os_wdt h2 = OS_WDT_INVALID;
      ctx->res = os_wdt_open_device(ctx->desc, &h2);
      if (ctx->res.code == OS_OK)
        {
          (void)os_wdt_close(h2, OS_DEADLINE_MS(50));
        }
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_timer_wdt_contended_lock_vs_reset(void)
{
  uint32_t i;

  /* Part A (R2-A2-P0-1): timer contended ctrl_lock (start/stop/set_period/close/open)
   * vs os_timer_family_reset() under -ECANCELED, plus start+set_listener vs close.
   */
  {
    os_timer_dev dev_store;
    os_timer_family_config_t fcfg;
    os_device_desc desc;
    r3_timer_mock mock;
    uint32_t total_hits = 0u;

    os_timer_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.mode = OS_TIMER_MODE_PERIODIC;
    fcfg.initial_period_ns = UINT64_C(1000000);
    fcfg.period_mutable = true;
    fcfg.trgo = OS_TIMER_TRGO_NONE;

    for (i = 0u; i < 20u; i++)
      {
        os_timer h = OS_TIMER_INVALID;
        r3_timer_worker_ctx w_start;
        r3_timer_worker_ctx w_op2;
        r3_timer_worker_ctx w_close;
        r3_timer_worker_ctx w_open;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;
        test_thread_t t4;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_r3_timer_ops;
        mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
        mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
        mock.base.info.timer_clk_hz = 1000000u;
        mock.base.info.tick_hz = 1000000u;
        mock.base.info.counter_bits = 32u;
        mock.base.info.period_mutable = true;
        mock.base.info.trgo = OS_TIMER_TRGO_NONE;
        atomic_store(&mock.hold_start, true);
        atomic_store(&mock.in_start, false);
        atomic_store(&mock.release_start, false);

        desc = make_dev_desc("timer_r3", OS_FAMILY_TIMER, &dev_store, &fcfg);
        TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);

        memset(&w_start, 0, sizeof(w_start));
        memset(&w_op2, 0, sizeof(w_op2));
        memset(&w_close, 0, sizeof(w_close));
        memset(&w_open, 0, sizeof(w_open));

        w_start.h = h;
        w_start.kind = 0;
        w_op2.h = h;
        w_op2.kind = (int)(1u + (i % 3u)); /* stop / set_period / close */
        if (w_op2.kind == 3)
          {
            w_op2.kind = 5; /* set_listener */
          }
        w_op2.inject_count = 1u;
        w_close.h = h;
        w_close.kind = 3;
        w_close.inject_count = ((i & 1u) == 0u) ? 1u : 0u;
        w_open.desc = &desc;
        w_open.kind = 4;
        w_open.inject_count = ((i & 1u) != 0u) ? 1u : 0u;

        TEST_CHECK(test_thread_start(&t1, r3_timer_worker, &w_start));
        TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));

        TEST_CHECK(test_thread_start(&t2, r3_timer_worker, &w_op2));
        TEST_CHECK(test_thread_start(&t3, r3_timer_worker, &w_close));
        TEST_CHECK(test_thread_start(&t4, r3_timer_worker, &w_open));
        TEST_CHECK(wait_flag_true(&w_op2.started, 1000u));
        TEST_CHECK(wait_flag_true(&w_close.started, 1000u));
        TEST_CHECK(wait_flag_true(&w_open.started, 1000u));
        test_sleep_ms(1u);

        atomic_store(&mock.release_start, true);
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_timer_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        TEST_CHECK(test_thread_join(t4));
        total_hits += w_op2.worker_hits + w_close.worker_hits +
                      w_open.worker_hits;
      }

    /* Non-reset start vs close: verify zero AB-BA deadlock */
    {
      os_timer h = OS_TIMER_INVALID;
      r3_timer_worker_ctx w_start;
      r3_timer_worker_ctx w_close;
      test_thread_t t1;
      test_thread_t t2;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_r3_timer_ops;
      mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
      mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
      mock.base.info.timer_clk_hz = 1000000u;
      mock.base.info.tick_hz = 1000000u;
      mock.base.info.counter_bits = 32u;
      mock.base.info.period_mutable = true;
      mock.base.info.trgo = OS_TIMER_TRGO_NONE;
      atomic_store(&mock.hold_start, true);
      atomic_store(&mock.in_start, false);
      atomic_store(&mock.release_start, false);

      desc = make_dev_desc("timer_r3_cl", OS_FAMILY_TIMER, &dev_store, &fcfg);
      TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);

      memset(&w_start, 0, sizeof(w_start));
      memset(&w_close, 0, sizeof(w_close));
      w_start.h = h;
      w_start.kind = 0;
      w_close.h = h;
      w_close.kind = 3;

      TEST_CHECK(test_thread_start(&t1, r3_timer_worker, &w_start));
      TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
      TEST_CHECK(test_thread_start(&t2, r3_timer_worker, &w_close));
      TEST_CHECK(wait_flag_true(&w_close.started, 1000u));
      test_sleep_ms(2u);
      atomic_store(&mock.release_start, true);
      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(w_close.res.code == OS_OK);
      os_timer_family_reset();
    }

    TEST_CHECK(total_hits > 0u);
  }

  /* Part B (R2-A2-P0-2): wdt contended lifecycle_lock (start/stop/set_listener/close/open)
   * vs os_wdt_family_reset() under -ECANCELED, plus start vs close non-reset guard.
   */
  {
    os_wdt_dev dev_store;
    os_wdt_family_config_t fcfg;
    os_device_desc desc;
    r3_wdt_mock mock;
    uint32_t total_hits = 0u;

    os_wdt_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));

    for (i = 0u; i < 20u; i++)
      {
        os_wdt h = OS_WDT_INVALID;
        r3_wdt_worker_ctx w_start;
        r3_wdt_worker_ctx w_op2;
        r3_wdt_worker_ctx w_close;
        r3_wdt_worker_ctx w_open;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;
        test_thread_t t4;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_r3_wdt_ops;
        mock.base.info.min_timeout_us = 1000u;
        mock.base.info.max_timeout_us = 10000000u;
        mock.base.info.clock_hz = 32000u;
        mock.base.info.caps = OS_WDT_CAP_STOPPABLE | OS_WDT_CAP_PRETIMEOUT_IRQ;
        atomic_store(&mock.hold_start, true);
        atomic_store(&mock.in_start, false);
        atomic_store(&mock.release_start, false);

        desc = make_dev_desc("wdt_r3", OS_FAMILY_WDT, &dev_store, &fcfg);
        TEST_CHECK(os_wdt_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);

        memset(&w_start, 0, sizeof(w_start));
        memset(&w_op2, 0, sizeof(w_op2));
        memset(&w_close, 0, sizeof(w_close));
        memset(&w_open, 0, sizeof(w_open));

        w_start.h = h;
        w_start.kind = 0;
        w_op2.h = h;
        w_op2.kind = ((i & 1u) == 0u) ? 1 : 2; /* stop / set_pretimeout_listener */
        w_op2.inject_count = 1u;
        w_close.h = h;
        w_close.kind = 3;
        w_close.inject_count = ((i & 1u) == 0u) ? 1u : 0u;
        w_open.desc = &desc;
        w_open.kind = 4;
        w_open.inject_count = ((i & 1u) != 0u) ? 1u : 0u;

        TEST_CHECK(test_thread_start(&t1, r3_wdt_worker, &w_start));
        TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));

        TEST_CHECK(test_thread_start(&t2, r3_wdt_worker, &w_op2));
        TEST_CHECK(test_thread_start(&t3, r3_wdt_worker, &w_close));
        TEST_CHECK(test_thread_start(&t4, r3_wdt_worker, &w_open));
        TEST_CHECK(wait_flag_true(&w_op2.started, 1000u));
        TEST_CHECK(wait_flag_true(&w_close.started, 1000u));
        TEST_CHECK(wait_flag_true(&w_open.started, 1000u));
        test_sleep_ms(1u);

        atomic_store(&mock.release_start, true);
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_wdt_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        TEST_CHECK(test_thread_join(t4));
        total_hits += w_op2.worker_hits + w_close.worker_hits +
                      w_open.worker_hits;
      }

    /* Non-reset start vs close on stoppable WDT: zero AB-BA deadlock & armed guard */
    {
      os_wdt h = OS_WDT_INVALID;
      r3_wdt_worker_ctx w_start;
      r3_wdt_worker_ctx w_close;
      test_thread_t t1;
      test_thread_t t2;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_r3_wdt_ops;
      mock.base.info.min_timeout_us = 1000u;
      mock.base.info.max_timeout_us = 10000000u;
      mock.base.info.clock_hz = 32000u;
      mock.base.info.caps = OS_WDT_CAP_STOPPABLE | OS_WDT_CAP_PRETIMEOUT_IRQ;
      atomic_store(&mock.hold_start, true);
      atomic_store(&mock.in_start, false);
      atomic_store(&mock.release_start, false);

      desc = make_dev_desc("wdt_r3_cl", OS_FAMILY_WDT, &dev_store, &fcfg);
      TEST_CHECK(os_wdt_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);

      memset(&w_start, 0, sizeof(w_start));
      memset(&w_close, 0, sizeof(w_close));
      w_start.h = h;
      w_start.kind = 0;
      w_close.h = h;
      w_close.kind = 3;

      TEST_CHECK(test_thread_start(&t1, r3_wdt_worker, &w_start));
      TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
      TEST_CHECK(test_thread_start(&t2, r3_wdt_worker, &w_close));
      TEST_CHECK(wait_flag_true(&w_close.started, 1000u));
      test_sleep_ms(2u);
      atomic_store(&mock.release_start, true);
      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(w_start.res.code == OS_OK);
      TEST_CHECK(w_close.res.code == OS_BUSY);
      TEST_CHECK(os_wdt_stop(h).code == OS_OK);
      TEST_CHECK(os_wdt_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      os_wdt_family_reset();
    }

    TEST_CHECK(total_hits > 0u);
  }

  return 0;
}

/* --- R2-A2-P0-3: multi-session open/close vs family_reset (gfx2d/crc/rng/jpeg) --- */

typedef struct r3_ms_open_close_ctx
{
  const os_device_desc *desc;
  uint32_t              handle_v;
  int                   family; /* 0=gfx2d, 1=crc, 2=rng, 3=jpeg */
  bool                  do_open_close;
  uint32_t              inject_count;
  uint32_t              worker_hits;
  atomic_bool           started;
  os_result             res;
} r3_ms_open_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_ms_open_close_worker(void *arg)
{
  r3_ms_open_close_ctx *ctx = (r3_ms_open_close_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);

  if (ctx->family == 0)
    {
      if (ctx->do_open_close)
        {
          os_gfx2d h = OS_GFX2D_INVALID;
          ctx->res = os_gfx2d_open_device(ctx->desc, &h);
          if (ctx->res.code == OS_OK)
            {
              (void)os_gfx2d_close(h, OS_DEADLINE_MS(100));
            }
        }
      else
        {
          os_gfx2d h = { ctx->handle_v };
          ctx->res = os_gfx2d_close(h, OS_DEADLINE_MS(200));
        }
    }
  else if (ctx->family == 1)
    {
      if (ctx->do_open_close)
        {
          os_crc h = OS_CRC_INVALID;
          ctx->res = os_crc_open_device(ctx->desc, &h);
          if (ctx->res.code == OS_OK)
            {
              (void)os_crc_close(h, OS_DEADLINE_MS(100));
            }
        }
      else
        {
          os_crc h = { ctx->handle_v };
          ctx->res = os_crc_close(h, OS_DEADLINE_MS(200));
        }
    }
  else if (ctx->family == 2)
    {
      if (ctx->do_open_close)
        {
          os_rng h = OS_RNG_INVALID;
          ctx->res = os_rng_open_device(ctx->desc, &h);
          if (ctx->res.code == OS_OK)
            {
              (void)os_rng_close(h, OS_DEADLINE_MS(100));
            }
        }
      else
        {
          os_rng h = { ctx->handle_v };
          ctx->res = os_rng_close(h, OS_DEADLINE_MS(200));
        }
    }
  else
    {
      if (ctx->do_open_close)
        {
          os_jpeg h = OS_JPEG_INVALID;
          ctx->res = os_jpeg_open_device(ctx->desc, &h);
          if (ctx->res.code == OS_OK)
            {
              (void)os_jpeg_close(h, OS_DEADLINE_MS(100));
            }
        }
      else
        {
          os_jpeg h = { ctx->handle_v };
          ctx->res = os_jpeg_close(h, OS_DEADLINE_MS(200));
        }
    }

  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_multisession_open_vs_reset(void)
{
  uint32_t i;

  TEST_CHECK(setup_shared_dma_topology() == 0);

  /* 1/4: GFX2D */
  {
    os_gfx2d_dev dev_store;
    os_gfx2d_family_config_t fcfg;
    os_device_desc desc;
    s1_gfx_mock mock;
    os_surface surf;
    os_surface_spec spec;
    uint32_t total_hits = 0u;

    os_gfx2d_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&spec, 0, sizeof(spec));
    spec.width = 16u;
    spec.height = 16u;
    spec.format = OS_PIXEL_FMT_RGB565;

    for (i = 0u; i < 24u; i++)
      {
        os_gfx2d h0 = OS_GFX2D_INVALID;
        r3_ms_open_close_ctx wopen1;
        r3_ms_open_close_ctx wopen2;
        r3_ms_open_close_ctx wclose;
        s1_gfx_fill_ctx wop;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;
        test_thread_t top;
        bool with_op = ((i & 1u) != 0u);

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s1_gfx_ops;
        mock.base.dma_master_id = TEST_MASTER_GFX2D;
        mock.base.info.caps = OS_GFX2D_CAP_FILL;
        mock.base.info.supported_src_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
        mock.base.info.supported_dst_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
        mock.base.info.clock_hz = 100000000u;
        mock.base.info.max_width = 256u;
        mock.base.info.max_height = 256u;
        mock.base.info.surface_align_bytes = 32u;
        mock.base.info.src_align_bytes = 4u;

        desc = make_dev_desc("gfx_r3_p0_3", OS_FAMILY_GFX2D, &dev_store, &fcfg);
        TEST_CHECK(os_gfx2d_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_gfx2d_open_device(&desc, &h0).code == OS_OK);

        if (with_op)
          {
            TEST_CHECK(os_gfx2d_surface_wrap(h0, g_test_dma_arena, 2048u, 64u,
                                             &spec, &surf).code == OS_OK);
            memset(&wop, 0, sizeof(wop));
            wop.h = h0;
            wop.dst = &surf;
            atomic_store(&mock.async_pending, true);
            atomic_store(&mock.in_start, false);
            TEST_CHECK(test_thread_start(&top, s1_gfx_fill_worker, &wop));
            TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
          }

        memset(&wopen1, 0, sizeof(wopen1));
        memset(&wopen2, 0, sizeof(wopen2));
        memset(&wclose, 0, sizeof(wclose));
        wopen1.desc = &desc;
        wopen1.family = 0;
        wopen1.do_open_close = true;
        wopen1.inject_count = 1u;
        wopen2.desc = &desc;
        wopen2.family = 0;
        wopen2.do_open_close = true;
        wopen2.inject_count = 0u;
        wclose.handle_v = h0.v;
        wclose.family = 0;
        wclose.do_open_close = false;
        wclose.inject_count = ((i & 2u) == 0u) ? 0u : 1u;

        TEST_CHECK(test_thread_start(&t1, r3_ms_open_close_worker, &wopen1));
        TEST_CHECK(test_thread_start(&t2, r3_ms_open_close_worker, &wopen2));
        TEST_CHECK(test_thread_start(&t3, r3_ms_open_close_worker, &wclose));
        TEST_CHECK(wait_flag_true(&wopen1.started, 1000u));
        TEST_CHECK(wait_flag_true(&wopen2.started, 1000u));
        TEST_CHECK(wait_flag_true(&wclose.started, 1000u));

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_gfx2d_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        if (with_op)
          {
            TEST_CHECK(test_thread_join(top));
          }
        total_hits += wopen1.worker_hits + wclose.worker_hits;
      }

    TEST_CHECK(total_hits > 0u);
  }

  /* 2/4: CRC */
  {
    os_crc_dev dev_store;
    os_crc_family_config_t fcfg;
    os_device_desc desc;
    s1_crc_mock mock;
    uint32_t total_hits = 0u;

    os_crc_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));

    for (i = 0u; i < 24u; i++)
      {
        os_crc h0 = OS_CRC_INVALID;
        r3_ms_open_close_ctx wopen1;
        r3_ms_open_close_ctx wopen2;
        r3_ms_open_close_ctx wclose;
        s1_crc_worker_ctx wop;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;
        test_thread_t top;
        bool with_op = ((i & 1u) != 0u);

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s1_crc_ops;
        mock.base.info.width_mask = OS_CRC_WIDTH_BIT(32);
        mock.base.info.caps = OS_CRC_CAP_CUSTOM_POLY | OS_CRC_CAP_CUSTOM_INIT |
                              OS_CRC_CAP_REFLECT_IN;
        mock.base.info.default_poly = UINT32_C(0x04C11DB7);
        mock.base.info.default_init = UINT32_C(0xFFFFFFFF);
        mock.base.info.clock_hz = 100000000u;

        desc = make_dev_desc("crc_r3_p0_3", OS_FAMILY_CRC, &dev_store, &fcfg);
        TEST_CHECK(os_crc_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_crc_open_device(&desc, &h0).code == OS_OK);

        if (with_op)
          {
            memset(&wop, 0, sizeof(wop));
            wop.h = h0;
            wop.kind = 0;
            atomic_store(&mock.delay_ms, 2u);
            atomic_store(&mock.in_op, false);
            TEST_CHECK(test_thread_start(&top, s1_crc_worker, &wop));
            TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));
          }

        memset(&wopen1, 0, sizeof(wopen1));
        memset(&wopen2, 0, sizeof(wopen2));
        memset(&wclose, 0, sizeof(wclose));
        wopen1.desc = &desc;
        wopen1.family = 1;
        wopen1.do_open_close = true;
        wopen1.inject_count = 1u;
        wopen2.desc = &desc;
        wopen2.family = 1;
        wopen2.do_open_close = true;
        wopen2.inject_count = 0u;
        wclose.handle_v = h0.v;
        wclose.family = 1;
        wclose.do_open_close = false;
        wclose.inject_count = ((i & 2u) == 0u) ? 0u : 1u;

        TEST_CHECK(test_thread_start(&t1, r3_ms_open_close_worker, &wopen1));
        TEST_CHECK(test_thread_start(&t2, r3_ms_open_close_worker, &wopen2));
        TEST_CHECK(test_thread_start(&t3, r3_ms_open_close_worker, &wclose));
        TEST_CHECK(wait_flag_true(&wopen1.started, 1000u));
        TEST_CHECK(wait_flag_true(&wopen2.started, 1000u));
        TEST_CHECK(wait_flag_true(&wclose.started, 1000u));

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_crc_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        if (with_op)
          {
            TEST_CHECK(test_thread_join(top));
          }
        total_hits += wopen1.worker_hits + wclose.worker_hits;
      }

    TEST_CHECK(total_hits > 0u);
  }

  /* 3/4: RNG */
  {
    os_rng_dev dev_store;
    os_rng_family_config_t fcfg;
    os_device_desc desc;
    s1_rng_mock mock;
    uint32_t total_hits = 0u;

    os_rng_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));

    for (i = 0u; i < 24u; i++)
      {
        os_rng h0 = OS_RNG_INVALID;
        r3_ms_open_close_ctx wopen1;
        r3_ms_open_close_ctx wopen2;
        r3_ms_open_close_ctx wclose;
        s1_rng_worker_ctx wop;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;
        test_thread_t top;
        bool with_op = ((i & 1u) != 0u);

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s1_rng_ops;
        mock.base.info.caps = OS_RNG_CAP_TRNG;
        mock.base.info.clock_hz = 48000000u;
        mock.base.info.word_bytes = 4u;

        desc = make_dev_desc("rng_r3_p0_3", OS_FAMILY_RNG, &dev_store, &fcfg);
        TEST_CHECK(os_rng_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_rng_open_device(&desc, &h0).code == OS_OK);

        if (with_op)
          {
            memset(&wop, 0, sizeof(wop));
            wop.h = h0;
            wop.kind = 0;
            atomic_store(&mock.delay_ms, 2u);
            atomic_store(&mock.in_op, false);
            TEST_CHECK(test_thread_start(&top, s1_rng_worker, &wop));
            TEST_CHECK(wait_flag_true(&mock.in_op, 1000u));
          }

        memset(&wopen1, 0, sizeof(wopen1));
        memset(&wopen2, 0, sizeof(wopen2));
        memset(&wclose, 0, sizeof(wclose));
        wopen1.desc = &desc;
        wopen1.family = 2;
        wopen1.do_open_close = true;
        wopen1.inject_count = 1u;
        wopen2.desc = &desc;
        wopen2.family = 2;
        wopen2.do_open_close = true;
        wopen2.inject_count = 0u;
        wclose.handle_v = h0.v;
        wclose.family = 2;
        wclose.do_open_close = false;
        wclose.inject_count = ((i & 2u) == 0u) ? 0u : 1u;

        TEST_CHECK(test_thread_start(&t1, r3_ms_open_close_worker, &wopen1));
        TEST_CHECK(test_thread_start(&t2, r3_ms_open_close_worker, &wopen2));
        TEST_CHECK(test_thread_start(&t3, r3_ms_open_close_worker, &wclose));
        TEST_CHECK(wait_flag_true(&wopen1.started, 1000u));
        TEST_CHECK(wait_flag_true(&wopen2.started, 1000u));
        TEST_CHECK(wait_flag_true(&wclose.started, 1000u));

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_rng_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        if (with_op)
          {
            TEST_CHECK(test_thread_join(top));
          }
        total_hits += wopen1.worker_hits + wclose.worker_hits;
      }

    TEST_CHECK(total_hits > 0u);
  }

  /* 4/4: JPEG */
  {
    os_jpeg_dev dev_store;
    os_jpeg_family_config_t fcfg;
    os_device_desc desc;
    s1_jpeg_mock mock;
    os_surface surf;
    os_surface_spec spec;
    uint8_t jpg[160];
    size_t jpg_len;
    uint32_t total_hits = 0u;

    os_jpeg_family_reset();
    jpg_len = build_min_gray8x8_jpeg(jpg, sizeof(jpg));
    TEST_CHECK(jpg_len > 0u);
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&spec, 0, sizeof(spec));
    spec.width = 8u;
    spec.height = 8u;
    spec.format = OS_PIXEL_FMT_RGB565;

    for (i = 0u; i < 24u; i++)
      {
        os_jpeg h0 = OS_JPEG_INVALID;
        r3_ms_open_close_ctx wopen1;
        r3_ms_open_close_ctx wopen2;
        r3_ms_open_close_ctx wclose;
        s1_jpeg_dec_ctx wop;
        test_thread_t t1;
        test_thread_t t2;
        test_thread_t t3;
        test_thread_t top;
        bool with_op = ((i & 1u) != 0u);

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s1_jpeg_ops;
        mock.base.mode = OS_JPEG_BACKEND_DIRECT_RGB;
        mock.base.dma_master_id = TEST_MASTER_JPEG;
        mock.base.info.caps = OS_JPEG_CAP_DECODE | OS_JPEG_CAP_CHROMA_GRAY |
                              OS_JPEG_CAP_DIRECT_RGB_DMA;
        mock.base.info.supported_pixel_formats =
          OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
        mock.base.info.clock_hz = 100000000u;
        mock.base.info.max_width = 256u;
        mock.base.info.max_height = 256u;
        mock.base.info.surface_align_bytes = 32u;
        mock.base.info.src_align_bytes = 1u;

        desc = make_dev_desc("jpeg_r3_p0_3", OS_FAMILY_JPEG, &dev_store, &fcfg);
        TEST_CHECK(os_jpeg_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_jpeg_open_device(&desc, &h0).code == OS_OK);

        if (with_op)
          {
            TEST_CHECK(os_jpeg_surface_wrap(h0, g_test_dma_arena, 2048u, 32u,
                                            &spec, &surf).code == OS_OK);
            memset(&wop, 0, sizeof(wop));
            wop.h = h0;
            wop.src = jpg;
            wop.src_len = jpg_len;
            wop.dst = &surf;
            atomic_store(&mock.hold_decode, true);
            atomic_store(&mock.in_decode, false);
            atomic_store(&mock.release_decode, false);
            TEST_CHECK(test_thread_start(&top, s1_jpeg_dec_worker, &wop));
            TEST_CHECK(wait_flag_true(&mock.in_decode, 1000u));
          }

        memset(&wopen1, 0, sizeof(wopen1));
        memset(&wopen2, 0, sizeof(wopen2));
        memset(&wclose, 0, sizeof(wclose));
        wopen1.desc = &desc;
        wopen1.family = 3;
        wopen1.do_open_close = true;
        wopen1.inject_count = 1u;
        wopen2.desc = &desc;
        wopen2.family = 3;
        wopen2.do_open_close = true;
        wopen2.inject_count = 0u;
        wclose.handle_v = h0.v;
        wclose.family = 3;
        wclose.do_open_close = false;
        wclose.inject_count = ((i & 2u) == 0u) ? 0u : 1u;

        TEST_CHECK(test_thread_start(&t1, r3_ms_open_close_worker, &wopen1));
        TEST_CHECK(test_thread_start(&t2, r3_ms_open_close_worker, &wopen2));
        TEST_CHECK(test_thread_start(&t3, r3_ms_open_close_worker, &wclose));
        TEST_CHECK(wait_flag_true(&wopen1.started, 1000u));
        TEST_CHECK(wait_flag_true(&wopen2.started, 1000u));
        TEST_CHECK(wait_flag_true(&wclose.started, 1000u));

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_jpeg_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(t1));
        TEST_CHECK(test_thread_join(t2));
        TEST_CHECK(test_thread_join(t3));
        if (with_op)
          {
            TEST_CHECK(test_thread_join(top));
          }
        total_hits += wopen1.worker_hits + wclose.worker_hits;
      }

    TEST_CHECK(total_hits > 0u);
  }

  return 0;
}

/* --- R2-A2-P0-4: display fb_in_use across close -> reopen & reregister --- */

typedef struct r3_disp_session_prefix
{
  os_typed_reg_node reg_node;
  os_typed_session  session;
} r3_disp_session_prefix;

typedef struct r3_disp_slow_close_mock
{
  os_display_backend base;
  atomic_bool        delay_close;
  atomic_bool        in_close;
  atomic_bool        release_close;
  atomic_uint        close_count;
} r3_disp_slow_close_mock;

static os_result r3_disp_sc_open(os_display_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void r3_disp_sc_close(os_display_backend *b)
{
  r3_disp_slow_close_mock *m =
    OS_CONTAINER_OF(b, r3_disp_slow_close_mock, base);
  if (atomic_load(&m->delay_close))
    {
      atomic_store(&m->in_close, true);
      while (!atomic_load(&m->release_close))
        {
          test_sleep_ms(1u);
        }
    }
  atomic_fetch_add(&m->close_count, 1u);
}

static os_result r3_disp_sc_start(os_display_backend *b,
                                  const os_display_layer_hw *layers,
                                  uint32_t cnt,
                                  uint32_t bg)
{
  (void)b;
  (void)layers;
  (void)cnt;
  (void)bg;
  return OS_RESULT_OK;
}

static os_result r3_disp_sc_stop(os_display_backend *b, os_deadline dl)
{
  (void)b;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result r3_disp_sc_submit(os_display_backend *b,
                                   const os_display_layer_hw *layers,
                                   uint32_t cnt)
{
  (void)b;
  (void)layers;
  (void)cnt;
  return OS_RESULT_OK;
}

static const os_display_backend_ops g_r3_disp_sc_ops =
{
  .session_open  = r3_disp_sc_open,
  .session_close = r3_disp_sc_close,
  .start_scanout = r3_disp_sc_start,
  .stop_scanout  = r3_disp_sc_stop,
  .submit_layers = r3_disp_sc_submit
};

static void init_r3_disp_sc_mock(r3_disp_slow_close_mock *m,
                                 os_display_family_config_t *fcfg,
                                 uint8_t max_layers)
{
  memset(m, 0, sizeof(*m));
  memset(fcfg, 0, sizeof(*fcfg));
  fcfg->default_brightness_ppm = OS_DISPLAY_BRIGHTNESS_MAX_PPM;
  fcfg->power_on_blank_frames = 0u;

  m->base.ops = &g_r3_disp_sc_ops;
  m->base.dma_master_id = TEST_MASTER_DISPLAY;
  m->base.info.width = 64u;
  m->base.info.height = 64u;
  m->base.info.default_format = OS_PIXEL_FMT_RGB565;
  m->base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  m->base.info.max_layers = max_layers;
  m->base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  m->base.info.fb_align_bytes = 32u;
}

typedef struct r3_disp_close_ctx
{
  os_display h;
  os_result  res;
} r3_disp_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_disp_close_worker(void *arg)
{
  r3_disp_close_ctx *ctx = (r3_disp_close_ctx *)arg;
  ctx->res = os_display_close(ctx->h, OS_DEADLINE_MS(500));
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_disp_fb_storm_ctx
{
  _Atomic uint32_t handle_v;
  const os_surface *fb;
  atomic_bool      started;
  atomic_bool      stop;
  atomic_uint      calls;
} r3_disp_fb_storm_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_disp_fb_storm_worker(void *arg)
{
  r3_disp_fb_storm_ctx *ctx = (r3_disp_fb_storm_ctx *)arg;
  atomic_store(&ctx->started, true);
  while (!atomic_load(&ctx->stop))
    {
      os_display h = { atomic_load(&ctx->handle_v) };
      (void)os_display_fb_in_use(h, ctx->fb);
      atomic_fetch_add(&ctx->calls, 1u);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_display_fb_in_use_during_close_reopen_reregister(void)
{
  os_display_dev dev_store;
  os_display_family_config_t fcfg1;
  os_display_family_config_t fcfg2;
  os_device_desc desc;
  r3_disp_slow_close_mock mock1;
  r3_disp_slow_close_mock mock2;
  os_display h = OS_DISPLAY_INVALID;
  os_display h2 = OS_DISPLAY_INVALID;
  os_surface fb;
  os_surface_spec spec;
  uint32_t i;

  os_display_family_reset();
  host_fault_inject_reset();
  TEST_CHECK(setup_shared_dma_topology() == 0);

  memset(&dev_store, 0, sizeof(dev_store));
  init_r3_disp_sc_mock(&mock1, &fcfg1, 1u);
  init_r3_disp_sc_mock(&mock2, &fcfg2, 2u);
  desc = make_dev_desc("disp_r3_p0_4", OS_FAMILY_DISPLAY, &dev_store, &fcfg1);

  TEST_CHECK(os_display_register_device(&desc, &mock1.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);

  memset(&spec, 0, sizeof(spec));
  spec.width = 64u;
  spec.height = 64u;
  spec.format = OS_PIXEL_FMT_RGB565;
  TEST_CHECK(os_display_fb_wrap(h, g_test_dma_arena, 64u * 128u, 128u,
                                &spec, &fb).code == OS_OK);
  TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_display_present(h, &fb, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(200)).code == OS_OK);
  os_display_backend_on_reload_done(&mock1.base);
  TEST_CHECK(os_display_fb_in_use(h, &fb));

  /* Subtest A (Deterministic): Hold active_ops across os_display_close()
   * (simulating os_display_fb_in_use entering while session_close runs) and
   * verify BOTH os_display_open_device() AND os_display_register_device()
   * return OS_BUSY until active_ops drains, then succeed cleanly (zero UAF).
   */
  {
    r3_disp_session_prefix *view =
      (r3_disp_session_prefix *)(uintptr_t)dev_store.sync_storage;
    r3_disp_close_ctx cctx;
    test_thread_t tc;
    irqstate_t flags;

    atomic_store(&mock1.delay_close, true);
    atomic_store(&mock1.in_close, false);
    atomic_store(&mock1.release_close, false);

    memset(&cctx, 0, sizeof(cctx));
    cctx.h = h;
    TEST_CHECK(test_thread_start(&tc, r3_disp_close_worker, &cctx));
    TEST_CHECK(wait_flag_true(&mock1.in_close, 1000u));

    /* Mirror os_display_fb_in_use() pinning active_ops while closing == true */
    flags = spin_lock_irqsave(&view->session.lock);
    TEST_CHECK(os_typed_session_state_locked(&view->session) ==
               OS_TYPED_SESS_CLOSING);
    view->session.active_ops++;
    spin_unlock_irqrestore(&view->session.lock, flags);

    atomic_store(&mock1.release_close, true);
    TEST_CHECK(test_thread_join(tc));
    TEST_CHECK(cctx.res.code == OS_OK);

    /* Session is now closed (open == false), yet fb_in_use still holds active_ops == 1 */
    TEST_CHECK(os_display_open_device(&desc, &h2).code == OS_BUSY);
    TEST_CHECK(os_display_register_device(&desc, &mock2.base).code == OS_BUSY);

    /* Now release the simulated fb_in_use active_ops pin */
    os_typed_session_release_op(&view->session);

    /* Re-register with different max_layers (frees old_layers) & reopen MUST succeed */
    TEST_CHECK(os_display_register_device(&desc, &mock2.base).code == OS_OK);
    TEST_CHECK(os_display_open_device(&desc, &h2).code == OS_OK);
    TEST_CHECK(os_display_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
  }

  /* Subtest B (Live concurrent storm under ASan): 2 threads hammer
   * os_display_fb_in_use() while main thread alternates close -> re-register
   * (changing max_layers 1 <-> 2 to free old_layers) -> reopen!
   */
  {
    r3_disp_fb_storm_ctx storm;
    test_thread_t t1;
    test_thread_t t2;

    atomic_store(&mock1.delay_close, false);
    atomic_store(&mock2.delay_close, false);
    TEST_CHECK(os_display_register_device(&desc, &mock1.base).code == OS_OK);
    TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);

    memset(&storm, 0, sizeof(storm));
    atomic_store(&storm.handle_v, h.v);
    storm.fb = &fb;
    atomic_store(&storm.started, false);
    atomic_store(&storm.stop, false);
    atomic_store(&storm.calls, 0u);

    TEST_CHECK(test_thread_start(&t1, r3_disp_fb_storm_worker, &storm));
    TEST_CHECK(test_thread_start(&t2, r3_disp_fb_storm_worker, &storm));
    TEST_CHECK(wait_flag_true(&storm.started, 1000u));

    for (i = 0u; i < 24u; i++)
      {
        os_display_backend *next_hw =
          ((i & 1u) == 0u) ? &mock2.base : &mock1.base;
        os_result r;

        TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                        OS_DEADLINE_MS(200)).code == OS_OK);
        TEST_CHECK(os_display_present(h, &fb, NULL, 0u,
                                      OS_DISPLAY_PRESENT_ASYNC,
                                      OS_DEADLINE_MS(200)).code == OS_OK);
        os_display_backend_on_reload_done(
          ((i & 1u) == 0u) ? &mock1.base : &mock2.base);
        TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
        do
          {
            r = os_display_register_device(&desc, next_hw);
          }
        while (r.code == OS_BUSY);
        TEST_CHECK(r.code == OS_OK);

        do
          {
            r = os_display_open_device(&desc, &h);
          }
        while (r.code == OS_BUSY);
        TEST_CHECK(r.code == OS_OK);
        atomic_store(&storm.handle_v, h.v);
      }

    atomic_store(&storm.stop, true);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(atomic_load(&storm.calls) > 0u);
    TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  }

  os_display_family_reset();
  return 0;
}

/* --- R2-A2-P0-5: concurrent abort vs family_reset (gpio/adc_stream/input/gfx2d) --- */

typedef struct r3_abort_wait_ctx
{
  uint32_t    handle_v;
  int         family; /* 0=gpio, 1=adc_stream, 2=input, 3=gfx2d */
  os_surface *gfx_dst;
  atomic_bool started;
  os_result   res;
} r3_abort_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_abort_wait_worker(void *arg)
{
  r3_abort_wait_ctx *ctx = (r3_abort_wait_ctx *)arg;
  atomic_store(&ctx->started, true);

  if (ctx->family == 0)
    {
      os_gpio h = { ctx->handle_v };
      os_gpio_event ev;
      memset(&ev, 0, sizeof(ev));
      ctx->res = os_gpio_wait_edge(h, OS_GPIO_EDGE_ACTIVATE, &ev,
                                   OS_DEADLINE_MS(300));
    }
  else if (ctx->family == 1)
    {
      os_adc_stream h = { ctx->handle_v };
      uint16_t buf[16];
      os_adc_stream_rx_info info;
      memset(&info, 0, sizeof(info));
      ctx->res = os_adc_stream_read(h, buf, 16u, OS_DEADLINE_MS(300), &info);
    }
  else if (ctx->family == 2)
    {
      os_input h = { ctx->handle_v };
      os_input_event evs[4];
      uint32_t cnt = 0u;
      ctx->res = os_input_read(h, evs, 4u, &cnt, OS_DEADLINE_MS(300));
    }
  else
    {
      os_gfx2d h = { ctx->handle_v };
      os_rect r = { 0u, 0u, 8u, 8u };
      ctx->res = os_gfx2d_fill(h, ctx->gfx_dst, r, 0xFF112233u,
                               OS_DEADLINE_MS(300));
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_abort_caller_ctx
{
  uint32_t    handle_v;
  int         family; /* 0=gpio, 1=adc_stream, 2=input, 3=gfx2d */
  atomic_bool started;
  atomic_bool stop;
  atomic_uint ok_count;
} r3_abort_caller_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_abort_caller_worker(void *arg)
{
  r3_abort_caller_ctx *ctx = (r3_abort_caller_ctx *)arg;
  atomic_store(&ctx->started, true);

  while (!atomic_load(&ctx->stop))
    {
      os_result r;
      if (ctx->family == 0)
        {
          os_gpio h = { ctx->handle_v };
          r = os_gpio_abort(h);
        }
      else if (ctx->family == 1)
        {
          os_adc_stream h = { ctx->handle_v };
          r = os_adc_stream_abort(h);
        }
      else if (ctx->family == 2)
        {
          os_input h = { ctx->handle_v };
          r = os_input_abort(h);
        }
      else
        {
          os_gfx2d h = { ctx->handle_v };
          r = os_gfx2d_abort(h);
        }
      if (r.code == OS_OK)
        {
          atomic_fetch_add(&ctx->ok_count, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_abort_vs_family_reset(void)
{
  uint32_t i;

  TEST_CHECK(setup_shared_dma_topology() == 0);

  /* 1/4: GPIO abort vs family_reset */
  {
    os_gpio_dev dev_store;
    os_gpio_family_config_t fcfg;
    os_device_desc desc;
    s8_gpio_slow_mock mock;
    uint32_t abort_oks = 0u;

    os_gpio_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
    fcfg.initial_direction = OS_GPIO_DIR_INPUT;
    fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
    fcfg.initial_pull = OS_GPIO_PULL_NONE;
    fcfg.initial_level = OS_GPIO_INACTIVE;

    for (i = 0u; i < 24u; i++)
      {
        os_gpio h = OS_GPIO_INVALID;
        r3_abort_wait_ctx wctx;
        r3_abort_caller_ctx actx;
        test_thread_t tw;
        test_thread_t ta;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s8_gpio_ops;
        desc = make_dev_desc("gpio_r3_ab", OS_FAMILY_GPIO, &dev_store, &fcfg);
        TEST_CHECK(os_gpio_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.handle_v = h.v;
        wctx.family = 0;
        memset(&actx, 0, sizeof(actx));
        actx.handle_v = h.v;
        actx.family = 0;

        TEST_CHECK(test_thread_start(&tw, r3_abort_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        test_sleep_ms(1u);
        TEST_CHECK(test_thread_start(&ta, r3_abort_caller_worker, &actx));
        TEST_CHECK(wait_flag_true(&actx.started, 1000u));
        if ((i & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_gpio_family_reset();
        host_fault_inject_reset();

        atomic_store(&actx.stop, true);
        TEST_CHECK(test_thread_join(ta));
        TEST_CHECK(test_thread_join(tw));
        abort_oks += atomic_load(&actx.ok_count);
      }

    TEST_CHECK(abort_oks > 0u);
  }

  /* 2/4: ADC_STREAM abort vs family_reset */
  {
    os_adc_stream_dev dev_store;
    os_adc_stream_family_config_t fcfg;
    os_device_desc desc;
    s5_adcs_mock mock;
    uint32_t abort_oks = 0u;

    os_adc_stream_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.resolution_bits = 12u;
    fcfg.channel_count = 2u;
    fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
    fcfg.full_scale_code = 4095u;
    fcfg.vref_uv = 3300000u;
    fcfg.actual_sample_hz = 10000u;
    fcfg.ring_frames = 64u;
    fcfg.dma_master_id = 1u;

    for (i = 0u; i < 24u; i++)
      {
        os_adc_stream h = OS_ADC_STREAM_INVALID;
        r3_abort_wait_ctx wctx;
        r3_abort_caller_ctx actx;
        test_thread_t tw;
        test_thread_t ta;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s5_adcs_ops;
        TEST_CHECK(setup_shared_dma_topology() == 0);
        desc = make_dev_desc("adcs_r3_ab", OS_FAMILY_ADC_STREAM,
                             &dev_store, &fcfg);
        TEST_CHECK(os_adc_stream_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.handle_v = h.v;
        wctx.family = 1;
        memset(&actx, 0, sizeof(actx));
        actx.handle_v = h.v;
        actx.family = 1;

        TEST_CHECK(test_thread_start(&tw, r3_abort_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        test_sleep_ms(1u);
        TEST_CHECK(test_thread_start(&ta, r3_abort_caller_worker, &actx));
        TEST_CHECK(wait_flag_true(&actx.started, 1000u));
        if ((i & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_adc_stream_family_reset();
        host_fault_inject_reset();

        atomic_store(&actx.stop, true);
        TEST_CHECK(test_thread_join(ta));
        TEST_CHECK(test_thread_join(tw));
        abort_oks += atomic_load(&actx.ok_count);
      }

    TEST_CHECK(abort_oks > 0u);
  }

  /* 3/4: INPUT abort vs family_reset */
  {
    os_input_dev dev_store;
    _Alignas(8) os_input_event ring[8];
    os_input_family_config_t fcfg;
    os_device_desc desc;
    s6_input_hw mock;
    uint32_t abort_oks = 0u;

    os_input_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.event_ring = (uint8_t *)ring;
    fcfg.event_ring_bytes = (uint32_t)sizeof(ring);

    for (i = 0u; i < 24u; i++)
      {
        os_input h = OS_INPUT_INVALID;
        r3_abort_wait_ctx wctx;
        r3_abort_caller_ctx actx;
        test_thread_t tw;
        test_thread_t ta;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        s6_tracker_reset(&mock.tr);
        mock.base.ops = &g_s6_input_ops;
        mock.base.info.caps = OS_INPUT_CAP_KEY | OS_INPUT_CAP_SLEEP;
        mock.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);
        desc = make_dev_desc("input_r3_ab", OS_FAMILY_INPUT, &dev_store, &fcfg);
        TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_input_open_device(&desc, &h).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.handle_v = h.v;
        wctx.family = 2;
        memset(&actx, 0, sizeof(actx));
        actx.handle_v = h.v;
        actx.family = 2;

        TEST_CHECK(test_thread_start(&tw, r3_abort_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        test_sleep_ms(1u);
        TEST_CHECK(test_thread_start(&ta, r3_abort_caller_worker, &actx));
        TEST_CHECK(wait_flag_true(&actx.started, 1000u));
        if ((i & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_input_family_reset();
        host_fault_inject_reset();

        atomic_store(&actx.stop, true);
        TEST_CHECK(test_thread_join(ta));
        TEST_CHECK(test_thread_join(tw));
        abort_oks += atomic_load(&actx.ok_count);
      }

    TEST_CHECK(abort_oks > 0u);
  }

  /* 4/4: GFX2D abort vs family_reset */
  {
    os_gfx2d_dev dev_store;
    os_gfx2d_family_config_t fcfg;
    os_device_desc desc;
    s1_gfx_mock mock;
    os_surface surf;
    os_surface_spec spec;
    uint32_t abort_oks = 0u;

    os_gfx2d_family_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&spec, 0, sizeof(spec));
    spec.width = 16u;
    spec.height = 16u;
    spec.format = OS_PIXEL_FMT_RGB565;

    for (i = 0u; i < 24u; i++)
      {
        os_gfx2d h = OS_GFX2D_INVALID;
        r3_abort_wait_ctx wctx;
        r3_abort_caller_ctx actx;
        test_thread_t tw;
        test_thread_t ta;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &g_s1_gfx_ops;
        mock.base.dma_master_id = TEST_MASTER_GFX2D;
        mock.base.info.caps = OS_GFX2D_CAP_FILL;
        mock.base.info.supported_src_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
        mock.base.info.supported_dst_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
        mock.base.info.clock_hz = 100000000u;
        mock.base.info.max_width = 256u;
        mock.base.info.max_height = 256u;
        mock.base.info.surface_align_bytes = 32u;
        mock.base.info.src_align_bytes = 4u;
        atomic_store(&mock.async_pending, true);
        atomic_store(&mock.in_start, false);

        desc = make_dev_desc("gfx_r3_ab", OS_FAMILY_GFX2D, &dev_store, &fcfg);
        TEST_CHECK(os_gfx2d_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_gfx2d_open_device(&desc, &h).code == OS_OK);
        TEST_CHECK(os_gfx2d_surface_wrap(h, g_test_dma_arena, 2048u, 64u,
                                         &spec, &surf).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.handle_v = h.v;
        wctx.family = 3;
        wctx.gfx_dst = &surf;
        memset(&actx, 0, sizeof(actx));
        actx.handle_v = h.v;
        actx.family = 3;

        TEST_CHECK(test_thread_start(&tw, r3_abort_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
        TEST_CHECK(test_thread_start(&ta, r3_abort_caller_worker, &actx));
        TEST_CHECK(wait_flag_true(&actx.started, 1000u));
        if ((i & 3u) == 0u)
          {
            test_sleep_ms(1u);
          }

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_gfx2d_family_reset();
        host_fault_inject_reset();

        atomic_store(&actx.stop, true);
        TEST_CHECK(test_thread_join(ta));
        TEST_CHECK(test_thread_join(tw));
        abort_oks += atomic_load(&actx.ok_count);
      }

    TEST_CHECK(abort_oks > 0u);
  }

  return 0;
}

/* --- R2-A2-P1-1: CAN close rollback + concurrent INFINITE read vs family_reset --- */

typedef struct r3_can_read_ctx
{
  os_can      h;
  atomic_bool started;
  os_result   res;
} r3_can_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_can_read_worker(void *arg)
{
  r3_can_read_ctx *ctx = (r3_can_read_ctx *)arg;
  os_can_frame f;
  memset(&f, 0, sizeof(f));
  atomic_store(&ctx->started, true);
  ctx->res = os_can_read(ctx->h, &f, OS_DEADLINE_INFINITE);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_can_close_imm_ctx
{
  os_can      h;
  atomic_bool started;
  atomic_bool stop;
  atomic_uint timeout_count;
} r3_can_close_imm_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_can_close_imm_worker(void *arg)
{
  r3_can_close_imm_ctx *ctx = (r3_can_close_imm_ctx *)arg;
  atomic_store(&ctx->started, true);
  while (!atomic_load(&ctx->stop))
    {
      os_result r = os_can_close(ctx->h, OS_DEADLINE_IMMEDIATE);
      if (r.code == OS_TIMEOUT)
        {
          atomic_fetch_add(&ctx->timeout_count, 1u);
        }
      else if (r.code == OS_OK)
        {
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_can_close_rollback_vs_reset(void)
{
  os_can_dev dev_store;
  os_can_family_config_t fcfg;
  os_device_desc desc;
  s1_can_mock mock;
  uint32_t close_timeouts = 0u;
  uint32_t reset_hits = 0u;
  uint32_t i;

  os_can_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.nominal_bps = 500000u;
  fcfg.rx_ring_buf = mock.rx_ring;
  fcfg.sw_rx_ring_frames = 8u;
  fcfg.max_payload_bytes = 8u;
  fcfg.initial_mode = OS_CAN_MODE_NORMAL;

  for (i = 0u; i < 24u; i++)
    {
      os_can h = OS_CAN_INVALID;
      s1_can_op_ctx hold_ctx;
      r3_can_read_ctx rd_ctx;
      r3_can_close_imm_ctx cl_ctx;
      test_thread_t th_hold;
      test_thread_t th_rd;
      test_thread_t th_cl;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      spin_lock_init(&mock.lock);
      mock.base.ops = &g_s1_can_ops;
      atomic_store(&mock.in_set_mode, false);
      atomic_store(&mock.release_set_mode, false);

      desc = make_dev_desc("can_r3_p1_1", OS_FAMILY_CAN, &dev_store, &fcfg);
      mock.dev = (os_can_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(mock.dev != NULL);
      TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

      /* Hold active_ops via set_mode so os_can_close(IMMEDIATE) times out & rolls back */
      memset(&hold_ctx, 0, sizeof(hold_ctx));
      hold_ctx.h = h;
      hold_ctx.kind = 2;
      TEST_CHECK(test_thread_start(&th_hold, s1_can_op_worker, &hold_ctx));
      TEST_CHECK(wait_flag_true(&mock.in_set_mode, 1000u));

      memset(&cl_ctx, 0, sizeof(cl_ctx));
      cl_ctx.h = h;
      TEST_CHECK(test_thread_start(&th_cl, r3_can_close_imm_worker, &cl_ctx));
      TEST_CHECK(wait_flag_true(&cl_ctx.started, 1000u));

      memset(&rd_ctx, 0, sizeof(rd_ctx));
      rd_ctx.h = h;
      TEST_CHECK(test_thread_start(&th_rd, r3_can_read_worker, &rd_ctx));
      TEST_CHECK(wait_flag_true(&rd_ctx.started, 1000u));
      test_sleep_ms(1u);

      atomic_store(&mock.release_set_mode, true);
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_can_family_reset();
      reset_hits += host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();

      atomic_store(&cl_ctx.stop, true);
      TEST_CHECK(test_thread_join(th_hold));
      TEST_CHECK(test_thread_join(th_rd));
      TEST_CHECK(test_thread_join(th_cl));
      close_timeouts += atomic_load(&cl_ctx.timeout_count);
    }

  TEST_CHECK(close_timeouts > 0u);
  TEST_CHECK(reset_hits > 0u);
  return 0;
}

/* --- R2-A2-P1-2: eth MDIO read/write + eth_bridge_ifup vs family_reset --- */

typedef struct r3_eth_mock
{
  os_eth_backend base;
  atomic_bool    hold_mdio;
  atomic_bool    in_mdio;
  atomic_bool    release_mdio;
  atomic_bool    shutdown_called;
  atomic_uint    mdio_after_shutdown;
  atomic_uint    ifup_after_shutdown;
  atomic_uint    ifdown_after_shutdown;
} r3_eth_mock;

static os_result r3_eth_ifup(os_eth_backend *hw)
{
  r3_eth_mock *m = OS_CONTAINER_OF(hw, r3_eth_mock, base);
  if (atomic_load(&m->shutdown_called))
    {
      atomic_fetch_add(&m->ifup_after_shutdown, 1u);
    }
  test_sleep_ms(1u);
  return OS_RESULT_OK;
}

static void r3_eth_ifdown(os_eth_backend *hw)
{
  r3_eth_mock *m = OS_CONTAINER_OF(hw, r3_eth_mock, base);
  if (atomic_load(&m->shutdown_called))
    {
      atomic_fetch_add(&m->ifdown_after_shutdown, 1u);
    }
}

static os_result r3_eth_mdio_read(os_eth_backend *hw,
                                  uint8_t addr,
                                  uint8_t reg,
                                  uint16_t *val)
{
  r3_eth_mock *m = OS_CONTAINER_OF(hw, r3_eth_mock, base);
  (void)addr;
  (void)reg;
  if (atomic_load(&m->shutdown_called))
    {
      atomic_fetch_add(&m->mdio_after_shutdown, 1u);
    }
  if (atomic_load(&m->hold_mdio))
    {
      atomic_store(&m->in_mdio, true);
      while (!atomic_load(&m->release_mdio))
        {
          test_sleep_ms(1u);
        }
    }
  if (val != NULL)
    {
      *val = 0x782Du;
    }
  return OS_RESULT_OK;
}

static os_result r3_eth_mdio_write(os_eth_backend *hw,
                                   uint8_t addr,
                                   uint8_t reg,
                                   uint16_t val)
{
  r3_eth_mock *m = OS_CONTAINER_OF(hw, r3_eth_mock, base);
  (void)addr;
  (void)reg;
  (void)val;
  if (atomic_load(&m->shutdown_called))
    {
      atomic_fetch_add(&m->mdio_after_shutdown, 1u);
    }
  return OS_RESULT_OK;
}

static os_result r3_eth_shutdown(os_eth_backend *hw)
{
  r3_eth_mock *m = OS_CONTAINER_OF(hw, r3_eth_mock, base);
  atomic_store(&m->shutdown_called, true);
  return OS_RESULT_OK;
}

static const os_eth_backend_ops g_r3_eth_ops =
{
  .ifup       = r3_eth_ifup,
  .ifdown     = r3_eth_ifdown,
  .set_link   = s6_eth_set_link,
  .tx_begin   = s6_eth_tx_begin,
  .tx_commit  = s6_eth_tx_commit,
  .tx_abort   = s6_eth_tx_abort,
  .rx_peek    = s6_eth_rx_peek,
  .rx_consume = s6_eth_rx_consume,
  .mdio_read  = r3_eth_mdio_read,
  .mdio_write = r3_eth_mdio_write,
  .get_mac    = s6_eth_get_mac,
  .shutdown   = r3_eth_shutdown
};

typedef struct r3_eth_worker_ctx
{
  os_eth_dev *edev;
  int         kind; /* 0=mdio_read, 1=mdio_write, 2=bridge_ifup */
  uint32_t    inject_count;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} r3_eth_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_eth_worker(void *arg)
{
  r3_eth_worker_ctx *ctx = (r3_eth_worker_ctx *)arg;
  uint16_t val = 0u;

  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);
  if (ctx->kind == 0)
    {
      ctx->res = os_eth_mdio_read(ctx->edev, 1u, 1u, &val);
    }
  else if (ctx->kind == 1)
    {
      ctx->res = os_eth_mdio_write(ctx->edev, 1u, 0u, 0x1000u);
    }
  else
    {
      (void)os_netdev_bridge_host_ifup(&ctx->edev->bridge);
    }
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_eth_mdio_and_ifup_vs_reset(void)
{
  os_eth_dev dev_store;
  os_eth_family_config_t fcfg;
  os_device_desc desc;
  r3_eth_mock mock;
  os_phy_backend phy;
  os_phy_info pinfo;
  uint32_t total_hits = 0u;
  uint32_t i;

  os_eth_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.netif_prefix = "eth";
  fcfg.tx_desc_count = 4u;
  fcfg.rx_desc_count = 4u;

  memset(&phy, 0, sizeof(phy));
  phy.ops = &g_s6_phy_ops;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x12345678u;
  pinfo.poll_interval_ms = 100u;

  memset(&mock, 0, sizeof(mock));
  mock.base.ops = &g_r3_eth_ops;

  for (i = 0u; i < 24u; i++)
    {
      os_eth_dev *edev;
      r3_eth_worker_ctx w_rd;
      r3_eth_worker_ctx w_wr;
      r3_eth_worker_ctx w_ifup;
      test_thread_t t1;
      test_thread_t t2;
      test_thread_t t3;

      memset(&dev_store, 0, sizeof(dev_store));
      atomic_store(&mock.hold_mdio, true);
      atomic_store(&mock.in_mdio, false);
      atomic_store(&mock.release_mdio, false);
      atomic_store(&mock.shutdown_called, false);

      desc = make_dev_desc("eth_r3_p1_2", OS_FAMILY_ETH, &dev_store, &fcfg);
      edev = (os_eth_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(edev != NULL);
      TEST_CHECK(os_eth_attach_phy(edev, &phy, &pinfo).code == OS_OK);

      memset(&w_rd, 0, sizeof(w_rd));
      memset(&w_wr, 0, sizeof(w_wr));
      memset(&w_ifup, 0, sizeof(w_ifup));
      w_rd.edev = edev;
      w_rd.kind = 0;
      w_wr.edev = edev;
      w_wr.kind = 1;
      w_wr.inject_count = 1u;
      w_ifup.edev = edev;
      w_ifup.kind = 2;
      w_ifup.inject_count = ((i & 1u) == 0u) ? 1u : 0u;

      /* Thread 1 holds mdio_lock inside mdio_read while Thread 2 (mdio_write)
       * and Thread 3 (eth_bridge_ifup) contend on mdio_lock under -ECANCELED.
       */
      TEST_CHECK(test_thread_start(&t1, r3_eth_worker, &w_rd));
      TEST_CHECK(wait_flag_true(&mock.in_mdio, 1000u));

      TEST_CHECK(test_thread_start(&t2, r3_eth_worker, &w_wr));
      TEST_CHECK(test_thread_start(&t3, r3_eth_worker, &w_ifup));
      TEST_CHECK(wait_flag_true(&w_wr.started, 1000u));
      TEST_CHECK(wait_flag_true(&w_ifup.started, 1000u));
      test_sleep_ms(1u);

      atomic_store(&mock.release_mdio, true);
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      os_eth_family_reset();
      total_hits += host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();

      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(test_thread_join(t3));
      total_hits += w_wr.worker_hits + w_ifup.worker_hits;
    }

  TEST_CHECK(atomic_load(&mock.mdio_after_shutdown) == 0u);
  TEST_CHECK(atomic_load(&mock.ifup_after_shutdown) == 0u);
  TEST_CHECK(atomic_load(&mock.ifdown_after_shutdown) == 0u);
  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* =========================================================================
 * Round-4 Closure Regression Tests (R3-A2-Bug2 .. R3-A2-Bug7)
 * =========================================================================
 */

typedef struct r4_cb_barrier
{
  atomic_bool in_cb;
  atomic_bool release_cb;
  atomic_bool cb_exited;
  atomic_uint cb_count;
} r4_cb_barrier;

static void r4_cb_barrier_init(r4_cb_barrier *b)
{
  atomic_store(&b->in_cb, false);
  atomic_store(&b->release_cb, false);
  atomic_store(&b->cb_exited, false);
  atomic_store(&b->cb_count, 0u);
}

static void r4_cb_barrier_enter_and_hold(r4_cb_barrier *b)
{
  atomic_fetch_add(&b->cb_count, 1u);
  atomic_store(&b->in_cb, true);
  while (!atomic_load(&b->release_cb))
    {
      test_sleep_ms(1u);
    }
  atomic_store(&b->cb_exited, true);
}

/* --- R3-A2-Bug2 + R4-A2-P0-1/P0-2: RTC remove_watcher vs family_reset &
 * concurrent double remove_watcher with immediate heap free() on return ---
 */

typedef struct r4_rtc_watcher_ctx
{
  os_rtc_watcher watcher;
  r4_cb_barrier *bar;
} r4_rtc_watcher_ctx;

static void r4_rtc_on_alarm(os_rtc_watcher *self,
                            const os_rtc_alarm_event *ev)
{
  r4_rtc_watcher_ctx *ctx = OS_CONTAINER_OF(self, r4_rtc_watcher_ctx, watcher);
  (void)ev;
  r4_cb_barrier_enter_and_hold(ctx->bar);
}

typedef struct r4_rtc_alarm_fire_ctx
{
  os_rtc_backend *hw;
  uint8_t         alarm_id;
} r4_rtc_alarm_fire_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_rtc_alarm_fire_worker(void *arg)
{
  r4_rtc_alarm_fire_ctx *ctx = (r4_rtc_alarm_fire_ctx *)arg;
  os_rtc_backend_on_alarm(ctx->hw, ctx->alarm_id);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_rtc_reset_ctx
{
  atomic_bool    started;
  atomic_bool    done;
  atomic_bool    done_before_cb_exit;
  r4_cb_barrier *bar;
} r4_rtc_reset_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_rtc_reset_worker(void *arg)
{
  r4_rtc_reset_ctx *ctx = (r4_rtc_reset_ctx *)arg;
  atomic_store(&ctx->started, true);
  os_rtc_family_reset();
  if (!atomic_load(&ctx->bar->cb_exited))
    {
      atomic_store(&ctx->done_before_cb_exit, true);
    }
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_rtc_rm_ctx
{
  os_rtc              h;
  r4_rtc_watcher_ctx *heap_wctx;
  r4_cb_barrier      *bar;
  bool                free_unconditional;
  bool                free_if_ok;
  atomic_bool         started;
  atomic_bool         done;
  atomic_bool         done_before_cb_exit;
  os_result           res;
} r4_rtc_rm_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_rtc_rm_worker(void *arg)
{
  r4_rtc_rm_ctx *ctx = (r4_rtc_rm_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_rtc_remove_watcher(ctx->h, &ctx->heap_wctx->watcher);
  if (!atomic_load(&ctx->bar->cb_exited))
    {
      atomic_store(&ctx->done_before_cb_exit, true);
    }
  /* Immediately free heap-allocated os_rtc_watcher the instant
   * os_rtc_remove_watcher() returns so Clang ASan catches any UAF read/write
   * in concurrent os_rtc_family_reset() or losing os_rtc_remove_watcher()!
   */
  if (ctx->free_unconditional ||
      (ctx->free_if_ok && ctx->res.code == OS_OK))
    {
      free(ctx->heap_wctx);
    }
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_rtc_remove_watcher_vs_reset_and_concurrent(void)
{
  os_rtc_dev dev_store;
  os_rtc_family_config_t fcfg;
  os_device_desc desc;
  s1_rtc_mock mock;
  os_rtc h = OS_RTC_INVALID;
  uint32_t round;

  os_rtc_family_reset();
  host_fault_inject_reset();

  /* (A) Trigger A (R4-A2-P0-2): os_rtc_remove_watcher() races
   * os_rtc_family_reset() while on_alarm is actively executing, with
   * heap-allocated os_rtc_watcher immediately free()'d on remove return!
   */
  for (round = 0u; round < 16u; round++)
    {
      r4_cb_barrier bar;
      r4_rtc_watcher_ctx *wctx;
      r4_rtc_alarm_fire_ctx fctx;
      r4_rtc_reset_ctx rctx;
      r4_rtc_rm_ctx rmctx;
      test_thread_t t_fire;
      test_thread_t t_rst;
      test_thread_t t_rm;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_s1_rtc_ops;
      mock.base.info.caps = OS_RTC_CAP_ALARM;
      mock.base.info.min_year = 1970u;
      mock.base.info.max_year = 2099u;
      mock.base.info.alarm_count = 1u;
      mock.base.initial_calendar_valid = true;

      desc = make_dev_desc("rtc_r4_a", OS_FAMILY_RTC, &dev_store, &fcfg);
      TEST_CHECK(os_rtc_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);

      wctx = (r4_rtc_watcher_ctx *)malloc(sizeof(*wctx));
      TEST_CHECK(wctx != NULL);
      memset(wctx, 0, sizeof(*wctx));
      r4_cb_barrier_init(&bar);
      wctx->watcher.on_alarm = r4_rtc_on_alarm;
      wctx->bar = &bar;
      TEST_CHECK(os_rtc_add_watcher(h, &wctx->watcher,
                                    OS_RTC_EV_ALARM_0).code == OS_OK);

      fctx.hw = &mock.base;
      fctx.alarm_id = 0u;
      TEST_CHECK(test_thread_start(&t_fire, r4_rtc_alarm_fire_worker, &fctx));
      TEST_CHECK(wait_flag_true(&bar.in_cb, 1000u));

      memset(&rctx, 0, sizeof(rctx));
      rctx.bar = &bar;
      TEST_CHECK(test_thread_start(&t_rst, r4_rtc_reset_worker, &rctx));
      TEST_CHECK(wait_flag_true(&rctx.started, 1000u));
      if (round == 0u)
        {
          test_sleep_ms(8u);
        }

      memset(&rmctx, 0, sizeof(rmctx));
      rmctx.h = h;
      rmctx.heap_wctx = wctx;
      rmctx.bar = &bar;
      rmctx.free_unconditional = true;
      TEST_CHECK(test_thread_start(&t_rm, r4_rtc_rm_worker, &rmctx));
      TEST_CHECK(wait_flag_true(&rmctx.started, 1000u));
      if (round == 0u)
        {
          test_sleep_ms(12u);
          /* Both reset and remove_watcher MUST remain blocked while on_alarm runs */
          TEST_CHECK(!atomic_load(&rctx.done));
          TEST_CHECK(!atomic_load(&rmctx.done));
        }

      atomic_store(&bar.release_cb, true);
      TEST_CHECK(test_thread_join(t_fire));
      TEST_CHECK(test_thread_join(t_rm));
      TEST_CHECK(test_thread_join(t_rst));

      TEST_CHECK(atomic_load(&bar.cb_exited));
      TEST_CHECK(atomic_load(&bar.cb_count) == 1u);
      TEST_CHECK(!atomic_load(&rctx.done_before_cb_exit));
      TEST_CHECK(!atomic_load(&rmctx.done_before_cb_exit));
    }

  /* (B) Trigger B (R4-A2-P0-1): Two threads concurrently call
   * os_rtc_remove_watcher() on the same heap-allocated watcher while on_alarm
   * is actively executing; the OS_OK winner immediately calls free(watcher) on
   * return -> losing thread MUST NOT dereference watcher (zero ASan UAF)!
   */
  for (round = 0u; round < 16u; round++)
    {
      r4_cb_barrier bar;
      r4_rtc_watcher_ctx *wctx;
      r4_rtc_alarm_fire_ctx fctx;
      r4_rtc_rm_ctx rm1;
      r4_rtc_rm_ctx rm2;
      test_thread_t t_fire;
      test_thread_t t_rm1;
      test_thread_t t_rm2;
      uint32_t ok_cnt = 0u;
      uint32_t nf_cnt = 0u;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_s1_rtc_ops;
      mock.base.info.caps = OS_RTC_CAP_ALARM;
      mock.base.info.min_year = 1970u;
      mock.base.info.max_year = 2099u;
      mock.base.info.alarm_count = 1u;
      mock.base.initial_calendar_valid = true;

      desc = make_dev_desc("rtc_r4_b", OS_FAMILY_RTC, &dev_store, &fcfg);
      TEST_CHECK(os_rtc_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_rtc_open_device(&desc, &h).code == OS_OK);

      wctx = (r4_rtc_watcher_ctx *)malloc(sizeof(*wctx));
      TEST_CHECK(wctx != NULL);
      memset(wctx, 0, sizeof(*wctx));
      r4_cb_barrier_init(&bar);
      wctx->watcher.on_alarm = r4_rtc_on_alarm;
      wctx->bar = &bar;
      TEST_CHECK(os_rtc_add_watcher(h, &wctx->watcher,
                                    OS_RTC_EV_ALARM_0).code == OS_OK);

      fctx.hw = &mock.base;
      fctx.alarm_id = 0u;
      TEST_CHECK(test_thread_start(&t_fire, r4_rtc_alarm_fire_worker, &fctx));
      TEST_CHECK(wait_flag_true(&bar.in_cb, 1000u));

      memset(&rm1, 0, sizeof(rm1));
      rm1.h = h;
      rm1.heap_wctx = wctx;
      rm1.bar = &bar;
      rm1.free_if_ok = true;
      memset(&rm2, 0, sizeof(rm2));
      rm2.h = h;
      rm2.heap_wctx = wctx;
      rm2.bar = &bar;
      rm2.free_if_ok = true;

      TEST_CHECK(test_thread_start(&t_rm1, r4_rtc_rm_worker, &rm1));
      TEST_CHECK(test_thread_start(&t_rm2, r4_rtc_rm_worker, &rm2));
      TEST_CHECK(wait_flag_true(&rm1.started, 1000u));
      TEST_CHECK(wait_flag_true(&rm2.started, 1000u));
      test_sleep_ms(round == 0u ? 12u : 4u);

      TEST_CHECK(!atomic_load(&rm1.done));
      TEST_CHECK(!atomic_load(&rm2.done));

      atomic_store(&bar.release_cb, true);
      TEST_CHECK(test_thread_join(t_fire));
      TEST_CHECK(test_thread_join(t_rm1));
      TEST_CHECK(test_thread_join(t_rm2));

      TEST_CHECK(atomic_load(&bar.cb_exited));
      TEST_CHECK(atomic_load(&bar.cb_count) == 1u);
      TEST_CHECK(!atomic_load(&rm1.done_before_cb_exit));
      TEST_CHECK(!atomic_load(&rm2.done_before_cb_exit));

      if (rm1.res.code == OS_OK)
        {
          ok_cnt++;
        }
      else if (rm1.res.code == OS_NOT_FOUND)
        {
          nf_cnt++;
        }
      if (rm2.res.code == OS_OK)
        {
          ok_cnt++;
        }
      else if (rm2.res.code == OS_NOT_FOUND)
        {
          nf_cnt++;
        }
      TEST_CHECK(ok_cnt == 1u && nf_cnt == 1u);

      TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      os_rtc_family_reset();
    }

  return 0;
}

/* --- R3-A2-Bug3: set_listener(NULL) drain vs close/reset (9 families) --- */

enum r4_listener_fam
{
  R4_FAM_TIMER = 0,
  R4_FAM_GPIO,
  R4_FAM_DAC,
  R4_FAM_ETH,
  R4_FAM_CAN,
  R4_FAM_ADC_STREAM,
  R4_FAM_DISPLAY,
  R4_FAM_INPUT,
  R4_FAM_WDT
};

typedef struct r4_timer_lctx
{
  os_timer_listener l;
  r4_cb_barrier     bar;
} r4_timer_lctx;

typedef struct r4_gpio_lctx
{
  os_gpio_listener l;
  r4_cb_barrier    bar;
} r4_gpio_lctx;

typedef struct r4_dac_lctx
{
  os_dac_listener l;
  r4_cb_barrier   bar;
} r4_dac_lctx;

typedef struct r4_eth_lctx
{
  os_eth_listener l;
  r4_cb_barrier   bar;
} r4_eth_lctx;

typedef struct r4_can_lctx
{
  os_can_listener l;
  r4_cb_barrier   bar;
} r4_can_lctx;

typedef struct r4_adcs_lctx
{
  os_adc_stream_listener l;
  r4_cb_barrier          bar;
} r4_adcs_lctx;

typedef struct r4_disp_lctx
{
  os_display_listener l;
  r4_cb_barrier       bar;
} r4_disp_lctx;

typedef struct r4_input_lctx
{
  os_input_listener l;
  r4_cb_barrier     bar;
} r4_input_lctx;

typedef struct r4_wdt_lctx
{
  os_wdt_pretimeout_listener l;
  r4_cb_barrier              bar;
} r4_wdt_lctx;

static void r4_timer_on_ev(os_timer_listener *self, const os_timer_event *ev)
{
  r4_timer_lctx *ctx = OS_CONTAINER_OF(self, r4_timer_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_gpio_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  r4_gpio_lctx *ctx = OS_CONTAINER_OF(self, r4_gpio_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_dac_on_ev(os_dac_listener *self, uint32_t ev)
{
  r4_dac_lctx *ctx = OS_CONTAINER_OF(self, r4_dac_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_eth_on_ev(os_eth_listener *self, uint32_t ev)
{
  r4_eth_lctx *ctx = OS_CONTAINER_OF(self, r4_eth_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_can_on_ev(os_can_listener *self, uint32_t ev)
{
  r4_can_lctx *ctx = OS_CONTAINER_OF(self, r4_can_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_adcs_on_ev(os_adc_stream_listener *self, uint32_t ev)
{
  r4_adcs_lctx *ctx = OS_CONTAINER_OF(self, r4_adcs_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_disp_on_ev(os_display_listener *self, uint32_t ev)
{
  r4_disp_lctx *ctx = OS_CONTAINER_OF(self, r4_disp_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_input_on_ev(os_input_listener *self, uint32_t ev)
{
  r4_input_lctx *ctx = OS_CONTAINER_OF(self, r4_input_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

static void r4_wdt_on_pretimeout(os_wdt_pretimeout_listener *self,
                                 const os_wdt_pretimeout_event *ev)
{
  r4_wdt_lctx *ctx = OS_CONTAINER_OF(self, r4_wdt_lctx, l);
  (void)ev;
  r4_cb_barrier_enter_and_hold(&ctx->bar);
}

typedef struct r4_fire_ctx
{
  enum r4_listener_fam fam;
  void                *target;
} r4_fire_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_fire_worker(void *arg)
{
  r4_fire_ctx *ctx = (r4_fire_ctx *)arg;
  switch (ctx->fam)
    {
      case R4_FAM_TIMER:
        os_timer_hw_notify_expire((os_timer_backend *)ctx->target, false);
        break;
      case R4_FAM_GPIO:
        os_gpio_backend_irq_event((os_gpio_dev *)ctx->target, OS_GPIO_PHYS_EDGE_NONE, true);
        break;
      case R4_FAM_DAC:
        os_dac_backend_notify_stream_event((os_dac_dev *)ctx->target,
                                           OS_DAC_EV_HALF_COMPLETE);
        break;
      case R4_FAM_ETH:
        (void)os_host_lpwork_pump_once(ctx->target);
        break;
      case R4_FAM_CAN:
        os_can_backend_notify_event((os_can_dev *)ctx->target,
                                    OS_CAN_EV_ERROR_WARNING);
        break;
      case R4_FAM_ADC_STREAM:
        os_adc_stream_backend_notify_error((os_adc_stream_dev *)ctx->target,
                                           OS_ADC_STREAM_HW_ERROR);
        break;
      case R4_FAM_DISPLAY:
        os_display_backend_on_vsync((os_display_backend *)ctx->target);
        break;
      case R4_FAM_INPUT:
        {
          os_input_event ev;
          memset(&ev, 0, sizeof(ev));
          ev.kind = (uint8_t)OS_INPUT_KIND_KEY;
          ev.action = (uint8_t)OS_INPUT_ACTION_DOWN;
          ev.code = 1u;
          os_input_backend_submit_event((os_input_dev *)ctx->target, &ev);
        }
        break;
      case R4_FAM_WDT:
        os_wdt_backend_on_pretimeout((os_wdt_backend *)ctx->target);
        break;
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_teardown_ctx
{
  enum r4_listener_fam fam;
  uint32_t             handle_v;
  bool                 do_reset;
  os_deadline          close_dl;
  r4_cb_barrier       *bar;
  atomic_bool          started;
  atomic_bool          done;
  atomic_bool          done_before_cb_exit;
  os_result            res;
} r4_teardown_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_teardown_worker(void *arg)
{
  r4_teardown_ctx *ctx = (r4_teardown_ctx *)arg;
  atomic_store(&ctx->started, true);
  if (ctx->do_reset)
    {
      switch (ctx->fam)
        {
          case R4_FAM_TIMER:      os_timer_family_reset();      break;
          case R4_FAM_GPIO:       os_gpio_family_reset();       break;
          case R4_FAM_DAC:        os_dac_family_reset();        break;
          case R4_FAM_ETH:        os_eth_family_reset();        break;
          case R4_FAM_CAN:        os_can_family_reset();        break;
          case R4_FAM_ADC_STREAM: os_adc_stream_family_reset(); break;
          case R4_FAM_DISPLAY:    os_display_family_reset();    break;
          case R4_FAM_INPUT:      os_input_family_reset();      break;
          case R4_FAM_WDT:        os_wdt_family_reset();        break;
        }
      ctx->res = OS_RESULT_OK;
    }
  else
    {
      switch (ctx->fam)
        {
          case R4_FAM_TIMER:
            { os_timer h = { ctx->handle_v }; ctx->res = os_timer_close(h, ctx->close_dl); }
            break;
          case R4_FAM_GPIO:
            { os_gpio h = { ctx->handle_v }; ctx->res = os_gpio_close(h, ctx->close_dl); }
            break;
          case R4_FAM_DAC:
            { os_dac h = { ctx->handle_v }; ctx->res = os_dac_close(h, ctx->close_dl); }
            break;
          case R4_FAM_ETH:
            { os_eth h = { ctx->handle_v }; ctx->res = os_eth_close(h, ctx->close_dl); }
            break;
          case R4_FAM_CAN:
            { os_can h = { ctx->handle_v }; ctx->res = os_can_close(h, ctx->close_dl); }
            break;
          case R4_FAM_ADC_STREAM:
            { os_adc_stream h = { ctx->handle_v }; ctx->res = os_adc_stream_close(h, ctx->close_dl); }
            break;
          case R4_FAM_DISPLAY:
            { os_display h = { ctx->handle_v }; ctx->res = os_display_close(h, ctx->close_dl); }
            break;
          case R4_FAM_INPUT:
            { os_input h = { ctx->handle_v }; ctx->res = os_input_close(h, ctx->close_dl); }
            break;
          case R4_FAM_WDT:
            { os_wdt h = { ctx->handle_v }; ctx->res = os_wdt_close(h, ctx->close_dl); }
            break;
        }
    }

  if (ctx->bar != NULL && !atomic_load(&ctx->bar->cb_exited))
    {
      atomic_store(&ctx->done_before_cb_exit, true);
    }
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_detach_ctx
{
  enum r4_listener_fam fam;
  uint32_t             handle_v;
  r4_cb_barrier       *bar;
  atomic_bool          started;
  atomic_bool          done;
  atomic_bool          done_before_cb_exit;
  os_result            res;
} r4_detach_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_detach_worker(void *arg)
{
  r4_detach_ctx *ctx = (r4_detach_ctx *)arg;
  atomic_store(&ctx->started, true);
  switch (ctx->fam)
    {
      case R4_FAM_TIMER:
        { os_timer h = { ctx->handle_v }; ctx->res = os_timer_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_GPIO:
        { os_gpio h = { ctx->handle_v }; ctx->res = os_gpio_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_DAC:
        { os_dac h = { ctx->handle_v }; ctx->res = os_dac_stream_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_ETH:
        { os_eth h = { ctx->handle_v }; ctx->res = os_eth_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_CAN:
        { os_can h = { ctx->handle_v }; ctx->res = os_can_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_ADC_STREAM:
        { os_adc_stream h = { ctx->handle_v }; ctx->res = os_adc_stream_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_DISPLAY:
        { os_display h = { ctx->handle_v }; ctx->res = os_display_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_INPUT:
        { os_input h = { ctx->handle_v }; ctx->res = os_input_set_listener(h, NULL, 0u); }
        break;
      case R4_FAM_WDT:
        { os_wdt h = { ctx->handle_v }; ctx->res = os_wdt_set_pretimeout_listener(h, NULL); }
        break;
    }

  if (!atomic_load(&ctx->bar->cb_exited))
    {
      atomic_store(&ctx->done_before_cb_exit, true);
    }
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int r4_run_listener_drain_case(enum r4_listener_fam fam,
                                      uint32_t handle_v,
                                      void *fire_target,
                                      r4_cb_barrier *bar,
                                      bool do_reset)
{
  r4_fire_ctx fctx;
  r4_teardown_ctx td;
  r4_detach_ctx det;
  test_thread_t t_fire;
  test_thread_t t_td;
  test_thread_t t_det;

  fctx.fam = fam;
  fctx.target = fire_target;
  TEST_CHECK(test_thread_start(&t_fire, r4_fire_worker, &fctx));
  TEST_CHECK(wait_flag_true(&bar->in_cb, 1000u));

  memset(&td, 0, sizeof(td));
  td.fam = fam;
  td.handle_v = handle_v;
  td.do_reset = do_reset;
  td.close_dl = OS_DEADLINE_MS(2000);
  td.bar = bar;
  TEST_CHECK(test_thread_start(&t_td, r4_teardown_worker, &td));
  TEST_CHECK(wait_flag_true(&td.started, 1000u));
  test_sleep_ms(6u);

  memset(&det, 0, sizeof(det));
  det.fam = fam;
  det.handle_v = handle_v;
  det.bar = bar;
  TEST_CHECK(test_thread_start(&t_det, r4_detach_worker, &det));
  TEST_CHECK(wait_flag_true(&det.started, 1000u));
  test_sleep_ms(10u);

  /* set_listener(NULL) MUST NOT return before active callback exits! */
  TEST_CHECK(!atomic_load(&det.done));
  TEST_CHECK(!atomic_load(&td.done));

  atomic_store(&bar->release_cb, true);
  TEST_CHECK(test_thread_join(t_fire));
  TEST_CHECK(test_thread_join(t_det));
  TEST_CHECK(test_thread_join(t_td));

  TEST_CHECK(atomic_load(&bar->cb_exited));
  TEST_CHECK(atomic_load(&bar->cb_count) == 1u);
  TEST_CHECK(!atomic_load(&det.done_before_cb_exit));
  TEST_CHECK(!atomic_load(&td.done_before_cb_exit));
  return 0;
}

static int test_r4_set_listener_null_drain_vs_close_reset(void)
{
  int mode;

  TEST_CHECK(setup_shared_dma_topology() == 0);

  for (mode = 0; mode < 2; mode++)
    {
      bool do_reset = (mode == 1);

      /* 1/9: TIMER */
      {
        os_timer_dev dev_store;
        os_timer_family_config_t fcfg;
        os_device_desc desc;
        s1_timer_mock mock;
        os_timer h = OS_TIMER_INVALID;
        r4_timer_lctx lctx;

        os_timer_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        fcfg.mode = OS_TIMER_MODE_PERIODIC;
        fcfg.initial_period_ns = 1000000u;
        mock.base.ops = &g_s1_timer_ops;
        mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
        mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
        mock.base.info.timer_clk_hz = 1000000u;
        mock.base.info.tick_hz = 1000000u;
        mock.base.info.counter_bits = 32u;
        mock.base.info.trgo = OS_TIMER_TRGO_NONE;

        desc = make_dev_desc("tim_r4", OS_FAMILY_TIMER, &dev_store, &fcfg);
        TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);
        TEST_CHECK(os_timer_start(h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_timer_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_timer_set_listener(h, &lctx.l, OS_TIMER_EV_EXPIRE).code ==
                   OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_TIMER, h.v, &mock.base,
                                              &lctx.bar, do_reset) == 0);
        os_timer_family_reset();
      }

      /* 2/9: GPIO */
      {
        os_gpio_dev dev_store;
        os_gpio_family_config_t fcfg;
        os_device_desc desc;
        s8_gpio_slow_mock mock;
        os_gpio_dev *gdev;
        os_gpio h = OS_GPIO_INVALID;
        r4_gpio_lctx lctx;

        os_gpio_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
        fcfg.initial_direction = OS_GPIO_DIR_INPUT;
        fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
        fcfg.initial_pull = OS_GPIO_PULL_NONE;
        fcfg.initial_level = OS_GPIO_INACTIVE;
        mock.base.ops = &g_s8_gpio_ops;

        desc = make_dev_desc("gpio_r4", OS_FAMILY_GPIO, &dev_store, &fcfg);
        gdev = (os_gpio_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(gdev != NULL);
        TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_edge = r4_gpio_on_edge;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_gpio_set_listener(h, &lctx.l,
                                        OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_GPIO, h.v, gdev,
                                              &lctx.bar, do_reset) == 0);
        os_gpio_family_reset();
      }

      /* 3/9: DAC */
      {
        os_dac_dev dev_store;
        os_dac_family_config_t fcfg;
        os_device_desc desc;
        s3_dac_mock mock;
        os_dac_dev *ddev;
        os_dac h = OS_DAC_INVALID;
        r4_dac_lctx lctx;

        os_dac_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        fcfg.full_scale_code = 4095u;
        fcfg.vref_mv = 3300u;
        fcfg.stream_sample_hz = 10000u;
        fcfg.max_stream_samples = 256u;
        fcfg.caps = OS_DAC_CAP_DMA_STREAM;
        fcfg.resolution_bits = 12u;
        fcfg.channel_count = 1u;
        fcfg.stream_channel_mask = 1u;
        fcfg.dma_master_id = TEST_MASTER_DAC;
        mock.base.ops = &g_s3_dac_ops;

        desc = make_dev_desc("dac_r4", OS_FAMILY_DAC, &dev_store, &fcfg);
        ddev = (os_dac_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(ddev != NULL);
        TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_dac_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_dac_stream_set_listener(h, &lctx.l,
                                              OS_DAC_EV_HALF_COMPLETE).code ==
                   OS_OK);
        TEST_CHECK(setup_shared_dma_topology() == 0);
        TEST_CHECK(os_dac_stream_start_u16(
                     h, 0u, (const uint16_t *)(uintptr_t)g_test_dma_arena,
                     16u, OS_DAC_STREAM_CIRCULAR).code == OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_DAC, h.v, ddev,
                                              &lctx.bar, do_reset) == 0);
        os_dac_family_reset();
      }

      /* 4/9: ETH */
      {
        os_eth_dev dev_store;
        os_eth_family_config_t fcfg;
        os_device_desc desc;
        r3_eth_mock mock;
        os_phy_backend phy;
        os_phy_info pinfo;
        os_eth_dev *edev;
        os_eth h = OS_ETH_INVALID;
        r4_eth_lctx lctx;

        os_eth_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        memset(&phy, 0, sizeof(phy));
        memset(&pinfo, 0, sizeof(pinfo));
        fcfg.netif_prefix = "eth";
        fcfg.tx_desc_count = 4u;
        fcfg.rx_desc_count = 4u;
        mock.base.ops = &g_r3_eth_ops;
        phy.ops = &g_s6_phy_ops;
        pinfo.phy_addr = 1u;
        pinfo.phy_id = 0x12345678u;
        pinfo.poll_interval_ms = 100u;

        desc = make_dev_desc("eth_r4", OS_FAMILY_ETH, &dev_store, &fcfg);
        edev = (os_eth_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(edev != NULL);
        TEST_CHECK(os_eth_attach_phy(edev, &phy, &pinfo).code == OS_OK);
        TEST_CHECK(os_netdev_bridge_host_ifup(&edev->bridge) == 0);
        TEST_CHECK(os_eth_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_eth_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_eth_set_listener(h, &lctx.l, OS_ETH_EV_LINK_UP).code ==
                   OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_ETH, h.v, edev,
                                              &lctx.bar, do_reset) == 0);
        os_eth_family_reset();
      }

      /* 5/9: CAN */
      {
        os_can_dev dev_store;
        os_can_family_config_t fcfg;
        os_device_desc desc;
        s1_can_mock mock;
        os_can h = OS_CAN_INVALID;
        r4_can_lctx lctx;

        os_can_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        fcfg.nominal_bps = 500000u;
        fcfg.rx_ring_buf = mock.rx_ring;
        fcfg.sw_rx_ring_frames = 8u;
        fcfg.max_payload_bytes = 8u;
        fcfg.initial_mode = OS_CAN_MODE_NORMAL;
        mock.base.ops = &g_s1_can_ops;

        desc = make_dev_desc("can_r4", OS_FAMILY_CAN, &dev_store, &fcfg);
        mock.dev = (os_can_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(mock.dev != NULL);
        TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_can_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_can_set_listener(h, &lctx.l,
                                       OS_CAN_EV_ERROR_WARNING).code == OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_CAN, h.v, mock.dev,
                                              &lctx.bar, do_reset) == 0);
        os_can_family_reset();
      }

      /* 6/9: ADC_STREAM */
      {
        os_adc_stream_dev dev_store;
        os_adc_stream_family_config_t fcfg;
        os_device_desc desc;
        s5_adcs_mock mock;
        os_adc_stream_dev *adev;
        os_adc_stream h = OS_ADC_STREAM_INVALID;
        r4_adcs_lctx lctx;

        os_adc_stream_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        fcfg.resolution_bits = 12u;
        fcfg.channel_count = 2u;
        fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
        fcfg.full_scale_code = 4095u;
        fcfg.vref_uv = 3300000u;
        fcfg.actual_sample_hz = 10000u;
        fcfg.ring_frames = 64u;
        fcfg.dma_master_id = 1u;
        TEST_CHECK(setup_shared_dma_topology() == 0);
        mock.base.ops = &g_s5_adcs_ops;

        desc = make_dev_desc("adcs_r4", OS_FAMILY_ADC_STREAM, &dev_store, &fcfg);
        adev = (os_adc_stream_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(adev != NULL);
        TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_adcs_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_adc_stream_set_listener(h, &lctx.l,
                                              OS_ADC_STREAM_EV_ERROR).code ==
                   OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_ADC_STREAM, h.v, adev,
                                              &lctx.bar, do_reset) == 0);
        os_adc_stream_family_reset();
      }

      /* 7/9: DISPLAY */
      {
        os_display_dev dev_store;
        os_display_family_config_t fcfg;
        os_device_desc desc;
        s1_disp_mock mock;
        os_display h = OS_DISPLAY_INVALID;
        r4_disp_lctx lctx;

        os_display_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        init_s1_disp_mock(&mock, &fcfg);
        desc = make_dev_desc("disp_r4", OS_FAMILY_DISPLAY, &dev_store, &fcfg);
        TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_disp_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_display_set_listener(h, &lctx.l,
                                           OS_DISPLAY_EV_VSYNC).code == OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_DISPLAY, h.v, &mock.base,
                                              &lctx.bar, do_reset) == 0);
        os_display_family_reset();
      }

      /* 8/9: INPUT */
      {
        os_input_dev dev_store;
        _Alignas(8) os_input_event ring[8];
        os_input_family_config_t fcfg;
        os_device_desc desc;
        s6_input_hw mock;
        os_input h = OS_INPUT_INVALID;
        r4_input_lctx lctx;

        os_input_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        s6_tracker_reset(&mock.tr);
        fcfg.event_ring = (uint8_t *)ring;
        fcfg.event_ring_bytes = (uint32_t)sizeof(ring);
        mock.base.ops = &g_s6_input_ops;
        mock.base.info.caps = OS_INPUT_CAP_KEY | OS_INPUT_CAP_SLEEP;
        mock.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);

        desc = make_dev_desc("input_r4", OS_FAMILY_INPUT, &dev_store, &fcfg);
        TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_input_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_input_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_input_set_listener(h, &lctx.l, OS_INPUT_EV_DATA).code ==
                   OS_OK);
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_INPUT, h.v, &dev_store,
                                              &lctx.bar, do_reset) == 0);
        os_input_family_reset();
      }

      /* 9/9: WDT */
      {
        os_wdt_dev dev_store;
        os_wdt_family_config_t fcfg;
        os_device_desc desc;
        r3_wdt_mock mock;
        os_wdt h = OS_WDT_INVALID;
        r4_wdt_lctx lctx;

        os_wdt_backend_ops r4_wdt_ops = g_r3_wdt_ops;
        r4_wdt_ops.stop = NULL;
        os_wdt_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &r4_wdt_ops;
        mock.base.info.caps = OS_WDT_CAP_PRETIMEOUT_IRQ;
        mock.base.info.min_timeout_us = 1000u;
        mock.base.info.max_timeout_us = 10000000u;
        mock.base.info.clock_hz = 32000u;

        desc = make_dev_desc("wdt_r4", OS_FAMILY_WDT, &dev_store, &fcfg);
        TEST_CHECK(os_wdt_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_pretimeout = r4_wdt_on_pretimeout;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_wdt_set_pretimeout_listener(h, &lctx.l).code == OS_OK);
        {
          os_wdt_config wstart;
          memset(&wstart, 0, sizeof(wstart));
          wstart.timeout_us = 100000u;
          wstart.pretimeout_us = 10000u;
          TEST_CHECK(os_wdt_start(h, &wstart).code == OS_OK);
        }
        TEST_CHECK(r4_run_listener_drain_case(R4_FAM_WDT, h.v, &mock.base,
                                              &lctx.bar, do_reset) == 0);
        os_wdt_family_reset();
      }
    }

  /* Bonus Bug3 check: timer timed-out os_timer_close MUST NOT resurrect a
   * listener that was detached via os_timer_set_listener(h, NULL, 0)!
   */
  {
    os_timer_dev dev_store;
    os_timer_family_config_t fcfg;
    os_device_desc desc;
    s1_timer_mock mock;
    os_timer h = OS_TIMER_INVALID;
    r4_timer_lctx lctx;
    r4_fire_ctx fctx;
    r4_teardown_ctx td;
    r4_detach_ctx det;
    test_thread_t t_fire;
    test_thread_t t_td;
    test_thread_t t_det;

    os_timer_family_reset();
    memset(&dev_store, 0, sizeof(dev_store));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&mock, 0, sizeof(mock));
    fcfg.mode = OS_TIMER_MODE_PERIODIC;
    fcfg.initial_period_ns = 1000000u;
    mock.base.ops = &g_s1_timer_ops;
    mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
    mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
    mock.base.info.timer_clk_hz = 1000000u;
    mock.base.info.tick_hz = 1000000u;
    mock.base.info.counter_bits = 32u;
    mock.base.info.trgo = OS_TIMER_TRGO_NONE;

    desc = make_dev_desc("tim_r4_nores", OS_FAMILY_TIMER, &dev_store, &fcfg);
    TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
    TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(os_timer_start(h).code == OS_OK);

    memset(&lctx, 0, sizeof(lctx));
    lctx.l.on_event = r4_timer_on_ev;
    r4_cb_barrier_init(&lctx.bar);
    TEST_CHECK(os_timer_set_listener(h, &lctx.l, OS_TIMER_EV_EXPIRE).code ==
               OS_OK);

    fctx.fam = R4_FAM_TIMER;
    fctx.target = &mock.base;
    TEST_CHECK(test_thread_start(&t_fire, r4_fire_worker, &fctx));
    TEST_CHECK(wait_flag_true(&lctx.bar.in_cb, 1000u));

    /* Short-deadline close will time out and roll back closing = false */
    memset(&td, 0, sizeof(td));
    td.fam = R4_FAM_TIMER;
    td.handle_v = h.v;
    td.do_reset = false;
    td.close_dl = OS_DEADLINE_MS(20);
    td.bar = NULL;
    TEST_CHECK(test_thread_start(&t_td, r4_teardown_worker, &td));
    TEST_CHECK(wait_flag_true(&td.started, 1000u));
    test_sleep_ms(5u);

    memset(&det, 0, sizeof(det));
    det.fam = R4_FAM_TIMER;
    det.handle_v = h.v;
    det.bar = &lctx.bar;
    TEST_CHECK(test_thread_start(&t_det, r4_detach_worker, &det));
    TEST_CHECK(wait_flag_true(&det.started, 1000u));

    /* Join timed-out close while callback is STILL held! */
    TEST_CHECK(test_thread_join(t_td));
    TEST_CHECK(td.res.code == OS_TIMEOUT);
    TEST_CHECK(!atomic_load(&det.done));

    /* Release callback and join */
    atomic_store(&lctx.bar.release_cb, true);
    TEST_CHECK(test_thread_join(t_fire));
    TEST_CHECK(test_thread_join(t_det));
    TEST_CHECK(!atomic_load(&det.done_before_cb_exit));
    TEST_CHECK(atomic_load(&lctx.bar.cb_count) == 1u);

    /* Fire again synchronously: listener MUST NOT have been resurrected! */
    os_timer_hw_notify_expire(&mock.base, false);
    TEST_CHECK(atomic_load(&lctx.bar.cb_count) == 1u);

    TEST_CHECK(os_timer_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    os_timer_family_reset();
  }

  return 0;
}

/* --- R3-A2-Bug4 & Bug6: eth unregister-before-shutdown & attach_phy race --- */

typedef struct r4_eth_order_state
{
  os_eth_dev  *edev;
  atomic_uint  phy_shutdown_count;
  atomic_uint  hw_shutdown_count;
  atomic_bool  phy_saw_bridge_reg;
  atomic_bool  hw_saw_bridge_reg;
} r4_eth_order_state;

typedef struct r4_eth_order_mock
{
  os_eth_backend      base;
  r4_eth_order_state *st;
} r4_eth_order_mock;

typedef struct r4_phy_order_mock
{
  os_phy_backend      base;
  r4_eth_order_state *st;
} r4_phy_order_mock;

static os_result r4_eth_order_shutdown(os_eth_backend *hw)
{
  r4_eth_order_mock *m = OS_CONTAINER_OF(hw, r4_eth_order_mock, base);
  os_netdev_host_bridge_stats bstats;

  memset(&bstats, 0, sizeof(bstats));
  if (m->st->edev != NULL)
    {
      (void)os_netdev_bridge_host_get_stats(&m->st->edev->bridge, &bstats);
      if (os_netdev_bridge_is_registered(&m->st->edev->bridge) || bstats.registered)
        {
          atomic_store(&m->st->hw_saw_bridge_reg, true);
        }
    }
  atomic_fetch_add(&m->st->hw_shutdown_count, 1u);
  return OS_RESULT_OK;
}

static os_result r4_phy_order_shutdown(os_phy_backend *phy)
{
  r4_phy_order_mock *m = OS_CONTAINER_OF(phy, r4_phy_order_mock, base);
  os_netdev_host_bridge_stats bstats;

  memset(&bstats, 0, sizeof(bstats));
  if (m->st->edev != NULL)
    {
      (void)os_netdev_bridge_host_get_stats(&m->st->edev->bridge, &bstats);
      if (os_netdev_bridge_is_registered(&m->st->edev->bridge) || bstats.registered)
        {
          atomic_store(&m->st->phy_saw_bridge_reg, true);
        }
    }
  atomic_fetch_add(&m->st->phy_shutdown_count, 1u);
  return OS_RESULT_OK;
}

static os_result r4_eth_order_mdio_read(os_eth_backend *hw,
                                        uint8_t addr,
                                        uint8_t reg,
                                        uint16_t *val)
{
  (void)hw;
  (void)addr;
  (void)reg;
  if (val != NULL)
    {
      *val = 0x782Du;
    }
  return OS_RESULT_OK;
}

static const os_eth_backend_ops g_r4_eth_order_ops =
{
  .ifup       = s6_eth_ifup,
  .ifdown     = s6_eth_ifdown,
  .set_link   = s6_eth_set_link,
  .tx_begin   = s6_eth_tx_begin,
  .tx_commit  = s6_eth_tx_commit,
  .tx_abort   = s6_eth_tx_abort,
  .rx_peek    = s6_eth_rx_peek,
  .rx_consume = s6_eth_rx_consume,
  .mdio_read  = r4_eth_order_mdio_read,
  .mdio_write = s6_eth_mdio_write,
  .get_mac    = s6_eth_get_mac,
  .shutdown   = r4_eth_order_shutdown
};

static const os_phy_backend_ops g_r4_phy_order_ops =
{
  .poll_link = s6_phy_poll_link,
  .shutdown  = r4_phy_order_shutdown
};

typedef struct r4_eth_attach_ctx
{
  os_eth_dev        *edev;
  os_phy_backend    *phy;
  const os_phy_info *pinfo;
  atomic_bool        started;
  os_result          res;
} r4_eth_attach_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_eth_attach_worker(void *arg)
{
  r4_eth_attach_ctx *ctx = (r4_eth_attach_ctx *)arg;
  atomic_store(&ctx->started, true);
  ctx->res = os_eth_attach_phy(ctx->edev, ctx->phy, ctx->pinfo);
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_eth_reset_unregister_order_and_attach_phy(void)
{
  os_eth_dev dev_store;
  os_eth_family_config_t fcfg;
  os_device_desc desc;
  r4_eth_order_state ost;
  r4_eth_order_mock emock;
  r4_phy_order_mock pmock;
  os_phy_info pinfo;
  uint32_t i;

  os_eth_family_reset();
  host_fault_inject_reset();

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.netif_prefix = "eth";
  fcfg.tx_desc_count = 4u;
  fcfg.rx_desc_count = 4u;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x12345678u;
  pinfo.poll_interval_ms = 100u;

  /* (A) Bug4: os_netdev_bridge_unregister MUST execute strictly BEFORE
   * phy->ops->shutdown and hw->ops->shutdown!
   */
  {
    os_netdev_host_bridge_stats bstats;

    memset(&dev_store, 0, sizeof(dev_store));
    memset(&ost, 0, sizeof(ost));
    memset(&emock, 0, sizeof(emock));
    memset(&pmock, 0, sizeof(pmock));
    emock.base.ops = &g_r4_eth_order_ops;
    emock.st = &ost;
    pmock.base.ops = &g_r4_phy_order_ops;
    pmock.st = &ost;

    desc = make_dev_desc("eth_r4_ord", OS_FAMILY_ETH, &dev_store, &fcfg);
    ost.edev = (os_eth_register_device(&desc, &emock.base).code == OS_OK) ? emock.base.owner : NULL;
    TEST_CHECK(ost.edev != NULL);
    TEST_CHECK(os_eth_attach_phy(ost.edev, &pmock.base, &pinfo).code == OS_OK);
    TEST_CHECK(os_netdev_bridge_is_registered(&ost.edev->bridge));
    TEST_CHECK(os_netdev_bridge_host_ifup(&ost.edev->bridge) == 0);

    os_eth_family_reset();

    TEST_CHECK(atomic_load(&ost.phy_shutdown_count) == 1u);
    TEST_CHECK(atomic_load(&ost.hw_shutdown_count) == 1u);
    TEST_CHECK(!atomic_load(&ost.phy_saw_bridge_reg));
    TEST_CHECK(!atomic_load(&ost.hw_saw_bridge_reg));
    memset(&bstats, 0, sizeof(bstats));
    (void)os_netdev_bridge_host_get_stats(&dev_store.bridge, &bstats);
    TEST_CHECK(!os_netdev_bridge_is_registered(&dev_store.bridge) && !bstats.registered);
  }

  /* (B) Bug6: Concurrent os_eth_attach_phy() vs os_eth_family_reset() ->
   * zero leaked bridge, zero use-after-destroy, bridge always unregistered.
   */
  for (i = 0u; i < 32u; i++)
    {
      r4_eth_attach_ctx actx;
      test_thread_t t_att;
      os_netdev_host_bridge_stats bstats;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&ost, 0, sizeof(ost));
      memset(&emock, 0, sizeof(emock));
      memset(&pmock, 0, sizeof(pmock));
      emock.base.ops = &g_r4_eth_order_ops;
      emock.st = &ost;
      pmock.base.ops = &g_r4_phy_order_ops;
      pmock.st = &ost;

      desc = make_dev_desc("eth_r4_att", OS_FAMILY_ETH, &dev_store, &fcfg);
      ost.edev = (os_eth_register_device(&desc, &emock.base).code == OS_OK) ? emock.base.owner : NULL;
      TEST_CHECK(ost.edev != NULL);

      memset(&actx, 0, sizeof(actx));
      actx.edev = ost.edev;
      actx.phy = &pmock.base;
      actx.pinfo = &pinfo;

      TEST_CHECK(test_thread_start(&t_att, r4_eth_attach_worker, &actx));
      TEST_CHECK(wait_flag_true(&actx.started, 1000u));
      if ((i & 3u) == 0u)
        {
          test_sleep_ms(1u);
        }

      os_eth_family_reset();
      TEST_CHECK(test_thread_join(t_att));

      TEST_CHECK(actx.res.code == OS_OK ||
                 actx.res.code == OS_UNAVAILABLE ||
                 actx.res.code == OS_INVALID_ARGUMENT);
      TEST_CHECK(!atomic_load(&ost.phy_saw_bridge_reg));
      TEST_CHECK(!atomic_load(&ost.hw_saw_bridge_reg));
      TEST_CHECK(!dev_store.phy_attached);
      TEST_CHECK(dev_store.phy == NULL);
      TEST_CHECK(!os_netdev_bridge_is_registered(&dev_store.bridge));
      memset(&bstats, 0, sizeof(bstats));
      (void)os_netdev_bridge_host_get_stats(&dev_store.bridge, &bstats);
      TEST_CHECK(!bstats.registered);
    }

  return 0;
}

/* --- R3-A2-Bug5 & Bug7: PWM force-reset rollback & display abort TOCTOU --- */

typedef struct r4_pwm_loop_ctx
{
  os_pwm      h;
  bool        do_close;
  atomic_bool started;
  atomic_bool stop;
  atomic_uint timeout_count;
  atomic_uint unavail_count;
} r4_pwm_loop_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_pwm_loop_worker(void *arg)
{
  r4_pwm_loop_ctx *ctx = (r4_pwm_loop_ctx *)arg;
  atomic_store(&ctx->started, true);
  while (!atomic_load(&ctx->stop))
    {
      os_result r = ctx->do_close
                      ? os_pwm_close(ctx->h, OS_DEADLINE_IMMEDIATE)
                      : os_pwm_start(ctx->h);
      if (r.code == OS_TIMEOUT)
        {
          atomic_fetch_add(&ctx->timeout_count, 1u);
        }
      else if (r.code == OS_UNAVAILABLE || r.code == OS_NOT_FOUND)
        {
          atomic_fetch_add(&ctx->unavail_count, 1u);
        }
      else if (ctx->do_close && r.code == OS_OK)
        {
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_disp_vsync_wait_ctx
{
  os_display  h;
  atomic_bool started;
  atomic_bool done;
  os_result   res;
} r4_disp_vsync_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_disp_vsync_wait_worker(void *arg)
{
  r4_disp_vsync_wait_ctx *ctx = (r4_disp_vsync_wait_ctx *)arg;
  uint64_t seq = 0u;
  atomic_store(&ctx->started, true);
  ctx->res = os_display_wait_vsync(ctx->h, &seq, OS_DEADLINE_MS(300));
  atomic_store(&ctx->done, true);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_disp_stale_abort_ctx
{
  os_display  stale_h;
  atomic_bool started;
  atomic_bool stop;
  atomic_uint unexpected_ok;
} r4_disp_stale_abort_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_disp_stale_abort_worker(void *arg)
{
  r4_disp_stale_abort_ctx *ctx = (r4_disp_stale_abort_ctx *)arg;
  atomic_store(&ctx->started, true);
  while (!atomic_load(&ctx->stop))
    {
      os_result r = os_display_abort(ctx->stale_h);
      if (r.code == OS_OK)
        {
          atomic_fetch_add(&ctx->unexpected_ok, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_pwm_force_reset_and_display_abort_toctou(void)
{
  uint32_t i;

  /* (A) Bug5: PWM timed-out os_pwm_close rollback vs os_pwm_family_reset */
  {
    os_pwm_dev dev_store;
    os_pwm_family_config_t fcfg;
    os_device_desc desc;
    s5_pwm_mock mock;
    uint32_t total_timeouts = 0u;

    os_pwm_family_reset();
    host_fault_inject_reset();
    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.initial_period_ns = 1000000u;
    fcfg.initial_duty_ppm = 500000u;
    fcfg.polarity = OS_PWM_POLARITY_ACTIVE_HIGH;
    fcfg.idle_level = OS_PWM_IDLE_LOW;

    for (i = 0u; i < 24u; i++)
      {
        os_pwm h = OS_PWM_INVALID;
        r4_pwm_loop_ctx cl_ctx;
        r4_pwm_loop_ctx op_ctx;
        test_thread_t t_hold;
        test_thread_t t_cl;
        test_thread_t t_op;

        memset(&dev_store, 0, sizeof(dev_store));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        mock.base.ops = &g_s5_pwm_ops;
        atomic_store(&mock.hold_start, true);
        atomic_store(&mock.in_start, false);
        atomic_store(&mock.release_start, false);

        desc = make_dev_desc("pwm_r4_b5", OS_FAMILY_PWM, &dev_store, &fcfg);
        TEST_CHECK(os_pwm_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_pwm_open_device(&desc, &h).code == OS_OK);

        TEST_CHECK(test_thread_start(&t_hold, s5_pwm_op_worker, &h));
        TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));

        memset(&cl_ctx, 0, sizeof(cl_ctx));
        cl_ctx.h = h;
        cl_ctx.do_close = true;
        memset(&op_ctx, 0, sizeof(op_ctx));
        op_ctx.h = h;
        op_ctx.do_close = false;

        TEST_CHECK(test_thread_start(&t_cl, r4_pwm_loop_worker, &cl_ctx));
        TEST_CHECK(test_thread_start(&t_op, r4_pwm_loop_worker, &op_ctx));
        TEST_CHECK(wait_flag_true(&cl_ctx.started, 1000u));
        TEST_CHECK(wait_flag_true(&op_ctx.started, 1000u));
        test_sleep_ms(2u);

        atomic_store(&mock.release_start, true);
        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 2u);
        os_pwm_family_reset();
        host_fault_inject_reset();

        atomic_store(&cl_ctx.stop, true);
        atomic_store(&op_ctx.stop, true);
        TEST_CHECK(test_thread_join(t_hold));
        TEST_CHECK(test_thread_join(t_cl));
        TEST_CHECK(test_thread_join(t_op));

        TEST_CHECK(mock.shutdown_before_open_returns == 0u);
        TEST_CHECK(mock.double_shutdown == 0u);
        total_timeouts += atomic_load(&cl_ctx.timeout_count);
      }

    TEST_CHECK(total_timeouts > 0u);
  }

  /* (B) Bug7: Stale old_handle os_display_abort MUST NOT cancel reopened
   * session's waiters (single-lock atomic validation + detach).
   */
  {
    os_display_dev dev_store;
    os_display_family_config_t fcfg;
    os_device_desc desc;
    s1_disp_mock mock;
    os_display h1 = OS_DISPLAY_INVALID;
    os_display h2 = OS_DISPLAY_INVALID;
    r4_disp_stale_abort_ctx actx;
    test_thread_t t_ab;

    os_display_family_reset();
    TEST_CHECK(setup_shared_dma_topology() == 0);
    memset(&dev_store, 0, sizeof(dev_store));
    init_s1_disp_mock(&mock, &fcfg);
    desc = make_dev_desc("disp_r4_b7", OS_FAMILY_DISPLAY, &dev_store, &fcfg);
    TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);

    /* Open h1, close h1 -> h1 is now a stale generation handle */
    TEST_CHECK(os_display_open_device(&desc, &h1).code == OS_OK);
    TEST_CHECK(os_display_close(h1, OS_DEADLINE_MS(200)).code == OS_OK);

    /* Hammer os_display_abort(h1) continuously while h2 opens & waits vsync */
    memset(&actx, 0, sizeof(actx));
    actx.stale_h = h1;
    TEST_CHECK(test_thread_start(&t_ab, r4_disp_stale_abort_worker, &actx));
    TEST_CHECK(wait_flag_true(&actx.started, 1000u));

    for (i = 0u; i < 16u; i++)
      {
        r4_disp_vsync_wait_ctx wctx;
        test_thread_t t_w;

        h2 = OS_DISPLAY_INVALID;
        TEST_CHECK(os_display_open_device(&desc, &h2).code == OS_OK);
        TEST_CHECK(h2.v != h1.v);
        TEST_CHECK(os_display_set_power(h2, OS_DISPLAY_POWER_ON,
                                        OS_DEADLINE_MS(200)).code == OS_OK);

        memset(&wctx, 0, sizeof(wctx));
        wctx.h = h2;
        TEST_CHECK(test_thread_start(&t_w, r4_disp_vsync_wait_worker, &wctx));
        TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
        test_sleep_ms(4u);

        /* Direct stale abort call MUST return OS_NOT_FOUND and leave waiter blocked */
        TEST_CHECK(os_display_abort(h1).code == OS_NOT_FOUND);
        TEST_CHECK(!atomic_load(&wctx.done));

        os_display_backend_on_vsync(&mock.base);
        TEST_CHECK(test_thread_join(t_w));
        TEST_CHECK(wctx.res.code == OS_OK);
        TEST_CHECK(os_display_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
      }

    atomic_store(&actx.stop, true);
    TEST_CHECK(test_thread_join(t_ab));
    TEST_CHECK(atomic_load(&actx.unexpected_ok) == 0u);
    os_display_family_reset();
  }

  return 0;
}

/* =========================================================================
 * SECTION 11: ROUND-5 CLOSURE REGRESSION TESTS
 *   - R4-A2-P1-1..5: Backend ISR nxsem_post pinned against *_family_reset()
 *   - R4-A1-F2:      set_listener(NULL) during close() -> immediate reopen OS_OK
 * =========================================================================
 */

typedef struct r5_isr_race_ctx
{
  atomic_bool ready;
  atomic_bool *go;
  void        *target;
  uint32_t     variant;
} r5_isr_race_ctx;

/* --- R4-A2-P1-1: GFX2D backend_on_done vs family_reset --- */

static test_thread_ret_t TEST_THREAD_CALL r5_gfx2d_isr_worker(void *arg)
{
  r5_isr_race_ctx *ctx = (r5_isr_race_ctx *)arg;
  os_result st = (ctx->variant & 1u) != 0u
                   ? OS_RESULT_OK
                   : os_typed_res(OS_IO_ERROR, OS_DOMAIN_GFX2D, 0u, 0u);
  atomic_store(&ctx->ready, true);
  while (!atomic_load(ctx->go))
    {
    }
  os_gfx2d_backend_on_done((os_gfx2d_backend *)ctx->target, st);
  return TEST_THREAD_RET_ZERO;
}

/* --- R4-A2-P1-2: GPIO backend_irq_event vs family_reset --- */

typedef struct r5_gpio_wait_ctx
{
  os_gpio     h;
  atomic_bool started;
  os_result   res;
} r5_gpio_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_gpio_wait_worker(void *arg)
{
  r5_gpio_wait_ctx *ctx = (r5_gpio_wait_ctx *)arg;
  os_gpio_event ev;
  memset(&ev, 0, sizeof(ev));
  atomic_store(&ctx->started, true);
  ctx->res = os_gpio_wait_edge(ctx->h, OS_GPIO_EDGE_ACTIVATE, &ev,
                               OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_gpio_isr_worker(void *arg)
{
  r5_isr_race_ctx *ctx = (r5_isr_race_ctx *)arg;
  atomic_store(&ctx->ready, true);
  while (!atomic_load(ctx->go))
    {
    }
  os_gpio_backend_irq_event((os_gpio_dev *)ctx->target, OS_GPIO_PHYS_EDGE_NONE, true);
  return TEST_THREAD_RET_ZERO;
}

/* --- R4-A2-P1-3: ADC_STREAM notify_half / notify_error vs family_reset --- */

typedef struct r5_adcs_read_ctx
{
  os_adc_stream h;
  atomic_bool   started;
  os_result     res;
} r5_adcs_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_adcs_read_worker(void *arg)
{
  r5_adcs_read_ctx *ctx = (r5_adcs_read_ctx *)arg;
  uint16_t buf[32];
  os_adc_stream_rx_info info;
  memset(buf, 0, sizeof(buf));
  memset(&info, 0, sizeof(info));
  atomic_store(&ctx->started, true);
  ctx->res = os_adc_stream_read(ctx->h, buf, 32u, OS_DEADLINE_MS(300), &info);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_adcs_isr_worker(void *arg)
{
  r5_isr_race_ctx *ctx = (r5_isr_race_ctx *)arg;
  os_adc_stream_dev *adev = (os_adc_stream_dev *)ctx->target;
  atomic_store(&ctx->ready, true);
  while (!atomic_load(ctx->go))
    {
    }
  if ((ctx->variant & 1u) == 0u)
    {
      os_adc_stream_backend_notify_half(adev, false);
    }
  else
    {
      os_adc_stream_backend_notify_error(adev, OS_ADC_STREAM_HW_ERROR);
    }
  return TEST_THREAD_RET_ZERO;
}

/* --- R4-A2-P1-4: CAN notify_rx / notify_tx_space / notify_event vs reset --- */

typedef struct r5_can_wait_ctx
{
  os_can      h;
  bool        is_tx;
  atomic_bool started;
  os_result   res;
} r5_can_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_can_wait_worker(void *arg)
{
  r5_can_wait_ctx *ctx = (r5_can_wait_ctx *)arg;
  os_can_frame f;
  memset(&f, 0, sizeof(f));
  f.id = 0x123u;
  f.len = 4u;
  atomic_store(&ctx->started, true);
  if (ctx->is_tx)
    {
      ctx->res = os_can_send(ctx->h, &f, OS_DEADLINE_MS(300));
    }
  else
    {
      ctx->res = os_can_read(ctx->h, &f, OS_DEADLINE_MS(300));
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_can_isr_worker(void *arg)
{
  r5_isr_race_ctx *ctx = (r5_isr_race_ctx *)arg;
  os_can_dev *cdev = (os_can_dev *)ctx->target;
  os_can_frame f;
  memset(&f, 0, sizeof(f));
  f.id = 0x321u;
  f.len = 4u;
  atomic_store(&ctx->ready, true);
  while (!atomic_load(ctx->go))
    {
    }
  if ((ctx->variant % 3u) == 0u)
    {
      os_can_backend_notify_rx(cdev, &f);
    }
  else if ((ctx->variant % 3u) == 1u)
    {
      os_can_backend_notify_tx_space(cdev, 1u);
    }
  else
    {
      os_can_backend_notify_event(cdev, OS_CAN_EV_BUS_OFF);
    }
  return TEST_THREAD_RET_ZERO;
}

/* --- R4-A2-P1-5: INPUT submit_event / submit_touch_frame / cancel_all_touches --- */

typedef struct r5_input_read_ctx
{
  os_input    h;
  atomic_bool started;
  os_result   res;
} r5_input_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_input_read_worker(void *arg)
{
  r5_input_read_ctx *ctx = (r5_input_read_ctx *)arg;
  os_input_event evs[4];
  uint32_t out_n = 0u;
  memset(evs, 0, sizeof(evs));
  atomic_store(&ctx->started, true);
  ctx->res = os_input_read(ctx->h, evs, 4u, &out_n, OS_DEADLINE_MS(300));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_input_isr_worker(void *arg)
{
  r5_isr_race_ctx *ctx = (r5_isr_race_ctx *)arg;
  os_input_dev *idev = (os_input_dev *)ctx->target;
  uint32_t mode = ctx->variant % 3u;
  atomic_store(&ctx->ready, true);
  while (!atomic_load(ctx->go))
    {
    }
  if (mode == 0u)
    {
      os_input_event ev;
      memset(&ev, 0, sizeof(ev));
      ev.kind = (uint8_t)OS_INPUT_KIND_KEY;
      ev.action = (uint8_t)OS_INPUT_ACTION_DOWN;
      ev.code = 1u;
      os_input_backend_submit_event(idev, &ev);
    }
  else if (mode == 1u)
    {
      os_input_raw_touch_frame tf;
      memset(&tf, 0, sizeof(tf));
      tf.count = 1u;
      tf.points[0].slot_id = 0u;
      tf.points[0].raw_x = 10u;
      tf.points[0].raw_y = 20u;
      tf.points[0].pressure = 100u;
      os_input_backend_submit_touch_frame(idev, &tf);
    }
  else
    {
      os_input_backend_cancel_all_touches(idev, 0u);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r5_backend_isr_post_vs_family_reset(void)
{
  uint32_t round;

  TEST_CHECK(setup_shared_dma_topology() == 0);

  /* (1) R4-A2-P1-1: GFX2D os_gfx2d_backend_on_done vs os_gfx2d_family_reset */
  for (round = 0u; round < 16u; round++)
    {
      os_gfx2d_dev dev_store;
      os_gfx2d_family_config_t fcfg;
      os_device_desc desc;
      s1_gfx_mock mock;
      os_gfx2d h = OS_GFX2D_INVALID;
      os_surface surf;
      os_surface_spec spec;
      s1_gfx_fill_ctx fctx;
      r5_isr_race_ctx ictx;
      atomic_bool go;
      test_thread_t t_fill;
      test_thread_t t_isr;

      os_gfx2d_family_reset();
      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_s1_gfx_ops;
      mock.base.dma_master_id = TEST_MASTER_GFX2D;
      mock.base.info.caps = OS_GFX2D_CAP_FILL;
      mock.base.info.supported_src_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
      mock.base.info.supported_dst_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
      mock.base.info.clock_hz = 100000000u;
      mock.base.info.max_width = 256u;
      mock.base.info.max_height = 256u;
      mock.base.info.surface_align_bytes = 32u;
      mock.base.info.src_align_bytes = 4u;
      atomic_store(&mock.async_pending, true);
      atomic_store(&mock.in_start, false);

      desc = make_dev_desc("gfx_r5", OS_FAMILY_GFX2D, &dev_store, &fcfg);
      TEST_CHECK(os_gfx2d_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_gfx2d_open_device(&desc, &h).code == OS_OK);

      memset(&spec, 0, sizeof(spec));
      spec.width = 16u;
      spec.height = 16u;
      spec.format = OS_PIXEL_FMT_RGB565;
      TEST_CHECK(os_gfx2d_surface_wrap(h, g_test_dma_arena, 2048u, 64u, &spec,
                                       &surf).code == OS_OK);

      memset(&fctx, 0, sizeof(fctx));
      fctx.h = h;
      fctx.dst = &surf;
      TEST_CHECK(test_thread_start(&t_fill, s1_gfx_fill_worker, &fctx));
      TEST_CHECK(wait_flag_true(&mock.in_start, 1000u));
      test_sleep_ms(1u);

      atomic_store(&go, false);
      memset(&ictx, 0, sizeof(ictx));
      ictx.go = &go;
      ictx.target = &mock.base;
      ictx.variant = round;
      TEST_CHECK(test_thread_start(&t_isr, r5_gfx2d_isr_worker, &ictx));
      TEST_CHECK(wait_flag_true(&ictx.ready, 1000u));

      atomic_store(&go, true);
      os_gfx2d_family_reset();
      TEST_CHECK(test_thread_join(t_isr));
      TEST_CHECK(test_thread_join(t_fill));
    }

  /* (2) R4-A2-P1-2: GPIO os_gpio_backend_irq_event vs os_gpio_family_reset */
  for (round = 0u; round < 16u; round++)
    {
      os_gpio_dev dev_store;
      os_gpio_family_config_t fcfg;
      os_device_desc desc;
      s8_gpio_slow_mock mock;
      os_gpio_dev *gdev;
      os_gpio h = OS_GPIO_INVALID;
      r5_gpio_wait_ctx wctx;
      r5_isr_race_ctx ictx;
      atomic_bool go;
      test_thread_t t_wait;
      test_thread_t t_isr;

      os_gpio_family_reset();
      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
      fcfg.initial_direction = OS_GPIO_DIR_INPUT;
      fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
      fcfg.initial_pull = OS_GPIO_PULL_NONE;
      fcfg.initial_level = OS_GPIO_INACTIVE;
      mock.base.ops = &g_s8_gpio_ops;

      desc = make_dev_desc("gpio_r5", OS_FAMILY_GPIO, &dev_store, &fcfg);
      gdev = (os_gpio_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(gdev != NULL);
      TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.h = h;
      TEST_CHECK(test_thread_start(&t_wait, r5_gpio_wait_worker, &wctx));
      TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
      test_sleep_ms(1u);

      atomic_store(&go, false);
      memset(&ictx, 0, sizeof(ictx));
      ictx.go = &go;
      ictx.target = gdev;
      ictx.variant = round;
      TEST_CHECK(test_thread_start(&t_isr, r5_gpio_isr_worker, &ictx));
      TEST_CHECK(wait_flag_true(&ictx.ready, 1000u));

      atomic_store(&go, true);
      os_gpio_family_reset();
      TEST_CHECK(test_thread_join(t_isr));
      TEST_CHECK(test_thread_join(t_wait));
    }

  /* (3) R4-A2-P1-3: ADC_STREAM notify_half / notify_error vs family_reset */
  for (round = 0u; round < 16u; round++)
    {
      os_adc_stream_dev dev_store;
      os_adc_stream_family_config_t fcfg;
      os_device_desc desc;
      s5_adcs_mock mock;
      os_adc_stream_dev *adev;
      os_adc_stream h = OS_ADC_STREAM_INVALID;
      r5_adcs_read_ctx rctx;
      r5_isr_race_ctx ictx;
      atomic_bool go;
      test_thread_t t_rd;
      test_thread_t t_isr;

      os_adc_stream_family_reset();
      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      spin_lock_init(&mock.lock);
      fcfg.resolution_bits = 12u;
      fcfg.channel_count = 2u;
      fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
      fcfg.full_scale_code = 4095u;
      fcfg.vref_uv = 3300000u;
      fcfg.actual_sample_hz = 10000u;
      fcfg.ring_frames = 64u;
      fcfg.dma_master_id = 1u;
      mock.base.ops = &g_s5_adcs_ops;

      TEST_CHECK(setup_shared_dma_topology() == 0);
      desc = make_dev_desc("adcs_r5", OS_FAMILY_ADC_STREAM, &dev_store, &fcfg);
      adev = (os_adc_stream_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(adev != NULL);
      TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

      memset(&rctx, 0, sizeof(rctx));
      rctx.h = h;
      TEST_CHECK(test_thread_start(&t_rd, r5_adcs_read_worker, &rctx));
      TEST_CHECK(wait_flag_true(&rctx.started, 1000u));
      test_sleep_ms(1u);

      atomic_store(&go, false);
      memset(&ictx, 0, sizeof(ictx));
      ictx.go = &go;
      ictx.target = adev;
      ictx.variant = round;
      TEST_CHECK(test_thread_start(&t_isr, r5_adcs_isr_worker, &ictx));
      TEST_CHECK(wait_flag_true(&ictx.ready, 1000u));

      atomic_store(&go, true);
      os_adc_stream_family_reset();
      TEST_CHECK(test_thread_join(t_isr));
      TEST_CHECK(test_thread_join(t_rd));
    }

  /* (4) R4-A2-P1-4: CAN notify_rx / notify_tx_space / notify_event vs reset */
  for (round = 0u; round < 18u; round++)
    {
      os_can_dev dev_store;
      os_can_family_config_t fcfg;
      os_device_desc desc;
      s1_can_mock mock;
      os_can h = OS_CAN_INVALID;
      r5_can_wait_ctx wctx;
      r5_isr_race_ctx ictx;
      atomic_bool go;
      test_thread_t t_wait;
      test_thread_t t_isr;

      os_can_family_reset();
      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      spin_lock_init(&mock.lock);
      fcfg.nominal_bps = 500000u;
      fcfg.rx_ring_buf = mock.rx_ring;
      fcfg.sw_rx_ring_frames = 8u;
      fcfg.max_payload_bytes = 8u;
      fcfg.initial_mode = OS_CAN_MODE_NORMAL;
      mock.base.ops = &g_s1_can_ops;
      atomic_store(&mock.tx_full, true);

      desc = make_dev_desc("can_r5", OS_FAMILY_CAN, &dev_store, &fcfg);
      mock.dev = (os_can_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
      TEST_CHECK(mock.dev != NULL);
      TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.h = h;
      wctx.is_tx = ((round % 3u) != 0u);
      TEST_CHECK(test_thread_start(&t_wait, r5_can_wait_worker, &wctx));
      TEST_CHECK(wait_flag_true(&wctx.started, 1000u));
      test_sleep_ms(1u);

      atomic_store(&go, false);
      memset(&ictx, 0, sizeof(ictx));
      ictx.go = &go;
      ictx.target = mock.dev;
      ictx.variant = round;
      TEST_CHECK(test_thread_start(&t_isr, r5_can_isr_worker, &ictx));
      TEST_CHECK(wait_flag_true(&ictx.ready, 1000u));

      atomic_store(&go, true);
      os_can_family_reset();
      TEST_CHECK(test_thread_join(t_isr));
      TEST_CHECK(test_thread_join(t_wait));
    }

  /* (5) R4-A2-P1-5: INPUT submit_event / submit_touch_frame /
   * cancel_all_touches vs os_input_family_reset
   */
  for (round = 0u; round < 18u; round++)
    {
      os_input_dev dev_store;
      _Alignas(8) os_input_event ring[8];
      os_input_family_config_t fcfg;
      os_device_desc desc;
      s6_input_hw mock;
      os_input h = OS_INPUT_INVALID;
      r5_input_read_ctx rctx;
      r5_isr_race_ctx ictx;
      atomic_bool go;
      test_thread_t t_rd;
      test_thread_t t_isr;

      os_input_family_reset();
      memset(&dev_store, 0, sizeof(dev_store));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&mock, 0, sizeof(mock));
      s6_tracker_reset(&mock.tr);
      fcfg.event_ring = (uint8_t *)ring;
      fcfg.event_ring_bytes = (uint32_t)sizeof(ring);
      fcfg.max_contacts = 2u;
      fcfg.raw_width = 100u;
      fcfg.raw_height = 100u;
      mock.base.ops = &g_s6_input_ops;
      mock.base.info.caps = OS_INPUT_CAP_KEY | OS_INPUT_CAP_TOUCH |
                            OS_INPUT_CAP_SLEEP;
      mock.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY) |
                             OS_INPUT_KIND_BIT(OS_INPUT_KIND_TOUCH);

      desc = make_dev_desc("input_r5", OS_FAMILY_INPUT, &dev_store, &fcfg);
      TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);
      TEST_CHECK(os_input_open_device(&desc, &h).code == OS_OK);

      /* For cancel_all_touches rounds, pre-seed one active contact and flush
       * the ring so os_input_read() blocks on rx_sem waiting for the cancel.
       */
      if ((round % 3u) == 2u)
        {
          os_input_raw_touch_frame tf;
          memset(&tf, 0, sizeof(tf));
          tf.count = 1u;
          tf.points[0].slot_id = 0u;
          tf.points[0].raw_x = 15u;
          tf.points[0].raw_y = 25u;
          tf.points[0].pressure = 80u;
          os_input_backend_submit_touch_frame(&dev_store, &tf);
          TEST_CHECK(os_input_flush(h).code == OS_OK);
        }

      memset(&rctx, 0, sizeof(rctx));
      rctx.h = h;
      TEST_CHECK(test_thread_start(&t_rd, r5_input_read_worker, &rctx));
      TEST_CHECK(wait_flag_true(&rctx.started, 1000u));
      test_sleep_ms(1u);

      atomic_store(&go, false);
      memset(&ictx, 0, sizeof(ictx));
      ictx.go = &go;
      ictx.target = &dev_store;
      ictx.variant = round;
      TEST_CHECK(test_thread_start(&t_isr, r5_input_isr_worker, &ictx));
      TEST_CHECK(wait_flag_true(&ictx.ready, 1000u));

      atomic_store(&go, true);
      os_input_family_reset();
      TEST_CHECK(test_thread_join(t_isr));
      TEST_CHECK(test_thread_join(t_rd));
    }

  return 0;
}

/* --- R4-A1-F2: set_listener(NULL) during close() -> immediate reopen OS_OK --- */

static int r5_run_reopen_after_null_drain(enum r4_listener_fam fam,
                                          const os_device_desc *desc,
                                          uint32_t handle_v,
                                          void *fire_target,
                                          r4_cb_barrier *bar)
{
  r4_fire_ctx fctx;
  r4_teardown_ctx td;
  r4_detach_ctx det;
  test_thread_t t_fire;
  test_thread_t t_td;
  test_thread_t t_det;
  os_result open_res = os_core_res(OS_INVALID_ARGUMENT);
  os_result close2_res = os_core_res(OS_INVALID_ARGUMENT);

  fctx.fam = fam;
  fctx.target = fire_target;
  TEST_CHECK(test_thread_start(&t_fire, r4_fire_worker, &fctx));
  TEST_CHECK(wait_flag_true(&bar->in_cb, 1000u));

  memset(&td, 0, sizeof(td));
  td.fam = fam;
  td.handle_v = handle_v;
  td.do_reset = false;
  td.close_dl = OS_DEADLINE_MS(2000);
  td.bar = bar;
  TEST_CHECK(test_thread_start(&t_td, r4_teardown_worker, &td));
  TEST_CHECK(wait_flag_true(&td.started, 1000u));
  test_sleep_ms(6u);

  memset(&det, 0, sizeof(det));
  det.fam = fam;
  det.handle_v = handle_v;
  det.bar = bar;
  TEST_CHECK(test_thread_start(&t_det, r4_detach_worker, &det));
  TEST_CHECK(wait_flag_true(&det.started, 1000u));
  test_sleep_ms(8u);

  TEST_CHECK(!atomic_load(&det.done));
  TEST_CHECK(!atomic_load(&td.done));

  atomic_store(&bar->release_cb, true);
  TEST_CHECK(test_thread_join(t_td));
  TEST_CHECK(td.res.code == OS_OK);

  /* Immediately reopen BEFORE joining t_det (R4-A1-F2): drain_inflight is
   * decoupled from session.active_ops so open_device() MUST return OS_OK,
   * never spurious OS_BUSY!
   */
  switch (fam)
    {
      case R4_FAM_TIMER:
        {
          os_timer h2 = OS_TIMER_INVALID;
          open_res = os_timer_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_timer_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_GPIO:
        {
          os_gpio h2 = OS_GPIO_INVALID;
          open_res = os_gpio_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_gpio_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_DAC:
        {
          os_dac h2 = OS_DAC_INVALID;
          open_res = os_dac_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_dac_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_ETH:
        {
          os_eth h2 = OS_ETH_INVALID;
          open_res = os_eth_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_eth_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_CAN:
        {
          os_can h2 = OS_CAN_INVALID;
          open_res = os_can_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_can_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_ADC_STREAM:
        {
          os_adc_stream h2 = OS_ADC_STREAM_INVALID;
          open_res = os_adc_stream_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_adc_stream_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_DISPLAY:
        {
          os_display h2 = OS_DISPLAY_INVALID;
          open_res = os_display_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_display_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_INPUT:
        {
          os_input h2 = OS_INPUT_INVALID;
          open_res = os_input_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_input_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
      case R4_FAM_WDT:
        {
          os_wdt h2 = OS_WDT_INVALID;
          open_res = os_wdt_open_device(desc, &h2);
          if (open_res.code == OS_OK)
            {
              close2_res = os_wdt_close(h2, OS_DEADLINE_MS(200));
            }
        }
        break;
    }

  TEST_CHECK(test_thread_join(t_fire));
  TEST_CHECK(test_thread_join(t_det));
  TEST_CHECK(open_res.code == OS_OK);
  TEST_CHECK(close2_res.code == OS_OK);
  TEST_CHECK(atomic_load(&bar->cb_exited));
  TEST_CHECK(!atomic_load(&det.done_before_cb_exit));
  TEST_CHECK(!atomic_load(&td.done_before_cb_exit));
  return 0;
}

static int test_r5_set_listener_null_reopen_no_spurious_busy(void)
{
  uint32_t iter;

  TEST_CHECK(setup_shared_dma_topology() == 0);

  for (iter = 0u; iter < 3u; iter++)
    {
      /* 1/9: TIMER */
      {
        os_timer_dev dev_store;
        os_timer_family_config_t fcfg;
        os_device_desc desc;
        s1_timer_mock mock;
        os_timer h = OS_TIMER_INVALID;
        r4_timer_lctx lctx;

        os_timer_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        fcfg.mode = OS_TIMER_MODE_PERIODIC;
        fcfg.initial_period_ns = 1000000u;
        mock.base.ops = &g_s1_timer_ops;
        mock.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
        mock.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
        mock.base.info.timer_clk_hz = 1000000u;
        mock.base.info.tick_hz = 1000000u;
        mock.base.info.counter_bits = 32u;
        mock.base.info.trgo = OS_TIMER_TRGO_NONE;

        desc = make_dev_desc("tim_r5", OS_FAMILY_TIMER, &dev_store, &fcfg);
        TEST_CHECK(os_timer_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_timer_open_device(&desc, &h).code == OS_OK);
        TEST_CHECK(os_timer_start(h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_timer_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_timer_set_listener(h, &lctx.l, OS_TIMER_EV_EXPIRE).code ==
                   OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_TIMER, &desc, h.v,
                                                  &mock.base, &lctx.bar) == 0);
        os_timer_family_reset();
      }

      /* 2/9: GPIO */
      {
        os_gpio_dev dev_store;
        os_gpio_family_config_t fcfg;
        os_device_desc desc;
        s8_gpio_slow_mock mock;
        os_gpio_dev *gdev;
        os_gpio h = OS_GPIO_INVALID;
        r4_gpio_lctx lctx;

        os_gpio_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        fcfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
        fcfg.initial_direction = OS_GPIO_DIR_INPUT;
        fcfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
        fcfg.initial_pull = OS_GPIO_PULL_NONE;
        fcfg.initial_level = OS_GPIO_INACTIVE;
        mock.base.ops = &g_s8_gpio_ops;

        desc = make_dev_desc("gpio_r5_re", OS_FAMILY_GPIO, &dev_store, &fcfg);
        gdev = (os_gpio_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(gdev != NULL);
        TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_edge = r4_gpio_on_edge;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_gpio_set_listener(h, &lctx.l,
                                        OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_GPIO, &desc, h.v,
                                                  gdev, &lctx.bar) == 0);
        os_gpio_family_reset();
      }

      /* 3/9: DAC */
      {
        os_dac_dev dev_store;
        os_dac_family_config_t fcfg;
        os_device_desc desc;
        s3_dac_mock mock;
        os_dac_dev *ddev;
        os_dac h = OS_DAC_INVALID;
        r4_dac_lctx lctx;

        os_dac_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        fcfg.full_scale_code = 4095u;
        fcfg.vref_mv = 3300u;
        fcfg.stream_sample_hz = 10000u;
        fcfg.max_stream_samples = 256u;
        fcfg.caps = OS_DAC_CAP_DMA_STREAM;
        fcfg.resolution_bits = 12u;
        fcfg.channel_count = 1u;
        fcfg.stream_channel_mask = 1u;
        fcfg.dma_master_id = TEST_MASTER_DAC;
        mock.base.ops = &g_s3_dac_ops;

        desc = make_dev_desc("dac_r5", OS_FAMILY_DAC, &dev_store, &fcfg);
        ddev = (os_dac_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(ddev != NULL);
        TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_dac_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_dac_stream_set_listener(h, &lctx.l,
                                              OS_DAC_EV_HALF_COMPLETE).code ==
                   OS_OK);
        TEST_CHECK(setup_shared_dma_topology() == 0);
        TEST_CHECK(os_dac_stream_start_u16(
                     h, 0u, (const uint16_t *)(uintptr_t)g_test_dma_arena,
                     16u, OS_DAC_STREAM_CIRCULAR).code == OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_DAC, &desc, h.v,
                                                  ddev, &lctx.bar) == 0);
        os_dac_family_reset();
      }

      /* 4/9: ETH */
      {
        os_eth_dev dev_store;
        os_eth_family_config_t fcfg;
        os_device_desc desc;
        r3_eth_mock mock;
        os_phy_backend phy;
        os_phy_info pinfo;
        os_eth_dev *edev;
        os_eth h = OS_ETH_INVALID;
        r4_eth_lctx lctx;

        os_eth_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        memset(&phy, 0, sizeof(phy));
        memset(&pinfo, 0, sizeof(pinfo));
        fcfg.netif_prefix = "eth";
        fcfg.tx_desc_count = 4u;
        fcfg.rx_desc_count = 4u;
        mock.base.ops = &g_r3_eth_ops;
        phy.ops = &g_s6_phy_ops;
        pinfo.phy_addr = 1u;
        pinfo.phy_id = 0x12345678u;
        pinfo.poll_interval_ms = 100u;

        desc = make_dev_desc("eth_r5", OS_FAMILY_ETH, &dev_store, &fcfg);
        edev = (os_eth_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(edev != NULL);
        TEST_CHECK(os_eth_attach_phy(edev, &phy, &pinfo).code == OS_OK);
        TEST_CHECK(os_netdev_bridge_host_ifup(&edev->bridge) == 0);
        TEST_CHECK(os_eth_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_eth_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_eth_set_listener(h, &lctx.l, OS_ETH_EV_LINK_UP).code ==
                   OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_ETH, &desc, h.v,
                                                  edev, &lctx.bar) == 0);
        os_eth_family_reset();
      }

      /* 5/9: CAN */
      {
        os_can_dev dev_store;
        os_can_family_config_t fcfg;
        os_device_desc desc;
        s1_can_mock mock;
        os_can h = OS_CAN_INVALID;
        r4_can_lctx lctx;

        os_can_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        fcfg.nominal_bps = 500000u;
        fcfg.rx_ring_buf = mock.rx_ring;
        fcfg.sw_rx_ring_frames = 8u;
        fcfg.max_payload_bytes = 8u;
        fcfg.initial_mode = OS_CAN_MODE_NORMAL;
        mock.base.ops = &g_s1_can_ops;

        desc = make_dev_desc("can_r5_re", OS_FAMILY_CAN, &dev_store, &fcfg);
        mock.dev = (os_can_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(mock.dev != NULL);
        TEST_CHECK(os_can_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_can_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_can_set_listener(h, &lctx.l,
                                       OS_CAN_EV_ERROR_WARNING).code == OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_CAN, &desc, h.v,
                                                  mock.dev, &lctx.bar) == 0);
        os_can_family_reset();
      }

      /* 6/9: ADC_STREAM */
      {
        os_adc_stream_dev dev_store;
        os_adc_stream_family_config_t fcfg;
        os_device_desc desc;
        s5_adcs_mock mock;
        os_adc_stream_dev *adev;
        os_adc_stream h = OS_ADC_STREAM_INVALID;
        r4_adcs_lctx lctx;

        os_adc_stream_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        spin_lock_init(&mock.lock);
        fcfg.resolution_bits = 12u;
        fcfg.channel_count = 2u;
        fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
        fcfg.full_scale_code = 4095u;
        fcfg.vref_uv = 3300000u;
        fcfg.actual_sample_hz = 10000u;
        fcfg.ring_frames = 64u;
        fcfg.dma_master_id = 1u;
        TEST_CHECK(setup_shared_dma_topology() == 0);
        mock.base.ops = &g_s5_adcs_ops;

        desc = make_dev_desc("adcs_r5_re", OS_FAMILY_ADC_STREAM, &dev_store,
                             &fcfg);
        adev = (os_adc_stream_register_device(&desc, &mock.base).code == OS_OK) ? mock.base.owner : NULL;
        TEST_CHECK(adev != NULL);
        TEST_CHECK(os_adc_stream_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_adcs_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_adc_stream_set_listener(h, &lctx.l,
                                              OS_ADC_STREAM_EV_ERROR).code ==
                   OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_ADC_STREAM, &desc, h.v,
                                                  adev, &lctx.bar) == 0);
        os_adc_stream_family_reset();
      }

      /* 7/9: DISPLAY */
      {
        os_display_dev dev_store;
        os_display_family_config_t fcfg;
        os_device_desc desc;
        s1_disp_mock mock;
        os_display h = OS_DISPLAY_INVALID;
        r4_disp_lctx lctx;

        os_display_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        init_s1_disp_mock(&mock, &fcfg);
        desc = make_dev_desc("disp_r5", OS_FAMILY_DISPLAY, &dev_store, &fcfg);
        TEST_CHECK(os_display_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_display_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_disp_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_display_set_listener(h, &lctx.l,
                                           OS_DISPLAY_EV_VSYNC).code == OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_DISPLAY, &desc, h.v,
                                                  &mock.base, &lctx.bar) == 0);
        os_display_family_reset();
      }

      /* 8/9: INPUT */
      {
        os_input_dev dev_store;
        _Alignas(8) os_input_event ring[8];
        os_input_family_config_t fcfg;
        os_device_desc desc;
        s6_input_hw mock;
        os_input h = OS_INPUT_INVALID;
        r4_input_lctx lctx;

        os_input_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        s6_tracker_reset(&mock.tr);
        fcfg.event_ring = (uint8_t *)ring;
        fcfg.event_ring_bytes = (uint32_t)sizeof(ring);
        mock.base.ops = &g_s6_input_ops;
        mock.base.info.caps = OS_INPUT_CAP_KEY | OS_INPUT_CAP_SLEEP;
        mock.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);

        desc = make_dev_desc("input_r5_re", OS_FAMILY_INPUT, &dev_store, &fcfg);
        TEST_CHECK(os_input_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_input_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_event = r4_input_on_ev;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_input_set_listener(h, &lctx.l, OS_INPUT_EV_DATA).code ==
                   OS_OK);
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_INPUT, &desc, h.v,
                                                  &dev_store, &lctx.bar) == 0);
        os_input_family_reset();
      }

      /* 9/9: WDT */
      {
        os_wdt_dev dev_store;
        os_wdt_family_config_t fcfg;
        os_device_desc desc;
        r3_wdt_mock mock;
        os_wdt h = OS_WDT_INVALID;
        r4_wdt_lctx lctx;

        os_wdt_backend_ops r5_wdt_ops = g_r3_wdt_ops;
        r5_wdt_ops.stop = NULL;
        os_wdt_family_reset();
        memset(&dev_store, 0, sizeof(dev_store));
        memset(&fcfg, 0, sizeof(fcfg));
        memset(&mock, 0, sizeof(mock));
        mock.base.ops = &r5_wdt_ops;
        mock.base.info.caps = OS_WDT_CAP_PRETIMEOUT_IRQ;
        mock.base.info.min_timeout_us = 1000u;
        mock.base.info.max_timeout_us = 10000000u;
        mock.base.info.clock_hz = 32000u;

        desc = make_dev_desc("wdt_r5", OS_FAMILY_WDT, &dev_store, &fcfg);
        TEST_CHECK(os_wdt_register_device(&desc, &mock.base).code == OS_OK);
        TEST_CHECK(os_wdt_open_device(&desc, &h).code == OS_OK);

        memset(&lctx, 0, sizeof(lctx));
        lctx.l.on_pretimeout = r4_wdt_on_pretimeout;
        r4_cb_barrier_init(&lctx.bar);
        TEST_CHECK(os_wdt_set_pretimeout_listener(h, &lctx.l).code == OS_OK);
        {
          os_wdt_config wstart;
          memset(&wstart, 0, sizeof(wstart));
          wstart.timeout_us = 100000u;
          wstart.pretimeout_us = 10000u;
          TEST_CHECK(os_wdt_start(h, &wstart).code == OS_OK);
        }
        TEST_CHECK(r5_run_reopen_after_null_drain(R4_FAM_WDT, &desc, h.v,
                                                  &mock.base, &lctx.bar) == 0);
        os_wdt_family_reset();
      }
    }

  return 0;
}

/* =========================================================================
 * Test Runner
 * =========================================================================
 */

int main(void)
{
  typedef struct test_case
  {
    const char *name;
    int       (*fn)(void);
  } test_case;

  static const test_case cases[] =
  {
    { "S2-BUG-01 timer stack waiter cancel",               test_s2_bug01_timer_stack_waiter_cancel },
    { "S2-BUG-02 can stack waiter cancel",                 test_s2_bug02_can_stack_waiter_cancel },
    { "S2-BUG-03 display stack waiter cancel",             test_s2_bug03_display_stack_waiter_cancel },
    { "S2-BUG-04 gfx2d stack waiter cancel",               test_s2_bug04_gfx2d_stack_waiter_cancel },
    { "S2-BUG-05 jpeg stack waiter cancel",                test_s2_bug05_jpeg_stack_waiter_cancel },
    { "S2-BUG-06 rtc stack waiter cancel",                 test_s2_bug06_rtc_stack_waiter_cancel },
    { "S2-BUG-07 crc stack waiter cancel",                 test_s2_bug07_crc_stack_waiter_cancel },
    { "S2-BUG-08 rng stack waiter cancel",                 test_s2_bug08_rng_stack_waiter_cancel },
    { "S2-BUG-09 display close cancel rollback",           test_s2_bug09_display_close_cancel_rollback },
    { "S2-BUG-10A+REGR-01 dac open/stream/reset",          test_s2_bug10a_regr01_dac_open_stream_close_reset_race },
    { "REGR-02 input open/close/reset race",               test_regr02_input_open_close_reset_race },
    { "S2-BUG-10B pwm open/close/reset race",              test_s2_bug10b_pwm_open_close_reset_race },
    { "S2-BUG-10B adc_stream open/close/reset race",       test_s2_bug10b_adc_stream_open_close_reset_race },
    { "S2-BUG-10B can open/close/reset race",              test_s2_bug10b_can_open_close_reset_race },
    { "REGR-03 adc open/close/reset race",                 test_regr03_adc_open_close_reset_race },
    { "REGR-03 gpio open/close/reset race",                test_regr03_gpio_open_close_reset_race },
    { "S2-BUG-11 all 16 families reset force",             test_s2_bug11_all_16_families_reset_force },
    { "S2-BUG-12 rtc add_watcher while closing",           test_s2_bug12_rtc_add_watcher_while_closing },
    { "A2-P0-2 display fb_in_use vs family_reset",         test_a2_p0_2_display_fb_in_use_vs_reset },
    { "A2-P0-3 rtc open/close vs family_reset",            test_a2_p0_3_rtc_open_close_vs_reset },
    { "A2-P1-1 close vs reset lock release order (7 fam)", test_a2_p1_1_close_vs_reset_lock_release_order },
    { "A2-P1-2 adc_stream & gpio close cancel vs reset",   test_a2_p1_2_adc_stream_gpio_close_cancel_vs_reset },
    { "A2-P1-3+P2-2 display open/reset & set_power/close", test_a2_p1_3_p2_2_display_open_reset_and_set_power_close },
    { "A2-P1-4+P1-5 eth open & bridge_ifup vs reset",      test_a2_p1_4_p1_5_eth_open_and_ifup_vs_reset },
    { "A2-P2-1 can polling cancel no busy-loop",           test_a2_p2_1_can_polling_cancel_no_busyloop },
    { "R3-P0-1+2 timer/wdt contended lock vs reset",       test_r3_timer_wdt_contended_lock_vs_reset },
    { "R3-P0-3 multisession open/close vs reset (4 fam)",  test_r3_multisession_open_vs_reset },
    { "R3-P0-4 display fb_in_use close/reopen/reregister", test_r3_display_fb_in_use_during_close_reopen_reregister },
    { "R3-P0-5 abort vs family_reset (4 fam)",             test_r3_abort_vs_family_reset },
    { "R3-P1-1 can close rollback vs family_reset",        test_r3_can_close_rollback_vs_reset },
    { "R3-P1-2 eth mdio & ifup vs family_reset",           test_r3_eth_mdio_and_ifup_vs_reset },
    { "R4-Bug2 rtc remove_watcher vs reset & concurrent",  test_r4_rtc_remove_watcher_vs_reset_and_concurrent },
    { "R4-Bug3 set_listener(NULL) drain vs close/reset",   test_r4_set_listener_null_drain_vs_close_reset },
    { "R4-Bug4+6 eth unregister order & attach_phy race",  test_r4_eth_reset_unregister_order_and_attach_phy },
    { "R4-Bug5+7 pwm force reset & display abort TOCTOU",  test_r4_pwm_force_reset_and_display_abort_toctou },
    { "R5-P1-1..5 backend ISR post vs family_reset (5 fam)", test_r5_backend_isr_post_vs_family_reset },
    { "R5-A1-F2 set_listener(NULL) reopen no BUSY (9 fam)",  test_r5_set_listener_null_reopen_no_spurious_busy }
  };
  size_t i;

  setvbuf(stdout, NULL, _IONBF, 0);

  for (i = 0u; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
      int rc;
      host_fault_inject_reset();
      rc = cases[i].fn();
      host_fault_inject_reset();
      if (rc != 0)
        {
          fprintf(stderr, "FAILED: %s\n", cases[i].name);
          return 1;
        }
      printf("PASS: %s\n", cases[i].name);
    }

  printf("ALL %u RED-TEAM CANCEL FAMILY TESTS PASSED\n",
         (unsigned int)(sizeof(cases) / sizeof(cases[0])));
  return 0;
}
