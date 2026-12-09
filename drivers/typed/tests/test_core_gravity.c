#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#endif

#include <drivers/typed/core/internal.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/types.h>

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
  DWORD r = WaitForSingleObject(t, 5000u);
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
 * 1. Overflow-safe deadline symbol & OS_DEADLINE_MS
 * =========================================================================
 */

static int test_deadlines(void)
{
  os_deadline (*fn_ptr)(uint32_t) = &os_deadline_after_ms;
  uint64_t now;
  os_deadline dl_zero;
  os_deadline dl_macro_zero;
  os_deadline dl_50;
  os_deadline dl_macro_50;
  os_deadline dl_max;
  os_deadline dl_macro_max;
  os_deadline dl_short;

  /* Verify os_deadline_after_ms is a real addressable exported C symbol */
  TEST_CHECK(fn_ptr != NULL);

  dl_zero = fn_ptr(0u);
  dl_macro_zero = OS_DEADLINE_MS(0);
  TEST_CHECK(dl_zero.monotonic_ns == OS_DEADLINE_IMMEDIATE.monotonic_ns);
  TEST_CHECK(dl_macro_zero.monotonic_ns == OS_DEADLINE_IMMEDIATE.monotonic_ns);
  TEST_CHECK(os_typed_deadline_expired(dl_zero));
  TEST_CHECK(!os_typed_deadline_expired(OS_DEADLINE_INFINITE));

  now = os_typed_now_ns();
  dl_50 = fn_ptr(50u);
  dl_macro_50 = OS_DEADLINE_MS(50);
  TEST_CHECK(dl_50.monotonic_ns >= now + UINT64_C(50000000));
  TEST_CHECK(dl_50.monotonic_ns < OS_DEADLINE_INFINITE.monotonic_ns);
  TEST_CHECK(dl_macro_50.monotonic_ns >= dl_50.monotonic_ns);
  TEST_CHECK(dl_macro_50.monotonic_ns < OS_DEADLINE_INFINITE.monotonic_ns);
  TEST_CHECK(!os_typed_deadline_expired(dl_50));

  /* UINT32_MAX must never overflow or collide with OS_DEADLINE_INFINITE */
  now = os_typed_now_ns();
  dl_max = fn_ptr(UINT32_MAX);
  dl_macro_max = OS_DEADLINE_MS(UINT32_MAX);
  TEST_CHECK(dl_max.monotonic_ns > now);
  TEST_CHECK(dl_max.monotonic_ns < OS_DEADLINE_INFINITE.monotonic_ns);
  TEST_CHECK(dl_max.monotonic_ns <= UINT64_MAX - UINT64_C(1));
  TEST_CHECK(dl_macro_max.monotonic_ns > now);
  TEST_CHECK(dl_macro_max.monotonic_ns < OS_DEADLINE_INFINITE.monotonic_ns);
  TEST_CHECK(!os_typed_deadline_expired(dl_max));
  TEST_CHECK(!os_typed_deadline_expired(dl_macro_max));

  /* Short deadline genuinely expires after sleep */
  dl_short = OS_DEADLINE_MS(10);
  TEST_CHECK(!os_typed_deadline_expired(dl_short));
  test_sleep_ms(20u);
  TEST_CHECK(os_typed_deadline_expired(dl_short));

  return 0;
}

/* =========================================================================
 * 2. Intrusive Device Registry (os_typed_registry)
 * =========================================================================
 */

typedef struct mock_reg_dev
{
  uint32_t          id;
  os_typed_reg_node reg_node;
} mock_reg_dev;

static os_typed_registry g_static_reg = OS_TYPED_REGISTRY_INIT;

static int test_registry(void)
{
  mock_reg_dev devs[3];
  mock_reg_dev extra;
  os_result res;
  os_typed_reg_node *found;
  os_typed_reg_node *head;
  os_typed_reg_node *cur;
  uint32_t seen_mask = 0u;
  uint32_t count = 0u;
  irqstate_t flags;
  uint32_t i;

  memset(devs, 0, sizeof(devs));
  memset(&extra, 0, sizeof(extra));

  /* Defensive NULL / slot-0 checks */
  TEST_CHECK(os_typed_reg_add(NULL, &devs[0].reg_node).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_reg_add(&g_static_reg, NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_reg_find_locked(NULL, 1u) == NULL);
  flags = spin_lock_irqsave(&g_static_reg.lock);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 0u) == NULL);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 1u) == NULL);
  spin_unlock_irqrestore(&g_static_reg.lock, flags);

  /* Register 3 intrusive devices */
  for (i = 0u; i < 3u; i++)
    {
      devs[i].id = 100u + i;
      res = os_typed_reg_add(&g_static_reg, &devs[i].reg_node);
      TEST_CHECK(res.code == OS_OK);
      TEST_CHECK(devs[i].reg_node.slot == (uint16_t)(i + 1u));
    }

  /* Find locked + non-zero-offset container recovery */
  for (i = 0u; i < 3u; i++)
    {
      mock_reg_dev *recovered;

      flags = spin_lock_irqsave(&g_static_reg.lock);
      found = os_typed_reg_find_locked(&g_static_reg, (uint16_t)(i + 1u));
      spin_unlock_irqrestore(&g_static_reg.lock, flags);
      TEST_CHECK(found == &devs[i].reg_node);
      recovered = OS_CONTAINER_OF(found, mock_reg_dev, reg_node);
      TEST_CHECK(recovered == &devs[i]);
      TEST_CHECK(recovered->id == 100u + i);
    }

  flags = spin_lock_irqsave(&g_static_reg.lock);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 4u) == NULL);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 0u) == NULL);

  /* Slot exhaustion at UINT16_MAX returns OS_NO_MEMORY without corruption */
  g_static_reg.next_slot = UINT16_MAX;
  spin_unlock_irqrestore(&g_static_reg.lock, flags);

  extra.id = 999u;
  res = os_typed_reg_add(&g_static_reg, &extra.reg_node);
  TEST_CHECK(res.code == OS_NO_MEMORY);
  TEST_CHECK(res.domain == OS_DOMAIN_CORE);
  TEST_CHECK(extra.reg_node.slot == 0u);

  flags = spin_lock_irqsave(&g_static_reg.lock);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 1u) == &devs[0].reg_node);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 3u) == &devs[2].reg_node);

  /* Locked detach returns old head cleanly and clears registry state */
  head = g_static_reg.head;
  g_static_reg.head = NULL;
  g_static_reg.next_slot = 0u;
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 1u) == NULL);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 2u) == NULL);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 3u) == NULL);
  spin_unlock_irqrestore(&g_static_reg.lock, flags);

  TEST_CHECK(head != NULL);
  TEST_CHECK(g_static_reg.head == NULL);
  TEST_CHECK(g_static_reg.next_slot == 0u);

  for (cur = head; cur != NULL; )
    {
      os_typed_reg_node *next = cur->next;
      mock_reg_dev *recovered = OS_CONTAINER_OF(cur, mock_reg_dev, reg_node);

      TEST_CHECK(recovered->id >= 100u && recovered->id < 103u);
      seen_mask |= (1u << (recovered->id - 100u));
      count++;
      cur->next = NULL;
      cur->slot = 0u;
      cur = next;
    }

  TEST_CHECK(count == 3u);
  TEST_CHECK(seen_mask == 0x7u);

  /* Re-register after reset restarts cleanly at slot 1 */
  res = os_typed_reg_add(&g_static_reg, &devs[0].reg_node);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(devs[0].reg_node.slot == 1u);
  flags = spin_lock_irqsave(&g_static_reg.lock);
  TEST_CHECK(os_typed_reg_find_locked(&g_static_reg, 1u) == &devs[0].reg_node);
  g_static_reg.head = NULL;
  g_static_reg.next_slot = 0u;
  spin_unlock_irqrestore(&g_static_reg.lock, flags);
  devs[0].reg_node.next = NULL;
  devs[0].reg_node.slot = 0u;

  return 0;
}

/* =========================================================================
 * 3. Universal Exclusive Session Lifecycle (os_typed_session)
 * =========================================================================
 */

typedef struct session_worker_ctx
{
  os_typed_session *session;
  uint32_t          handle;
  sem_t             entered_sem;
  uint32_t          hold_ms;
  os_result         acq_res;
  uint32_t          start_abort_seq;
  bool              saw_aborted;
} session_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL session_op_worker(void *arg)
{
  session_worker_ctx *ctx = (session_worker_ctx *)arg;
  irqstate_t flags;

  ctx->acq_res = os_typed_session_acquire_op(ctx->session,
                                             ctx->handle,
                                             OS_DOMAIN_UART,
                                             false,
                                             &ctx->start_abort_seq);
  (void)nxsem_post(&ctx->entered_sem);

  if (ctx->acq_res.code == OS_OK)
    {
      test_sleep_ms(ctx->hold_ms);
      flags = spin_lock_irqsave(&ctx->session->lock);
      ctx->saw_aborted = os_typed_session_is_aborted_locked(
        ctx->session, ctx->start_abort_seq);
      spin_unlock_irqrestore(&ctx->session->lock, flags);
      os_typed_session_release_op(ctx->session);
    }

  return TEST_THREAD_RET_ZERO;
}

static int test_session_lifecycle(void)
{
  os_typed_session s;
  uint32_t h1 = 0u;
  uint32_t h2 = 0u;
  uint32_t dummy_h = 0u;
  uint32_t seq1 = 0u;
  uint32_t seq2 = 0u;
  uint16_t slot = 0u;
  uint16_t gen1 = 0u;
  uint16_t gen2 = 0u;
  os_result res;
  session_worker_ctx wctx;
  test_thread_t th;

  /* Invalid arguments & slot == 0u pre-publish initialization */
  TEST_CHECK(os_typed_session_init(NULL, 1u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_session_init(&s, 0u).code == OS_OK);
  TEST_CHECK(s.slot == 0u);
  TEST_CHECK(os_typed_session_open_immediate(&s, &h1, OS_DOMAIN_UART).code ==
             OS_NOT_FOUND);
  TEST_CHECK(h1 == 0u);
  TEST_CHECK(os_typed_session_init(&s, 7u).code == OS_OK);
  TEST_CHECK(os_typed_session_open_immediate(NULL, &h1, OS_DOMAIN_UART).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_session_open_immediate(&s, NULL, OS_DOMAIN_UART).code ==
             OS_INVALID_ARGUMENT);

  /* Closed session rejects ops, abort, close */
  TEST_CHECK(os_typed_session_acquire_op(&s, 0u, OS_DOMAIN_UART, false, NULL).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_abort(&s, os_handle_pack(7u, 1u), OS_DOMAIN_UART).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_begin_close(&s, os_handle_pack(7u, 1u), OS_DOMAIN_UART).code ==
             OS_NOT_FOUND);

  /* ISR rejected on open_immediate */
  g_host_in_isr = true;
  res = os_typed_session_open_immediate(&s, &h1, OS_DOMAIN_UART);
  g_host_in_isr = false;
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_UART);
  TEST_CHECK(h1 == 0u);

  /* Open & double-open OS_BUSY */
  res = os_typed_session_open_immediate(&s, &h1, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(os_handle_unpack(h1, &slot, &gen1));
  TEST_CHECK(slot == 7u && gen1 != 0u);

  res = os_typed_session_open_immediate(&s, &dummy_h, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_BUSY && res.domain == OS_DOMAIN_UART);
  TEST_CHECK(dummy_h == 0u);

  /* Wrong slot & stale/wrong gen rejected */
  TEST_CHECK(os_typed_session_acquire_op(&s, os_handle_pack(8u, gen1),
                                         OS_DOMAIN_UART, false, NULL).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_acquire_op(&s, os_handle_pack(7u, os_handle_next_gen(gen1)),
                                         OS_DOMAIN_UART, false, NULL).code ==
             OS_NOT_FOUND);

  /* ISR context handling on acquire_op, abort, begin_close, wait_quiesce */
  g_host_in_isr = true;
  res = os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, false, &seq1);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_UART);
  res = os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, true, &seq1);
  TEST_CHECK(res.code == OS_OK && seq1 == 0u);
  os_typed_session_release_op(&s);

  /* ISR abort succeeds and bumps abort_seq */
  res = os_typed_session_abort(&s, h1, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  res = os_typed_session_begin_close(&s, h1, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_UART);
  res = os_typed_session_wait_quiesce(&s, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_UART);
  g_host_in_isr = false;

  /* Verify abort_seq incremented by ISR abort */
  res = os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, false, &seq2);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(seq2 == seq1 + 1u);

  /* Rollback-safe close timeout while op is active:
   * 1) Immediate deadline timeout rolls back closing=false
   */
  res = os_typed_session_begin_close(&s, h1, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(os_typed_session_is_closing_locked(&s));
  /* While closing, second begin_close and new acquire_op are rejected */
  TEST_CHECK(os_typed_session_begin_close(&s, h1, OS_DOMAIN_UART).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, false, NULL).code ==
             OS_NOT_FOUND);

  res = os_typed_session_wait_quiesce(&s, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_TIMEOUT && res.domain == OS_DOMAIN_UART);
  TEST_CHECK(os_typed_session_is_active_locked(&s) &&
             !os_typed_session_has_waiters_locked(&s));

  /* 2) Finite deadline timeout ALSO rolls back closing cleanly */
  res = os_typed_session_begin_close(&s, h1, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  res = os_typed_session_wait_quiesce(&s, OS_DEADLINE_MS(25), OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_TIMEOUT && res.domain == OS_DOMAIN_UART);
  TEST_CHECK(os_typed_session_is_active_locked(&s) &&
             !os_typed_session_has_waiters_locked(&s));

  /* Handle MUST remain 100% usable after close timeout rollback */
  {
    uint32_t seq_after_rollback = 0u;
    res = os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, false,
                                      &seq_after_rollback);
    TEST_CHECK(res.code == OS_OK);
    TEST_CHECK(seq_after_rollback > seq2);
    os_typed_session_release_op(&s);
  }
  os_typed_session_release_op(&s);
  TEST_CHECK(s.active_ops == 0u);

  /* Multi-threaded quiesce close: worker holds op for 30ms then releases */
  memset(&wctx, 0, sizeof(wctx));
  wctx.session = &s;
  wctx.handle = h1;
  wctx.hold_ms = 30u;
  TEST_CHECK(nxsem_init(&wctx.entered_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, session_op_worker, &wctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&wctx.entered_sem) == 0);
  TEST_CHECK(wctx.acq_res.code == OS_OK);

  res = os_typed_session_begin_close(&s, h1, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  res = os_typed_session_wait_quiesce(&s, OS_DEADLINE_MS(500), OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(s.active_ops == 0u && !os_typed_session_has_waiters_locked(&s));
  os_typed_session_finish_close(&s);

  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(wctx.saw_aborted);
  (void)nxsem_destroy(&wctx.entered_sem);

  /* Closed handle rejected; re-open produces a strictly new generation */
  TEST_CHECK(os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, false, NULL).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_begin_close(&s, h1, OS_DOMAIN_UART).code ==
             OS_NOT_FOUND);

  res = os_typed_session_open_immediate(&s, &h2, OS_DOMAIN_UART);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(os_handle_unpack(h2, &slot, &gen2));
  TEST_CHECK(slot == 7u && gen2 != 0u && gen2 != gen1 && h2 != h1);

  /* Stale handle h1 still rejected while h2 is open */
  TEST_CHECK(os_typed_session_acquire_op(&s, h1, OS_DOMAIN_UART, false, NULL).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_abort(&s, h1, OS_DOMAIN_UART).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_typed_session_acquire_op(&s, h2, OS_DOMAIN_UART, false, NULL).code ==
             OS_OK);
  os_typed_session_release_op(&s);

  /* Clean uncontended close on h2 */
  TEST_CHECK(os_typed_session_begin_close(&s, h2, OS_DOMAIN_UART).code == OS_OK);
  TEST_CHECK(os_typed_session_wait_quiesce(&s, OS_DEADLINE_IMMEDIATE,
                                           OS_DOMAIN_UART).code == OS_OK);
  os_typed_session_finish_close(&s);

  /* Locked ISR-safe op helpers: try_enter_op_locked / leave_op_locked /
   * notify_quiesce / is_idle_locked.
   */
  {
    irqstate_t flags;
    uint32_t h3 = 0u;
    os_typed_waiter *wake = NULL;

    TEST_CHECK(os_typed_session_is_idle_locked(NULL));
    TEST_CHECK(!os_typed_session_try_enter_op_locked(NULL));
    TEST_CHECK(os_typed_session_leave_op_locked(NULL) == NULL);
    os_typed_wq_post(NULL);

    /* Closed session rejects try_enter_op_locked */
    flags = spin_lock_irqsave(&s.lock);
    TEST_CHECK(os_typed_session_is_idle_locked(&s));
    TEST_CHECK(!os_typed_session_try_enter_op_locked(&s));
    spin_unlock_irqrestore(&s.lock, flags);

    TEST_CHECK(os_typed_session_open_immediate(&s, &h3, OS_DOMAIN_UART).code ==
               OS_OK);

    /* Succeeds in simulated ISR context under s.lock */
    g_host_in_isr = true;
    flags = spin_lock_irqsave(&s.lock);
    TEST_CHECK(os_typed_session_is_idle_locked(&s));
    TEST_CHECK(os_typed_session_try_enter_op_locked(&s));
    TEST_CHECK(!os_typed_session_is_idle_locked(&s));
    spin_unlock_irqrestore(&s.lock, flags);
    g_host_in_isr = false;

    /* Closing rejects new locked entries while existing op keeps session busy */
    TEST_CHECK(os_typed_session_begin_close(&s, h3, OS_DOMAIN_UART).code ==
               OS_OK);
    flags = spin_lock_irqsave(&s.lock);
    TEST_CHECK(!os_typed_session_try_enter_op_locked(&s));
    TEST_CHECK(!os_typed_session_is_idle_locked(&s));
    wake = os_typed_session_leave_op_locked(&s);
    TEST_CHECK(os_typed_session_is_idle_locked(&s));
    spin_unlock_irqrestore(&s.lock, flags);
    os_typed_wq_post(wake);

    TEST_CHECK(os_typed_session_wait_quiesce(&s, OS_DEADLINE_IMMEDIATE,
                                             OS_DOMAIN_UART).code == OS_OK);
    os_typed_session_finish_close(&s);

    /* os_typed_session_cancel_close{_locked} rollback semantics */
    TEST_CHECK(os_typed_session_cancel_close_locked(NULL) == NULL);
    os_typed_session_cancel_close(NULL);

    /* Closed session marked force_reset stays resetting */
    flags = spin_lock_irqsave(&s.lock);
    TEST_CHECK(!os_typed_session_has_handle_locked(&s));
    os_typed_session_mark_force_reset_locked(&s);
    TEST_CHECK(os_typed_session_cancel_close_locked(&s) == NULL);
    TEST_CHECK(os_typed_session_is_closing_locked(&s));
    TEST_CHECK(os_typed_session_is_resetting_locked(&s));
    spin_unlock_irqrestore(&s.lock, flags);
    os_typed_session_destroy(&s);
    TEST_CHECK(os_typed_session_init(&s, 7u).code == OS_OK);

    TEST_CHECK(os_typed_session_open_immediate(&s, &h3, OS_DOMAIN_UART).code ==
               OS_OK);
    TEST_CHECK(os_typed_session_begin_close(&s, h3, OS_DOMAIN_UART).code ==
               OS_OK);
    TEST_CHECK(os_typed_session_is_closing_locked(&s));
    TEST_CHECK(os_typed_session_acquire_op(&s, h3, OS_DOMAIN_UART, false,
                                           NULL).code == OS_NOT_FOUND);
    flags = spin_lock_irqsave(&s.lock);
    wake = os_typed_session_cancel_close_locked(&s);
    spin_unlock_irqrestore(&s.lock, flags);
    os_typed_wq_post(wake);
    TEST_CHECK(os_typed_session_is_active_locked(&s));
    TEST_CHECK(os_typed_session_acquire_op(&s, h3, OS_DOMAIN_UART, false,
                                           NULL).code == OS_OK);
    os_typed_session_release_op(&s);

    /* Unlocked wrapper also rolls back begin_close cleanly */
    TEST_CHECK(os_typed_session_begin_close(&s, h3, OS_DOMAIN_UART).code ==
               OS_OK);
    TEST_CHECK(os_typed_session_is_closing_locked(&s));
    os_typed_session_cancel_close(&s);
    TEST_CHECK(os_typed_session_is_active_locked(&s));
    TEST_CHECK(os_typed_session_acquire_op(&s, h3, OS_DOMAIN_UART, false,
                                           NULL).code == OS_OK);
    os_typed_session_release_op(&s);
    TEST_CHECK(os_typed_session_begin_close(&s, h3, OS_DOMAIN_UART).code ==
               OS_OK);
    os_typed_session_finish_close(&s);
  }

  os_typed_session_destroy(&s);

  return 0;
}

/* =========================================================================
 * 4. Priority-Inheritance Timed Lock (os_typed_pi_lock)
 * =========================================================================
 */

typedef struct pi_handoff_ctx
{
  os_typed_pi_lock *lock;
  sem_t             held_sem;
  uint32_t          hold_ms;
  uint32_t         *shared_val;
} pi_handoff_ctx;

static test_thread_ret_t TEST_THREAD_CALL pi_holder_worker(void *arg)
{
  pi_handoff_ctx *ctx = (pi_handoff_ctx *)arg;
  os_result res;

  res = os_typed_pi_lock_acquire(ctx->lock, OS_DEADLINE_INFINITE, OS_DOMAIN_SPI);
  if (res.code == OS_OK)
    {
      (void)nxsem_post(&ctx->held_sem);
      test_sleep_ms(ctx->hold_ms);
      *ctx->shared_val = 0x5A5Au;
      os_typed_pi_lock_release(ctx->lock);
    }
  else
    {
      (void)nxsem_post(&ctx->held_sem);
    }

  return TEST_THREAD_RET_ZERO;
}

typedef struct pi_stress_ctx
{
  os_typed_pi_lock *lock;
  uint32_t         *counter;
  uint32_t          iters;
  bool              failed;
} pi_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL pi_stress_worker(void *arg)
{
  pi_stress_ctx *ctx = (pi_stress_ctx *)arg;
  uint32_t i;

  for (i = 0u; i < ctx->iters; i++)
    {
      os_result res = os_typed_pi_lock_acquire(ctx->lock,
                                               OS_DEADLINE_MS(2000),
                                               OS_DOMAIN_I2C);
      if (res.code != OS_OK)
        {
          ctx->failed = true;
          return TEST_THREAD_RET_ZERO;
        }

      (*ctx->counter)++;
      os_typed_pi_lock_release(ctx->lock);
    }

  return TEST_THREAD_RET_ZERO;
}

static int test_pi_lock(void)
{
  os_typed_pi_lock lock;
  os_result res;
  pi_handoff_ctx hctx;
  uint32_t shared_val = 0u;
  test_thread_t th;
  uint64_t t0;
  uint64_t t1;
  uint32_t counter = 0u;
  pi_stress_ctx sctx[4];
  test_thread_t sth[4];
  uint32_t i;

  /* Defensive NULL & ISR checks */
  TEST_CHECK(os_typed_pi_lock_init(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_pi_lock_init(&lock).code == OS_OK);
  TEST_CHECK(os_typed_pi_lock_acquire(NULL, OS_DEADLINE_IMMEDIATE,
                                      OS_DOMAIN_SPI).code ==
             OS_INVALID_ARGUMENT);

  g_host_in_isr = true;
  res = os_typed_pi_lock_acquire(&lock, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI);
  g_host_in_isr = false;
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_SPI);

  /* Basic acquire / contended OS_BUSY / contended finite OS_TIMEOUT / release */
  res = os_typed_pi_lock_acquire(&lock, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI);
  TEST_CHECK(res.code == OS_OK);

  res = os_typed_pi_lock_acquire(&lock, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI);
  TEST_CHECK(res.code == OS_BUSY && res.domain == OS_DOMAIN_SPI);

  t0 = os_typed_now_ns();
  res = os_typed_pi_lock_acquire(&lock, OS_DEADLINE_MS(25), OS_DOMAIN_SPI);
  t1 = os_typed_now_ns();
  TEST_CHECK(res.code == OS_TIMEOUT && res.domain == OS_DOMAIN_SPI);
  TEST_CHECK(t1 >= t0 + UINT64_C(15000000));

  os_typed_pi_lock_release(&lock);

  /* Multi-threaded handoff: holder sleeps 30ms, sets shared_val, releases */
  memset(&hctx, 0, sizeof(hctx));
  hctx.lock = &lock;
  hctx.hold_ms = 30u;
  hctx.shared_val = &shared_val;
  TEST_CHECK(nxsem_init(&hctx.held_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, pi_holder_worker, &hctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&hctx.held_sem) == 0);

  /* While worker holds lock, immediate acquire returns OS_BUSY */
  res = os_typed_pi_lock_acquire(&lock, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI);
  TEST_CHECK(res.code == OS_BUSY && res.domain == OS_DOMAIN_SPI);

  /* Finite deadline acquire blocks cleanly and receives handoff */
  res = os_typed_pi_lock_acquire(&lock, OS_DEADLINE_MS(500), OS_DOMAIN_SPI);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(shared_val == 0x5A5Au);
  os_typed_pi_lock_release(&lock);

  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&hctx.held_sem);

  /* 4-thread mutual exclusion contention stress */
  for (i = 0u; i < 4u; i++)
    {
      sctx[i].lock = &lock;
      sctx[i].counter = &counter;
      sctx[i].iters = 200u;
      sctx[i].failed = false;
      TEST_CHECK(test_thread_start(&sth[i], pi_stress_worker, &sctx[i]));
    }

  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(test_thread_join(sth[i]));
      TEST_CHECK(!sctx[i].failed);
    }

  TEST_CHECK(counter == 800u);
  os_typed_pi_lock_destroy(&lock);

  return 0;
}

/* =========================================================================
 * 5. Self-Contained UAF-Proof Listener Slot (os_typed_listener_slot)
 * =========================================================================
 */

typedef struct mock_listener
{
  uint32_t magic;
  uint32_t calls;
} mock_listener;

typedef struct mock_listener_dev
{
  spinlock_t             lock;
  os_typed_listener_slot slot;
  mock_listener         *listener;
  bool                   closing;
  bool                   resetting;
} mock_listener_dev;

typedef struct cb_worker_ctx
{
  mock_listener_dev *dev;
  sem_t              in_cb_sem;
  uint32_t           hold_ms;
  uint32_t           observed_magic;
  bool               invoked;
} cb_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL listener_cb_worker(void *arg)
{
  cb_worker_ctx *ctx = (cb_worker_ctx *)arg;
  mock_listener *cb = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&ctx->dev->lock);
  if (ctx->dev->listener != NULL &&
      os_typed_listener_slot_enter_locked(&ctx->dev->slot))
    {
      cb = ctx->dev->listener;
    }
  spin_unlock_irqrestore(&ctx->dev->lock, flags);

  (void)nxsem_post(&ctx->in_cb_sem);

  if (cb != NULL)
    {
      /* Hold callback active while updater attempts clear/replace + free */
      test_sleep_ms(ctx->hold_ms);
      /* ASan will immediately trap heap-use-after-free if drain returned early */
      ctx->observed_magic = cb->magic;
      cb->calls++;
      ctx->invoked = true;
      os_typed_listener_slot_leave(&ctx->dev->slot, &ctx->dev->lock);
    }

  return TEST_THREAD_RET_ZERO;
}

typedef struct updater_worker_ctx
{
  mock_listener_dev *dev;
  mock_listener     *new_listener;
  sem_t              started_sem;
  bool               ok;
} updater_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL listener_updater_worker(void *arg)
{
  updater_worker_ctx *ctx = (updater_worker_ctx *)arg;
  irqstate_t flags = 0u;

  (void)nxsem_post(&ctx->started_sem);
  if (os_typed_listener_slot_lock_update(&ctx->dev->slot,
                                         &ctx->dev->lock,
                                         OS_DOMAIN_CORE,
                                         &flags).code != OS_OK)
    {
      ctx->ok = false;
      return TEST_THREAD_RET_ZERO;
    }

  if (ctx->dev->closing || ctx->dev->resetting)
    {
      os_typed_listener_slot_end_update(&ctx->dev->slot, &ctx->dev->lock,
                                        flags);
      ctx->ok = false;
      return TEST_THREAD_RET_ZERO;
    }

  ctx->dev->listener = NULL;
  os_typed_listener_slot_drain_locked(&ctx->dev->slot, &ctx->dev->lock, &flags);
  ctx->dev->listener = ctx->new_listener;
  os_typed_listener_slot_end_update(&ctx->dev->slot, &ctx->dev->lock, flags);
  ctx->ok = true;
  return TEST_THREAD_RET_ZERO;
}

static int test_listener_slot(void)
{
  mock_listener_dev dev;
  mock_listener *la;
  mock_listener *lb;
  mock_listener *lc;
  cb_worker_ctx cb_ctx;
  updater_worker_ctx u2_ctx;
  test_thread_t cb_th;
  test_thread_t u2_th;
  irqstate_t flags = 0u;

  memset(&dev, 0, sizeof(dev));
  spin_lock_init(&dev.lock);
  TEST_CHECK(os_typed_listener_slot_init(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_listener_slot_init(&dev.slot).code == OS_OK);

  /* ISR & closing/resetting rejection via session-backed begin_update */
  {
    os_typed_session tsess;
    uint32_t th = 0u;

    TEST_CHECK(os_typed_session_init(&tsess, 1u).code == OS_OK);
    TEST_CHECK(os_typed_session_open_immediate(&tsess, &th,
                                               OS_DOMAIN_CORE).code == OS_OK);

    g_host_in_isr = true;
    TEST_CHECK(os_typed_listener_slot_begin_update(&dev.slot, &tsess,
                                                   OS_DOMAIN_CORE,
                                                   &flags).code ==
               OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    TEST_CHECK(os_typed_session_begin_close(&tsess, th,
                                            OS_DOMAIN_CORE).code == OS_OK);
    TEST_CHECK(os_typed_listener_slot_begin_update(&dev.slot, &tsess,
                                                   OS_DOMAIN_CORE,
                                                   &flags).code ==
               OS_CANCELLED);
    os_typed_session_cancel_close(&tsess);

    flags = spin_lock_irqsave(&tsess.lock);
    os_typed_session_mark_force_reset_locked(&tsess);
    spin_unlock_irqrestore(&tsess.lock, flags);
    TEST_CHECK(os_typed_listener_slot_begin_update(&dev.slot, &tsess,
                                                   OS_DOMAIN_CORE,
                                                   &flags).code ==
               OS_UNAVAILABLE);
    os_typed_session_destroy(&tsess);
  }

  /* Heap-allocate listeners so ASan enforces UAF safety on drain + free */
  la = (mock_listener *)malloc(sizeof(mock_listener));
  lb = (mock_listener *)malloc(sizeof(mock_listener));
  lc = (mock_listener *)malloc(sizeof(mock_listener));
  TEST_CHECK(la != NULL && lb != NULL && lc != NULL);
  la->magic = UINT32_C(0xA11CE001);
  la->calls = 0u;
  lb->magic = UINT32_C(0xB0B00002);
  lb->calls = 0u;
  lc->magic = UINT32_C(0xCAFE0003);
  lc->calls = 0u;

  /* Install listener A */
  TEST_CHECK(os_typed_listener_slot_lock_update(&dev.slot, &dev.lock,
                                                OS_DOMAIN_CORE,
                                                &flags).code == OS_OK);
  dev.listener = la;
  os_typed_listener_slot_end_update(&dev.slot, &dev.lock, flags);

  /* Test 1: Replace A -> B while callback is actively executing on A,
   * then IMMEDIATELY free(la) after drain completes.
   */
  memset(&cb_ctx, 0, sizeof(cb_ctx));
  cb_ctx.dev = &dev;
  cb_ctx.hold_ms = 35u;
  TEST_CHECK(nxsem_init(&cb_ctx.in_cb_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&cb_th, listener_cb_worker, &cb_ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&cb_ctx.in_cb_sem) == 0);

  TEST_CHECK(os_typed_listener_slot_lock_update(&dev.slot, &dev.lock,
                                                OS_DOMAIN_CORE,
                                                &flags).code == OS_OK);
  dev.listener = NULL;
  os_typed_listener_slot_drain_locked(&dev.slot, &dev.lock, &flags);
  dev.listener = lb;
  os_typed_listener_slot_end_update(&dev.slot, &dev.lock, flags);

  /* Safe to free la immediately after Detach -> Drain -> Install */
  TEST_CHECK(la->calls == 1u);
  free(la);
  la = NULL;

  TEST_CHECK(test_thread_join(cb_th));
  TEST_CHECK(cb_ctx.invoked);
  TEST_CHECK(cb_ctx.observed_magic == UINT32_C(0xA11CE001));
  (void)nxsem_destroy(&cb_ctx.in_cb_sem);

  /* Test 2: Clear B -> NULL AND concurrently contend with a second updater
   * installing C while callback is running on B (verifies zero token theft
   * between quiesce_sem and update_waiters, plus ASan UAF safety on free(lb)).
   */
  memset(&cb_ctx, 0, sizeof(cb_ctx));
  cb_ctx.dev = &dev;
  cb_ctx.hold_ms = 40u;
  TEST_CHECK(nxsem_init(&cb_ctx.in_cb_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&cb_th, listener_cb_worker, &cb_ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&cb_ctx.in_cb_sem) == 0);

  /* Updater 1 starts update (now updating == true) */
  TEST_CHECK(os_typed_listener_slot_lock_update(&dev.slot, &dev.lock,
                                                OS_DOMAIN_CORE,
                                                &flags).code == OS_OK);
  dev.listener = NULL;

  /* Launch Updater 2 BEFORE Updater 1 finishes draining */
  memset(&u2_ctx, 0, sizeof(u2_ctx));
  u2_ctx.dev = &dev;
  u2_ctx.new_listener = lc;
  TEST_CHECK(nxsem_init(&u2_ctx.started_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&u2_th, listener_updater_worker, &u2_ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&u2_ctx.started_sem) == 0);

  /* Updater 1 drains active callback on B while Updater 2 blocks on update_waiters */
  os_typed_listener_slot_drain_locked(&dev.slot, &dev.lock, &flags);
  os_typed_listener_slot_end_update(&dev.slot, &dev.lock, flags);

  /* Safe to free lb immediately after drain */
  TEST_CHECK(lb->calls == 1u);
  free(lb);
  lb = NULL;

  /* Both callback worker and contending Updater 2 must complete cleanly */
  TEST_CHECK(test_thread_join(cb_th));
  TEST_CHECK(cb_ctx.invoked);
  TEST_CHECK(cb_ctx.observed_magic == UINT32_C(0xB0B00002));
  (void)nxsem_destroy(&cb_ctx.in_cb_sem);

  TEST_CHECK(test_thread_join(u2_th));
  TEST_CHECK(u2_ctx.ok);
  TEST_CHECK(dev.listener == lc);
  (void)nxsem_destroy(&u2_ctx.started_sem);

  /* Clean final detach + free(lc) */
  TEST_CHECK(os_typed_listener_slot_lock_update(&dev.slot, &dev.lock,
                                                OS_DOMAIN_CORE,
                                                &flags).code == OS_OK);
  dev.listener = NULL;
  os_typed_listener_slot_drain_locked(&dev.slot, &dev.lock, &flags);
  os_typed_listener_slot_end_update(&dev.slot, &dev.lock, flags);
  free(lc);

  /* Test 3: Opaque is_idle_locked / notify_quiesce / wait_quiesce_locked
   * (defensive checks, immediate & finite timeout with lock re-acquired,
   * stale-token immunity, concurrent drain + timed wait_quiesce + ASan UAF).
   */
  {
    mock_listener *ld;
    os_result qres;
    os_typed_waiter *wake_n;
    uint64_t t0;
    uint64_t t1;

    TEST_CHECK(os_typed_listener_slot_is_idle_locked(NULL));
    TEST_CHECK(os_typed_listener_slot_wait_quiesce_locked(
                 NULL, &dev.lock, &flags, OS_DEADLINE_IMMEDIATE,
                 OS_DOMAIN_USB).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_typed_listener_slot_wait_quiesce_locked(
                 &dev.slot, NULL, &flags, OS_DEADLINE_IMMEDIATE,
                 OS_DOMAIN_USB).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_typed_listener_slot_wait_quiesce_locked(
                 &dev.slot, &dev.lock, NULL, OS_DEADLINE_IMMEDIATE,
                 OS_DOMAIN_USB).code == OS_INVALID_ARGUMENT);

    /* Idle slot returns OS_OK immediately with lock intact */
    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_listener_slot_is_idle_locked(&dev.slot));
    qres = os_typed_listener_slot_wait_quiesce_locked(&dev.slot, &dev.lock,
                                                      &flags,
                                                      OS_DEADLINE_IMMEDIATE,
                                                      OS_DOMAIN_USB);
    TEST_CHECK(qres.code == OS_OK);

    /* ISR context returns OS_INVALID_CONTEXT with lock intact */
    g_host_in_isr = true;
    qres = os_typed_listener_slot_wait_quiesce_locked(&dev.slot, &dev.lock,
                                                      &flags,
                                                      OS_DEADLINE_IMMEDIATE,
                                                      OS_DOMAIN_USB);
    g_host_in_isr = false;
    TEST_CHECK(qres.code == OS_INVALID_CONTEXT &&
               qres.domain == OS_DOMAIN_USB);
    spin_unlock_irqrestore(&dev.lock, flags);

    /* Install heap-allocated ld and launch a 60ms active callback */
    ld = (mock_listener *)malloc(sizeof(mock_listener));
    TEST_CHECK(ld != NULL);
    ld->magic = UINT32_C(0xD00D0004);
    ld->calls = 0u;

    TEST_CHECK(os_typed_listener_slot_lock_update(&dev.slot, &dev.lock,
                                                  OS_DOMAIN_CORE,
                                                  &flags).code == OS_OK);
    dev.listener = ld;
    os_typed_listener_slot_end_update(&dev.slot, &dev.lock, flags);

    memset(&cb_ctx, 0, sizeof(cb_ctx));
    cb_ctx.dev = &dev;
    cb_ctx.hold_ms = 60u;
    TEST_CHECK(nxsem_init(&cb_ctx.in_cb_sem, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&cb_th, listener_cb_worker, &cb_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&cb_ctx.in_cb_sem) == 0);

    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(!os_typed_listener_slot_is_idle_locked(&dev.slot));

    /* Immediate timeout while active returns OS_TIMEOUT with lock held */
    qres = os_typed_listener_slot_wait_quiesce_locked(&dev.slot, &dev.lock,
                                                      &flags,
                                                      OS_DEADLINE_IMMEDIATE,
                                                      OS_DOMAIN_USB);
    TEST_CHECK(qres.code == OS_TIMEOUT && qres.domain == OS_DOMAIN_USB);
    TEST_CHECK(!os_typed_listener_slot_is_idle_locked(&dev.slot));

    /* Short finite deadline (20ms < 60ms) absorbs stale tokens and still
     * times out cleanly with lock re-acquired.
     */
    t0 = os_typed_now_ns();
    qres = os_typed_listener_slot_wait_quiesce_locked(&dev.slot, &dev.lock,
                                                      &flags,
                                                      OS_DEADLINE_MS(20),
                                                      OS_DOMAIN_USB);
    t1 = os_typed_now_ns();
    TEST_CHECK(qres.code == OS_TIMEOUT && qres.domain == OS_DOMAIN_USB);
    TEST_CHECK(t1 >= t0 + UINT64_C(10000000));
    TEST_CHECK(!os_typed_listener_slot_is_idle_locked(&dev.slot));
    TEST_CHECK(os_typed_wq_empty_locked(&dev.slot.callbacks.waiters));

    /* Detach listener and launch a concurrent updater calling drain_locked
     * while we wait via wait_quiesce_locked (tests dual quiesce waiters).
     */
    dev.listener = NULL;
    spin_unlock_irqrestore(&dev.lock, flags);

    memset(&u2_ctx, 0, sizeof(u2_ctx));
    u2_ctx.dev = &dev;
    u2_ctx.new_listener = NULL;
    TEST_CHECK(nxsem_init(&u2_ctx.started_sem, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&u2_th, listener_updater_worker, &u2_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&u2_ctx.started_sem) == 0);

    flags = spin_lock_irqsave(&dev.lock);
    qres = os_typed_listener_slot_wait_quiesce_locked(&dev.slot, &dev.lock,
                                                      &flags,
                                                      OS_DEADLINE_MS(500),
                                                      OS_DOMAIN_USB);
    TEST_CHECK(qres.code == OS_OK);
    TEST_CHECK(os_typed_listener_slot_is_idle_locked(&dev.slot));
    spin_unlock_irqrestore(&dev.lock, flags);

    /* Safe to free ld immediately after wait_quiesce_locked returns OS_OK */
    TEST_CHECK(ld->calls == 1u);
    free(ld);
    ld = NULL;

    TEST_CHECK(test_thread_join(cb_th));
    TEST_CHECK(cb_ctx.invoked);
    TEST_CHECK(cb_ctx.observed_magic == UINT32_C(0xD00D0004));
    (void)nxsem_destroy(&cb_ctx.in_cb_sem);

    TEST_CHECK(test_thread_join(u2_th));
    TEST_CHECK(u2_ctx.ok);
    (void)nxsem_destroy(&u2_ctx.started_sem);

    /* Direct leave_locked + notify_quiesce pair check */
    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_listener_slot_enter_locked(&dev.slot));
    TEST_CHECK(!os_typed_listener_slot_is_idle_locked(&dev.slot));
    wake_n = os_typed_listener_slot_leave_locked(&dev.slot);
    TEST_CHECK(os_typed_listener_slot_is_idle_locked(&dev.slot));
    spin_unlock_irqrestore(&dev.lock, flags);
    os_typed_wq_post(wake_n);
  }

  os_typed_listener_slot_destroy(&dev.slot);
  return 0;
}

/* =========================================================================
 * 6. ISR-Safe Intrusive Multi-Watcher List (os_typed_watcher_list)
 * =========================================================================
 */

typedef struct mock_watcher
{
  void (*on_event)(struct mock_watcher *self, uint32_t events);
  os_typed_watcher_node node;
  uint32_t              magic;
#ifdef _WIN32
  volatile LONG         calls;
  volatile LONG         seen_events;
#else
  uint32_t              calls;
  uint32_t              seen_events;
#endif
  uint32_t              observed_magic;
  uint32_t              block_on_event;
  sem_t                *entered_sem;
  sem_t                *release_sem;
} mock_watcher;

static uint32_t mw_calls(const mock_watcher *w)
{
#ifdef _WIN32
  return (uint32_t)InterlockedCompareExchange((volatile LONG *)&w->calls, 0, 0);
#else
  return __atomic_load_n(&w->calls, __ATOMIC_ACQUIRE);
#endif
}

static uint32_t mw_events(const mock_watcher *w)
{
#ifdef _WIN32
  return (uint32_t)InterlockedCompareExchange((volatile LONG *)&w->seen_events,
                                              0, 0);
#else
  return __atomic_load_n(&w->seen_events, __ATOMIC_ACQUIRE);
#endif
}

typedef struct mock_watcher_dev
{
  spinlock_t            lock;
  os_typed_watcher_list list;
  bool                  stop_after_first;
} mock_watcher_dev;

static void mock_watcher_cb(mock_watcher *self, uint32_t events)
{
  uint32_t m = self->magic;
  self->observed_magic = m;
#ifdef _WIN32
  InterlockedOr(&self->seen_events, (LONG)events);
  InterlockedIncrement(&self->calls);
#else
  __atomic_fetch_or(&self->seen_events, events, __ATOMIC_RELAXED);
  __atomic_fetch_add(&self->calls, 1u, __ATOMIC_RELAXED);
#endif
  if (self->block_on_event != 0u && (events & self->block_on_event) != 0u)
    {
      if (self->entered_sem != NULL)
        {
          (void)nxsem_post(self->entered_sem);
        }
      if (self->release_sem != NULL)
        {
          (void)nxsem_wait_uninterruptible(self->release_sem);
        }
      /* Re-read magic right before exiting callback so ASan traps any UAF */
      self->observed_magic = self->magic;
    }
}

static void mock_watcher_dispatch(mock_watcher_dev *dev, uint32_t events)
{
  os_typed_watcher_cursor cursor;
  irqstate_t flags;
  bool has_batch;

  flags = spin_lock_irqsave(&dev->lock);
  has_batch = os_typed_watcher_cursor_begin_locked(&dev->list, &cursor, events);
  spin_unlock_irqrestore(&dev->lock, flags);

  while (has_batch)
    {
      uint32_t i;

      for (i = 0u; i < cursor.count; i++)
        {
          mock_watcher *w = OS_CONTAINER_OF(cursor.batch[i], mock_watcher, node);
          w->on_event(w, cursor.hits[i]);
        }

      flags = spin_lock_irqsave(&dev->lock);
      if (dev->stop_after_first)
        {
          os_typed_watcher_cursor_end_unlock(&dev->list, &cursor,
                                             &dev->lock, flags);
          break;
        }
      has_batch = os_typed_watcher_cursor_next_unlock(&dev->list, &cursor,
                                                      &dev->lock, flags);
    }
}

typedef struct watcher_dispatch_ctx
{
  mock_watcher_dev *dev;
  uint32_t          events;
} watcher_dispatch_ctx;

static test_thread_ret_t TEST_THREAD_CALL watcher_dispatch_worker(void *arg)
{
  watcher_dispatch_ctx *ctx = (watcher_dispatch_ctx *)arg;
  mock_watcher_dispatch(ctx->dev, ctx->events);
  return TEST_THREAD_RET_ZERO;
}

typedef struct watcher_unwatch_ctx
{
  mock_watcher_dev *dev;
  mock_watcher     *target;
  bool              detach_first;
  bool              removed;
  volatile int      done;
} watcher_unwatch_ctx;

static test_thread_ret_t TEST_THREAD_CALL watcher_unwatch_worker(void *arg)
{
  watcher_unwatch_ctx *ctx = (watcher_unwatch_ctx *)arg;
  irqstate_t flags = spin_lock_irqsave(&ctx->dev->lock);

  if (ctx->detach_first)
    {
      ctx->removed = os_typed_watcher_list_detach_and_drain_locked(
        &ctx->dev->list, &ctx->target->node, &ctx->dev->lock, &flags);
    }
  else
    {
      os_typed_watcher_list_drain_node_locked(
        &ctx->dev->list, &ctx->target->node, &ctx->dev->lock, &flags);
      ctx->removed = true;
    }
  spin_unlock_irqrestore(&ctx->dev->lock, flags);
  ctx->done = 1;
  return TEST_THREAD_RET_ZERO;
}

typedef struct watcher_drain_all_ctx
{
  mock_watcher_dev *dev;
  volatile int      done;
} watcher_drain_all_ctx;

static test_thread_ret_t TEST_THREAD_CALL watcher_drain_all_worker(void *arg)
{
  watcher_drain_all_ctx *ctx = (watcher_drain_all_ctx *)arg;
  irqstate_t flags = spin_lock_irqsave(&ctx->dev->lock);

  os_typed_watcher_list_drain_all_locked(&ctx->dev->list, &ctx->dev->lock,
                                         &flags);
  os_typed_watcher_list_destroy(&ctx->dev->list);
  spin_unlock_irqrestore(&ctx->dev->lock, flags);
  ctx->done = 1;
  return TEST_THREAD_RET_ZERO;
}

static int test_watcher_list(void)
{
  mock_watcher_dev dev;
  mock_watcher w1;
  mock_watcher w2;
  mock_watcher w0;
  os_typed_watcher_cursor dummy_cursor;
  irqstate_t flags;
  os_result res;

  memset(&dev, 0, sizeof(dev));
  spin_lock_init(&dev.lock);

  /* Defensive NULL checks */
  os_typed_watcher_list_init(NULL);
  os_typed_watcher_list_destroy(NULL);
  os_typed_watcher_list_init(&dev.list);
  TEST_CHECK(os_typed_watcher_list_add_locked(NULL, &w1.node, 1u,
                                              OS_DOMAIN_USB).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, NULL, 1u,
                                              OS_DOMAIN_USB).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(!os_typed_watcher_list_detach_locked(NULL, &w1.node));
  TEST_CHECK(!os_typed_watcher_list_detach_locked(&dev.list, NULL));
  TEST_CHECK(!os_typed_watcher_list_pin_locked(NULL, &w1.node));
  TEST_CHECK(!os_typed_watcher_list_pin_locked(&dev.list, NULL));
  TEST_CHECK(!os_typed_watcher_cursor_begin_locked(NULL, &dummy_cursor, 1u));
  TEST_CHECK(!os_typed_watcher_cursor_begin_locked(&dev.list, NULL, 1u));
  TEST_CHECK(!os_typed_watcher_cursor_begin_locked(&dev.list, &dummy_cursor, 0u));
  TEST_CHECK(!os_typed_watcher_cursor_begin_locked(&dev.list, &dummy_cursor, 1u));

  /* 6a. Add, duplicate reject, event_mask == 0 allowed, exact mask filtering */
  memset(&w1, 0, sizeof(w1));
  memset(&w2, 0, sizeof(w2));
  memset(&w0, 0, sizeof(w0));
  w1.on_event = mock_watcher_cb;
  w1.magic = UINT32_C(0x11110001);
  w2.on_event = mock_watcher_cb;
  w2.magic = UINT32_C(0x22220002);
  w0.on_event = mock_watcher_cb;
  w0.magic = UINT32_C(0x00000000);

  flags = spin_lock_irqsave(&dev.lock);
  TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w1.node,
                                              0x01u | 0x04u,
                                              OS_DOMAIN_USB).code == OS_OK);
  res = os_typed_watcher_list_add_locked(&dev.list, &w1.node, 0x02u,
                                         OS_DOMAIN_USB);
  TEST_CHECK(res.code == OS_ALREADY_EXISTS && res.domain == OS_DOMAIN_USB);
  TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w2.node,
                                              0x02u | 0x04u,
                                              OS_DOMAIN_STORAGE).code == OS_OK);
  TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w0.node,
                                              0u,
                                              OS_DOMAIN_STORAGE).code == OS_OK);
  spin_unlock_irqrestore(&dev.lock, flags);

  mock_watcher_dispatch(&dev, 0u);
  mock_watcher_dispatch(&dev, 0x08u);
  TEST_CHECK(mw_calls(&w1) == 0u && mw_calls(&w2) == 0u && mw_calls(&w0) == 0u);
  TEST_CHECK(dev.list.active_dispatches == 0u);

  mock_watcher_dispatch(&dev, 0x01u | 0x08u);
  TEST_CHECK(mw_calls(&w1) == 1u && mw_events(&w1) == 0x01u);
  TEST_CHECK(mw_calls(&w2) == 0u && mw_calls(&w0) == 0u);

  mock_watcher_dispatch(&dev, 0x06u);
  TEST_CHECK(mw_calls(&w1) == 2u && mw_events(&w1) == (0x01u | 0x04u));
  TEST_CHECK(mw_calls(&w2) == 1u && mw_events(&w2) == 0x06u);
  TEST_CHECK(mw_calls(&w0) == 0u);

  flags = spin_lock_irqsave(&dev.lock);
  TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
               &dev.list, &w1.node, &dev.lock, &flags));
  TEST_CHECK(!os_typed_watcher_list_detach_and_drain_locked(
               &dev.list, &w1.node, &dev.lock, &flags));
  TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
               &dev.list, &w2.node, &dev.lock, &flags));
  TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
               &dev.list, &w0.node, &dev.lock, &flags));
  spin_unlock_irqrestore(&dev.lock, flags);
  TEST_CHECK(dev.list.head == NULL && dev.list.active_dispatches == 0u);

  /* 6b. Strict Detach->Drain non-starvation + self-drain UAF-proof poison */
  {
    mock_watcher *w_storm = (mock_watcher *)calloc(1u, sizeof(mock_watcher));
    mock_watcher *w_self = (mock_watcher *)calloc(1u, sizeof(mock_watcher));
    mock_watcher *w_idle = (mock_watcher *)calloc(1u, sizeof(mock_watcher));
    sem_t storm_in;
    sem_t storm_rel;
    sem_t self_in;
    sem_t self_rel;
    watcher_dispatch_ctx d_storm;
    watcher_dispatch_ctx d_self;
    watcher_unwatch_ctx u_self;
    test_thread_t th_storm;
    test_thread_t th_self;
    test_thread_t th_unwatch;

    TEST_CHECK(w_storm != NULL && w_self != NULL && w_idle != NULL);
    TEST_CHECK(nxsem_init(&storm_in, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&storm_rel, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&self_in, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&self_rel, 0, 0) == 0);

    w_storm->on_event = mock_watcher_cb;
    w_storm->magic = UINT32_C(0x5700A001);
    w_storm->block_on_event = 0x01u;
    w_storm->entered_sem = &storm_in;
    w_storm->release_sem = &storm_rel;

    w_self->on_event = mock_watcher_cb;
    w_self->magic = UINT32_C(0x5E1F0002);
    w_self->block_on_event = 0x02u;
    w_self->entered_sem = &self_in;
    w_self->release_sem = &self_rel;

    w_idle->on_event = mock_watcher_cb;
    w_idle->magic = UINT32_C(0x1D1E0003);

    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w_storm->node,
                                                0x01u, OS_DOMAIN_CORE).code ==
               OS_OK);
    TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w_self->node,
                                                0x02u, OS_DOMAIN_CORE).code ==
               OS_OK);
    TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w_idle->node,
                                                0x04u, OS_DOMAIN_CORE).code ==
               OS_OK);
    spin_unlock_irqrestore(&dev.lock, flags);

    d_storm.dev = &dev;
    d_storm.events = 0x01u;
    TEST_CHECK(test_thread_start(&th_storm, watcher_dispatch_worker, &d_storm));
    TEST_CHECK(nxsem_wait_uninterruptible(&storm_in) == 0);

    /* Unwatching unrelated w_idle MUST complete immediately + safe poison/free */
    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
                 &dev.list, &w_idle->node, &dev.lock, &flags));
    spin_unlock_irqrestore(&dev.lock, flags);
    memset(w_idle, 0xDD, sizeof(*w_idle));
    free(w_idle);

    /* Block w_self in its own callback, launch unwatch(w_self) -> MUST wait */
    d_self.dev = &dev;
    d_self.events = 0x02u;
    TEST_CHECK(test_thread_start(&th_self, watcher_dispatch_worker, &d_self));
    TEST_CHECK(nxsem_wait_uninterruptible(&self_in) == 0);

    memset(&u_self, 0, sizeof(u_self));
    u_self.dev = &dev;
    u_self.target = w_self;
    u_self.detach_first = true;
    TEST_CHECK(test_thread_start(&th_unwatch, watcher_unwatch_worker, &u_self));
    test_sleep_ms(30u);
    TEST_CHECK(u_self.done == 0);

    /* Release ONLY w_self while w_storm stays blocked: unwatch finishes */
    (void)nxsem_post(&self_rel);
    TEST_CHECK(test_thread_join(th_unwatch));
    TEST_CHECK(u_self.removed && u_self.done == 1);
    TEST_CHECK(mw_calls(w_self) == 1u &&
               w_self->observed_magic == UINT32_C(0x5E1F0002));
    memset(w_self, 0xDD, sizeof(*w_self));
    free(w_self);
    TEST_CHECK(test_thread_join(th_self));

    /* Release w_storm and clean up */
    (void)nxsem_post(&storm_rel);
    TEST_CHECK(test_thread_join(th_storm));
    TEST_CHECK(mw_calls(w_storm) == 1u &&
               w_storm->observed_magic == UINT32_C(0x5700A001));
    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
                 &dev.list, &w_storm->node, &dev.lock, &flags));
    spin_unlock_irqrestore(&dev.lock, flags);
    free(w_storm);

    (void)nxsem_destroy(&storm_in);
    (void)nxsem_destroy(&storm_rel);
    (void)nxsem_destroy(&self_in);
    (void)nxsem_destroy(&self_rel);
  }

  /* 6c. >8 watchers (12): concurrent nested dual-sentinel dispatch + mid-batch
   *     unwatch & 0xDD poison/free of exact batch-2 head nodes + late add.
   */
  {
    mock_watcher *many[12];
    mock_watcher w_late;
    sem_t in_a;
    sem_t rel_a;
    sem_t in_b;
    sem_t rel_b;
    watcher_dispatch_ctx da;
    watcher_dispatch_ctx db;
    test_thread_t tha;
    test_thread_t thb;
    uint32_t i;

    TEST_CHECK(nxsem_init(&in_a, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&rel_a, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&in_b, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&rel_b, 0, 0) == 0);

    flags = spin_lock_irqsave(&dev.lock);
    for (i = 0u; i < 12u; i++)
      {
        many[i] = (mock_watcher *)calloc(1u, sizeof(mock_watcher));
        TEST_CHECK(many[i] != NULL);
        many[i]->on_event = mock_watcher_cb;
        many[i]->magic = UINT32_C(0xC0DE0000) + i;
        TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &many[i]->node,
                                                    0x01u | 0x02u,
                                                    OS_DOMAIN_CORE).code ==
                   OS_OK);
      }
    spin_unlock_irqrestore(&dev.lock, flags);

    /* LIFO order: head is many[11]; batch 1 = many[11..4], batch 2 = many[3..0].
     * Dispatch A pauses inside many[11]; Dispatch B pauses inside many[10].
     * Both splice stack-local sentinels right before many[3]!
     */
    many[11]->block_on_event = 0x01u;
    many[11]->entered_sem = &in_a;
    many[11]->release_sem = &rel_a;

    many[10]->block_on_event = 0x02u;
    many[10]->entered_sem = &in_b;
    many[10]->release_sem = &rel_b;

    da.dev = &dev;
    da.events = 0x01u;
    db.dev = &dev;
    db.events = 0x02u;
    TEST_CHECK(test_thread_start(&tha, watcher_dispatch_worker, &da));
    TEST_CHECK(nxsem_wait_uninterruptible(&in_a) == 0);
    TEST_CHECK(test_thread_start(&thb, watcher_dispatch_worker, &db));
    TEST_CHECK(nxsem_wait_uninterruptible(&in_b) == 0);

    /* Detach, 0xDD-poison, and free exact batch-2 head nodes many[3] & many[2]
     * while BOTH sentinels are live right before many[3]! Also prepend w_late.
     */
    memset(&w_late, 0, sizeof(w_late));
    w_late.on_event = mock_watcher_cb;
    w_late.magic = UINT32_C(0x1A7E0001);

    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
                 &dev.list, &many[3]->node, &dev.lock, &flags));
    TEST_CHECK(os_typed_watcher_list_detach_and_drain_locked(
                 &dev.list, &many[2]->node, &dev.lock, &flags));
    TEST_CHECK(os_typed_watcher_list_add_locked(&dev.list, &w_late.node,
                                                0x01u | 0x02u,
                                                OS_DOMAIN_CORE).code == OS_OK);
    spin_unlock_irqrestore(&dev.lock, flags);

    memset(many[3], 0xDD, sizeof(*many[3]));
    free(many[3]);
    many[3] = NULL;
    memset(many[2], 0xDD, sizeof(*many[2]));
    free(many[2]);
    many[2] = NULL;

    /* Release B first (inner sentinel) then A (outer sentinel) */
    (void)nxsem_post(&rel_b);
    (void)nxsem_post(&rel_a);
    TEST_CHECK(test_thread_join(thb));
    TEST_CHECK(test_thread_join(tha));

    TEST_CHECK(dev.list.active_dispatches == 0u);
    TEST_CHECK(mw_calls(&w_late) == 0u);
    for (i = 0u; i < 12u; i++)
      {
        if (i == 2u || i == 3u)
          {
            continue;
          }
        TEST_CHECK(mw_calls(many[i]) == 2u);
        TEST_CHECK(mw_events(many[i]) == (0x01u | 0x02u));
        TEST_CHECK(many[i]->observed_magic == UINT32_C(0xC0DE0000) + i);
      }

    /* Early abort after batch 1 via cursor_end_unlock unlinks sentinel cleanly */
    many[11]->block_on_event = 0u;
    many[10]->block_on_event = 0u;
    dev.stop_after_first = true;
    mock_watcher_dispatch(&dev, 0x01u);
    dev.stop_after_first = false;
    TEST_CHECK(dev.list.active_dispatches == 0u);
    /* w_late is at head so it ran in batch 1; many[0] is in batch 2 so skipped */
    TEST_CHECK(mw_calls(&w_late) == 1u);
    TEST_CHECK(mw_calls(many[0]) == 2u);

    /* Clean all via drain_all_locked */
    flags = spin_lock_irqsave(&dev.lock);
    os_typed_watcher_list_drain_all_locked(&dev.list, &dev.lock, &flags);
    spin_unlock_irqrestore(&dev.lock, flags);
    TEST_CHECK(dev.list.head == NULL && dev.list.active_dispatches == 0u);

    for (i = 0u; i < 12u; i++)
      {
        free(many[i]);
      }
    (void)nxsem_destroy(&in_a);
    (void)nxsem_destroy(&rel_a);
    (void)nxsem_destroy(&in_b);
    (void)nxsem_destroy(&rel_b);
  }

  /* 6d. pin_locked / unpin_batch_unlock + drain_node_locked on detached node */
  {
    mock_watcher wp;
    os_typed_watcher_node *pin_arr[1];
    watcher_unwatch_ctx u_pin;
    test_thread_t th_pin;

    memset(&wp, 0, sizeof(wp));
    flags = spin_lock_irqsave(&dev.lock);
    TEST_CHECK(os_typed_watcher_list_pin_locked(&dev.list, &wp.node));
    TEST_CHECK(dev.list.active_dispatches == 1u);
    spin_unlock_irqrestore(&dev.lock, flags);

    memset(&u_pin, 0, sizeof(u_pin));
    u_pin.dev = &dev;
    u_pin.target = &wp;
    u_pin.detach_first = false;
    TEST_CHECK(test_thread_start(&th_pin, watcher_unwatch_worker, &u_pin));
    test_sleep_ms(25u);
    TEST_CHECK(u_pin.done == 0);

    pin_arr[0] = &wp.node;
    flags = spin_lock_irqsave(&dev.lock);
    os_typed_watcher_list_unpin_batch_unlock(&dev.list, pin_arr, 1u,
                                             &dev.lock, flags);
    TEST_CHECK(test_thread_join(th_pin));
    TEST_CHECK(u_pin.done == 1 && dev.list.active_dispatches == 0u);
  }

  /* 6e. drain_all_locked + immediate poison/free of heap device under ASan */
  {
    mock_watcher_dev *hdev =
      (mock_watcher_dev *)calloc(1u, sizeof(mock_watcher_dev));
    mock_watcher wa;
    mock_watcher wb;
    sem_t in_sem;
    sem_t rel_sem;
    watcher_dispatch_ctx dctx;
    watcher_drain_all_ctx drctx;
    test_thread_t th_disp;
    test_thread_t th_drain;

    TEST_CHECK(hdev != NULL);
    spin_lock_init(&hdev->lock);
    os_typed_watcher_list_init(&hdev->list);
    TEST_CHECK(nxsem_init(&in_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&rel_sem, 0, 0) == 0);

    memset(&wa, 0, sizeof(wa));
    memset(&wb, 0, sizeof(wb));
    wa.on_event = mock_watcher_cb;
    wa.magic = UINT32_C(0xAAAA0001);
    wa.block_on_event = 0x01u;
    wa.entered_sem = &in_sem;
    wa.release_sem = &rel_sem;
    wb.on_event = mock_watcher_cb;
    wb.magic = UINT32_C(0xBBBB0002);

    flags = spin_lock_irqsave(&hdev->lock);
    TEST_CHECK(os_typed_watcher_list_add_locked(&hdev->list, &wa.node,
                                                0x01u, OS_DOMAIN_CORE).code ==
               OS_OK);
    TEST_CHECK(os_typed_watcher_list_add_locked(&hdev->list, &wb.node,
                                                0x02u, OS_DOMAIN_CORE).code ==
               OS_OK);
    spin_unlock_irqrestore(&hdev->lock, flags);

    dctx.dev = hdev;
    dctx.events = 0x01u;
    TEST_CHECK(test_thread_start(&th_disp, watcher_dispatch_worker, &dctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&in_sem) == 0);

    drctx.dev = hdev;
    drctx.done = 0;
    TEST_CHECK(test_thread_start(&th_drain, watcher_drain_all_worker, &drctx));
    test_sleep_ms(30u);
    TEST_CHECK(drctx.done == 0);

    (void)nxsem_post(&rel_sem);
    TEST_CHECK(test_thread_join(th_drain));
    TEST_CHECK(drctx.done == 1);
    TEST_CHECK(hdev->list.head == NULL && hdev->list.active_dispatches == 0u);

    /* Free heap device immediately while th_disp may still be returning from
     * watcher_post_waiters — ASan traps any post-wake lock/list touch!
     */
    memset(hdev, 0xDD, sizeof(*hdev));
    free(hdev);

    TEST_CHECK(test_thread_join(th_disp));
    TEST_CHECK(mw_calls(&wa) == 1u && wa.observed_magic == UINT32_C(0xAAAA0001));
    (void)nxsem_destroy(&in_sem);
    (void)nxsem_destroy(&rel_sem);
  }

  os_typed_watcher_list_destroy(&dev.list);
  return 0;
}

int main(void)
{
  if (test_deadlines() != 0)
    {
      return 1;
    }

  if (test_registry() != 0)
    {
      return 1;
    }

  if (test_session_lifecycle() != 0)
    {
      return 1;
    }

  if (test_pi_lock() != 0)
    {
      return 1;
    }

  if (test_listener_slot() != 0)
    {
      return 1;
    }

  if (test_watcher_list() != 0)
    {
      return 1;
    }

  printf("test_core_gravity: PASS\n");
  return 0;
}
