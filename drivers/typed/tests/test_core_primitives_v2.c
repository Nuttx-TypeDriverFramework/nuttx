#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#endif

#include <drivers/typed/core/internal.h>
#include <drivers/typed/core/multi_session.h>
#include <drivers/typed/core/shared_bus.h>
#include <drivers/typed/core/thread_internal.h>
#include <drivers/typed/platform/platform_internal.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/typed/waitset.h>
#include <nuttx/wdog.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef ECANCELED
#  define ECANCELED 125
#endif
#ifndef EINTR
#  define EINTR 4
#endif
#ifndef ENOMEM
#  define ENOMEM 12
#endif
#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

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

typedef HANDLE test_thread_t;
typedef DWORD test_thread_ret_t;
#define TEST_THREAD_CALL WINAPI
#define TEST_THREAD_RET_ZERO 0u

static bool test_thread_start(test_thread_t *out,
                              LPTHREAD_START_ROUTINE fn,
                              void *arg)
{
  HANDLE h = CreateThread(NULL, 0, fn, arg, 0, NULL);
  if (h == NULL)
    {
      return false;
    }
  *out = h;
  return true;
}

static bool test_thread_join(test_thread_t th)
{
  DWORD rc = WaitForSingleObject(th, 15000u);
  CloseHandle(th);
  return rc == WAIT_OBJECT_0;
}

static void test_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}

/* =========================================================================
 * T1: os_typed_waiter / os_typed_wait_queue S0-S3, spurious OS_OK,
 *     delayed post after timeout (zero stack-UAF), TLS fault injection
 * =========================================================================
 */

typedef struct t1_delayed_post_ctx
{
  os_typed_waiter *ready;
  uint32_t         delay_ms;
  volatile bool    posted;
} t1_delayed_post_ctx;

static test_thread_ret_t TEST_THREAD_CALL t1_delayed_post_worker(void *arg)
{
  t1_delayed_post_ctx *ctx = (t1_delayed_post_ctx *)arg;
  test_sleep_ms(ctx->delay_ms);
  __atomic_store_n(&ctx->posted, true, __ATOMIC_RELEASE);
  os_typed_wq_post(ctx->ready);
  return TEST_THREAD_RET_ZERO;
}

typedef struct t1_wq_env
{
  spinlock_t          lock;
  os_typed_wait_queue q;
  bool                busy;
  bool                flip_on_pred;
  uint32_t            pred_calls;
} t1_wq_env;

static bool t1_pred_busy(os_typed_wait_queue *q, uintptr_t arg)
{
  t1_wq_env *env = OS_CONTAINER_OF(q, t1_wq_env, q);
  (void)arg;
  env->pred_calls++;
  if (env->flip_on_pred && env->pred_calls >= 2u)
    {
      env->busy = false;
    }
  return env->busy;
}

typedef struct t1_force_worker_ctx
{
  t1_wq_env *env;
  int        inj_err;
  uint32_t   inj_count;
  bool       inject_oom;
  uint32_t   worker_hits;
  sem_t      started;
  bool       done_idle;
} t1_force_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL t1_force_worker(void *arg)
{
  t1_force_worker_ctx *ctx = (t1_force_worker_ctx *)arg;
  irqstate_t flags;

  host_fault_inject_reset();
  if (ctx->inject_oom)
    {
      host_fault_inject_sem_init_err(-ENOMEM, ctx->inj_count);
    }
  else
    {
      host_fault_inject_sem_wait_err(ctx->inj_err, ctx->inj_count);
    }

  (void)nxsem_post(&ctx->started);
  flags = spin_lock_irqsave(&ctx->env->lock);
  os_typed_wq_wait_force_locked(&ctx->env->q, &ctx->env->lock, &flags,
                                0u, t1_pred_busy, 0u);
  ctx->done_idle = !ctx->env->busy;
  spin_unlock_irqrestore(&ctx->env->lock, flags);

  ctx->worker_hits = ctx->inject_oom
                       ? host_fault_inject_sem_init_hits()
                       : host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct t1_wake_all_ctx
{
  t1_wq_env *env;
  uint32_t   harvested_count;
} t1_wake_all_ctx;

static test_thread_ret_t TEST_THREAD_CALL t1_wake_all_worker(void *arg)
{
  t1_wake_all_ctx *ctx = (t1_wake_all_ctx *)arg;
  os_typed_waiter *ready;
  os_typed_waiter *it;
  uint32_t n = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&ctx->env->lock);
  ctx->env->busy = false;
  ready = os_typed_wq_harvest_all_locked(&ctx->env->q, OS_TYPED_WAIT_NONE);
  spin_unlock_irqrestore(&ctx->env->lock, flags);

  for (it = ready; it != NULL; it = it->next)
    {
      n++;
    }
  ctx->harvested_count = n;
  os_typed_wq_post(ready);
  return TEST_THREAD_RET_ZERO;
}

static int test_t1_wait_queue(void)
{
  t1_wq_env env;
  os_typed_waiter w1;
  os_typed_waiter w2;
  os_typed_waiter *ready;
  os_typed_waiter *spliced = NULL;
  os_typed_waiter **splice_tail = &spliced;
  irqstate_t flags;
  os_result res;

  spin_lock_init(&env.lock);
  os_typed_wq_init(&env.q);
  env.busy = true;
  env.flip_on_pred = false;
  env.pred_calls = 0u;

  /* Normalization of OS_TYPED_WAIT_NONE -> OS_TYPED_WAIT_WOKEN & reuse reset */
  TEST_CHECK(os_typed_waiter_init(&w1, 11u));
  TEST_CHECK(os_typed_waiter_init(&w2, 22u));
  TEST_CHECK(!os_typed_waiter_is_harvested(&w1));

  flags = spin_lock_irqsave(&env.lock);
  os_typed_wq_push_head_locked(&env.q, &w1);
  os_typed_wq_push_head_locked(&env.q, &w2);
  ready = NULL;
  os_typed_wq_harvest_tag_locked(&env.q, 11u, true, OS_TYPED_WAIT_NONE, &ready);
  TEST_CHECK(ready == &w1 && !w1.linked && os_typed_waiter_is_harvested(&w1));
  TEST_CHECK(w1.outcome == (uint8_t)OS_TYPED_WAIT_WOKEN);
  TEST_CHECK(w2.linked && !os_typed_waiter_is_harvested(&w2));

  os_typed_wq_splice(&splice_tail, ready);
  ready = os_typed_wq_harvest_all_locked(&env.q, OS_TYPED_WAIT_NONE);
  TEST_CHECK(ready == &w2 && w2.outcome == (uint8_t)OS_TYPED_WAIT_WOKEN);
  os_typed_wq_splice(&splice_tail, ready);
  spin_unlock_irqrestore(&env.lock, flags);

  os_typed_wq_post(spliced);
  TEST_CHECK(nxsem_trywait(&w1.sem) == 0);
  TEST_CHECK(nxsem_trywait(&w2.sem) == 0);

  /* Spurious OS_OK while still linked: wait_finish_locked unlinks & returns false */
  flags = spin_lock_irqsave(&env.lock);
  os_typed_wq_push_head_locked(&env.q, &w1);
  TEST_CHECK(w1.outcome == (uint8_t)OS_TYPED_WAIT_NONE && w1.linked);
  TEST_CHECK(!os_typed_wq_wait_finish_locked(&env.q, &w1, &env.lock, &flags,
                                             OS_RESULT_OK));
  TEST_CHECK(!w1.linked && os_typed_wq_empty_locked(&env.q));

  /* Timeout before harvest: unlinks & returns false */
  os_typed_wq_push_head_locked(&env.q, &w1);
  TEST_CHECK(!os_typed_wq_wait_finish_locked(&env.q, &w1, &env.lock, &flags,
                                             os_core_res(OS_TIMEOUT)));
  TEST_CHECK(!w1.linked && os_typed_wq_empty_locked(&env.q));
  spin_unlock_irqrestore(&env.lock, flags);

  os_typed_waiter_destroy(&w1);
  os_typed_waiter_destroy(&w2);

  /* Timeout AFTER harvest with 5ms delayed post (ASan checks zero stack-UAF) */
  {
    os_typed_waiter local_w;
    t1_delayed_post_ctx dctx;
    test_thread_t dth;

    TEST_CHECK(os_typed_waiter_init(&local_w, 0u));
    flags = spin_lock_irqsave(&env.lock);
    os_typed_wq_push_head_locked(&env.q, &local_w);
    dctx.ready = os_typed_wq_harvest_all_locked(&env.q, OS_TYPED_WAIT_WOKEN);
    dctx.delay_ms = 5u;
    dctx.posted = false;
    spin_unlock_irqrestore(&env.lock, flags);

    TEST_CHECK(test_thread_start(&dth, t1_delayed_post_worker, &dctx));
    flags = spin_lock_irqsave(&env.lock);
    TEST_CHECK(os_typed_wq_wait_finish_locked(&env.q, &local_w, &env.lock,
                                              &flags,
                                              os_core_res(OS_TIMEOUT)));
    spin_unlock_irqrestore(&env.lock, flags);
    TEST_CHECK(__atomic_load_n(&dctx.posted, __ATOMIC_ACQUIRE));
    os_typed_waiter_destroy(&local_w);
    TEST_CHECK(test_thread_join(dth));
  }

  /* TLS -EINTR and -ECANCELED x10 inside real blocking worker threads */
  {
    const int errs[2] = { -ECANCELED, -EINTR };
    int k;
    for (k = 0; k < 2; k++)
      {
        t1_force_worker_ctx wctx;
        test_thread_t th;

        env.busy = true;
        env.flip_on_pred = false;
        wctx.env = &env;
        wctx.inj_err = errs[k];
        wctx.inj_count = 10u;
        wctx.inject_oom = false;
        wctx.worker_hits = 0u;
        wctx.done_idle = false;
        TEST_CHECK(nxsem_init(&wctx.started, 0, 0) == 0);
        TEST_CHECK(test_thread_start(&th, t1_force_worker, &wctx));
        TEST_CHECK(nxsem_wait_uninterruptible(&wctx.started) == 0);

        for (;;)
          {
            bool has_w;
            flags = spin_lock_irqsave(&env.lock);
            has_w = !os_typed_wq_empty_locked(&env.q);
            spin_unlock_irqrestore(&env.lock, flags);
            if (has_w)
              {
                break;
              }
            test_sleep_ms(1u);
          }

        test_sleep_ms(12u);
        flags = spin_lock_irqsave(&env.lock);
        env.busy = false;
        ready = os_typed_wq_harvest_all_locked(&env.q, OS_TYPED_WAIT_WOKEN);
        spin_unlock_irqrestore(&env.lock, flags);
        os_typed_wq_post(ready);

        TEST_CHECK(test_thread_join(th));
        (void)nxsem_destroy(&wctx.started);
        TEST_CHECK(wctx.done_idle);
        TEST_CHECK(wctx.worker_hits >= 10u);
      }
  }

  /* waiter_init OOM retry inside wait_force_locked */
  {
    t1_force_worker_ctx wctx;
    test_thread_t th;

    env.busy = true;
    env.flip_on_pred = false;
    wctx.env = &env;
    wctx.inj_err = -ENOMEM;
    wctx.inj_count = 3u;
    wctx.inject_oom = true;
    wctx.worker_hits = 0u;
    wctx.done_idle = false;
    TEST_CHECK(nxsem_init(&wctx.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th, t1_force_worker, &wctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&wctx.started) == 0);

    test_sleep_ms(10u);
    flags = spin_lock_irqsave(&env.lock);
    env.busy = false;
    ready = os_typed_wq_harvest_all_locked(&env.q, OS_TYPED_WAIT_WOKEN);
    spin_unlock_irqrestore(&env.lock, flags);
    os_typed_wq_post(ready);

    TEST_CHECK(test_thread_join(th));
    (void)nxsem_destroy(&wctx.started);
    TEST_CHECK(wctx.done_idle);
    TEST_CHECK(wctx.worker_hits > 0u);
  }

  /* Predicate flips after waiter_init -> continue re-check returns OS_OK */
  env.busy = true;
  env.flip_on_pred = true;
  env.pred_calls = 0u;
  flags = spin_lock_irqsave(&env.lock);
  res = os_typed_wq_wait_deadline_locked(&env.q, &env.lock, &flags, 0u,
                                         t1_pred_busy, 0u,
                                         OS_DEADLINE_MS(200), OS_DOMAIN_CORE);
  spin_unlock_irqrestore(&env.lock, flags);
  TEST_CHECK(res.code == OS_OK && !env.busy && env.pred_calls >= 3u);

  /* Concurrent wake_all: at-most-one poster harvests each waiter */
  {
    os_typed_waiter cw;
    t1_wake_all_ctx c1;
    t1_wake_all_ctx c2;
    test_thread_t t1;
    test_thread_t t2;

    TEST_CHECK(os_typed_waiter_init(&cw, 0u));
    env.busy = true;
    flags = spin_lock_irqsave(&env.lock);
    os_typed_wq_push_head_locked(&env.q, &cw);
    spin_unlock_irqrestore(&env.lock, flags);

    c1.env = &env;
    c1.harvested_count = 0u;
    c2.env = &env;
    c2.harvested_count = 0u;
    TEST_CHECK(test_thread_start(&t1, t1_wake_all_worker, &c1));
    TEST_CHECK(test_thread_start(&t2, t1_wake_all_worker, &c2));
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(c1.harvested_count + c2.harvested_count == 1u);
    os_typed_sem_drain_guaranteed_post(&cw.sem);
    os_typed_waiter_destroy(&cw);
  }

  /* Timeout coinciding with !still_busy_locked returns OS_OK */
  env.busy = true;
  env.flip_on_pred = false;
  host_fault_inject_reset();
  host_fault_inject_sem_init_err(-ENOMEM, 1u);
  flags = spin_lock_irqsave(&env.lock);
  res = os_typed_wq_wait_deadline_locked(&env.q, &env.lock, &flags, 0u,
                                         t1_pred_busy, 0u,
                                         OS_DEADLINE_MS(100), OS_DOMAIN_UART);
  spin_unlock_irqrestore(&env.lock, flags);
  TEST_CHECK(res.code == OS_NO_MEMORY && res.domain == OS_DOMAIN_UART);
  TEST_CHECK(host_fault_inject_sem_init_hits() == 1u);
  host_fault_inject_reset();

  return 0;
}

/* =========================================================================
 * T2: os_typed_drain_* multi-waiter, UINT32_MAX, ISR & zero heap-UAF
 * =========================================================================
 */

typedef struct t2_drain_host
{
  spinlock_t         lock;
  os_typed_drain_ref ref;
} t2_drain_host;

typedef struct t2_waiter_ctx
{
  t2_drain_host *host;
  bool           timed;
  uint32_t       worker_hits;
  os_result      res;
  sem_t          started;
} t2_waiter_ctx;

static test_thread_ret_t TEST_THREAD_CALL t2_waiter_worker(void *arg)
{
  t2_waiter_ctx *ctx = (t2_waiter_ctx *)arg;
  irqstate_t flags;

  host_fault_inject_reset();
  if (!ctx->timed)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 4u);
    }
  (void)nxsem_post(&ctx->started);

  flags = spin_lock_irqsave(&ctx->host->lock);
  if (ctx->timed)
    {
      ctx->res = os_typed_drain_wait_deadline_locked(&ctx->host->ref,
                                                     &ctx->host->lock,
                                                     &flags,
                                                     OS_DEADLINE_MS(2000),
                                                     OS_DOMAIN_USB);
    }
  else
    {
      os_typed_drain_wait_locked(&ctx->host->ref, &ctx->host->lock, &flags);
      ctx->res = OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&ctx->host->lock, flags);

  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_t2_drain_ref(void)
{
  t2_drain_host *host;
  irqstate_t flags = 0u;
  os_typed_waiter *ready;

  /* NULL safety on all 8 canonical functions */
  os_typed_drain_init(NULL);
  TEST_CHECK(os_typed_drain_is_idle_locked(NULL));
  TEST_CHECK(!os_typed_drain_try_enter_locked(NULL));
  TEST_CHECK(os_typed_drain_leave_locked(NULL) == NULL);
  os_typed_drain_post(NULL);
  os_typed_drain_leave(NULL, NULL);
  os_typed_drain_wait_locked(NULL, NULL, NULL);
  TEST_CHECK(os_typed_drain_wait_deadline_locked(NULL, NULL, NULL,
                                                 OS_DEADLINE_IMMEDIATE,
                                                 OS_DOMAIN_CORE).code ==
             OS_INVALID_ARGUMENT);

  host = (t2_drain_host *)malloc(sizeof(*host));
  TEST_CHECK(host != NULL);
  spin_lock_init(&host->lock);
  os_typed_drain_init(&host->ref);

  /* UINT32_MAX overflow protection */
  host->ref.count = UINT32_MAX;
  TEST_CHECK(!os_typed_drain_try_enter_locked(&host->ref));
  TEST_CHECK(host->ref.count == UINT32_MAX);
  host->ref.count = 0u;
  TEST_CHECK(os_typed_drain_leave_locked(&host->ref) == NULL);

  /* ISR safety */
  g_host_in_isr = true;
  flags = spin_lock_irqsave(&host->lock);
  TEST_CHECK(os_typed_drain_try_enter_locked(&host->ref));
  TEST_CHECK(!os_typed_drain_is_idle_locked(&host->ref));
  TEST_CHECK(os_typed_drain_wait_deadline_locked(&host->ref, &host->lock,
                                                 &flags, OS_DEADLINE_MS(10),
                                                 OS_DOMAIN_USB).code ==
             OS_INVALID_CONTEXT);
  ready = os_typed_drain_leave_locked(&host->ref);
  spin_unlock_irqrestore(&host->lock, flags);
  os_typed_drain_post(ready);
  TEST_CHECK(os_typed_drain_try_enter_locked(&host->ref));
  os_typed_drain_leave(&host->ref, &host->lock);
  g_host_in_isr = false;
  TEST_CHECK(os_typed_drain_is_idle_locked(&host->ref));

  /* 4 concurrent waiters (2 force under -ECANCELED + 2 timed) */
  {
    t2_waiter_ctx ctx[4];
    test_thread_t th[4];
    int i;

    flags = spin_lock_irqsave(&host->lock);
    TEST_CHECK(os_typed_drain_try_enter_locked(&host->ref));
    spin_unlock_irqrestore(&host->lock, flags);

    for (i = 0; i < 4; i++)
      {
        ctx[i].host = host;
        ctx[i].timed = (i >= 2);
        ctx[i].worker_hits = 0u;
        ctx[i].res = os_core_res(OS_IO_ERROR);
        TEST_CHECK(nxsem_init(&ctx[i].started, 0, 0) == 0);
        TEST_CHECK(test_thread_start(&th[i], t2_waiter_worker, &ctx[i]));
        TEST_CHECK(nxsem_wait_uninterruptible(&ctx[i].started) == 0);
      }

    test_sleep_ms(12u);
    flags = spin_lock_irqsave(&host->lock);
    ready = os_typed_drain_leave_locked(&host->ref);
    spin_unlock_irqrestore(&host->lock, flags);
    TEST_CHECK(ready != NULL);
    os_typed_drain_post(ready);

    for (i = 0; i < 4; i++)
      {
        TEST_CHECK(test_thread_join(th[i]));
        (void)nxsem_destroy(&ctx[i].started);
        TEST_CHECK(ctx[i].res.code == OS_OK);
        if (!ctx[i].timed)
          {
            TEST_CHECK(ctx[i].worker_hits > 0u);
          }
      }
  }

  /* Delayed post AFTER immediate free(host): post never touches host memory */
  {
    os_typed_waiter local_w;
    t1_delayed_post_ctx dctx;
    test_thread_t dth;

    TEST_CHECK(os_typed_waiter_init(&local_w, 0u));
    flags = spin_lock_irqsave(&host->lock);
    TEST_CHECK(os_typed_drain_try_enter_locked(&host->ref));
    os_typed_wq_push_head_locked(&host->ref.waiters, &local_w);
    dctx.ready = os_typed_drain_leave_locked(&host->ref);
    dctx.delay_ms = 5u;
    dctx.posted = false;
    spin_unlock_irqrestore(&host->lock, flags);

    free(host);
    host = NULL;

    TEST_CHECK(test_thread_start(&dth, t1_delayed_post_worker, &dctx));
    os_typed_sem_drain_guaranteed_post(&local_w.sem);
    TEST_CHECK(__atomic_load_n(&dctx.posted, __ATOMIC_ACQUIRE));
    os_typed_waiter_destroy(&local_w);
    TEST_CHECK(test_thread_join(dth));
  }

  return 0;
}

/* =========================================================================
 * T3: os_typed_session 4-state FSM, cancel_close_locked (tag=1),
 *     gpio single-lock pattern, destroy/reregister, dual reset
 * =========================================================================
 */

typedef struct t3_force_ctx
{
  os_typed_session *s;
  uint32_t          worker_hits;
  sem_t             started;
} t3_force_ctx;

static test_thread_ret_t TEST_THREAD_CALL t3_force_worker(void *arg)
{
  t3_force_ctx *ctx = (t3_force_ctx *)arg;
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 4u);
  (void)nxsem_post(&ctx->started);
  os_typed_session_wait_quiesce_force(ctx->s);
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static os_result t_v2_noop_reg_apply(os_typed_dev_sync *s,
                                     os_typed_cb_ctx *ctx,
                                     bool is_rereg)
{
  (void)s;
  (void)ctx;
  (void)is_rereg;
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_t_v2_noop_reg_ops =
{
  NULL, NULL, NULL, t_v2_noop_reg_apply
};

static os_result t_v2_noop_msess_apply(os_typed_msess_dev *dev,
                                       os_typed_cb_ctx *ctx,
                                       bool is_rereg)
{
  (void)dev;
  (void)ctx;
  (void)is_rereg;
  return OS_RESULT_OK;
}

static const os_typed_msess_reg_ops g_t_v2_noop_msess_ops =
{
  NULL, NULL, NULL, t_v2_noop_msess_apply
};

static int test_t3_session_fsm(void)
{
  os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
  os_typed_dev_sync sync;
  os_typed_session *sp = &sync.session;
  uint32_t h = 0u;
  uint32_t h2 = 0u;
  uint32_t irq_cfg_seq = 0u;
  os_typed_waiter *wake;
  os_typed_dev_sync *out_sync = NULL;
  irqstate_t flags;

  memset(&sync, 0, sizeof(sync));
  reg.next_slot = 4u;
  TEST_CHECK(os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_GPIO,
                                             &g_t_v2_noop_reg_ops, NULL).code ==
             OS_OK);
  TEST_CHECK(os_typed_session_state_locked(sp) == OS_TYPED_SESS_CLOSED);

  os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
  TEST_CHECK(os_typed_session_is_resetting_locked(sp));
  TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_GPIO, &h).code ==
             OS_NOT_FOUND);
  os_typed_session_destroy(sp);

  reg.next_slot = 4u;
  TEST_CHECK(os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_GPIO,
                                             &g_t_v2_noop_reg_ops, NULL).code ==
             OS_OK);

  flags = spin_lock_irqsave(&sp->lock);
  sp->active_ops = 1u;
  spin_unlock_irqrestore(&sp->lock, flags);
  TEST_CHECK(os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_GPIO,
                                             &g_t_v2_noop_reg_ops, NULL).code ==
             OS_BUSY);
  TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_GPIO, &h).code ==
             OS_BUSY);
  os_typed_session_release_op(sp);

  TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_GPIO, &h).code ==
             OS_OK);
  TEST_CHECK(os_typed_session_state_locked(sp) == OS_TYPED_SESS_OPENING);
  TEST_CHECK(os_typed_session_tracks_hw_locked(sp));
  TEST_CHECK(!os_typed_session_accepts_user_io_locked(sp));
  TEST_CHECK(os_typed_reg_acquire_op(&reg, h, OS_DOMAIN_GPIO, false, true,
                                     NULL, &out_sync).code == OS_NOT_FOUND);
  TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_GPIO, &h2).code ==
             OS_BUSY);
  TEST_CHECK(os_typed_session_commit_open(sp));
  TEST_CHECK(os_typed_session_state_locked(sp) == OS_TYPED_SESS_OPEN);
  TEST_CHECK(os_typed_session_accepts_user_io_locked(sp));

  TEST_CHECK(os_typed_session_begin_close(sp, h, OS_DOMAIN_GPIO).code == OS_OK);
  TEST_CHECK(os_typed_reg_acquire_op(&reg, h, OS_DOMAIN_GPIO, false, true,
                                     NULL, &out_sync).code == OS_CANCELLED);
  flags = spin_lock_irqsave(&sp->lock);
  wake = os_typed_session_cancel_close_locked(sp);
  TEST_CHECK(os_typed_session_accepts_user_io_locked(sp));
  TEST_CHECK(os_typed_session_try_enter_op_locked(sp));
  irq_cfg_seq++;
  spin_unlock_irqrestore(&sp->lock, flags);
  os_typed_wq_post(wake);
  TEST_CHECK(irq_cfg_seq == 1u && sp->active_ops == 1u);
  os_typed_session_release_op(sp);

  {
    t3_force_ctx f1;
    t3_force_ctx f2;
    test_thread_t th1;
    test_thread_t th2;

    TEST_CHECK(os_typed_session_begin_close(sp, h, OS_DOMAIN_GPIO).code ==
               OS_OK);
    f1.s = sp;
    f1.worker_hits = 0u;
    f2.s = sp;
    f2.worker_hits = 0u;
    TEST_CHECK(nxsem_init(&f1.started, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&f2.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th1, t3_force_worker, &f1));
    TEST_CHECK(test_thread_start(&th2, t3_force_worker, &f2));
    TEST_CHECK(nxsem_wait_uninterruptible(&f1.started) == 0);
    TEST_CHECK(nxsem_wait_uninterruptible(&f2.started) == 0);

    test_sleep_ms(12u);
    {
      bool resetting;
      flags = spin_lock_irqsave(&sp->lock);
      resetting = os_typed_session_is_resetting_locked(sp);
      spin_unlock_irqrestore(&sp->lock, flags);
      TEST_CHECK(resetting);
    }
    TEST_CHECK(os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_GPIO,
                                               &g_t_v2_noop_reg_ops, NULL).code ==
               OS_BUSY);
    flags = spin_lock_irqsave(&sp->lock);
    sp->active_ops = 1u;
    wake = os_typed_session_leave_op_locked(sp);
    TEST_CHECK(wake == NULL);
    wake = os_typed_session_cancel_close_locked(sp);
    TEST_CHECK(wake != NULL);
    TEST_CHECK(os_typed_session_state_locked(sp) == OS_TYPED_SESS_OPEN);
    TEST_CHECK(os_typed_session_is_resetting_locked(sp));
    spin_unlock_irqrestore(&sp->lock, flags);
    os_typed_wq_post(wake);

    TEST_CHECK(test_thread_join(th1));
    TEST_CHECK(test_thread_join(th2));
    (void)nxsem_destroy(&f1.started);
    (void)nxsem_destroy(&f2.started);
    TEST_CHECK(f1.worker_hits > 0u);
    TEST_CHECK(f2.worker_hits > 0u);
    TEST_CHECK(os_typed_wq_empty_locked(&sp->_quiesce_waiters));
  }

  TEST_CHECK(os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_GPIO,
                                             &g_t_v2_noop_reg_ops, NULL).code ==
             OS_BUSY);
  os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
  os_typed_session_destroy(sp);
  return 0;
}

/* =========================================================================
 * T4: os_typed_reg_* & os_typed_reg_reset_two_pass listener-UAF safety
 * =========================================================================
 */

typedef struct t4_dev
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot lslot;
  os_typed_wait_queue    extra_q;
  bool                   listener_set;
  bool                   reject_close;
  uint32_t               guard_calls;
  uint32_t               pass2_calls;
  sem_t                  in_pass1b;
  sem_t                  release_pass1b;
  sem_t                  in_pass2;
  sem_t                  release_pass2;
  bool                   use_barriers;
} t4_dev;

static os_result t4_close_guard(os_typed_dev_sync *sync)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);
  d->guard_calls++;
  return d->reject_close ? os_typed_res(OS_BUSY, OS_DOMAIN_WDT, 0u, 0u)
                         : OS_RESULT_OK;
}

static os_typed_listener_slot *t4_get_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, t4_dev, sync)->lslot;
}

static void t4_detach_listener(os_typed_dev_sync *sync)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);
  d->listener_set = false;
}

static void t4_install_listener(os_typed_dev_sync *sync, os_typed_cb_ctx *ctx)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);
  (void)ctx;
  d->listener_set = true;
}

static const os_typed_listener_update_ops g_t4_lops =
{
  t4_get_slot, NULL, t4_detach_listener, t4_install_listener, NULL
};

static os_result t4_init_inplace(os_typed_dev_sync *sync, os_typed_cb_ctx *ctx)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);
  (void)ctx;
  os_typed_wq_init(&d->extra_q);
  return os_typed_listener_slot_init(&d->lslot);
}

static const os_typed_reg_ops g_t4_reg_ops =
{
  t4_init_inplace, NULL, NULL, t_v2_noop_reg_apply
};

static os_typed_waiter *t4_pass1_locked(os_typed_dev_sync *sync)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);
  return os_typed_wq_harvest_all_locked(&d->extra_q, OS_TYPED_WAIT_CANCELLED);
}

static void t4_pass1_drain(os_typed_dev_sync *sync)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);

  if (d->use_barriers)
    {
      (void)nxsem_post(&d->in_pass1b);
      (void)nxsem_wait_uninterruptible(&d->release_pass1b);
    }

  os_typed_reg_reset_pass1_drain(sync, &d->lslot);
}

static void t4_pass2(os_typed_dev_sync *sync)
{
  t4_dev *d = OS_CONTAINER_OF(sync, t4_dev, sync);

  if (d->use_barriers)
    {
      (void)nxsem_post(&d->in_pass2);
      (void)nxsem_wait_uninterruptible(&d->release_pass2);
    }

  os_typed_reg_reset_pass2_destroy_listener(sync, &d->lslot);
  d->pass2_calls++;
}

typedef struct t4_reset_ctx
{
  os_typed_registry *reg;
  volatile bool      done;
} t4_reset_ctx;

static test_thread_ret_t TEST_THREAD_CALL t4_reset_worker(void *arg)
{
  t4_reset_ctx *ctx = (t4_reset_ctx *)arg;
  os_typed_reg_reset_two_pass(ctx->reg, t4_pass1_locked, t4_pass1_drain,
                              t4_pass2, NULL);
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

typedef struct t4_teardown_ctx
{
  os_typed_registry *reg;
  uint32_t           handle;
  os_result          res;
  volatile bool      done;
  sem_t              started;
} t4_teardown_ctx;

static test_thread_ret_t TEST_THREAD_CALL t4_teardown_worker(void *arg)
{
  t4_teardown_ctx *ctx = (t4_teardown_ctx *)arg;
  (void)nxsem_post(&ctx->started);
  ctx->res = os_typed_reg_set_listener(ctx->reg, ctx->handle, OS_DOMAIN_WDT,
                                       0u, 1u, false, &g_t4_lops, NULL);
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static int test_t4_registry_and_reset(void)
{
  os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
  t4_dev d1;
  t4_dev d2;
  t4_dev d3;
  os_typed_dev_sync *out_sync = NULL;
  uint32_t h1 = 0u;
  uint32_t h2 = 0u;
  irqstate_t flags;

  memset(&d1, 0, sizeof(d1));
  memset(&d2, 0, sizeof(d2));
  memset(&d3, 0, sizeof(d3));
  TEST_CHECK(os_typed_reg_register_or_update(&reg, &d1.sync, OS_DOMAIN_WDT,
                                             &g_t4_reg_ops, NULL).code == OS_OK);

  TEST_CHECK(os_typed_reg_begin_close(&reg, os_handle_pack(1u, 1u),
                                      OS_DOMAIN_WDT, t4_close_guard,
                                      &out_sync).code == OS_NOT_FOUND);
  TEST_CHECK(d1.guard_calls == 0u);

  TEST_CHECK(os_typed_reg_begin_open(&reg, &d1.sync, OS_DOMAIN_WDT, &h1).code ==
             OS_OK);
  TEST_CHECK(os_typed_reg_acquire_op(&reg, h1, OS_DOMAIN_WDT, false, true,
                                     NULL, &out_sync).code == OS_NOT_FOUND);
  TEST_CHECK(os_typed_reg_set_listener(&reg, h1, OS_DOMAIN_WDT, 0u, 1u, false,
                                       &g_t4_lops, NULL).code == OS_NOT_FOUND);
  TEST_CHECK(os_typed_reg_begin_close(&reg, h1, OS_DOMAIN_WDT, t4_close_guard,
                                      &out_sync).code == OS_NOT_FOUND);
  TEST_CHECK(d1.guard_calls == 0u);
  TEST_CHECK(os_typed_session_commit_open(&d1.sync.session));

  d1.reject_close = true;
  TEST_CHECK(os_typed_reg_begin_close(&reg, h1, OS_DOMAIN_WDT, t4_close_guard,
                                      &out_sync).code == OS_BUSY);
  TEST_CHECK(d1.guard_calls == 1u);
  TEST_CHECK(os_typed_session_accepts_user_io_locked(&d1.sync.session));

  d1.listener_set = true;
  TEST_CHECK(os_typed_reg_set_listener(&reg, h1, OS_DOMAIN_WDT, 0u, 1u, false,
                                       &g_t4_lops, NULL).code == OS_OK);
  TEST_CHECK(!d1.listener_set);

  d1.reject_close = false;
  TEST_CHECK(os_typed_reg_begin_close(&reg, h1, OS_DOMAIN_WDT, t4_close_guard,
                                      &out_sync).code == OS_OK);
  TEST_CHECK(os_typed_reg_acquire_op(&reg, h1, OS_DOMAIN_WDT, false, true,
                                     NULL, &out_sync).code == OS_CANCELLED);
  d1.listener_set = true;
  TEST_CHECK(os_typed_reg_set_listener(&reg, h1, OS_DOMAIN_WDT, 0u, 1u, false,
                                       &g_t4_lops, NULL).code == OS_CANCELLED);
  TEST_CHECK(!d1.listener_set);

  flags = spin_lock_irqsave(&d1.sync.session.lock);
  d1.lslot.drain_pins.count = UINT32_MAX;
  spin_unlock_irqrestore(&d1.sync.session.lock, flags);
  TEST_CHECK(os_typed_reg_set_listener(&reg, h1, OS_DOMAIN_WDT, 0u, 1u, false,
                                       &g_t4_lops, NULL).code == OS_BUSY);
  flags = spin_lock_irqsave(&d1.sync.session.lock);
  d1.lslot.drain_pins.count = 0u;
  spin_unlock_irqrestore(&d1.sync.session.lock, flags);

  os_typed_session_cancel_close(&d1.sync.session);
  TEST_CHECK(os_typed_reg_register_or_update(&reg, &d2.sync, OS_DOMAIN_WDT,
                                             &g_t4_reg_ops, NULL).code == OS_OK);
  TEST_CHECK(os_typed_reg_open_immediate(&reg, &d2.sync, OS_DOMAIN_WDT,
                                         &h2).code == OS_OK);

  {
    os_typed_waiter ew1;
    os_typed_waiter ew2;
    t4_reset_ctx rctx1;
    t4_reset_ctx rctx2;
    t4_teardown_ctx tdctx;
    test_thread_t rth1;
    test_thread_t rth2;
    test_thread_t tdth;

    TEST_CHECK(os_typed_waiter_init(&ew1, 1u));
    TEST_CHECK(os_typed_waiter_init(&ew2, 2u));
    flags = spin_lock_irqsave(&d1.sync.session.lock);
    os_typed_wq_push_head_locked(&d1.extra_q, &ew1);
    TEST_CHECK(os_typed_session_try_enter_listener_locked(&d1.sync.session,
                                                          &d1.lslot));
    spin_unlock_irqrestore(&d1.sync.session.lock, flags);
    flags = spin_lock_irqsave(&d2.sync.session.lock);
    os_typed_wq_push_head_locked(&d2.extra_q, &ew2);
    spin_unlock_irqrestore(&d2.sync.session.lock, flags);

    d1.use_barriers = true;
    TEST_CHECK(nxsem_init(&d1.in_pass1b, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&d1.release_pass1b, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&d1.in_pass2, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&d1.release_pass2, 0, 0) == 0);

    rctx1.reg = &reg;
    rctx1.done = false;
    TEST_CHECK(test_thread_start(&rth1, t4_reset_worker, &rctx1));
    TEST_CHECK(nxsem_wait_uninterruptible(&d1.in_pass1b) == 0);

    TEST_CHECK(nxsem_trywait(&ew1.sem) == 0);
    TEST_CHECK(nxsem_trywait(&ew2.sem) == 0);
    TEST_CHECK(ew1.outcome == (uint8_t)OS_TYPED_WAIT_CANCELLED);
    TEST_CHECK(ew2.outcome == (uint8_t)OS_TYPED_WAIT_CANCELLED);
    os_typed_waiter_destroy(&ew1);
    os_typed_waiter_destroy(&ew2);

    tdctx.reg = &reg;
    tdctx.handle = h1;
    tdctx.res = OS_RESULT_OK;
    tdctx.done = false;
    TEST_CHECK(nxsem_init(&tdctx.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&tdth, t4_teardown_worker, &tdctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&tdctx.started) == 0);
    test_sleep_ms(6u);
    TEST_CHECK(!__atomic_load_n(&tdctx.done, __ATOMIC_ACQUIRE));

    rctx2.reg = &reg;
    rctx2.done = false;
    TEST_CHECK(test_thread_start(&rth2, t4_reset_worker, &rctx2));

    os_typed_session_leave_listener(&d1.sync.session, &d1.lslot);
    TEST_CHECK(test_thread_join(tdth));
    (void)nxsem_destroy(&tdctx.started);
    TEST_CHECK(tdctx.res.code == OS_UNAVAILABLE);

    (void)nxsem_post(&d1.release_pass1b);
    TEST_CHECK(nxsem_wait_uninterruptible(&d1.in_pass2) == 0);
    TEST_CHECK(os_typed_reg_register_or_update(&reg, &d3.sync, OS_DOMAIN_WDT,
                                               &g_t4_reg_ops, NULL).code ==
               OS_UNAVAILABLE);
    TEST_CHECK(!__atomic_load_n(&rctx2.done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&d1.release_pass2);
    TEST_CHECK(test_thread_join(rth1));
    TEST_CHECK(test_thread_join(rth2));
    TEST_CHECK(d1.pass2_calls == 1u && d2.pass2_calls == 1u);
    TEST_CHECK(os_typed_reg_register_or_update(&reg, &d3.sync, OS_DOMAIN_WDT,
                                               &g_t4_reg_ops, NULL).code ==
               OS_OK);
    d1.use_barriers = false;
    os_typed_reg_reset_two_pass(&reg, t4_pass1_locked, t4_pass1_drain,
                                t4_pass2, NULL);

    (void)nxsem_destroy(&d1.in_pass1b);
    (void)nxsem_destroy(&d1.release_pass1b);
    (void)nxsem_destroy(&d1.in_pass2);
    (void)nxsem_destroy(&d1.release_pass2);
  }

  g_host_in_isr = true;
  TEST_CHECK(os_typed_reg_set_listener(&reg, h1, OS_DOMAIN_WDT, 0u, 1u, false,
                                       &g_t4_lops, NULL).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;
  return 0;
}

/* =========================================================================
 * T5: os_typed_listener_slot (lock_update self-pin, -ECANCELED/-EINTR
 *     immunity, OOM -> OS_NO_MEMORY, !updating && update_waiters!=NULL)
 *     & os_typed_watcher_list P3 fixes
 * =========================================================================
 */

typedef struct t5_upd_ctx
{
  os_typed_registry *reg;
  uint32_t           handle;
  bool               inject_oom;
  int                inj_err;
  uint32_t           inj_count;
  uint32_t           worker_hits;
  os_result          res;
  sem_t              started;
} t5_upd_ctx;

static test_thread_ret_t TEST_THREAD_CALL t5_upd_worker(void *arg)
{
  t5_upd_ctx *ctx = (t5_upd_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_oom)
    {
      host_fault_inject_sem_init_err(-ENOMEM, ctx->inj_count);
    }
  else
    {
      host_fault_inject_sem_wait_err(ctx->inj_err, ctx->inj_count);
    }

  (void)nxsem_post(&ctx->started);
  ctx->res = os_typed_reg_set_listener(ctx->reg, ctx->handle, OS_DOMAIN_UART,
                                       1u, 1u, true, &g_t4_lops, NULL);
  ctx->worker_hits = ctx->inject_oom
                       ? host_fault_inject_sem_init_hits()
                       : host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_t5_listener_and_watcher(void)
{
  os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
  t4_dev dev;
  uint32_t sh = 0u;
  spinlock_t lock = SP_UNLOCKED;
  irqstate_t flags = 0u;

  spin_lock_init(&lock);
  memset(&dev, 0, sizeof(dev));
  TEST_CHECK(os_typed_reg_register_or_update(&reg, &dev.sync, OS_DOMAIN_CAN,
                                             &g_t4_reg_ops, NULL).code == OS_OK);

  TEST_CHECK(os_typed_reg_begin_open(&reg, &dev.sync, OS_DOMAIN_CAN,
                                     &sh).code == OS_OK);
  flags = spin_lock_irqsave(&dev.sync.session.lock);
  TEST_CHECK(!os_typed_session_try_enter_listener_locked(&dev.sync.session,
                                                         &dev.lslot));
  spin_unlock_irqrestore(&dev.sync.session.lock, flags);
  TEST_CHECK(os_typed_session_commit_open(&dev.sync.session));

  flags = spin_lock_irqsave(&dev.sync.session.lock);
  TEST_CHECK(os_typed_session_try_enter_listener_locked(&dev.sync.session,
                                                        &dev.lslot));
  TEST_CHECK(dev.sync.session.active_ops == 1u &&
             dev.lslot.callbacks.count == 1u);
  spin_unlock_irqrestore(&dev.sync.session.lock, flags);

  {
    t5_upd_ctx u1;
    t5_upd_ctx u2;
    test_thread_t th1;
    test_thread_t th2;

    u1.reg = &reg;
    u1.handle = sh;
    u1.inject_oom = false;
    u1.inj_err = -ECANCELED;
    u1.inj_count = 4u;
    u1.worker_hits = 0u;
    u1.res = os_core_res(OS_IO_ERROR);
    TEST_CHECK(nxsem_init(&u1.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th1, t5_upd_worker, &u1));
    TEST_CHECK(nxsem_wait_uninterruptible(&u1.started) == 0);
    for (;;)
      {
        bool updating;
        flags = spin_lock_irqsave(&dev.sync.session.lock);
        updating = dev.lslot.updating;
        spin_unlock_irqrestore(&dev.sync.session.lock, flags);
        if (updating)
          {
            break;
          }
        test_sleep_ms(1u);
      }

    u2.reg = &reg;
    u2.handle = sh;
    u2.inject_oom = true;
    u2.inj_err = -ENOMEM;
    u2.inj_count = 1u;
    u2.worker_hits = 0u;
    u2.res = OS_RESULT_OK;
    TEST_CHECK(nxsem_init(&u2.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th2, t5_upd_worker, &u2));
    TEST_CHECK(nxsem_wait_uninterruptible(&u2.started) == 0);
    TEST_CHECK(test_thread_join(th2));
    (void)nxsem_destroy(&u2.started);
    TEST_CHECK(u2.res.code == OS_NO_MEMORY && u2.res.domain == OS_DOMAIN_UART);
    TEST_CHECK(u2.worker_hits == 1u);

    test_sleep_ms(100u);
    os_typed_session_leave_listener(&dev.sync.session, &dev.lslot);
    TEST_CHECK(test_thread_join(th1));
    (void)nxsem_destroy(&u1.started);
    TEST_CHECK(u1.res.code == OS_OK && u1.worker_hits >= 4u);
    TEST_CHECK(dev.lslot.drain_pins.count == 0u && !dev.lslot.updating);
  }

  {
    os_typed_waiter orphan;
    TEST_CHECK(os_typed_waiter_init(&orphan, 0u));
    flags = spin_lock_irqsave(&dev.sync.session.lock);
    os_typed_wq_push_head_locked(&dev.lslot.update_waiters, &orphan);
    spin_unlock_irqrestore(&dev.sync.session.lock, flags);
    os_typed_reg_reset_two_pass(&reg, NULL, t4_pass1_drain, t4_pass2, NULL);
    TEST_CHECK(nxsem_trywait(&orphan.sem) == 0);
    os_typed_waiter_destroy(&orphan);
  }

  /* os_typed_watcher_list P3 fixes: exact released count & reject wn_running > 0 */
  {
    os_typed_watcher_list wl;
    os_typed_watcher_node n1;
    os_typed_watcher_node n2;
    os_typed_watcher_node n3;
    os_typed_watcher_node *batch[4];

    memset(&n1, 0, sizeof(n1));
    memset(&n2, 0, sizeof(n2));
    memset(&n3, 0, sizeof(n3));
    os_typed_watcher_list_init(&wl);

    flags = spin_lock_irqsave(&lock);
    TEST_CHECK(os_typed_watcher_list_add_locked(&wl, &n1, 1u,
                                                OS_DOMAIN_RTC).code == OS_OK);
    TEST_CHECK(os_typed_watcher_list_add_locked(&wl, &n2, 1u,
                                                OS_DOMAIN_RTC).code == OS_OK);
    TEST_CHECK(os_typed_watcher_list_pin_locked(&wl, &n1));
    TEST_CHECK(os_typed_watcher_list_pin_locked(&wl, &n2));
    TEST_CHECK(wl.active_dispatches == 2u);

    /* Detach n2 while running == 1 -> re-add MUST return OS_BUSY */
    TEST_CHECK(os_typed_watcher_list_detach_locked(&wl, &n2));
    TEST_CHECK(os_typed_watcher_list_add_locked(&wl, &n2, 1u,
                                                OS_DOMAIN_RTC).code == OS_BUSY);

    /* Unpin batch with NULL and idle n3 (running==0): only n1 released -> active_dispatches == 1 */
    batch[0] = NULL;
    batch[1] = &n1;
    batch[2] = &n3;
    batch[3] = NULL;
    os_typed_watcher_list_unpin_batch_unlock(&wl, batch, 4u, &lock, flags);
    TEST_CHECK(wl.active_dispatches == 1u);

    /* Release n2 -> active_dispatches == 0, now re-add succeeds */
    flags = spin_lock_irqsave(&lock);
    batch[0] = &n2;
    os_typed_watcher_list_unpin_batch_unlock(&wl, batch, 1u, &lock, flags);
    TEST_CHECK(wl.active_dispatches == 0u);

    flags = spin_lock_irqsave(&lock);
    TEST_CHECK(os_typed_watcher_list_add_locked(&wl, &n2, 1u,
                                                OS_DOMAIN_RTC).code == OS_OK);
    os_typed_watcher_list_drain_all_locked(&wl, &lock, &flags);
    spin_unlock_irqrestore(&lock, flags);
    os_typed_watcher_list_destroy(&wl);
  }

  return 0;
}

/* =========================================================================
 * T6: os_typed_fifo_gate fairness, post_grant rollback, timeout vs baton,
 *     and head/tail consistency on unlink / abort_tag
 * =========================================================================
 */

typedef struct t6_gate_env
{
  spinlock_t         lock;
  os_typed_fifo_gate gate;
  uintptr_t          reject_tag;
  bool               saw_locked_in_post_grant;
  uint32_t           order[4];
  uint32_t           order_idx;
} t6_gate_env;

static os_result t6_gate_check(os_typed_fifo_gate *g,
                               uintptr_t tag,
                               uint32_t check_arg,
                               bool post_grant)
{
  t6_gate_env *env = OS_CONTAINER_OF(g, t6_gate_env, gate);
  (void)check_arg;
  if (post_grant)
    {
      if (g->locked && g->owner_tag == tag)
        {
          env->saw_locked_in_post_grant = true;
        }
      if (env->reject_tag != 0u && tag == env->reject_tag)
        {
          return os_typed_res(OS_CANCELLED, OS_DOMAIN_SPI, 0u, 0u);
        }
    }
  return OS_RESULT_OK;
}

typedef struct t6_fifo_worker_ctx
{
  t6_gate_env *env;
  uint32_t     id;
  bool         inject_timeout;
  uint32_t     worker_hits;
  os_result    res;
  sem_t        started;
} t6_fifo_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL t6_fifo_worker(void *arg)
{
  t6_fifo_worker_ctx *ctx = (t6_fifo_worker_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_timeout)
    {
      host_fault_inject_sem_wait_err(-ETIMEDOUT, 1u);
    }

  (void)nxsem_post(&ctx->started);
  ctx->res = os_typed_fifo_gate_acquire(&ctx->env->gate, &ctx->env->lock,
                                        (uintptr_t)ctx->id, 0u,
                                        OS_DEADLINE_MS(2000), OS_DOMAIN_SPI,
                                        t6_gate_check);
  if (ctx->res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&ctx->env->lock);
      if (ctx->env->order_idx < 4u)
        {
          ctx->env->order[ctx->env->order_idx++] = ctx->id;
        }
      spin_unlock_irqrestore(&ctx->env->lock, flags);
      os_typed_fifo_gate_release(&ctx->env->gate, &ctx->env->lock);
    }

  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_t6_fifo_gate(void)
{
  t6_gate_env env;
  irqstate_t flags;
  os_result res;

  memset(&env, 0, sizeof(env));
  spin_lock_init(&env.lock);
  os_typed_fifo_gate_init(&env.gate);

  /* Fast-path post_grant failure auto-releases gate */
  env.reject_tag = 77u;
  res = os_typed_fifo_gate_acquire(&env.gate, &env.lock, 77u, 0u,
                                   OS_DEADLINE_MS(50), OS_DOMAIN_SPI,
                                   t6_gate_check);
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(env.saw_locked_in_post_grant);
  TEST_CHECK(!os_typed_fifo_gate_is_locked(&env.gate));
  env.reject_tag = 0u;

  /* Hold gate with tag 99; deadline==0 fast-rejects WITHOUT calling nxsem_init */
  TEST_CHECK(os_typed_fifo_gate_acquire(&env.gate, &env.lock, 99u, 0u,
                                        OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI,
                                        NULL).code == OS_OK);
  TEST_CHECK(env.gate.locked && env.gate.owner_tag == 99u);

  host_fault_inject_reset();
  host_fault_inject_sem_init_err(-ENOMEM, 1u);
  res = os_typed_fifo_gate_acquire(&env.gate, &env.lock, 1u, 0u,
                                   OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI, NULL);
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(host_fault_inject_sem_init_hits() == 0u);
  host_fault_inject_reset();

  /* 4 threads acquire in strict FIFO order 1, 2, 3, 4 */
  {
    t6_fifo_worker_ctx w[4];
    test_thread_t th[4];
    uint32_t i;

    for (i = 0u; i < 4u; i++)
      {
        w[i].env = &env;
        w[i].id = i + 1u;
        w[i].inject_timeout = false;
        w[i].worker_hits = 0u;
        w[i].res = os_core_res(OS_IO_ERROR);
        TEST_CHECK(nxsem_init(&w[i].started, 0, 0) == 0);
        TEST_CHECK(test_thread_start(&th[i], t6_fifo_worker, &w[i]));
        TEST_CHECK(nxsem_wait_uninterruptible(&w[i].started) == 0);
        /* Wait until waiter i is appended at tail */
        for (;;)
          {
            bool at_tail;
            flags = spin_lock_irqsave(&env.lock);
            at_tail = (env.gate.tail != NULL &&
                       env.gate.tail->tag == (uintptr_t)(i + 1u));
            spin_unlock_irqrestore(&env.lock, flags);
            if (at_tail)
              {
                break;
              }
            test_sleep_ms(1u);
          }
      }

    os_typed_fifo_gate_release(&env.gate, &env.lock);
    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(test_thread_join(th[i]));
        (void)nxsem_destroy(&w[i].started);
        TEST_CHECK(w[i].res.code == OS_OK);
        TEST_CHECK(env.order[i] == i + 1u);
      }
    TEST_CHECK(!env.gate.locked && env.gate.q.head == NULL &&
               env.gate.tail == NULL);
  }

  /* Baton rollback on post_grant failure passes baton straight to next waiter */
  {
    t6_fifo_worker_ctx w1;
    t6_fifo_worker_ctx w2;
    test_thread_t th1;
    test_thread_t th2;

    env.order_idx = 0u;
    TEST_CHECK(os_typed_fifo_gate_acquire(&env.gate, &env.lock, 99u, 0u,
                                          OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI,
                                          NULL).code == OS_OK);
    w1.env = &env;
    w1.id = 10u;
    w1.inject_timeout = false;
    w1.worker_hits = 0u;
    w1.res = OS_RESULT_OK;
    TEST_CHECK(nxsem_init(&w1.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th1, t6_fifo_worker, &w1));
    TEST_CHECK(nxsem_wait_uninterruptible(&w1.started) == 0);
    for (;;)
      {
        bool ok;
        flags = spin_lock_irqsave(&env.lock);
        ok = (env.gate.tail != NULL && env.gate.tail->tag == 10u);
        spin_unlock_irqrestore(&env.lock, flags);
        if (ok) { break; }
        test_sleep_ms(1u);
      }

    w2.env = &env;
    w2.id = 20u;
    w2.inject_timeout = false;
    w2.worker_hits = 0u;
    w2.res = os_core_res(OS_IO_ERROR);
    TEST_CHECK(nxsem_init(&w2.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th2, t6_fifo_worker, &w2));
    TEST_CHECK(nxsem_wait_uninterruptible(&w2.started) == 0);
    for (;;)
      {
        bool ok;
        flags = spin_lock_irqsave(&env.lock);
        ok = (env.gate.tail != NULL && env.gate.tail->tag == 20u);
        spin_unlock_irqrestore(&env.lock, flags);
        if (ok) { break; }
        test_sleep_ms(1u);
      }

    flags = spin_lock_irqsave(&env.lock);
    env.reject_tag = 10u;
    spin_unlock_irqrestore(&env.lock, flags);
    os_typed_fifo_gate_release(&env.gate, &env.lock);

    TEST_CHECK(test_thread_join(th1));
    TEST_CHECK(test_thread_join(th2));
    (void)nxsem_destroy(&w1.started);
    (void)nxsem_destroy(&w2.started);
    TEST_CHECK(w1.res.code == OS_CANCELLED);
    TEST_CHECK(w2.res.code == OS_OK);
    TEST_CHECK(env.order_idx == 1u && env.order[0] == 20u);
    env.reject_tag = 0u;
  }

  /* Tail unlink on timeout maintains exact g->tail invariant */
  {
    t6_fifo_worker_ctx w1;
    test_thread_t th1;
    os_typed_waiter a;
    os_typed_waiter b;
    os_typed_waiter c;

    TEST_CHECK(os_typed_fifo_gate_acquire(&env.gate, &env.lock, 99u, 0u,
                                          OS_DEADLINE_IMMEDIATE, OS_DOMAIN_SPI,
                                          NULL).code == OS_OK);

    w1.env = &env;
    w1.id = 33u;
    w1.inject_timeout = true;
    w1.worker_hits = 0u;
    w1.res = OS_RESULT_OK;
    TEST_CHECK(nxsem_init(&w1.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th1, t6_fifo_worker, &w1));
    TEST_CHECK(nxsem_wait_uninterruptible(&w1.started) == 0);
    TEST_CHECK(test_thread_join(th1));
    (void)nxsem_destroy(&w1.started);
    TEST_CHECK(w1.res.code == OS_TIMEOUT && w1.worker_hits == 1u);
    TEST_CHECK(env.gate.q.head == NULL && env.gate.tail == NULL);

    /* abort_tag_locked deleting head, middle, tail, all */
    TEST_CHECK(os_typed_waiter_init(&a, 1u));
    TEST_CHECK(os_typed_waiter_init(&b, 2u));
    TEST_CHECK(os_typed_waiter_init(&c, 3u));
    flags = spin_lock_irqsave(&env.lock);
    a.next = &b; b.next = &c; c.next = NULL;
    a.linked = b.linked = c.linked = true;
    env.gate.q.head = &a;
    env.gate.tail = &c;
    /* Delete middle (2) */
    {
      os_typed_waiter *aborted_b;
      os_typed_waiter *aborted_c;
      os_typed_waiter *aborted_a;

      aborted_b = os_typed_fifo_gate_abort_tag_locked(&env.gate, 2u, true,
                                                      OS_TYPED_WAIT_REJECTED);
      TEST_CHECK(aborted_b == &b && b.outcome == (uint8_t)OS_TYPED_WAIT_REJECTED);
      TEST_CHECK(env.gate.q.head == &a && env.gate.tail == &c && a.next == &c);
      /* Delete tail (3) */
      aborted_c = os_typed_fifo_gate_abort_tag_locked(&env.gate, 3u, true,
                                                      OS_TYPED_WAIT_CANCELLED);
      TEST_CHECK(aborted_c == &c && env.gate.q.head == &a &&
                 env.gate.tail == &a && a.next == NULL);
      /* Delete head/last (1) */
      aborted_a = os_typed_fifo_gate_abort_all_locked(&env.gate,
                                                      OS_TYPED_WAIT_CANCELLED);
      TEST_CHECK(aborted_a == &a && env.gate.q.head == NULL &&
                 env.gate.tail == NULL);
      spin_unlock_irqrestore(&env.lock, flags);
      os_typed_wq_post(aborted_a);
      os_typed_wq_post(aborted_b);
      os_typed_wq_post(aborted_c);
    }
    os_typed_waiter_destroy(&a);
    os_typed_waiter_destroy(&b);
    os_typed_waiter_destroy(&c);
    os_typed_fifo_gate_release(&env.gate, &env.lock);
  }

  return 0;
}

/* =========================================================================
 * T7: os_typed_multi_session O(1) directory, growth, slot reclaim,
 *     dual Heap-UAF protection, can_open_locked, KEEP_CLOSING vs ROLLBACK,
 *     and Pass 1 post_count 1:1 pairing
 * =========================================================================
 */

typedef struct t7_sess
{
  os_typed_msess_node base;
  uint32_t            cs_id;
} t7_sess;

_Static_assert(offsetof(t7_sess, base) == 0u, "base must be at offset 0");

typedef struct t7_dev
{
  os_typed_msess_dev base;
  uint32_t           first_open_cnt;
  uint32_t           last_close_cnt;
  uint32_t           abort_post_cnt;
  uint32_t           destroy_cnt;
  bool               pin_on_abort;
} t7_dev;

static os_result t7_on_first_open(os_typed_msess_dev *dev,
                                  os_typed_msess_node *first_node)
{
  t7_dev *d = OS_CONTAINER_OF(dev, t7_dev, base);
  (void)first_node;
  d->first_open_cnt++;
  return OS_RESULT_OK;
}

static void t7_on_last_close(os_typed_msess_dev *dev)
{
  t7_dev *d = OS_CONTAINER_OF(dev, t7_dev, base);
  d->last_close_cnt++;
}

static os_result t7_can_open_locked(os_typed_msess_dev *dev,
                                    const os_typed_msess_node *cand)
{
  const t7_sess *cs = OS_CONTAINER_OF(cand, t7_sess, base);
  const os_typed_msess_node *it;

  if (cs->cs_id == 0u)
    {
      return OS_RESULT_OK;
    }
  for (it = dev->sessions_head; it != NULL; it = it->next)
    {
      const t7_sess *s = OS_CONTAINER_OF(it, t7_sess, base);
      if (s->cs_id == cs->cs_id)
        {
          return os_typed_res(OS_BUSY, dev->domain, 0u, 0u);
        }
    }
  return OS_RESULT_OK;
}

static os_typed_waiter *t7_on_abort_locked(os_typed_msess_dev *dev,
                                           os_typed_msess_node *node,
                                           bool *out_need_post)
{
  t7_dev *d = OS_CONTAINER_OF(dev, t7_dev, base);
  (void)node;
  if (d->pin_on_abort && out_need_post != NULL &&
      os_typed_drain_try_enter_locked(&dev->lifecycle_ref))
    {
      *out_need_post = true;
    }
  return NULL;
}

static void t7_on_abort_post(os_typed_msess_dev *dev)
{
  t7_dev *d = OS_CONTAINER_OF(dev, t7_dev, base);
  __atomic_fetch_add(&d->abort_post_cnt, 1u, __ATOMIC_RELAXED);
  os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
}

static void t7_on_reset_destroy(os_typed_msess_dev *dev)
{
  t7_dev *d = OS_CONTAINER_OF(dev, t7_dev, base);
  d->destroy_cnt++;
}

static const os_typed_msess_ops g_t7_keep_ops =
{
  .on_first_open           = t7_on_first_open,
  .on_last_close           = t7_on_last_close,
  .can_open_locked         = t7_can_open_locked,
  .can_close_locked        = NULL,
  .on_abort_session_locked = t7_on_abort_locked,
  .on_abort_post           = t7_on_abort_post,
  .on_reset_pass1_drain    = NULL,
  .on_reset_destroy        = t7_on_reset_destroy,
  .timeout_policy          = OS_TYPED_MSESS_KEEP_CLOSING
};

static const os_typed_msess_ops g_t7_rollback_ops =
{
  .on_first_open           = t7_on_first_open,
  .on_last_close           = t7_on_last_close,
  .can_open_locked         = t7_can_open_locked,
  .can_close_locked        = NULL,
  .on_abort_session_locked = t7_on_abort_locked,
  .on_abort_post           = t7_on_abort_post,
  .on_reset_pass1_drain    = NULL,
  .on_reset_destroy        = t7_on_reset_destroy,
  .timeout_policy          = OS_TYPED_MSESS_ROLLBACK
};

typedef struct t7_close_ctx
{
  os_typed_msess_registry *reg;
  uint32_t                 handle;
  os_result                res;
  sem_t                    started;
} t7_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL t7_close_worker(void *arg)
{
  t7_close_ctx *ctx = (t7_close_ctx *)arg;
  (void)nxsem_post(&ctx->started);
  ctx->res = os_typed_msess_close(ctx->reg, ctx->handle, OS_DEADLINE_MS(2000),
                                  OS_DOMAIN_CRC);
  return TEST_THREAD_RET_ZERO;
}

typedef struct t7_expand_ctx
{
  os_typed_msess_registry *reg;
  os_typed_msess_dev      *dev;
  uint32_t                 handles[20];
  bool                     ok;
} t7_expand_ctx;

static test_thread_ret_t TEST_THREAD_CALL t7_expand_worker(void *arg)
{
  t7_expand_ctx *ctx = (t7_expand_ctx *)arg;
  uint32_t i;
  ctx->ok = true;
  for (i = 0u; i < 20u; i++)
    {
      t7_sess *s = (t7_sess *)os_typed_zalloc(sizeof(*s));
      if (s == NULL)
        {
          ctx->ok = false;
          return TEST_THREAD_RET_ZERO;
        }
      if (os_typed_msess_open(ctx->reg, ctx->dev, &s->base,
                              &ctx->handles[i]).code != OS_OK)
        {
          os_typed_free(s);
          ctx->ok = false;
          return TEST_THREAD_RET_ZERO;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_t7_multi_session(void)
{
  os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
  t7_dev d1;
  t7_dev d2;
  uint32_t handles[40];
  uint16_t gen_before;
  uint32_t i;

  memset(&d1, 0, sizeof(d1));
  memset(&d2, 0, sizeof(d2));

  /* [D1-F1] Zero-initialized/unregistered dev must normalize domain 0u ->
   * OS_DOMAIN_CORE across NULL-arg, bad-context, unregistered, and lock-reload
   * error paths (never returning illegal res.domain == 0u).
   */
  {
    t7_sess tmp;
    uint32_t h = 0u;
    os_result r;

    memset(&tmp, 0, sizeof(tmp));
    TEST_CHECK(d1.base.domain == 0u);

    r = os_typed_msess_open(&reg, &d1.base, &tmp.base, &h);
    TEST_CHECK(r.code == OS_UNAVAILABLE && r.domain == OS_DOMAIN_CORE &&
               r.domain != 0u);

    r = os_typed_msess_open(&reg, &d1.base, NULL, &h);
    TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_CORE);

    r = os_typed_msess_open(&reg, &d1.base, &tmp.base, NULL);
    TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_CORE);

    r = os_typed_msess_open(NULL, &d1.base, &tmp.base, &h);
    TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_CORE);

    r = os_typed_msess_open(&reg, NULL, &tmp.base, &h);
    TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_CORE);

    g_host_in_isr = true;
    r = os_typed_msess_open(&reg, &d1.base, &tmp.base, &h);
    g_host_in_isr = false;
    TEST_CHECK(r.code == OS_INVALID_CONTEXT && r.domain == OS_DOMAIN_CORE);

    /* Simulate ready slot with domain==0u during resetting & unregistered */
    spin_lock_init(&d1.base.lock);
    d1.base.lock_ready = true;
    __atomic_store_n(&d1.base.slot_state, (uint8_t)OS_TYPED_SLOT_READY,
                     __ATOMIC_RELEASE);
    reg.reg.resetting = true;
    r = os_typed_msess_open(&reg, &d1.base, &tmp.base, &h);
    TEST_CHECK(r.code == OS_UNAVAILABLE && r.domain == OS_DOMAIN_CORE);
    reg.reg.resetting = false;
    r = os_typed_msess_open(&reg, &d1.base, &tmp.base, &h);
    TEST_CHECK(r.code == OS_UNAVAILABLE && r.domain == OS_DOMAIN_CORE);
    memset(&d1, 0, sizeof(d1));
  }

  TEST_CHECK(os_typed_msess_register_or_update(&reg, &d1.base, &g_t7_keep_ops,
                                               0u, OS_DOMAIN_CRC,
                                               &g_t_v2_noop_msess_ops,
                                               NULL).code == OS_OK);
  TEST_CHECK(os_typed_msess_register_or_update(&reg, &d2.base,
                                               &g_t7_rollback_ops, 0u,
                                               OS_DOMAIN_SPI,
                                               &g_t_v2_noop_msess_ops,
                                               NULL).code == OS_OK);

  /* [D1-F1] Registered dev under reg.resetting preserves registered domain;
   * close() defensively falls back when dev->domain == 0u.
   */
  {
    t7_sess tmp;
    uint32_t h = 0u;
    os_result r;

    memset(&tmp, 0, sizeof(tmp));
    reg.reg.resetting = true;
    r = os_typed_msess_open(&reg, &d1.base, &tmp.base, &h);
    reg.reg.resetting = false;
    TEST_CHECK(r.code == OS_UNAVAILABLE && r.domain == OS_DOMAIN_CRC);

    {
      t7_sess *s = (t7_sess *)os_typed_zalloc(sizeof(*s));
      TEST_CHECK(s != NULL);
      TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &s->base, &h).code ==
                 OS_OK);
      s->base.close_in_progress = true;
      __atomic_store_n(&d1.base.domain, 0u, __ATOMIC_RELAXED);
      r = os_typed_msess_close(&reg, h, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_CRC);
      TEST_CHECK(r.code == OS_NOT_FOUND && r.domain == OS_DOMAIN_CRC);
      r = os_typed_msess_close(&reg, h, OS_DEADLINE_IMMEDIATE, 0u);
      TEST_CHECK(r.code == OS_NOT_FOUND && r.domain == OS_DOMAIN_CORE);
      __atomic_store_n(&d1.base.domain, OS_DOMAIN_CRC, __ATOMIC_RELAXED);
      s->base.close_in_progress = false;
      TEST_CHECK(os_typed_msess_close(&reg, h, OS_DEADLINE_MS(500),
                                      OS_DOMAIN_CRC).code == OS_OK);
      d1.first_open_cnt = 0u;
      d1.last_close_cnt = 0u;
    }
  }

  /* Growth 0 -> 8 -> 16 -> 32 -> 64 */
  for (i = 0u; i < 40u; i++)
    {
      t7_sess *s = (t7_sess *)os_typed_zalloc(sizeof(*s));
      TEST_CHECK(s != NULL);
      TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &s->base,
                                     &handles[i]).code == OS_OK);
    }
  TEST_CHECK(reg.slot_cap == 64u && reg.total_open == 40u);
  TEST_CHECK(d1.first_open_cnt == 1u && d1.last_close_cnt == 0u);
  gen_before = reg.reg.last_gen;

  /* Close all 40 -> total_open==0 reclaims slots immediately, preserves last_gen */
  for (i = 0u; i < 40u; i++)
    {
      TEST_CHECK(os_typed_msess_close(&reg, handles[i], OS_DEADLINE_MS(500),
                                      OS_DOMAIN_CRC).code == OS_OK);
    }
  TEST_CHECK(reg.total_open == 0u && reg.slots == NULL && reg.slot_cap == 0u &&
             reg.free_head == 0u);
  TEST_CHECK(reg.reg.last_gen == gen_before);
  TEST_CHECK(d1.last_close_cnt == 1u);

  /* Concurrent dual-thread expansion across d1 & d2 (ASan 0 leak) */
  {
    t7_expand_ctx e1;
    t7_expand_ctx e2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&e1, 0, sizeof(e1));
    memset(&e2, 0, sizeof(e2));
    e1.reg = &reg; e1.dev = &d1.base;
    e2.reg = &reg; e2.dev = &d2.base;
    TEST_CHECK(test_thread_start(&t1, t7_expand_worker, &e1));
    TEST_CHECK(test_thread_start(&t2, t7_expand_worker, &e2));
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(e1.ok && e2.ok && reg.total_open == 40u);
    for (i = 0u; i < 20u; i++)
      {
        TEST_CHECK(os_typed_msess_close(&reg, e1.handles[i],
                                        OS_DEADLINE_MS(500),
                                        OS_DOMAIN_CRC).code == OS_OK);
        TEST_CHECK(os_typed_msess_close(&reg, e2.handles[i],
                                        OS_DEADLINE_MS(500),
                                        OS_DOMAIN_SPI).code == OS_OK);
      }
    TEST_CHECK(reg.slots == NULL && reg.total_open == 0u);
  }

  /* can_open_locked duplicate cs_id rejection + KEEP_CLOSING vs ROLLBACK */
  {
    t7_sess *s1 = (t7_sess *)os_typed_zalloc(sizeof(*s1));
    t7_sess *s2 = (t7_sess *)os_typed_zalloc(sizeof(*s2));
    t7_sess *sr = (t7_sess *)os_typed_zalloc(sizeof(*sr));
    os_typed_msess_dev *od = NULL;
    os_typed_msess_node *on = NULL;
    uint32_t h1 = 0u;
    uint32_t h2 = 0u;
    uint32_t hr = 0u;

    TEST_CHECK(s1 != NULL && s2 != NULL && sr != NULL);
    s1->cs_id = 3u;
    s2->cs_id = 3u;
    TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &s1->base, &h1).code ==
               OS_OK);
    TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &s2->base, &h2).code ==
               OS_BUSY);
    os_typed_free(s2);

    /* KEEP_CLOSING: timeout leaves state CLOSING, retry succeeds after release_op */
    TEST_CHECK(os_typed_msess_acquire_op(&reg, h1, OS_DOMAIN_CRC, false, true,
                                         NULL, &od, &on).code == OS_OK);
    TEST_CHECK(os_typed_msess_close(&reg, h1, OS_DEADLINE_IMMEDIATE,
                                    OS_DOMAIN_CRC).code == OS_TIMEOUT);
    TEST_CHECK(on->state == OS_TYPED_MSESS_CLOSING);
    TEST_CHECK(os_typed_msess_acquire_op(&reg, h1, OS_DOMAIN_CRC, false, true,
                                         NULL, &od, &on).code == OS_CANCELLED);
    os_typed_msess_release_op(&d1.base, &s1->base);
    TEST_CHECK(os_typed_msess_close(&reg, h1, OS_DEADLINE_MS(200),
                                    OS_DOMAIN_CRC).code == OS_OK);

    /* ROLLBACK: timeout restores state OPEN if still registered */
    TEST_CHECK(os_typed_msess_open(&reg, &d2.base, &sr->base, &hr).code ==
               OS_OK);
    TEST_CHECK(os_typed_msess_acquire_op(&reg, hr, OS_DOMAIN_SPI, false, true,
                                         NULL, &od, &on).code == OS_OK);
    TEST_CHECK(os_typed_msess_close(&reg, hr, OS_DEADLINE_IMMEDIATE,
                                    OS_DOMAIN_SPI).code == OS_TIMEOUT);
    TEST_CHECK(on->state == OS_TYPED_MSESS_OPEN);
    os_typed_msess_release_op(&d2.base, &sr->base);
    TEST_CHECK(os_typed_msess_close(&reg, hr, OS_DEADLINE_MS(200),
                                    OS_DOMAIN_SPI).code == OS_OK);
  }

  /* Pass 1 post_count 1:1 pairing + Phase B close_in_progress & active ops stress */
  {
    t7_sess *sa = (t7_sess *)os_typed_zalloc(sizeof(*sa));
    t7_sess *sb = (t7_sess *)os_typed_zalloc(sizeof(*sb));
    t7_sess *sc = (t7_sess *)os_typed_zalloc(sizeof(*sc));
    os_typed_msess_dev *od = NULL;
    os_typed_msess_node *on_a = NULL;
    os_typed_msess_node *on_b = NULL;
    uint32_t ha = 0u;
    uint32_t hb = 0u;
    uint32_t hc = 0u;
    t7_close_ctx cctx;
    test_thread_t cth;

    d1.pin_on_abort = true;
    d1.abort_post_cnt = 0u;
    TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &sa->base, &ha).code ==
               OS_OK);
    TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &sb->base, &hb).code ==
               OS_OK);
    TEST_CHECK(os_typed_msess_open(&reg, &d1.base, &sc->base, &hc).code ==
               OS_OK);

    /* Hold op on sa (which concurrent close_worker tries to close) and sb */
    TEST_CHECK(os_typed_msess_acquire_op(&reg, ha, OS_DOMAIN_CRC, false, false,
                                         NULL, &od, &on_a).code == OS_OK);
    TEST_CHECK(os_typed_msess_acquire_op(&reg, hb, OS_DOMAIN_CRC, false, false,
                                         NULL, &od, &on_b).code == OS_OK);

    cctx.reg = &reg;
    cctx.handle = ha;
    cctx.res = os_core_res(OS_IO_ERROR);
    TEST_CHECK(nxsem_init(&cctx.started, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&cth, t7_close_worker, &cctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&cctx.started) == 0);
    for (;;)
      {
        bool cip;
        uint32_t apc;
        irqstate_t flags = spin_lock_irqsave(&d1.base.lock);
        cip = sa->base.close_in_progress;
        spin_unlock_irqrestore(&d1.base.lock, flags);
        apc = __atomic_load_n(&d1.abort_post_cnt, __ATOMIC_ACQUIRE);
        if (cip && apc >= 1u) { break; }
        test_sleep_ms(1u);
      }
    /* Close Phase 1 already posted 1 abort_post for sa */
    TEST_CHECK(__atomic_load_n(&d1.abort_post_cnt, __ATOMIC_ACQUIRE) == 1u);

    /* Release ops from delayed worker while family_reset runs Pass 1 + Phase B + Phase C */
    os_typed_msess_release_op(&d1.base, on_a);
    os_typed_msess_release_op(&d1.base, on_b);
    os_typed_msess_family_reset(&reg);

    TEST_CHECK(test_thread_join(cth));
    (void)nxsem_destroy(&cctx.started);
    TEST_CHECK(cctx.res.code == OS_OK);
    /* Every Pass 1 session that set need_post got exact 1:1 on_abort_post! */
    TEST_CHECK(d1.abort_post_cnt >= 3u);
    TEST_CHECK(d1.base.lifecycle_ref.count == 0u);
    TEST_CHECK(d1.destroy_cnt == 1u && d2.destroy_cnt == 1u);
    TEST_CHECK(reg.slots == NULL && reg.total_open == 0u);

    /* Stale handle lookup returns OS_NOT_FOUND */
    TEST_CHECK(os_typed_msess_acquire_op(&reg, hc, OS_DOMAIN_CRC, false, false,
                                         NULL, &od, &on_a).code ==
               OS_NOT_FOUND);
    TEST_CHECK(os_typed_msess_abort(&reg, hc, OS_DOMAIN_CRC).code ==
               OS_NOT_FOUND);
    TEST_CHECK(os_typed_msess_close(&reg, hc, OS_DEADLINE_IMMEDIATE,
                                    OS_DOMAIN_CRC).code == OS_NOT_FOUND);
  }

  /* Verify 65535 full-table boundary (no uint16_t overflow!) */
  {
    t7_dev d3;
    t7_sess s_full;
    uint32_t h = 0u;
    memset(&d3, 0, sizeof(d3));
    memset(&s_full, 0, sizeof(s_full));
    TEST_CHECK(os_typed_msess_register_or_update(&reg, &d3.base, &g_t7_keep_ops,
                                                 0u, OS_DOMAIN_CRC,
                                                 &g_t_v2_noop_msess_ops,
                                                 NULL).code == OS_OK);
    reg.slot_cap = (uint32_t)UINT16_MAX;
    reg.free_head = 0u;
    TEST_CHECK(os_typed_msess_open(&reg, &d3.base, &s_full.base, &h).code ==
               OS_NO_MEMORY);
    TEST_CHECK(d3.first_open_cnt == 1u && d3.last_close_cnt == 1u);
    reg.slot_cap = 0u;
    os_typed_msess_family_reset(&reg);
  }

  return 0;
}

/* =========================================================================
 * T8: os_typed_shared_bus open-vs-reset, begin_step, begin_poll, xfer_done
 * =========================================================================
 */

typedef struct t8_bus
{
  os_typed_shared_bus base;
  sem_t               in_first_open;
  sem_t               release_first_open;
  bool                block_first_open;
  uint32_t            first_open_cnt;
  uint32_t            last_close_cnt;
  uint32_t            hw_abort_cnt;
  uint32_t            destroy_cnt;
} t8_bus;

static os_result t8_first_open(os_typed_shared_bus *bus,
                               os_typed_msess_node *first_sess)
{
  t8_bus *b = OS_CONTAINER_OF(bus, t8_bus, base);
  (void)first_sess;
  b->first_open_cnt++;
  if (b->block_first_open)
    {
      (void)nxsem_post(&b->in_first_open);
      (void)nxsem_wait_uninterruptible(&b->release_first_open);
    }
  return OS_RESULT_OK;
}

static void t8_last_close(os_typed_shared_bus *bus)
{
  t8_bus *b = OS_CONTAINER_OF(bus, t8_bus, base);
  b->last_close_cnt++;
}

static void t8_hw_abort(os_typed_shared_bus *bus)
{
  t8_bus *b = OS_CONTAINER_OF(bus, t8_bus, base);
  b->hw_abort_cnt++;
}

static void t8_reset_destroy(os_typed_shared_bus *bus)
{
  t8_bus *b = OS_CONTAINER_OF(bus, t8_bus, base);
  b->destroy_cnt++;
}

static const os_typed_shared_bus_ops g_t8_ops =
{
  .on_first_open    = t8_first_open,
  .on_last_close    = t8_last_close,
  .can_open_locked  = NULL,
  .hw_abort_xfer    = t8_hw_abort,
  .on_reset_destroy = t8_reset_destroy
};

typedef struct t8_open_ctx
{
  os_typed_msess_registry *reg;
  t8_bus                  *bus;
  os_typed_msess_node     *node;
  uint32_t                 handle;
  os_result                res;
} t8_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL t8_open_worker(void *arg)
{
  t8_open_ctx *ctx = (t8_open_ctx *)arg;
  ctx->res = os_typed_msess_open(ctx->reg, &ctx->bus->base.gate_dev.msess, ctx->node,
                                 &ctx->handle);
  return TEST_THREAD_RET_ZERO;
}

typedef struct t8_reset_ctx
{
  os_typed_msess_registry *reg;
  volatile bool            done;
} t8_reset_ctx;

static test_thread_ret_t TEST_THREAD_CALL t8_reset_worker(void *arg)
{
  t8_reset_ctx *ctx = (t8_reset_ctx *)arg;
  os_typed_msess_family_reset(ctx->reg);
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static int test_t8_shared_bus(void)
{
  os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
  t8_bus bus;
  os_typed_msess_node *s1;
  os_typed_msess_dev *od = NULL;
  os_typed_msess_node *on = NULL;
  uint32_t h1 = 0u;
  uint32_t seq = 0u;
  irqstate_t flags;

  /* Part 1: on_first_open blocking while concurrent family_reset runs */
  memset(&bus, 0, sizeof(bus));
  bus.block_first_open = true;
  TEST_CHECK(nxsem_init(&bus.in_first_open, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&bus.release_first_open, 0, 0) == 0);
  TEST_CHECK(os_typed_shared_bus_register_or_update(&reg, &bus.base, &g_t8_ops,
                                                    0u, OS_DOMAIN_SPI,
                                                    &g_t_v2_noop_msess_ops,
                                                    NULL).code == OS_OK);
  {
    os_typed_msess_node *cand =
      (os_typed_msess_node *)os_typed_zalloc(sizeof(*cand));
    t8_open_ctx octx;
    t8_reset_ctx rctx;
    test_thread_t oth;
    test_thread_t rth;

    TEST_CHECK(cand != NULL);
    octx.reg = &reg;
    octx.bus = &bus;
    octx.node = cand;
    octx.handle = 0u;
    octx.res = OS_RESULT_OK;
    TEST_CHECK(test_thread_start(&oth, t8_open_worker, &octx));
    TEST_CHECK(nxsem_wait_uninterruptible(&bus.in_first_open) == 0);

    rctx.reg = &reg;
    rctx.done = false;
    TEST_CHECK(test_thread_start(&rth, t8_reset_worker, &rctx));
    test_sleep_ms(6u);
    /* Reset must wait for opener's lifecycle_ref! */
    TEST_CHECK(!__atomic_load_n(&rctx.done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&bus.release_first_open);
    TEST_CHECK(test_thread_join(oth));
    TEST_CHECK(test_thread_join(rth));
    TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
    TEST_CHECK(bus.first_open_cnt == 1u && bus.last_close_cnt == 1u);
    TEST_CHECK(bus.destroy_cnt == 1u);
    os_typed_free(cand);
  }
  (void)nxsem_destroy(&bus.in_first_open);
  (void)nxsem_destroy(&bus.release_first_open);

  /* Part 2: begin_step, begin_poll, poll abort no sem post, xfer_done pin check */
  memset(&bus, 0, sizeof(bus));
  TEST_CHECK(os_typed_shared_bus_register_or_update(&reg, &bus.base, &g_t8_ops,
                                                    0u, OS_DOMAIN_I2C,
                                                    &g_t_v2_noop_msess_ops,
                                                    NULL).code == OS_OK);
  s1 = (os_typed_msess_node *)os_typed_zalloc(sizeof(*s1));
  TEST_CHECK(s1 != NULL);
  TEST_CHECK(os_typed_msess_open(&reg, &bus.base.gate_dev.msess, s1, &h1).code == OS_OK);
  TEST_CHECK(os_typed_msess_acquire_op(&reg, h1, OS_DOMAIN_I2C, false, true,
                                       &seq, &od, &on).code == OS_OK);
  TEST_CHECK(os_typed_shared_bus_acquire_gate(&bus.base, on, seq,
                                              OS_DEADLINE_MS(100),
                                              OS_DOMAIN_I2C).code == OS_OK);

  /* Stale poll_abort is cleared by begin_poll when not aborted */
  __atomic_store_n(&bus.base.poll_abort, true, __ATOMIC_RELEASE);
  TEST_CHECK(os_typed_shared_bus_begin_poll(&bus.base, on, seq).code == OS_OK);
  TEST_CHECK(!(*os_typed_shared_bus_poll_abort_ptr(&bus.base)));

  /* Poll abort sets poll_abort=true and does NOT post xfer_done_sem */
  TEST_CHECK(os_typed_msess_abort(&reg, h1, OS_DOMAIN_I2C).code == OS_OK);
  TEST_CHECK(*os_typed_shared_bus_poll_abort_ptr(&bus.base));
  TEST_CHECK(nxsem_trywait(&bus.base.xfer_done_sem) != 0);

  /* Both begin_poll and begin_step catch prior abort without swallowing it */
  TEST_CHECK(os_typed_shared_bus_begin_poll(&bus.base, on, seq).code ==
             OS_CANCELLED);
  TEST_CHECK(os_typed_shared_bus_begin_step(&bus.base, on, seq).code ==
             OS_CANCELLED);
  TEST_CHECK(!bus.base.xfer_active);

  /* Fresh seq: IRQ/DMA step completion via xfer_done (including ISR context) */
  seq = on->abort_seq;
  TEST_CHECK(os_typed_shared_bus_begin_step(&bus.base, on, seq).code == OS_OK);
  TEST_CHECK(bus.base.xfer_active);
  g_host_in_isr = true;
  os_typed_shared_bus_xfer_done(&bus.base, OS_RESULT_OK);
  g_host_in_isr = false;
  TEST_CHECK(os_typed_shared_bus_wait_step(&bus.base, on, seq,
                                           OS_DEADLINE_MS(100)).code == OS_OK);

  /* xfer_done respects try_enter_locked overflow (UINT32_MAX) without hanging */
  TEST_CHECK(os_typed_shared_bus_begin_step(&bus.base, on, seq).code == OS_OK);
  flags = spin_lock_irqsave(&bus.base.gate_dev.msess.lock);
  bus.base.gate_dev.msess.lifecycle_ref.count = UINT32_MAX;
  spin_unlock_irqrestore(&bus.base.gate_dev.msess.lock, flags);
  os_typed_shared_bus_xfer_done(&bus.base, OS_RESULT_OK);
  TEST_CHECK(!bus.base.xfer_active);
  TEST_CHECK(bus.base.gate_dev.msess.lifecycle_ref.count == UINT32_MAX);
  TEST_CHECK(nxsem_trywait(&bus.base.xfer_done_sem) != 0);
  flags = spin_lock_irqsave(&bus.base.gate_dev.msess.lock);
  bus.base.gate_dev.msess.lifecycle_ref.count = 0u;
  spin_unlock_irqrestore(&bus.base.gate_dev.msess.lock, flags);

  /* Abort during active IRQ/DMA step posts xfer_done_sem and triggers hw_abort */
  TEST_CHECK(os_typed_shared_bus_begin_step(&bus.base, on, seq).code == OS_OK);
  TEST_CHECK(os_typed_msess_abort(&reg, h1, OS_DOMAIN_I2C).code == OS_OK);
  TEST_CHECK(os_typed_shared_bus_wait_step(&bus.base, on, seq,
                                           OS_DEADLINE_MS(100)).code ==
             OS_CANCELLED);
  TEST_CHECK(bus.hw_abort_cnt == 1u);

  os_typed_shared_bus_release_gate(&bus.base);
  os_typed_msess_release_op(od, on);
  os_typed_msess_family_reset(&reg);
  TEST_CHECK(!os_typed_dev_is_ready_acq(&bus.base.gate_dev.msess.slot_state));
  /* Post-reset xfer_done is an immediate safe no-op */
  os_typed_shared_bus_xfer_done(&bus.base, OS_RESULT_OK);
  return 0;
}

/* =========================================================================
 * T9: os_typed_validate_cpu_span_in_windows (!CONFIG_OS_DMA stub semantics)
 * =========================================================================
 */

static int test_t9_validate_cpu_span(void)
{
  const os_memory_window wins[3] =
  {
    { "sram1", 0x20000000u, 0x20000000u, 0x1000u, 1u,
      OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_WRITE_BACK, 32u },
    { "sram2", 0x20001000u, 0x20001000u, 0x1000u, 1u,
      OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_WRITE_BACK, 32u },
    { "rom",   0x20003000u, 0x20003000u, 0x1000u, 1u,
      OS_MEMORY_ACCESS_READ, OS_CACHE_POLICY_WRITE_THROUGH, 32u }
  };
  const os_memory_window top_win =
  {
    "top", UINTPTR_MAX - 15u, UINTPTR_MAX - 15u, 16u, 1u,
    OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 0u
  };
  os_result r;

  /* Adjacent 2-window span -> OS_OK */
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, 0x20000800u, 0x1000u,
                                            OS_MEMORY_ACCESS_RW);
  TEST_CHECK(r.code == OS_OK);

  /* Hole between sram2 and rom -> OS_DMA_UNREACHABLE (OS_DOMAIN_MEMORY) */
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, 0x20001800u, 0x1000u,
                                            OS_MEMORY_ACCESS_READ);
  TEST_CHECK(r.code == OS_DMA_UNREACHABLE && r.domain == OS_DOMAIN_MEMORY);

  /* Write to RO window -> OS_PERMISSION_DENIED (OS_DOMAIN_MEMORY) */
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, 0x20003000u, 0x100u,
                                            OS_MEMORY_ACCESS_WRITE);
  TEST_CHECK(r.code == OS_PERMISSION_DENIED && r.domain == OS_DOMAIN_MEMORY);

  /* Read from RO window -> OS_OK */
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, 0x20003000u, 0x100u,
                                            OS_MEMORY_ACCESS_READ);
  TEST_CHECK(r.code == OS_OK);

  /* req_access == 0 / invalid bit / addr == 0 / wraparound -> OS_INVALID_ARGUMENT */
  r = os_typed_validate_cpu_span_in_windows(NULL, 0u, 0x20000000u, 16u, 0u);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_MEMORY);
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, 0x20000000u, 16u, 0x80u);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_MEMORY);
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, 0u, 16u,
                                            OS_MEMORY_ACCESS_READ);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_MEMORY);
  r = os_typed_validate_cpu_span_in_windows(wins, 3u, UINTPTR_MAX - 7u, 16u,
                                            OS_MEMORY_ACCESS_READ);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT && r.domain == OS_DOMAIN_MEMORY);

  /* len == 0 and windows == NULL / count == 0 -> OS_OK */
  TEST_CHECK(os_typed_validate_cpu_span_in_windows(wins, 3u, 0u, 0u, 0u).code ==
             OS_OK);
  TEST_CHECK(os_typed_validate_cpu_span_in_windows(NULL, 0u, 0x20000000u, 32u,
                                                   OS_MEMORY_ACCESS_RW).code ==
             OS_OK);

  /* Top-of-address-space window ending at UINTPTR_MAX */
  TEST_CHECK(os_typed_validate_cpu_span_in_windows(&top_win, 1u,
                                                   UINTPTR_MAX - 15u, 16u,
                                                   OS_MEMORY_ACCESS_RW).code ==
             OS_OK);
  return 0;
}

/* =========================================================================
 * T10: Misc core helpers (next_pow2, mutex_lock_force under -ECANCELED,
 *      in_bad_thread_context, OS_DMA_MAX_MASTERS, resolve_*_checked guards)
 * =========================================================================
 */

typedef struct t10_mtx_ctx
{
  mutex_t  *m;
  uint32_t  worker_hits;
  sem_t     started;
} t10_mtx_ctx;

static test_thread_ret_t TEST_THREAD_CALL t10_mtx_worker(void *arg)
{
  t10_mtx_ctx *ctx = (t10_mtx_ctx *)arg;
  host_fault_inject_reset();
  host_fault_inject_mutex_lock_err(-ECANCELED, 4u);
  (void)nxsem_post(&ctx->started);
  os_typed_mutex_lock_force(ctx->m);
  (void)nxmutex_unlock(ctx->m);
  ctx->worker_hits = host_fault_inject_mutex_lock_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_t10_misc_helpers(void)
{
  mutex_t m;
  t10_mtx_ctx mctx;
  test_thread_t th;
  const os_device_desc *dev = NULL;

  _Static_assert(OS_DMA_MAX_MASTERS == 64u, "OS_DMA_MAX_MASTERS must be 64");
  TEST_CHECK(os_typed_next_pow2_u32(0u) == 1u);
  TEST_CHECK(os_typed_next_pow2_u32(1u) == 1u);
  TEST_CHECK(os_typed_next_pow2_u32(3u) == 4u);
  TEST_CHECK(os_typed_next_pow2_u32(32u) == 32u);
  TEST_CHECK(os_typed_next_pow2_u32(33u) == 64u);
  TEST_CHECK(os_typed_next_pow2_u32(UINT32_C(0x80000001)) == 0u);

  TEST_CHECK(os_typed_next_pow2_size(0u) == 1u);
  TEST_CHECK(os_typed_next_pow2_size(17u) == 32u);
  TEST_CHECK(os_typed_next_pow2_size((SIZE_MAX / 2u) + 2u) == 0u);

  TEST_CHECK(!os_typed_in_bad_thread_context());
  g_host_in_isr = true;
  TEST_CHECK(os_typed_in_bad_thread_context());
  TEST_CHECK(os_typed_resolve_alias_checked("a", true, OS_FAMILY_UART,
                                            OS_DOMAIN_UART, &dev).code ==
             OS_INVALID_CONTEXT);
  TEST_CHECK(os_typed_resolve_path_checked("/dev/typed/a", OS_FAMILY_UART,
                                           OS_DOMAIN_UART, &dev).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  TEST_CHECK(os_typed_resolve_alias_checked(NULL, true, OS_FAMILY_UART,
                                            OS_DOMAIN_UART, &dev).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_typed_resolve_path_checked("", OS_FAMILY_UART,
                                           OS_DOMAIN_UART, &dev).code ==
             OS_INVALID_ARGUMENT);

  TEST_CHECK(nxmutex_init(&m) == 0);
  TEST_CHECK(nxmutex_lock(&m) == 0);
  mctx.m = &m;
  mctx.worker_hits = 0u;
  TEST_CHECK(nxsem_init(&mctx.started, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, t10_mtx_worker, &mctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&mctx.started) == 0);
  test_sleep_ms(6u);
  (void)nxmutex_unlock(&m);
  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&mctx.started);
  (void)nxmutex_destroy(&m);
  TEST_CHECK(mctx.worker_hits >= 4u);
  return 0;
}

/* =========================================================================
 * T11: Refactored waitset.c waiter reuse, abort, & -ECANCELED drain
 * =========================================================================
 */

typedef struct t11_ws_ctx
{
  os_waitset *ws;
  uint32_t    worker_hits;
  uint32_t    ev_count;
  os_result   res;
  sem_t       started;
} t11_ws_ctx;

static test_thread_ret_t TEST_THREAD_CALL t11_ws_worker(void *arg)
{
  t11_ws_ctx *ctx = (t11_ws_ctx *)arg;
  os_waitset_event ev;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 1u);
  (void)nxsem_post(&ctx->started);
  ctx->res = os_waitset_wait(ctx->ws, &ev, 1u, &ctx->ev_count,
                             OS_DEADLINE_MS(2000));
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_t11_waitset_refactor(void)
{
  os_waitset ws;
  os_waitset_entry e1;
  os_waitset_event ev;
  os_waitset_state st;
  uint32_t cnt = 0u;
  t11_ws_ctx ctx;
  test_thread_t th;

  memset(&e1, 0, sizeof(e1));
  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_attach(&ws, &e1, OS_WAITSET_SOURCE_SIGNAL,
                               UINT64_C(0x1234),
                               OS_WAITSET_FLAG_ONESHOT).code == OS_OK);

  /* Signal + fast-path harvest + oneshot rearm */
  TEST_CHECK(os_waitset_signal(&e1, 0x05u).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 1u && ev.events == 0x05u && ev.user_key == UINT64_C(0x1234));

  TEST_CHECK(os_waitset_signal(&e1, 0x02u).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_TIMEOUT);
  TEST_CHECK(os_waitset_rearm(&e1).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_IMMEDIATE).code ==
             OS_OK);
  TEST_CHECK(cnt == 1u && ev.events == 0x02u);

  /* Blocking worker under TLS -ECANCELED injection */
  ctx.ws = &ws;
  ctx.worker_hits = 0u;
  ctx.ev_count = 0u;
  ctx.res = OS_RESULT_OK;
  TEST_CHECK(nxsem_init(&ctx.started, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, t11_ws_worker, &ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&ctx.started) == 0);
  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&ctx.started);
  TEST_CHECK(ctx.worker_hits == 1u);
  TEST_CHECK(ctx.res.code == OS_IO_ERROR);

  /* Multi-waiter abort wakes all with OS_CANCELLED */
  TEST_CHECK(os_waitset_abort(&ws).code == OS_OK);
  TEST_CHECK(os_waitset_wait(&ws, &ev, 1u, &cnt, OS_DEADLINE_MS(50)).code ==
             OS_CANCELLED);
  TEST_CHECK(os_waitset_reset_abort(&ws).code == OS_OK);

  TEST_CHECK(os_waitset_get_state(&ws, &st).code == OS_OK);
  TEST_CHECK(st.active_waiters == 0u && st.bound_count == 1u && !st.aborted);
  TEST_CHECK(os_waitset_detach(&e1).code == OS_OK);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  return 0;
}

/* =========================================================================
 * T12: Gate B helpers (reg_publish, session_reinit_locked, listener_slot_is_busy,
 *      reg_set_listener, begin_update_or_drain_locked, is_pow2_or_zero_u16,
 *      shared_bus_{finish_poll,is_aborted}) & P3-1 / P3-2 regressions
 * =========================================================================
 */

typedef struct t12_dev
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot slot;
  uint32_t               listener_id;
  uint32_t               listener_mask;
  uint16_t               seen_slot;
  uint32_t               post_slot_calls;
  uint32_t               detach_calls;
  uint32_t               install_calls;
  bool                   reject_install;
} t12_dev;

typedef struct t12_listener_ctx
{
  os_typed_cb_ctx base;
  uint32_t        id;
  uint32_t        mask;
} t12_listener_ctx;

static os_result t12_init_inplace(os_typed_dev_sync *sync, os_typed_cb_ctx *ctx)
{
  t12_dev *d = OS_CONTAINER_OF(sync, t12_dev, sync);
  (void)ctx;
  return os_typed_listener_slot_init(&d->slot);
}

static os_result t12_apply_locked(os_typed_dev_sync *sync,
                                  os_typed_cb_ctx *ctx,
                                  bool is_rereg)
{
  t12_dev *d = OS_CONTAINER_OF(sync, t12_dev, sync);
  (void)ctx;
  (void)is_rereg;
  d->post_slot_calls++;
  d->seen_slot = sync->session.slot;
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_t12_reg_ops =
{
  t12_init_inplace, NULL, NULL, t12_apply_locked
};

static os_typed_listener_slot *t12_get_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, t12_dev, sync)->slot;
}

static os_result t12_check_locked(os_typed_dev_sync *sync,
                                  const os_typed_cb_ctx *ctx,
                                  bool detach_only)
{
  const t12_dev *d = OS_CONTAINER_OF(sync, t12_dev, sync);
  const t12_listener_ctx *lctx =
    ctx != NULL ? OS_CONTAINER_OF(ctx, t12_listener_ctx, base) : NULL;

  if (!detach_only &&
      (d->reject_install || (lctx != NULL && lctx->mask == UINT32_C(0x80000000))))
    {
      return os_typed_res(OS_UNSUPPORTED, 0u, 0u, UINT32_C(0x42));
    }

  return OS_RESULT_OK;
}

static void t12_detach_locked(os_typed_dev_sync *sync)
{
  t12_dev *d = OS_CONTAINER_OF(sync, t12_dev, sync);

  d->listener_id = 0u;
  d->listener_mask = 0u;
  d->detach_calls++;
}

static void t12_install_locked(os_typed_dev_sync *sync,
                               os_typed_cb_ctx *ctx)
{
  t12_dev *d = OS_CONTAINER_OF(sync, t12_dev, sync);
  const t12_listener_ctx *lctx =
    OS_CONTAINER_OF(ctx, t12_listener_ctx, base);

  d->listener_id = lctx->id;
  d->listener_mask = lctx->mask;
  d->install_calls++;
}

static const os_typed_listener_update_ops g_t12_lops =
{
  .get_slot       = t12_get_slot,
  .check_locked   = t12_check_locked,
  .detach_locked  = t12_detach_locked,
  .install_locked = t12_install_locked
};

typedef struct t12_set_listener_worker_ctx
{
  os_typed_registry *reg;
  uint32_t           handle;
  bool               detach_only;
  bool               inject_oom;
  uint8_t            domain;
  os_result          res;
  sem_t              started;
} t12_set_listener_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL t12_set_listener_worker(void *arg)
{
  t12_set_listener_worker_ctx *wctx = (t12_set_listener_worker_ctx *)arg;
  t12_listener_ctx lctx;

  lctx.base._tag = 0u;
  lctx.id = 99u;
  lctx.mask = 0x3u;
  host_fault_inject_reset();
  if (wctx->inject_oom)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }
  (void)nxsem_post(&wctx->started);
  wctx->res = os_typed_reg_set_listener(wctx->reg, wctx->handle,
                                        wctx->domain,
                                        wctx->detach_only ? 0u : 0x3u,
                                        0xFu,
                                        !wctx->detach_only,
                                        &g_t12_lops,
                                        wctx->detach_only ? NULL : &lctx.base);
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct t12_p3_1_ctx
{
  os_typed_msess_registry *reg;
  os_typed_msess_dev      *dev;
  volatile int             stop;
  int                      bad_domain;
} t12_p3_1_ctx;

static test_thread_ret_t TEST_THREAD_CALL t12_p3_1_updater(void *arg)
{
  t12_p3_1_ctx *pctx = (t12_p3_1_ctx *)arg;
  uint32_t i;

  for (i = 0u; i < 400u; i++)
    {
      uint8_t dom = ((i & 1u) == 0u) ? OS_DOMAIN_CRC : OS_DOMAIN_RNG;
      os_result r = os_typed_msess_register_or_update(pctx->reg, pctx->dev,
                                                      NULL, 4u, dom,
                                                      &g_t_v2_noop_msess_ops,
                                                      NULL);
      if (r.code != OS_OK && r.code != OS_BUSY)
        {
          __atomic_store_n(&pctx->bad_domain, 1, __ATOMIC_RELEASE);
          break;
        }
    }

  __atomic_store_n(&pctx->stop, 1, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static os_result t12_msess_fail_update_locked(os_typed_msess_dev *dev,
                                              os_typed_cb_ctx *ctx,
                                              bool is_rereg)
{
  (void)dev;
  (void)ctx;
  (void)is_rereg;
  return os_typed_res(OS_IO_ERROR, 0u, 0u, 0u);
}

static const os_typed_msess_reg_ops g_t12_msess_fail_ops =
{
  NULL, NULL, NULL, t12_msess_fail_update_locked
};

typedef struct t12_msess_rereg_ctx
{
  os_typed_msess_registry *reg;
  os_typed_msess_dev      *dev;
  volatile int            *go;
  volatile int            *reg_done;
  os_result                reg_res;
} t12_msess_rereg_ctx;

static test_thread_ret_t TEST_THREAD_CALL t12_msess_rereg_worker(void *arg)
{
  t12_msess_rereg_ctx *ctx = (t12_msess_rereg_ctx *)arg;

  if (ctx->go != NULL)
    {
      while (!__atomic_load_n(ctx->go, __ATOMIC_ACQUIRE))
        {
        }
    }

  ctx->reg_res = os_typed_msess_register_or_update(ctx->reg, ctx->dev, NULL,
                                                   4u, OS_DOMAIN_RTC,
                                                   &g_t_v2_noop_msess_ops,
                                                   NULL);
  if (ctx->reg_done != NULL)
    {
      __atomic_store_n(ctx->reg_done, 1, __ATOMIC_RELEASE);
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct t12_msess_open_ctx
{
  os_typed_msess_registry *reg;
  os_typed_msess_dev      *dev;
  volatile int            *go;
  volatile int            *reg_done;
  os_typed_msess_node     *node;
  uint32_t                 handle;
  os_result                open_res;
} t12_msess_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL t12_msess_open_worker(void *arg)
{
  t12_msess_open_ctx *ctx = (t12_msess_open_ctx *)arg;
  uint32_t tries;

  while (!__atomic_load_n(ctx->go, __ATOMIC_ACQUIRE))
    {
    }

  ctx->handle = 0u;
  ctx->open_res = os_typed_res(OS_UNAVAILABLE, OS_DOMAIN_RTC, 0u, 0u);
  for (tries = 0u; tries < UINT32_C(200000); tries++)
    {
      int done_before = __atomic_load_n(ctx->reg_done, __ATOMIC_ACQUIRE);
      os_result r;

      memset(ctx->node, 0, sizeof(*ctx->node));
      r = os_typed_msess_open(ctx->reg, ctx->dev, ctx->node, &ctx->handle);
      if (r.code == OS_OK || r.code != OS_UNAVAILABLE)
        {
          ctx->open_res = r;
          break;
        }
      if (done_before != 0)
        {
          break;
        }
      if ((tries & 0x3Fu) == 0x3Fu)
        {
          SwitchToThread();
        }
    }

  return TEST_THREAD_RET_ZERO;
}

typedef struct t12_p3_2_state
{
  os_typed_msess_registry *reg;
  uint32_t                 handle;
  os_result                res_cancel;
  os_result                res_notfound;
  bool                     ran;
} t12_p3_2_state;

static t12_p3_2_state g_t12_p3_2;

static void t12_p3_2_pass1_drain(os_typed_msess_dev *dev)
{
  os_typed_msess_dev *od = NULL;
  os_typed_msess_node *on = NULL;

  (void)dev;
  g_t12_p3_2.res_cancel = os_typed_msess_acquire_op(
    g_t12_p3_2.reg, g_t12_p3_2.handle, OS_DOMAIN_CRC, false, true,
    NULL, &od, &on);
  g_t12_p3_2.res_notfound = os_typed_msess_acquire_op(
    g_t12_p3_2.reg, g_t12_p3_2.handle, OS_DOMAIN_CRC, false, false,
    NULL, &od, &on);
  g_t12_p3_2.ran = true;
}

static const os_typed_msess_ops g_t12_p3_2_ops =
{
  .on_reset_pass1_drain = t12_p3_2_pass1_drain,
  .timeout_policy       = OS_TYPED_MSESS_KEEP_CLOSING
};

static int test_t12_gate_b_helpers_and_p3(void)
{
  /* 1. os_typed_is_pow2_or_zero_u16 */
  TEST_CHECK(os_typed_is_pow2_or_zero_u16(0u));
  TEST_CHECK(os_typed_is_pow2_or_zero_u16(1u));
  TEST_CHECK(os_typed_is_pow2_or_zero_u16(2u));
  TEST_CHECK(os_typed_is_pow2_or_zero_u16(32u));
  TEST_CHECK(os_typed_is_pow2_or_zero_u16(UINT16_C(0x8000)));
  TEST_CHECK(!os_typed_is_pow2_or_zero_u16(3u));
  TEST_CHECK(!os_typed_is_pow2_or_zero_u16(6u));
  TEST_CHECK(!os_typed_is_pow2_or_zero_u16(UINT16_C(0x8001)));
  TEST_CHECK(!os_typed_is_pow2_or_zero_u16(UINT16_MAX));

  /* 2. os_typed_reg_publish + session_init(0u) + session_reinit_locked */
  {
    os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
    t12_dev d;
    uint32_t h1 = 0u;
    uint32_t h2 = 0u;
    uint16_t slot1 = 0u;
    uint16_t gen1 = 0u;
    uint16_t slot2 = 0u;
    uint16_t gen2 = 0u;
    os_result res;

    memset(&d, 0, sizeof(d));
    res = os_typed_reg_register_or_update(NULL, &d.sync, OS_DOMAIN_TIMER,
                                          &g_t12_reg_ops, NULL);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               res.domain == OS_DOMAIN_TIMER);
    res = os_typed_reg_register_or_update(&reg, NULL, OS_DOMAIN_TIMER,
                                          &g_t12_reg_ops, NULL);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               res.domain == OS_DOMAIN_TIMER);
    TEST_CHECK(os_typed_reg_open_immediate(&reg, &d.sync, OS_DOMAIN_TIMER,
                                           &h1).code == OS_NOT_FOUND);

    reg.resetting = true;
    res = os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_TIMER,
                                          &g_t12_reg_ops, NULL);
    TEST_CHECK(res.code == OS_UNAVAILABLE && res.domain == OS_DOMAIN_TIMER);
    reg.resetting = false;

    reg.next_slot = UINT16_MAX;
    res = os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_TIMER,
                                          &g_t12_reg_ops, NULL);
    TEST_CHECK(res.code == OS_NO_MEMORY && res.domain == OS_DOMAIN_TIMER);
    TEST_CHECK(d.post_slot_calls == 0u);
    reg.next_slot = 0u;

    res = os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_TIMER,
                                          &g_t12_reg_ops, NULL);
    TEST_CHECK(res.code == OS_OK);
    TEST_CHECK(d.post_slot_calls == 1u &&
               d.sync.reg_node.slot == 1u && d.sync.session.slot == 1u);

    res = os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_TIMER,
                                          &g_t12_reg_ops, NULL);
    TEST_CHECK(res.code == OS_OK && d.post_slot_calls == 2u);

    TEST_CHECK(os_typed_reg_open_immediate(&reg, &d.sync, OS_DOMAIN_TIMER,
                                           &h1).code == OS_OK);
    TEST_CHECK(os_handle_unpack(h1, &slot1, &gen1) && slot1 == 1u);

    TEST_CHECK(os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_TIMER,
                                               &g_t12_reg_ops, NULL).code ==
               OS_BUSY);

    TEST_CHECK(os_typed_session_begin_close(&d.sync.session, h1,
                                            OS_DOMAIN_TIMER).code == OS_OK);
    os_typed_session_finish_close(&d.sync.session);
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
    os_typed_listener_slot_destroy(&d.slot);
    os_typed_session_destroy(&d.sync.session);

    memset(&d, 0, sizeof(d));
    TEST_CHECK(os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_TIMER,
                                               &g_t12_reg_ops, NULL).code ==
               OS_OK);
    TEST_CHECK(os_typed_reg_open_immediate(&reg, &d.sync, OS_DOMAIN_TIMER,
                                           &h2).code == OS_OK);
    TEST_CHECK(os_handle_unpack(h2, &slot2, &gen2) && slot2 == 1u &&
               gen2 > gen1 && h2 != h1);
    TEST_CHECK(os_typed_session_begin_close(&d.sync.session, h2,
                                            OS_DOMAIN_TIMER).code == OS_OK);
    os_typed_session_finish_close(&d.sync.session);
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
    os_typed_listener_slot_destroy(&d.slot);
    os_typed_session_destroy(&d.sync.session);
  }

  /* 3. os_typed_listener_slot_is_busy_locked (all 4 terms) */
  {
    os_typed_listener_slot slot;
    os_typed_waiter dummy;

    TEST_CHECK(!os_typed_listener_slot_is_busy_locked(NULL));
    TEST_CHECK(os_typed_listener_slot_init(&slot).code == OS_OK);
    TEST_CHECK(!os_typed_listener_slot_is_busy_locked(&slot));

    slot.callbacks.count = 1u;
    TEST_CHECK(os_typed_listener_slot_is_busy_locked(&slot));
    slot.callbacks.count = 0u;

    slot.drain_pins.count = 1u;
    TEST_CHECK(os_typed_listener_slot_is_busy_locked(&slot));
    slot.drain_pins.count = 0u;

    slot.updating = true;
    TEST_CHECK(os_typed_listener_slot_is_busy_locked(&slot));
    slot.updating = false;

    memset(&dummy, 0, sizeof(dummy));
    os_typed_wq_push_head_locked(&slot.update_waiters, &dummy);
    TEST_CHECK(os_typed_listener_slot_is_busy_locked(&slot));
    (void)os_typed_wq_harvest_all_locked(&slot.update_waiters,
                                         OS_TYPED_WAIT_WOKEN);
    TEST_CHECK(!os_typed_listener_slot_is_busy_locked(&slot));
    os_typed_listener_slot_destroy(&slot);
  }

  /* 4. os_typed_reg_set_listener (8-arg API) */
  {
    os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
    t12_dev d;
    t12_listener_ctx lctx;
    uint32_t h = 0u;
    irqstate_t flags = 0u;
    os_result res;
    t12_set_listener_worker_ctx wctx;
    test_thread_t th;

    memset(&d, 0, sizeof(d));
    lctx.base._tag = 0u;
    lctx.id = 7u;
    lctx.mask = 0x5u;
    TEST_CHECK(os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_UART,
                                               &g_t12_reg_ops, NULL).code ==
               OS_OK);
    TEST_CHECK(os_typed_reg_open_immediate(&reg, &d.sync, OS_DOMAIN_UART,
                                           &h).code == OS_OK);

    TEST_CHECK(os_typed_reg_set_listener(NULL, h, OS_DOMAIN_UART, 0x5u, 0xFu,
                                         true, &g_t12_lops, &lctx.base).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu,
                                         true, NULL, &lctx.base).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x10u, 0xFu,
                                         true, &g_t12_lops, &lctx.base).code ==
               OS_INVALID_ARGUMENT);
    g_host_in_isr = true;
    res = os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu, true,
                                    &g_t12_lops, &lctx.base);
    g_host_in_isr = false;
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_UART);

    TEST_CHECK(os_typed_reg_set_listener(&reg, os_handle_pack(9u, 1u),
                                         OS_DOMAIN_UART, 0x5u, 0xFu, true,
                                         &g_t12_lops, &lctx.base).code ==
               OS_NOT_FOUND);
    TEST_CHECK(os_typed_reg_set_listener(&reg, os_handle_pack(9u, 1u),
                                         OS_DOMAIN_UART, 0u, 0xFu, false,
                                         &g_t12_lops, NULL).code ==
               OS_NOT_FOUND);

    TEST_CHECK(os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu,
                                         true, &g_t12_lops, &lctx.base).code ==
               OS_OK);
    TEST_CHECK(d.listener_id == 7u && d.listener_mask == 0x5u);

    d.reject_install = true;
    lctx.id = 8u;
    res = os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu, true,
                                    &g_t12_lops, &lctx.base);
    TEST_CHECK(res.code == OS_UNSUPPORTED && res.domain == OS_DOMAIN_UART &&
               res.detail == UINT32_C(0x42));
    TEST_CHECK(d.listener_id == 7u && d.listener_mask == 0x5u);

    TEST_CHECK(os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0u, 0xFu,
                                         false, &g_t12_lops, NULL).code == OS_OK);
    TEST_CHECK(d.listener_id == 0u && d.listener_mask == 0u);
    d.reject_install = false;
    TEST_CHECK(os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu,
                                         true, &g_t12_lops, &lctx.base).code ==
               OS_OK);
    TEST_CHECK(d.listener_id == 8u);

    {
      t12_set_listener_worker_ctx holder;
      test_thread_t hth;

      flags = spin_lock_irqsave(&d.sync.session.lock);
      TEST_CHECK(os_typed_session_try_enter_listener_locked(&d.sync.session,
                                                            &d.slot));
      spin_unlock_irqrestore(&d.sync.session.lock, flags);

      holder.reg = &reg;
      holder.handle = h;
      holder.detach_only = false;
      holder.inject_oom = false;
      holder.domain = OS_DOMAIN_UART;
      holder.res = OS_RESULT_OK;
      TEST_CHECK(nxsem_init(&holder.started, 0, 0) == 0);
      TEST_CHECK(test_thread_start(&hth, t12_set_listener_worker, &holder));
      TEST_CHECK(nxsem_wait_uninterruptible(&holder.started) == 0);
      for (;;)
        {
          bool updating;
          flags = spin_lock_irqsave(&d.sync.session.lock);
          updating = d.slot.updating;
          spin_unlock_irqrestore(&d.sync.session.lock, flags);
          if (updating)
            {
              break;
            }
          test_sleep_ms(1u);
        }

      wctx.reg = &reg;
      wctx.handle = h;
      wctx.detach_only = false;
      wctx.inject_oom = true;
      wctx.domain = OS_DOMAIN_UART;
      wctx.res = OS_RESULT_OK;
      TEST_CHECK(nxsem_init(&wctx.started, 0, 0) == 0);
      TEST_CHECK(test_thread_start(&th, t12_set_listener_worker, &wctx));
      TEST_CHECK(nxsem_wait_uninterruptible(&wctx.started) == 0);
      TEST_CHECK(test_thread_join(th));
      (void)nxsem_destroy(&wctx.started);
      TEST_CHECK(wctx.res.code == OS_NO_MEMORY &&
                 wctx.res.domain == OS_DOMAIN_UART);

      wctx.detach_only = true;
      wctx.inject_oom = false;
      wctx.res = OS_RESULT_OK;
      TEST_CHECK(nxsem_init(&wctx.started, 0, 0) == 0);
      TEST_CHECK(test_thread_start(&th, t12_set_listener_worker, &wctx));
      TEST_CHECK(nxsem_wait_uninterruptible(&wctx.started) == 0);
      for (;;)
        {
          bool queued;
          flags = spin_lock_irqsave(&d.sync.session.lock);
          queued = !os_typed_wq_empty_locked(&d.slot.update_waiters);
          spin_unlock_irqrestore(&d.sync.session.lock, flags);
          if (queued) { break; }
          test_sleep_ms(1u);
        }

      TEST_CHECK(os_typed_session_begin_close(&d.sync.session, h,
                                              OS_DOMAIN_UART).code == OS_OK);
      os_typed_session_leave_listener(&d.sync.session, &d.slot);
      TEST_CHECK(test_thread_join(hth));
      (void)nxsem_destroy(&holder.started);
      TEST_CHECK(test_thread_join(th));
      (void)nxsem_destroy(&wctx.started);
      TEST_CHECK(wctx.res.code == OS_CANCELLED &&
                 wctx.res.domain == OS_DOMAIN_UART);
      TEST_CHECK(d.listener_id == 0u);
    }

    res = os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu, true,
                                    &g_t12_lops, &lctx.base);
    TEST_CHECK(res.code == OS_CANCELLED && res.domain == OS_DOMAIN_UART);
    res = os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0u, 0xFu, false,
                                    &g_t12_lops, NULL);
    TEST_CHECK(res.code == OS_CANCELLED && res.domain == OS_DOMAIN_UART);

    flags = spin_lock_irqsave(&d.sync.session.lock);
    os_typed_session_mark_force_reset_locked(&d.sync.session);
    spin_unlock_irqrestore(&d.sync.session.lock, flags);
    res = os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0x5u, 0xFu, true,
                                    &g_t12_lops, &lctx.base);
    TEST_CHECK(res.code == OS_UNAVAILABLE && res.domain == OS_DOMAIN_UART);
    res = os_typed_reg_set_listener(&reg, h, OS_DOMAIN_UART, 0u, 0xFu, false,
                                    &g_t12_lops, NULL);
    TEST_CHECK(res.code == OS_UNAVAILABLE && res.domain == OS_DOMAIN_UART);

    os_typed_session_finish_close(&d.sync.session);
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
    os_typed_listener_slot_destroy(&d.slot);
    os_typed_session_destroy(&d.sync.session);
  }

  /* 5. os_typed_shared_bus_{is_aborted,finish_poll} */
  {
    os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
    os_typed_shared_bus bus;
    os_typed_msess_node *sess;
    os_typed_msess_dev *od = NULL;
    os_typed_msess_node *on = NULL;
    uint32_t h = 0u;
    uint32_t seq = 0u;
    os_result res;

    memset(&bus, 0, sizeof(bus));
    TEST_CHECK(os_typed_shared_bus_is_aborted(NULL, NULL, 0u));
    TEST_CHECK(os_typed_shared_bus_finish_poll(NULL, NULL, 0u,
                                               OS_RESULT_OK).code ==
               OS_INVALID_ARGUMENT);

    TEST_CHECK(os_typed_shared_bus_register_or_update(&reg, &bus, NULL, 2u,
                                                      OS_DOMAIN_SPI,
                                                      &g_t_v2_noop_msess_ops,
                                                      NULL).code == OS_OK);
    sess = (os_typed_msess_node *)os_typed_zalloc(sizeof(*sess));
    TEST_CHECK(sess != NULL);
    TEST_CHECK(os_typed_msess_open(&reg, &bus.gate_dev.msess, sess,
                                   &h).code == OS_OK);
    TEST_CHECK(os_typed_msess_acquire_op(&reg, h, OS_DOMAIN_SPI, false, true,
                                         &seq, &od, &on).code == OS_OK);

    TEST_CHECK(!os_typed_shared_bus_is_aborted(&bus, on, seq));
    res = os_typed_shared_bus_finish_poll(&bus, on, seq, OS_RESULT_OK);
    TEST_CHECK(res.code == OS_OK);
    res = os_typed_shared_bus_finish_poll(
      &bus, on, seq, os_typed_res(OS_TIMEOUT, 0u, 0u, UINT32_C(0x11)));
    TEST_CHECK(res.code == OS_TIMEOUT && res.domain == OS_DOMAIN_SPI &&
               res.detail == UINT32_C(0x11));

    TEST_CHECK(os_typed_msess_abort(&reg, h, OS_DOMAIN_SPI).code == OS_OK);
    TEST_CHECK(os_typed_shared_bus_is_aborted(&bus, on, seq));
    /* Completed wire transfer (OS_OK) stays OS_OK even after concurrent abort */
    TEST_CHECK(os_typed_shared_bus_finish_poll(&bus, on, seq,
                                               OS_RESULT_OK).code == OS_OK);
    res = os_typed_shared_bus_finish_poll(
      &bus, on, seq, os_typed_res(OS_TIMEOUT, 0u, 0u, 0u));
    TEST_CHECK(res.code == OS_CANCELLED && res.domain == OS_DOMAIN_SPI);

    os_typed_msess_release_op(od, on);
    os_typed_msess_family_reset(&reg);
  }

  /* 6. [GB-CORE-P3-1] Concurrent register_or_update (domain toggle) vs open */
  {
    os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
    os_typed_msess_dev dev;
    t12_p3_1_ctx pctx;
    test_thread_t th;

    memset(&dev, 0, sizeof(dev));
    TEST_CHECK(os_typed_msess_register_or_update(&reg, &dev, NULL, 4u,
                                                 OS_DOMAIN_CRC,
                                                 &g_t_v2_noop_msess_ops,
                                                 NULL).code == OS_OK);
    pctx.reg = &reg;
    pctx.dev = &dev;
    pctx.stop = 0;
    pctx.bad_domain = 0;
    TEST_CHECK(test_thread_start(&th, t12_p3_1_updater, &pctx));
    while (!__atomic_load_n(&pctx.stop, __ATOMIC_ACQUIRE))
      {
        os_typed_msess_node *n =
          (os_typed_msess_node *)os_typed_zalloc(sizeof(*n));
        uint32_t h = 0u;
        os_result r;

        TEST_CHECK(n != NULL);
        r = os_typed_msess_open(&reg, &dev, NULL, &h);
        TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
                   (r.domain == OS_DOMAIN_CRC || r.domain == OS_DOMAIN_RNG));
        r = os_typed_msess_open(&reg, &dev, n, &h);
        if (r.code == OS_OK)
          {
            TEST_CHECK(os_typed_msess_close(&reg, h, OS_DEADLINE_MS(2000),
                                            OS_DOMAIN_CRC).code == OS_OK);
          }
        else
          {
            TEST_CHECK(r.domain == OS_DOMAIN_CRC || r.domain == OS_DOMAIN_RNG);
            os_typed_free(n);
          }
      }
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(__atomic_load_n(&pctx.bad_domain, __ATOMIC_ACQUIRE) == 0);
    os_typed_msess_family_reset(&reg);
  }

  /* 7. [GB-CORE-P3-2] family_reset Pass 1: cancel_on_close=true -> OS_CANCELLED */
  {
    os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
    os_typed_msess_dev dev;
    os_typed_msess_node *n;
    os_typed_msess_dev *od = NULL;
    os_typed_msess_node *on = NULL;
    uint32_t h = 0u;

    memset(&dev, 0, sizeof(dev));
    memset(&g_t12_p3_2, 0, sizeof(g_t12_p3_2));
    TEST_CHECK(os_typed_msess_register_or_update(&reg, &dev, &g_t12_p3_2_ops,
                                                 4u, OS_DOMAIN_CRC,
                                                 &g_t_v2_noop_msess_ops,
                                                 NULL).code == OS_OK);
    n = (os_typed_msess_node *)os_typed_zalloc(sizeof(*n));
    TEST_CHECK(n != NULL);
    TEST_CHECK(os_typed_msess_open(&reg, &dev, n, &h).code == OS_OK);

    g_t12_p3_2.reg = &reg;
    g_t12_p3_2.handle = h;
    os_typed_msess_family_reset(&reg);

    TEST_CHECK(g_t12_p3_2.ran);
    TEST_CHECK(g_t12_p3_2.res_cancel.code == OS_CANCELLED &&
               g_t12_p3_2.res_cancel.domain == OS_DOMAIN_CRC);
    TEST_CHECK(g_t12_p3_2.res_notfound.code == OS_NOT_FOUND &&
               g_t12_p3_2.res_notfound.domain == OS_DOMAIN_CRC);
    TEST_CHECK(os_typed_msess_acquire_op(&reg, h, OS_DOMAIN_CRC, false, true,
                                         NULL, &od, &on).code == OS_NOT_FOUND);
  }

  /* 8. [Panel #2] Post-reset re-register without memset preserves lock_ready
   *    and re-acquires existing dev->lock instead of calling spin_lock_init.
   */
  {
    os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
    os_typed_msess_dev dev;
    os_result res;
    uint32_t round;
    uint32_t concurrent_open_hits = 0u;

    memset(&dev, 0, sizeof(dev));
    TEST_CHECK(!dev.lock_ready && !os_typed_dev_is_ready_acq(&dev.slot_state));

    /* Failed first-time update still leaves lock_ready == true */
    res = os_typed_msess_register_or_update(&reg, &dev, NULL, 4u,
                                            OS_DOMAIN_RTC,
                                            &g_t12_msess_fail_ops,
                                            NULL);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_RTC);
    TEST_CHECK(dev.lock_ready && !os_typed_dev_is_ready_acq(&dev.slot_state));

    /* Retry without memset succeeds and preserves lock_ready */
    TEST_CHECK(os_typed_msess_register_or_update(&reg, &dev, NULL, 4u,
                                                 OS_DOMAIN_RTC,
                                                 &g_t_v2_noop_msess_ops,
                                                 NULL).code == OS_OK);
    TEST_CHECK(dev.lock_ready && os_typed_dev_is_ready_acq(&dev.slot_state));

    /* Reset clears initialized/registered but preserves lock_ready */
    os_typed_msess_family_reset(&reg);
    TEST_CHECK(dev.lock_ready && !os_typed_dev_is_ready_acq(&dev.slot_state) && !dev.registered);

    /* Deterministic proof: hold existing dev.lock like a straggling ISR while
     * post-reset re-register runs; re-register MUST block on existing lock
     * rather than zeroing it via spin_lock_init().
     */
    {
      t12_msess_rereg_ctx rctx;
      test_thread_t rth;
      irqstate_t flags;
      DWORD wr;

      memset(&rctx, 0, sizeof(rctx));
      rctx.reg = &reg;
      rctx.dev = &dev;
      flags = spin_lock_irqsave(&dev.lock);
      TEST_CHECK(test_thread_start(&rth, t12_msess_rereg_worker, &rctx));
      wr = WaitForSingleObject(rth, 20u);
      spin_unlock_irqrestore(&dev.lock, flags);
      TEST_CHECK(test_thread_join(rth));
      TEST_CHECK(wr == WAIT_TIMEOUT);
      TEST_CHECK(rctx.reg_res.code == OS_OK);
      TEST_CHECK(dev.lock_ready && os_typed_dev_is_ready_acq(&dev.slot_state));
    }

    /* 32 rounds of post-reset re-register (NO memset) racing concurrent open */
    for (round = 0u; round < 32u; round++)
      {
        volatile int go = 0;
        volatile int reg_done = 0;
        t12_msess_rereg_ctx rctx;
        t12_msess_open_ctx octx;
        test_thread_t rth;
        test_thread_t oth;
        os_typed_msess_node *n;

        os_typed_msess_family_reset(&reg);
        TEST_CHECK(dev.lock_ready && !os_typed_dev_is_ready_acq(&dev.slot_state) && !dev.registered);

        n = (os_typed_msess_node *)os_typed_zalloc(sizeof(*n));
        TEST_CHECK(n != NULL);
        memset(&rctx, 0, sizeof(rctx));
        memset(&octx, 0, sizeof(octx));
        rctx.reg = &reg;
        rctx.dev = &dev;
        rctx.go = &go;
        rctx.reg_done = &reg_done;
        octx.reg = &reg;
        octx.dev = &dev;
        octx.go = &go;
        octx.reg_done = &reg_done;
        octx.node = n;

        TEST_CHECK(test_thread_start(&rth, t12_msess_rereg_worker, &rctx));
        TEST_CHECK(test_thread_start(&oth, t12_msess_open_worker, &octx));
        __atomic_store_n(&go, 1, __ATOMIC_RELEASE);

        TEST_CHECK(test_thread_join(rth));
        TEST_CHECK(test_thread_join(oth));
        TEST_CHECK(rctx.reg_res.code == OS_OK);
        TEST_CHECK(dev.lock_ready && os_typed_dev_is_ready_acq(&dev.slot_state));
        TEST_CHECK(octx.open_res.code == OS_OK ||
                   octx.open_res.code == OS_UNAVAILABLE);

        if (octx.open_res.code == OS_OK)
          {
            concurrent_open_hits++;
            TEST_CHECK(os_typed_msess_close(&reg, octx.handle,
                                            OS_DEADLINE_MS(2000),
                                            OS_DOMAIN_RTC).code == OS_OK);
          }
        else
          {
            uint32_t h_post = 0u;
            memset(n, 0, sizeof(*n));
            TEST_CHECK(os_typed_msess_open(&reg, &dev, n,
                                           &h_post).code == OS_OK);
            TEST_CHECK(os_typed_msess_close(&reg, h_post,
                                            OS_DEADLINE_MS(2000),
                                            OS_DOMAIN_RTC).code == OS_OK);
          }
      }

    TEST_CHECK(concurrent_open_hits > 0u);
    os_typed_msess_family_reset(&reg);
    TEST_CHECK(dev.lock_ready && !os_typed_dev_is_ready_acq(&dev.slot_state));
  }

  return 0;
}

typedef struct t13_ctrl_dev
{
  os_typed_dev_sync sync;
  os_typed_pi_lock  ctrl_lock;
  bool              return_null_lock;
} t13_ctrl_dev;

static os_result t13_ctrl_init(os_typed_dev_sync *sync, os_typed_cb_ctx *ctx)
{
  t13_ctrl_dev *d = OS_CONTAINER_OF(sync, t13_ctrl_dev, sync);
  (void)ctx;
  return os_typed_pi_lock_init(&d->ctrl_lock);
}

static os_typed_pi_lock *t13_get_ctrl_lock(os_typed_dev_sync *sync)
{
  t13_ctrl_dev *d = OS_CONTAINER_OF(sync, t13_ctrl_dev, sync);
  return d->return_null_lock ? NULL : &d->ctrl_lock;
}

static const os_typed_reg_ops g_t13_ctrl_ops =
{
  t13_ctrl_init, NULL, NULL, t_v2_noop_reg_apply
};

static os_typed_registry *g_t13_post_reg;
static bool g_t13_post_saw_resetting;

static void t13_post_pass2(void)
{
  g_t13_post_saw_resetting = (g_t13_post_reg != NULL &&
                              g_t13_post_reg->resetting);
}

static uint32_t g_t13_sb_last_close_cnt;

static void t13_sb_last_close(os_typed_shared_bus *bus)
{
  (void)bus;
  g_t13_sb_last_close_cnt++;
}

static const os_typed_shared_bus_ops g_t13_sb_ops =
{
  .on_last_close = t13_sb_last_close
};

typedef struct t13_thread_ctx
{
  os_typed_thread_task task;
  mutex_t             *mtx;
  bool                 peer_saw_locked;
  bool                 peer_saw_hold;
  uintptr_t            peer_tid;
} t13_thread_ctx;

static void t13_thread_run(os_typed_thread_task *self)
{
  t13_thread_ctx *ctx = OS_CONTAINER_OF(self, t13_thread_ctx, task);
  ctx->peer_tid = os_typed_thread_self();
  ctx->peer_saw_locked = nxmutex_is_locked(ctx->mtx);
  ctx->peer_saw_hold = nxmutex_is_hold(ctx->mtx);
}

static uint32_t g_t13_wdog_hits;
static struct wdog_s *g_t13_rearm_wd;

static void t13_wdog_cb(wdparm_t arg)
{
  g_t13_wdog_hits += (uint32_t)arg;
  if (g_t13_rearm_wd != NULL)
    {
      struct wdog_s *w = g_t13_rearm_wd;
      g_t13_rearm_wd = NULL;
      (void)wd_start(w, 5, t13_wdog_cb, 10u);
    }
}

static os_result t13_fail_core_oom_reg_init(os_typed_dev_sync *sync,
                                            os_typed_cb_ctx *ctx)
{
  (void)sync;
  (void)ctx;
  return os_core_res(OS_NO_MEMORY);
}

static os_result t13_fail_spi_err_reg_init(os_typed_dev_sync *sync,
                                           os_typed_cb_ctx *ctx)
{
  (void)sync;
  (void)ctx;
  return os_typed_res(OS_IO_ERROR, OS_DOMAIN_SPI, 0u, 0x12u);
}

static const os_typed_reg_ops g_t13_fail_core_oom_reg_ops =
{
  t13_fail_core_oom_reg_init, NULL, NULL, t_v2_noop_reg_apply
};

static const os_typed_reg_ops g_t13_fail_spi_err_reg_ops =
{
  t13_fail_spi_err_reg_init, NULL, NULL, t_v2_noop_reg_apply
};

static os_result t13_fail_core_oom_msess_init(os_typed_msess_dev *dev,
                                              os_typed_cb_ctx *ctx)
{
  (void)dev;
  (void)ctx;
  return os_core_res(OS_NO_MEMORY);
}

static os_result t13_fail_spi_err_msess_init(os_typed_msess_dev *dev,
                                             os_typed_cb_ctx *ctx)
{
  (void)dev;
  (void)ctx;
  return os_typed_res(OS_IO_ERROR, OS_DOMAIN_SPI, 0u, 0x34u);
}

static os_result t13_noop_msess_apply(os_typed_msess_dev *dev,
                                      os_typed_cb_ctx *ctx,
                                      bool is_update)
{
  (void)dev;
  (void)ctx;
  (void)is_update;
  return OS_RESULT_OK;
}

static const os_typed_msess_ops g_t13_noop_sess_ops =
{
  0
};

static const os_typed_msess_reg_ops g_t13_fail_core_oom_msess_ops =
{
  t13_fail_core_oom_msess_init, NULL, NULL, t13_noop_msess_apply
};

static const os_typed_msess_reg_ops g_t13_fail_spi_err_msess_ops =
{
  t13_fail_spi_err_msess_init, NULL, NULL, t13_noop_msess_apply
};

static int test_t13_v3_rt08_rt09_regressions(void)
{
  /* (a) RT-08: watcher priv_owner cross-list add rejection while pinned */
  {
    spinlock_t lock = SP_UNLOCKED;
    os_typed_watcher_list la;
    os_typed_watcher_list lb;
    os_typed_watcher_node node;
    os_typed_watcher_node *batch[1];
    irqstate_t flags;

    spin_lock_init(&lock);
    memset(&node, 0, sizeof(node));
    os_typed_watcher_list_init(&la);
    os_typed_watcher_list_init(&lb);

    flags = spin_lock_irqsave(&lock);
    TEST_CHECK(os_typed_watcher_list_add_locked(&la, &node, 1u,
                                                OS_DOMAIN_CORE).code == OS_OK);
    TEST_CHECK(os_typed_watcher_list_add_locked(&la, &node, 1u,
                                                OS_DOMAIN_CORE).code ==
               OS_ALREADY_EXISTS);
    TEST_CHECK(os_typed_watcher_list_add_locked(&lb, &node, 1u,
                                                OS_DOMAIN_CORE).code ==
               OS_BUSY);
    TEST_CHECK(os_typed_watcher_list_pin_locked(&la, &node));
    batch[0] = &node;
    TEST_CHECK(os_typed_watcher_list_detach_locked(&la, &node));
    TEST_CHECK(node.priv_owner == (uintptr_t)&la);
    TEST_CHECK(os_typed_watcher_list_add_locked(&lb, &node, 1u,
                                                OS_DOMAIN_CORE).code == OS_BUSY);
    TEST_CHECK(!os_typed_watcher_list_pin_locked(&lb, &node));
    os_typed_watcher_list_detach_and_drain_locked(&lb, &node, &lock, &flags);
    os_typed_watcher_list_unpin_batch_unlock(&la, batch, 1u, &lock, flags);
    TEST_CHECK(node.priv_owner == 0u);

    flags = spin_lock_irqsave(&lock);
    TEST_CHECK(os_typed_watcher_list_add_locked(&lb, &node, 1u,
                                                OS_DOMAIN_CORE).code == OS_OK);
    TEST_CHECK(os_typed_watcher_list_detach_locked(&lb, &node));
    TEST_CHECK(node.priv_owner == 0u);
    spin_unlock_irqrestore(&lock, flags);
    os_typed_watcher_list_destroy(&la);
    os_typed_watcher_list_destroy(&lb);
  }

  /* (b) RT-09: os_typed_reg_enter_ctrl_op + post_pass2_unlocked hook */
  {
    os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
    t13_ctrl_dev d;
    uint32_t h = 0u;
    uint32_t seq = 99u;
    os_typed_dev_sync *out = &d.sync;

    memset(&d, 0, sizeof(d));
    TEST_CHECK(os_typed_reg_register_or_update(&reg, &d.sync, OS_DOMAIN_PWM,
                                               &g_t13_ctrl_ops, NULL).code ==
               OS_OK);
    TEST_CHECK(os_typed_reg_open_immediate(&reg, &d.sync, OS_DOMAIN_PWM,
                                           &h).code == OS_OK);

    TEST_CHECK(os_typed_reg_enter_ctrl_op(NULL, h, OS_DOMAIN_PWM,
                                          t13_get_ctrl_lock,
                                          OS_DEADLINE_IMMEDIATE,
                                          &seq, &out).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(seq == 0u && out == NULL);

    d.return_null_lock = true;
    TEST_CHECK(os_typed_reg_enter_ctrl_op(&reg, h, OS_DOMAIN_PWM,
                                          t13_get_ctrl_lock,
                                          OS_DEADLINE_IMMEDIATE,
                                          &seq, &out).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(d.sync.session.active_ops == 0u && out == NULL);

    d.return_null_lock = false;
    TEST_CHECK(os_typed_reg_enter_ctrl_op(&reg, h, OS_DOMAIN_PWM,
                                          t13_get_ctrl_lock,
                                          OS_DEADLINE_IMMEDIATE,
                                          &seq, &out).code == OS_OK);
    TEST_CHECK(out == &d.sync && d.sync.session.active_ops == 1u);
    TEST_CHECK(os_typed_reg_enter_ctrl_op(&reg, h, OS_DOMAIN_PWM,
                                          t13_get_ctrl_lock,
                                          OS_DEADLINE_IMMEDIATE,
                                          NULL, &out).code == OS_BUSY);
    TEST_CHECK(d.sync.session.active_ops == 1u);
    os_typed_pi_lock_release(&d.ctrl_lock);
    os_typed_session_release_op(&d.sync.session);

    g_t13_post_reg = &reg;
    g_t13_post_saw_resetting = false;
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, t13_post_pass2);
    TEST_CHECK(g_t13_post_saw_resetting && !reg.resetting);
    os_typed_pi_lock_destroy(&d.ctrl_lock);
    os_typed_session_destroy(&d.sync.session);
  }

  /* (c) RT-09 / C-Q1: core hw_quarantined (both os_typed_msess_dev & os_typed_dev_sync) */
  {
    os_typed_msess_registry reg = OS_TYPED_MSESS_REGISTRY_INIT;
    os_typed_shared_bus bus;
    os_typed_msess_node *n;
    uint32_t h = 0u;

    memset(&bus, 0, sizeof(bus));
    g_t13_sb_last_close_cnt = 0u;
    TEST_CHECK(os_typed_shared_bus_register_or_update(
                 &reg, &bus, &g_t13_sb_ops, 2u, OS_DOMAIN_SPI,
                 &g_t_v2_noop_msess_ops, NULL).code == OS_OK);

    os_typed_msess_set_quarantined(&bus.gate_dev.msess, true);
    n = (os_typed_msess_node *)os_typed_zalloc(sizeof(*n));
    TEST_CHECK(n != NULL);
    TEST_CHECK(os_typed_msess_open(&reg, &bus.gate_dev.msess, n,
                                   &h).code == OS_BUSY);
    os_typed_free(n);
    TEST_CHECK(os_typed_shared_bus_register_or_update(
                 &reg, &bus, &g_t13_sb_ops, 2u, OS_DOMAIN_SPI,
                 &g_t_v2_noop_msess_ops, NULL).code == OS_BUSY);

    os_typed_msess_family_reset(&reg);
    TEST_CHECK(g_t13_sb_last_close_cnt == 1u);
    TEST_CHECK(os_typed_msess_is_quarantined(&bus.gate_dev.msess));

    TEST_CHECK(os_typed_shared_bus_register_or_update(
                 &reg, &bus, &g_t13_sb_ops, 2u, OS_DOMAIN_SPI,
                 &g_t_v2_noop_msess_ops, NULL).code == OS_BUSY);
    TEST_CHECK(!os_typed_dev_is_ready_acq(&bus.gate_dev.msess.slot_state));

    os_typed_msess_set_quarantined(&bus.gate_dev.msess, false);
    TEST_CHECK(os_typed_shared_bus_register_or_update(
                 &reg, &bus, &g_t13_sb_ops, 2u, OS_DOMAIN_SPI,
                 &g_t_v2_noop_msess_ops, NULL).code == OS_OK);
    os_typed_msess_family_reset(&reg);
  }

  /* (c2) C-Q1: single-session os_typed_dev_sync sticky hw_quarantined */
  {
    os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
    t13_ctrl_dev d;
    uint32_t h = 0u;

    memset(&d, 0, sizeof(d));
    TEST_CHECK(os_typed_reg_register_or_update(
                 &reg, &d.sync, OS_DOMAIN_PWM,
                 &g_t13_ctrl_ops, NULL).code == OS_OK);

    os_typed_sync_set_quarantined(&d.sync, true);
    TEST_CHECK(os_typed_sync_is_quarantined(&d.sync));
    TEST_CHECK(os_typed_reg_register_or_update(
                 &reg, &d.sync, OS_DOMAIN_PWM,
                 &g_t13_ctrl_ops, NULL).code == OS_BUSY);
    TEST_CHECK(os_typed_reg_open_immediate(
                 &reg, &d.sync, OS_DOMAIN_PWM, &h).code == OS_BUSY);

    os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
    os_typed_pi_lock_destroy(&d.ctrl_lock);
    os_typed_session_destroy(&d.sync.session);
    TEST_CHECK(os_typed_sync_is_quarantined(&d.sync));
    TEST_CHECK(os_typed_reg_register_or_update(
                 &reg, &d.sync, OS_DOMAIN_PWM,
                 &g_t13_ctrl_ops, NULL).code == OS_BUSY);

    os_typed_sync_set_quarantined(&d.sync, false);
    TEST_CHECK(os_typed_reg_register_or_update(
                 &reg, &d.sync, OS_DOMAIN_PWM,
                 &g_t13_ctrl_ops, NULL).code == OS_OK);
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, NULL, NULL);
    os_typed_pi_lock_destroy(&d.ctrl_lock);
    os_typed_session_destroy(&d.sync.session);
  }

  /* (d) Host runtime: nxmutex_is_hold, os_typed_thread_*, wdog */
  {
    mutex_t zero_m;
    mutex_t m;
    os_typed_thread th;
    t13_thread_ctx tctx;
    struct wdog_s wd;

    memset(&zero_m, 0, sizeof(zero_m));
    TEST_CHECK(!nxmutex_is_hold(NULL));
    TEST_CHECK(!nxmutex_is_hold(&zero_m));
    TEST_CHECK(nxmutex_init(&m) == 0);
    TEST_CHECK(!nxmutex_is_hold(&m));
    TEST_CHECK(nxmutex_lock(&m) == 0);
    TEST_CHECK(nxmutex_is_hold(&m));

    memset(&tctx, 0, sizeof(tctx));
    tctx.task.run = t13_thread_run;
    tctx.mtx = &m;
    TEST_CHECK(!os_typed_thread_priority_valid(0));
    TEST_CHECK(!os_typed_thread_priority_valid(-1));
    TEST_CHECK(!os_typed_thread_priority_valid(256));
    TEST_CHECK(os_typed_thread_priority_valid(1));
    TEST_CHECK(os_typed_thread_priority_valid(100));
    TEST_CHECK(os_typed_thread_priority_valid(255));
    TEST_CHECK(!os_typed_thread_spawn(&th, "t13", 0, 0u, &tctx.task));
    TEST_CHECK(os_typed_thread_spawn(&th, "t13", 100, 0u, &tctx.task));
    os_typed_thread_join(&th);
    TEST_CHECK(tctx.peer_tid != 0u && tctx.peer_tid != os_typed_thread_self());
    TEST_CHECK(tctx.peer_saw_locked && !tctx.peer_saw_hold);
    TEST_CHECK(nxmutex_unlock(&m) == 0);
    TEST_CHECK(!nxmutex_is_hold(&m));
    TEST_CHECK(nxmutex_destroy(&m) == 0);

    memset(&wd, 0, sizeof(wd));
    g_t13_wdog_hits = 0u;
    g_t13_rearm_wd = &wd;
    TEST_CHECK(wd_start(&wd, 10, t13_wdog_cb, 3u) == 0);
    host_wdog_advance_ticks(9u);
    TEST_CHECK(g_t13_wdog_hits == 0u);
    host_wdog_advance_ticks(1u);
    TEST_CHECK(g_t13_wdog_hits == 3u);
    host_wdog_advance_ticks(5u);
    TEST_CHECK(g_t13_wdog_hits == 13u);
    TEST_CHECK(wd_start(&wd, 4, t13_wdog_cb, 99u) == 0);
    TEST_CHECK(wd_cancel(&wd) == 0);
    host_wdog_advance_ticks(10u);
    TEST_CHECK(g_t13_wdog_hits == 13u);
  }

  /* (e) [D1 F1] init_inplace OS_DOMAIN_CORE error stamped with family domain */
  {
    os_typed_registry reg = OS_TYPED_REGISTRY_INIT;
    os_typed_dev_sync sync;
    os_typed_msess_registry mreg = OS_TYPED_MSESS_REGISTRY_INIT;
    os_typed_msess_dev mdev;
    os_result res;

    memset(&sync, 0, sizeof(sync));
    res = os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_TIMER,
                                          &g_t13_fail_core_oom_reg_ops, NULL);
    TEST_CHECK(res.code == OS_NO_MEMORY && res.domain == OS_DOMAIN_TIMER);
    TEST_CHECK(!os_typed_dev_is_ready_acq(&sync.slot_state));

    res = os_typed_reg_register_or_update(&reg, &sync, OS_DOMAIN_TIMER,
                                          &g_t13_fail_spi_err_reg_ops, NULL);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
               res.detail == 0x12u);

    memset(&mdev, 0, sizeof(mdev));
    res = os_typed_msess_register_or_update(&mreg, &mdev,
                                            &g_t13_noop_sess_ops, 2u,
                                            OS_DOMAIN_RTC,
                                            &g_t13_fail_core_oom_msess_ops,
                                            NULL);
    TEST_CHECK(res.code == OS_NO_MEMORY && res.domain == OS_DOMAIN_RTC);
    TEST_CHECK(!os_typed_dev_is_ready_acq(&mdev.slot_state));

    res = os_typed_msess_register_or_update(&mreg, &mdev,
                                            &g_t13_noop_sess_ops, 2u,
                                            OS_DOMAIN_RTC,
                                            &g_t13_fail_spi_err_msess_ops,
                                            NULL);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
               res.detail == 0x34u);
  }

  return 0;
}

int main(void)
{
  TEST_CHECK(test_t1_wait_queue() == 0);
  printf("  PASS T1: wait_queue S0-S3, spurious OS_OK, delayed post, TLS cancel/OOM\n");
  TEST_CHECK(test_t2_drain_ref() == 0);
  printf("  PASS T2: drain_ref 8-fn API, UINT32_MAX, ISR, 4-waiter, zero heap-UAF\n");
  TEST_CHECK(test_t3_session_fsm() == 0);
  printf("  PASS T3: session 4-state FSM, OPENING->NOT_FOUND, cancel_close tag=1, reregister\n");
  TEST_CHECK(test_t4_registry_and_reset() == 0);
  printf("  PASS T4: reg_* & reset_two_pass, teardown drain, splice, Pass 2 reg_add BUSY\n");
  TEST_CHECK(test_t5_listener_and_watcher() == 0);
  printf("  PASS T5: listener_slot self-pin/-ECANCELED/OOM + watcher_list P3 fixes\n");
  TEST_CHECK(test_t6_fifo_gate() == 0);
  printf("  PASS T6: fifo_gate FIFO, post_grant rollback, deadline==0, head/tail unlink\n");
  TEST_CHECK(test_t7_multi_session() == 0);
  printf("  PASS T7: multi_session growth/reclaim, dual Heap-UAF, post_count 1:1, 65535\n");
  TEST_CHECK(test_t8_shared_bus() == 0);
  printf("  PASS T8: shared_bus open-vs-reset, begin_step, begin_poll, xfer_done\n");
  TEST_CHECK(test_t9_validate_cpu_span() == 0);
  printf("  PASS T9: os_typed_validate_cpu_span_in_windows (!CONFIG_OS_DMA boundaries)\n");
  TEST_CHECK(test_t10_misc_helpers() == 0);
  printf("  PASS T10: next_pow2, mutex_lock_force, bad_thread_ctx, resolve_*_checked\n");
  TEST_CHECK(test_t11_waitset_refactor() == 0);
  printf("  PASS T11: waitset refactored waiter, abort, TLS -ECANCELED\n");
  TEST_CHECK(test_t12_gate_b_helpers_and_p3() == 0);
  printf("  PASS T12: Gate B helpers + GB-CORE-P3-1 / GB-CORE-P3-2 regressions\n");
  TEST_CHECK(test_t13_v3_rt08_rt09_regressions() == 0);
  printf("  PASS T13: v3 RT-08/RT-09 watcher priv_owner, ctrl_op, shared_bus quarantine, host runtime\n");
  printf("ALL CORE PRIMITIVES V2 TESTS (T1-T13) PASSED.\n");
  return 0;
}
