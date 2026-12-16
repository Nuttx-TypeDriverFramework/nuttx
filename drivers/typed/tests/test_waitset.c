/* Comprehensive Host Clang ASan test suite for os_waitset (WS-T01..WS-T11). */

#ifndef _WIN32
#  ifndef _POSIX_C_SOURCE
#    define _POSIX_C_SOURCE 200809L
#  endif
#endif

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <time.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/adc_stream.h>
#include <nuttx/typed/backend/adc_stream_storage.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/backend/can_storage.h>
#include <nuttx/typed/backend/dac.h>
#include <nuttx/typed/backend/dac_storage.h>
#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/backend/display_storage.h>
#include <nuttx/typed/backend/eth.h>
#include <nuttx/typed/backend/eth_storage.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/backend/input.h>
#include <nuttx/typed/backend/input_storage.h>
#include <nuttx/typed/backend/rtc.h>
#include <nuttx/typed/backend/rtc_storage.h>
#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/timer_storage.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/backend/usb_bulk_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/backend/usb_msc_storage.h>
#include <nuttx/typed/backend/usb_net_storage.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#include <nuttx/typed/backend/wdt.h>
#include <nuttx/typed/backend/wdt_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/waitset_adapters.h>

#include <drivers/typed/platform/platform_internal.h>
#include <drivers/typed/tests/host_netdev_bridge.h>
#include <drivers/typed/tests/host_runtime.h>
#include <drivers/typed/tests/host_wqueue.h>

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
  struct timespec ts;
  ts.tv_sec = (time_t)(ms / 1000u);
  ts.tv_nsec = (long)((ms % 1000u) * 1000000u);
  (void)nanosleep(&ts, NULL);
}
#endif

static bool wait_active_waiters(os_waitset *ws, uint32_t expected, uint32_t timeout_ms)
{
  uint64_t end = os_typed_now_ns() + (uint64_t)timeout_ms * UINT64_C(1000000);
  for (; ; )
    {
      os_waitset_state st;
      if (os_waitset_get_state(ws, &st).code == OS_OK &&
          st.active_waiters == expected)
        {
          return true;
        }
      if (os_typed_now_ns() >= end)
        {
          return false;
        }
      test_sleep_ms(1u);
    }
}

/* =========================================================================
 * WS-T01: ABI layout, magic double-check, boundaries & ISR context
 * =========================================================================
 */

_Static_assert(sizeof(os_waitset_event) == 24u, "event ABI");
_Static_assert(_Alignof(os_waitset_event) == 8u, "event align");
_Static_assert(sizeof(os_waitset_state) == 24u, "state ABI");
_Static_assert(sizeof(os_uart_state) == 48u, "uart state zero-growth");
_Static_assert(sizeof(os_can_state) == 64u, "can state zero-growth");
_Static_assert(sizeof(os_adc_stream_state) == 24u, "adc_stream state zero-growth");

static int test_ws_t01_abi_and_boundaries(void)
{
  os_waitset garbage_ws;
  os_waitset ws;
  os_waitset_entry e1;
  os_waitset_entry e2;
  os_waitset_event evs[4];
  os_waitset_state st;
  uint32_t cnt = 0xDEADBEEFu;
  os_result r;

  /* 1. Uninitialized non-zero stack garbage MUST be rejected pre-lock (no deadlock) */
  memset(&garbage_ws, 0xA5, sizeof(garbage_ws));
  memset(&e1, 0, sizeof(e1));
  TEST_CHECK(os_waitset_destroy(&garbage_ws).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_attach(&garbage_ws, &e1, OS_FAMILY_UART, 1u, 0u).code == OS_INVALID_ARGUMENT);
  cnt = 99u;
  TEST_CHECK(os_waitset_wait(&garbage_ws, evs, 4u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(cnt == 0u);
  TEST_CHECK(os_waitset_wake(&garbage_ws).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_abort(&garbage_ws).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_reset_abort(&garbage_ws).code == OS_INVALID_ARGUMENT);
  memset(&st, 0xCC, sizeof(st));
  TEST_CHECK(os_waitset_get_state(&garbage_ws, &st).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(st.bound_count == 0u && st.active_waiters == 0u && !st.aborted);

  /* 2. NULL arguments */
  TEST_CHECK(os_waitset_init(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_destroy(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_attach(NULL, &e1, OS_FAMILY_UART, 1u, 0u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_detach(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_signal(NULL, 1u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_rearm(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_wake(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_abort(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_reset_abort(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_get_state(NULL, &st).code == OS_INVALID_ARGUMENT);

  /* 3. Init & parameter validation */
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_get_state(&ws, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_attach(&ws, NULL, OS_FAMILY_UART, 1u, 0u).code == OS_INVALID_ARGUMENT);

  /* Reserved source_kind rejection: NONE(0), WAKE(0x100), 0x102..0x0FFF */
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_WAITSET_SOURCE_NONE, 1u, 0u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_WAITSET_SOURCE_WAKE, 1u, 0u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_attach(&ws, &e1, 0x102u, 1u, 0u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_attach(&ws, &e1, 0x0FFFu, 1u, 0u).code == OS_INVALID_ARGUMENT);
  /* Invalid flags */
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_FAMILY_UART, 1u, 1u << 1).code == OS_INVALID_ARGUMENT);

  /* Unattached entry detach/signal/rearm */
  TEST_CHECK(os_waitset_detach(&e1).code == OS_NOT_FOUND);
  TEST_CHECK(os_waitset_signal(&e1, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_signal(&e1, 1u).code == OS_NOT_FOUND);
  TEST_CHECK(os_waitset_rearm(&e1).code == OS_NOT_FOUND);

  /* Valid source kinds: family (1..0xFF), SIGNAL (0x101), CUSTOM (0x1000+) */
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_FAMILY_UART, 0x1111ULL, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_FAMILY_UART, 0x2222ULL, 0u).code == OS_ALREADY_EXISTS);
  memset(&e2, 0, sizeof(e2));
  TEST_CHECK(os_waitset_attach(&ws, &e2, OS_WAITSET_SOURCE_CUSTOM_MIN, 0x3333ULL, 0u).code == OS_OK);

  /* wait invalid args zero *out_count */
  cnt = 77u;
  TEST_CHECK(os_waitset_wait(&ws, NULL, 4u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(cnt == 0u);
  cnt = 77u;
  TEST_CHECK(os_waitset_wait(&ws, evs, 0u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(cnt == 0u);
  TEST_CHECK(os_waitset_wait(&ws, evs, 4u, NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  cnt = 77u;
  TEST_CHECK(os_waitset_wait(&ws, evs, 4u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(cnt == 0u);

  /* 4. ISR context checks: thread-only APIs fail with OS_INVALID_CONTEXT and
   * os_waitset_wait MUST NOT touch *out_count!
   */
  g_host_in_isr = true;
  TEST_CHECK(os_waitset_init(&garbage_ws).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_waitset_attach(&ws, &e2, OS_FAMILY_UART, 1u, 0u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_waitset_detach(&e1).code == OS_INVALID_CONTEXT);
  cnt = 0xCAFEBABEu;
  r = os_waitset_wait(&ws, evs, 4u, &cnt, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_CONTEXT && r.domain == OS_DOMAIN_CORE);
  TEST_CHECK(cnt == 0xCAFEBABEu);

  /* ISR-safe APIs succeed in ISR */
  TEST_CHECK(os_waitset_signal(&e1, 0x55u).code == OS_OK);
  TEST_CHECK(os_waitset_rearm(&e1).code == OS_OK);
  TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_abort(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_reset_abort(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_get_state(&ws, &st).code == OS_OK);
  TEST_CHECK(st.bound_count == 2u && st.ready_count == 1u && st.wake_pending);
  g_host_in_isr = false;

  /* Poison output buffer to verify every event record is zero-initialized */
  memset(evs, 0xFF, sizeof(evs));
  TEST_CHECK(os_waitset_wait(&ws, evs, 4u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].source_kind == OS_WAITSET_SOURCE_WAKE && evs[0].entry == NULL);
  TEST_CHECK(evs[1].source_kind == OS_FAMILY_UART && evs[1].entry == &e1 && evs[1].events == 0x55u);
#if UINTPTR_MAX == UINT32_MAX
  TEST_CHECK(evs[0]._entry_pad == 0u && evs[1]._entry_pad == 0u);
#endif

  TEST_CHECK(os_waitset_detach(&e1).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&e2).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);

  /* Destroyed magic rejected cleanly */
  TEST_CHECK(os_waitset_wake(&ws).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_INVALID_ARGUMENT);
  return 0;
}

/* =========================================================================
 * WS-T02: FIFO fairness & bitmask coalescing
 * =========================================================================
 */

static int test_ws_t02_fifo_and_coalescing(void)
{
  os_waitset ws;
  os_waitset_entry e1, e2, e3;
  os_waitset_event evs[2];
  uint32_t cnt = 0u;

  memset(&e1, 0, sizeof(e1));
  memset(&e2, 0, sizeof(e2));
  memset(&e3, 0, sizeof(e3));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_FAMILY_UART, 101u, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e2, OS_FAMILY_CAN, 102u, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e3, OS_FAMILY_TIMER, 103u, 0u).code == OS_OK);

  TEST_CHECK(os_waitset_signal(&e1, 0x01u).code == OS_OK);
  TEST_CHECK(os_waitset_signal(&e2, 0x02u).code == OS_OK);
  TEST_CHECK(os_waitset_signal(&e3, 0x04u).code == OS_OK);
  /* Coalesce new bit into E1 without disturbing FIFO order */
  TEST_CHECK(os_waitset_signal(&e1, 0x08u).code == OS_OK);

  TEST_CHECK(os_waitset_wait(&ws, evs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].user_key == 101u && evs[0].events == 0x09u && evs[0].entry == &e1);
  TEST_CHECK(evs[1].user_key == 102u && evs[1].events == 0x02u && evs[1].entry == &e2);

  TEST_CHECK(os_waitset_wait(&ws, evs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 1u);
  TEST_CHECK(evs[0].user_key == 103u && evs[0].events == 0x04u && evs[0].entry == &e3);

  TEST_CHECK(os_waitset_wait(&ws, evs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(cnt == 0u);

  TEST_CHECK(os_waitset_detach(&e1).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&e2).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&e3).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T03: OS_WAITSET_FLAG_ONESHOT & rearm zero-lost-edge race
 * =========================================================================
 */

typedef struct oneshot_waiter_arg
{
  os_waitset      *ws;
  os_waitset_event ev;
  uint32_t         cnt;
  os_result        res;
} oneshot_waiter_arg;

static test_thread_ret_t TEST_THREAD_CALL oneshot_waiter_fn(void *p)
{
  oneshot_waiter_arg *a = (oneshot_waiter_arg *)p;
  a->res = os_waitset_wait(a->ws, &a->ev, 1u, &a->cnt, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t03_oneshot_and_rearm(void)
{
  os_waitset ws;
  os_waitset_entry e;
  os_waitset_event ev;
  uint32_t cnt = 0u;
  oneshot_waiter_arg arg;
  test_thread_t th;

  memset(&e, 0, sizeof(e));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e, OS_FAMILY_UART, 777u,
                               OS_WAITSET_FLAG_ONESHOT).code == OS_OK);

  TEST_CHECK(os_waitset_signal(&e, 0x01u).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 1u && ev.events == 0x01u);

  /* Entry is now disarmed: spawn waiter thread and signal while disarmed */
  memset(&arg, 0, sizeof(arg));
  arg.ws = &ws;
  TEST_CHECK(test_thread_start(&th, oneshot_waiter_fn, &arg));
  TEST_CHECK(wait_active_waiters(&ws, 1u, 1000u));

  TEST_CHECK(os_waitset_signal(&e, 0x02u).code == OS_OK);
  TEST_CHECK(os_waitset_signal(&e, 0x04u).code == OS_OK);
  test_sleep_ms(10u);
  /* Waiter thread MUST still be blocked (disarmed entry must not be stolen!) */
  TEST_CHECK(wait_active_waiters(&ws, 1u, 50u));

  /* Rearm immediately enqueues coalesced pending_events (0x06) and wakes waiter */
  TEST_CHECK(os_waitset_rearm(&e).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(arg.res.code == OS_OK && arg.cnt == 1u);
  TEST_CHECK(arg.ev.user_key == 777u && arg.ev.events == 0x06u);

  /* Idempotent rearm when no pending events */
  TEST_CHECK(os_waitset_rearm(&e).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

  TEST_CHECK(os_waitset_detach(&e).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T04: wake_pending + ready_head priority, anti-starvation & sw signal
 * =========================================================================
 */

static int test_ws_t04_wake_priority_and_signal(void)
{
  os_waitset ws;
  os_waitset_entry hw1, hw2, sig;
  os_waitset_event ev;
  uint32_t cnt = 0u;
  uint32_t i;

  memset(&hw1, 0, sizeof(hw1));
  memset(&hw2, 0, sizeof(hw2));
  memset(&sig, 0, sizeof(sig));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &hw1, OS_FAMILY_TIMER, 1u, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &hw2, OS_FAMILY_GPIO, 2u, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_attach_signal(&ws, &sig, 3u, 0u).code == OS_OK);

  TEST_CHECK(os_waitset_signal(&hw1, 0x10u).code == OS_OK);
  TEST_CHECK(os_waitset_signal(&hw2, 0x20u).code == OS_OK);
  TEST_CHECK(os_waitset_user_signal(&sig, 0xCAFE0001u).code == OS_OK);
  TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);

  /* With max_events=1, WAKE MUST beat already-queued hw1/hw2/sig */
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 1u);
  TEST_CHECK(ev.source_kind == OS_WAITSET_SOURCE_WAKE);
  TEST_CHECK(ev.user_key == 0u);
  TEST_CHECK(ev.events == OS_WAITSET_EV_WAKE);
  TEST_CHECK(ev.entry == NULL);

  /* Remaining 3 items arrive in strict FIFO order */
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.source_kind == OS_FAMILY_TIMER && ev.user_key == 1u && ev.events == 0x10u);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.source_kind == OS_FAMILY_GPIO && ev.user_key == 2u && ev.events == 0x20u);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(ev.source_kind == OS_WAITSET_SOURCE_SIGNAL && ev.user_key == 3u && ev.events == 0xCAFE0001u);

  /* Anti-starvation loop: continuous hw1 signaling cannot starve wake() */
  for (i = 0u; i < 32u; i++)
    {
      TEST_CHECK(os_waitset_signal(&hw1, 1u).code == OS_OK);
      TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
      TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
      TEST_CHECK(ev.source_kind == OS_WAITSET_SOURCE_WAKE);
      TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
      TEST_CHECK(ev.source_kind == OS_FAMILY_TIMER);
    }

  TEST_CHECK(os_waitset_detach(&hw1).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&hw2).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&sig).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T05: Baton-Pass Relay (multi-waiter max_events = 1, zero stranded events)
 * =========================================================================
 */

typedef struct relay_waiter_arg
{
  os_waitset      *ws;
  os_waitset_event ev;
  uint32_t         cnt;
  os_result        res;
} relay_waiter_arg;

static test_thread_ret_t TEST_THREAD_CALL relay_waiter_fn(void *p)
{
  relay_waiter_arg *a = (relay_waiter_arg *)p;
  a->res = os_waitset_wait(a->ws, &a->ev, 1u, &a->cnt, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t05_baton_pass_relay(void)
{
  os_waitset ws;
  os_waitset_entry e1, e2;
  uint32_t round;

  memset(&e1, 0, sizeof(e1));
  memset(&e2, 0, sizeof(e2));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_FAMILY_UART, 11u, 0u).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e2, OS_FAMILY_CAN, 22u, 0u).code == OS_OK);

  /* Case A: 2 sleeping waiters, burst of 2 ready entries (or 1 entry + 1 wake) */
  for (round = 0u; round < 60u; round++)
    {
      relay_waiter_arg a1, a2;
      test_thread_t t1, t2;

      memset(&a1, 0, sizeof(a1));
      memset(&a2, 0, sizeof(a2));
      a1.ws = &ws;
      a2.ws = &ws;

      TEST_CHECK(test_thread_start(&t1, relay_waiter_fn, &a1));
      TEST_CHECK(test_thread_start(&t2, relay_waiter_fn, &a2));
      TEST_CHECK(wait_active_waiters(&ws, 2u, 1000u));

      if ((round & 1u) == 0u)
        {
          TEST_CHECK(os_waitset_signal(&e1, 1u).code == OS_OK);
          TEST_CHECK(os_waitset_signal(&e2, 2u).code == OS_OK);
        }
      else
        {
          TEST_CHECK(os_waitset_signal(&e1, 1u).code == OS_OK);
          TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
        }

      TEST_CHECK(test_thread_join(t1));
      TEST_CHECK(test_thread_join(t2));
      TEST_CHECK(a1.res.code == OS_OK && a1.cnt == 1u);
      TEST_CHECK(a2.res.code == OS_OK && a2.cnt == 1u);
      TEST_CHECK(a1.ev.source_kind != a2.ev.source_kind);
    }

  /* Case B: Fast-path relay while a waiter is blocked (back-to-back events) */
  {
    relay_waiter_arg a;
    test_thread_t t;
    os_waitset_event ev;
    uint32_t cnt = 0u;

    memset(&a, 0, sizeof(a));
    a.ws = &ws;
    TEST_CHECK(test_thread_start(&t, relay_waiter_fn, &a));
    TEST_CHECK(wait_active_waiters(&ws, 1u, 1000u));

    /* Queue 2 events: first wakes thread t, second stays queued; calling fast-path
     * wait on main thread leaves 1 event or relays cleanly -> total 2 harvested!
     */
    TEST_CHECK(os_waitset_signal(&e1, 0xA1u).code == OS_OK);
    TEST_CHECK(os_waitset_signal(&e2, 0xB2u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_MS(1000u)).code == OS_OK);
    TEST_CHECK(test_thread_join(t));
    TEST_CHECK(cnt == 1u && a.res.code == OS_OK && a.cnt == 1u);
    TEST_CHECK((ev.user_key == 11u && a.ev.user_key == 22u) ||
               (ev.user_key == 22u && a.ev.user_key == 11u));
  }

  TEST_CHECK(os_waitset_detach(&e1).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&e2).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T06: abort() + reset_abort() & concurrent wakeup race
 * =========================================================================
 */

typedef struct abort_race_ctx
{
  os_waitset      *ws;
  os_waitset_entry *e;
  atomic_bool      stop;
  atomic_uint      ok_count;
  atomic_uint      cancel_count;
  atomic_uint      timeout_count;
  atomic_uint      bad_count;
} abort_race_ctx;

static test_thread_ret_t TEST_THREAD_CALL abort_waiter_fn(void *p)
{
  abort_race_ctx *ctx = (abort_race_ctx *)p;
  while (!atomic_load(&ctx->stop))
    {
      os_waitset_event evs[2];
      uint32_t cnt = 123u;
      os_result r = os_waitset_wait(ctx->ws, evs, 2u, &cnt, OS_DEADLINE_MS(2u));
      if (r.code == OS_OK)
        {
          if (cnt == 0u)
            {
              atomic_fetch_add(&ctx->bad_count, 1u);
            }
          atomic_fetch_add(&ctx->ok_count, 1u);
        }
      else if (r.code == OS_CANCELLED)
        {
          if (cnt != 0u)
            {
              atomic_fetch_add(&ctx->bad_count, 1u);
            }
          atomic_fetch_add(&ctx->cancel_count, 1u);
        }
      else if (r.code == OS_TIMEOUT)
        {
          if (cnt != 0u)
            {
              atomic_fetch_add(&ctx->bad_count, 1u);
            }
          atomic_fetch_add(&ctx->timeout_count, 1u);
        }
      else
        {
          atomic_fetch_add(&ctx->bad_count, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL abort_toggler_fn(void *p)
{
  abort_race_ctx *ctx = (abort_race_ctx *)p;
  uint32_t i;
  for (i = 0u; i < 600u; i++)
    {
      (void)os_waitset_signal(ctx->e, 1u);
      (void)os_waitset_abort(ctx->ws);
      (void)os_waitset_reset_abort(ctx->ws);
      if ((i & 7u) == 0u)
        {
          os_typed_sleep_us(200u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t06_abort_reset_race(void)
{
  os_waitset ws;
  os_waitset_entry e;
  os_waitset_event evs[2];
  uint32_t cnt = 0u;
  relay_waiter_arg wargs[4];
  test_thread_t wth[4];
  uint32_t i;

  memset(&e, 0, sizeof(e));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e, OS_FAMILY_UART, 606u, 0u).code == OS_OK);

  /* 1. 4 concurrent sleeping waiters woken by single abort() */
  for (i = 0u; i < 4u; i++)
    {
      memset(&wargs[i], 0, sizeof(wargs[i]));
      wargs[i].ws = &ws;
      TEST_CHECK(test_thread_start(&wth[i], relay_waiter_fn, &wargs[i]));
    }
  TEST_CHECK(wait_active_waiters(&ws, 4u, 1000u));
  TEST_CHECK(os_waitset_abort(&ws).code == OS_OK);
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(test_thread_join(wth[i]));
      TEST_CHECK(wargs[i].res.code == OS_CANCELLED && wargs[i].cnt == 0u);
    }

  /* 2. Latched abort MUST NOT consume ready_head or wake_pending */
  TEST_CHECK(os_waitset_signal(&e, 0xABu).code == OS_OK);
  TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
  cnt = 99u;
  TEST_CHECK(os_waitset_wait(&ws, evs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_CANCELLED);
  TEST_CHECK(cnt == 0u);

  TEST_CHECK(os_waitset_reset_abort(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, evs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].source_kind == OS_WAITSET_SOURCE_WAKE);
  TEST_CHECK(evs[1].source_kind == OS_FAMILY_UART && evs[1].events == 0xABu);

  /* 3. High-frequency concurrent abort/reset_abort/signal/wait race */
  {
    abort_race_ctx ctx;
    test_thread_t togglers[2];
    test_thread_t waiters[4];

    memset(&ctx, 0, sizeof(ctx));
    ctx.ws = &ws;
    ctx.e = &e;
    atomic_store(&ctx.stop, false);

    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(test_thread_start(&waiters[i], abort_waiter_fn, &ctx));
      }
    for (i = 0u; i < 2u; i++)
      {
        TEST_CHECK(test_thread_start(&togglers[i], abort_toggler_fn, &ctx));
      }
    for (i = 0u; i < 2u; i++)
      {
        TEST_CHECK(test_thread_join(togglers[i]));
      }
    atomic_store(&ctx.stop, true);
    TEST_CHECK(os_waitset_abort(&ws).code == OS_OK);
    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(test_thread_join(waiters[i]));
      }

    TEST_CHECK(atomic_load(&ctx.bad_count) == 0u);
    TEST_CHECK(atomic_load(&ctx.cancel_count) > 0u);
  }

  TEST_CHECK(os_waitset_reset_abort(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_detach(&e).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T07: Concurrent detach() vs signal() / rearm() & duplicate detach()
 * =========================================================================
 */

typedef struct detach_race_ctx
{
  os_waitset_entry *e;
  atomic_bool       stop;
  atomic_uint       bad_count;
} detach_race_ctx;

static test_thread_ret_t TEST_THREAD_CALL detach_producer_fn(void *p)
{
  detach_race_ctx *ctx = (detach_race_ctx *)p;
  while (!atomic_load(&ctx->stop))
    {
      os_result r1 = os_waitset_signal(ctx->e, 1u);
      os_result r2 = os_waitset_rearm(ctx->e);
      if ((r1.code != OS_OK && r1.code != OS_NOT_FOUND) ||
          (r2.code != OS_OK && r2.code != OS_NOT_FOUND))
        {
          atomic_fetch_add(&ctx->bad_count, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t07_detach_vs_signal_race(void)
{
  os_waitset ws;
  os_waitset_entry e;
  detach_race_ctx ctx;
  test_thread_t prod[2];
  uint32_t i;

  memset(&e, 0, sizeof(e));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  ctx.e = &e;
  atomic_store(&ctx.stop, false);
  atomic_store(&ctx.bad_count, 0u);

  for (i = 0u; i < 2u; i++)
    {
      TEST_CHECK(test_thread_start(&prod[i], detach_producer_fn, &ctx));
    }

  for (i = 0u; i < 1500u; i++)
    {
      os_waitset_state st;
      TEST_CHECK(os_waitset_attach(&ws, &e, OS_FAMILY_UART, i,
                                   OS_WAITSET_FLAG_ONESHOT).code == OS_OK);
      if ((i & 31u) == 0u)
        {
          os_typed_sleep_us(50u);
        }
      TEST_CHECK(os_waitset_detach(&e).code == OS_OK);
      /* Duplicate detach MUST return OS_NOT_FOUND and never underflow bound_count */
      TEST_CHECK(os_waitset_detach(&e).code == OS_NOT_FOUND);
      TEST_CHECK(os_waitset_get_state(&ws, &st).code == OS_OK);
      TEST_CHECK(st.bound_count == 0u && st.ready_count == 0u);
    }

  atomic_store(&ctx.stop, true);
  for (i = 0u; i < 2u; i++)
    {
      TEST_CHECK(test_thread_join(prod[i]));
    }

  TEST_CHECK(atomic_load(&ctx.bad_count) == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T07b: Concurrent dual-attach (ws1 vs ws2) CAS mutual exclusion &
 *          rapid detach/reattach field-clearing release-order ASan test
 * =========================================================================
 */

typedef struct dual_attach_race_ctx
{
  os_waitset       *ws[2];
  os_waitset_entry *entry;
  atomic_uint       round;
  atomic_uint       done_count;
  atomic_bool       stop;
  os_result         res[2];
} dual_attach_race_ctx;

typedef struct dual_attach_worker_arg
{
  dual_attach_race_ctx *ctx;
  uint32_t              idx;
  uint64_t              key;
} dual_attach_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL dual_attach_worker_fn(void *p)
{
  dual_attach_worker_arg *a = (dual_attach_worker_arg *)p;
  dual_attach_race_ctx *ctx = a->ctx;
  uint32_t seen = 0u;

  for (; ; )
    {
      uint32_t cur;
      while ((cur = atomic_load(&ctx->round)) == seen)
        {
          if (atomic_load(&ctx->stop))
            {
              return TEST_THREAD_RET_ZERO;
            }
        }
      seen = cur;
      ctx->res[a->idx] = os_waitset_attach(ctx->ws[a->idx], ctx->entry,
                                           OS_WAITSET_SOURCE_SIGNAL,
                                           a->key, OS_WAITSET_FLAG_NONE);
      atomic_fetch_add(&ctx->done_count, 1u);
    }
}

typedef struct churn_reattach_ctx
{
  os_waitset       *ws[2];
  os_waitset_entry *entry;
  atomic_bool       stop;
  atomic_uint       bad_count;
} churn_reattach_ctx;

typedef struct churn_worker_arg
{
  churn_reattach_ctx *ctx;
  uint32_t            idx;
  uint64_t            key;
  uint32_t            ev_bit;
} churn_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL churn_attach_detach_fn(void *p)
{
  churn_worker_arg *a = (churn_worker_arg *)p;
  uint32_t i;

  for (i = 0u; i < 2000u; i++)
    {
      os_result r = os_waitset_attach(a->ctx->ws[a->idx], a->ctx->entry,
                                      OS_WAITSET_SOURCE_SIGNAL, a->key,
                                      OS_WAITSET_FLAG_NONE);
      if (r.code == OS_OK)
        {
          os_result sr = os_waitset_signal(a->ctx->entry, a->ev_bit);
          if (sr.code != OS_OK && sr.code != OS_NOT_FOUND)
            {
              atomic_fetch_add(&a->ctx->bad_count, 1u);
            }
          (void)os_waitset_detach(a->ctx->entry);
        }
      else if (r.code != OS_ALREADY_EXISTS)
        {
          atomic_fetch_add(&a->ctx->bad_count, 1u);
        }

      /* Drain our own waitset & verify zero corrupted/zeroed entry fields */
      {
        os_waitset_event ev;
        uint32_t cnt = 0u;
        while (os_waitset_wait(a->ctx->ws[a->idx], &ev, 1u, &cnt,
                               OS_DEADLINE_IMMEDIATE).code == OS_OK)
          {
            if (cnt != 1u ||
                ev.user_key != a->key ||
                ev.source_kind != (uint32_t)OS_WAITSET_SOURCE_SIGNAL ||
                ev.entry != a->ctx->entry)
              {
                atomic_fetch_add(&a->ctx->bad_count, 1u);
              }
          }
      }
    }

  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL churn_signaler_fn(void *p)
{
  churn_reattach_ctx *ctx = (churn_reattach_ctx *)p;
  while (!atomic_load(&ctx->stop))
    {
      os_result r = os_waitset_signal(ctx->entry, 1u << 2);
      if (r.code != OS_OK && r.code != OS_NOT_FOUND)
        {
          atomic_fetch_add(&ctx->bad_count, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t07b_dual_attach_cas_and_detach_release_order(void)
{
  os_waitset ws1;
  os_waitset ws2;
  os_waitset_entry e;
  os_waitset_state st1;
  os_waitset_state st2;
  uint32_t i;

  memset(&e, 0, sizeof(e));
  TEST_CHECK(os_waitset_init(&ws1).code == OS_OK);
  TEST_CHECK(os_waitset_init(&ws2).code == OS_OK);

  /* Phase 1: 1,500 synchronized dual-attach races (ws1 vs ws2 on same entry) */
  {
    dual_attach_race_ctx ctx;
    dual_attach_worker_arg w0;
    dual_attach_worker_arg w1;
    test_thread_t th0;
    test_thread_t th1;
    uint32_t wins0 = 0u;
    uint32_t wins1 = 0u;

    memset(&ctx, 0, sizeof(ctx));
    ctx.ws[0] = &ws1;
    ctx.ws[1] = &ws2;
    ctx.entry = &e;
    atomic_store(&ctx.round, 0u);
    atomic_store(&ctx.done_count, 0u);
    atomic_store(&ctx.stop, false);

    w0.ctx = &ctx;
    w0.idx = 0u;
    w0.key = UINT64_C(0x11111111);
    w1.ctx = &ctx;
    w1.idx = 1u;
    w1.key = UINT64_C(0x22222222);

    TEST_CHECK(test_thread_start(&th0, dual_attach_worker_fn, &w0));
    TEST_CHECK(test_thread_start(&th1, dual_attach_worker_fn, &w1));

    for (i = 1u; i <= 1500u; i++)
      {
        os_waitset_event ev;
        uint32_t cnt = 0u;
        uint32_t winner;

        atomic_store(&ctx.done_count, 0u);
        atomic_store(&ctx.round, i);
        while (atomic_load(&ctx.done_count) < 2u)
          {
          }

        /* Strictly one CAS winner (OS_OK), one loser (OS_ALREADY_EXISTS) */
        TEST_CHECK((ctx.res[0].code == OS_OK &&
                    ctx.res[1].code == OS_ALREADY_EXISTS) ||
                   (ctx.res[1].code == OS_OK &&
                    ctx.res[0].code == OS_ALREADY_EXISTS));
        winner = (ctx.res[0].code == OS_OK) ? 0u : 1u;
        if (winner == 0u)
          {
            wins0++;
          }
        else
          {
            wins1++;
          }

        TEST_CHECK(os_waitset_get_state(&ws1, &st1).code == OS_OK);
        TEST_CHECK(os_waitset_get_state(&ws2, &st2).code == OS_OK);
        TEST_CHECK(st1.bound_count == (winner == 0u ? 1u : 0u));
        TEST_CHECK(st2.bound_count == (winner == 1u ? 1u : 0u));

        /* Signal entry and verify winner's metadata is intact (zero corruption) */
        TEST_CHECK(os_waitset_signal(&e, 0x5Au).code == OS_OK);
        TEST_CHECK(os_waitset_wait(ctx.ws[winner], &ev, 1u, &cnt,
                                   OS_DEADLINE_IMMEDIATE).code == OS_OK);
        TEST_CHECK(cnt == 1u &&
                   ev.user_key == (winner == 0u ? w0.key : w1.key) &&
                   ev.source_kind == (uint32_t)OS_WAITSET_SOURCE_SIGNAL &&
                   ev.events == 0x5Au &&
                   ev.entry == &e);

        TEST_CHECK(os_waitset_detach(&e).code == OS_OK);
        TEST_CHECK(os_waitset_get_state(&ws1, &st1).code == OS_OK);
        TEST_CHECK(os_waitset_get_state(&ws2, &st2).code == OS_OK);
        TEST_CHECK(st1.bound_count == 0u && st2.bound_count == 0u);
      }

    atomic_store(&ctx.stop, true);
    TEST_CHECK(test_thread_join(th0));
    TEST_CHECK(test_thread_join(th1));
    TEST_CHECK(wins0 + wins1 == 1500u);
  }

  /* Phase 2: Rapid concurrent detach/reattach across ws1 & ws2 + signaler */
  {
    churn_reattach_ctx cctx;
    churn_worker_arg ca0;
    churn_worker_arg ca1;
    test_thread_t th0;
    test_thread_t th1;
    test_thread_t ths;

    memset(&cctx, 0, sizeof(cctx));
    cctx.ws[0] = &ws1;
    cctx.ws[1] = &ws2;
    cctx.entry = &e;
    atomic_store(&cctx.stop, false);
    atomic_store(&cctx.bad_count, 0u);

    ca0.ctx = &cctx;
    ca0.idx = 0u;
    ca0.key = UINT64_C(0xAAAA0001);
    ca0.ev_bit = 1u << 0;
    ca1.ctx = &cctx;
    ca1.idx = 1u;
    ca1.key = UINT64_C(0xBBBB0002);
    ca1.ev_bit = 1u << 1;

    TEST_CHECK(test_thread_start(&ths, churn_signaler_fn, &cctx));
    TEST_CHECK(test_thread_start(&th0, churn_attach_detach_fn, &ca0));
    TEST_CHECK(test_thread_start(&th1, churn_attach_detach_fn, &ca1));

    TEST_CHECK(test_thread_join(th0));
    TEST_CHECK(test_thread_join(th1));
    atomic_store(&cctx.stop, true);
    TEST_CHECK(test_thread_join(ths));

    /* Drain any residual event & detach if still bound */
    {
      os_waitset_event ev;
      uint32_t cnt = 0u;
      while (os_waitset_wait(&ws1, &ev, 1u, &cnt,
                             OS_DEADLINE_IMMEDIATE).code == OS_OK)
        {
          TEST_CHECK(ev.user_key == ca0.key &&
                     ev.source_kind == (uint32_t)OS_WAITSET_SOURCE_SIGNAL);
        }
      while (os_waitset_wait(&ws2, &ev, 1u, &cnt,
                             OS_DEADLINE_IMMEDIATE).code == OS_OK)
        {
          TEST_CHECK(ev.user_key == ca1.key &&
                     ev.source_kind == (uint32_t)OS_WAITSET_SOURCE_SIGNAL);
        }
    }
    (void)os_waitset_detach(&e);

    TEST_CHECK(atomic_load(&cctx.bad_count) == 0u);
    TEST_CHECK(os_waitset_get_state(&ws1, &st1).code == OS_OK);
    TEST_CHECK(os_waitset_get_state(&ws2, &st2).code == OS_OK);
    TEST_CHECK(st1.bound_count == 0u && st1.ready_count == 0u);
    TEST_CHECK(st2.bound_count == 0u && st2.ready_count == 0u);
  }

  TEST_CHECK(os_waitset_destroy(&ws1).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws2).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T08: 4 producers + 4 consumers timeout-vs-signal ASan stress (10,000+ rounds)
 * =========================================================================
 */

typedef struct stress_ctx
{
  os_waitset       *ws;
  os_waitset_entry  entries[4];
  atomic_bool       stop;
  atomic_uint       total_signals;
  atomic_uint       total_harvests;
  atomic_uint       total_timeouts;
  atomic_uint       bad_count;
} stress_ctx;

typedef struct stress_prod_arg
{
  stress_ctx *ctx;
  uint32_t    idx;
} stress_prod_arg;

static test_thread_ret_t TEST_THREAD_CALL stress_producer_fn(void *p)
{
  stress_prod_arg *a = (stress_prod_arg *)p;
  uint32_t i;
  for (i = 0u; i < 3000u; i++)
    {
      uint32_t bit = 1u << (i & 7u);
      os_result r = os_waitset_signal(&a->ctx->entries[a->idx], bit);
      if (r.code != OS_OK)
        {
          atomic_fetch_add(&a->ctx->bad_count, 1u);
        }
      atomic_fetch_add(&a->ctx->total_signals, 1u);
      if ((i & 63u) == 0u)
        {
          (void)os_waitset_wake(a->ctx->ws);
        }
      if ((i & 127u) == 0u)
        {
          os_typed_sleep_us(100u);
        }
      if ((i & 511u) == 511u)
        {
          test_sleep_ms(2u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL stress_consumer_fn(void *p)
{
  stress_ctx *ctx = (stress_ctx *)p;
  while (!atomic_load(&ctx->stop))
    {
      os_waitset_event evs[4];
      uint32_t cnt = 0u;
      os_result r = os_waitset_wait(ctx->ws, evs, 4u, &cnt, OS_DEADLINE_MS(1u));
      if (r.code == OS_OK)
        {
          if (cnt == 0u || cnt > 4u)
            {
              atomic_fetch_add(&ctx->bad_count, 1u);
            }
          atomic_fetch_add(&ctx->total_harvests, cnt);
        }
      else if (r.code == OS_TIMEOUT)
        {
          if (cnt != 0u)
            {
              atomic_fetch_add(&ctx->bad_count, 1u);
            }
          atomic_fetch_add(&ctx->total_timeouts, 1u);
        }
      else if (r.code == OS_CANCELLED)
        {
          break;
        }
      else
        {
          atomic_fetch_add(&ctx->bad_count, 1u);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t08_timeout_vs_signal_stress(void)
{
  os_waitset ws;
  stress_ctx ctx;
  stress_prod_arg pargs[4];
  test_thread_t pth[4];
  test_thread_t cth[4];
  os_waitset_state st;
  uint32_t i;

  memset(&ctx, 0, sizeof(ctx));
  ctx.ws = &ws;
  atomic_store(&ctx.stop, false);
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(os_waitset_attach(&ws, &ctx.entries[i], OS_FAMILY_UART,
                                   (uint64_t)(i + 1u), 0u).code == OS_OK);
      pargs[i].ctx = &ctx;
      pargs[i].idx = i;
    }

  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(test_thread_start(&cth[i], stress_consumer_fn, &ctx));
      TEST_CHECK(test_thread_start(&pth[i], stress_producer_fn, &pargs[i]));
    }

  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(test_thread_join(pth[i]));
    }
  atomic_store(&ctx.stop, true);
  TEST_CHECK(os_waitset_abort(&ws).code == OS_OK);
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(test_thread_join(cth[i]));
    }

  TEST_CHECK(atomic_load(&ctx.bad_count) == 0u);
  TEST_CHECK(atomic_load(&ctx.total_signals) == 12000u);
  TEST_CHECK(atomic_load(&ctx.total_harvests) > 0u);
  TEST_CHECK(atomic_load(&ctx.total_timeouts) > 0u);

  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(os_waitset_detach(&ctx.entries[i]).code == OS_OK);
    }
  TEST_CHECK(os_waitset_get_state(&ws, &st).code == OS_OK);
  TEST_CHECK(st.bound_count == 0u && st.active_waiters == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T09: destroy Fail-Closed & 4-step teardown protocol
 * =========================================================================
 */

static int test_ws_t09_destroy_fail_closed(void)
{
  os_waitset ws;
  os_waitset_entry e;
  relay_waiter_arg a;
  test_thread_t t;
  os_waitset_state st;

  memset(&e, 0, sizeof(e));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach_signal(&ws, &e, 1u, 0u).code == OS_OK);

  /* bound_count > 0 -> OS_BUSY */
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_BUSY);

  /* active_waiters > 0 -> OS_BUSY even after entry detached */
  memset(&a, 0, sizeof(a));
  a.ws = &ws;
  TEST_CHECK(test_thread_start(&t, relay_waiter_fn, &a));
  TEST_CHECK(wait_active_waiters(&ws, 1u, 1000u));
  TEST_CHECK(os_waitset_detach(&e).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_BUSY);

  /* 4-step teardown: abort -> join -> verify 0/0 -> destroy */
  TEST_CHECK(os_waitset_abort(&ws).code == OS_OK);
  TEST_CHECK(test_thread_join(t));
  TEST_CHECK(a.res.code == OS_CANCELLED);
  TEST_CHECK(os_waitset_get_state(&ws, &st).code == OS_OK);
  TEST_CHECK(st.bound_count == 0u && st.active_waiters == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T10: All 16 masked adapters reject 0 & unknown bits + zero *out_initial
 * =========================================================================
 */

static bool is_all_zero(const void *p, size_t n)
{
  const uint8_t *b = (const uint8_t *)p;
  size_t i;
  for (i = 0u; i < n; i++)
    {
      if (b[i] != 0u)
        {
          return false;
        }
    }
  return true;
}

static int test_ws_t10_adapter_mask_validation_and_out_initial(void)
{
  os_waitset ws;
  os_waitset_state st;
  const uint32_t bad_hi = UINT32_C(1) << 31;
  os_block_alias blk_al = { "sdcard", false };
  os_usb_dev_alias usb_al = { "usb0", false };
  os_device_desc dummy_dev;
  os_block_media_state blk_init;
  os_usb_dev_state_info usb_init;

  memset(&dummy_dev, 0, sizeof(dummy_dev));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);

#define CHECK_MASKED_ADAPTER(TYPE, BIND_FN, HANDLE_VAL, EV_ALL) \
  do \
    { \
      TYPE _w; \
      memset(&_w, 0, sizeof(_w)); \
      TEST_CHECK(BIND_FN(&ws, &_w, HANDLE_VAL, 0u, 1u, 0u).code == OS_INVALID_ARGUMENT); \
      TEST_CHECK(!_w.bound); \
      TEST_CHECK(BIND_FN(&ws, &_w, HANDLE_VAL, bad_hi, 1u, 0u).code == OS_INVALID_ARGUMENT); \
      TEST_CHECK(!_w.bound); \
      TEST_CHECK(BIND_FN(&ws, &_w, HANDLE_VAL, ((uint32_t)(EV_ALL)) | (1u << 24), 1u, 0u).code == OS_INVALID_ARGUMENT); \
      TEST_CHECK(!_w.bound); \
    } \
  while (0)

  CHECK_MASKED_ADAPTER(os_waitset_uart,       os_waitset_uart_bind,       OS_UART_INVALID,       OS_UART_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_can,        os_waitset_can_bind,        OS_CAN_INVALID,        OS_CAN_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_adc_stream, os_waitset_adc_stream_bind, OS_ADC_STREAM_INVALID, OS_ADC_STREAM_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_input,      os_waitset_input_bind,      OS_INPUT_INVALID,      OS_INPUT_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_usb_serial, os_waitset_usb_serial_bind, OS_USB_SERIAL_INVALID, OS_USB_SERIAL_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_usb_bulk,   os_waitset_usb_bulk_bind,   OS_USB_BULK_INVALID,   OS_USB_BULK_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_rtc,        os_waitset_rtc_bind,        OS_RTC_INVALID,        OS_RTC_EV_ALL_ALARMS);
  CHECK_MASKED_ADAPTER(os_waitset_gpio,       os_waitset_gpio_bind,       OS_GPIO_INVALID,       OS_GPIO_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_timer,      os_waitset_timer_bind,      OS_TIMER_INVALID,      OS_TIMER_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_dac,        os_waitset_dac_bind,        OS_DAC_INVALID,        OS_DAC_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_display,    os_waitset_display_bind,    OS_DISPLAY_INVALID,    OS_DISPLAY_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_eth,        os_waitset_eth_bind,        OS_ETH_INVALID,        OS_ETH_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_usb_net,    os_waitset_usb_net_bind,    OS_USB_NET_INVALID,    OS_USB_NET_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_usb_msc,    os_waitset_usb_msc_bind,    OS_USB_MSC_INVALID,    OS_USB_MSC_EV_ALL);
  CHECK_MASKED_ADAPTER(os_waitset_block,      os_waitset_block_bind,      OS_BLOCK_INVALID,      OS_BLOCK_EV_ALL);
#undef CHECK_MASKED_ADAPTER

  /* WDT NULL checks */
  {
    os_waitset_wdt ww;
    memset(&ww, 0, sizeof(ww));
    TEST_CHECK(os_waitset_wdt_bind(NULL, &ww, OS_WDT_INVALID, 1u, 0u).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_waitset_wdt_bind(&ws, NULL, OS_WDT_INVALID, 1u, 0u).code == OS_INVALID_ARGUMENT);
  }

  /* usb_dev_watch: all 3 variants validate mask & zero *out_initial on early error */
  {
    os_waitset_usb_dev_watch wu;
    memset(&wu, 0, sizeof(wu));

    memset(&usb_init, 0xAA, sizeof(usb_init));
    TEST_CHECK(os_waitset_usb_dev_watch_bind(&ws, &wu, &usb_al, 0u, 1u, 0u, &usb_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&usb_init, sizeof(usb_init)));

    memset(&usb_init, 0xAA, sizeof(usb_init));
    TEST_CHECK(os_waitset_usb_dev_watch_bind(&ws, &wu, &usb_al, OS_USB_DEV_EV_ALL | bad_hi, 1u, 0u, &usb_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&usb_init, sizeof(usb_init)));

    memset(&usb_init, 0xAA, sizeof(usb_init));
    TEST_CHECK(os_waitset_usb_dev_watch_bind_path(&ws, &wu, "/usb0", bad_hi, 1u, 0u, &usb_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&usb_init, sizeof(usb_init)));

    memset(&usb_init, 0xAA, sizeof(usb_init));
    TEST_CHECK(os_waitset_usb_dev_watch_bind_device(NULL, &wu, &dummy_dev, OS_USB_DEV_EV_ALL, 1u, 0u, &usb_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&usb_init, sizeof(usb_init)));
  }

  /* block_watch: all 3 variants validate mask & zero *out_initial on early error */
  {
    os_waitset_block_watch wb;
    memset(&wb, 0, sizeof(wb));

    memset(&blk_init, 0xAA, sizeof(blk_init));
    TEST_CHECK(os_waitset_block_watch_bind(&ws, &wb, &blk_al, 0u, 1u, 0u, &blk_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&blk_init, sizeof(blk_init)));

    memset(&blk_init, 0xAA, sizeof(blk_init));
    TEST_CHECK(os_waitset_block_watch_bind(&ws, &wb, &blk_al, OS_BLOCK_EV_ALL | bad_hi, 1u, 0u, &blk_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&blk_init, sizeof(blk_init)));

    memset(&blk_init, 0xAA, sizeof(blk_init));
    TEST_CHECK(os_waitset_block_watch_bind_path(&ws, &wb, "/blk0", bad_hi, 1u, 0u, &blk_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&blk_init, sizeof(blk_init)));

    memset(&blk_init, 0xAA, sizeof(blk_init));
    TEST_CHECK(os_waitset_block_watch_bind_device(&ws, &wb, &dummy_dev, bad_hi, 1u, 0u, &blk_init).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(is_all_zero(&blk_init, sizeof(blk_init)));
  }

  TEST_CHECK(os_waitset_get_state(&ws, &st).code == OS_OK);
  TEST_CHECK(st.bound_count == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T11: All 17 families (18 adapters) end-to-end, initial-readiness
 *         snapshots, close-before-unbind & concurrent close() Fail-Closed
 * =========================================================================
 */

/* ---- 1. Mock UART ---- */
typedef struct m_uart_hw
{
  os_uart_backend base;
  os_uart_port   *port;
} m_uart_hw;

static os_result m_uart_cfg(os_uart_backend *hw, const os_uart_line *l, os_uart_line *a)
{
  (void)hw;
  if (a != NULL && l != NULL) { *a = *l; }
  return OS_RESULT_OK;
}
static os_result m_uart_rx_start(os_uart_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_uart_rx_stop(os_uart_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_uart_shutdown(os_uart_backend *hw) { (void)hw; return OS_RESULT_OK; }
static const os_uart_backend_ops g_m_uart_ops =
{
  .configure = m_uart_cfg, .rx_start_irq = m_uart_rx_start,
  .rx_stop = m_uart_rx_stop, .shutdown = m_uart_shutdown
};

static sem_t g_cb_in_sem;
static sem_t g_cb_rel_sem;

static void blocking_uart_cb(os_uart_listener *self, uint32_t events)
{
  (void)nxsem_post(&g_cb_in_sem);
  (void)nxsem_wait_uninterruptible(&g_cb_rel_sem);
  _os_waitset_uart_on_event(self, events);
}

typedef struct rx_push_thread_arg
{
  os_uart_port *port;
} rx_push_thread_arg;

static test_thread_ret_t TEST_THREAD_CALL rx_push_thread_fn(void *p)
{
  rx_push_thread_arg *a = (rx_push_thread_arg *)p;
  const uint8_t b = 0x5Au;
  os_uart_backend_rx_push(a->port, &b, 1u, 0u);
  return TEST_THREAD_RET_ZERO;
}

typedef struct unbind_uart_thread_arg
{
  os_waitset_uart *w;
  os_result        res;
} unbind_uart_thread_arg;

static test_thread_ret_t TEST_THREAD_CALL unbind_uart_thread_fn(void *p)
{
  unbind_uart_thread_arg *a = (unbind_uart_thread_arg *)p;
  a->res = os_waitset_uart_unbind(a->w);
  return TEST_THREAD_RET_ZERO;
}

/* ---- 2. Mock CAN ---- */
typedef struct m_can_hw
{
  os_can_backend   base;
  os_can_dev      *dev;
  os_can_frame     ring[8];
  os_can_bus_state hw_bus_state;
} m_can_hw;

static os_result m_can_open(os_can_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}
static os_result m_can_start(os_can_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_can_close(os_can_backend *hw, os_deadline d) { (void)hw; (void)d; return OS_RESULT_OK; }
static os_result m_can_tx(os_can_backend *hw, const os_can_frame *f) { (void)hw; (void)f; return OS_RESULT_OK; }
static bool m_can_idle(os_can_backend *hw) { (void)hw; return true; }
static os_result m_can_abort_all(os_can_backend *hw, uint32_t *o) { (void)hw; if (o) { *o = 0u; } return OS_RESULT_OK; }
static os_result m_can_get_hw_state(os_can_backend *hw, os_can_hw_state *out)
{
  m_can_hw *m = OS_CONTAINER_OF(hw, m_can_hw, base);
  memset(out, 0, sizeof(*out));
  out->bus_state = m->hw_bus_state;
  out->mode = OS_CAN_MODE_NORMAL;
  return OS_RESULT_OK;
}
static const os_can_backend_ops g_m_can_ops =
{
  .open = m_can_open, .start = m_can_start, .close = m_can_close,
  .tx_try_enqueue = m_can_tx, .tx_is_idle = m_can_idle,
  .tx_abort_all = m_can_abort_all, .get_hw_state = m_can_get_hw_state
};

/* ---- 3. Mock ADC Stream ---- */
typedef struct m_adcs_hw
{
  os_adc_stream_backend base;
  os_adc_stream_dev    *dev;
  uint16_t              ring[32];
} m_adcs_hw;

static os_result m_adcs_open(os_adc_stream_backend *hw, uint16_t **b, uint32_t *n)
{
  m_adcs_hw *m = OS_CONTAINER_OF(hw, m_adcs_hw, base);
  *b = m->ring;
  *n = 32u;
  return OS_RESULT_OK;
}
static os_result m_adcs_start(os_adc_stream_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_adcs_close(os_adc_stream_backend *hw, os_deadline d) { (void)hw; (void)d; return OS_RESULT_OK; }
static const os_adc_stream_backend_ops g_m_adcs_ops =
{
  .open = m_adcs_open, .start = m_adcs_start, .close = m_adcs_close
};

/* ---- 4. Mock Input ---- */
typedef struct m_input_hw { os_input_backend base; } m_input_hw;
static os_result m_input_start(os_input_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_input_stop(os_input_backend *hw) { (void)hw; return OS_RESULT_OK; }
static const os_input_backend_ops g_m_input_ops = { .start = m_input_start, .stop = m_input_stop };

/* ---- 5/6/14/15/16. Mock USB UDC (shared across sub-fixtures) ---- */
typedef struct m_udc_hw
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  bool               started;
  bool               ep_out_armed[16];
  uint8_t           *ep_out_buf[16];
  uint32_t           ep_out_max[16];
  bool               ep_in_busy[16];
  uint32_t           ep_in_last_len[16];
} m_udc_hw;

static os_result m_udc_start(os_usb_udc_backend *hw, uintptr_t s)
{
  m_udc_hw *u = OS_CONTAINER_OF(hw, m_udc_hw, base);
  (void)s;
  u->started = true;
  return OS_RESULT_OK;
}
static void m_udc_stop(os_usb_udc_backend *hw)
{
  m_udc_hw *u = OS_CONTAINER_OF(hw, m_udc_hw, base);
  u->started = false;
}
static os_result m_udc_set_addr(os_usb_udc_backend *hw, uint8_t a) { (void)hw; (void)a; return OS_RESULT_OK; }
static os_result m_udc_arm_setup(os_usb_udc_backend *hw, uintptr_t s) { (void)hw; (void)s; return OS_RESULT_OK; }
static os_result m_udc_ep_open(os_usb_udc_backend *hw, uint8_t ep, os_usb_ep_type t, uint16_t mps)
{
  (void)hw; (void)ep; (void)t; (void)mps;
  return OS_RESULT_OK;
}
static void m_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep)
{
  m_udc_hw *u = OS_CONTAINER_OF(hw, m_udc_hw, base);
  uint8_t n = os_usb_ep_num(ep);
  if (n < 16u)
    {
      if (os_usb_ep_is_in(ep)) { u->ep_in_busy[n] = false; }
      else { u->ep_out_armed[n] = false; }
    }
}
static os_result m_udc_ep_stall(os_usb_udc_backend *hw, uint8_t ep, bool st) { (void)hw; (void)ep; (void)st; return OS_RESULT_OK; }
static bool m_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep) { (void)hw; (void)ep; return false; }
static os_result m_udc_ep_tx(os_usb_udc_backend *hw, uint8_t ep_in, const uint8_t *buf, uint32_t len)
{
  m_udc_hw *u = OS_CONTAINER_OF(hw, m_udc_hw, base);
  uint8_t n = os_usb_ep_num(ep_in);
  (void)buf;
  if (n < 16u)
    {
      u->ep_in_busy[n] = true;
      u->ep_in_last_len[n] = len;
    }
  return OS_RESULT_OK;
}
static os_result m_udc_ep_rx(os_usb_udc_backend *hw, uint8_t ep_out, uint8_t *buf, uint32_t max_len)
{
  m_udc_hw *u = OS_CONTAINER_OF(hw, m_udc_hw, base);
  uint8_t n = os_usb_ep_num(ep_out);
  if (n < 16u)
    {
      u->ep_out_armed[n] = true;
      u->ep_out_buf[n] = buf;
      u->ep_out_max[n] = max_len;
    }
  return OS_RESULT_OK;
}
static void m_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep) { m_udc_ep_close(hw, ep); }
static const os_usb_udc_backend_ops g_m_udc_ops =
{
  .start = m_udc_start, .stop = m_udc_stop, .set_address = m_udc_set_addr,
  .ep0_arm_setup = m_udc_arm_setup, .ep_open = m_udc_ep_open,
  .ep_close = m_udc_ep_close, .ep_stall = m_udc_ep_stall,
  .ep_is_stalled = m_udc_ep_is_stalled, .ep_tx_irq = m_udc_ep_tx,
  .ep_rx_irq = m_udc_ep_rx, .ep_abort = m_udc_ep_abort
};

static void udc_send_setup_no_data(m_udc_hw *u, uint8_t bm, uint8_t br, uint16_t wv, uint16_t wi)
{
  uint8_t raw[8];
  raw[0] = bm; raw[1] = br;
  os_usb_put_le16(&raw[2], wv);
  os_usb_put_le16(&raw[4], wi);
  os_usb_put_le16(&raw[6], 0u);
  os_usb_udc_on_setup(u->port, raw);
  if (u->ep_in_busy[0])
    {
      uint32_t l = u->ep_in_last_len[0];
      u->ep_in_busy[0] = false;
      os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), l);
    }
}

static bool udc_inject_out(m_udc_hw *u, uint8_t ep_num, const uint8_t *data, uint32_t len)
{
  if (!u->ep_out_armed[ep_num] || u->ep_out_buf[ep_num] == NULL || len > u->ep_out_max[ep_num])
    {
      return false;
    }
  memcpy(u->ep_out_buf[ep_num], data, len);
  u->ep_out_armed[ep_num] = false;
  os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(ep_num), len);
  return true;
}

/* ---- 7. Mock RTC ---- */
typedef struct m_rtc_hw
{
  os_rtc_backend base;
  os_rtc_time    now;
} m_rtc_hw;

static os_result m_rtc_get_time(os_rtc_backend *b, os_rtc_time *out, os_deadline d)
{
  m_rtc_hw *m = OS_CONTAINER_OF(b, m_rtc_hw, base);
  (void)d;
  *out = m->now;
  return OS_RESULT_OK;
}
static os_result m_rtc_set_time(os_rtc_backend *b, const os_rtc_time *t, os_deadline d)
{
  m_rtc_hw *m = OS_CONTAINER_OF(b, m_rtc_hw, base);
  (void)d;
  m->now = *t;
  return OS_RESULT_OK;
}
static os_result m_rtc_set_alarm(os_rtc_backend *b, uint8_t id,
                                 const os_rtc_alarm_config *cfg, os_deadline d,
                                 bool *out_due)
{
  (void)b; (void)id; (void)cfg; (void)d;
  if (out_due != NULL) { *out_due = false; }
  return OS_RESULT_OK;
}
static os_result m_rtc_cancel_alarm(os_rtc_backend *b, uint8_t id, os_deadline d)
{
  (void)b; (void)id; (void)d;
  return OS_RESULT_OK;
}
static const os_rtc_backend_ops g_m_rtc_ops =
{
  .get_time = m_rtc_get_time, .set_time = m_rtc_set_time,
  .set_alarm = m_rtc_set_alarm, .cancel_alarm = m_rtc_cancel_alarm
};

/* ---- 8. Mock GPIO ---- */
typedef struct m_gpio_hw { os_gpio_backend base; os_gpio_dev *dev; bool high; } m_gpio_hw;
static os_result m_gpio_read(os_gpio_backend *hw, bool *o)
{
  m_gpio_hw *m = OS_CONTAINER_OF(hw, m_gpio_hw, base);
  *o = m->high;
  return OS_RESULT_OK;
}
static os_result m_gpio_set_irq(os_gpio_backend *hw, uint32_t mask) { (void)hw; (void)mask; return OS_RESULT_OK; }
static const os_gpio_backend_ops g_m_gpio_ops = { .read_phys = m_gpio_read, .set_irq_edge = m_gpio_set_irq };

/* ---- 9. Mock Timer ---- */
typedef struct m_timer_hw { os_timer_backend base; } m_timer_hw;
static os_result m_tim_open(os_timer_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_tim_close(os_timer_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_tim_start(os_timer_backend *hw, os_timer_mode m, uint64_t p, uint64_t *a)
{
  (void)hw; (void)m;
  if (a != NULL) { *a = p; }
  return OS_RESULT_OK;
}
static os_result m_tim_stop(os_timer_backend *hw) { (void)hw; return OS_RESULT_OK; }
static os_result m_tim_cnt(os_timer_backend *hw, uint64_t *t, uint64_t *n)
{
  (void)hw; if (t) { *t = 0u; } if (n) { *n = 0u; } return OS_RESULT_OK;
}
static const os_timer_backend_ops g_m_tim_ops =
{
  .open = m_tim_open, .close = m_tim_close, .start = m_tim_start,
  .stop = m_tim_stop, .get_counter = m_tim_cnt
};

/* ---- 10. Mock WDT ---- */
typedef struct m_wdt_hw { os_wdt_backend base; } m_wdt_hw;
static os_result m_wdt_start(os_wdt_backend *b, const os_wdt_config *cfg, os_wdt_hw_timing *t)
{
  (void)b;
  t->actual_timeout_us = cfg->timeout_us;
  t->actual_window_min_us = cfg->window_min_us;
  t->actual_pretimeout_us = cfg->pretimeout_us;
  return OS_RESULT_OK;
}
static os_result m_wdt_feed(os_wdt_backend *b) { (void)b; return OS_RESULT_OK; }
static os_result m_wdt_stop(os_wdt_backend *b) { (void)b; return OS_RESULT_OK; }
static const os_wdt_backend_ops g_m_wdt_ops = { .start = m_wdt_start, .feed = m_wdt_feed, .stop = m_wdt_stop };

/* ---- 11. Mock DAC ---- */
typedef struct m_dac_hw { os_dac_backend base; os_dac_dev *dev; } m_dac_hw;
static os_result m_dac_open(os_dac_backend *hw, uint8_t *cal) { (void)hw; *cal = 0u; return OS_RESULT_OK; }
static os_result m_dac_close(os_dac_backend *hw, os_deadline d) { (void)hw; (void)d; return OS_RESULT_OK; }
static os_result m_dac_write(os_dac_backend *hw, uint8_t ch, uint32_t v) { (void)hw; (void)ch; (void)v; return OS_RESULT_OK; }
static os_result m_dac_sstart(os_dac_backend *hw, uint8_t ch, bool dual, uintptr_t a, uint32_t c, os_dac_stream_mode m)
{
  (void)hw; (void)ch; (void)dual; (void)a; (void)c; (void)m;
  return OS_RESULT_OK;
}
static os_result m_dac_sstop(os_dac_backend *hw, os_deadline d) { (void)hw; (void)d; return OS_RESULT_OK; }
static const os_dac_backend_ops g_m_dac_ops =
{
  .open = m_dac_open, .close = m_dac_close, .write_raw = m_dac_write,
  .stream_start = m_dac_sstart, .stream_stop = m_dac_sstop
};

/* ---- 12. Mock Display ---- */
typedef struct m_disp_hw { os_display_backend base; } m_disp_hw;
static os_result m_disp_open(os_display_backend *b) { (void)b; return OS_RESULT_OK; }
static void m_disp_close(os_display_backend *b) { (void)b; }
static os_result m_disp_start(os_display_backend *b, const os_display_layer_hw *l, uint32_t n, uint32_t bg)
{
  (void)b; (void)l; (void)n; (void)bg;
  return OS_RESULT_OK;
}
static os_result m_disp_stop(os_display_backend *b, os_deadline d) { (void)b; (void)d; return OS_RESULT_OK; }
static os_result m_disp_submit(os_display_backend *b, const os_display_layer_hw *l, uint32_t n)
{
  (void)b; (void)l; (void)n;
  return OS_RESULT_OK;
}
static const os_display_backend_ops g_m_disp_ops =
{
  .session_open = m_disp_open, .session_close = m_disp_close,
  .start_scanout = m_disp_start, .stop_scanout = m_disp_stop,
  .submit_layers = m_disp_submit
};

/* ---- 13. Mock Eth + PHY ---- */
typedef struct m_eth_hw
{
  os_eth_backend base;
  os_eth_dev    *dev;
  uint8_t        mac[6];
} m_eth_hw;

typedef struct m_phy_hw
{
  os_phy_backend    base;
  os_phy_link_status desired;
} m_phy_hw;

static os_result m_eth_ifup(os_eth_backend *hw) { (void)hw; return OS_RESULT_OK; }
static void m_eth_ifdown(os_eth_backend *hw) { (void)hw; }
static os_result m_eth_set_link(os_eth_backend *hw, const os_phy_link_status *s) { (void)hw; (void)s; return OS_RESULT_OK; }
static os_result m_eth_tx_begin(os_eth_backend *hw, uint32_t l, uint8_t **d, uint32_t *t)
{
  (void)hw; (void)l; (void)d; (void)t;
  return os_typed_res(OS_BUSY, OS_DOMAIN_NET, 0u, 0u);
}
static os_result m_eth_tx_commit(os_eth_backend *hw, uint32_t l, uint32_t t) { (void)hw; (void)l; (void)t; return OS_RESULT_OK; }
static void m_eth_tx_abort(os_eth_backend *hw, uint32_t t) { (void)hw; (void)t; }
static uint32_t m_eth_tx_reclaim(os_eth_backend *hw) { (void)hw; return 0u; }
static bool m_eth_rx_peek(os_eth_backend *hw, const uint8_t **f, uint16_t *l, uint32_t *t)
{
  (void)hw; (void)f; (void)l; (void)t;
  return false;
}
static void m_eth_rx_consume(os_eth_backend *hw, uint32_t t, bool d) { (void)hw; (void)t; (void)d; }
static os_result m_eth_mdio_r(os_eth_backend *hw, uint8_t p, uint8_t r, uint16_t *v) { (void)hw; (void)p; (void)r; *v = 0u; return OS_RESULT_OK; }
static os_result m_eth_mdio_w(os_eth_backend *hw, uint8_t p, uint8_t r, uint16_t v) { (void)hw; (void)p; (void)r; (void)v; return OS_RESULT_OK; }
static os_result m_eth_get_mac(os_eth_backend *hw, uint8_t out[6])
{
  m_eth_hw *m = OS_CONTAINER_OF(hw, m_eth_hw, base);
  memcpy(out, m->mac, 6u);
  return OS_RESULT_OK;
}
static const os_eth_backend_ops g_m_eth_ops =
{
  .ifup = m_eth_ifup, .ifdown = m_eth_ifdown, .set_link = m_eth_set_link,
  .tx_begin = m_eth_tx_begin, .tx_commit = m_eth_tx_commit, .tx_abort = m_eth_tx_abort,
  .tx_reclaim_poll = m_eth_tx_reclaim, .rx_peek = m_eth_rx_peek, .rx_consume = m_eth_rx_consume,
  .mdio_read = m_eth_mdio_r, .mdio_write = m_eth_mdio_w, .get_mac = m_eth_get_mac
};
static os_result m_phy_poll(os_phy_backend *phy, os_phy_link_status *out)
{
  m_phy_hw *p = OS_CONTAINER_OF(phy, m_phy_hw, base);
  *out = p->desired;
  return OS_RESULT_OK;
}
static const os_phy_backend_ops g_m_phy_ops = { .poll_link = m_phy_poll };

/* ---- 17. Mock Block ---- */
typedef struct m_blk_hw
{
  os_block_backend base;
  os_block_port   *port;
  bool             present;
  uint32_t         gen;
} m_blk_hw;

static os_result m_blk_open(os_block_backend *b, os_deadline d, uint32_t *g)
{
  m_blk_hw *m = OS_CONTAINER_OF(b, m_blk_hw, base);
  (void)d;
  if (!m->present) { return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u); }
  *g = m->gen;
  return OS_RESULT_OK;
}
static void m_blk_close(os_block_backend *b) { (void)b; }
static os_result m_blk_probe(os_block_backend *b, bool a, os_deadline d, bool *p, bool *ro, uint32_t *g)
{
  m_blk_hw *m = OS_CONTAINER_OF(b, m_blk_hw, base);
  (void)a; (void)d;
  *p = m->present; *ro = false; *g = m->gen;
  return OS_RESULT_OK;
}
static os_result m_blk_qpres(os_block_backend *b, bool *p)
{
  m_blk_hw *m = OS_CONTAINER_OF(b, m_blk_hw, base);
  *p = m->present;
  return OS_RESULT_OK;
}
static os_result m_blk_info(os_block_backend *b, os_block_info *o)
{
  m_blk_hw *m = OS_CONTAINER_OF(b, m_blk_hw, base);
  memset(o, 0, sizeof(*o));
  o->sector_count = 64u;
  o->sector_bytes = 512u;
  o->media_generation = m->gen;
  o->flags = OS_BLOCK_FLAG_REMOVABLE | (m->present ? OS_BLOCK_FLAG_MEDIA_PRESENT : 0u);
  return OS_RESULT_OK;
}
static os_result m_blk_rd(os_block_backend *b, uint64_t l, uint8_t *buf, uint32_t n, os_deadline d)
{
  (void)b; (void)l; (void)d;
  memset(buf, 0, (size_t)n * 512u);
  return OS_RESULT_OK;
}
static os_result m_blk_wr(os_block_backend *b, uint64_t l, const uint8_t *buf, uint32_t n, os_deadline d)
{
  (void)b; (void)l; (void)buf; (void)n; (void)d;
  return OS_RESULT_OK;
}
static os_result m_blk_sync(os_block_backend *b, os_deadline d) { (void)b; (void)d; return OS_RESULT_OK; }
static const os_block_backend_ops g_m_blk_ops =
{
  .open = m_blk_open, .close = m_blk_close, .probe_media = m_blk_probe,
  .query_presence = m_blk_qpres, .get_info = m_blk_info,
  .read = m_blk_rd, .write = m_blk_wr, .sync = m_blk_sync
};

/* Static fixtures to keep all stack frames tiny */
static uint8_t                        g_uart_ring[64];
static os_uart_port                   g_uart_st;
static os_uart_family_config_t        g_uart_fc;
static os_device_desc                 g_uart_dd;
static m_uart_hw                      g_uart_hw;

static os_can_dev                     g_can_st;
static os_can_family_config_t         g_can_fc;
static os_device_desc                 g_can_dd;
static m_can_hw                       g_can_hw;

static os_adc_stream_dev              g_adcs_st;
static os_adc_stream_family_config_t  g_adcs_fc;
static os_device_desc                 g_adcs_dd;
static m_adcs_hw                      g_adcs_hw;

static _Alignas(8) uint8_t            g_inp_ring[8 * sizeof(os_input_event)];
static os_input_dev                   g_inp_st;
static os_input_family_config_t       g_inp_fc;
static os_device_desc                 g_inp_dd;
static m_input_hw                     g_inp_hw;

static os_rtc_dev                     g_rtc_st;
static os_rtc_family_config_t         g_rtc_fc;
static os_device_desc                 g_rtc_dd;
static m_rtc_hw                       g_rtc_hw;

static os_gpio_dev                    g_gpio_st;
static os_gpio_family_config_t        g_gpio_fc;
static os_device_desc                 g_gpio_dd;
static m_gpio_hw                      g_gpio_hw;

static os_timer_dev                   g_tim_st;
static os_timer_family_config_t       g_tim_fc;
static os_device_desc                 g_tim_dd;
static m_timer_hw                     g_tim_hw;

static os_wdt_dev                     g_wdt_st;
static os_wdt_family_config_t         g_wdt_fc;
static os_device_desc                 g_wdt_dd;
static m_wdt_hw                       g_wdt_hw;

static os_dac_dev                     g_dac_st;
static os_dac_family_config_t         g_dac_fc;
static os_device_desc                 g_dac_dd;
static m_dac_hw                       g_dac_hw;

static os_display_dev                 g_disp_st;
static os_display_family_config_t     g_disp_fc;
static os_device_desc                 g_disp_dd;
static m_disp_hw                      g_disp_hw;

static os_eth_dev                     g_eth_st;
static os_eth_family_config_t         g_eth_fc;
static os_device_desc                 g_eth_dd;
static m_eth_hw                       g_eth_hw;
static m_phy_hw                       g_phy_hw;

static os_block_dev                   g_blk_st;
static os_block_family_config_t       g_blk_fc;
static os_device_desc                 g_blk_dd;
static m_blk_hw                       g_blk_hw;

static _Alignas(32) uint8_t           g_ep0_buf[256];
static _Alignas(32) uint8_t           g_setup_buf[32];
static _Alignas(32) uint8_t           g_ser_ring[256];
static _Alignas(32) uint8_t           g_ser_pkt[64];
static _Alignas(32) uint8_t           g_ser_tx[128];
static _Alignas(32) uint8_t           g_blk_rx[128];
static _Alignas(32) uint8_t           g_blk_tx[128];
static _Alignas(32) uint8_t           g_msc_io[4096];
static _Alignas(32) uint8_t           g_msc_cbw[64];
static _Alignas(32) uint8_t           g_ncm_rx[2048];
static _Alignas(32) uint8_t           g_ncm_tx[2048];
static _Alignas(32) uint8_t           g_ncm_notif[32];

static os_usb_dev_instance            g_udev_inst;
static os_usb_dev_family_config_t     g_udev_fc;
static os_device_desc                 g_udev_dd;
static m_udc_hw                       g_udc_hw;

static os_usb_serial_instance         g_user_inst;
static os_usb_serial_family_config_t  g_user_fc;
static os_device_desc                 g_user_dd;

static os_usb_bulk_instance           g_ubulk_inst;
static os_usb_bulk_family_config_t    g_ubulk_fc;
static os_device_desc                 g_ubulk_dd;

static os_usb_msc_instance            g_umsc_inst;
static os_usb_msc_family_config_t     g_umsc_fc;
static os_device_desc                 g_umsc_dd;

static os_usb_net_instance            g_unet_inst;
static os_usb_net_family_config_t     g_unet_fc;
static os_device_desc                 g_unet_dd;

static const uint8_t k_usb_dev_desc[18] =
{
  18u, 0x01u, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 64u,
  0x09u, 0x12u, 0x10u, 0x72u, 0x00u, 0x01u, 1u, 2u, 3u, 1u
};
static const uint8_t k_usb_cfg_desc[9] =
{
  9u, 0x02u, 9u, 0u, 2u, 1u, 0u, 0xC0u, 125u
};
static const uint8_t k_usb_str_tbl[] =
{
  4u, 0x03u, 0x09u, 0x04u,
  6u, 0x03u, 'I', 0u, 'C', 0u,
  6u, 0x03u, 'W', 0u, 'S', 0u,
  6u, 0x03u, '0', 0u, '1', 0u
};
static const uint8_t k_test_mac[6] = { 0x02u, 0x49u, 0x43u, 0x53u, 0x77u, 0x01u };

/* Helper to boot a minimal FDT with alias "sdcard" -> "/blk0" for alias/path watch tests */
static uint8_t               g_fdt_blob[1024];
static os_device_desc        g_fdt_devs[1];
static os_alias_entry        g_fdt_aliases[1];
static os_platform_boot_desc g_fdt_boot_desc;
static _Alignas(8) uint8_t   g_fdt_cfg_arena[256];

static os_result fdt_blk_probe(const os_device_desc *dev)
{
  memset(&g_blk_hw, 0, sizeof(g_blk_hw));
  g_blk_hw.base.ops = &g_m_blk_ops;
  g_blk_hw.present = true;
  g_blk_hw.gen = 1u;
  os_result r = os_block_register_device(dev, &g_blk_hw.base);
  g_blk_hw.port = (r.code == OS_OK) ? g_blk_hw.base.owner : NULL;
  return g_blk_hw.port != NULL ? OS_RESULT_OK : os_core_res(OS_IO_ERROR);
}

OS_DRIVER_NO_CONFIG(g_ws_fdt_blk_drv, fdt_blk_probe);

static int boot_fdt_block_alias(void)
{
  static const char strs[] =
    "board\0"                /* 0 */
    "count\0"                /* 6 */
    "sdcard\0"               /* 12 */
    "phandle\0"              /* 19 */
    "compatible\0"           /* 27 */
    "family\0"               /* 38 */
    "init-level\0"           /* 45 */
    "format-version\0"       /* 56 */
    "crc32\0"                /* 71 */
    "firmware-fingerprint\0" /* 77 */
    "max-hz\0";              /* 98 */
  static uint8_t sblk[1024];
  size_t slen = 0u;
  uint32_t crc_sblk_off = 0u;
  uint32_t tot, crc_off, crc;
  size_t str_len = sizeof(strs) - 1u;
  static const os_driver_entry drvs[1] =
  {
    { .compatible = "ws,mock-blk", .driver = &g_ws_fdt_blk_drv, .family = OS_FAMILY_BLOCK }
  };
  static const os_dtb_field_desc blk_fields[1] =
  {
    {
      "max-hz", OS_DTB_FIELD_U32,
      (uint16_t)offsetof(os_block_family_config_t, max_hz),
      sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u
    }
  };
  static os_family_entry fams[1];

  os_block_family_reset();
  memset(sblk, 0, sizeof(sblk));
  memset(&g_blk_st, 0, sizeof(g_blk_st));
  memset(fams, 0, sizeof(fams));
  fams[0].name = "block";
  fams[0].family = OS_FAMILY_BLOCK;
  fams[0].family_config_size = sizeof(os_block_family_config_t);
  fams[0].family_config_align = _Alignof(os_block_family_config_t);
  fams[0].family_fields = blk_fields;
  fams[0].family_field_count = 1u;
  fams[0].dev_align = _Alignof(os_block_dev);
  fams[0].dev_pool = (uint8_t *)&g_blk_st;
  fams[0].dev_stride = sizeof(os_block_dev);
  fams[0].dev_capacity = 1u;
  fams[0].reset = os_block_family_reset;

#define F_W32(v) do { sblk[slen]=(uint8_t)((v)>>24); sblk[slen+1]=(uint8_t)((v)>>16); sblk[slen+2]=(uint8_t)((v)>>8); sblk[slen+3]=(uint8_t)(v); slen+=4u; } while(0)
#define F_NODE(nm) do { size_t _l=strlen(nm)+1u; F_W32(1u); memcpy(sblk+slen,nm,_l); slen=(slen+_l+3u)&~3u; } while(0)
#define F_ENDN() F_W32(2u)
#define F_PU32(off,val) do { F_W32(3u); F_W32(4u); F_W32(off); F_W32(val); } while(0)
#define F_PSTR(off,s) do { size_t _l=strlen(s)+1u; F_W32(3u); F_W32((uint32_t)_l); F_W32(off); memcpy(sblk+slen,s,_l); slen=(slen+_l+3u)&~3u; } while(0)
#define F_PZERO(off,n) do { F_W32(3u); F_W32((uint32_t)(n)); F_W32(off); slen+=(((size_t)(n))+3u)&~3u; } while(0)

  F_NODE("");
    F_PSTR(0u, "ws-test");
    F_PU32(56u, OS_DTB_FORMAT_VERSION);
    F_PZERO(77u, OS_DTB_FINGERPRINT_BYTES);
    crc_sblk_off = (uint32_t)slen + 12u;
    F_PU32(71u, 0u);
    F_NODE("chosen");
    F_ENDN();
    F_NODE("aliases");
      F_PSTR(12u, "blk0");
    F_ENDN();
    F_NODE("providers");
      F_PU32(6u, 0u);
    F_ENDN();
    F_NODE("devices");
      F_PU32(6u, 1u);
      F_NODE("blk0");
        F_PU32(19u, 1u);
        F_PSTR(27u, "ws,mock-blk");
        F_PSTR(38u, "block");
        F_PU32(45u, OS_INIT_LEVEL_BUS);
        F_NODE("hw-config");
        F_ENDN();
        F_NODE("family-config");
          F_PU32(98u, 25000000u);
        F_ENDN();
        F_NODE("resources");
          F_PU32(6u, 0u);
        F_ENDN();
      F_ENDN();
    F_ENDN();
  F_ENDN();
  F_W32(9u);
#undef F_W32
#undef F_NODE
#undef F_ENDN
#undef F_PU32
#undef F_PSTR
#undef F_PZERO

  memset(g_fdt_blob, 0, sizeof(g_fdt_blob));
  tot = (uint32_t)(40u + 16u + slen + str_len);
  TEST_CHECK(tot <= sizeof(g_fdt_blob));
  {
    uint32_t hdr[10] =
    {
      OS_DTB_FDT_MAGIC, tot, 56u, (uint32_t)(56u + slen), 40u,
      17u, 16u, 0u, (uint32_t)str_len, (uint32_t)slen
    };
    uint32_t k;
    for (k = 0u; k < 10u; k++)
      {
        g_fdt_blob[k * 4u + 0u] = (uint8_t)(hdr[k] >> 24);
        g_fdt_blob[k * 4u + 1u] = (uint8_t)(hdr[k] >> 16);
        g_fdt_blob[k * 4u + 2u] = (uint8_t)(hdr[k] >> 8);
        g_fdt_blob[k * 4u + 3u] = (uint8_t)(hdr[k]);
      }
  }
  memcpy(g_fdt_blob + 56u, sblk, slen);
  memcpy(g_fdt_blob + 56u + slen, strs, str_len);
  crc_off = 56u + crc_sblk_off;
  crc = ~os_typed_crc32_ieee_update(UINT32_C(0xFFFFFFFF), g_fdt_blob, tot);
  g_fdt_blob[crc_off + 0u] = (uint8_t)(crc >> 24);
  g_fdt_blob[crc_off + 1u] = (uint8_t)(crc >> 16);
  g_fdt_blob[crc_off + 2u] = (uint8_t)(crc >> 8);
  g_fdt_blob[crc_off + 3u] = (uint8_t)(crc);

  memset(g_fdt_devs, 0, sizeof(g_fdt_devs));
  memset(g_fdt_aliases, 0, sizeof(g_fdt_aliases));
  memset(&g_fdt_boot_desc, 0, sizeof(g_fdt_boot_desc));
  g_fdt_aliases[0].alias = "sdcard";
  g_fdt_aliases[0].family = OS_FAMILY_BLOCK;

  g_fdt_boot_desc.drivers = drvs;
  g_fdt_boot_desc.driver_count = 1u;
  g_fdt_boot_desc.families = fams;
  g_fdt_boot_desc.family_count = 1u;
  g_fdt_boot_desc.devices = g_fdt_devs;
  g_fdt_boot_desc.device_capacity = 1u;
  g_fdt_boot_desc.config_arena = g_fdt_cfg_arena;
  g_fdt_boot_desc.config_arena_bytes = sizeof(g_fdt_cfg_arena);
  g_fdt_boot_desc.aliases = g_fdt_aliases;
  g_fdt_boot_desc.alias_count = 1u;

  os_platform_reset();
  TEST_CHECK(os_platform_boot(g_fdt_blob, tot, &g_fdt_boot_desc).code == OS_OK);
  return 0;
}

typedef struct close_thread_arg
{
  os_uart   h;
  os_result res;
} close_thread_arg;

static test_thread_ret_t TEST_THREAD_CALL close_uart_thread_fn(void *p)
{
  close_thread_arg *a = (close_thread_arg *)p;
  a->res = os_uart_close(a->h, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static os_uart_listener *test_uart_listener_locked(os_uart_port *port)
{
  os_typed_dev_sync *sync = (os_typed_dev_sync *)(uintptr_t)port->sync_storage;
  irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
  os_uart_listener *listener = port->listener;
  spin_unlock_irqrestore(&sync->session.lock, flags);
  return listener;
}

static int test_ws_t11_all_17_families_and_fail_closed(void)
{
  os_waitset ws;
  os_waitset_event ev;
  os_waitset_state wst;
  uint32_t cnt = 0u;

  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);

  /* === 1. UART: initial-readiness snapshot + live ISR + close-before-unbind +
   *        concurrent close() Fail-Closed (OS_CANCELLED) ===
   */
  {
    os_uart h = OS_UART_INVALID;
    os_waitset_uart w;
    os_uart_state ust;
    const uint8_t pre[4] = { 1u, 2u, 3u, 4u };
    const uint8_t live[2] = { 5u, 6u };

    os_uart_family_reset();
    memset(&g_uart_st, 0, sizeof(g_uart_st));
    memset(&g_uart_fc, 0, sizeof(g_uart_fc));
    memset(&g_uart_dd, 0, sizeof(g_uart_dd));
    memset(&g_uart_hw, 0, sizeof(g_uart_hw));
    g_uart_fc.initial_line.baudrate = 115200u;
    g_uart_fc.initial_line.data_bits = 8u;
    g_uart_fc.initial_line.parity = OS_UART_PARITY_NONE;
    g_uart_fc.initial_line.stop_half_bits = 2u;
    g_uart_fc.rx_ring = g_uart_ring;
    g_uart_fc.rx_ring_bytes = sizeof(g_uart_ring);
    g_uart_fc.rx_mode = OS_UART_RX_RAW;
    g_uart_fc.dma.tx_mode = OS_TRANSPORT_POLL;
    g_uart_fc.dma.rx_mode = OS_TRANSPORT_IRQ;
    g_uart_dd.name = "uart0";
    g_uart_dd.family = OS_FAMILY_UART;
    g_uart_dd.state = OS_DEVICE_STATE_READY;
    g_uart_dd.family_config = (uint8_t *)&g_uart_fc;
    g_uart_dd.runtime = (uint8_t *)&g_uart_st;
    g_uart_hw.base.ops = &g_m_uart_ops;
    g_uart_hw.port = (os_uart_register_device(&g_uart_dd, &g_uart_hw.base).code == OS_OK)
                     ? g_uart_hw.base.owner
                     : NULL;
    TEST_CHECK(g_uart_hw.port != NULL);

    TEST_CHECK(os_uart_open_device(&g_uart_dd, &h).code == OS_OK);
    /* Pre-inject data BEFORE bind() -> verifies rx_unread_bytes & initial snapshot */
    os_uart_backend_rx_push(g_uart_hw.port, pre, sizeof(pre), 0u);
    TEST_CHECK(os_uart_get_state(h, &ust).code == OS_OK);
    TEST_CHECK(ust.rx_unread_bytes == 4u);

    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_uart_bind(&ws, &w, h, OS_UART_EV_RX_READY, 1001u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_uart_bind(&ws, &w, h, OS_UART_EV_RX_READY, 1001u, 0u).code == OS_ALREADY_EXISTS);
    /* Initial readiness synthesized without any new ISR */
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(cnt == 1u && ev.source_kind == OS_FAMILY_UART && ev.user_key == 1001u &&
               ev.events == OS_UART_EV_RX_READY);
    /* Live ISR delivery */
    os_uart_backend_rx_push(g_uart_hw.port, live, sizeof(live), 0u);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(cnt == 1u && ev.source_kind == OS_FAMILY_UART && ev.events == OS_UART_EV_RX_READY);

    /* Close-before-unbind safety (after close returns, unbind succeeds & frees bound_count) */
    TEST_CHECK(os_uart_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_waitset_uart_unbind(&w).code == OS_OK);
    TEST_CHECK(!w.bound);
    TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK && wst.bound_count == 0u);

    /* Concurrent close() in-flight while unbind() is draining callback ->
     * os_uart_set_listener returns OS_CANCELLED -> unbind MUST Fail-Closed
     * without detaching entry or clearing w.bound! Also test ISR OS_INVALID_CONTEXT.
     */
    TEST_CHECK(nxsem_init(&g_cb_in_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&g_cb_rel_sem, 0, 0) == 0);

    TEST_CHECK(os_uart_open_device(&g_uart_dd, &h).code == OS_OK);
    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_uart_bind(&ws, &w, h, OS_UART_EV_RX_READY, 1002u, 0u).code == OS_OK);

    /* First verify ISR unbind fails closed with OS_INVALID_CONTEXT */
    g_host_in_isr = true;
    TEST_CHECK(os_waitset_uart_unbind(&w).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;
    TEST_CHECK(w.bound);
    TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK && wst.bound_count == 1u);

    /* Now exercise concurrent close() -> OS_CANCELLED Fail-Closed path */
    w.listener.on_event = blocking_uart_cb;
    {
      rx_push_thread_arg rxarg = { g_uart_hw.port };
      unbind_uart_thread_arg uarg = { &w, OS_RESULT_OK };
      close_thread_arg carg = { h, OS_RESULT_OK };
      test_thread_t rxth, uth, cth;

      /* 1. Enter blocking callback inside listener_slot */
      TEST_CHECK(test_thread_start(&rxth, rx_push_thread_fn, &rxarg));
      TEST_CHECK(nxsem_wait_uninterruptible(&g_cb_in_sem) == 0);

      /* 2. Start unbind() -> blocks in os_typed_listener_slot_drain_locked() */
      TEST_CHECK(test_thread_start(&uth, unbind_uart_thread_fn, &uarg));
      {
        uint64_t end = os_typed_now_ns() + UINT64_C(1000000000);
        bool listener_cleared = false;
        while (os_typed_now_ns() < end)
          {
            if (test_uart_listener_locked(g_uart_hw.port) == NULL)
              {
                listener_cleared = true;
                break;
              }
            test_sleep_ms(1u);
          }
        TEST_CHECK(listener_cleared);
      }

      /* 3. Start concurrent close() -> sets priv->session.closing = true */
      TEST_CHECK(test_thread_start(&cth, close_uart_thread_fn, &carg));
      {
        uint64_t end = os_typed_now_ns() + UINT64_C(1000000000);
        bool close_latched = false;
        while (os_typed_now_ns() < end)
          {
            if (os_uart_get_state(h, &ust).code == OS_NOT_FOUND)
              {
                close_latched = true;
                break;
              }
            test_sleep_ms(1u);
          }
        TEST_CHECK(close_latched);
      }

      /* 4. Release blocking callback -> unbind() wakes & observes closing -> OS_CANCELLED */
      TEST_CHECK(nxsem_post(&g_cb_rel_sem) == 0);
      TEST_CHECK(test_thread_join(rxth));
      TEST_CHECK(test_thread_join(uth));
      TEST_CHECK(test_thread_join(cth));

      TEST_CHECK(carg.res.code == OS_OK);
      TEST_CHECK(uarg.res.code == OS_CANCELLED);
      /* Fail-Closed invariants: w.bound MUST stay true & ws.bound_count MUST stay 1! */
      TEST_CHECK(w.bound);
      TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK && wst.bound_count == 1u);

      /* 5. Drain event synthesized by callback and retry unbind() after close() completed */
      (void)os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE);
      TEST_CHECK(os_waitset_uart_unbind(&w).code == OS_OK);
      TEST_CHECK(!w.bound);
      TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK && wst.bound_count == 0u);
    }

    (void)nxsem_destroy(&g_cb_in_sem);
    (void)nxsem_destroy(&g_cb_rel_sem);
  }

  /* === 2. CAN: rx_queued_frames + BUS_OFF initial snapshot & live ISR === */
  {
    os_can h = OS_CAN_INVALID;
    os_waitset_can w;
    os_can_frame f;
    os_can_state cst;

    os_can_family_reset();
    memset(&g_can_st, 0, sizeof(g_can_st));
    memset(&g_can_fc, 0, sizeof(g_can_fc));
    memset(&g_can_dd, 0, sizeof(g_can_dd));
    memset(&g_can_hw, 0, sizeof(g_can_hw));
    g_can_fc.nominal_bps = 500000u;
    g_can_fc.max_payload_bytes = 8u;
    g_can_fc.rx_ring_buf = g_can_hw.ring;
    g_can_fc.sw_rx_ring_frames = 8u;
    g_can_fc.initial_mode = OS_CAN_MODE_NORMAL;
    g_can_dd.name = "can0";
    g_can_dd.family = OS_FAMILY_CAN;
    g_can_dd.state = OS_DEVICE_STATE_READY;
    g_can_dd.family_config = (uint8_t *)&g_can_fc;
    g_can_dd.runtime = (uint8_t *)&g_can_st;
    g_can_hw.base.ops = &g_m_can_ops;
    g_can_hw.hw_bus_state = OS_CAN_STATE_BUS_OFF;
    TEST_CHECK(os_can_register_device(&g_can_dd, &g_can_hw.base).code == OS_OK);
    g_can_hw.dev = g_can_hw.base.owner;
    TEST_CHECK(g_can_hw.dev != NULL);

    TEST_CHECK(os_can_open_device(&g_can_dd, &h).code == OS_OK);
    memset(&f, 0, sizeof(f));
    f.id = 0x123u;
    f.len = 4u;
    os_can_backend_notify_rx(g_can_hw.dev, &f);
    TEST_CHECK(os_can_get_state(h, &cst).code == OS_OK && cst.rx_queued_frames == 1u);

    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_can_bind(&ws, &w, h,
                                   OS_CAN_EV_RX_READY | OS_CAN_EV_BUS_OFF,
                                   1002u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_CAN &&
               ev.events == (OS_CAN_EV_RX_READY | OS_CAN_EV_BUS_OFF));

    os_can_backend_notify_rx(g_can_hw.dev, &f);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_CAN && ev.events == OS_CAN_EV_RX_READY);

    TEST_CHECK(os_waitset_can_unbind(&w).code == OS_OK);
    TEST_CHECK(os_can_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 3. ADC Stream: queued_frames initial snapshot & live ISR === */
  {
    static os_memory_window adcs_win;
    static os_memory_topology adcs_topo;
    os_adc_stream h = OS_ADC_STREAM_INVALID;
    os_waitset_adc_stream w;
    os_adc_stream_state ast;

    os_adc_stream_family_reset();
    memset(&g_adcs_st, 0, sizeof(g_adcs_st));
    memset(&g_adcs_fc, 0, sizeof(g_adcs_fc));
    memset(&g_adcs_dd, 0, sizeof(g_adcs_dd));
    memset(&g_adcs_hw, 0, sizeof(g_adcs_hw));
    g_adcs_fc.resolution_bits = 12u;
    g_adcs_fc.channel_count = 2u;
    g_adcs_fc.full_scale_code = 4095u;
    g_adcs_fc.vref_uv = 3300000u;
    g_adcs_fc.actual_sample_hz = 10000u;
    g_adcs_fc.ring_frames = 16u;
    g_adcs_fc.dma_master_id = 1u;
    g_adcs_dd.name = "adcs0";
    g_adcs_dd.family = OS_FAMILY_ADC_STREAM;
    g_adcs_dd.state = OS_DEVICE_STATE_READY;
    g_adcs_dd.family_config = (uint8_t *)&g_adcs_fc;
    g_adcs_dd.runtime = (uint8_t *)&g_adcs_st;
    g_adcs_hw.base.ops = &g_m_adcs_ops;
    TEST_CHECK(os_adc_stream_register_device(&g_adcs_dd, &g_adcs_hw.base).code == OS_OK);
    g_adcs_hw.dev = g_adcs_hw.base.owner;
    TEST_CHECK(g_adcs_hw.dev != NULL);

    os_dma_reset();
    memset(&adcs_win, 0, sizeof(adcs_win));
    memset(&adcs_topo, 0, sizeof(adcs_topo));
    adcs_win.name = "WS_ADCS_RING";
    adcs_win.cpu_base = (uintptr_t)g_adcs_hw.ring;
    adcs_win.dma_base = (uintptr_t)g_adcs_hw.ring;
    adcs_win.size = sizeof(g_adcs_hw.ring);
    adcs_win.master_mask = UINT64_C(1) << 1;
    adcs_win.access = OS_MEMORY_ACCESS_RW;
    adcs_topo.windows = &adcs_win;
    adcs_topo.window_count = 1u;
    TEST_CHECK(os_dma_set_memory_topology(&adcs_topo).code == OS_OK);

    TEST_CHECK(os_adc_stream_open_device(&g_adcs_dd, &h).code == OS_OK);
    os_adc_stream_backend_notify_half(g_adcs_hw.dev, false);
    TEST_CHECK(os_adc_stream_get_state(h, &ast).code == OS_OK && ast.queued_frames == 8u);

    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_adc_stream_bind(&ws, &w, h, OS_ADC_STREAM_EV_DATA_READY,
                                          1003u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_ADC_STREAM && ev.events == OS_ADC_STREAM_EV_DATA_READY);

    os_adc_stream_backend_notify_half(g_adcs_hw.dev, true);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_ADC_STREAM && ev.events == OS_ADC_STREAM_EV_DATA_READY);

    TEST_CHECK(os_waitset_adc_stream_unbind(&w).code == OS_OK);
    TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 4. Input: initial snapshot (queued_events + faulted) & live submit === */
  {
    os_input h = OS_INPUT_INVALID;
    os_waitset_input w;
    os_input_event ie;

    os_input_family_reset();
    memset(&g_inp_st, 0, sizeof(g_inp_st));
    memset(&g_inp_fc, 0, sizeof(g_inp_fc));
    memset(&g_inp_dd, 0, sizeof(g_inp_dd));
    memset(&g_inp_hw, 0, sizeof(g_inp_hw));
    g_inp_fc.event_ring = g_inp_ring;
    g_inp_fc.event_ring_bytes = sizeof(g_inp_ring);
    g_inp_dd.name = "inp0";
    g_inp_dd.family = OS_FAMILY_INPUT;
    g_inp_dd.state = OS_DEVICE_STATE_READY;
    g_inp_dd.family_config = (uint8_t *)&g_inp_fc;
    g_inp_dd.runtime = (uint8_t *)&g_inp_st;
    g_inp_hw.base.ops = &g_m_input_ops;
    g_inp_hw.base.info.caps = OS_INPUT_CAP_KEY;
    g_inp_hw.base.info.kinds = OS_INPUT_KIND_BIT(OS_INPUT_KIND_KEY);
    TEST_CHECK(os_input_register_device(&g_inp_dd, &g_inp_hw.base).code == OS_OK);

    TEST_CHECK(os_input_open_device(&g_inp_dd, &h).code == OS_OK);
    memset(&ie, 0, sizeof(ie));
    ie.kind = OS_INPUT_KIND_KEY;
    ie.action = OS_INPUT_ACTION_DOWN;
    ie.code = 1u;
    os_input_backend_submit_event(g_inp_hw.base.owner, &ie);
    os_input_backend_report_error(g_inp_hw.base.owner, OS_INPUT_ERR_EV_FATAL);

    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_input_bind(&ws, &w, h, OS_INPUT_EV_DATA | OS_INPUT_EV_ERROR,
                                     1004u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_INPUT &&
               ev.events == (OS_INPUT_EV_DATA | OS_INPUT_EV_ERROR));

    os_input_backend_submit_event(g_inp_hw.base.owner, &ie);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_INPUT && ev.events == OS_INPUT_EV_DATA);

    TEST_CHECK(os_waitset_input_unbind(&w).code == OS_OK);
    TEST_CHECK(os_input_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 5, 6, 16. USB Dev Watch + USB Serial + USB Bulk (initial readiness + live) === */
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_serial ser_h = OS_USB_SERIAL_INVALID;
    os_usb_bulk bulk_h = OS_USB_BULK_INVALID;
    os_waitset_usb_dev_watch w_udev;
    os_waitset_usb_serial w_ser;
    os_waitset_usb_bulk w_bulk;
    os_usb_dev_state_info uinit;
    const uint8_t pkt[4] = { 'A', 'B', 'C', 'D' };

    os_usb_serial_family_reset();
    os_usb_bulk_family_reset();
    os_usb_dev_family_reset();

    memset(&g_udev_inst, 0, sizeof(g_udev_inst));
    memset(&g_udev_fc, 0, sizeof(g_udev_fc));
    memset(&g_udev_dd, 0, sizeof(g_udev_dd));
    memset(&g_udc_hw, 0, sizeof(g_udc_hw));
    g_udev_fc.device_desc.data = k_usb_dev_desc;
    g_udev_fc.device_desc.len = sizeof(k_usb_dev_desc);
    g_udev_fc.fs_config_desc.data = k_usb_cfg_desc;
    g_udev_fc.fs_config_desc.len = sizeof(k_usb_cfg_desc);
    g_udev_fc.string_table.data = k_usb_str_tbl;
    g_udev_fc.string_table.len = sizeof(k_usb_str_tbl);
    g_udev_fc.ep0_buf = g_ep0_buf;
    g_udev_fc.ep0_buf_bytes = sizeof(g_ep0_buf);
    g_udev_fc.setup_dma_buf = g_setup_buf;
    g_udev_fc.setup_dma_buf_bytes = sizeof(g_setup_buf);
    g_udev_fc.dma.tx_mode = OS_TRANSPORT_IRQ;
    g_udev_fc.dma.rx_mode = OS_TRANSPORT_IRQ;
    g_udev_fc.max_endpoints = 9u;
    g_udev_dd.name = "usb0";
    g_udev_dd.family = OS_FAMILY_USB_DEV;
    g_udev_dd.state = OS_DEVICE_STATE_READY;
    g_udev_dd.family_config = (uint8_t *)&g_udev_fc;
    g_udev_dd.runtime = (uint8_t *)&g_udev_inst;
    g_udc_hw.base.ops = &g_m_udc_ops;
    TEST_CHECK(os_usb_dev_register_device(&g_udev_dd, &g_udc_hw.base).code == OS_OK);
    g_udc_hw.port = g_udc_hw.base.owner;
    TEST_CHECK(g_udc_hw.port != NULL);

    memset(&g_user_inst, 0, sizeof(g_user_inst));
    memset(&g_user_fc, 0, sizeof(g_user_fc));
    memset(&g_user_dd, 0, sizeof(g_user_dd));
    g_user_fc.rx_ring_buf = g_ser_ring;
    g_user_fc.rx_ring_bytes = sizeof(g_ser_ring);
    g_user_fc.rx_pkt_buf = g_ser_pkt;
    g_user_fc.rx_pkt_bytes = sizeof(g_ser_pkt);
    g_user_fc.tx_buf = g_ser_tx;
    g_user_fc.tx_buf_bytes = sizeof(g_ser_tx);
    g_user_fc.fs_mps = 64u;
    g_user_fc.hs_mps = 64u;
    g_user_fc.first_interface = 0u;
    g_user_fc.interface_count = 2u;
    g_user_fc.ep_int_in = 1u;
    g_user_fc.ep_bulk_in = 2u;
    g_user_fc.ep_bulk_out = 2u;
    g_user_dd.name = "usb_ser0";
    g_user_dd.family = OS_FAMILY_USB_SERIAL;
    g_user_dd.parent = &g_udev_dd;
    g_user_dd.state = OS_DEVICE_STATE_READY;
    g_user_dd.family_config = (uint8_t *)&g_user_fc;
    g_user_dd.runtime = (uint8_t *)&g_user_inst;
    TEST_CHECK(os_usb_serial_driver.probe(&g_user_dd, NULL).code == OS_OK);

    memset(&g_ubulk_inst, 0, sizeof(g_ubulk_inst));
    memset(&g_ubulk_fc, 0, sizeof(g_ubulk_fc));
    memset(&g_ubulk_dd, 0, sizeof(g_ubulk_dd));
    g_ubulk_fc.rx_buf = g_blk_rx;
    g_ubulk_fc.rx_buf_bytes = sizeof(g_blk_rx);
    g_ubulk_fc.tx_buf = g_blk_tx;
    g_ubulk_fc.tx_buf_bytes = sizeof(g_blk_tx);
    g_ubulk_fc.fs_mps = 64u;
    g_ubulk_fc.hs_mps = 64u;
    g_ubulk_fc.first_interface = 2u;
    g_ubulk_fc.ep_bulk_in = 3u;
    g_ubulk_fc.ep_bulk_out = 3u;
    g_ubulk_dd.name = "usb_bulk0";
    g_ubulk_dd.family = OS_FAMILY_USB_BULK;
    g_ubulk_dd.parent = &g_udev_dd;
    g_ubulk_dd.state = OS_DEVICE_STATE_READY;
    g_ubulk_dd.family_config = (uint8_t *)&g_ubulk_fc;
    g_ubulk_dd.runtime = (uint8_t *)&g_ubulk_inst;
    TEST_CHECK(os_usb_bulk_driver.probe(&g_ubulk_dd, NULL).code == OS_OK);

    /* Bind usb_dev_watch via device before connect -> captures initial state & live RESET/CONFIGURED */
    memset(&w_udev, 0, sizeof(w_udev));
    TEST_CHECK(os_waitset_usb_dev_watch_bind_device(&ws, &w_udev, &g_udev_dd,
                                                    OS_USB_DEV_EV_RESET | OS_USB_DEV_EV_CONFIGURED,
                                                    1016u, 0u, &uinit).code == OS_OK);
    TEST_CHECK(!uinit.soft_connected);

    TEST_CHECK(os_usb_dev_open_device(&g_udev_dd, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(g_udc_hw.port, OS_USB_SPEED_FULL);
    udc_send_setup_no_data(&g_udc_hw, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u);
    udc_send_setup_no_data(&g_udc_hw, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u);

    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_USB_DEV &&
               ev.events == (OS_USB_DEV_EV_RESET | OS_USB_DEV_EV_CONFIGURED));

    /* Pre-inject RX packets on usb_serial & usb_bulk BEFORE bind() to verify initial snapshots */
    TEST_CHECK(os_usb_serial_open_device(&g_user_dd, &ser_h).code == OS_OK);
    TEST_CHECK(os_usb_bulk_open_device(&g_ubulk_dd, &bulk_h).code == OS_OK);
    TEST_CHECK(udc_inject_out(&g_udc_hw, 2u, pkt, sizeof(pkt)));
    TEST_CHECK(udc_inject_out(&g_udc_hw, 3u, pkt, sizeof(pkt)));

    memset(&w_ser, 0, sizeof(w_ser));
    TEST_CHECK(os_waitset_usb_serial_bind(&ws, &w_ser, ser_h, OS_USB_SERIAL_EV_RX_READY,
                                          1005u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_USB_SERIAL && ev.events == OS_USB_SERIAL_EV_RX_READY);

    memset(&w_bulk, 0, sizeof(w_bulk));
    TEST_CHECK(os_waitset_usb_bulk_bind(&ws, &w_bulk, bulk_h, OS_USB_BULK_EV_RX_READY,
                                        1006u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_USB_BULK && ev.events == OS_USB_BULK_EV_RX_READY);

    TEST_CHECK(os_waitset_usb_serial_unbind(&w_ser).code == OS_OK);
    TEST_CHECK(os_waitset_usb_bulk_unbind(&w_bulk).code == OS_OK);
    TEST_CHECK(os_waitset_usb_dev_watch_unbind(&w_udev).code == OS_OK);
    TEST_CHECK(os_usb_serial_close(ser_h, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_usb_bulk_close(bulk_h, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 7. RTC: latched initial alarm snapshot + live alarm === */
  {
    os_rtc h = OS_RTC_INVALID;
    os_waitset_rtc w;
    os_rtc_alarm_config acfg;

    os_rtc_family_reset();
    memset(&g_rtc_st, 0, sizeof(g_rtc_st));
    memset(&g_rtc_fc, 0, sizeof(g_rtc_fc));
    memset(&g_rtc_dd, 0, sizeof(g_rtc_dd));
    memset(&g_rtc_hw, 0, sizeof(g_rtc_hw));
    g_rtc_dd.name = "rtc0";
    g_rtc_dd.family = OS_FAMILY_RTC;
    g_rtc_dd.state = OS_DEVICE_STATE_READY;
    g_rtc_dd.family_config = (uint8_t *)&g_rtc_fc;
    g_rtc_dd.runtime = (uint8_t *)&g_rtc_st;
    g_rtc_hw.base.ops = &g_m_rtc_ops;
    g_rtc_hw.base.info.caps = OS_RTC_CAP_ALARM;
    g_rtc_hw.base.info.alarm_count = 2u;
    g_rtc_hw.base.info.min_year = 2000u;
    g_rtc_hw.base.info.max_year = 2099u;
    g_rtc_hw.base.initial_calendar_valid = true;
    g_rtc_hw.now.year = 2026u; g_rtc_hw.now.month = 12u; g_rtc_hw.now.day = 8u;
    TEST_CHECK(os_rtc_register_device(&g_rtc_dd, &g_rtc_hw.base).code == OS_OK);

    TEST_CHECK(os_rtc_open_device(&g_rtc_dd, &h).code == OS_OK);
    memset(&acfg, 0, sizeof(acfg));
    acfg.mode = OS_RTC_ALARM_MATCH;
    acfg.match_mask = OS_RTC_MATCH_SECOND;
    acfg.time = g_rtc_hw.now;
    TEST_CHECK(os_rtc_set_alarm(h, 0u, &acfg, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_rtc_set_alarm(h, 1u, &acfg, OS_DEADLINE_MS(500u)).code == OS_OK);
    /* Fire alarm 0 BEFORE bind() -> verifies latched initial snapshot */
    os_rtc_backend_on_alarm(&g_rtc_hw.base, 0u);

    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_rtc_bind(&ws, &w, h, OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1,
                                   1007u, 0u).code == OS_OK);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_RTC && ev.events == OS_RTC_EV_ALARM_0);

    /* Live alarm 1 */
    os_rtc_backend_on_alarm(&g_rtc_hw.base, 1u);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_RTC && ev.events == OS_RTC_EV_ALARM_1);

    TEST_CHECK(os_waitset_rtc_unbind(&w).code == OS_OK);
    TEST_CHECK(os_rtc_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 8. GPIO: live edge === */
  {
    os_gpio h = OS_GPIO_INVALID;
    os_waitset_gpio w;

    os_gpio_family_reset();
    memset(&g_gpio_st, 0, sizeof(g_gpio_st));
    memset(&g_gpio_fc, 0, sizeof(g_gpio_fc));
    memset(&g_gpio_dd, 0, sizeof(g_gpio_dd));
    memset(&g_gpio_hw, 0, sizeof(g_gpio_hw));
    g_gpio_fc.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
    g_gpio_fc.initial_direction = OS_GPIO_DIR_INPUT;
    g_gpio_dd.name = "key0";
    g_gpio_dd.family = OS_FAMILY_GPIO;
    g_gpio_dd.state = OS_DEVICE_STATE_READY;
    g_gpio_dd.family_config = (uint8_t *)&g_gpio_fc;
    g_gpio_dd.runtime = (uint8_t *)&g_gpio_st;
    g_gpio_hw.base.ops = &g_m_gpio_ops;
    TEST_CHECK(os_gpio_register_device(&g_gpio_dd, &g_gpio_hw.base).code == OS_OK);
    g_gpio_hw.dev = g_gpio_hw.base.owner;
    TEST_CHECK(g_gpio_hw.dev != NULL);

    TEST_CHECK(os_gpio_open_device(&g_gpio_dd, &h).code == OS_OK);
    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_gpio_bind(&ws, &w, h, OS_GPIO_EDGE_BOTH, 1008u, 0u).code == OS_OK);
    g_gpio_hw.high = true;
    os_gpio_backend_irq_event(g_gpio_hw.dev, OS_GPIO_PHYS_EDGE_NONE, true);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_GPIO && ev.events == OS_GPIO_EDGE_ACTIVATE);

    TEST_CHECK(os_waitset_gpio_unbind(&w).code == OS_OK);
    TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 9. Timer: live expire === */
  {
    os_timer h = OS_TIMER_INVALID;
    os_waitset_timer w;

    os_timer_family_reset();
    memset(&g_tim_st, 0, sizeof(g_tim_st));
    memset(&g_tim_fc, 0, sizeof(g_tim_fc));
    memset(&g_tim_dd, 0, sizeof(g_tim_dd));
    memset(&g_tim_hw, 0, sizeof(g_tim_hw));
    g_tim_fc.mode = OS_TIMER_MODE_PERIODIC;
    g_tim_fc.initial_period_ns = UINT64_C(1000000);
    g_tim_dd.name = "tim0";
    g_tim_dd.family = OS_FAMILY_TIMER;
    g_tim_dd.state = OS_DEVICE_STATE_READY;
    g_tim_dd.family_config = (uint8_t *)&g_tim_fc;
    g_tim_dd.runtime = (uint8_t *)&g_tim_st;
    g_tim_hw.base.ops = &g_m_tim_ops;
    g_tim_hw.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
    g_tim_hw.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
    g_tim_hw.base.info.timer_clk_hz = 1000000u;
    g_tim_hw.base.info.tick_hz = 1000000u;
    g_tim_hw.base.info.counter_bits = 32u;
    TEST_CHECK(os_timer_register_device(&g_tim_dd, &g_tim_hw.base).code == OS_OK);

    TEST_CHECK(os_timer_open_device(&g_tim_dd, &h).code == OS_OK);
    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_timer_bind(&ws, &w, h, OS_TIMER_EV_EXPIRE, 1009u, 0u).code == OS_OK);
    TEST_CHECK(os_timer_start(h).code == OS_OK);
    os_timer_hw_notify_expire(&g_tim_hw.base, false);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_TIMER && ev.events == OS_TIMER_EV_EXPIRE);

    TEST_CHECK(os_waitset_timer_unbind(&w).code == OS_OK);
    TEST_CHECK(os_timer_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 10. WDT: pre-timeout warning === */
  {
    os_wdt h = OS_WDT_INVALID;
    os_waitset_wdt w;
    os_wdt_config wcfg = { 1000000u, 0u, 100000u };

    os_wdt_family_reset();
    memset(&g_wdt_st, 0, sizeof(g_wdt_st));
    memset(&g_wdt_fc, 0, sizeof(g_wdt_fc));
    memset(&g_wdt_dd, 0, sizeof(g_wdt_dd));
    memset(&g_wdt_hw, 0, sizeof(g_wdt_hw));
    g_wdt_dd.name = "wdt0";
    g_wdt_dd.family = OS_FAMILY_WDT;
    g_wdt_dd.state = OS_DEVICE_STATE_READY;
    g_wdt_dd.family_config = (uint8_t *)&g_wdt_fc;
    g_wdt_dd.runtime = (uint8_t *)&g_wdt_st;
    g_wdt_hw.base.ops = &g_m_wdt_ops;
    g_wdt_hw.base.info.min_timeout_us = 1000u;
    g_wdt_hw.base.info.max_timeout_us = 10000000u;
    g_wdt_hw.base.info.clock_hz = 32000u;
    g_wdt_hw.base.info.caps = OS_WDT_CAP_PRETIMEOUT_IRQ | OS_WDT_CAP_STOPPABLE;
    TEST_CHECK(os_wdt_register_device(&g_wdt_dd, &g_wdt_hw.base).code == OS_OK);

    TEST_CHECK(os_wdt_open_device(&g_wdt_dd, &h).code == OS_OK);
    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_wdt_bind(&ws, &w, h, 1010u, 0u).code == OS_OK);
    TEST_CHECK(os_wdt_start(h, &wcfg).code == OS_OK);
    os_wdt_backend_on_pretimeout(&g_wdt_hw.base);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_WDT && ev.events == OS_WAITSET_WDT_EV_PRETIMEOUT);

    TEST_CHECK(os_wdt_stop(h).code == OS_OK);
    TEST_CHECK(os_waitset_wdt_unbind(&w).code == OS_OK);
    TEST_CHECK(os_wdt_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 11. DAC: DMA stream half/complete event === */
  {
    os_dac h = OS_DAC_INVALID;
    os_waitset_dac w;

    os_dac_family_reset();
    memset(&g_dac_st, 0, sizeof(g_dac_st));
    memset(&g_dac_fc, 0, sizeof(g_dac_fc));
    memset(&g_dac_dd, 0, sizeof(g_dac_dd));
    memset(&g_dac_hw, 0, sizeof(g_dac_hw));
    g_dac_fc.full_scale_code = 4095u;
    g_dac_fc.vref_mv = 3300u;
    g_dac_fc.stream_sample_hz = 10000u;
    g_dac_fc.max_stream_samples = 64u;
    g_dac_fc.caps = OS_DAC_CAP_DMA_STREAM;
    g_dac_fc.resolution_bits = 12u;
    g_dac_fc.channel_count = 1u;
    g_dac_fc.stream_channel_mask = 1u;
    g_dac_fc.dma_master_id = 1u;
    g_dac_dd.name = "dac0";
    g_dac_dd.family = OS_FAMILY_DAC;
    g_dac_dd.state = OS_DEVICE_STATE_READY;
    g_dac_dd.family_config = (uint8_t *)&g_dac_fc;
    g_dac_dd.runtime = (uint8_t *)&g_dac_st;
    g_dac_hw.base.ops = &g_m_dac_ops;
    TEST_CHECK(os_dac_register_device(&g_dac_dd, &g_dac_hw.base).code == OS_OK);
    g_dac_hw.dev = g_dac_hw.base.owner;
    TEST_CHECK(g_dac_hw.dev != NULL);

    TEST_CHECK(os_dac_open_device(&g_dac_dd, &h).code == OS_OK);
    {
      static _Alignas(32) uint16_t dac_buf[16];
      static os_memory_window dac_win;
      static os_memory_topology dac_topo;

      os_dma_reset();
      memset(&dac_win, 0, sizeof(dac_win));
      memset(&dac_topo, 0, sizeof(dac_topo));
      dac_win.name = "WS_DAC_BUF";
      dac_win.cpu_base = (uintptr_t)dac_buf;
      dac_win.dma_base = (uintptr_t)dac_buf;
      dac_win.size = sizeof(dac_buf);
      dac_win.master_mask = UINT64_C(1) << 1;
      dac_win.access = OS_MEMORY_ACCESS_RW;
      dac_topo.windows = &dac_win;
      dac_topo.window_count = 1u;
      TEST_CHECK(os_dma_set_memory_topology(&dac_topo).code == OS_OK);
      memset(&w, 0, sizeof(w));
      TEST_CHECK(os_waitset_dac_bind(&ws, &w, h, OS_DAC_EV_HALF_COMPLETE | OS_DAC_EV_COMPLETE,
                                     1011u, 0u).code == OS_OK);
      TEST_CHECK(os_dac_stream_start_u16(h, 0u, dac_buf, 16u,
                                         OS_DAC_STREAM_CIRCULAR).code == OS_OK);
    }
    os_dac_backend_notify_stream_event(g_dac_hw.dev, OS_DAC_EV_HALF_COMPLETE);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_DAC && ev.events == OS_DAC_EV_HALF_COMPLETE);

    TEST_CHECK(os_dac_stream_stop(h, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_waitset_dac_unbind(&w).code == OS_OK);
    TEST_CHECK(os_dac_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 12. Display: VSYNC event === */
  {
    os_display h = OS_DISPLAY_INVALID;
    os_waitset_display w;

    os_display_family_reset();
    memset(&g_disp_st, 0, sizeof(g_disp_st));
    memset(&g_disp_fc, 0, sizeof(g_disp_fc));
    memset(&g_disp_dd, 0, sizeof(g_disp_dd));
    memset(&g_disp_hw, 0, sizeof(g_disp_hw));
    g_disp_dd.name = "disp0";
    g_disp_dd.family = OS_FAMILY_DISPLAY;
    g_disp_dd.state = OS_DEVICE_STATE_READY;
    g_disp_dd.family_config = (uint8_t *)&g_disp_fc;
    g_disp_dd.runtime = (uint8_t *)&g_disp_st;
    g_disp_hw.base.ops = &g_m_disp_ops;
    g_disp_hw.base.info.width = 320u;
    g_disp_hw.base.info.height = 240u;
    g_disp_hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
    g_disp_hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
    g_disp_hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
    g_disp_hw.base.info.fb_align_bytes = 32u;
    g_disp_hw.base.info.max_layers = 1u;
    TEST_CHECK(os_display_register_device(&g_disp_dd, &g_disp_hw.base).code == OS_OK);

    TEST_CHECK(os_display_open_device(&g_disp_dd, &h).code == OS_OK);
    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_display_bind(&ws, &w, h, OS_DISPLAY_EV_VSYNC, 1012u, 0u).code == OS_OK);
    os_display_backend_on_vsync(&g_disp_hw.base);
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_DISPLAY && ev.events == OS_DISPLAY_EV_VSYNC);

    TEST_CHECK(os_waitset_display_unbind(&w).code == OS_OK);
    TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 13. Ethernet: PHY link up/down === */
  {
    os_eth h = OS_ETH_INVALID;
    os_waitset_eth w;
    os_phy_info pinfo = { 0u, 0x0007C0F1u, 100u };

    os_eth_family_reset();
    memset(&g_eth_st, 0, sizeof(g_eth_st));
    memset(&g_eth_fc, 0, sizeof(g_eth_fc));
    memset(&g_eth_dd, 0, sizeof(g_eth_dd));
    memset(&g_eth_hw, 0, sizeof(g_eth_hw));
    memset(&g_phy_hw, 0, sizeof(g_phy_hw));
    g_eth_fc.netif_prefix = "eth";
    g_eth_fc.mtu = 1500u;
    g_eth_fc.tx_desc_count = 4u;
    g_eth_fc.rx_desc_count = 4u;
    g_eth_dd.name = "eth0";
    g_eth_dd.family = OS_FAMILY_ETH;
    g_eth_dd.state = OS_DEVICE_STATE_READY;
    g_eth_dd.family_config = (uint8_t *)&g_eth_fc;
    g_eth_dd.runtime = (uint8_t *)&g_eth_st;
    memcpy(g_eth_hw.mac, k_test_mac, 6u);
    g_eth_hw.base.ops = &g_m_eth_ops;
    TEST_CHECK(os_eth_register_device(&g_eth_dd, &g_eth_hw.base).code == OS_OK);
    g_eth_hw.dev = g_eth_hw.base.owner;
    TEST_CHECK(g_eth_hw.dev != NULL);
    g_phy_hw.base.ops = &g_m_phy_ops;
    TEST_CHECK(os_eth_attach_phy(g_eth_hw.dev, &g_phy_hw.base, &pinfo).code == OS_OK);

    TEST_CHECK(os_eth_open_device(&g_eth_dd, &h).code == OS_OK);
    memset(&w, 0, sizeof(w));
    TEST_CHECK(os_waitset_eth_bind(&ws, &w, h, OS_ETH_EV_ALL, 1013u, 0u).code == OS_OK);
    TEST_CHECK(os_netdev_bridge_host_ifup(&g_eth_hw.dev->bridge) == 0);
    g_phy_hw.desired.link_up = true;
    g_phy_hw.desired.full_duplex = true;
    g_phy_hw.desired.speed_mbps = 100u;
    TEST_CHECK(os_host_lpwork_pump_once(g_eth_hw.dev));
    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_ETH && ev.events == OS_ETH_EV_LINK_UP);

    TEST_CHECK(os_waitset_eth_unbind(&w).code == OS_OK);
    TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 14. USB Net: NCM link up/down === */
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_net unet_h = OS_USB_NET_INVALID;
    os_waitset_usb_net w_net;

    os_usb_net_family_reset();
    os_usb_dev_family_reset();
    memset(&g_udev_inst, 0, sizeof(g_udev_inst));
    memset(&g_udc_hw, 0, sizeof(g_udc_hw));
    g_udc_hw.base.ops = &g_m_udc_ops;
    TEST_CHECK(os_usb_dev_register_device(&g_udev_dd, &g_udc_hw.base).code == OS_OK);
    g_udc_hw.port = g_udc_hw.base.owner;
    TEST_CHECK(g_udc_hw.port != NULL);

    memset(&g_unet_inst, 0, sizeof(g_unet_inst));
    memset(&g_unet_fc, 0, sizeof(g_unet_fc));
    memset(&g_unet_dd, 0, sizeof(g_unet_dd));
    g_unet_fc.netif_prefix = "usb";
    g_unet_fc.mac.data = k_test_mac;
    g_unet_fc.mac.len = sizeof(k_test_mac);
    g_unet_fc.ntb_rx_buf = g_ncm_rx;
    g_unet_fc.ntb_rx_bytes = sizeof(g_ncm_rx);
    g_unet_fc.ntb_tx_buf = g_ncm_tx;
    g_unet_fc.ntb_tx_bytes = sizeof(g_ncm_tx);
    g_unet_fc.notify_buf = g_ncm_notif;
    g_unet_fc.notify_buf_bytes = sizeof(g_ncm_notif);
    g_unet_fc.ntb_in_max_bytes = 2048u;
    g_unet_fc.ntb_out_max_bytes = 2048u;
    g_unet_fc.fs_mps = 64u;
    g_unet_fc.hs_mps = 64u;
    g_unet_fc.first_interface = 0u;
    g_unet_fc.interface_count = 2u;
    g_unet_fc.ep_int_in = 1u;
    g_unet_fc.ep_bulk_in = 2u;
    g_unet_fc.ep_bulk_out = 2u;
    g_unet_dd.name = "usb_net0";
    g_unet_dd.family = OS_FAMILY_USB_NET;
    g_unet_dd.parent = &g_udev_dd;
    g_unet_dd.state = OS_DEVICE_STATE_READY;
    g_unet_dd.family_config = (uint8_t *)&g_unet_fc;
    g_unet_dd.runtime = (uint8_t *)&g_unet_inst;
    TEST_CHECK(os_usb_net_driver.probe(&g_unet_dd, NULL).code == OS_OK);

    TEST_CHECK(os_usb_net_open_device(&g_unet_dd, &unet_h).code == OS_OK);
    memset(&w_net, 0, sizeof(w_net));
    TEST_CHECK(os_waitset_usb_net_bind(&ws, &w_net, unet_h, OS_USB_NET_EV_ALL, 1014u, 0u).code == OS_OK);

    TEST_CHECK(os_usb_dev_open_device(&g_udev_dd, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(g_udc_hw.port, OS_USB_SPEED_FULL);
    udc_send_setup_no_data(&g_udc_hw, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u);
    udc_send_setup_no_data(&g_udc_hw, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u);
    /* SET_INTERFACE(Data IF = 1, Alt = 1) activates NCM link -> OS_USB_NET_EV_LINK_UP */
    udc_send_setup_no_data(&g_udc_hw, 0x01u, OS_USB_REQ_SET_INTERFACE, 1u, 1u);

    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_USB_NET && ev.events == OS_USB_NET_EV_LINK_UP);

    TEST_CHECK(os_waitset_usb_net_unbind(&w_net).code == OS_OK);
    TEST_CHECK(os_usb_net_close(unet_h, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  /* === 15. USB MSC + 17a/17b. Block Session & Block Watch === */
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_msc umsc_h = OS_USB_MSC_INVALID;
    os_block blk_h = OS_BLOCK_INVALID;
    os_waitset_usb_msc w_msc;
    os_waitset_block w_blk;
    os_waitset_block_watch w_bwatch;

    os_block_family_reset();
    os_usb_msc_family_reset();
    os_usb_dev_family_reset();

    memset(&g_blk_st, 0, sizeof(g_blk_st));
    memset(&g_blk_fc, 0, sizeof(g_blk_fc));
    memset(&g_blk_dd, 0, sizeof(g_blk_dd));
    memset(&g_blk_hw, 0, sizeof(g_blk_hw));
    g_blk_fc.max_hz = 25000000u;
    g_blk_dd.name = "blk0";
    g_blk_dd.family = OS_FAMILY_BLOCK;
    g_blk_dd.state = OS_DEVICE_STATE_READY;
    g_blk_dd.family_config = (uint8_t *)&g_blk_fc;
    g_blk_dd.runtime = (uint8_t *)&g_blk_st;
    g_blk_hw.base.ops = &g_m_blk_ops;
    g_blk_hw.present = true;
    g_blk_hw.gen = 1u;
    TEST_CHECK(os_block_register_device(&g_blk_dd, &g_blk_hw.base).code == OS_OK);
    g_blk_hw.port = g_blk_hw.base.owner;
    TEST_CHECK(g_blk_hw.port != NULL);

    /* 17a. Block exclusive session + 17b. Block non-exclusive media watch */
    TEST_CHECK(os_block_open_device(&g_blk_dd, &blk_h).code == OS_OK);
    memset(&w_blk, 0, sizeof(w_blk));
    memset(&w_bwatch, 0, sizeof(w_bwatch));
    TEST_CHECK(os_waitset_block_bind(&ws, &w_blk, blk_h, OS_BLOCK_EV_IO_ERROR,
                                     1017u, 0u).code == OS_OK);
    {
      os_block_media_state dev_init;
      memset(&dev_init, 0xAA, sizeof(dev_init));
      TEST_CHECK(os_waitset_block_watch_bind_device(&ws, &w_bwatch, &g_blk_dd,
                                                    OS_BLOCK_EV_MEDIA_REMOVED,
                                                    1018u, 0u,
                                                    &dev_init).code == OS_OK);
      TEST_CHECK(dev_init.present && !dev_init.vfs_mounted);
    }

    os_block_backend_notify_event(g_blk_hw.port, OS_BLOCK_EV_IO_ERROR);
    os_block_backend_notify_event(g_blk_hw.port, OS_BLOCK_EV_MEDIA_REMOVED);

    {
      os_waitset_event bevs[2];
      TEST_CHECK(os_waitset_wait(&ws, bevs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
      TEST_CHECK(cnt == 2u);
      TEST_CHECK(bevs[0].source_kind == OS_FAMILY_BLOCK && bevs[0].user_key == 1017u &&
                 bevs[0].events == OS_BLOCK_EV_IO_ERROR);
      TEST_CHECK(bevs[1].source_kind == OS_FAMILY_BLOCK && bevs[1].user_key == 1018u &&
                 bevs[1].events == OS_BLOCK_EV_MEDIA_REMOVED);
    }

    TEST_CHECK(os_waitset_block_unbind(&w_blk).code == OS_OK);
    TEST_CHECK(os_waitset_block_watch_unbind(&w_bwatch).code == OS_OK);
    TEST_CHECK(os_block_close(blk_h, OS_DEADLINE_MS(500u)).code == OS_OK);

    /* 17b-alias & path: verify by-value alias storage and out_initial capture */
    TEST_CHECK(boot_fdt_block_alias() == 0);
    {
      os_waitset_block_watch w_al;
      os_waitset_block_watch w_pth;
      os_block_media_state m_init;

      memset(&w_al, 0, sizeof(w_al));
      memset(&m_init, 0, sizeof(m_init));
      {
        /* Stack-local alias goes out of scope immediately after bind (by-value test) */
        os_block_alias local_alias = { "sdcard", false };
        TEST_CHECK(os_waitset_block_watch_bind(&ws, &w_al, &local_alias,
                                               OS_BLOCK_EV_MEDIA_INSERTED,
                                               1019u, 0u, &m_init).code == OS_OK);
      }
      TEST_CHECK(m_init.present);

      memset(&w_pth, 0, sizeof(w_pth));
      memset(&m_init, 0, sizeof(m_init));
      TEST_CHECK(os_waitset_block_watch_bind_path(&ws, &w_pth, "/dev/typed/blk0",
                                                  OS_BLOCK_EV_MEDIA_INSERTED,
                                                  1020u, 0u, &m_init).code == OS_OK);
      TEST_CHECK(m_init.present);

      os_block_backend_notify_event(g_blk_hw.port, OS_BLOCK_EV_MEDIA_INSERTED);
      {
        os_waitset_event wevs[2];
        TEST_CHECK(os_waitset_wait(&ws, wevs, 2u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
        TEST_CHECK(cnt == 2u);
        TEST_CHECK(wevs[0].source_kind == OS_FAMILY_BLOCK && wevs[0].events == OS_BLOCK_EV_MEDIA_INSERTED);
        TEST_CHECK(wevs[1].source_kind == OS_FAMILY_BLOCK && wevs[1].events == OS_BLOCK_EV_MEDIA_INSERTED);
      }

      TEST_CHECK(os_waitset_block_watch_unbind(&w_al).code == OS_OK);
      TEST_CHECK(os_waitset_block_watch_unbind(&w_pth).code == OS_OK);
      os_platform_reset();
    }

    /* 15. USB MSC: DISCONNECTED event on host disconnect */
    memset(&g_udev_inst, 0, sizeof(g_udev_inst));
    memset(&g_udc_hw, 0, sizeof(g_udc_hw));
    g_udc_hw.base.ops = &g_m_udc_ops;
    TEST_CHECK(os_usb_dev_register_device(&g_udev_dd, &g_udc_hw.base).code == OS_OK);
    g_udc_hw.port = g_udc_hw.base.owner;
    TEST_CHECK(g_udc_hw.port != NULL);

    memset(&g_umsc_inst, 0, sizeof(g_umsc_inst));
    memset(&g_umsc_fc, 0, sizeof(g_umsc_fc));
    memset(&g_umsc_dd, 0, sizeof(g_umsc_dd));
    g_umsc_fc.vendor_str = "ICS";
    g_umsc_fc.product_str = "WAITSET";
    g_umsc_fc.revision_str = "1.0";
    g_umsc_fc.io_buf = g_msc_io;
    g_umsc_fc.io_buf_bytes = sizeof(g_msc_io);
    g_umsc_fc.cbw_csw_buf = g_msc_cbw;
    g_umsc_fc.cbw_csw_bytes = sizeof(g_msc_cbw);
    g_umsc_fc.fs_mps = 64u;
    g_umsc_fc.hs_mps = 64u;
    g_umsc_fc.first_interface = 0u;
    g_umsc_fc.ep_bulk_in = 1u;
    g_umsc_fc.ep_bulk_out = 1u;
    g_umsc_dd.name = "usb_msc0";
    g_umsc_dd.family = OS_FAMILY_USB_MSC;
    g_umsc_dd.parent = &g_udev_dd;
    g_umsc_dd.state = OS_DEVICE_STATE_READY;
    g_umsc_dd.family_config = (uint8_t *)&g_umsc_fc;
    g_umsc_dd.runtime = (uint8_t *)&g_umsc_inst;
    TEST_CHECK(os_usb_msc_driver.probe(&g_umsc_dd, NULL).code == OS_OK);

    TEST_CHECK(os_usb_msc_open_device(&g_umsc_dd, &umsc_h).code == OS_OK);
    memset(&w_msc, 0, sizeof(w_msc));
    TEST_CHECK(os_waitset_usb_msc_bind(&ws, &w_msc, umsc_h, OS_USB_MSC_EV_ALL,
                                       1015u, 0u).code == OS_OK);

    TEST_CHECK(os_usb_dev_open_device(&g_udev_dd, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(g_udc_hw.port, OS_USB_SPEED_FULL);
    udc_send_setup_no_data(&g_udc_hw, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u);
    udc_send_setup_no_data(&g_udc_hw, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u);
    os_usb_udc_on_disconnect(g_udc_hw.port);

    TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    TEST_CHECK(ev.source_kind == OS_FAMILY_USB_MSC && ev.events == OS_USB_MSC_EV_DISCONNECTED);

    TEST_CHECK(os_waitset_usb_msc_unbind(&w_msc).code == OS_OK);
    TEST_CHECK(os_usb_msc_close(umsc_h, OS_DEADLINE_MS(500u)).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  }

  TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK);
  TEST_CHECK(wst.bound_count == 0u && wst.active_waiters == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * WS-T11b: Vector A regression — close() latches closing=true FIRST while
 *          ISR callback is blocked in listener_slot, THEN worker calls
 *          os_waitset_uart_unbind(&w) -> MUST block draining active callback
 *          (zero premature return / zero UAF), then fail closed with
 *          OS_CANCELLED (keeping w.bound == true & bound_count == 1) until
 *          close() joins!
 * =========================================================================
 */

typedef struct unbind_uart_probe_arg
{
  os_waitset_uart *w;
  os_result        res;
  atomic_bool      started;
  atomic_bool      done;
} unbind_uart_probe_arg;

static test_thread_ret_t TEST_THREAD_CALL unbind_uart_probe_fn(void *p)
{
  unbind_uart_probe_arg *a = (unbind_uart_probe_arg *)p;
  atomic_store(&a->started, true);
  a->res = os_waitset_uart_unbind(a->w);
  atomic_store(&a->done, true);
  return TEST_THREAD_RET_ZERO;
}

static int test_ws_t11b_vector_a_close_before_unbind_fail_closed(void)
{
  os_waitset ws;
  os_waitset_event ev;
  os_waitset_state wst;
  os_uart h = OS_UART_INVALID;
  os_waitset_uart w;
  os_uart_state ust;
  uint32_t cnt = 0u;
  rx_push_thread_arg rxarg;
  close_thread_arg carg;
  unbind_uart_probe_arg uarg;
  test_thread_t rxth;
  test_thread_t cth;
  test_thread_t uth;

  os_uart_family_reset();
  memset(&g_uart_st, 0, sizeof(g_uart_st));
  memset(&g_uart_fc, 0, sizeof(g_uart_fc));
  memset(&g_uart_dd, 0, sizeof(g_uart_dd));
  memset(&g_uart_hw, 0, sizeof(g_uart_hw));
  g_uart_fc.initial_line.baudrate = 115200u;
  g_uart_fc.initial_line.data_bits = 8u;
  g_uart_fc.initial_line.parity = OS_UART_PARITY_NONE;
  g_uart_fc.initial_line.stop_half_bits = 2u;
  g_uart_fc.rx_ring = g_uart_ring;
  g_uart_fc.rx_ring_bytes = sizeof(g_uart_ring);
  g_uart_fc.rx_mode = OS_UART_RX_RAW;
  g_uart_fc.dma.tx_mode = OS_TRANSPORT_POLL;
  g_uart_fc.dma.rx_mode = OS_TRANSPORT_IRQ;
  g_uart_dd.name = "uart0";
  g_uart_dd.family = OS_FAMILY_UART;
  g_uart_dd.state = OS_DEVICE_STATE_READY;
  g_uart_dd.family_config = (uint8_t *)&g_uart_fc;
  g_uart_dd.runtime = (uint8_t *)&g_uart_st;
  g_uart_hw.base.ops = &g_m_uart_ops;
  g_uart_hw.port = (os_uart_register_device(&g_uart_dd, &g_uart_hw.base).code == OS_OK)
                     ? g_uart_hw.base.owner
                     : NULL;
  TEST_CHECK(g_uart_hw.port != NULL);

  TEST_CHECK(nxsem_init(&g_cb_in_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_cb_rel_sem, 0, 0) == 0);

  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_uart_open_device(&g_uart_dd, &h).code == OS_OK);
  memset(&w, 0, sizeof(w));
  TEST_CHECK(os_waitset_uart_bind(&ws, &w, h, OS_UART_EV_RX_READY,
                                  1003u, 0u).code == OS_OK);

  /* Replace callback with blocking wrapper that enters listener_slot & waits */
  w.listener.on_event = blocking_uart_cb;
  rxarg.port = g_uart_hw.port;
  carg.h = h;
  carg.res = OS_RESULT_OK;
  uarg.w = &w;
  uarg.res = OS_RESULT_OK;
  atomic_init(&uarg.started, false);
  atomic_init(&uarg.done, false);

  /* 1. ISR callback enters and blocks on g_cb_rel_sem */
  TEST_CHECK(test_thread_start(&rxth, rx_push_thread_fn, &rxarg));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_cb_in_sem) == 0);

  /* 2. close() thread starts FIRST and latches closing = true (blocks in
   *    session quiesce waiting for the in-flight ISR callback).
   */
  TEST_CHECK(test_thread_start(&cth, close_uart_thread_fn, &carg));
  {
    uint64_t end = os_typed_now_ns() + UINT64_C(1000000000);
    bool close_latched = false;
    while (os_typed_now_ns() < end)
      {
        if (os_uart_get_state(h, &ust).code == OS_NOT_FOUND)
          {
            close_latched = true;
            break;
          }
        test_sleep_ms(1u);
      }
    TEST_CHECK(close_latched);
  }

  /* 3. Vector A: worker calls os_waitset_uart_unbind(&w) AFTER close()
   *    latched closing=true, while ISR callback is STILL blocked!
   *    os_uart_set_listener(h, NULL, 0) MUST strictly block draining the
   *    in-flight ISR callback (never return early while callback is active).
   */
  TEST_CHECK(test_thread_start(&uth, unbind_uart_probe_fn, &uarg));
  {
    uint64_t end = os_typed_now_ns() + UINT64_C(1000000000);
    while (!atomic_load(&uarg.started) && os_typed_now_ns() < end)
      {
        test_sleep_ms(1u);
      }
    TEST_CHECK(atomic_load(&uarg.started));
  }
  test_sleep_ms(15u);
  TEST_CHECK(!atomic_load(&uarg.done));
  TEST_CHECK(w.bound);
  TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK &&
             wst.bound_count == 1u);

  /* 4. Release ISR callback -> safely signals &w.entry (zero UAF!), then join
   *    unbind() (MUST fail closed with OS_CANCELLED) and close() (OS_OK).
   */
  TEST_CHECK(nxsem_post(&g_cb_rel_sem) == 0);
  TEST_CHECK(test_thread_join(rxth));
  TEST_CHECK(test_thread_join(uth));
  TEST_CHECK(test_thread_join(cth));
  TEST_CHECK(uarg.res.code == OS_CANCELLED);
  TEST_CHECK(w.bound);
  TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK &&
             wst.bound_count == 1u);
  TEST_CHECK(carg.res.code == OS_OK);

  /* Verify callback safely delivered its event while w remained bound */
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 1u && ev.source_kind == OS_FAMILY_UART &&
             ev.user_key == 1003u && ev.events == OS_UART_EV_RX_READY);

  /* 5. After close() completed & drained, retry unbind() -> MUST succeed cleanly */
  TEST_CHECK(os_waitset_uart_unbind(&w).code == OS_OK);
  TEST_CHECK(!w.bound);
  TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK &&
             wst.bound_count == 0u && wst.active_waiters == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);

  (void)nxsem_destroy(&g_cb_in_sem);
  (void)nxsem_destroy(&g_cb_rel_sem);
  return 0;
}

int main(void)
{
  setvbuf(stdout, NULL, _IONBF, 0);
  if (test_ws_t01_abi_and_boundaries() != 0)              { return 1; }
  printf("PASS: WS-T01 ABI, magic double-check & boundaries\n");

  if (test_ws_t02_fifo_and_coalescing() != 0)             { return 1; }
  printf("PASS: WS-T02 FIFO fairness & bitmask coalescing\n");

  if (test_ws_t03_oneshot_and_rearm() != 0)               { return 1; }
  printf("PASS: WS-T03 ONESHOT & rearm zero-lost-edge\n");

  if (test_ws_t04_wake_priority_and_signal() != 0)        { return 1; }
  printf("PASS: WS-T04 wake_pending priority & software signal\n");

  if (test_ws_t05_baton_pass_relay() != 0)                { return 1; }
  printf("PASS: WS-T05 baton-pass relay\n");

  if (test_ws_t06_abort_reset_race() != 0)                { return 1; }
  printf("PASS: WS-T06 abort/reset_abort & concurrent wake race\n");

  if (test_ws_t07_detach_vs_signal_race() != 0)           { return 1; }
  printf("PASS: WS-T07 concurrent detach vs signal/rearm\n");

  if (test_ws_t07b_dual_attach_cas_and_detach_release_order() != 0) { return 1; }
  printf("PASS: WS-T07b concurrent dual-attach CAS & detach-before-release ASan stress\n");

  if (test_ws_t08_timeout_vs_signal_stress() != 0)        { return 1; }
  printf("PASS: WS-T08 timeout-vs-signal ASan stress (12,000 signals)\n");

  if (test_ws_t09_destroy_fail_closed() != 0)             { return 1; }
  printf("PASS: WS-T09 destroy Fail-Closed & 4-step teardown\n");

  if (test_ws_t10_adapter_mask_validation_and_out_initial() != 0) { return 1; }
  printf("PASS: WS-T10 all 16 masked adapters validation & out_initial zeroing\n");

  if (test_ws_t11_all_17_families_and_fail_closed() != 0) { return 1; }
  printf("PASS: WS-T11 all 17 families (18 adapters), initial readiness & Fail-Closed unbind\n");

  if (test_ws_t11b_vector_a_close_before_unbind_fail_closed() != 0) { return 1; }
  printf("PASS: WS-T11b Vector A (close() starts before unbind() while ISR active -> OS_CANCELLED)\n");

  return 0;
}
