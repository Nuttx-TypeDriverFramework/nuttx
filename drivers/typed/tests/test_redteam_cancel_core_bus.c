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

#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>
#include <drivers/typed/usb/usb_internal.h>
#include <drivers/typed/usb/usb_msc_internal.h>
#include <host_fault_inject.h>
#include <nuttx/fs/fs.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/backend/i2c.h>
#include <nuttx/typed/backend/i2c_storage.h>
#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/backend/sdmmc.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/spi_storage.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/backend/usb_bulk_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/backend/usb_msc_storage.h>
#include <nuttx/typed/backend/usb_net_storage.h>
#include <nuttx/typed/backend/usb_serial_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>
#include <nuttx/typed/usb_bulk.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_msc.h>
#include <nuttx/typed/usb_net.h>
#include <nuttx/typed/usb_serial.h>
#include <nuttx/typed/usb_spec.h>

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static os_result rt_reg_noop_apply(os_typed_dev_sync *sync,
                                   os_typed_cb_ctx *ctx,
                                   bool is_rereg)
{
  (void)sync;
  (void)ctx;
  (void)is_rereg;
  return OS_RESULT_OK;
}

static void rt_reg_pass2_destroy_session(os_typed_dev_sync *sync)
{
  os_typed_session_destroy(&sync->session);
}

static const os_typed_reg_ops g_rt_reg_noop_ops =
{
  NULL, NULL, NULL, rt_reg_noop_apply
};

static inline os_result rt_reg_init_slot(os_typed_registry *reg,
                                         os_typed_dev_sync *sync,
                                         uint16_t slot)
{
  memset(reg, 0, sizeof(*reg));
  spin_lock_init(&reg->lock);
  memset(sync, 0, sizeof(*sync));
  reg->next_slot = (uint16_t)(slot > 0u ? slot - 1u : 0u);
  return os_typed_reg_register_or_update(reg, sync, OS_DOMAIN_CORE,
                                         &g_rt_reg_noop_ops, NULL);
}

static inline bool rt_sess_has_handle_locked(const os_typed_session *s)
{
  return s != NULL &&
         (s->_state == OS_TYPED_SESS_OPEN ||
          s->_state == OS_TYPED_SESS_CLOSING);
}

static inline bool rt_sess_in_transition_locked(const os_typed_session *s)
{
  return s != NULL &&
         (s->_state == OS_TYPED_SESS_OPENING ||
          s->_state == OS_TYPED_SESS_CLOSING);
}

static inline uint32_t rt_usb_cur_ep_gen(const os_usb_dev_port *port,
                                         uint8_t ep_addr)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  uint32_t gen = 0u;
  if (port != NULL && ep_num > 0u && ep_num < OS_USB_DEV_MAX_ENDPOINTS)
    {
      const os_usb_ep_slot *slot = os_usb_ep_is_in(ep_addr)
                                     ? &port->ep_in[ep_num]
                                     : &port->ep_out[ep_num];
      gen = __atomic_load_n(&slot->open_gen, __ATOMIC_ACQUIRE);
    }
  return gen != 0u ? gen : 1u;
}

static inline os_result rt_usb_ep_open(os_usb_dev_port *port,
                                       os_usb_function *owner,
                                       uint8_t ep_addr,
                                       os_usb_ep_type type,
                                       uint16_t mps)
{
  uint32_t gen = 0u;
  return os_usb_dev_ep_open(port, owner, ep_addr, type, mps, &gen);
}

static inline void rt_usb_ep_close(os_usb_dev_port *port, uint8_t ep_addr)
{
  os_usb_dev_ep_close(port, ep_addr, rt_usb_cur_ep_gen(port, ep_addr));
}

static inline os_result rt_usb_ep_tx(os_usb_dev_port *port,
                                     uint8_t ep_in,
                                     const uint8_t *buf,
                                     uint32_t len)
{
  return os_usb_dev_ep_tx(port, ep_in, rt_usb_cur_ep_gen(port, ep_in),
                          buf, len);
}

static inline os_result rt_usb_ep_rx(os_usb_dev_port *port,
                                     uint8_t ep_out,
                                     uint8_t *buf,
                                     uint32_t max_len)
{
  return os_usb_dev_ep_rx(port, ep_out, rt_usb_cur_ep_gen(port, ep_out),
                          buf, max_len);
}

static inline os_result rt_usb_ep_stall(os_usb_dev_port *port,
                                        uint8_t ep_addr,
                                        bool stall)
{
  return os_usb_dev_ep_stall(port, ep_addr, rt_usb_cur_ep_gen(port, ep_addr),
                             stall);
}

static inline void rt_usb_ep_abort(os_usb_dev_port *port, uint8_t ep_addr)
{
  os_usb_dev_ep_abort(port, ep_addr, rt_usb_cur_ep_gen(port, ep_addr));
}

static inline void rt_usb_send_std(os_usb_dev_port *port,
                                   uint8_t *setup_dma_buf,
                                   uint8_t b_req,
                                   uint16_t w_val)
{
  uint8_t pkt[8] =
  {
    0x00u, b_req, (uint8_t)(w_val & 0xFFu), (uint8_t)(w_val >> 8),
    0x00u, 0x00u, 0x00u, 0x00u
  };
  if (port->use_dma && setup_dma_buf != NULL)
    {
      memcpy(setup_dma_buf, pkt, 8u);
      os_usb_udc_on_setup_dma(port, port->setup_dma_addr);
    }
  else
    {
      os_usb_udc_on_setup(port, pkt);
    }
  os_usb_udc_on_ep_in_done(port, 0x80u, 0u);
}

static inline void rt_usb_enter_address(os_usb_dev_port *port,
                                        uint8_t *setup_dma_buf)
{
  if (usb_dev_state_load_acq(port) < OS_USB_STATE_DEFAULT)
    {
      os_usb_udc_on_reset(port, OS_USB_SPEED_FULL);
    }
  if (usb_dev_state_load_acq(port) == OS_USB_STATE_DEFAULT)
    {
      rt_usb_send_std(port, setup_dma_buf, OS_USB_REQ_SET_ADDRESS, 1u);
    }
}

static inline void rt_usb_enter_configured(os_usb_dev_port *port,
                                           uint8_t *setup_dma_buf)
{
  rt_usb_enter_address(port, setup_dma_buf);
  if (usb_dev_state_load_acq(port) == OS_USB_STATE_ADDRESS)
    {
      rt_usb_send_std(port, setup_dma_buf, OS_USB_REQ_SET_CONFIGURATION, 1u);
    }
}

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
 * T1-CORE-01: Core Helpers & Primitives under -ECANCELED (S1-BUG-01..03)
 * ========================================================================= */

typedef struct sem_drain_worker_ctx
{
  sem_t        *target_sem;
  volatile bool posted;
} sem_drain_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL sem_drain_poster(void *arg)
{
  sem_drain_worker_ctx *ctx = (sem_drain_worker_ctx *)arg;
  test_sleep_ms(3u);
  __atomic_store_n(&ctx->posted, true, __ATOMIC_RELEASE);
  (void)nxsem_post(ctx->target_sem);
  return TEST_THREAD_RET_ZERO;
}

static int test_core_sem_drain_guaranteed_post_cancel(void)
{
  sem_t stack_sem;
  sem_drain_worker_ctx ctx;
  test_thread_t th;
  uint32_t hits;

  TEST_CHECK(nxsem_init(&stack_sem, 0, 0) == 0);
  ctx.target_sem = &stack_sem;
  ctx.posted = false;

  TEST_CHECK(test_thread_start(&th, sem_drain_poster, &ctx));

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  os_typed_sem_drain_guaranteed_post(&stack_sem);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&ctx.posted, __ATOMIC_ACQUIRE));
  TEST_CHECK(nxsem_destroy(&stack_sem) == 0);
  TEST_CHECK(test_thread_join(th));
  return 0;
}

typedef struct sess_force_ctx
{
  os_typed_session *session;
  uint32_t          handle;
  sem_t             entered_sem;
  volatile bool     releasing;
} sess_force_ctx;

static test_thread_ret_t TEST_THREAD_CALL sess_force_worker(void *arg)
{
  sess_force_ctx *ctx = (sess_force_ctx *)arg;
  os_result res = os_typed_session_acquire_op(ctx->session,
                                              ctx->handle,
                                              OS_DOMAIN_CORE,
                                              false,
                                              NULL);
  (void)nxsem_post(&ctx->entered_sem);
  if (res.code == OS_OK)
    {
      test_sleep_ms(4u);
      __atomic_store_n(&ctx->releasing, true, __ATOMIC_RELEASE);
      os_typed_session_release_op(ctx->session);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_core_session_wait_quiesce_force_cancel(void)
{
  os_typed_registry reg;
  os_typed_dev_sync sync;
  os_typed_session *sp = &sync.session;
  sess_force_ctx ctx;
  test_thread_t th;
  uint32_t h = 0u;
  uint32_t hits;

  TEST_CHECK(rt_reg_init_slot(&reg, &sync, 1u).code == OS_OK);
  TEST_CHECK(os_typed_reg_open_immediate(&reg, &sync, OS_DOMAIN_CORE, &h).code ==
             OS_OK);

  memset(&ctx, 0, sizeof(ctx));
  ctx.session = sp;
  ctx.handle = h;
  TEST_CHECK(nxsem_init(&ctx.entered_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, sess_force_worker, &ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&ctx.entered_sem) == 0);

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  os_typed_session_wait_quiesce_force(sp);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&ctx.releasing, __ATOMIC_ACQUIRE));
  TEST_CHECK(sp->active_ops == 0u);

  os_typed_session_finish_close(sp);
  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&ctx.entered_sem);
  os_typed_reg_reset_two_pass(&reg, NULL, NULL, rt_reg_pass2_destroy_session, NULL);
  return 0;
}

typedef struct pi_force_ctx
{
  os_typed_pi_lock *lock;
  sem_t             held_sem;
  volatile bool     released;
} pi_force_ctx;

static test_thread_ret_t TEST_THREAD_CALL pi_force_worker(void *arg)
{
  pi_force_ctx *ctx = (pi_force_ctx *)arg;
  if (os_typed_pi_lock_acquire(ctx->lock, OS_DEADLINE_INFINITE,
                               OS_DOMAIN_CORE).code == OS_OK)
    {
      (void)nxsem_post(&ctx->held_sem);
      test_sleep_ms(4u);
      __atomic_store_n(&ctx->released, true, __ATOMIC_RELEASE);
      os_typed_pi_lock_release(ctx->lock);
    }
  else
    {
      (void)nxsem_post(&ctx->held_sem);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_core_pi_lock_acquire_force_cancel(void)
{
  os_typed_pi_lock lock;
  pi_force_ctx ctx;
  test_thread_t th;
  uint32_t hits;

  TEST_CHECK(os_typed_pi_lock_init(&lock).code == OS_OK);
  memset(&ctx, 0, sizeof(ctx));
  ctx.lock = &lock;
  TEST_CHECK(nxsem_init(&ctx.held_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, pi_force_worker, &ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&ctx.held_sem) == 0);

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  os_typed_pi_lock_acquire_force(&lock);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&ctx.released, __ATOMIC_ACQUIRE));
  TEST_CHECK(os_typed_pi_lock_acquire(&lock, OS_DEADLINE_IMMEDIATE,
                                      OS_DOMAIN_CORE).code == OS_BUSY);
  os_typed_pi_lock_release(&lock);

  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&ctx.held_sem);
  os_typed_pi_lock_destroy(&lock);
  return 0;
}

typedef struct rt_listener_obj
{
  uint32_t magic;
} rt_listener_obj;

typedef struct rt_listener_env
{
  os_typed_registry      reg;
  os_typed_dev_sync      sync;
  os_typed_listener_slot slot;
  uint32_t               handle;
  rt_listener_obj       *listener;
} rt_listener_env;

typedef struct rt_listener_cb_arg
{
  os_typed_cb_ctx  base;
  rt_listener_obj *new_listener;
  sem_t           *hold_entered;
  sem_t           *hold_release;
} rt_listener_cb_arg;

static os_typed_listener_slot *rt_env_get_slot(os_typed_dev_sync *sync)
{
  rt_listener_env *env = OS_CONTAINER_OF(sync, rt_listener_env, sync);
  return &env->slot;
}

static void rt_env_detach_locked(os_typed_dev_sync *sync)
{
  rt_listener_env *env = OS_CONTAINER_OF(sync, rt_listener_env, sync);
  env->listener = NULL;
}

static void rt_env_install_locked(os_typed_dev_sync *sync,
                                  os_typed_cb_ctx *ctx)
{
  rt_listener_env *env = OS_CONTAINER_OF(sync, rt_listener_env, sync);
  rt_listener_cb_arg *arg = OS_CONTAINER_OF(ctx, rt_listener_cb_arg, base);
  env->listener = arg->new_listener;
}

static os_result rt_env_post_change_unlocked(os_typed_dev_sync *sync,
                                             os_typed_cb_ctx *ctx)
{
  rt_listener_cb_arg *arg = OS_CONTAINER_OF(ctx, rt_listener_cb_arg, base);
  (void)sync;
  if (arg->hold_entered != NULL)
    {
      sem_t *ent = arg->hold_entered;
      sem_t *rel = arg->hold_release;
      arg->hold_entered = NULL;
      arg->hold_release = NULL;
      (void)nxsem_post(ent);
      (void)nxsem_wait_uninterruptible(rel);
    }
  return OS_RESULT_OK;
}

static const os_typed_listener_update_ops g_rt_listener_ops =
{
  .get_slot             = rt_env_get_slot,
  .check_locked         = NULL,
  .detach_locked        = rt_env_detach_locked,
  .install_locked       = rt_env_install_locked,
  .post_change_unlocked = rt_env_post_change_unlocked
};

static void rt_env_pass2_destroy(os_typed_dev_sync *sync)
{
  rt_listener_env *env = OS_CONTAINER_OF(sync, rt_listener_env, sync);
  os_typed_reg_reset_pass2_destroy_listener(sync, &env->slot);
}

typedef struct rt_holder_ctx
{
  rt_listener_env    *env;
  rt_listener_cb_arg  arg;
  os_result           res;
} rt_holder_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_listener_holder_worker(void *p)
{
  rt_holder_ctx *ctx = (rt_holder_ctx *)p;
  ctx->res = os_typed_reg_set_listener(&ctx->env->reg, ctx->env->handle,
                                       OS_DOMAIN_CORE, 0u, 1u, false,
                                       &g_rt_listener_ops, &ctx->arg.base);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_updater_ctx
{
  rt_listener_env *env;
  sem_t            ready_sem;
  uint32_t         hits;
  bool             ok;
} rt_updater_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_listener_updater_worker(void *arg)
{
  rt_updater_ctx *ctx = (rt_updater_ctx *)arg;
  rt_listener_cb_arg larg;

  memset(&larg, 0, sizeof(larg));
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  (void)nxsem_post(&ctx->ready_sem);

  if (os_typed_reg_set_listener(&ctx->env->reg, ctx->env->handle,
                                OS_DOMAIN_CORE, 0u, 1u, false,
                                &g_rt_listener_ops, &larg.base).code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&ctx->env->sync.session.lock);
      ctx->ok = os_typed_wq_empty_locked(&ctx->env->slot.update_waiters);
      spin_unlock_irqrestore(&ctx->env->sync.session.lock, flags);
    }

  ctx->hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_cb_ctx
{
  rt_listener_env *env;
  sem_t            in_cb_sem;
  uint32_t         observed_magic;
  volatile bool    done;
} rt_cb_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_listener_cb_worker(void *arg)
{
  rt_cb_ctx *ctx = (rt_cb_ctx *)arg;
  rt_listener_obj *cb = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&ctx->env->sync.session.lock);
  if (ctx->env->listener != NULL &&
      os_typed_session_try_enter_listener_locked(&ctx->env->sync.session,
                                                 &ctx->env->slot))
    {
      cb = ctx->env->listener;
    }
  spin_unlock_irqrestore(&ctx->env->sync.session.lock, flags);

  (void)nxsem_post(&ctx->in_cb_sem);

  if (cb != NULL)
    {
      test_sleep_ms(4u);
      ctx->observed_magic = cb->magic;
      __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
      os_typed_session_leave_listener(&ctx->env->sync.session,
                                      &ctx->env->slot);
    }

  return TEST_THREAD_RET_ZERO;
}

static int test_core_listener_slot_cancel(void)
{
  rt_listener_env env;
  rt_holder_ctx hctx;
  rt_updater_ctx uctx;
  rt_cb_ctx cb_ctx;
  rt_listener_cb_arg larg;
  rt_listener_obj *heap_obj;
  sem_t hold_entered;
  sem_t hold_release;
  test_thread_t hold_th;
  test_thread_t th;
  uint32_t hits;

  memset(&env, 0, sizeof(env));
  TEST_CHECK(os_typed_listener_slot_init(&env.slot).code == OS_OK);
  TEST_CHECK(rt_reg_init_slot(&env.reg, &env.sync, 1u).code == OS_OK);
  TEST_CHECK(os_typed_reg_open_immediate(&env.reg, &env.sync, OS_DOMAIN_CORE,
                                         &env.handle).code == OS_OK);

  /* S1-BUG-01: contending updater under -ECANCELED (no self-cycle / stack UAF) */
  TEST_CHECK(nxsem_init(&hold_entered, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hold_release, 0, 0) == 0);
  memset(&hctx, 0, sizeof(hctx));
  hctx.env = &env;
  hctx.arg.hold_entered = &hold_entered;
  hctx.arg.hold_release = &hold_release;
  TEST_CHECK(test_thread_start(&hold_th, rt_listener_holder_worker, &hctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&hold_entered) == 0);

  memset(&uctx, 0, sizeof(uctx));
  uctx.env = &env;
  TEST_CHECK(nxsem_init(&uctx.ready_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, rt_listener_updater_worker, &uctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&uctx.ready_sem) == 0);
  test_sleep_ms(4u);

  (void)nxsem_post(&hold_release);
  TEST_CHECK(test_thread_join(hold_th));
  TEST_CHECK(test_thread_join(th));
  (void)nxsem_destroy(&uctx.ready_sem);
  (void)nxsem_destroy(&hold_entered);
  (void)nxsem_destroy(&hold_release);
  TEST_CHECK(hctx.res.code == OS_OK);
  TEST_CHECK(uctx.ok);
  TEST_CHECK(uctx.hits > 0u);

  /* S1-BUG-02: callback drain under -ECANCELED (must not fail open -> 0 UAF) */
  heap_obj = (rt_listener_obj *)malloc(sizeof(*heap_obj));
  TEST_CHECK(heap_obj != NULL);
  heap_obj->magic = UINT32_C(0xCAFEBABE);
  memset(&larg, 0, sizeof(larg));
  larg.new_listener = heap_obj;
  TEST_CHECK(os_typed_reg_set_listener(&env.reg, env.handle, OS_DOMAIN_CORE,
                                       1u, 1u, true, &g_rt_listener_ops,
                                       &larg.base).code == OS_OK);

  memset(&cb_ctx, 0, sizeof(cb_ctx));
  cb_ctx.env = &env;
  TEST_CHECK(nxsem_init(&cb_ctx.in_cb_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, rt_listener_cb_worker, &cb_ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&cb_ctx.in_cb_sem) == 0);

  memset(&larg, 0, sizeof(larg));
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  TEST_CHECK(os_typed_reg_set_listener(&env.reg, env.handle, OS_DOMAIN_CORE,
                                       0u, 1u, false, &g_rt_listener_ops,
                                       &larg.base).code == OS_OK);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&cb_ctx.done, __ATOMIC_ACQUIRE));
  free(heap_obj); /* ASan immediately traps UAF if drain returned early */

  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(cb_ctx.observed_magic == UINT32_C(0xCAFEBABE));
  (void)nxsem_destroy(&cb_ctx.in_cb_sem);
  os_typed_reg_reset_two_pass(&env.reg, NULL, NULL, rt_env_pass2_destroy, NULL);
  return 0;
}

typedef struct rt_watcher_obj
{
  uint32_t              magic;
  os_typed_watcher_node node;
} rt_watcher_obj;

typedef struct rt_watcher_dispatch_ctx
{
  spinlock_t            *lock;
  os_typed_watcher_list *list;
  sem_t                  in_dispatch_sem;
  uint32_t               observed_magic;
  volatile bool          done;
} rt_watcher_dispatch_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_watcher_dispatch_worker(void *arg)
{
  rt_watcher_dispatch_ctx *ctx = (rt_watcher_dispatch_ctx *)arg;
  os_typed_watcher_cursor cursor;
  irqstate_t flags;
  bool has_batch;

  flags = spin_lock_irqsave(ctx->lock);
  has_batch = os_typed_watcher_cursor_begin_locked(ctx->list, &cursor, 0x1u);
  spin_unlock_irqrestore(ctx->lock, flags);

  (void)nxsem_post(&ctx->in_dispatch_sem);

  if (has_batch)
    {
      rt_watcher_obj *obj =
        OS_CONTAINER_OF(cursor.batch[0], rt_watcher_obj, node);
      test_sleep_ms(4u);
      ctx->observed_magic = obj->magic;
      __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);

      flags = spin_lock_irqsave(ctx->lock);
      os_typed_watcher_cursor_end_unlock(ctx->list, &cursor, ctx->lock, flags);
    }

  return TEST_THREAD_RET_ZERO;
}

static int test_core_watcher_list_detach_and_drain_cancel(void)
{
  spinlock_t lock = SP_UNLOCKED;
  os_typed_watcher_list list;
  rt_watcher_obj *w;
  rt_watcher_dispatch_ctx dctx;
  test_thread_t th;
  irqstate_t flags;
  uint32_t hits;
  bool detached;

  spin_lock_init(&lock);
  os_typed_watcher_list_init(&list);

  w = (rt_watcher_obj *)calloc(1u, sizeof(*w));
  TEST_CHECK(w != NULL);
  w->magic = UINT32_C(0x13572468);

  flags = spin_lock_irqsave(&lock);
  TEST_CHECK(os_typed_watcher_list_add_locked(&list, &w->node, 0x1u,
                                              OS_DOMAIN_CORE).code == OS_OK);
  spin_unlock_irqrestore(&lock, flags);

  memset(&dctx, 0, sizeof(dctx));
  dctx.lock = &lock;
  dctx.list = &list;
  TEST_CHECK(nxsem_init(&dctx.in_dispatch_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, rt_watcher_dispatch_worker, &dctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&dctx.in_dispatch_sem) == 0);

  /* S1-BUG-03: detach_and_drain under -ECANCELED must block until unpin */
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  flags = spin_lock_irqsave(&lock);
  detached = os_typed_watcher_list_detach_and_drain_locked(&list,
                                                           &w->node,
                                                           &lock,
                                                           &flags);
  spin_unlock_irqrestore(&lock, flags);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(detached);
  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&dctx.done, __ATOMIC_ACQUIRE));
  free(w); /* ASan immediately traps UAF if drain returned early */

  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(dctx.observed_magic == UINT32_C(0x13572468));
  (void)nxsem_destroy(&dctx.in_dispatch_sem);
  os_typed_watcher_list_destroy(&list);
  return 0;
}

/* =========================================================================
 * T1-UART-01: UART family_reset under -ECANCELED (S1-BUG-04)
 * ========================================================================= */

typedef struct rt_uart_hw
{
  os_uart_backend base;
  os_uart_port   *port;
  sem_t           tx_entered_sem;
  uint32_t        tx_abort_calls;
  uint32_t        rx_stop_calls;
  uint32_t        shutdown_calls;
} rt_uart_hw;

static os_result rt_uart_configure(os_uart_backend *hw,
                                   const os_uart_line *line,
                                   os_uart_line *actual)
{
  (void)hw;
  if (actual != NULL && line != NULL)
    {
      *actual = *line;
    }
  return OS_RESULT_OK;
}

static os_result rt_uart_tx_irq(os_uart_backend *hw,
                                const uint8_t *buf,
                                uint32_t len)
{
  rt_uart_hw *m = OS_CONTAINER_OF(hw, rt_uart_hw, base);
  (void)buf;
  (void)len;
  (void)nxsem_post(&m->tx_entered_sem);
  return OS_RESULT_OK;
}

static uint32_t rt_uart_tx_abort(os_uart_backend *hw)
{
  rt_uart_hw *m = OS_CONTAINER_OF(hw, rt_uart_hw, base);
  m->tx_abort_calls++;
  return 0u;
}

static os_result rt_uart_rx_start_irq(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result rt_uart_rx_stop(os_uart_backend *hw)
{
  rt_uart_hw *m = OS_CONTAINER_OF(hw, rt_uart_hw, base);
  m->rx_stop_calls++;
  return OS_RESULT_OK;
}

static os_result rt_uart_shutdown(os_uart_backend *hw)
{
  rt_uart_hw *m = OS_CONTAINER_OF(hw, rt_uart_hw, base);
  m->shutdown_calls++;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_rt_uart_ops =
{
  .configure    = rt_uart_configure,
  .tx_irq       = rt_uart_tx_irq,
  .tx_abort     = rt_uart_tx_abort,
  .rx_start_irq = rt_uart_rx_start_irq,
  .rx_stop      = rt_uart_rx_stop,
  .shutdown     = rt_uart_shutdown
};

typedef struct rt_uart_heap_listener
{
  os_uart_listener base;
  uint32_t         magic;
  sem_t            in_cb_sem;
  volatile bool    cb_done;
} rt_uart_heap_listener;

static void rt_uart_on_event(os_uart_listener *self, uint32_t events)
{
  rt_uart_heap_listener *l = OS_CONTAINER_OF(self, rt_uart_heap_listener, base);
  (void)events;
  (void)nxsem_post(&l->in_cb_sem);
  test_sleep_ms(5u);
  if (l->magic == UINT32_C(0x55AA1234))
    {
      __atomic_store_n(&l->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct rt_uart_io_ctx
{
  os_uart   uart;
  os_result res;
} rt_uart_io_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_uart_rx_worker(void *arg)
{
  rt_uart_io_ctx *ctx = (rt_uart_io_ctx *)arg;
  uint8_t buf[16];
  os_uart_rx_info info;
  ctx->res = os_uart_read(ctx->uart, buf, sizeof(buf),
                          OS_DEADLINE_MS(2000), &info);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL rt_uart_tx_worker(void *arg)
{
  rt_uart_io_ctx *ctx = (rt_uart_io_ctx *)arg;
  const uint8_t data[4] = { 'A', 'B', 'C', 'D' };
  uint32_t sent = 0u;
  ctx->res = os_uart_send(ctx->uart, data, sizeof(data),
                          OS_DEADLINE_MS(2000), &sent);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL rt_uart_cb_trigger_worker(void *arg)
{
  os_uart_port *port = (os_uart_port *)arg;
  os_uart_backend_rx_drop(port, 1u);
  return TEST_THREAD_RET_ZERO;
}

static int test_uart_family_reset_cancel(void)
{
  static _Alignas(32) uint8_t rx_ring[128];
  static os_uart_dev udev;
  static os_uart_family_config_t fcfg;
  static os_device_desc dev;
  static rt_uart_hw hw;
  rt_uart_heap_listener *listener;
  rt_uart_io_ctx rx_ctx;
  rt_uart_io_ctx tx_ctx;
  test_thread_t rx_th;
  test_thread_t tx_th;
  test_thread_t cb_th;
  os_uart uart = OS_UART_INVALID;
  uint32_t hits;

  os_uart_family_reset();
  memset(&udev, 0, sizeof(udev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.initial_line.baudrate = 115200u;
  fcfg.initial_line.data_bits = 8u;
  fcfg.initial_line.parity = OS_UART_PARITY_NONE;
  fcfg.initial_line.stop_half_bits = 2u;
  fcfg.rx_ring = rx_ring;
  fcfg.rx_ring_bytes = (uint32_t)sizeof(rx_ring);
  fcfg.rx_mode = OS_UART_RX_RAW;
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

  dev.name = "uart_rt";
  dev.family = OS_FAMILY_UART;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&udev;
  dev.family_config = (uint8_t *)&fcfg;

  hw.base.ops = &g_rt_uart_ops;
  TEST_CHECK(nxsem_init(&hw.tx_entered_sem, 0, 0) == 0);
  hw.port = (os_uart_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(hw.port != NULL);

  TEST_CHECK(os_uart_open_device(&dev, &uart).code == OS_OK);

  listener = (rt_uart_heap_listener *)calloc(1u, sizeof(*listener));
  TEST_CHECK(listener != NULL);
  listener->base.on_event = rt_uart_on_event;
  listener->magic = UINT32_C(0x55AA1234);
  TEST_CHECK(nxsem_init(&listener->in_cb_sem, 0, 0) == 0);
  TEST_CHECK(os_uart_set_listener(uart, &listener->base,
                                  OS_UART_EV_ERROR).code == OS_OK);

  memset(&rx_ctx, 0, sizeof(rx_ctx));
  memset(&tx_ctx, 0, sizeof(tx_ctx));
  rx_ctx.uart = uart;
  tx_ctx.uart = uart;

  TEST_CHECK(test_thread_start(&rx_th, rt_uart_rx_worker, &rx_ctx));
  TEST_CHECK(test_thread_start(&tx_th, rt_uart_tx_worker, &tx_ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.tx_entered_sem) == 0);
  test_sleep_ms(2u);

  TEST_CHECK(test_thread_start(&cb_th, rt_uart_cb_trigger_worker, hw.port));
  TEST_CHECK(nxsem_wait_uninterruptible(&listener->in_cb_sem) == 0);

  /* S1-BUG-04: os_uart_family_reset under -ECANCELED must wake waiters AND
   * drain active listener callback before destroying primitives.
   */
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  os_uart_family_reset();
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&listener->cb_done, __ATOMIC_ACQUIRE));
  (void)nxsem_destroy(&listener->in_cb_sem);
  free(listener); /* ASan traps UAF if callback was still running */

  TEST_CHECK(test_thread_join(cb_th));
  TEST_CHECK(test_thread_join(rx_th));
  TEST_CHECK(test_thread_join(tx_th));
  TEST_CHECK(rx_ctx.res.code != OS_OK);
  TEST_CHECK(tx_ctx.res.code != OS_OK);

  (void)nxsem_destroy(&hw.tx_entered_sem);
  return 0;
}

/* =========================================================================
 * T1-SPI-01: SPI Cancel & Family Reset Stress (S1-BUG-05..07 + RV-02)
 * ========================================================================= */

typedef struct rt_spi_hw
{
  os_spi_backend base;
  os_spi_bus    *bus;
  sem_t          xfer_entered_sem;
  sem_t          xfer_release_sem;
  bool           hold_xfer;
} rt_spi_hw;

static os_result rt_spi_configure(os_spi_backend *hw,
                                  const os_spi_slave_config *slave,
                                  uint32_t *out_actual_hz)
{
  (void)hw;
  if (out_actual_hz != NULL && slave != NULL)
    {
      *out_actual_hz = slave->max_hz;
    }
  return OS_RESULT_OK;
}

static os_result rt_spi_set_cs(os_spi_backend *hw, uint32_t cs_id, bool active)
{
  (void)hw;
  (void)cs_id;
  (void)active;
  return OS_RESULT_OK;
}

static os_result rt_spi_xfer_poll(os_spi_backend *hw,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t len,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  rt_spi_hw *m = OS_CONTAINER_OF(hw, rt_spi_hw, base);
  (void)deadline;
  if (m->hold_xfer)
    {
      (void)nxsem_post(&m->xfer_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->xfer_release_sem);
    }
  if (abort_flag != NULL && *abort_flag)
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_SPI, 0u, 0u);
    }
  if (rx_buf != NULL)
    {
      if (tx_buf != NULL)
        {
          memcpy(rx_buf, tx_buf, len);
        }
      else
        {
          memset(rx_buf, 0x5Au, len);
        }
    }
  return OS_RESULT_OK;
}

static os_result rt_spi_shutdown(os_spi_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_spi_backend_ops g_rt_spi_ops =
{
  .configure = rt_spi_configure,
  .set_cs    = rt_spi_set_cs,
  .xfer_poll = rt_spi_xfer_poll,
  .shutdown  = rt_spi_shutdown
};

typedef struct rt_spi_xfer_ctx
{
  os_spi    handle;
  bool      inject_cancel;
  uint32_t  hits;
  os_result res;
} rt_spi_xfer_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_spi_xfer_worker(void *arg)
{
  rt_spi_xfer_ctx *ctx = (rt_spi_xfer_ctx *)arg;
  const uint8_t tx[4] = { 1u, 2u, 3u, 4u };
  uint8_t rx[4] = { 0u };

  if (ctx->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    }

  ctx->res = os_spi_transfer(ctx->handle, tx, rx, sizeof(tx),
                             OS_DEADLINE_MS(500));

  if (ctx->inject_cancel)
    {
      ctx->hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_spi_stress_ctx
{
  const os_device_desc *dev;
  volatile bool         stop;
} rt_spi_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_spi_stress_worker(void *arg)
{
  rt_spi_stress_ctx *ctx = (rt_spi_stress_ctx *)arg;
  const os_spi_slave_config cfg =
  {
    .max_hz = 1000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 8u,
    .cs_id = 1u,
    .lsb_first = false
  };
  const uint8_t tx[4] = { 0xAAu, 0x55u, 0xCCu, 0x33u };
  uint8_t rx[4];

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_spi h = OS_SPI_INVALID;
      if (os_spi_open_device(ctx->dev, &cfg, &h).code == OS_OK)
        {
          (void)os_spi_transfer(h, tx, rx, sizeof(tx), OS_DEADLINE_MS(50));
          (void)os_spi_close(h, OS_DEADLINE_MS(50));
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_spi_cancel_and_reset_stress(void)
{
  static os_spi_dev sdev;
  static os_spi_family_config_t fcfg;
  static os_device_desc dev;
  static rt_spi_hw hw;
  const os_spi_slave_config scfg1 =
  {
    .max_hz = 1000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 8u,
    .cs_id = 1u,
    .lsb_first = false
  };
  const os_spi_slave_config scfg2 =
  {
    .max_hz = 1000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 8u,
    .cs_id = 2u,
    .lsb_first = false
  };
  os_spi s1 = OS_SPI_INVALID;
  os_spi s2 = OS_SPI_INVALID;
  rt_spi_xfer_ctx w1;
  rt_spi_xfer_ctx w2;
  test_thread_t th1;
  test_thread_t th2;
  uint32_t close_hits;
  uint32_t iter;

  /* Part A: S1-BUG-05, 06, 07 - contended acquire_bus_tx & os_spi_close under -ECANCELED */
  os_spi_family_reset();
  memset(&sdev, 0, sizeof(sdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.max_hz = 10000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

  dev.name = "spi_rt";
  dev.family = OS_FAMILY_SPI;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&sdev;
  dev.family_config = (uint8_t *)&fcfg;

  hw.base.ops = &g_rt_spi_ops;
  hw.hold_xfer = true;
  TEST_CHECK(nxsem_init(&hw.xfer_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.xfer_release_sem, 0, 0) == 0);
  hw.bus = (os_spi_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(hw.bus != NULL);

  TEST_CHECK(os_spi_open_device(&dev, &scfg1, &s1).code == OS_OK);
  TEST_CHECK(os_spi_open_device(&dev, &scfg2, &s2).code == OS_OK);

  memset(&w1, 0, sizeof(w1));
  memset(&w2, 0, sizeof(w2));
  w1.handle = s1;
  w2.handle = s2;
  w2.inject_cancel = true;

  TEST_CHECK(test_thread_start(&th1, rt_spi_xfer_worker, &w1));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.xfer_entered_sem) == 0);

  /* Contended acquire_bus_tx under -ECANCELED */
  TEST_CHECK(test_thread_start(&th2, rt_spi_xfer_worker, &w2));
  TEST_CHECK(test_thread_join(th2));
  TEST_CHECK(w2.hits > 0u);
  TEST_CHECK(w2.res.code != OS_OK);

  /* Contended os_spi_close under -ECANCELED while w1 holds s1 active_ops */
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  TEST_CHECK(os_spi_close(s1, OS_DEADLINE_MS(500)).code != OS_OK);
  close_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  TEST_CHECK(close_hits > 0u);

  /* Release w1 and cleanly close both handles */
  hw.hold_xfer = false;
  (void)nxsem_post(&hw.xfer_release_sem);
  TEST_CHECK(test_thread_join(th1));
  TEST_CHECK(os_spi_close(s1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_spi_close(s2, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Also test poster_claiming handoff race on os_spi_close */
  TEST_CHECK(os_spi_open_device(&dev, &scfg1, &s1).code == OS_OK);
  hw.hold_xfer = true;
  memset(&w1, 0, sizeof(w1));
  w1.handle = s1;
  TEST_CHECK(test_thread_start(&th1, rt_spi_xfer_worker, &w1));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.xfer_entered_sem) == 0);
  hw.hold_xfer = false;
  (void)nxsem_post(&hw.xfer_release_sem);
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 2u);
  {
    os_result cres = os_spi_close(s1, OS_DEADLINE_MS(500));
    host_fault_inject_reset();
    TEST_CHECK(test_thread_join(th1));
    if (cres.code != OS_OK)
      {
        TEST_CHECK(os_spi_close(s1, OS_DEADLINE_MS(500)).code == OS_OK);
      }
  }

  os_spi_family_reset();
  (void)nxsem_destroy(&hw.xfer_entered_sem);
  (void)nxsem_destroy(&hw.xfer_release_sem);

  /* Part B: RV-02 tight collision stress (45 iterations: open/tx/close vs family_reset) */
  for (iter = 0u; iter < 45u; iter++)
    {
      rt_spi_stress_ctx sctx;
      test_thread_t sth;

      memset(&sdev, 0, sizeof(sdev));
      memset(&hw, 0, sizeof(hw));
      hw.base.ops = &g_rt_spi_ops;
      hw.hold_xfer = false;
      hw.bus = (os_spi_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.bus != NULL);

      sctx.dev = &dev;
      sctx.stop = false;
      TEST_CHECK(test_thread_start(&sth, rt_spi_stress_worker, &sctx));
      test_sleep_ms(1u);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
      os_spi_family_reset();
      host_fault_inject_reset();

      __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(sth));
    }

  return 0;
}

/* =========================================================================
 * T1-I2C-01: I2C Cancel & Family Reset Stress (S1-BUG-08..10 + RV-02)
 * ========================================================================= */

typedef struct rt_i2c_hw
{
  os_i2c_backend base;
  os_i2c_bus    *bus;
  sem_t          step_entered_sem;
  sem_t          step_release_sem;
  bool           hold_step;
} rt_i2c_hw;

static os_result rt_i2c_step_poll(os_i2c_backend *hw,
                                  const os_i2c_step_desc *step,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  rt_i2c_hw *m = OS_CONTAINER_OF(hw, rt_i2c_hw, base);
  (void)tx_buf;
  (void)deadline;
  if (m->hold_step)
    {
      (void)nxsem_post(&m->step_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->step_release_sem);
    }
  if (abort_flag != NULL && *abort_flag)
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_I2C, 0u, 0u);
    }
  if (rx_buf != NULL && step != NULL && step->len > 0u)
    {
      memset(rx_buf, 0xA5u, step->len);
    }
  return OS_RESULT_OK;
}

static os_result rt_i2c_shutdown(os_i2c_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_i2c_backend_ops g_rt_i2c_ops =
{
  .step_poll = rt_i2c_step_poll,
  .shutdown  = rt_i2c_shutdown
};

typedef struct rt_i2c_xfer_ctx
{
  os_i2c    handle;
  bool      inject_cancel;
  uint32_t  hits;
  os_result res;
} rt_i2c_xfer_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_i2c_xfer_worker(void *arg)
{
  rt_i2c_xfer_ctx *ctx = (rt_i2c_xfer_ctx *)arg;
  const uint8_t tx[2] = { 0x10u, 0x20u };

  if (ctx->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    }

  ctx->res = os_i2c_write(ctx->handle, tx, sizeof(tx), OS_DEADLINE_MS(500));

  if (ctx->inject_cancel)
    {
      ctx->hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_i2c_stress_ctx
{
  const os_device_desc *dev;
  volatile bool         stop;
} rt_i2c_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_i2c_stress_worker(void *arg)
{
  rt_i2c_stress_ctx *ctx = (rt_i2c_stress_ctx *)arg;
  const os_i2c_slave_config cfg = { .addr = 0x50u };
  const uint8_t tx[2] = { 0x01u, 0x02u };

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_i2c h = OS_I2C_INVALID;
      if (os_i2c_open_device(ctx->dev, &cfg, &h).code == OS_OK)
        {
          (void)os_i2c_write(h, tx, sizeof(tx), OS_DEADLINE_MS(50));
          (void)os_i2c_close(h, OS_DEADLINE_MS(50));
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_i2c_cancel_and_reset_stress(void)
{
  static os_i2c_dev idev;
  static os_i2c_family_config_t fcfg;
  static os_device_desc dev;
  static rt_i2c_hw hw;
  const os_i2c_slave_config scfg1 = { .addr = 0x50u };
  const os_i2c_slave_config scfg2 = { .addr = 0x51u };
  os_i2c s1 = OS_I2C_INVALID;
  os_i2c s2 = OS_I2C_INVALID;
  rt_i2c_xfer_ctx w1;
  rt_i2c_xfer_ctx w2;
  test_thread_t th1;
  test_thread_t th2;
  uint32_t close_hits;
  uint32_t iter;

  /* Part A: S1-BUG-08, 09, 10 - contended acquire_bus_tx & os_i2c_close under -ECANCELED */
  os_i2c_family_reset();
  memset(&idev, 0, sizeof(idev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.speed_hz = 400000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

  dev.name = "i2c_rt";
  dev.family = OS_FAMILY_I2C;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&idev;
  dev.family_config = (uint8_t *)&fcfg;

  hw.base.ops = &g_rt_i2c_ops;
  hw.hold_step = true;
  TEST_CHECK(nxsem_init(&hw.step_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.step_release_sem, 0, 0) == 0);
  hw.bus = (os_i2c_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(hw.bus != NULL);

  TEST_CHECK(os_i2c_open_device(&dev, &scfg1, &s1).code == OS_OK);
  TEST_CHECK(os_i2c_open_device(&dev, &scfg2, &s2).code == OS_OK);

  memset(&w1, 0, sizeof(w1));
  memset(&w2, 0, sizeof(w2));
  w1.handle = s1;
  w2.handle = s2;
  w2.inject_cancel = true;

  TEST_CHECK(test_thread_start(&th1, rt_i2c_xfer_worker, &w1));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.step_entered_sem) == 0);

  TEST_CHECK(test_thread_start(&th2, rt_i2c_xfer_worker, &w2));
  TEST_CHECK(test_thread_join(th2));
  TEST_CHECK(w2.hits > 0u);
  TEST_CHECK(w2.res.code != OS_OK);

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  TEST_CHECK(os_i2c_close(s1, OS_DEADLINE_MS(500)).code != OS_OK);
  close_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  TEST_CHECK(close_hits > 0u);

  hw.hold_step = false;
  (void)nxsem_post(&hw.step_release_sem);
  TEST_CHECK(test_thread_join(th1));
  TEST_CHECK(os_i2c_close(s1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_i2c_close(s2, OS_DEADLINE_MS(500)).code == OS_OK);

  os_i2c_family_reset();
  (void)nxsem_destroy(&hw.step_entered_sem);
  (void)nxsem_destroy(&hw.step_release_sem);

  /* Part B: RV-02 tight collision stress (45 iterations) */
  for (iter = 0u; iter < 45u; iter++)
    {
      rt_i2c_stress_ctx sctx;
      test_thread_t sth;

      memset(&idev, 0, sizeof(idev));
      memset(&hw, 0, sizeof(hw));
      hw.base.ops = &g_rt_i2c_ops;
      hw.hold_step = false;
      hw.bus = (os_i2c_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.bus != NULL);

      sctx.dev = &dev;
      sctx.stop = false;
      TEST_CHECK(test_thread_start(&sth, rt_i2c_stress_worker, &sctx));
      test_sleep_ms(1u);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
      os_i2c_family_reset();
      host_fault_inject_reset();

      __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(sth));
    }

  return 0;
}

/* =========================================================================
 * T1-MTD-01: MTD family_reset under -ECANCELED (S1-BUG-11)
 * ========================================================================= */

typedef struct rt_mtd_hw
{
  os_mtd_backend base;
  os_mtd_port   *port;
  sem_t          read_entered_sem;
  sem_t          abort_seen_sem;
  volatile bool  active_op_done;
} rt_mtd_hw;

static os_result rt_mtd_get_info(os_mtd_backend *hw, os_mtd_info *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  out->total_bytes = 65536u;
  out->erase_size = 4096u;
  out->page_size = 256u;
  return OS_RESULT_OK;
}

static void rt_mtd_abort(os_mtd_backend *hw)
{
  rt_mtd_hw *m = OS_CONTAINER_OF(hw, rt_mtd_hw, base);
  (void)nxsem_post(&m->abort_seen_sem);
}

static os_result rt_mtd_read(os_mtd_backend *hw,
                             uint64_t offset,
                             uint8_t *buf,
                             uint32_t len,
                             os_deadline deadline)
{
  rt_mtd_hw *m = OS_CONTAINER_OF(hw, rt_mtd_hw, base);
  (void)offset;
  (void)deadline;
  (void)nxsem_post(&m->read_entered_sem);
  (void)nxsem_wait_uninterruptible(&m->abort_seen_sem);
  /* Hold briefly after abort so family_reset must wait_quiesce_force under -ECANCELED */
  test_sleep_ms(4u);
  memset(buf, 0xFF, len);
  __atomic_store_n(&m->active_op_done, true, __ATOMIC_RELEASE);
  return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
}

static os_result rt_mtd_write(os_mtd_backend *hw,
                              uint64_t offset,
                              const uint8_t *buf,
                              uint32_t len,
                              os_deadline deadline)
{
  (void)hw;
  (void)offset;
  (void)buf;
  (void)len;
  (void)deadline;
  return OS_RESULT_OK;
}

static os_result rt_mtd_erase(os_mtd_backend *hw,
                              uint64_t offset,
                              uint64_t len,
                              os_deadline deadline)
{
  (void)hw;
  (void)offset;
  (void)len;
  (void)deadline;
  return OS_RESULT_OK;
}

static const os_mtd_backend_ops g_rt_mtd_ops =
{
  .abort    = rt_mtd_abort,
  .get_info = rt_mtd_get_info,
  .read     = rt_mtd_read,
  .write    = rt_mtd_write,
  .erase    = rt_mtd_erase
};

typedef struct rt_mtd_read_ctx
{
  os_mtd    mtd;
  os_result res;
} rt_mtd_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_mtd_read_worker(void *arg)
{
  rt_mtd_read_ctx *ctx = (rt_mtd_read_ctx *)arg;
  uint8_t buf[16];
  ctx->res = os_mtd_read(ctx->mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static int test_mtd_family_reset_cancel(void)
{
  static os_mtd_dev mdev;
  static os_mtd_family_config_t fcfg;
  static os_device_desc dev;
  static rt_mtd_hw hw;
  rt_mtd_read_ctx w1;
  rt_mtd_read_ctx w2;
  test_thread_t th1;
  test_thread_t th2;
  os_mtd mtd = OS_MTD_INVALID;
  uint32_t hits;

  os_mtd_family_reset();
  memset(&mdev, 0, sizeof(mdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  dev.name = "mtd_rt";
  dev.family = OS_FAMILY_MTD;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&mdev;
  dev.family_config = (uint8_t *)&fcfg;

  hw.base.ops = &g_rt_mtd_ops;
  TEST_CHECK(nxsem_init(&hw.read_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.abort_seen_sem, 0, 0) == 0);
  hw.port = (os_mtd_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(hw.port != NULL);

  TEST_CHECK(os_mtd_open_device(&dev, &mtd).code == OS_OK);

  memset(&w1, 0, sizeof(w1));
  memset(&w2, 0, sizeof(w2));
  w1.mtd = mtd;
  w2.mtd = mtd;

  TEST_CHECK(test_thread_start(&th1, rt_mtd_read_worker, &w1));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.read_entered_sem) == 0);
  TEST_CHECK(test_thread_start(&th2, rt_mtd_read_worker, &w2));
  test_sleep_ms(3u);

  /* S1-BUG-11: os_mtd_family_reset under -ECANCELED wakes queued waiters with
   * OS_CANCELLED and drains active op before destroying session.
   */
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  os_mtd_family_reset();
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&hw.active_op_done, __ATOMIC_ACQUIRE));

  TEST_CHECK(test_thread_join(th1));
  TEST_CHECK(test_thread_join(th2));
  TEST_CHECK(w2.res.code == OS_CANCELLED);

  (void)nxsem_destroy(&hw.read_entered_sem);
  (void)nxsem_destroy(&hw.abort_seen_sem);
  return 0;
}

/* =========================================================================
 * T1-BLOCK-01: Block Cancel & Reset Stress (S1-BUG-12..14 + RV-03)
 * ========================================================================= */

typedef struct rt_blk_hw
{
  os_block_backend base;
  os_block_port   *port;
  spinlock_t       lock;
  bool             present;
  uint32_t         media_gen;
  bool             hold_read;
  sem_t            read_entered_sem;
  sem_t            read_release_sem;
  volatile bool    vfs_read_done;
  uint32_t         open_count;
  uint32_t         close_count;
} rt_blk_hw;

static os_result rt_blk_open(os_block_backend *b, os_deadline dl, uint32_t *gen)
{
  rt_blk_hw *hw = OS_CONTAINER_OF(b, rt_blk_hw, base);
  irqstate_t flags;
  (void)dl;
  flags = spin_lock_irqsave(&hw->lock);
  if (!hw->present)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  hw->open_count++;
  *gen = hw->media_gen;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static void rt_blk_close(os_block_backend *b)
{
  rt_blk_hw *hw = OS_CONTAINER_OF(b, rt_blk_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->close_count++;
  spin_unlock_irqrestore(&hw->lock, flags);
}

static os_result rt_blk_probe_media(os_block_backend *b,
                                    bool allow_bus,
                                    os_deadline dl,
                                    bool *out_present,
                                    bool *out_ro,
                                    uint32_t *out_gen)
{
  rt_blk_hw *hw = OS_CONTAINER_OF(b, rt_blk_hw, base);
  irqstate_t flags;
  (void)allow_bus;
  (void)dl;
  flags = spin_lock_irqsave(&hw->lock);
  *out_present = hw->present;
  *out_ro = false;
  *out_gen = hw->media_gen;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result rt_blk_query_presence(os_block_backend *b, bool *out_present)
{
  rt_blk_hw *hw = OS_CONTAINER_OF(b, rt_blk_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  *out_present = hw->present;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result rt_blk_get_info(os_block_backend *b, os_block_info *info)
{
  rt_blk_hw *hw = OS_CONTAINER_OF(b, rt_blk_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  memset(info, 0, sizeof(*info));
  info->sector_count = 128u;
  info->sector_bytes = 512u;
  info->media_generation = hw->media_gen;
  info->flags = OS_BLOCK_FLAG_REMOVABLE |
                (hw->present ? OS_BLOCK_FLAG_MEDIA_PRESENT : 0u);
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result rt_blk_read(os_block_backend *b,
                             uint64_t lba,
                             uint8_t *buf,
                             uint32_t count,
                             os_deadline dl)
{
  rt_blk_hw *hw = OS_CONTAINER_OF(b, rt_blk_hw, base);
  (void)lba;
  (void)dl;
  if (hw->hold_read)
    {
      (void)nxsem_post(&hw->read_entered_sem);
      (void)nxsem_wait_uninterruptible(&hw->read_release_sem);
      test_sleep_ms(3u);
    }
  memset(buf, 0x33u, (size_t)count * 512u);
  __atomic_store_n(&hw->vfs_read_done, true, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result rt_blk_write(os_block_backend *b,
                              uint64_t lba,
                              const uint8_t *buf,
                              uint32_t count,
                              os_deadline dl)
{
  (void)b;
  (void)lba;
  (void)buf;
  (void)count;
  (void)dl;
  return OS_RESULT_OK;
}

static const os_block_backend_ops g_rt_blk_ops =
{
  .open           = rt_blk_open,
  .close          = rt_blk_close,
  .probe_media    = rt_blk_probe_media,
  .query_presence = rt_blk_query_presence,
  .get_info       = rt_blk_get_info,
  .read           = rt_blk_read,
  .write          = rt_blk_write
};

typedef struct rt_blk_read_ctx
{
  os_block  blk;
  bool      inject_cancel;
  uint32_t  hits;
  os_result res;
} rt_blk_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_blk_read_worker(void *arg)
{
  rt_blk_read_ctx *ctx = (rt_blk_read_ctx *)arg;
  static _Alignas(64) uint8_t buf[512];
  uint8_t local_buf[512];
  uint8_t *dst = ctx->inject_cancel ? local_buf : buf;

  if (ctx->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    }

  ctx->res = os_block_read(ctx->blk, 0u, dst, 1u, OS_DEADLINE_MS(500));

  if (ctx->inject_cancel)
    {
      ctx->hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_blk_vfs_read_ctx
{
  os_block_port *port;
  os_result      res;
} rt_blk_vfs_read_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_blk_vfs_read_worker(void *arg)
{
  rt_blk_vfs_read_ctx *ctx = (rt_blk_vfs_read_ctx *)arg;
  uint8_t buf[512];
  ctx->res = os_block_vfs_read_sectors(ctx->port, 0u, buf, 1u, 0u);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_blk_heap_listener
{
  os_block_listener base;
  uint32_t          magic;
  sem_t             in_cb_sem;
  volatile bool     cb_done;
} rt_blk_heap_listener;

static void rt_blk_on_event(os_block_listener *self, uint32_t events)
{
  rt_blk_heap_listener *l = OS_CONTAINER_OF(self, rt_blk_heap_listener, base);
  (void)events;
  (void)nxsem_post(&l->in_cb_sem);
  test_sleep_ms(5u);
  if (l->magic == UINT32_C(0xBEEF4321))
    {
      __atomic_store_n(&l->cb_done, true, __ATOMIC_RELEASE);
    }
}

static test_thread_ret_t TEST_THREAD_CALL rt_blk_notify_worker(void *arg)
{
  os_block_port *port = (os_block_port *)arg;
  os_block_backend_notify_event(port, OS_BLOCK_EV_IO_ERROR);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_blk_stress_ctx
{
  const os_device_desc *dev;
  os_block_port        *port;
  bool                  use_vfs;
  volatile bool         stop;
} rt_blk_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_blk_stress_worker(void *arg)
{
  rt_blk_stress_ctx *ctx = (rt_blk_stress_ctx *)arg;
  uint8_t buf[512];

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (!ctx->use_vfs)
        {
          os_block h = OS_BLOCK_INVALID;
          if (os_block_open_device(ctx->dev, &h).code == OS_OK)
            {
              (void)os_block_read(h, 0u, buf, 1u, OS_DEADLINE_MS(50));
              (void)os_block_close(h, OS_DEADLINE_MS(50));
            }
        }
      else
        {
          if (os_block_vfs_open_session(ctx->port, 0u).code == OS_OK)
            {
              (void)os_block_vfs_read_sectors(ctx->port, 0u, buf, 1u, 0u);
              (void)os_block_vfs_close_session(ctx->port, 0u);
            }
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_block_cancel_and_reset_stress(void)
{
  static os_block_dev bdev;
  static os_block_family_config_t fcfg;
  static os_device_desc dev;
  static rt_blk_hw hw;
  os_block blk = OS_BLOCK_INVALID;
  rt_blk_read_ctx r1;
  rt_blk_read_ctx r2;
  rt_blk_vfs_read_ctx vr;
  rt_blk_heap_listener *listener;
  test_thread_t th1;
  test_thread_t th2;
  uint32_t hits;
  uint32_t iter;

  /* Part A: S1-BUG-12 acquire_block_io under -ECANCELED -> 0 stack UAF */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&bdev, 0, sizeof(bdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.vfs_path = "/dev/rtblk0";
  fcfg.max_hz = 25000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

  dev.name = "blk_rt";
  dev.family = OS_FAMILY_BLOCK;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&bdev;
  dev.family_config = (uint8_t *)&fcfg;

  spin_lock_init(&hw.lock);
  hw.base.ops = &g_rt_blk_ops;
  hw.present = true;
  hw.media_gen = 1u;
  hw.hold_read = true;
  TEST_CHECK(nxsem_init(&hw.read_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.read_release_sem, 0, 0) == 0);
  hw.port = (os_block_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(hw.port != NULL);

  TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_OK);
  memset(&r1, 0, sizeof(r1));
  memset(&r2, 0, sizeof(r2));
  r1.blk = blk;
  r2.blk = blk;
  r2.inject_cancel = true;

  TEST_CHECK(test_thread_start(&th1, rt_blk_read_worker, &r1));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.read_entered_sem) == 0);
  TEST_CHECK(test_thread_start(&th2, rt_blk_read_worker, &r2));
  TEST_CHECK(test_thread_join(th2));
  TEST_CHECK(r2.hits > 0u);
  TEST_CHECK(r2.res.code != OS_OK);

  hw.hold_read = false;
  (void)nxsem_post(&hw.read_release_sem);
  TEST_CHECK(test_thread_join(th1));

  /* Part B1: S1-BUG-13 active raw listener callback drained under -ECANCELED */
  listener = (rt_blk_heap_listener *)calloc(1u, sizeof(*listener));
  TEST_CHECK(listener != NULL);
  listener->base.on_event = rt_blk_on_event;
  listener->magic = UINT32_C(0xBEEF4321);
  TEST_CHECK(nxsem_init(&listener->in_cb_sem, 0, 0) == 0);
  TEST_CHECK(os_block_set_listener(blk, &listener->base,
                                   OS_BLOCK_EV_IO_ERROR).code == OS_OK);

  TEST_CHECK(test_thread_start(&th1, rt_blk_notify_worker, hw.port));
  TEST_CHECK(nxsem_wait_uninterruptible(&listener->in_cb_sem) == 0);

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  TEST_CHECK(os_block_set_listener(blk, NULL, 0u).code == OS_OK);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&listener->cb_done, __ATOMIC_ACQUIRE));
  (void)nxsem_destroy(&listener->in_cb_sem);
  free(listener); /* ASan traps UAF if callback was not drained */
  TEST_CHECK(test_thread_join(th1));
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Part B2: S1-BUG-13 os_block_vfs_close_session with active VFS op under -ECANCELED */
  TEST_CHECK(os_block_vfs_open_session(hw.port, 0u).code == OS_OK);
  hw.hold_read = true;
  hw.vfs_read_done = false;
  memset(&vr, 0, sizeof(vr));
  vr.port = hw.port;
  TEST_CHECK(test_thread_start(&th1, rt_blk_vfs_read_worker, &vr));
  TEST_CHECK(nxsem_wait_uninterruptible(&hw.read_entered_sem) == 0);
  (void)nxsem_post(&hw.read_release_sem); /* worker still sleeps 3ms before releasing op */

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  TEST_CHECK(os_block_vfs_close_session(hw.port, 0u).code == OS_OK);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&hw.vfs_read_done, __ATOMIC_ACQUIRE));
  TEST_CHECK(test_thread_join(th1));

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  (void)nxsem_destroy(&hw.read_entered_sem);
  (void)nxsem_destroy(&hw.read_release_sem);

  /* Part C: S1-BUG-14 + RV-03 multi-threaded collision stress (35 iterations) */
  for (iter = 0u; iter < 35u; iter++)
    {
      rt_blk_stress_ctx raw_ctx;
      rt_blk_stress_ctx vfs_ctx;

      memset(&bdev, 0, sizeof(bdev));
      memset(&hw, 0, sizeof(hw));
      spin_lock_init(&hw.lock);
      hw.base.ops = &g_rt_blk_ops;
      hw.present = true;
      hw.media_gen = iter + 1u;
      hw.hold_read = false;
      hw.port = (os_block_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.port != NULL);

      raw_ctx.dev = &dev;
      raw_ctx.port = hw.port;
      raw_ctx.use_vfs = false;
      raw_ctx.stop = false;

      vfs_ctx.dev = &dev;
      vfs_ctx.port = hw.port;
      vfs_ctx.use_vfs = true;
      vfs_ctx.stop = false;

      TEST_CHECK(test_thread_start(&th1, rt_blk_stress_worker, &raw_ctx));
      TEST_CHECK(test_thread_start(&th2, rt_blk_stress_worker, &vfs_ctx));
      test_sleep_ms(1u);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
      os_block_family_reset();
      host_fault_inject_reset();

      __atomic_store_n(&raw_ctx.stop, true, __ATOMIC_RELEASE);
      __atomic_store_n(&vfs_ctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(th1));
      TEST_CHECK(test_thread_join(th2));
      TEST_CHECK(hw.open_count == hw.close_count);
      host_fs_reset_blockdrivers();
    }

  return 0;
}

/* =========================================================================
 * T1-USB-01: USB Dev/Serial/Bulk/Net/MSC Reset & Close (S1-BUG-16..18, 21 + RV-01)
 * ========================================================================= */

typedef struct rt_udc_hw
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  bool               hold_start;
  sem_t              start_entered_sem;
  volatile bool      start_done;
} rt_udc_hw;

static os_result rt_udc_start(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  rt_udc_hw *m = OS_CONTAINER_OF(hw, rt_udc_hw, base);
  (void)setup_dma;
  if (m->hold_start)
    {
      (void)nxsem_post(&m->start_entered_sem);
      test_sleep_ms(5u);
      __atomic_store_n(&m->start_done, true, __ATOMIC_RELEASE);
    }
  return OS_RESULT_OK;
}

static void rt_udc_stop(os_usb_udc_backend *hw)
{
  (void)hw;
}

static os_result rt_udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result rt_udc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  (void)hw;
  (void)setup_dma;
  return OS_RESULT_OK;
}

static os_result rt_udc_ep_open(os_usb_udc_backend *hw,
                                uint8_t ep_addr,
                                os_usb_ep_type type,
                                uint16_t mps)
{
  (void)hw;
  (void)ep_addr;
  (void)type;
  (void)mps;
  return OS_RESULT_OK;
}

static void rt_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
}

static os_result rt_udc_ep_stall(os_usb_udc_backend *hw,
                                 uint8_t ep_addr,
                                 bool stall)
{
  (void)hw;
  (void)ep_addr;
  (void)stall;
  return OS_RESULT_OK;
}

static bool rt_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
  return false;
}

static os_result rt_udc_ep_tx_irq(os_usb_udc_backend *hw,
                                  uint8_t ep_in,
                                  const uint8_t *buf,
                                  uint32_t len)
{
  (void)hw;
  (void)ep_in;
  (void)buf;
  (void)len;
  return OS_RESULT_OK;
}

static os_result rt_udc_ep_rx_irq(os_usb_udc_backend *hw,
                                  uint8_t ep_out,
                                  uint8_t *buf,
                                  uint32_t max_len)
{
  (void)hw;
  (void)ep_out;
  (void)buf;
  (void)max_len;
  return OS_RESULT_OK;
}

static void rt_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
}

static const os_usb_udc_backend_ops g_rt_udc_ops =
{
  .start         = rt_udc_start,
  .stop          = rt_udc_stop,
  .set_address   = rt_udc_set_address,
  .ep0_arm_setup = rt_udc_arm_setup,
  .ep_open       = rt_udc_ep_open,
  .ep_close      = rt_udc_ep_close,
  .ep_stall      = rt_udc_ep_stall,
  .ep_is_stalled = rt_udc_ep_is_stalled,
  .ep_tx_irq     = rt_udc_ep_tx_irq,
  .ep_rx_irq     = rt_udc_ep_rx_irq,
  .ep_abort      = rt_udc_ep_abort
};

static const uint8_t g_rt_usb_dev_desc[18] =
{
  18u, OS_USB_DESC_DEVICE, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 64u,
  0x34u, 0x12u, 0x78u, 0x56u, 0x00u, 0x01u, 0u, 0u, 0u, 1u
};

static const uint8_t g_rt_usb_fs_cfg_desc[9] =
{
  9u, OS_USB_DESC_CONFIGURATION, 9u, 0u, 1u, 1u, 0u, 0x80u, 50u
};

static const uint8_t g_rt_usb_str_tbl[4] =
{
  4u, OS_USB_DESC_STRING, 0x09u, 0x04u
};

static _Alignas(64) uint8_t g_rt_usb_ep0_buf[256];
static _Alignas(64) uint8_t g_rt_ser_rx_ring[256];
static _Alignas(64) uint8_t g_rt_ser_rx_pkt[64];
static _Alignas(64) uint8_t g_rt_ser_tx_buf[256];
static _Alignas(64) uint8_t g_rt_bulk_rx_buf[256];
static _Alignas(64) uint8_t g_rt_bulk_tx_buf[256];
static _Alignas(64) uint8_t g_rt_net_ntb_rx[2048];
static _Alignas(64) uint8_t g_rt_net_ntb_tx[2048];
static _Alignas(64) uint8_t g_rt_net_notify[64];
static _Alignas(64) uint8_t g_rt_msc_io_buf[4096];
static _Alignas(64) uint8_t g_rt_msc_cbw_buf[64];
static const uint8_t g_rt_net_mac[6] = { 0x02u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u };

static test_thread_ret_t TEST_THREAD_CALL rt_usb_dev_connect_worker(void *arg)
{
  os_usb_dev udev = *(const os_usb_dev *)arg;
  (void)os_usb_dev_connect(udev);
  return TEST_THREAD_RET_ZERO;
}

typedef struct rt_usb_ser_listener
{
  os_usb_serial_listener base;
  uint32_t               magic;
  sem_t                  in_cb_sem;
  volatile bool          cb_done;
} rt_usb_ser_listener;

static void rt_usb_ser_on_event(os_usb_serial_listener *self, uint32_t events)
{
  rt_usb_ser_listener *l = OS_CONTAINER_OF(self, rt_usb_ser_listener, base);
  (void)events;
  (void)nxsem_post(&l->in_cb_sem);
  test_sleep_ms(5u);
  if (l->magic == UINT32_C(0x11223344))
    {
      __atomic_store_n(&l->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct rt_usb_bulk_listener
{
  os_usb_bulk_listener base;
  uint32_t             magic;
  sem_t                in_cb_sem;
  volatile bool        cb_done;
} rt_usb_bulk_listener;

static void rt_usb_bulk_on_event(os_usb_bulk_listener *self, uint32_t events)
{
  rt_usb_bulk_listener *l = OS_CONTAINER_OF(self, rt_usb_bulk_listener, base);
  (void)events;
  (void)nxsem_post(&l->in_cb_sem);
  test_sleep_ms(5u);
  if (l->magic == UINT32_C(0x22334455))
    {
      __atomic_store_n(&l->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct rt_usb_net_listener
{
  os_usb_net_listener base;
  uint32_t            magic;
  sem_t               in_cb_sem;
  volatile bool       cb_done;
} rt_usb_net_listener;

static void rt_usb_net_on_event(os_usb_net_listener *self, uint32_t events)
{
  rt_usb_net_listener *l = OS_CONTAINER_OF(self, rt_usb_net_listener, base);
  (void)events;
  (void)nxsem_post(&l->in_cb_sem);
  test_sleep_ms(5u);
  if (l->magic == UINT32_C(0x33445566))
    {
      __atomic_store_n(&l->cb_done, true, __ATOMIC_RELEASE);
    }
}

static test_thread_ret_t TEST_THREAD_CALL rt_usb_fn_set_config_worker(void *arg)
{
  os_usb_function *fn = (os_usb_function *)arg;
  (void)fn->ops->set_config(fn, true, OS_USB_SPEED_FULL);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL rt_usb_net_link_up_worker(void *arg)
{
  os_usb_function *fn = (os_usb_function *)arg;
  (void)fn->ops->set_config(fn, true, OS_USB_SPEED_FULL);
  (void)fn->ops->set_interface(fn, (uint8_t)(fn->first_interface + 1u), 1u);
  return TEST_THREAD_RET_ZERO;
}

/* Minimal FDT builder for booting a single block device for MSC attach test */
#define RT_FDT_MAGIC      UINT32_C(0xd00dfeed)
#define RT_FDT_BEGIN_NODE UINT32_C(1)
#define RT_FDT_END_NODE   UINT32_C(2)
#define RT_FDT_PROP       UINT32_C(3)
#define RT_FDT_END        UINT32_C(9)

typedef struct rt_fdt_builder
{
  uint8_t  sblk[1024];
  uint32_t slen;
  char     strs[256];
  uint32_t str_len;
  uint32_t crc_off;
} rt_fdt_builder;

static void rt_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

static void rt_fb_u32(rt_fdt_builder *fb, uint32_t v)
{
  rt_be32(fb->sblk + fb->slen, v);
  fb->slen += 4u;
}

static uint32_t rt_fb_str(rt_fdt_builder *fb, const char *s)
{
  uint32_t off = fb->str_len;
  uint32_t len = (uint32_t)strlen(s) + 1u;
  memcpy(fb->strs + off, s, len);
  fb->str_len += len;
  return off;
}

static void rt_fb_begin(rt_fdt_builder *fb, const char *name)
{
  uint32_t len = (uint32_t)strlen(name) + 1u;
  rt_fb_u32(fb, RT_FDT_BEGIN_NODE);
  memcpy(fb->sblk + fb->slen, name, len);
  fb->slen = (fb->slen + len + 3u) & ~3u;
}

static void rt_fb_end(rt_fdt_builder *fb)
{
  rt_fb_u32(fb, RT_FDT_END_NODE);
}

static void rt_fb_prop(rt_fdt_builder *fb,
                       const char *name,
                       const void *data,
                       uint32_t len)
{
  uint32_t noff = rt_fb_str(fb, name);
  rt_fb_u32(fb, RT_FDT_PROP);
  rt_fb_u32(fb, len);
  rt_fb_u32(fb, noff);
  if (len > 0u && data != NULL)
    {
      memcpy(fb->sblk + fb->slen, data, len);
    }
  fb->slen = (fb->slen + len + 3u) & ~3u;
}

static void rt_fb_prop_u32(rt_fdt_builder *fb, const char *name, uint32_t v)
{
  uint8_t b[4];
  rt_be32(b, v);
  rt_fb_prop(fb, name, b, 4u);
}

static void rt_fb_prop_str(rt_fdt_builder *fb, const char *name, const char *s)
{
  rt_fb_prop(fb, name, s, (uint32_t)strlen(s) + 1u);
}

static uint32_t rt_fb_finish(rt_fdt_builder *fb, uint8_t *out, uint32_t cap)
{
  uint32_t off_rsv = 40u;
  uint32_t off_struct = 56u;
  uint32_t off_strings;
  uint32_t total;
  uint32_t crc;

  rt_fb_u32(fb, RT_FDT_END);
  off_strings = off_struct + fb->slen;
  total = off_strings + fb->str_len;
  if (total > cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  rt_be32(out + 0u, RT_FDT_MAGIC);
  rt_be32(out + 4u, total);
  rt_be32(out + 8u, off_struct);
  rt_be32(out + 12u, off_strings);
  rt_be32(out + 16u, off_rsv);
  rt_be32(out + 20u, 17u);
  rt_be32(out + 24u, 16u);
  rt_be32(out + 32u, fb->str_len);
  rt_be32(out + 36u, fb->slen);
  memcpy(out + off_struct, fb->sblk, fb->slen);
  memcpy(out + off_strings, fb->strs, fb->str_len);

  crc = ~os_typed_crc32_ieee_update(UINT32_C(0xFFFFFFFF), out, total);
  rt_be32(out + off_struct + fb->crc_off, crc);
  return total;
}

static rt_blk_hw g_msc_blk_hw;
static os_block_dev g_msc_blk_dev;
static os_block_family_config_t g_msc_blk_fcfg;

static os_result rt_msc_blk_probe(const os_device_desc *dev)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  mdev->family_config = (uint8_t *)&g_msc_blk_fcfg;
  spin_lock_init(&g_msc_blk_hw.lock);
  g_msc_blk_hw.base.ops = &g_rt_blk_ops;
  g_msc_blk_hw.present = true;
  g_msc_blk_hw.media_gen = 1u;
  g_msc_blk_hw.hold_read = false;
  g_msc_blk_hw.port = (os_block_register_device(dev, &g_msc_blk_hw.base).code == OS_OK) ? g_msc_blk_hw.base.owner : NULL;
  return g_msc_blk_hw.port != NULL ? OS_RESULT_OK : os_plat_res(OS_IO_ERROR);
}

OS_DRIVER_NO_CONFIG(g_rt_msc_blk_drv, rt_msc_blk_probe);

typedef struct rt_msc_rv01_ctx
{
  os_usb_msc    msc;
  volatile bool stop;
} rt_msc_rv01_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_msc_rv01_worker(void *arg)
{
  rt_msc_rv01_ctx *ctx = (rt_msc_rv01_ctx *)arg;
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (os_usb_msc_service_start(ctx->msc, NULL).code == OS_OK)
        {
          test_sleep_ms(1u);
          (void)os_usb_msc_service_stop(ctx->msc, OS_DEADLINE_MS(50));
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_usb_families_reset_and_msc_cancel(void)
{
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static rt_udc_hw udc;

  static os_usb_serial_instance ser_inst;
  static os_usb_serial_family_config_t ser_fcfg;
  static os_device_desc ser_desc;

  static os_usb_bulk_instance bulk_inst;
  static os_usb_bulk_family_config_t bulk_fcfg;
  static os_device_desc bulk_desc;

  static os_usb_net_instance net_inst;
  static os_usb_net_family_config_t net_fcfg;
  static os_device_desc net_desc;

  static os_usb_msc_instance msc_inst;
  static os_usb_msc_family_config_t msc_fcfg;
  static os_device_desc msc_desc;

  test_thread_t th;
  uint32_t hits;
  uint32_t iter;

  /* Helper macro-like local setup for UDC */
  os_usb_msc_family_reset();
  os_usb_net_family_reset();
  os_usb_bulk_family_reset();
  os_usb_serial_family_reset();
  os_usb_dev_family_reset();

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = g_rt_usb_ep0_buf;
  udev_fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  udev_fcfg.max_endpoints = 8u;
  udev_fcfg.hs_capable = false;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_rt";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  /* 1) S1-BUG-16: os_usb_dev_family_reset under -ECANCELED with active connect op */
  memset(&udev_inst, 0, sizeof(udev_inst));
  memset(&udc, 0, sizeof(udc));
  udc.base.ops = &g_rt_udc_ops;
  udc.hold_start = true;
  TEST_CHECK(nxsem_init(&udc.start_entered_sem, 0, 0) == 0);
  udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
  TEST_CHECK(udc.port != NULL);

  {
    os_usb_dev h = OS_USB_DEV_INVALID;
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &h).code == OS_OK);
    TEST_CHECK(test_thread_start(&th, rt_usb_dev_connect_worker, &h));
    TEST_CHECK(nxsem_wait_uninterruptible(&udc.start_entered_sem) == 0);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_usb_dev_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&udc.start_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(test_thread_join(th));
  }
  (void)nxsem_destroy(&udc.start_entered_sem);

  /* Re-register UDC for serial/bulk/net/msc tests */
  memset(&udev_inst, 0, sizeof(udev_inst));
  memset(&udc, 0, sizeof(udc));
  udc.base.ops = &g_rt_udc_ops;
  udc.hold_start = false;
  udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
  TEST_CHECK(udc.port != NULL);

  /* 2) S1-BUG-17: os_usb_serial_family_reset under -ECANCELED with active callback */
  memset(&ser_inst, 0, sizeof(ser_inst));
  memset(&ser_fcfg, 0, sizeof(ser_fcfg));
  ser_fcfg.rx_ring_buf = g_rt_ser_rx_ring;
  ser_fcfg.rx_ring_bytes = (uint32_t)sizeof(g_rt_ser_rx_ring);
  ser_fcfg.rx_pkt_buf = g_rt_ser_rx_pkt;
  ser_fcfg.rx_pkt_bytes = (uint32_t)sizeof(g_rt_ser_rx_pkt);
  ser_fcfg.tx_buf = g_rt_ser_tx_buf;
  ser_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_ser_tx_buf);
  ser_fcfg.fs_mps = 64u;
  ser_fcfg.hs_mps = 64u;
  ser_fcfg.first_interface = 0u;
  ser_fcfg.interface_count = 2u;
  ser_fcfg.ep_int_in = 1u;
  ser_fcfg.ep_bulk_in = 2u;
  ser_fcfg.ep_bulk_out = 2u;

  memset(&ser_desc, 0, sizeof(ser_desc));
  ser_desc.name = "usb_ser_rt";
  ser_desc.family = OS_FAMILY_USB_SERIAL;
  ser_desc.state = OS_DEVICE_STATE_READY;
  ser_desc.parent = &udev_desc;
  ser_desc.runtime = (uint8_t *)&ser_inst;
  ser_desc.family_config = (uint8_t *)&ser_fcfg;

  TEST_CHECK(os_usb_serial_driver.probe(&ser_desc, NULL).code == OS_OK);
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_serial sh = OS_USB_SERIAL_INVALID;
    rt_usb_ser_listener *sl = (rt_usb_ser_listener *)calloc(1u, sizeof(*sl));
    TEST_CHECK(sl != NULL);
    sl->base.on_event = rt_usb_ser_on_event;
    sl->magic = UINT32_C(0x11223344);
    TEST_CHECK(nxsem_init(&sl->in_cb_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_serial_open_device(&ser_desc, &sh).code == OS_OK);
    TEST_CHECK(os_usb_serial_set_listener(sh, &sl->base,
                                          OS_USB_SERIAL_EV_ALL).code == OS_OK);

    TEST_CHECK(test_thread_start(&th, rt_usb_fn_set_config_worker,
                                 &ser_inst.port.fn));
    TEST_CHECK(nxsem_wait_uninterruptible(&sl->in_cb_sem) == 0);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_usb_serial_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&sl->cb_done, __ATOMIC_ACQUIRE));
    (void)nxsem_destroy(&sl->in_cb_sem);
    free(sl);
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  /* 3) S1-BUG-18: os_usb_bulk_family_reset under -ECANCELED with active callback */
  memset(&bulk_inst, 0, sizeof(bulk_inst));
  memset(&bulk_fcfg, 0, sizeof(bulk_fcfg));
  bulk_fcfg.rx_buf = g_rt_bulk_rx_buf;
  bulk_fcfg.rx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_rx_buf);
  bulk_fcfg.tx_buf = g_rt_bulk_tx_buf;
  bulk_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_tx_buf);
  bulk_fcfg.fs_mps = 64u;
  bulk_fcfg.hs_mps = 64u;
  bulk_fcfg.first_interface = 2u;
  bulk_fcfg.ep_bulk_in = 3u;
  bulk_fcfg.ep_bulk_out = 3u;

  memset(&bulk_desc, 0, sizeof(bulk_desc));
  bulk_desc.name = "usb_bulk_rt";
  bulk_desc.family = OS_FAMILY_USB_BULK;
  bulk_desc.state = OS_DEVICE_STATE_READY;
  bulk_desc.parent = &udev_desc;
  bulk_desc.runtime = (uint8_t *)&bulk_inst;
  bulk_desc.family_config = (uint8_t *)&bulk_fcfg;

  TEST_CHECK(os_usb_bulk_driver.probe(&bulk_desc, NULL).code == OS_OK);
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_bulk bh = OS_USB_BULK_INVALID;
    rt_usb_bulk_listener *bl = (rt_usb_bulk_listener *)calloc(1u, sizeof(*bl));
    TEST_CHECK(bl != NULL);
    bl->base.on_event = rt_usb_bulk_on_event;
    bl->magic = UINT32_C(0x22334455);
    TEST_CHECK(nxsem_init(&bl->in_cb_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_bulk_open_device(&bulk_desc, &bh).code == OS_OK);
    TEST_CHECK(os_usb_bulk_set_listener(bh, &bl->base,
                                        OS_USB_BULK_EV_ALL).code == OS_OK);

    TEST_CHECK(test_thread_start(&th, rt_usb_fn_set_config_worker,
                                 &bulk_inst.port.fn));
    TEST_CHECK(nxsem_wait_uninterruptible(&bl->in_cb_sem) == 0);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_usb_bulk_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&bl->cb_done, __ATOMIC_ACQUIRE));
    (void)nxsem_destroy(&bl->in_cb_sem);
    free(bl);
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  /* 4) S1-BUG-18: os_usb_net_family_reset under -ECANCELED with active callback */
  memset(&net_inst, 0, sizeof(net_inst));
  memset(&net_fcfg, 0, sizeof(net_fcfg));
  net_fcfg.netif_prefix = "usb";
  net_fcfg.mac.data = g_rt_net_mac;
  net_fcfg.mac.len = 6u;
  net_fcfg.ntb_rx_buf = g_rt_net_ntb_rx;
  net_fcfg.ntb_rx_bytes = (uint32_t)sizeof(g_rt_net_ntb_rx);
  net_fcfg.ntb_tx_buf = g_rt_net_ntb_tx;
  net_fcfg.ntb_tx_bytes = (uint32_t)sizeof(g_rt_net_ntb_tx);
  net_fcfg.notify_buf = g_rt_net_notify;
  net_fcfg.notify_buf_bytes = (uint32_t)sizeof(g_rt_net_notify);
  net_fcfg.ntb_in_max_bytes = 2048u;
  net_fcfg.ntb_out_max_bytes = 2048u;
  net_fcfg.fs_mps = 64u;
  net_fcfg.hs_mps = 64u;
  net_fcfg.first_interface = 3u;
  net_fcfg.interface_count = 2u;
  net_fcfg.ep_int_in = 4u;
  net_fcfg.ep_bulk_in = 5u;
  net_fcfg.ep_bulk_out = 5u;

  memset(&net_desc, 0, sizeof(net_desc));
  net_desc.name = "usb_net_rt";
  net_desc.family = OS_FAMILY_USB_NET;
  net_desc.state = OS_DEVICE_STATE_READY;
  net_desc.parent = &udev_desc;
  net_desc.runtime = (uint8_t *)&net_inst;
  net_desc.family_config = (uint8_t *)&net_fcfg;

  TEST_CHECK(os_usb_net_driver.probe(&net_desc, NULL).code == OS_OK);
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_net nh = OS_USB_NET_INVALID;
    rt_usb_net_listener *nl = (rt_usb_net_listener *)calloc(1u, sizeof(*nl));
    TEST_CHECK(nl != NULL);
    nl->base.on_event = rt_usb_net_on_event;
    nl->magic = UINT32_C(0x33445566);
    TEST_CHECK(nxsem_init(&nl->in_cb_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_net_open_device(&net_desc, &nh).code == OS_OK);
    TEST_CHECK(os_usb_net_set_listener(nh, &nl->base,
                                       OS_USB_NET_EV_ALL).code == OS_OK);

    TEST_CHECK(test_thread_start(&th, rt_usb_net_link_up_worker,
                                 &net_inst.port.fn));
    TEST_CHECK(nxsem_wait_uninterruptible(&nl->in_cb_sem) == 0);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_usb_net_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&nl->cb_done, __ATOMIC_ACQUIRE));
    (void)nxsem_destroy(&nl->in_cb_sem);
    free(nl);
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  /* 5) S1-BUG-21: os_usb_msc_close() under -ECANCELED MUST detach os_block */
  {
    static const uint8_t k_zero_fp[OS_DTB_FINGERPRINT_BYTES] = { 0u };
    static const os_driver_entry drvs[] =
    {
      { .compatible = "rt,msc-blk", .driver = &g_rt_msc_blk_drv, .family = OS_FAMILY_BLOCK }
    };
    static const os_family_entry fams[] =
    {
      {
        .name = "block",
        .family = OS_FAMILY_BLOCK,
        .family_config_size = 0u,
        .family_config_align = 1u,
        .flags = OS_FAMILY_FLAG_SESSION_PARKED,
        .dev_align = (uint32_t)_Alignof(os_block_dev),
        .dev_pool = (uint8_t *)&g_msc_blk_dev,
        .dev_stride = (uint32_t)sizeof(os_block_dev),
        .dev_capacity = 1u,
        .reset = os_block_family_reset
      }
    };
    static os_device_desc plat_devs[2];
    static _Alignas(8) uint8_t cfg_arena[512];
    static uint8_t dtb_buf[1536];
    rt_fdt_builder fb;
    os_platform_boot_desc bd;
    uint32_t dtb_len;
    os_usb_msc msc = OS_USB_MSC_INVALID;
    os_block verify_blk = OS_BLOCK_INVALID;

    os_platform_reset();
    os_block_family_reset();
    host_fs_reset_blockdrivers();
    memset(&g_msc_blk_hw, 0, sizeof(g_msc_blk_hw));
    memset(&g_msc_blk_dev, 0, sizeof(g_msc_blk_dev));
    memset(&g_msc_blk_fcfg, 0, sizeof(g_msc_blk_fcfg));
    g_msc_blk_fcfg.vfs_path = "/dev/mscblk0";
    g_msc_blk_fcfg.max_hz = 25000000u;
    g_msc_blk_fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
    g_msc_blk_fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

    memset(&fb, 0, sizeof(fb));
    rt_fb_begin(&fb, "");
    rt_fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
    fb.crc_off = fb.slen + 12u;
    rt_fb_prop_u32(&fb, "crc32", 0u);
    rt_fb_prop(&fb, "firmware-fingerprint", k_zero_fp,
               OS_DTB_FINGERPRINT_BYTES);
    rt_fb_prop_str(&fb, "board", "rt-msc-test");
    rt_fb_begin(&fb, "chosen");
    rt_fb_end(&fb);
    rt_fb_begin(&fb, "aliases");
    rt_fb_end(&fb);
    rt_fb_begin(&fb, "providers");
    rt_fb_prop_u32(&fb, "count", 0u);
    rt_fb_end(&fb);
    rt_fb_begin(&fb, "devices");
    rt_fb_prop_u32(&fb, "count", 1u);
    rt_fb_begin(&fb, "mscblk");
    rt_fb_prop_u32(&fb, "phandle", 1u);
    rt_fb_prop_str(&fb, "compatible", "rt,msc-blk");
    rt_fb_prop_str(&fb, "family", "block");
    rt_fb_prop_u32(&fb, "init-level", 30u);
    rt_fb_begin(&fb, "hw-config");
    rt_fb_end(&fb);
    rt_fb_begin(&fb, "resources");
    rt_fb_prop_u32(&fb, "count", 0u);
    rt_fb_end(&fb);
    rt_fb_end(&fb);
    rt_fb_end(&fb);
    rt_fb_end(&fb);
    dtb_len = rt_fb_finish(&fb, dtb_buf, (uint32_t)sizeof(dtb_buf));
    TEST_CHECK(dtb_len > 0u);

    memset(plat_devs, 0, sizeof(plat_devs));
    memset(&bd, 0, sizeof(bd));
    bd.drivers = drvs;
    bd.driver_count = 1u;
    bd.families = fams;
    bd.family_count = 1u;
    bd.devices = plat_devs;
    bd.device_capacity = 2u;
    bd.config_arena = cfg_arena;
    bd.config_arena_bytes = sizeof(cfg_arena);
    TEST_CHECK(os_platform_boot(dtb_buf, dtb_len, &bd).code == OS_OK);

    memset(&msc_inst, 0, sizeof(msc_inst));
    memset(&msc_fcfg, 0, sizeof(msc_fcfg));
    msc_fcfg.vendor_str = "TEST";
    msc_fcfg.product_str = "RT_MSC";
    msc_fcfg.revision_str = "1.0";
    msc_fcfg.io_buf = g_rt_msc_io_buf;
    msc_fcfg.io_buf_bytes = (uint32_t)sizeof(g_rt_msc_io_buf);
    msc_fcfg.cbw_csw_buf = g_rt_msc_cbw_buf;
    msc_fcfg.cbw_csw_bytes = (uint32_t)sizeof(g_rt_msc_cbw_buf);
    msc_fcfg.fs_mps = 64u;
    msc_fcfg.hs_mps = 64u;
    msc_fcfg.first_interface = 5u;
    msc_fcfg.ep_bulk_in = 6u;
    msc_fcfg.ep_bulk_out = 6u;

    memset(&msc_desc, 0, sizeof(msc_desc));
    msc_desc.name = "usb_msc_rt";
    msc_desc.family = OS_FAMILY_USB_MSC;
    msc_desc.state = OS_DEVICE_STATE_READY;
    msc_desc.parent = &udev_desc;
    msc_desc.runtime = (uint8_t *)&msc_inst;
    msc_desc.family_config = (uint8_t *)&msc_fcfg;

    TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
    TEST_CHECK(os_usb_msc_open_device(&msc_desc, &msc).code == OS_OK);
    TEST_CHECK(os_usb_msc_attach_media_path(msc, "/dev/typed/mscblk",
                                            false).code == OS_OK);

    /* Confirm block handle is exclusively held by MSC */
    TEST_CHECK(os_block_open_path("/dev/typed/mscblk",
                                  &verify_blk).code == OS_BUSY);

    /* Bounded close detaches os_block cleanly (uncontended trywait path) */
    TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500)).code == OS_OK);
    TEST_CHECK(os_block_open_path("/dev/typed/mscblk",
                                  &verify_blk).code == OS_OK);
    TEST_CHECK(os_block_close(verify_blk, OS_DEADLINE_MS(500)).code == OS_OK);

    /* Reset under -ECANCELED: media_lock force-acquire MUST detach os_block */
    TEST_CHECK(os_usb_msc_open_device(&msc_desc, &msc).code == OS_OK);
    TEST_CHECK(os_usb_msc_attach_media_path(msc, "/dev/typed/mscblk",
                                            false).code == OS_OK);
    TEST_CHECK(os_block_open_path("/dev/typed/mscblk",
                                  &verify_blk).code == OS_BUSY);
    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_usb_msc_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();
    TEST_CHECK(hits > 0u);

    /* Block handle MUST now be free (not leaked!) */
    TEST_CHECK(os_block_open_path("/dev/typed/mscblk",
                                  &verify_blk).code == OS_OK);
    TEST_CHECK(os_block_close(verify_blk, OS_DEADLINE_MS(500)).code == OS_OK);

    os_usb_msc_family_reset();
    os_platform_reset();
    os_block_family_reset();
    host_fs_reset_blockdrivers();
  }

  /* 6) RV-01 concurrent stress: service_start() vs os_usb_msc_family_reset() under -ECANCELED */
  {
    uint32_t total_hits = 0u;

    for (iter = 0u; iter < 25u; iter++)
      {
        os_usb_msc msc = OS_USB_MSC_INVALID;
        rt_msc_rv01_ctx rctx;

        memset(&msc_inst, 0, sizeof(msc_inst));
        TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_msc_open_device(&msc_desc, &msc).code == OS_OK);

        rctx.msc = msc;
        rctx.stop = false;
        TEST_CHECK(test_thread_start(&th, rt_msc_rv01_worker, &rctx));
        test_sleep_ms(2u);

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 4u);
        os_usb_msc_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        __atomic_store_n(&rctx.stop, true, __ATOMIC_RELEASE);
        TEST_CHECK(test_thread_join(th));
        TEST_CHECK(!msc_inst.port.service_running);
      }

    TEST_CHECK(total_hits > 0u);
  }

  os_usb_dev_family_reset();
  return 0;
}

/* =========================================================================
 * T1-SDMMC-DMA-01: DMA Window Swap UAF & SDMMC Concurrent Reset (S1-BUG-23, 24)
 * ========================================================================= */

static _Alignas(64) uint8_t g_dma_win_a[4096];
static _Alignas(64) uint8_t g_dma_win_b[4096];

typedef struct rt_dma_val_ctx
{
  volatile bool stop;
  volatile bool failed;
  uint32_t      calls;
} rt_dma_val_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_dma_validate_worker(void *arg)
{
  rt_dma_val_ctx *ctx = (rt_dma_val_ctx *)arg;
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_result r = os_dma_validate_cpu_span_access((uintptr_t)g_dma_win_a,
                                                    256u,
                                                    OS_MEMORY_ACCESS_RW);
      if (r.code != OS_OK)
        {
          __atomic_store_n(&ctx->failed, true, __ATOMIC_RELEASE);
          break;
        }
      ctx->calls++;
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_dma_validate_concurrent_topology_swap(void)
{
  os_memory_window wins_a[1];
  os_memory_window wins_b[2];
  os_memory_topology topo_a;
  os_memory_topology topo_b;
  rt_dma_val_ctx rctx[2];
  test_thread_t th[2];
  uint32_t i;

  os_dma_reset();
  memset(wins_a, 0, sizeof(wins_a));
  memset(wins_b, 0, sizeof(wins_b));
  memset(&topo_a, 0, sizeof(topo_a));
  memset(&topo_b, 0, sizeof(topo_b));

  wins_a[0].name = "SRAM_A";
  wins_a[0].cpu_base = (uintptr_t)g_dma_win_a;
  wins_a[0].dma_base = (uintptr_t)g_dma_win_a;
  wins_a[0].size = sizeof(g_dma_win_a);
  wins_a[0].master_mask = UINT64_C(1);
  wins_a[0].access = OS_MEMORY_ACCESS_RW;
  wins_a[0].cache_policy = OS_CACHE_POLICY_NONE;

  wins_b[0] = wins_a[0];
  wins_b[1].name = "SRAM_B";
  wins_b[1].cpu_base = (uintptr_t)g_dma_win_b;
  wins_b[1].dma_base = (uintptr_t)g_dma_win_b;
  wins_b[1].size = sizeof(g_dma_win_b);
  wins_b[1].master_mask = UINT64_C(1);
  wins_b[1].access = OS_MEMORY_ACCESS_RW;
  wins_b[1].cache_policy = OS_CACHE_POLICY_NONE;

  topo_a.windows = wins_a;
  topo_a.window_count = 1u;
  topo_b.windows = wins_b;
  topo_b.window_count = 2u;

  TEST_CHECK(os_dma_set_memory_topology(&topo_a).code == OS_OK);

  memset(rctx, 0, sizeof(rctx));
  TEST_CHECK(test_thread_start(&th[0], rt_dma_validate_worker, &rctx[0]));
  TEST_CHECK(test_thread_start(&th[1], rt_dma_validate_worker, &rctx[1]));

  /* S1-BUG-23: 240+ topology window swaps racing with cpu_span_access -> 0 UAF */
  for (i = 0u; i < 240u; i++)
    {
      const os_memory_topology *t = ((i & 1u) == 0u) ? &topo_b : &topo_a;
      TEST_CHECK(os_dma_set_memory_topology(t).code == OS_OK);
    }

  __atomic_store_n(&rctx[0].stop, true, __ATOMIC_RELEASE);
  __atomic_store_n(&rctx[1].stop, true, __ATOMIC_RELEASE);
  TEST_CHECK(test_thread_join(th[0]));
  TEST_CHECK(test_thread_join(th[1]));
  TEST_CHECK(!rctx[0].failed && !rctx[1].failed);
  TEST_CHECK(rctx[0].calls > 0u || rctx[1].calls > 0u);

  os_dma_reset();
  return 0;
}

typedef struct rt_sd_hc
{
  os_sdmmc_hc_backend base;
  spinlock_t          lock;
  bool                present;
  bool                app_cmd_next;
} rt_sd_hc;

static void rt_set_r2_bits(uint32_t resp[4], uint32_t hi, uint32_t lo, uint32_t v)
{
  uint32_t b;
  for (b = lo; b <= hi; b++)
    {
      uint32_t bit_in_v = b - lo;
      uint32_t word_idx = 3u - (b / 32u);
      uint32_t bit_idx = b % 32u;
      if (((v >> bit_in_v) & 1u) != 0u)
        {
          resp[word_idx] |= (UINT32_C(1) << bit_idx);
        }
      else
        {
          resp[word_idx] &= ~(UINT32_C(1) << bit_idx);
        }
    }
}

static os_result rt_sd_acquire_bus_hw(os_sdmmc_hc_backend *hc)
{
  (void)hc;
  return OS_RESULT_OK;
}

static void rt_sd_release_bus_hw(os_sdmmc_hc_backend *hc)
{
  (void)hc;
}

static os_result rt_sd_set_bus(os_sdmmc_hc_backend *hc,
                               const os_sdmmc_bus_config *cfg,
                               uint32_t *out_actual_hz)
{
  (void)hc;
  if (out_actual_hz != NULL && cfg != NULL)
    {
      *out_actual_hz = cfg->target_hz;
    }
  return OS_RESULT_OK;
}

static os_result rt_sd_power_up(os_sdmmc_hc_backend *hc)
{
  (void)hc;
  return OS_RESULT_OK;
}

static void rt_sd_power_off(os_sdmmc_hc_backend *hc)
{
  (void)hc;
}

static os_result rt_sd_get_signals(os_sdmmc_hc_backend *hc,
                                   bool *out_present,
                                   bool *out_wp)
{
  rt_sd_hc *m = OS_CONTAINER_OF(hc, rt_sd_hc, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  *out_present = m->present;
  *out_wp = false;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result rt_sd_wait_busy(os_sdmmc_hc_backend *hc,
                                 os_deadline deadline,
                                 const volatile bool *abort_flag)
{
  (void)hc;
  (void)deadline;
  if (abort_flag != NULL && *abort_flag)
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result rt_sd_exec_cmd(os_sdmmc_hc_backend *hc,
                                os_sdmmc_cmd *cmd,
                                os_deadline deadline,
                                const volatile bool *abort_flag)
{
  rt_sd_hc *m = OS_CONTAINER_OF(hc, rt_sd_hc, base);
  bool present;
  bool is_app;
  irqstate_t flags;
  (void)deadline;

  if (abort_flag != NULL && *abort_flag)
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  flags = spin_lock_irqsave(&m->lock);
  present = m->present;
  is_app = m->app_cmd_next;
  m->app_cmd_next = (cmd->cmd_index == 55u);
  spin_unlock_irqrestore(&m->lock, flags);

  if (!present)
    {
      return os_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  memset(cmd->resp, 0, sizeof(cmd->resp));
  if (is_app && cmd->cmd_index == 41u)
    {
      cmd->resp[0] = UINT32_C(0xC0FF8000); /* BUSY=1, CCS=1 (SDHC) */
      return OS_RESULT_OK;
    }

  switch (cmd->cmd_index)
    {
      case 0u:
        return OS_RESULT_OK;
      case 8u:
        cmd->resp[0] = cmd->arg;
        return OS_RESULT_OK;
      case 2u:
        rt_set_r2_bits(cmd->resp, 127u, 120u, 0x03u);
        return OS_RESULT_OK;
      case 3u:
        cmd->resp[0] = (UINT32_C(0x1234) << 16u) | (3u << 9u);
        return OS_RESULT_OK;
      case 9u:
        /* CSD v2.0: 33,554,432 sectors (16 GB SDHC) */
        rt_set_r2_bits(cmd->resp, 127u, 126u, 1u);
        rt_set_r2_bits(cmd->resp, 69u, 48u, 32767u);
        return OS_RESULT_OK;
      case 7u:
      case 12u:
      case 13u:
      case 16u:
      case 55u:
        cmd->resp[0] = (4u << 9u) | UINT32_C(0x00000100) |
                       (cmd->cmd_index == 55u ? UINT32_C(0x00000020) : 0u);
        return OS_RESULT_OK;
      default:
        cmd->resp[0] = (4u << 9u) | UINT32_C(0x00000100);
        return OS_RESULT_OK;
    }
}

static os_result rt_sd_xfer_poll(os_sdmmc_hc_backend *hc,
                                 os_sdmmc_cmd *cmd,
                                 const uint8_t *tx_buf,
                                 uint8_t *rx_buf,
                                 uint32_t byte_len,
                                 uint8_t block_size_log2,
                                 uint32_t data_timeout_ms,
                                 os_deadline deadline,
                                 const volatile bool *abort_flag)
{
  rt_sd_hc *m = OS_CONTAINER_OF(hc, rt_sd_hc, base);
  bool present;
  irqstate_t flags;
  (void)tx_buf;
  (void)block_size_log2;
  (void)data_timeout_ms;
  (void)deadline;

  if (abort_flag != NULL && *abort_flag)
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  flags = spin_lock_irqsave(&m->lock);
  present = m->present;
  m->app_cmd_next = false;
  spin_unlock_irqrestore(&m->lock, flags);

  if (!present)
    {
      return os_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  cmd->resp[0] = (4u << 9u) | UINT32_C(0x00000100);
  if (rx_buf != NULL && byte_len > 0u)
    {
      if (cmd->cmd_index == 51u && byte_len == 8u)
        {
          memset(rx_buf, 0, 8u);
          rx_buf[0] = 0x02u; /* SD_SPEC = 2 */
          rx_buf[1] = 0x01u; /* 1-bit bus */
        }
      else
        {
          memset(rx_buf, 0x77u, byte_len);
        }
    }
  return OS_RESULT_OK;
}

static bool rt_sd_abort_halt(os_sdmmc_hc_backend *hc)
{
  (void)hc;
  return true;
}

static void rt_sd_wake_waiters(os_sdmmc_hc_backend *hc)
{
  (void)hc;
}

static void rt_sd_deinit_hw(os_sdmmc_hc_backend *hc)
{
  (void)hc;
}

static const os_sdmmc_hc_backend_ops g_rt_sd_ops =
{
  .acquire_bus_hw   = rt_sd_acquire_bus_hw,
  .release_bus_hw   = rt_sd_release_bus_hw,
  .set_bus          = rt_sd_set_bus,
  .power_up_clocks  = rt_sd_power_up,
  .power_off        = rt_sd_power_off,
  .get_slot_signals = rt_sd_get_signals,
  .exec_cmd         = rt_sd_exec_cmd,
  .wait_busy        = rt_sd_wait_busy,
  .xfer_poll        = rt_sd_xfer_poll,
  .abort_halt       = rt_sd_abort_halt,
  .wake_waiters     = rt_sd_wake_waiters,
  .deinit_hw        = rt_sd_deinit_hw
};

typedef struct rt_sd_xfer_ctx
{
  const os_device_desc *dev;
  volatile bool         stop;
  volatile bool         bad_geom;
  uint32_t              ops_done;
} rt_sd_xfer_ctx;

static test_thread_ret_t TEST_THREAD_CALL rt_sd_xfer_worker(void *arg)
{
  rt_sd_xfer_ctx *ctx = (rt_sd_xfer_ctx *)arg;
  uint8_t buf[1024];

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_block h = OS_BLOCK_INVALID;
      if (os_block_open_device(ctx->dev, &h).code == OS_OK)
        {
          os_block_info info;
          if (os_block_get_info(h, &info).code == OS_OK)
            {
              /* Must never see torn sector_count (either 0 or full 33,554,432) */
              if (info.sector_count != 0u &&
                  info.sector_count != UINT64_C(33554432))
                {
                  __atomic_store_n(&ctx->bad_geom, true, __ATOMIC_RELEASE);
                }
            }
          (void)os_block_read(h, 0u, buf, 2u, OS_DEADLINE_MS(100));
          (void)os_block_close(h, OS_DEADLINE_MS(100));
          ctx->ops_done++;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_sdmmc_concurrent_transfer_vs_remove_reset(void)
{
  static _Alignas(64) os_sdmmc_slot slot;
  static os_block_dev bdev;
  static os_block_family_config_t fcfg;
  static os_device_desc dev;
  static rt_sd_hc hc;
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * 512u,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  rt_sd_xfer_ctx wctx;
  test_thread_t th;
  uint32_t iter;

  /* S1-BUG-24: concurrent SDMMC transfer vs card remove & reset (20 iterations) */
  for (iter = 0u; iter < 20u; iter++)
    {
      irqstate_t flags;

      os_block_family_reset();
      host_fs_reset_blockdrivers();
      memset(&slot, 0, sizeof(slot));
      memset(&bdev, 0, sizeof(bdev));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&dev, 0, sizeof(dev));
      memset(&hc, 0, sizeof(hc));

      fcfg.vfs_path = "/dev/rtsd0";
      fcfg.max_hz = 25000000u;
      fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
      fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

      dev.name = "sdmmc_rt";
      dev.family = OS_FAMILY_BLOCK;
      dev.state = OS_DEVICE_STATE_READY;
      dev.runtime = (uint8_t *)&bdev;
      dev.family_config = (uint8_t *)&fcfg;

      spin_lock_init(&hc.lock);
      hc.base.ops = &g_rt_sd_ops;
      hc.present = true;

      TEST_CHECK(os_sdmmc_slot_init(&slot, &dev, &hc.base, &caps).code == OS_OK);

      memset(&wctx, 0, sizeof(wctx));
      wctx.dev = &dev;
      TEST_CHECK(test_thread_start(&th, rt_sd_xfer_worker, &wctx));
      test_sleep_ms(2u);

      /* Hot-remove & hot-insert mid-transfer */
      flags = spin_lock_irqsave(&hc.lock);
      hc.present = false;
      spin_unlock_irqrestore(&hc.lock, flags);
      os_sdmmc_hc_notify_card_detect(&slot, false);

      test_sleep_ms(1u);

      flags = spin_lock_irqsave(&hc.lock);
      hc.present = true;
      spin_unlock_irqrestore(&hc.lock, flags);
      os_sdmmc_hc_notify_card_detect(&slot, true);

      test_sleep_ms(1u);

      /* Concurrent family reset while transfers are still hammering slot */
      os_block_family_reset();
      __atomic_store_n(&wctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(th));
      TEST_CHECK(!wctx.bad_geom);
      host_fs_reset_blockdrivers();
    }

  return 0;
}

/* =========================================================================
 * Round-2 Deterministic Closure Tests:
 * A1-P0-1..5, A1-P1-1..2, A1-P2-1, A2-P0-1
 * ========================================================================= */

typedef struct r2_delayed_post_ctx
{
  sem_t   *sem;
  uint32_t delay_ms;
} r2_delayed_post_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_delayed_post_worker(void *arg)
{
  r2_delayed_post_ctx *ctx = (r2_delayed_post_ctx *)arg;
  test_sleep_ms(ctx->delay_ms);
  (void)nxsem_post(ctx->sem);
  return TEST_THREAD_RET_ZERO;
}

/* --- (a) A2-P0-1, A1-P0-3, A1-P0-5: os_typed_session OPEN_ACTIVE,
 *         CLOSE_ACTIVE, wait_quiesce_keep_close, quiesce_posting --- */

typedef struct r2_sess_open_ctx
{
  os_typed_registry *reg;
  os_typed_dev_sync *sync;
  os_typed_session  *s;
  sem_t              entered_sem;
  sem_t              release_sem;
  bool               commit_returned;
  volatile bool      rollback_done;
} r2_sess_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_sess_open_worker(void *arg)
{
  r2_sess_open_ctx *ctx = (r2_sess_open_ctx *)arg;
  uint32_t h = 0u;

  if (os_typed_reg_begin_open(ctx->reg, ctx->sync, OS_DOMAIN_CORE, &h).code == OS_OK)
    {
      (void)nxsem_post(&ctx->entered_sem);
      (void)nxsem_wait_uninterruptible(&ctx->release_sem);
      ctx->commit_returned = os_typed_session_commit_open(ctx->s);
      if (!ctx->commit_returned)
        {
          test_sleep_ms(3u);
          __atomic_store_n(&ctx->rollback_done, true, __ATOMIC_RELEASE);
          os_typed_session_abort_open(ctx->s);
        }
    }
  else
    {
      (void)nxsem_post(&ctx->entered_sem);
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_sess_close_ctx
{
  os_typed_session *s;
  uint32_t          handle;
  sem_t             closing_sem;
  volatile bool     keep_close_ok;
  volatile bool     finished;
} r2_sess_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_sess_close_worker(void *arg)
{
  r2_sess_close_ctx *ctx = (r2_sess_close_ctx *)arg;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&ctx->s->lock);
  res = os_typed_session_begin_close_locked(ctx->s, ctx->handle, OS_DOMAIN_CORE);
  spin_unlock_irqrestore(&ctx->s->lock, flags);
  if (res.code == OS_OK)
    {
      /* First wait times out immediately -> CLOSE_ACTIVE must remain latched */
      os_result w1 = os_typed_session_wait_quiesce_keep_close(
        ctx->s, OS_DEADLINE_IMMEDIATE, OS_DOMAIN_CORE);
      bool latched;
      flags = spin_lock_irqsave(&ctx->s->lock);
      latched = (os_typed_session_state_locked(ctx->s) ==
                 OS_TYPED_SESS_CLOSING) &&
                os_typed_session_is_teardown_locked(ctx->s);
      spin_unlock_irqrestore(&ctx->s->lock, flags);
      if (w1.code == OS_TIMEOUT && latched)
        {
          __atomic_store_n(&ctx->keep_close_ok, true, __ATOMIC_RELEASE);
        }

      (void)nxsem_post(&ctx->closing_sem);
      if (os_typed_session_wait_quiesce_keep_close(
            ctx->s, OS_DEADLINE_MS(2000), OS_DOMAIN_CORE).code == OS_OK)
        {
          test_sleep_ms(4u);
          __atomic_store_n(&ctx->finished, true, __ATOMIC_RELEASE);
          os_typed_session_finish_close(ctx->s);
        }
      else
        {
          os_typed_session_cancel_close(ctx->s);
        }
    }
  else
    {
      (void)nxsem_post(&ctx->closing_sem);
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_sess_posting_ctx
{
  os_typed_session *s;
  sem_t             ready_sem;
  volatile bool     notify_done;
  uint32_t          wake_seen;
} r2_sess_posting_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_sess_posting_worker(void *arg)
{
  r2_sess_posting_ctx *ctx = (r2_sess_posting_ctx *)arg;
  irqstate_t flags;
  os_typed_waiter *wake;

  (void)nxsem_post(&ctx->ready_sem);
  for (;;)
    {
      bool has_waiter;
      flags = spin_lock_irqsave(&ctx->s->lock);
      has_waiter = !os_typed_wq_empty_locked(&ctx->s->_quiesce_waiters);
      if (has_waiter)
        {
          wake = os_typed_session_leave_op_locked(ctx->s);
          spin_unlock_irqrestore(&ctx->s->lock, flags);
          break;
        }
      spin_unlock_irqrestore(&ctx->s->lock, flags);
      test_sleep_ms(1u);
    }

  ctx->wake_seen = (wake != NULL) ? 1u : 0u;
  /* Sleep while waiter is harvested and active_ops == 0! */
  test_sleep_ms(5u);
  __atomic_store_n(&ctx->notify_done, true, __ATOMIC_RELEASE);
  os_typed_wq_post(wake);
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_core_session_open_close_quiesce_posting_cancel(void)
{
  os_typed_registry reg;
  os_typed_dev_sync sync;
  test_thread_t th;
  test_thread_t rel_th;
  uint32_t hits;
  uint32_t h = 0u;

  /* Part 1: OPEN_ACTIVE vs wait_quiesce_force under -ECANCELED */
  {
    r2_sess_open_ctx octx;
    r2_delayed_post_ctx pctx;

    TEST_CHECK(rt_reg_init_slot(&reg, &sync, 1u).code == OS_OK);
    memset(&octx, 0, sizeof(octx));
    octx.reg = &reg;
    octx.sync = &sync;
    octx.s = &sync.session;
    octx.commit_returned = true;
    TEST_CHECK(nxsem_init(&octx.entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&octx.release_sem, 0, 0) == 0);

    TEST_CHECK(test_thread_start(&th, r2_sess_open_worker, &octx));
    TEST_CHECK(nxsem_wait_uninterruptible(&octx.entered_sem) == 0);

    pctx.sem = &octx.release_sem;
    pctx.delay_ms = 4u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_typed_session_wait_quiesce_force(&sync.session);
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&octx.rollback_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(!octx.commit_returned);
    TEST_CHECK(!rt_sess_has_handle_locked(&sync.session) &&
               os_typed_session_is_teardown_locked(&sync.session));
    TEST_CHECK(os_typed_session_is_resetting_locked(&sync.session));
    TEST_CHECK(!rt_sess_in_transition_locked(&sync.session));
    TEST_CHECK(os_typed_wq_empty_locked(&sync.session._quiesce_waiters));
    TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_CORE, &h).code ==
               OS_UNAVAILABLE);

    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(th));
    (void)nxsem_destroy(&octx.entered_sem);
    (void)nxsem_destroy(&octx.release_sem);
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, rt_reg_pass2_destroy_session, NULL);
  }

  /* Part 2: begin_close_locked + wait_quiesce_keep_close + finish_close preserves FORCE_RESET */
  {
    r2_sess_close_ctx cctx;

    TEST_CHECK(rt_reg_init_slot(&reg, &sync, 2u).code == OS_OK);
    TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_CORE, &h).code == OS_OK);
    TEST_CHECK(os_typed_session_commit_open(&sync.session));
    TEST_CHECK(os_typed_session_acquire_op(&sync.session, h, OS_DOMAIN_CORE, false, NULL).code ==
               OS_OK);

    memset(&cctx, 0, sizeof(cctx));
    cctx.s = &sync.session;
    cctx.handle = h;
    TEST_CHECK(nxsem_init(&cctx.closing_sem, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th, r2_sess_close_worker, &cctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&cctx.closing_sem) == 0);
    TEST_CHECK(__atomic_load_n(&cctx.keep_close_ok, __ATOMIC_ACQUIRE));

    /* Release op so closer proceeds to finish_close after 4ms */
    os_typed_session_release_op(&sync.session);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_typed_session_wait_quiesce_force(&sync.session);
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&cctx.finished, __ATOMIC_ACQUIRE));
    TEST_CHECK(!rt_sess_has_handle_locked(&sync.session) &&
               os_typed_session_is_teardown_locked(&sync.session));
    TEST_CHECK(os_typed_session_is_resetting_locked(&sync.session));
    TEST_CHECK(!rt_sess_in_transition_locked(&sync.session));
    TEST_CHECK(os_typed_wq_empty_locked(&sync.session._quiesce_waiters));

    TEST_CHECK(test_thread_join(th));
    (void)nxsem_destroy(&cctx.closing_sem);
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, rt_reg_pass2_destroy_session, NULL);
  }

  /* Part 3: quiesce_posting drain when active_ops == 0 under -ECANCELED */
  {
    r2_sess_posting_ctx pctx;

    TEST_CHECK(rt_reg_init_slot(&reg, &sync, 3u).code == OS_OK);
    TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_CORE, &h).code == OS_OK);
    TEST_CHECK(os_typed_session_commit_open(&sync.session));
    TEST_CHECK(os_typed_session_acquire_op(&sync.session, h, OS_DOMAIN_CORE, false, NULL).code ==
               OS_OK);

    memset(&pctx, 0, sizeof(pctx));
    pctx.s = &sync.session;
    TEST_CHECK(nxsem_init(&pctx.ready_sem, 0, 0) == 0);
    TEST_CHECK(test_thread_start(&th, r2_sess_posting_worker, &pctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&pctx.ready_sem) == 0);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_typed_session_wait_quiesce_force(&sync.session);
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&pctx.notify_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(os_typed_wq_empty_locked(&sync.session._quiesce_waiters));
    os_typed_reg_reset_two_pass(&reg, NULL, NULL, rt_reg_pass2_destroy_session, NULL); /* ASan traps UAF if wq_post still running */

    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(pctx.wake_seen > 0u);
    (void)nxsem_destroy(&pctx.ready_sem);
  }

  return 0;
}

/* --- (b) A1-P0-3: os_typed_listener_slot notify_inflight drain under -ECANCELED --- */

typedef struct r2_lslot_notify_ctx
{
  spinlock_t             *lock;
  os_typed_listener_slot *slot;
  sem_t                   entered_sem;
  volatile bool           notify_done;
  uint32_t                wake_seen;
} r2_lslot_notify_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_lslot_notify_worker(void *arg)
{
  r2_lslot_notify_ctx *ctx = (r2_lslot_notify_ctx *)arg;
  irqstate_t flags;
  os_typed_waiter *wake;

  flags = spin_lock_irqsave(ctx->lock);
  (void)os_typed_drain_try_enter_locked(&ctx->slot->callbacks);
  spin_unlock_irqrestore(ctx->lock, flags);
  (void)nxsem_post(&ctx->entered_sem);

  for (;;)
    {
      flags = spin_lock_irqsave(ctx->lock);
      if (!os_typed_wq_empty_locked(&ctx->slot->callbacks.waiters))
        {
          wake = os_typed_drain_leave_locked(&ctx->slot->callbacks);
          spin_unlock_irqrestore(ctx->lock, flags);
          break;
        }
      spin_unlock_irqrestore(ctx->lock, flags);
      test_sleep_ms(1u);
    }

  ctx->wake_seen = (wake != NULL) ? 1u : 0u;
  /* Hold harvested waiter while active callbacks == 0! */
  test_sleep_ms(5u);
  __atomic_store_n(&ctx->notify_done, true, __ATOMIC_RELEASE);
  os_typed_wq_post(wake);
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_core_listener_slot_notify_inflight_cancel(void)
{
  spinlock_t lock = SP_UNLOCKED;
  os_typed_listener_slot slot;
  r2_lslot_notify_ctx ctx;
  test_thread_t th;
  irqstate_t flags;
  uint32_t hits;

  spin_lock_init(&lock);
  TEST_CHECK(os_typed_listener_slot_init(&slot).code == OS_OK);

  memset(&ctx, 0, sizeof(ctx));
  ctx.lock = &lock;
  ctx.slot = &slot;
  TEST_CHECK(nxsem_init(&ctx.entered_sem, 0, 0) == 0);
  TEST_CHECK(test_thread_start(&th, r2_lslot_notify_worker, &ctx));
  TEST_CHECK(nxsem_wait_uninterruptible(&ctx.entered_sem) == 0);

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  flags = spin_lock_irqsave(&lock);
  os_typed_listener_slot_drain_locked(&slot, &lock, &flags);
  spin_unlock_irqrestore(&lock, flags);
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(__atomic_load_n(&ctx.notify_done, __ATOMIC_ACQUIRE));
  TEST_CHECK(os_typed_wq_empty_locked(&slot.callbacks.waiters));
  os_typed_listener_slot_destroy(&slot); /* ASan traps UAF if post still running */

  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(ctx.wake_seen > 0u);
  (void)nxsem_destroy(&ctx.entered_sem);
  return 0;
}

/* --- (c) A1-P0-1: os_usb_dev_close() vs os_usb_dev_family_reset() --- */

typedef struct r2_usb_dev_close_ctx
{
  os_usb_dev  h;
  os_deadline deadline;
  bool        inject_cancel;
  uint32_t    hits;
  os_result   res;
} r2_usb_dev_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_usb_dev_close_worker(void *arg)
{
  r2_usb_dev_close_ctx *ctx = (r2_usb_dev_close_ctx *)arg;
  if (ctx->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    }
  ctx->res = os_usb_dev_close(ctx->h, ctx->deadline);
  if (ctx->inject_cancel)
    {
      ctx->hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_usb_dev_reset_ctx
{
  uint32_t hits;
} r2_usb_dev_reset_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_usb_dev_reset_worker(void *arg)
{
  r2_usb_dev_reset_ctx *ctx = (r2_usb_dev_reset_ctx *)arg;
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 5u);
  os_usb_dev_family_reset();
  ctx->hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_usb_dev_close_vs_family_reset_no_deadlock(void)
{
  static os_usb_dev_instance inst;
  static os_usb_dev_family_config_t fcfg;
  static os_device_desc desc;
  static rt_udc_hw udc;
  uint32_t path_idx;

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.device_desc.data = g_rt_usb_dev_desc;
  fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  fcfg.string_table.data = g_rt_usb_str_tbl;
  fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  fcfg.ep0_buf = g_rt_usb_ep0_buf;
  fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  fcfg.max_endpoints = 8u;

  memset(&desc, 0, sizeof(desc));
  desc.name = "usb_dev_r2";
  desc.family = OS_FAMILY_USB_DEV;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&inst;
  desc.family_config = (uint8_t *)&fcfg;

  /* path_idx == 0: Path A (lifecycle_lock acquire fails while resetting == true)
   * path_idx == 1: Path B (lifecycle_lock acquired, then resetting == true observed)
   */
  for (path_idx = 0u; path_idx < 2u; path_idx++)
    {
      os_usb_dev h = OS_USB_DEV_INVALID;
      usb_dev_sync_priv *priv;
      r2_usb_dev_close_ctx cctx;
      r2_usb_dev_reset_ctx rctx;
      test_thread_t close_th;
      test_thread_t reset_th;
      uint32_t spins;

      os_usb_dev_family_reset();
      memset(&inst, 0, sizeof(inst));
      memset(&udc, 0, sizeof(udc));
      udc.base.ops = &g_rt_udc_ops;
      udc.port = (os_usb_dev_register_device(&desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
      TEST_CHECK(udc.port != NULL);
      TEST_CHECK(os_usb_dev_open_device(&desc, &h).code == OS_OK);

      priv = usb_dev_priv(udc.port);
      /* Pin lifecycle_lock so closer latches CLOSE_ACTIVE and blocks on lifecycle_lock */
      TEST_CHECK(os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                          OS_DEADLINE_INFINITE,
                                          OS_DOMAIN_USB).code == OS_OK);

      memset(&cctx, 0, sizeof(cctx));
      memset(&rctx, 0, sizeof(rctx));
      cctx.h = h;
      cctx.deadline = (path_idx == 0u) ? OS_DEADLINE_MS(150u)
                                       : OS_DEADLINE_MS(2000u);
      cctx.inject_cancel = false;

      TEST_CHECK(test_thread_start(&close_th, r2_usb_dev_close_worker, &cctx));

      /* Wait until closer has latched CLOSE_ACTIVE and is blocked on lifecycle_lock */
      for (spins = 0u; spins < 500u; spins++)
        {
          irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
          bool latched =
            (os_typed_session_state_locked(&priv->sync.session) ==
             OS_TYPED_SESS_CLOSING);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (latched)
            {
              break;
            }
          test_sleep_ms(1u);
        }
      TEST_CHECK(spins < 500u);

      TEST_CHECK(test_thread_start(&reset_th, r2_usb_dev_reset_worker, &rctx));
      /* Wait until reset_th enters OS_USB_DEV_PHASE_RESETTING */
      for (spins = 0u; spins < 500u; spins++)
        {
          irqstate_t flags = spin_lock_irqsave(&priv->lock);
          bool r =
            (usb_dev_phase_load_rlx(udc.port) == OS_USB_DEV_PHASE_RESETTING);
          spin_unlock_irqrestore(&priv->lock, flags);
          if (r)
            {
              break;
            }
          test_sleep_ms(1u);
        }
      TEST_CHECK(spins < 500u);

      if (path_idx == 0u)
        {
          /* Path A: keep lifecycle_lock held until close_th times out while
           * phase == RESETTING! Must cancel CLOSE_ACTIVE unconditionally.
           */
          TEST_CHECK(test_thread_join(close_th));
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          TEST_CHECK(test_thread_join(reset_th));
          TEST_CHECK(cctx.res.code == OS_TIMEOUT);
        }
      else
        {
          /* Path B: release lifecycle_lock while phase == RESETTING so
           * close_th acquires lifecycle_lock, observes resetting, releases
           * lifecycle_lock, and cancels CLOSE_ACTIVE cleanly.
           */
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          TEST_CHECK(test_thread_join(close_th));
          TEST_CHECK(test_thread_join(reset_th));
          TEST_CHECK(cctx.res.code == OS_NOT_FOUND);
        }

      TEST_CHECK(rctx.hits > 0u);
      TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
    }

  return 0;
}

/* --- (d) A1-P0-2 & A1-P0-5: os_usb_msc open/close vs family_reset --- */

typedef struct r2_msc_open_ctx
{
  const os_device_desc *dev;
  os_usb_msc            h;
  os_result             res;
} r2_msc_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_msc_open_worker(void *arg)
{
  r2_msc_open_ctx *ctx = (r2_msc_open_ctx *)arg;
  ctx->res = os_usb_msc_open_device(ctx->dev, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_msc_close_ctx
{
  os_usb_msc h;
  os_result  res;
} r2_msc_close_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_msc_close_worker(void *arg)
{
  r2_msc_close_ctx *ctx = (r2_msc_close_ctx *)arg;
  ctx->res = os_usb_msc_close(ctx->h, OS_DEADLINE_MS(500));
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_usb_msc_open_close_vs_family_reset_cancel(void)
{
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static rt_udc_hw udc;
  static os_usb_msc_instance msc_inst;
  static os_usb_msc_family_config_t msc_fcfg;
  static os_device_desc msc_desc;
  uint32_t iter;

  os_usb_msc_family_reset();
  os_usb_dev_family_reset();

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = g_rt_usb_ep0_buf;
  udev_fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  udev_fcfg.max_endpoints = 8u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_r2_msc";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  memset(&udev_inst, 0, sizeof(udev_inst));
  memset(&udc, 0, sizeof(udc));
  udc.base.ops = &g_rt_udc_ops;
  udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
  TEST_CHECK(udc.port != NULL);

  memset(&msc_fcfg, 0, sizeof(msc_fcfg));
  msc_fcfg.vendor_str = "TEST";
  msc_fcfg.product_str = "R2_MSC";
  msc_fcfg.revision_str = "1.0";
  msc_fcfg.io_buf = g_rt_msc_io_buf;
  msc_fcfg.io_buf_bytes = (uint32_t)sizeof(g_rt_msc_io_buf);
  msc_fcfg.cbw_csw_buf = g_rt_msc_cbw_buf;
  msc_fcfg.cbw_csw_bytes = (uint32_t)sizeof(g_rt_msc_cbw_buf);
  msc_fcfg.fs_mps = 64u;
  msc_fcfg.hs_mps = 64u;
  msc_fcfg.first_interface = 0u;
  msc_fcfg.ep_bulk_in = 1u;
  msc_fcfg.ep_bulk_out = 1u;

  memset(&msc_desc, 0, sizeof(msc_desc));
  msc_desc.name = "usb_msc_r2";
  msc_desc.family = OS_FAMILY_USB_MSC;
  msc_desc.state = OS_DEVICE_STATE_READY;
  msc_desc.parent = &udev_desc;
  msc_desc.runtime = (uint8_t *)&msc_inst;
  msc_desc.family_config = (uint8_t *)&msc_fcfg;

  /* Part 1 (A1-P0-5): msc_open_port blocked on bot_sem vs family_reset under -ECANCELED */
  {
    r2_msc_open_ctx octx;
    test_thread_t open_th;
    uint32_t spins;
    uint32_t hits;

    memset(&msc_inst, 0, sizeof(msc_inst));
    TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
    msc_inst.port.configured = true;
    msc_inst.port.bot_stage = 6u; /* MSC_BOT_SEND_CSW */

    memset(&octx, 0, sizeof(octx));
    octx.dev = &msc_desc;
    TEST_CHECK(test_thread_start(&open_th, r2_msc_open_worker, &octx));

    for (spins = 0u; spins < 500u; spins++)
      {
        usb_msc_sync_priv *mpriv = msc_priv(&msc_inst.port);
        irqstate_t mflags = spin_lock_irqsave(&mpriv->sync.session.lock);
        bool waiting = !os_typed_wq_empty_locked(&mpriv->bot_waiters_q);
        spin_unlock_irqrestore(&mpriv->sync.session.lock, mflags);
        if (waiting)
          {
            break;
          }
        test_sleep_ms(1u);
      }
    TEST_CHECK(spins < 500u);

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_usb_msc_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(test_thread_join(open_th));
    TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
    TEST_CHECK(os_typed_wq_empty_locked(&msc_priv(&msc_inst.port)->bot_waiters_q));
    TEST_CHECK(msc_inst.port.parent == NULL);
  }

  /* Part 2 (A1-P0-2): os_usb_msc_close() vs os_usb_msc_family_reset() under -ECANCELED */
  for (iter = 0u; iter < 25u; iter++)
    {
      os_usb_msc h = OS_USB_MSC_INVALID;
      r2_msc_close_ctx cctx;
      test_thread_t close_th;

      memset(&msc_inst, 0, sizeof(msc_inst));
      TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
      TEST_CHECK(os_usb_msc_open_device(&msc_desc, &h).code == OS_OK);

      memset(&cctx, 0, sizeof(cctx));
      cctx.h = h;
      TEST_CHECK(test_thread_start(&close_th, r2_msc_close_worker, &cctx));

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
      os_usb_msc_family_reset();
      host_fault_inject_reset();

      TEST_CHECK(test_thread_join(close_th));
      TEST_CHECK(msc_inst.port.parent == NULL);
    }

  os_usb_dev_family_reset();
  return 0;
}

/* --- (e) A1-P0-4: SPI & I2C open_device blocked on lifecycle_lock vs family_reset --- */

typedef struct r2_spi_open_hw
{
  os_spi_backend base;
  sem_t          cfg_entered_sem;
  sem_t          cfg_release_sem;
  bool           hold_cfg;
  volatile bool  cfg_done;
} r2_spi_open_hw;

static os_result r2_spi_cfg_hold(os_spi_backend *hw,
                                 const os_spi_slave_config *slave,
                                 uint32_t *out_actual_hz)
{
  r2_spi_open_hw *m = OS_CONTAINER_OF(hw, r2_spi_open_hw, base);
  if (out_actual_hz != NULL && slave != NULL)
    {
      *out_actual_hz = slave->max_hz;
    }
  if (m->hold_cfg)
    {
      (void)nxsem_post(&m->cfg_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->cfg_release_sem);
      __atomic_store_n(&m->cfg_done, true, __ATOMIC_RELEASE);
    }
  return OS_RESULT_OK;
}

static os_result r2_spi_xfer_noop(os_spi_backend *hw,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t len,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  (void)hw;
  (void)tx_buf;
  (void)rx_buf;
  (void)len;
  (void)deadline;
  (void)abort_flag;
  return OS_RESULT_OK;
}

static const os_spi_backend_ops g_r2_spi_open_ops =
{
  .configure = r2_spi_cfg_hold,
  .set_cs    = rt_spi_set_cs,
  .xfer_poll = r2_spi_xfer_noop,
  .shutdown  = rt_spi_shutdown
};

typedef struct r2_spi_open_ctx
{
  const os_device_desc *dev;
  os_spi_slave_config   cfg;
  os_spi                h;
  os_result             res;
} r2_spi_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_spi_open_worker(void *arg)
{
  r2_spi_open_ctx *ctx = (r2_spi_open_ctx *)arg;
  ctx->res = os_spi_open_device(ctx->dev, &ctx->cfg, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_i2c_open_hw
{
  os_i2c_backend base;
  sem_t          rec_entered_sem;
  sem_t          rec_release_sem;
  bool           hold_recover;
  volatile bool  rec_done;
} r2_i2c_open_hw;

static bool r2_i2c_is_busy(os_i2c_backend *hw)
{
  r2_i2c_open_hw *m = OS_CONTAINER_OF(hw, r2_i2c_open_hw, base);
  return m->hold_recover;
}

static os_result r2_i2c_recover_hold(os_i2c_backend *hw,
                                     os_deadline dl,
                                     const volatile bool *abort_flag)
{
  r2_i2c_open_hw *m = OS_CONTAINER_OF(hw, r2_i2c_open_hw, base);
  (void)dl;
  (void)abort_flag;
  if (m->hold_recover)
    {
      (void)nxsem_post(&m->rec_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->rec_release_sem);
      __atomic_store_n(&m->rec_done, true, __ATOMIC_RELEASE);
    }
  return OS_RESULT_OK;
}

static os_result r2_i2c_step_noop(os_i2c_backend *hw,
                                  const os_i2c_step_desc *step,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  (void)hw;
  (void)step;
  (void)tx_buf;
  (void)rx_buf;
  (void)deadline;
  (void)abort_flag;
  return OS_RESULT_OK;
}

static const os_i2c_backend_ops g_r2_i2c_open_ops =
{
  .step_poll   = r2_i2c_step_noop,
  .is_bus_busy = r2_i2c_is_busy,
  .recover_bus = r2_i2c_recover_hold,
  .shutdown    = rt_i2c_shutdown
};

typedef struct r2_i2c_open_ctx
{
  const os_device_desc *dev;
  os_i2c_slave_config   cfg;
  os_i2c                h;
  os_result             res;
} r2_i2c_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_i2c_open_worker(void *arg)
{
  r2_i2c_open_ctx *ctx = (r2_i2c_open_ctx *)arg;
  ctx->res = os_i2c_open_device(ctx->dev, &ctx->cfg, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_spi_i2c_open_lifecycle_vs_reset_cancel(void)
{
  /* Part 1: SPI open_device blocked on lifecycle_lock vs os_spi_family_reset */
  {
    static os_spi_dev sdev;
    static os_spi_family_config_t fcfg;
    static os_device_desc dev;
    static r2_spi_open_hw hw;
    r2_spi_open_ctx o1;
    r2_spi_open_ctx o2;
    r2_delayed_post_ctx pctx;
    test_thread_t th1;
    test_thread_t th2;
    test_thread_t rel_th;
    uint32_t hits;

    os_spi_family_reset();
    memset(&sdev, 0, sizeof(sdev));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&dev, 0, sizeof(dev));
    memset(&hw, 0, sizeof(hw));

    fcfg.max_hz = 10000000u;
    fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
    fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
    dev.name = "spi_r2_open";
    dev.family = OS_FAMILY_SPI;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&sdev;
    dev.family_config = (uint8_t *)&fcfg;

    hw.base.ops = &g_r2_spi_open_ops;
    hw.hold_cfg = true;
    TEST_CHECK(nxsem_init(&hw.cfg_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.cfg_release_sem, 0, 0) == 0);
    TEST_CHECK(os_spi_register_device(&dev, &hw.base).code == OS_OK);

    memset(&o1, 0, sizeof(o1));
    o1.dev = &dev;
    o1.cfg.max_hz = 1000000u;
    o1.cfg.cs_id = 1u;
    memset(&o2, 0, sizeof(o2));
    o2.dev = &dev;
    o2.cfg.max_hz = 1000000u;
    o2.cfg.cs_id = 2u;

    TEST_CHECK(test_thread_start(&th1, r2_spi_open_worker, &o1));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.cfg_entered_sem) == 0);

    /* Second opener increments lifecycle_inflight and blocks on lifecycle_lock */
    TEST_CHECK(test_thread_start(&th2, r2_spi_open_worker, &o2));
    test_sleep_ms(4u);

    pctx.sem = &hw.cfg_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_spi_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&hw.cfg_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(th1));
    TEST_CHECK(test_thread_join(th2));
    TEST_CHECK(o2.res.code == OS_UNAVAILABLE);
    (void)nxsem_destroy(&hw.cfg_entered_sem);
    (void)nxsem_destroy(&hw.cfg_release_sem);
  }

  /* Part 2: I2C open_device blocked on lifecycle_lock vs os_i2c_family_reset */
  {
    static os_i2c_dev idev;
    static os_i2c_family_config_t fcfg;
    static os_device_desc dev;
    static r2_i2c_open_hw hw;
    r2_i2c_open_ctx o1;
    r2_i2c_open_ctx o2;
    r2_delayed_post_ctx pctx;
    test_thread_t th1;
    test_thread_t th2;
    test_thread_t rel_th;
    uint32_t hits;

    os_i2c_family_reset();
    memset(&idev, 0, sizeof(idev));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&dev, 0, sizeof(dev));
    memset(&hw, 0, sizeof(hw));

    fcfg.speed_hz = 400000u;
    fcfg.auto_recover = true;
    fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
    fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
    dev.name = "i2c_r2_open";
    dev.family = OS_FAMILY_I2C;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&idev;
    dev.family_config = (uint8_t *)&fcfg;

    hw.base.ops = &g_r2_i2c_open_ops;
    hw.hold_recover = true;
    TEST_CHECK(nxsem_init(&hw.rec_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.rec_release_sem, 0, 0) == 0);
    TEST_CHECK(os_i2c_register_device(&dev, &hw.base).code == OS_OK);

    memset(&o1, 0, sizeof(o1));
    o1.dev = &dev;
    o1.cfg.addr = 0x50u;
    memset(&o2, 0, sizeof(o2));
    o2.dev = &dev;
    o2.cfg.addr = 0x51u;

    TEST_CHECK(test_thread_start(&th1, r2_i2c_open_worker, &o1));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.rec_entered_sem) == 0);

    TEST_CHECK(test_thread_start(&th2, r2_i2c_open_worker, &o2));
    test_sleep_ms(4u);

    pctx.sem = &hw.rec_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_i2c_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&hw.rec_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(th1));
    TEST_CHECK(test_thread_join(th2));
    TEST_CHECK(o2.res.code == OS_UNAVAILABLE);
    (void)nxsem_destroy(&hw.rec_entered_sem);
    (void)nxsem_destroy(&hw.rec_release_sem);
  }

  return 0;
}

/* --- (f) A1-P0-5: UART / MTD / USB_SERIAL / USB_BULK / USB_NET delayed open vs family_reset --- */

typedef struct r2_uart_open_hw
{
  os_uart_backend base;
  sem_t           cfg_entered_sem;
  sem_t           cfg_release_sem;
  uint32_t        shutdown_calls;
  volatile bool   cfg_done;
} r2_uart_open_hw;

static os_result r2_uart_cfg_hold(os_uart_backend *hw,
                                  const os_uart_line *line,
                                  os_uart_line *actual)
{
  r2_uart_open_hw *m = OS_CONTAINER_OF(hw, r2_uart_open_hw, base);
  if (actual != NULL && line != NULL)
    {
      *actual = *line;
    }
  (void)nxsem_post(&m->cfg_entered_sem);
  (void)nxsem_wait_uninterruptible(&m->cfg_release_sem);
  __atomic_store_n(&m->cfg_done, true, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result r2_uart_shutdown_cnt(os_uart_backend *hw)
{
  r2_uart_open_hw *m = OS_CONTAINER_OF(hw, r2_uart_open_hw, base);
  m->shutdown_calls++;
  return OS_RESULT_OK;
}

static os_result r2_uart_tx_noop(os_uart_backend *hw,
                                 const uint8_t *buf,
                                 uint32_t len)
{
  (void)hw;
  (void)buf;
  (void)len;
  return OS_RESULT_OK;
}

static uint32_t r2_uart_tx_abort_noop(os_uart_backend *hw)
{
  (void)hw;
  return 0u;
}

static os_result r2_uart_rx_stop_noop(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_r2_uart_open_ops =
{
  .configure    = r2_uart_cfg_hold,
  .tx_irq       = r2_uart_tx_noop,
  .tx_abort     = r2_uart_tx_abort_noop,
  .rx_start_irq = rt_uart_rx_start_irq,
  .rx_stop      = r2_uart_rx_stop_noop,
  .shutdown     = r2_uart_shutdown_cnt
};

typedef struct r2_uart_open_ctx
{
  const os_device_desc *dev;
  os_uart               h;
  os_result             res;
} r2_uart_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_uart_open_worker(void *arg)
{
  r2_uart_open_ctx *ctx = (r2_uart_open_ctx *)arg;
  ctx->res = os_uart_open_device(ctx->dev, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_mtd_open_hw
{
  os_mtd_backend base;
  sem_t          open_entered_sem;
  sem_t          open_release_sem;
  uint32_t       close_calls;
  volatile bool  open_done;
} r2_mtd_open_hw;

static os_result r2_mtd_open_hold(os_mtd_backend *hw)
{
  r2_mtd_open_hw *m = OS_CONTAINER_OF(hw, r2_mtd_open_hw, base);
  (void)nxsem_post(&m->open_entered_sem);
  (void)nxsem_wait_uninterruptible(&m->open_release_sem);
  __atomic_store_n(&m->open_done, true, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static void r2_mtd_close_cnt(os_mtd_backend *hw)
{
  r2_mtd_open_hw *m = OS_CONTAINER_OF(hw, r2_mtd_open_hw, base);
  m->close_calls++;
}

static os_result r2_mtd_read_noop(os_mtd_backend *hw,
                                  uint64_t offset,
                                  uint8_t *buf,
                                  uint32_t len,
                                  os_deadline deadline)
{
  (void)hw;
  (void)offset;
  (void)buf;
  (void)len;
  (void)deadline;
  return OS_RESULT_OK;
}

static const os_mtd_backend_ops g_r2_mtd_open_ops =
{
  .open     = r2_mtd_open_hold,
  .close    = r2_mtd_close_cnt,
  .get_info = rt_mtd_get_info,
  .read     = r2_mtd_read_noop,
  .write    = rt_mtd_write,
  .erase    = rt_mtd_erase
};

typedef struct r2_mtd_open_ctx
{
  const os_device_desc *dev;
  os_mtd                h;
  os_result             res;
} r2_mtd_open_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_mtd_open_worker(void *arg)
{
  r2_mtd_open_ctx *ctx = (r2_mtd_open_ctx *)arg;
  ctx->res = os_mtd_open_device(ctx->dev, &ctx->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_usb_open_stress_ctx
{
  const os_device_desc *dev;
  uint8_t               kind; /* 0=serial, 1=bulk, 2=net */
  volatile bool         stop;
} r2_usb_open_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_usb_open_stress_worker(void *arg)
{
  r2_usb_open_stress_ctx *ctx = (r2_usb_open_stress_ctx *)arg;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (ctx->kind == 0u)
        {
          os_usb_serial h = OS_USB_SERIAL_INVALID;
          if (os_usb_serial_open_device(ctx->dev, &h).code == OS_OK)
            {
              (void)os_usb_serial_close(h, OS_DEADLINE_MS(50));
            }
        }
      else if (ctx->kind == 1u)
        {
          os_usb_bulk h = OS_USB_BULK_INVALID;
          if (os_usb_bulk_open_device(ctx->dev, &h).code == OS_OK)
            {
              (void)os_usb_bulk_close(h, OS_DEADLINE_MS(50));
            }
        }
      else
        {
          os_usb_net h = OS_USB_NET_INVALID;
          if (os_usb_net_open_device(ctx->dev, &h).code == OS_OK)
            {
              (void)os_usb_net_close(h, OS_DEADLINE_MS(50));
            }
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_delayed_open_vs_family_reset_cancel(void)
{
  /* 1) UART delayed open vs os_uart_family_reset under -ECANCELED */
  {
    static _Alignas(32) uint8_t rx_ring[128];
    static os_uart_dev udev;
    static os_uart_family_config_t fcfg;
    static os_device_desc dev;
    static r2_uart_open_hw hw;
    r2_uart_open_ctx octx;
    r2_delayed_post_ctx pctx;
    test_thread_t th;
    test_thread_t rel_th;
    uint32_t hits;

    os_uart_family_reset();
    memset(&udev, 0, sizeof(udev));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&dev, 0, sizeof(dev));
    memset(&hw, 0, sizeof(hw));

    fcfg.initial_line.baudrate = 115200u;
    fcfg.initial_line.data_bits = 8u;
    fcfg.initial_line.parity = OS_UART_PARITY_NONE;
    fcfg.initial_line.stop_half_bits = 2u;
    fcfg.rx_ring = rx_ring;
    fcfg.rx_ring_bytes = (uint32_t)sizeof(rx_ring);
    fcfg.rx_mode = OS_UART_RX_RAW;
    fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

    dev.name = "uart_r2_open";
    dev.family = OS_FAMILY_UART;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&udev;
    dev.family_config = (uint8_t *)&fcfg;

    hw.base.ops = &g_r2_uart_open_ops;
    TEST_CHECK(nxsem_init(&hw.cfg_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.cfg_release_sem, 0, 0) == 0);
    TEST_CHECK(os_uart_register_device(&dev, &hw.base).code == OS_OK);

    memset(&octx, 0, sizeof(octx));
    octx.dev = &dev;
    TEST_CHECK(test_thread_start(&th, r2_uart_open_worker, &octx));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.cfg_entered_sem) == 0);

    pctx.sem = &hw.cfg_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_uart_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&hw.cfg_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
    TEST_CHECK(octx.h.v == 0u);
    TEST_CHECK(hw.shutdown_calls >= 1u);
    (void)nxsem_destroy(&hw.cfg_entered_sem);
    (void)nxsem_destroy(&hw.cfg_release_sem);
  }

  /* 2) MTD delayed open vs os_mtd_family_reset under -ECANCELED */
  {
    static os_mtd_dev mdev;
    static os_mtd_family_config_t fcfg;
    static os_device_desc dev;
    static r2_mtd_open_hw hw;
    r2_mtd_open_ctx octx;
    r2_delayed_post_ctx pctx;
    test_thread_t th;
    test_thread_t rel_th;
    uint32_t hits;

    os_mtd_family_reset();
    memset(&mdev, 0, sizeof(mdev));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&dev, 0, sizeof(dev));
    memset(&hw, 0, sizeof(hw));

    dev.name = "mtd_r2_open";
    dev.family = OS_FAMILY_MTD;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&mdev;
    dev.family_config = (uint8_t *)&fcfg;

    hw.base.ops = &g_r2_mtd_open_ops;
    TEST_CHECK(nxsem_init(&hw.open_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.open_release_sem, 0, 0) == 0);
    TEST_CHECK(os_mtd_register_device(&dev, &hw.base).code == OS_OK);

    memset(&octx, 0, sizeof(octx));
    octx.dev = &dev;
    TEST_CHECK(test_thread_start(&th, r2_mtd_open_worker, &octx));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.open_entered_sem) == 0);

    pctx.sem = &hw.open_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    host_fault_inject_reset();
    host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    os_mtd_family_reset();
    hits = host_fault_inject_sem_wait_hits();
    host_fault_inject_reset();

    TEST_CHECK(hits > 0u);
    TEST_CHECK(__atomic_load_n(&hw.open_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(th));
    TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
    TEST_CHECK(octx.h.v == 0u);
    TEST_CHECK(hw.close_calls >= 1u);
    (void)nxsem_destroy(&hw.open_entered_sem);
    (void)nxsem_destroy(&hw.open_release_sem);
  }

  /* 3) USB Serial / Bulk / Net concurrent open vs family_reset under -ECANCELED */
  {
    static os_usb_dev_instance udev_inst;
    static os_usb_dev_family_config_t udev_fcfg;
    static os_device_desc udev_desc;
    static rt_udc_hw udc;
    static os_usb_serial_instance ser_inst;
    static os_usb_serial_family_config_t ser_fcfg;
    static os_device_desc ser_desc;
    static os_usb_bulk_instance bulk_inst;
    static os_usb_bulk_family_config_t bulk_fcfg;
    static os_device_desc bulk_desc;
    static os_usb_net_instance net_inst;
    static os_usb_net_family_config_t net_fcfg;
    static os_device_desc net_desc;
    uint32_t iter;

    os_usb_net_family_reset();
    os_usb_bulk_family_reset();
    os_usb_serial_family_reset();
    os_usb_dev_family_reset();

    memset(&udev_fcfg, 0, sizeof(udev_fcfg));
    udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
    udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
    udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
    udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
    udev_fcfg.string_table.data = g_rt_usb_str_tbl;
    udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
    udev_fcfg.ep0_buf = g_rt_usb_ep0_buf;
    udev_fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
    udev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    udev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
    udev_fcfg.max_endpoints = 8u;

    memset(&udev_desc, 0, sizeof(udev_desc));
    udev_desc.name = "usb_dev_r2_sbn";
    udev_desc.family = OS_FAMILY_USB_DEV;
    udev_desc.state = OS_DEVICE_STATE_READY;
    udev_desc.runtime = (uint8_t *)&udev_inst;
    udev_desc.family_config = (uint8_t *)&udev_fcfg;

    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    udc.base.ops = &g_rt_udc_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);

    memset(&ser_fcfg, 0, sizeof(ser_fcfg));
    ser_fcfg.rx_ring_buf = g_rt_ser_rx_ring;
    ser_fcfg.rx_ring_bytes = (uint32_t)sizeof(g_rt_ser_rx_ring);
    ser_fcfg.rx_pkt_buf = g_rt_ser_rx_pkt;
    ser_fcfg.rx_pkt_bytes = (uint32_t)sizeof(g_rt_ser_rx_pkt);
    ser_fcfg.tx_buf = g_rt_ser_tx_buf;
    ser_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_ser_tx_buf);
    ser_fcfg.fs_mps = 64u;
    ser_fcfg.hs_mps = 64u;
    ser_fcfg.first_interface = 0u;
    ser_fcfg.interface_count = 2u;
    ser_fcfg.ep_int_in = 1u;
    ser_fcfg.ep_bulk_in = 2u;
    ser_fcfg.ep_bulk_out = 2u;
    memset(&ser_desc, 0, sizeof(ser_desc));
    ser_desc.name = "usb_ser_r2";
    ser_desc.family = OS_FAMILY_USB_SERIAL;
    ser_desc.state = OS_DEVICE_STATE_READY;
    ser_desc.parent = &udev_desc;
    ser_desc.runtime = (uint8_t *)&ser_inst;
    ser_desc.family_config = (uint8_t *)&ser_fcfg;

    memset(&bulk_fcfg, 0, sizeof(bulk_fcfg));
    bulk_fcfg.rx_buf = g_rt_bulk_rx_buf;
    bulk_fcfg.rx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_rx_buf);
    bulk_fcfg.tx_buf = g_rt_bulk_tx_buf;
    bulk_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_tx_buf);
    bulk_fcfg.fs_mps = 64u;
    bulk_fcfg.hs_mps = 64u;
    bulk_fcfg.first_interface = 2u;
    bulk_fcfg.ep_bulk_in = 3u;
    bulk_fcfg.ep_bulk_out = 3u;
    memset(&bulk_desc, 0, sizeof(bulk_desc));
    bulk_desc.name = "usb_bulk_r2";
    bulk_desc.family = OS_FAMILY_USB_BULK;
    bulk_desc.state = OS_DEVICE_STATE_READY;
    bulk_desc.parent = &udev_desc;
    bulk_desc.runtime = (uint8_t *)&bulk_inst;
    bulk_desc.family_config = (uint8_t *)&bulk_fcfg;

    memset(&net_fcfg, 0, sizeof(net_fcfg));
    net_fcfg.netif_prefix = "usb";
    net_fcfg.mac.data = g_rt_net_mac;
    net_fcfg.mac.len = 6u;
    net_fcfg.ntb_rx_buf = g_rt_net_ntb_rx;
    net_fcfg.ntb_rx_bytes = (uint32_t)sizeof(g_rt_net_ntb_rx);
    net_fcfg.ntb_tx_buf = g_rt_net_ntb_tx;
    net_fcfg.ntb_tx_bytes = (uint32_t)sizeof(g_rt_net_ntb_tx);
    net_fcfg.notify_buf = g_rt_net_notify;
    net_fcfg.notify_buf_bytes = (uint32_t)sizeof(g_rt_net_notify);
    net_fcfg.ntb_in_max_bytes = 2048u;
    net_fcfg.ntb_out_max_bytes = 2048u;
    net_fcfg.fs_mps = 64u;
    net_fcfg.hs_mps = 64u;
    net_fcfg.first_interface = 3u;
    net_fcfg.interface_count = 2u;
    net_fcfg.ep_int_in = 4u;
    net_fcfg.ep_bulk_in = 5u;
    net_fcfg.ep_bulk_out = 5u;
    memset(&net_desc, 0, sizeof(net_desc));
    net_desc.name = "usb_net_r2";
    net_desc.family = OS_FAMILY_USB_NET;
    net_desc.state = OS_DEVICE_STATE_READY;
    net_desc.parent = &udev_desc;
    net_desc.runtime = (uint8_t *)&net_inst;
    net_desc.family_config = (uint8_t *)&net_fcfg;

    for (iter = 0u; iter < 20u; iter++)
      {
        r2_usb_open_stress_ctx sctx = { &ser_desc, 0u, false };
        r2_usb_open_stress_ctx bctx = { &bulk_desc, 1u, false };
        r2_usb_open_stress_ctx nctx = { &net_desc, 2u, false };
        test_thread_t th_s;
        test_thread_t th_b;
        test_thread_t th_n;

        memset(&ser_inst, 0, sizeof(ser_inst));
        memset(&bulk_inst, 0, sizeof(bulk_inst));
        memset(&net_inst, 0, sizeof(net_inst));
        TEST_CHECK(os_usb_serial_driver.probe(&ser_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_bulk_driver.probe(&bulk_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_net_driver.probe(&net_desc, NULL).code == OS_OK);

        TEST_CHECK(test_thread_start(&th_s, r2_usb_open_stress_worker, &sctx));
        TEST_CHECK(test_thread_start(&th_b, r2_usb_open_stress_worker, &bctx));
        TEST_CHECK(test_thread_start(&th_n, r2_usb_open_stress_worker, &nctx));
        test_sleep_ms(1u);

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 3u);
        os_usb_serial_family_reset();
        os_usb_bulk_family_reset();
        os_usb_net_family_reset();
        host_fault_inject_reset();

        __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
        __atomic_store_n(&bctx.stop, true, __ATOMIC_RELEASE);
        __atomic_store_n(&nctx.stop, true, __ATOMIC_RELEASE);
        TEST_CHECK(test_thread_join(th_s));
        TEST_CHECK(test_thread_join(th_b));
        TEST_CHECK(test_thread_join(th_n));
      }

    os_usb_dev_family_reset();
  }

  return 0;
}

/* --- (g) A1-P1-1, A1-P1-2, A1-P0-3 (block): watch/unwatch vs family_reset
 *         + finish_backend_io_and_release_ex under -ECANCELED --- */

typedef struct r2_blk_hw
{
  os_block_backend base;
  os_block_port   *port;
  bool             hold_qp;
  sem_t            qp_entered_sem;
  sem_t            qp_release_sem;
  volatile bool    qp_done;
  bool             hold_read;
  bool             inject_cancel_after_read;
  sem_t            read_entered_sem;
  sem_t            read_release_sem;
  sem_t            abort_entered_sem;
  sem_t            abort_release_sem;
  volatile bool    abort_done;
} r2_blk_hw;

static os_result r2_blk_open(os_block_backend *b, os_deadline dl, uint32_t *gen)
{
  (void)b;
  (void)dl;
  *gen = 1u;
  return OS_RESULT_OK;
}

static os_result r2_blk_probe_media(os_block_backend *b,
                                    bool allow_bus,
                                    os_deadline dl,
                                    bool *out_present,
                                    bool *out_ro,
                                    uint32_t *out_gen)
{
  (void)b;
  (void)allow_bus;
  (void)dl;
  *out_present = true;
  *out_ro = false;
  *out_gen = 1u;
  return OS_RESULT_OK;
}

static os_result r2_blk_query_presence(os_block_backend *b, bool *out_present)
{
  r2_blk_hw *hw = OS_CONTAINER_OF(b, r2_blk_hw, base);
  if (hw->hold_qp)
    {
      (void)nxsem_post(&hw->qp_entered_sem);
      (void)nxsem_wait_uninterruptible(&hw->qp_release_sem);
      __atomic_store_n(&hw->qp_done, true, __ATOMIC_RELEASE);
    }
  *out_present = true;
  return OS_RESULT_OK;
}

static os_result r2_blk_get_info(os_block_backend *b, os_block_info *info)
{
  (void)b;
  memset(info, 0, sizeof(*info));
  info->sector_count = 64u;
  info->sector_bytes = 512u;
  info->media_generation = 1u;
  info->flags = OS_BLOCK_FLAG_REMOVABLE | OS_BLOCK_FLAG_MEDIA_PRESENT;
  return OS_RESULT_OK;
}

static os_result r2_blk_read(os_block_backend *b,
                             uint64_t lba,
                             uint8_t *buf,
                             uint32_t count,
                             os_deadline dl)
{
  r2_blk_hw *hw = OS_CONTAINER_OF(b, r2_blk_hw, base);
  (void)lba;
  (void)dl;
  if (hw->hold_read)
    {
      (void)nxsem_post(&hw->read_entered_sem);
      (void)nxsem_wait_uninterruptible(&hw->read_release_sem);
    }
  memset(buf, 0x22u, (size_t)count * 512u);
  if (hw->inject_cancel_after_read)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 5u);
    }
  return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
}

static os_result r2_blk_write(os_block_backend *b,
                              uint64_t lba,
                              const uint8_t *buf,
                              uint32_t count,
                              os_deadline dl)
{
  (void)b;
  (void)lba;
  (void)buf;
  (void)count;
  (void)dl;
  return OS_RESULT_OK;
}

static void r2_blk_abort(os_block_backend *b)
{
  r2_blk_hw *hw = OS_CONTAINER_OF(b, r2_blk_hw, base);
  (void)nxsem_post(&hw->abort_entered_sem);
  (void)nxsem_wait_uninterruptible(&hw->abort_release_sem);
  __atomic_store_n(&hw->abort_done, true, __ATOMIC_RELEASE);
}

static const os_block_backend_ops g_r2_blk_ops =
{
  .open           = r2_blk_open,
  .probe_media    = r2_blk_probe_media,
  .query_presence = r2_blk_query_presence,
  .get_info       = r2_blk_get_info,
  .read           = r2_blk_read,
  .write          = r2_blk_write,
  .abort          = r2_blk_abort
};

typedef struct r2_blk_watch_ctx
{
  os_block_port        *port;
  os_block_listener    *listener;
  os_block_media_state  state;
  os_result             res;
} r2_blk_watch_ctx;

static void r2_blk_dummy_event(os_block_listener *self, uint32_t events)
{
  (void)self;
  (void)events;
}

static test_thread_ret_t TEST_THREAD_CALL r2_blk_watch_worker(void *arg)
{
  r2_blk_watch_ctx *ctx = (r2_blk_watch_ctx *)arg;
  ctx->res = os_block_watch_media_port(ctx->port,
                                       ctx->listener,
                                       OS_BLOCK_EV_ALL,
                                       &ctx->state);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_blk_unwatch_ctx
{
  os_block_port     *port;
  os_block_listener *listener;
  os_result          res;
} r2_blk_unwatch_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_blk_unwatch_worker(void *arg)
{
  r2_blk_unwatch_ctx *ctx = (r2_blk_unwatch_ctx *)arg;
  ctx->res = os_block_unwatch_media_port(ctx->port, ctx->listener);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r2_blk_read_abort_ctx
{
  os_block  blk;
  uint32_t  hits;
  os_result res;
} r2_blk_read_abort_ctx;

static test_thread_ret_t TEST_THREAD_CALL r2_blk_read_abort_worker(void *arg)
{
  r2_blk_read_abort_ctx *ctx = (r2_blk_read_abort_ctx *)arg;
  uint8_t buf[512];
  ctx->res = os_block_read(ctx->blk, 0u, buf, 1u, OS_DEADLINE_MS(2000));
  ctx->hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r2_blk_abort_worker(void *arg)
{
  os_block blk = *(const os_block *)arg;
  (void)os_block_abort(blk);
  return TEST_THREAD_RET_ZERO;
}

static int test_r2_block_watch_and_abort_cancel(void)
{
  static os_block_dev bdev;
  static os_block_family_config_t fcfg;
  static os_device_desc dev;
  static r2_blk_hw hw;

  /* Part 1 (A1-P1-1): os_block_watch_media_port vs os_block_family_reset */
  {
    os_block_listener l;
    r2_blk_watch_ctx wctx;
    r2_delayed_post_ctx pctx;
    test_thread_t wth;
    test_thread_t rel_th;

    os_block_family_reset();
    host_fs_reset_blockdrivers();
    memset(&bdev, 0, sizeof(bdev));
    memset(&fcfg, 0, sizeof(fcfg));
    memset(&dev, 0, sizeof(dev));
    memset(&hw, 0, sizeof(hw));

    fcfg.vfs_path = "/dev/r2blk0";
    fcfg.max_hz = 25000000u;
    fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
    fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

    dev.name = "blk_r2_watch";
    dev.family = OS_FAMILY_BLOCK;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&bdev;
    dev.family_config = (uint8_t *)&fcfg;

    hw.base.ops = &g_r2_blk_ops;
    hw.hold_qp = true;
    TEST_CHECK(nxsem_init(&hw.qp_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.qp_release_sem, 0, 0) == 0);
    hw.port = (os_block_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
    TEST_CHECK(hw.port != NULL);

    memset(&l, 0, sizeof(l));
    l.on_event = r2_blk_dummy_event;
    memset(&wctx, 0, sizeof(wctx));
    wctx.port = hw.port;
    wctx.listener = &l;

    TEST_CHECK(test_thread_start(&wth, r2_blk_watch_worker, &wctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.qp_entered_sem) == 0);

    pctx.sem = &hw.qp_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    os_block_family_reset();
    TEST_CHECK(__atomic_load_n(&hw.qp_done, __ATOMIC_ACQUIRE));

    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(wth));
    (void)nxsem_destroy(&hw.qp_entered_sem);
    (void)nxsem_destroy(&hw.qp_release_sem);
    host_fs_reset_blockdrivers();
  }

  /* Part 2 (A1-P1-1): os_block_unwatch_media_port vs os_block_family_reset */
  {
    rt_blk_heap_listener *ml;
    r2_blk_unwatch_ctx uctx;
    test_thread_t notify_th;
    test_thread_t unwatch_th;

    memset(&bdev, 0, sizeof(bdev));
    memset(&hw, 0, sizeof(hw));
    hw.base.ops = &g_r2_blk_ops;
    hw.port = (os_block_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
    TEST_CHECK(hw.port != NULL);

    ml = (rt_blk_heap_listener *)calloc(1u, sizeof(*ml));
    TEST_CHECK(ml != NULL);
    ml->base.on_event = rt_blk_on_event;
    ml->magic = UINT32_C(0xBEEF4321);
    TEST_CHECK(nxsem_init(&ml->in_cb_sem, 0, 0) == 0);
    TEST_CHECK(os_block_watch_media_port(hw.port, &ml->base,
                                         OS_BLOCK_EV_IO_ERROR, NULL).code ==
               OS_OK);

    TEST_CHECK(test_thread_start(&notify_th, rt_blk_notify_worker, hw.port));
    TEST_CHECK(nxsem_wait_uninterruptible(&ml->in_cb_sem) == 0);

    memset(&uctx, 0, sizeof(uctx));
    uctx.port = hw.port;
    uctx.listener = &ml->base;
    TEST_CHECK(test_thread_start(&unwatch_th, r2_blk_unwatch_worker, &uctx));
    test_sleep_ms(1u);

    os_block_family_reset();
    TEST_CHECK(__atomic_load_n(&ml->cb_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(test_thread_join(unwatch_th));
    TEST_CHECK(test_thread_join(notify_th));
    (void)nxsem_destroy(&ml->in_cb_sem);
    free(ml);
    host_fs_reset_blockdrivers();
  }

  /* Part 3 (A1-P1-2 + A1-P0-3 block): finish_backend_io_and_release_ex under -ECANCELED */
  {
    os_block blk = OS_BLOCK_INVALID;
    r2_blk_read_abort_ctx rctx;
    r2_delayed_post_ctx pctx;
    test_thread_t rth;
    test_thread_t ath;
    test_thread_t rel_th;

    memset(&bdev, 0, sizeof(bdev));
    memset(&hw, 0, sizeof(hw));
    hw.base.ops = &g_r2_blk_ops;
    hw.hold_read = true;
    hw.inject_cancel_after_read = true;
    TEST_CHECK(nxsem_init(&hw.read_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.read_release_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.abort_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hw.abort_release_sem, 0, 0) == 0);
    hw.port = (os_block_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
    TEST_CHECK(hw.port != NULL);

    TEST_CHECK(os_block_open_device(&dev, &blk).code == OS_OK);
    memset(&rctx, 0, sizeof(rctx));
    rctx.blk = blk;
    TEST_CHECK(test_thread_start(&rth, r2_blk_read_abort_worker, &rctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.read_entered_sem) == 0);

    TEST_CHECK(test_thread_start(&ath, r2_blk_abort_worker, &blk));
    TEST_CHECK(nxsem_wait_uninterruptible(&hw.abort_entered_sem) == 0);

    /* Release read so it enters finish_backend_io_and_release_ex while
     * backend_abort_inflight == 1 and hits -ECANCELED -> must backoff cleanly!
     */
    (void)nxsem_post(&hw.read_release_sem);

    pctx.sem = &hw.abort_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(ath));
    TEST_CHECK(test_thread_join(rth));
    TEST_CHECK(rctx.hits > 0u);
    TEST_CHECK(rctx.res.code == OS_CANCELLED);
    TEST_CHECK(__atomic_load_n(&hw.abort_done, __ATOMIC_ACQUIRE));

    TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
    os_block_family_reset();
    (void)nxsem_destroy(&hw.read_entered_sem);
    (void)nxsem_destroy(&hw.read_release_sem);
    (void)nxsem_destroy(&hw.abort_entered_sem);
    (void)nxsem_destroy(&hw.abort_release_sem);
    host_fs_reset_blockdrivers();
  }

  return 0;
}

/* =========================================================================
 * Round-3 Closure Tests (R2-A2-P0-4 core, R2-A1-Bug1..7)
 * ========================================================================= */

/* --- (1) R2-A2-P0-4 (core) & R2-A1-Bug6: try_open & active_ops > 0u --- */

static int test_r3_core_try_open_and_active_ops_busy(void)
{
  os_typed_registry reg;
  os_typed_dev_sync sync;
  os_typed_session *sp = &sync.session;
  uint32_t h = 0u;
  uint32_t h2 = 0u;
  irqstate_t flags;

  TEST_CHECK(rt_reg_init_slot(&reg, &sync, 3u).code == OS_OK);

  /* Case 1: active_ops > 0u MUST block BOTH begin_open and open_immediate with
   * OS_BUSY and MUST NOT clobber live active_ops!
   */
  flags = spin_lock_irqsave(&sp->lock);
  sp->active_ops = 1u;
  spin_unlock_irqrestore(&sp->lock, flags);

  TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_CORE, &h).code ==
             OS_BUSY);
  TEST_CHECK(h == 0u);
  TEST_CHECK(sp->active_ops == 1u);

  TEST_CHECK(os_typed_reg_open_immediate(&reg, &sync, OS_DOMAIN_CORE, &h).code ==
             OS_BUSY);
  TEST_CHECK(h == 0u);
  TEST_CHECK(sp->active_ops == 1u);

  /* Release the live op; now open_immediate must succeed cleanly */
  os_typed_session_release_op(sp);
  TEST_CHECK(sp->active_ops == 0u);
  TEST_CHECK(os_typed_reg_open_immediate(&reg, &sync, OS_DOMAIN_CORE, &h).code ==
             OS_OK);
  TEST_CHECK(h != 0u);
  TEST_CHECK(os_typed_session_begin_close(sp, h, OS_DOMAIN_CORE).code == OS_OK);
  os_typed_session_finish_close(sp);

  /* Case 2: open_immediate respects OPENING (OS_BUSY) */
  TEST_CHECK(os_typed_reg_begin_open(&reg, &sync, OS_DOMAIN_CORE, &h).code == OS_OK);
  TEST_CHECK(os_typed_reg_open_immediate(&reg, &sync, OS_DOMAIN_CORE, &h2).code ==
             OS_BUSY);
  TEST_CHECK(h2 == 0u);
  os_typed_session_abort_open(sp);

  /* Case 3: open_immediate respects _force_reset (OS_UNAVAILABLE) */
  flags = spin_lock_irqsave(&sp->lock);
  os_typed_session_mark_force_reset_locked(sp);
  spin_unlock_irqrestore(&sp->lock, flags);

  TEST_CHECK(os_typed_reg_open_immediate(&reg, &sync, OS_DOMAIN_CORE, &h2).code ==
             OS_UNAVAILABLE);
  TEST_CHECK(h2 == 0u);

  os_typed_session_wait_quiesce_force(sp);
  os_typed_session_finish_close(sp);
  os_typed_reg_reset_two_pass(&reg, NULL, NULL, rt_reg_pass2_destroy_session, NULL);
  return 0;
}

/* --- (2) R2-A1-Bug1, Bug4 & Bug5: usb_dev quiesce notify & fn unregister --- */

typedef struct r3_usb_wait_ctx
{
  const os_device_desc *dev;
  os_result             res;
} r3_usb_wait_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_usb_wait_event_worker(void *arg)
{
  r3_usb_wait_ctx *ctx = (r3_usb_wait_ctx *)arg;
  uint32_t seq = 0u;
  uint32_t ev = 0u;
  ctx->res = os_usb_dev_wait_event_device(ctx->dev, OS_USB_DEV_EV_RESET, &seq,
                                          OS_DEADLINE_MS(2000), &ev);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_usb_watch_stress_ctx
{
  const os_device_desc *dev;
  volatile bool         stop;
} r3_usb_watch_stress_ctx;

static void r3_usb_dummy_listener_cb(os_usb_dev_listener *self, uint32_t ev)
{
  (void)self;
  (void)ev;
}

static test_thread_ret_t TEST_THREAD_CALL r3_usb_watch_stress_worker(void *arg)
{
  r3_usb_watch_stress_ctx *ctx = (r3_usb_watch_stress_ctx *)arg;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_usb_dev_listener l;
      memset(&l, 0, sizeof(l));
      l.on_event = r3_usb_dummy_listener_cb;
      if (os_usb_dev_watch_device(ctx->dev, &l, OS_USB_DEV_EV_RESET,
                                  NULL).code == OS_OK)
        {
          (void)os_usb_dev_unwatch_device(ctx->dev, &l);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_usb_test_fn
{
  os_usb_function base;
  uint32_t        magic;
  sem_t           cb_entered_sem;
  sem_t           cb_release_sem;
  bool            hold_cb;
  volatile bool   cb_done;
  uint32_t        class_setup_calls;
  uint32_t        ep_in_calls;
  uint32_t        ep_out_calls;
  uint32_t        reset_calls;
} r3_usb_test_fn;

static void r3_usb_fn_hold_if_needed(r3_usb_test_fn *f)
{
  if (__atomic_exchange_n(&f->hold_cb, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->cb_entered_sem);
      (void)nxsem_wait_uninterruptible(&f->cb_release_sem);
    }
  if (f->magic == UINT32_C(0xCAFE1234))
    {
      __atomic_store_n(&f->cb_done, true, __ATOMIC_RELEASE);
    }
}

static os_result r3_usb_fn_class_setup(os_usb_function *fn,
                                       const os_usb_setup_packet *setup,
                                       uint8_t *data,
                                       uint32_t data_len,
                                       uint32_t *out_len)
{
  r3_usb_test_fn *f = OS_CONTAINER_OF(fn, r3_usb_test_fn, base);
  (void)setup;
  (void)data;
  (void)data_len;
  if (out_len != NULL)
    {
      *out_len = 0u;
    }
  f->class_setup_calls++;
  r3_usb_fn_hold_if_needed(f);
  return OS_RESULT_OK;
}

static void r3_usb_fn_on_ep_in_done(os_usb_function *fn,
                                    uint8_t ep_in,
                                    uint32_t ep_gen,
                                    uint32_t xferred,
                                    os_result status)
{
  r3_usb_test_fn *f = OS_CONTAINER_OF(fn, r3_usb_test_fn, base);
  (void)ep_in;
  (void)ep_gen;
  (void)xferred;
  (void)status;
  f->ep_in_calls++;
  r3_usb_fn_hold_if_needed(f);
}

static void r3_usb_fn_on_ep_out_done(os_usb_function *fn,
                                     uint8_t ep_out,
                                     uint32_t ep_gen,
                                     uint32_t xferred,
                                     os_result status)
{
  r3_usb_test_fn *f = OS_CONTAINER_OF(fn, r3_usb_test_fn, base);
  (void)ep_out;
  (void)ep_gen;
  (void)xferred;
  (void)status;
  f->ep_out_calls++;
  r3_usb_fn_hold_if_needed(f);
}

static void r3_usb_fn_on_reset(os_usb_function *fn)
{
  r3_usb_test_fn *f = OS_CONTAINER_OF(fn, r3_usb_test_fn, base);
  f->reset_calls++;
  r3_usb_fn_hold_if_needed(f);
}

static const os_usb_function_ops g_r3_usb_fn_ops =
{
  .class_setup    = r3_usb_fn_class_setup,
  .on_ep_in_done  = r3_usb_fn_on_ep_in_done,
  .on_ep_out_done = r3_usb_fn_on_ep_out_done,
  .on_reset       = r3_usb_fn_on_reset
};

typedef struct r3_usb_udc_cb_ctx
{
  os_usb_dev_port *port;
  uint8_t          kind; /* 0=ep_in, 1=ep_out, 2=reset, 3=ep0_out */
} r3_usb_udc_cb_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_usb_udc_cb_worker(void *arg)
{
  r3_usb_udc_cb_ctx *ctx = (r3_usb_udc_cb_ctx *)arg;
  if (ctx->kind == 0u)
    {
      os_usb_udc_on_ep_in_done(ctx->port, 0x81u, 16u);
    }
  else if (ctx->kind == 1u)
    {
      os_usb_udc_on_ep_out_done(ctx->port, 0x01u, 16u);
    }
  else if (ctx->kind == 2u)
    {
      os_usb_udc_on_reset(ctx->port, OS_USB_SPEED_FULL);
    }
  else
    {
      os_usb_udc_on_ep_out_done(ctx->port, 0x00u, 8u);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_usb_dev_reset_quiesce_notify_and_fn_unregister(void)
{
  static os_usb_dev_instance inst;
  static os_usb_dev_family_config_t fcfg;
  static os_device_desc desc;
  static rt_udc_hw udc;
  uint32_t iter;

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.device_desc.data = g_rt_usb_dev_desc;
  fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  fcfg.string_table.data = g_rt_usb_str_tbl;
  fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  fcfg.ep0_buf = g_rt_usb_ep0_buf;
  fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  fcfg.max_endpoints = 8u;

  memset(&desc, 0, sizeof(desc));
  desc.name = "usb_dev_r3";
  desc.family = OS_FAMILY_USB_DEV;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&inst;
  desc.family_config = (uint8_t *)&fcfg;

  /* Part A (R2-A1-Bug1): usb_dev waiter exit vs os_usb_dev_family_reset under -ECANCELED */
  {
    uint32_t total_hits = 0u;
    uint32_t attempt;

    /* On host SMP, wth may occasionally release port_ref inside the wake
     * unlock window before Step 3 enters os_typed_drain_wait_locked(); retry
     * up to 20 times so we deterministically hit the -ECANCELED drain path
     * while asserting full invariants on every interleaving.
     */
    for (attempt = 0u; attempt < 20u && total_hits == 0u; attempt++)
      {
        r3_usb_wait_ctx wctx;
        test_thread_t wth;
        usb_dev_sync_priv *priv;
        uint32_t spins;

        os_usb_dev_family_reset();
        memset(&inst, 0, sizeof(inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);
        priv = usb_dev_priv(udc.port);

        memset(&wctx, 0, sizeof(wctx));
        wctx.dev = &desc;
        TEST_CHECK(test_thread_start(&wth, r3_usb_wait_event_worker, &wctx));

        for (spins = 0u; spins < 500u; spins++)
          {
            irqstate_t flags = spin_lock_irqsave(&priv->lock);
            bool waiting = (priv->waiters_head != NULL &&
                            priv->port_ref.count > 0u);
            spin_unlock_irqrestore(&priv->lock, flags);
            if (waiting)
              {
                break;
              }
            test_sleep_ms(1u);
          }
        TEST_CHECK(spins < 500u);

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 5u);
        os_usb_dev_family_reset();
        total_hits += host_fault_inject_sem_wait_hits();
        host_fault_inject_reset();

        TEST_CHECK(test_thread_join(wth));
        TEST_CHECK(wctx.res.code == OS_UNAVAILABLE);
        TEST_CHECK(priv->waiters_head == NULL);
        TEST_CHECK(priv->port_ref.count == 0u);
        TEST_CHECK(priv->bus_ref.count == 0u);
        TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
      }

    TEST_CHECK(total_hits > 0u);
  }

  for (iter = 0u; iter < 20u; iter++)
    {
      r3_usb_wait_ctx wctx;
      r3_usb_watch_stress_ctx sctx;
      test_thread_t wth;
      test_thread_t sth;

      memset(&inst, 0, sizeof(inst));
      memset(&udc, 0, sizeof(udc));
      udc.base.ops = &g_rt_udc_ops;
      udc.port = (os_usb_dev_register_device(&desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
      TEST_CHECK(udc.port != NULL);

      memset(&wctx, 0, sizeof(wctx));
      wctx.dev = &desc;
      sctx.dev = &desc;
      sctx.stop = false;
      TEST_CHECK(test_thread_start(&wth, r3_usb_wait_event_worker, &wctx));
      TEST_CHECK(test_thread_start(&sth, r3_usb_watch_stress_worker, &sctx));
      test_sleep_ms(1u);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
      os_usb_dev_family_reset();
      host_fault_inject_reset();

      __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(sth));
      TEST_CHECK(test_thread_join(wth));
      TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
    }

  /* Part B (R2-A1-Bug4 & Bug5): ep0_out_fn cleanup & fn_cb_inflight drain */
  {
    const uint8_t class_out_setup[8] =
    {
      0x21u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x08u, 0x00u
    };
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    r3_usb_test_fn *fn;
    uint8_t cb_kind;

    os_usb_dev_family_reset();
    memset(&inst, 0, sizeof(inst));
    memset(&udc, 0, sizeof(udc));
    udc.base.ops = &g_rt_udc_ops;
    udc.port = (os_usb_dev_register_device(&desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    TEST_CHECK(os_usb_dev_open_device(&desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

    /* Subtest B1 (Bug4): unregister clears stale ep0_out_fn & aborts DATA_OUT */
    fn = (r3_usb_test_fn *)calloc(1u, sizeof(*fn));
    TEST_CHECK(fn != NULL);
    fn->base.ops = &g_r3_usb_fn_ops;
    fn->base.first_interface = 0u;
    fn->base.interface_count = 1u;
    fn->magic = UINT32_C(0xCAFE1234);

    /* Register while disconnected, then reconnect */
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn->base).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

    rt_usb_enter_configured(udc.port, NULL);
    os_usb_udc_on_setup(udc.port, class_out_setup);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);
    TEST_CHECK(udc.port->ep0_out_fn == &fn->base);

    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn->base).code ==
               OS_OK);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    TEST_CHECK(udc.port->ep0_out_fn == NULL);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_IDLE);
    free(fn); /* ASan immediately traps UAF if late EP0 OUT touches fn */

    os_usb_udc_on_ep_out_done(udc.port, 0x00u, 8u);

    /* Subtest B2 (Bug5): unregister blocks until in-flight fn->ops callback
     * completes across on_ep_in_done (0), on_ep_out_done (1), on_reset (2),
     * and ep0 class_setup (3).
     */
    for (cb_kind = 0u; cb_kind < 4u; cb_kind++)
      {
        r3_usb_udc_cb_ctx cb_ctx;
        r2_delayed_post_ctx pctx;
        test_thread_t cb_th;
        test_thread_t rel_th;
        uint32_t expected_calls = 0u;

        fn = (r3_usb_test_fn *)calloc(1u, sizeof(*fn));
        TEST_CHECK(fn != NULL);
        fn->base.ops = &g_r3_usb_fn_ops;
        fn->base.first_interface = 0u;
        fn->base.interface_count = 1u;
        fn->magic = UINT32_C(0xCAFE1234);
        fn->hold_cb = true;
        TEST_CHECK(nxsem_init(&fn->cb_entered_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&fn->cb_release_sem, 0, 0) == 0);

        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_register_function(udc.port, &fn->base).code ==
                   OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

        if (cb_kind == 0u)
          {
            uint8_t tx_buf[16];
            memset(tx_buf, 0xA5, sizeof(tx_buf));
            TEST_CHECK(rt_usb_ep_open(udc.port, &fn->base, 0x81u,
                                          OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
            TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, tx_buf, 16u).code ==
                       OS_OK);
          }
        else if (cb_kind == 1u)
          {
            uint8_t rx_buf[16];
            memset(rx_buf, 0, sizeof(rx_buf));
            TEST_CHECK(rt_usb_ep_open(udc.port, &fn->base, 0x01u,
                                          OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
            TEST_CHECK(rt_usb_ep_rx(udc.port, 0x01u, rx_buf, 16u).code ==
                       OS_OK);
          }
        else if (cb_kind == 3u)
          {
            fn->hold_cb = false;
            rt_usb_enter_configured(udc.port, NULL);
            fn->reset_calls = 0u;
            fn->cb_done = false;
            fn->hold_cb = true;
            os_usb_udc_on_setup(udc.port, class_out_setup);
            TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);
          }

        cb_ctx.port = udc.port;
        cb_ctx.kind = cb_kind;
        TEST_CHECK(test_thread_start(&cb_th, r3_usb_udc_cb_worker, &cb_ctx));
        TEST_CHECK(nxsem_wait_uninterruptible(&fn->cb_entered_sem) == 0);

        pctx.sem = &fn->cb_release_sem;
        pctx.delay_ms = 5u;
        TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

        TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn->base).code ==
                   OS_OK);
        TEST_CHECK(usb_dev_phase_load_acq(udc.port) ==
                   OS_USB_DEV_PHASE_STOPPED);
        TEST_CHECK(__atomic_load_n(&fn->cb_done, __ATOMIC_ACQUIRE));

        if (cb_kind == 0u)
          {
            expected_calls = fn->ep_in_calls;
            TEST_CHECK(fn->reset_calls == 1u);
          }
        else if (cb_kind == 1u)
          {
            expected_calls = fn->ep_out_calls;
            TEST_CHECK(fn->reset_calls == 1u);
          }
        else if (cb_kind == 2u)
          {
            /* 1 ISR on_reset + 1 Disconnect-First teardown on_reset */
            expected_calls = (fn->reset_calls == 2u) ? 1u : 0u;
          }
        else
          {
            expected_calls = fn->class_setup_calls;
            TEST_CHECK(fn->reset_calls == 1u);
          }
        TEST_CHECK(expected_calls == 1u);

        (void)nxsem_destroy(&fn->cb_entered_sem);
        (void)nxsem_destroy(&fn->cb_release_sem);
        free(fn); /* ASan immediately traps UAF if callback was still running */

        TEST_CHECK(test_thread_join(rel_th));
        TEST_CHECK(test_thread_join(cb_th));
      }

    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
  }

  return 0;
}

/* --- (3) R2-A1-Bug7: usb_msc msc_poll_step_port media_lost cancel --- */

static int test_r3_usb_msc_poll_media_lost_cancel(void)
{
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static rt_udc_hw udc;
  static os_usb_msc_instance msc_inst;
  static os_usb_msc_family_config_t msc_fcfg;
  static os_device_desc msc_desc;
  os_usb_msc msc = OS_USB_MSC_INVALID;
  os_result res;
  uint32_t hits;

  os_usb_msc_family_reset();
  os_usb_dev_family_reset();

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = g_rt_usb_ep0_buf;
  udev_fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  udev_fcfg.max_endpoints = 8u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_r3_msc";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  memset(&udev_inst, 0, sizeof(udev_inst));
  memset(&udc, 0, sizeof(udc));
  udc.base.ops = &g_rt_udc_ops;
  udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
  TEST_CHECK(udc.port != NULL);

  memset(&msc_inst, 0, sizeof(msc_inst));
  memset(&msc_fcfg, 0, sizeof(msc_fcfg));
  msc_fcfg.vendor_str = "TEST";
  msc_fcfg.product_str = "R3_MSC";
  msc_fcfg.revision_str = "1.0";
  msc_fcfg.io_buf = g_rt_msc_io_buf;
  msc_fcfg.io_buf_bytes = (uint32_t)sizeof(g_rt_msc_io_buf);
  msc_fcfg.cbw_csw_buf = g_rt_msc_cbw_buf;
  msc_fcfg.cbw_csw_bytes = (uint32_t)sizeof(g_rt_msc_cbw_buf);
  msc_fcfg.fs_mps = 64u;
  msc_fcfg.hs_mps = 64u;
  msc_fcfg.first_interface = 0u;
  msc_fcfg.ep_bulk_in = 1u;
  msc_fcfg.ep_bulk_out = 1u;

  memset(&msc_desc, 0, sizeof(msc_desc));
  msc_desc.name = "usb_msc_r3";
  msc_desc.family = OS_FAMILY_USB_MSC;
  msc_desc.state = OS_DEVICE_STATE_READY;
  msc_desc.parent = &udev_desc;
  msc_desc.runtime = (uint8_t *)&msc_inst;
  msc_desc.family_config = (uint8_t *)&msc_fcfg;

  TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
  TEST_CHECK(os_usb_msc_open_device(&msc_desc, &msc).code == OS_OK);

  /* Arm media_lost condition and inject -ECANCELED on media_lock acquire */
  msc_inst.port.media_attached = true;
  msc_inst.port.media_removed_pending = true;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 1u);
  res = os_usb_msc_poll_step(msc, OS_DEADLINE_MS(500));
  hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(hits > 0u);
  TEST_CHECK(res.code != OS_OK);

  msc_inst.port.media_attached = false;
  msc_inst.port.media_removed_pending = false;
  TEST_CHECK(os_usb_msc_close(msc, OS_DEADLINE_MS(500)).code == OS_OK);
  os_usb_msc_family_reset();
  os_usb_dev_family_reset();
  return 0;
}

/* --- (4) R2-A1-Bug2 & Bug3: UART/SPI/I2C abort & done vs family_reset --- */

typedef struct r3_uart_abort_ctx
{
  os_uart       uart;
  volatile bool stop;
} r3_uart_abort_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_uart_abort_worker(void *arg)
{
  r3_uart_abort_ctx *ctx = (r3_uart_abort_ctx *)arg;
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      (void)os_uart_abort(ctx->uart);
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_spi_irq_hw
{
  os_spi_backend base;
  os_spi_bus    *bus;
  sem_t          kick_sem;
  volatile bool  stop;
} r3_spi_irq_hw;

static os_result r3_spi_xfer_irq(os_spi_backend *hw,
                                 const uint8_t *tx_buf,
                                 uint8_t *rx_buf,
                                 uint32_t len)
{
  r3_spi_irq_hw *m = OS_CONTAINER_OF(hw, r3_spi_irq_hw, base);
  (void)tx_buf;
  (void)rx_buf;
  (void)len;
  (void)nxsem_post(&m->kick_sem);
  return OS_RESULT_OK;
}

static void r3_spi_abort_hw(os_spi_backend *hw)
{
  (void)hw;
}

static const os_spi_backend_ops g_r3_spi_irq_ops =
{
  .configure = rt_spi_configure,
  .set_cs    = rt_spi_set_cs,
  .xfer_irq  = r3_spi_xfer_irq,
  .abort     = r3_spi_abort_hw,
  .shutdown  = rt_spi_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL r3_spi_done_worker(void *arg)
{
  r3_spi_irq_hw *m = (r3_spi_irq_hw *)arg;
  while (!__atomic_load_n(&m->stop, __ATOMIC_ACQUIRE))
    {
      if (nxsem_wait_uninterruptible(&m->kick_sem) == 0 &&
          !__atomic_load_n(&m->stop, __ATOMIC_ACQUIRE))
        {
          os_spi_backend_transfer_done(m->bus, OS_RESULT_OK);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_spi_race_ctx
{
  os_spi        spi;
  volatile bool stop;
} r3_spi_race_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_spi_xfer_loop_worker(void *arg)
{
  r3_spi_race_ctx *ctx = (r3_spi_race_ctx *)arg;
  const uint8_t tx[4] = { 1u, 2u, 3u, 4u };
  uint8_t rx[4];
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (os_spi_transfer(ctx->spi, tx, rx, sizeof(tx),
                          OS_DEADLINE_MS(50)).code == OS_NOT_FOUND)
        {
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r3_spi_abort_loop_worker(void *arg)
{
  r3_spi_race_ctx *ctx = (r3_spi_race_ctx *)arg;
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (os_spi_abort(ctx->spi).code == OS_NOT_FOUND)
        {
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_i2c_irq_hw
{
  os_i2c_backend base;
  os_i2c_bus    *bus;
  sem_t          kick_sem;
  volatile bool  stop;
} r3_i2c_irq_hw;

static os_result r3_i2c_step_irq(os_i2c_backend *hw,
                                 const os_i2c_step_desc *step,
                                 const uint8_t *tx_buf,
                                 uint8_t *rx_buf)
{
  r3_i2c_irq_hw *m = OS_CONTAINER_OF(hw, r3_i2c_irq_hw, base);
  (void)step;
  (void)tx_buf;
  (void)rx_buf;
  (void)nxsem_post(&m->kick_sem);
  return OS_RESULT_OK;
}

static void r3_i2c_abort_hw(os_i2c_backend *hw)
{
  (void)hw;
}

static const os_i2c_backend_ops g_r3_i2c_irq_ops =
{
  .step_irq = r3_i2c_step_irq,
  .abort    = r3_i2c_abort_hw,
  .shutdown = rt_i2c_shutdown
};

static test_thread_ret_t TEST_THREAD_CALL r3_i2c_done_worker(void *arg)
{
  r3_i2c_irq_hw *m = (r3_i2c_irq_hw *)arg;
  while (!__atomic_load_n(&m->stop, __ATOMIC_ACQUIRE))
    {
      if (nxsem_wait_uninterruptible(&m->kick_sem) == 0 &&
          !__atomic_load_n(&m->stop, __ATOMIC_ACQUIRE))
        {
          os_i2c_backend_step_done(m->bus, OS_RESULT_OK);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r3_i2c_race_ctx
{
  os_i2c        i2c;
  volatile bool stop;
} r3_i2c_race_ctx;

static test_thread_ret_t TEST_THREAD_CALL r3_i2c_xfer_loop_worker(void *arg)
{
  r3_i2c_race_ctx *ctx = (r3_i2c_race_ctx *)arg;
  const uint8_t tx[2] = { 0x10u, 0x20u };
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (os_i2c_write(ctx->i2c, tx, sizeof(tx),
                       OS_DEADLINE_MS(50)).code == OS_NOT_FOUND)
        {
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r3_i2c_abort_loop_worker(void *arg)
{
  r3_i2c_race_ctx *ctx = (r3_i2c_race_ctx *)arg;
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (os_i2c_abort(ctx->i2c).code == OS_NOT_FOUND)
        {
          break;
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r3_uart_spi_i2c_abort_vs_family_reset(void)
{
  uint32_t iter;

  /* Part A (R2-A1-Bug2): os_uart_abort vs os_uart_family_reset */
  {
    static _Alignas(32) uint8_t rx_ring[128];
    static os_uart_dev udev;
    static os_uart_family_config_t fcfg;
    static os_device_desc dev;
    static rt_uart_hw hw;

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.initial_line.baudrate = 115200u;
    fcfg.initial_line.data_bits = 8u;
    fcfg.initial_line.parity = OS_UART_PARITY_NONE;
    fcfg.initial_line.stop_half_bits = 2u;
    fcfg.rx_ring = rx_ring;
    fcfg.rx_ring_bytes = (uint32_t)sizeof(rx_ring);
    fcfg.rx_mode = OS_UART_RX_RAW;
    fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

    memset(&dev, 0, sizeof(dev));
    dev.name = "uart_r3_abort";
    dev.family = OS_FAMILY_UART;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&udev;
    dev.family_config = (uint8_t *)&fcfg;

    for (iter = 0u; iter < 30u; iter++)
      {
        os_uart uart = OS_UART_INVALID;
        rt_uart_io_ctx rx_ctx;
        r3_uart_abort_ctx actx;
        test_thread_t rx_th;
        test_thread_t ab_th;

        os_uart_family_reset();
        memset(&udev, 0, sizeof(udev));
        memset(&hw, 0, sizeof(hw));
        hw.base.ops = &g_rt_uart_ops;
        TEST_CHECK(nxsem_init(&hw.tx_entered_sem, 0, 0) == 0);
        hw.port = (os_uart_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
        TEST_CHECK(hw.port != NULL);
        TEST_CHECK(os_uart_open_device(&dev, &uart).code == OS_OK);

        memset(&rx_ctx, 0, sizeof(rx_ctx));
        rx_ctx.uart = uart;
        actx.uart = uart;
        actx.stop = false;

        TEST_CHECK(test_thread_start(&rx_th, rt_uart_rx_worker, &rx_ctx));
        TEST_CHECK(test_thread_start(&ab_th, r3_uart_abort_worker, &actx));
        test_sleep_ms(1u);

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 3u);
        os_uart_family_reset();
        host_fault_inject_reset();

        __atomic_store_n(&actx.stop, true, __ATOMIC_RELEASE);
        TEST_CHECK(test_thread_join(ab_th));
        TEST_CHECK(test_thread_join(rx_th));
        (void)nxsem_destroy(&hw.tx_entered_sem);
      }
  }

  /* Part B (R2-A1-Bug3): os_spi_abort & transfer_done vs os_spi_family_reset */
  {
    static os_spi_dev sdev;
    static os_spi_family_config_t fcfg;
    static os_device_desc dev;
    static r3_spi_irq_hw hw;
    const os_spi_slave_config scfg =
    {
      .max_hz = 1000000u,
      .mode = OS_SPI_MODE_0,
      .bits_per_word = 8u,
      .cs_id = 1u,
      .lsb_first = false
    };

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.max_hz = 10000000u;
    fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

    memset(&dev, 0, sizeof(dev));
    dev.name = "spi_r3_abort";
    dev.family = OS_FAMILY_SPI;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&sdev;
    dev.family_config = (uint8_t *)&fcfg;

    for (iter = 0u; iter < 30u; iter++)
      {
        os_spi spi = OS_SPI_INVALID;
        r3_spi_race_ctx rctx;
        test_thread_t done_th;
        test_thread_t xfer_th;
        test_thread_t ab_th;

        os_spi_family_reset();
        memset(&sdev, 0, sizeof(sdev));
        memset(&hw, 0, sizeof(hw));
        hw.base.ops = &g_r3_spi_irq_ops;
        hw.stop = false;
        TEST_CHECK(nxsem_init(&hw.kick_sem, 0, 0) == 0);
        hw.bus = (os_spi_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
        TEST_CHECK(hw.bus != NULL);
        TEST_CHECK(os_spi_open_device(&dev, &scfg, &spi).code == OS_OK);

        rctx.spi = spi;
        rctx.stop = false;
        TEST_CHECK(test_thread_start(&done_th, r3_spi_done_worker, &hw));
        TEST_CHECK(test_thread_start(&xfer_th, r3_spi_xfer_loop_worker, &rctx));
        TEST_CHECK(test_thread_start(&ab_th, r3_spi_abort_loop_worker, &rctx));
        test_sleep_ms(1u);

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 3u);
        os_spi_family_reset();
        host_fault_inject_reset();

        __atomic_store_n(&rctx.stop, true, __ATOMIC_RELEASE);
        __atomic_store_n(&hw.stop, true, __ATOMIC_RELEASE);
        (void)nxsem_post(&hw.kick_sem);
        TEST_CHECK(test_thread_join(ab_th));
        TEST_CHECK(test_thread_join(xfer_th));
        TEST_CHECK(test_thread_join(done_th));
        (void)nxsem_destroy(&hw.kick_sem);
      }
  }

  /* Part C (R2-A1-Bug3): os_i2c_abort & step_done vs os_i2c_family_reset */
  {
    static os_i2c_dev idev;
    static os_i2c_family_config_t fcfg;
    static os_device_desc dev;
    static r3_i2c_irq_hw hw;
    const os_i2c_slave_config scfg = { .addr = 0x50u };

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.speed_hz = 400000u;
    fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

    memset(&dev, 0, sizeof(dev));
    dev.name = "i2c_r3_abort";
    dev.family = OS_FAMILY_I2C;
    dev.state = OS_DEVICE_STATE_READY;
    dev.runtime = (uint8_t *)&idev;
    dev.family_config = (uint8_t *)&fcfg;

    for (iter = 0u; iter < 30u; iter++)
      {
        os_i2c i2c = OS_I2C_INVALID;
        r3_i2c_race_ctx rctx;
        test_thread_t done_th;
        test_thread_t xfer_th;
        test_thread_t ab_th;

        os_i2c_family_reset();
        memset(&idev, 0, sizeof(idev));
        memset(&hw, 0, sizeof(hw));
        hw.base.ops = &g_r3_i2c_irq_ops;
        hw.stop = false;
        TEST_CHECK(nxsem_init(&hw.kick_sem, 0, 0) == 0);
        hw.bus = (os_i2c_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
        TEST_CHECK(hw.bus != NULL);
        TEST_CHECK(os_i2c_open_device(&dev, &scfg, &i2c).code == OS_OK);

        rctx.i2c = i2c;
        rctx.stop = false;
        TEST_CHECK(test_thread_start(&done_th, r3_i2c_done_worker, &hw));
        TEST_CHECK(test_thread_start(&xfer_th, r3_i2c_xfer_loop_worker, &rctx));
        TEST_CHECK(test_thread_start(&ab_th, r3_i2c_abort_loop_worker, &rctx));
        test_sleep_ms(1u);

        host_fault_inject_reset();
        host_fault_inject_sem_wait_err(-ECANCELED, 3u);
        os_i2c_family_reset();
        host_fault_inject_reset();

        __atomic_store_n(&rctx.stop, true, __ATOMIC_RELEASE);
        __atomic_store_n(&hw.stop, true, __ATOMIC_RELEASE);
        (void)nxsem_post(&hw.kick_sem);
        TEST_CHECK(test_thread_join(ab_th));
        TEST_CHECK(test_thread_join(xfer_th));
        TEST_CHECK(test_thread_join(done_th));
        (void)nxsem_destroy(&hw.kick_sem);
      }
  }

  return 0;
}

/* =========================================================================
 * Round-4 Deterministic Closure Tests (R3-A1-Bug1..4)
 * ========================================================================= */

/* --- (1) R3-A1-Bug1 & Bug4: usb_dev ep_open + ep0_arm_next_out_chunk vs unregister --- */

typedef struct r4_udc_hw
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  spinlock_t         lock;
  bool               ep0_out_armed;
  uint32_t           ep0_rx_count;
  uint32_t           ep0_abort_count;
  uint32_t           ep0_rx_without_inflight;
} r4_udc_hw;

static os_result r4_udc_start(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  (void)hw;
  (void)setup_dma;
  return OS_RESULT_OK;
}

static void r4_udc_stop(os_usb_udc_backend *hw)
{
  (void)hw;
}

static os_result r4_udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result r4_udc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  (void)hw;
  (void)setup_dma;
  return OS_RESULT_OK;
}

static os_result r4_udc_ep_open(os_usb_udc_backend *hw,
                                uint8_t ep_addr,
                                os_usb_ep_type type,
                                uint16_t mps)
{
  (void)hw;
  (void)ep_addr;
  (void)type;
  (void)mps;
  return OS_RESULT_OK;
}

static void r4_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
}

static os_result r4_udc_ep_stall(os_usb_udc_backend *hw,
                                 uint8_t ep_addr,
                                 bool stall)
{
  (void)hw;
  (void)ep_addr;
  (void)stall;
  return OS_RESULT_OK;
}

static bool r4_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
  return false;
}

static os_result r4_udc_ep_tx_irq(os_usb_udc_backend *hw,
                                  uint8_t ep_in,
                                  const uint8_t *buf,
                                  uint32_t len)
{
  (void)hw;
  (void)ep_in;
  (void)buf;
  (void)len;
  return OS_RESULT_OK;
}

static os_result r4_udc_ep_rx_irq(os_usb_udc_backend *hw,
                                  uint8_t ep_out,
                                  uint8_t *buf,
                                  uint32_t max_len)
{
  r4_udc_hw *m = OS_CONTAINER_OF(hw, r4_udc_hw, base);
  (void)buf;
  (void)max_len;
  if (ep_out == os_usb_ep_addr_out(0u))
    {
      irqstate_t flags = spin_lock_irqsave(&m->lock);
      m->ep0_out_armed = true;
      m->ep0_rx_count++;
      if (m->port != NULL &&
          m->port->ep0_stage == OS_USB_EP0_DATA_OUT &&
          usb_dev_priv(m->port)->bus_ref.count == 0u)
        {
          m->ep0_rx_without_inflight++;
        }
      spin_unlock_irqrestore(&m->lock, flags);
    }
  return OS_RESULT_OK;
}

static void r4_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r4_udc_hw *m = OS_CONTAINER_OF(hw, r4_udc_hw, base);
  if (ep_addr == os_usb_ep_addr_out(0u))
    {
      irqstate_t flags = spin_lock_irqsave(&m->lock);
      m->ep0_out_armed = false;
      m->ep0_abort_count++;
      spin_unlock_irqrestore(&m->lock, flags);
    }
}

static const os_usb_udc_backend_ops g_r4_udc_ops =
{
  .start         = r4_udc_start,
  .stop          = r4_udc_stop,
  .set_address   = r4_udc_set_address,
  .ep0_arm_setup = r4_udc_arm_setup,
  .ep_open       = r4_udc_ep_open,
  .ep_close      = r4_udc_ep_close,
  .ep_stall      = r4_udc_ep_stall,
  .ep_is_stalled = r4_udc_ep_is_stalled,
  .ep_tx_irq     = r4_udc_ep_tx_irq,
  .ep_rx_irq     = r4_udc_ep_rx_irq,
  .ep_abort      = r4_udc_ep_abort
};

typedef struct r4_usb_test_fn
{
  os_usb_function  base;
  os_usb_dev_port *saved_parent;
  sem_t            entered_sem;
  sem_t            release_sem;
  bool             hold_set_config;
  os_result        early_ep_open_res;
  os_result        late_ep_open_res;
  volatile bool    set_config_done;
} r4_usb_test_fn;

static os_result r4_usb_fn_set_config(os_usb_function *fn,
                                      bool active,
                                      os_usb_speed speed)
{
  r4_usb_test_fn *f = OS_CONTAINER_OF(fn, r4_usb_test_fn, base);
  (void)speed;

  if (!active)
    {
      return OS_RESULT_OK;
    }

  /* Open EP 1 IN before unregister starts */
  f->early_ep_open_res = rt_usb_ep_open(f->saved_parent, fn, 0x81u,
                                            OS_USB_EP_TYPE_BULK, 64u);
  if (f->hold_set_config)
    {
      (void)nxsem_post(&f->entered_sem);
      (void)nxsem_wait_uninterruptible(&f->release_sem);
    }

  /* Attempt to open EP 2 IN after unregister has cleared fn->parent.
   * Return OS_RESULT_OK so ep0_handle_set_configuration does NOT roll back
   * EP 1 IN itself — proving unregister_function() closed EP 1 IN.
   */
  f->late_ep_open_res = rt_usb_ep_open(f->saved_parent, fn, 0x82u,
                                           OS_USB_EP_TYPE_BULK, 64u);
  __atomic_store_n(&f->set_config_done, true, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result r4_usb_fn_class_setup(os_usb_function *fn,
                                       const os_usb_setup_packet *setup,
                                       uint8_t *data,
                                       uint32_t data_len,
                                       uint32_t *out_len)
{
  (void)fn;
  (void)setup;
  (void)data;
  (void)data_len;
  if (out_len != NULL)
    {
      *out_len = 0u;
    }
  return OS_RESULT_OK;
}

static const os_usb_function_ops g_r4_usb_fn_ops =
{
  .set_config  = r4_usb_fn_set_config,
  .class_setup = r4_usb_fn_class_setup
};

static test_thread_ret_t TEST_THREAD_CALL r4_usb_set_config_worker(void *arg)
{
  os_usb_dev_port *port = (os_usb_dev_port *)arg;
  const uint8_t set_cfg_1[8] =
  {
    0x00u, OS_USB_REQ_SET_CONFIGURATION, 0x01u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  rt_usb_enter_address(port, NULL);
  os_usb_udc_on_setup(port, set_cfg_1);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_usb_ep0_stress_ctx
{
  os_usb_dev_port *port;
  r4_udc_hw       *udc;
  volatile bool    stop;
} r4_usb_ep0_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_usb_ep0_out_worker(void *arg)
{
  r4_usb_ep0_stress_ctx *ctx = (r4_usb_ep0_stress_ctx *)arg;
  const uint8_t class_out_128[8] =
  {
    0x21u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 128u, 0x00u
  };

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      int chunk;
      os_usb_udc_on_setup(ctx->port, class_out_128);
      for (chunk = 0; chunk < 2; chunk++)
        {
          bool was_armed;
          irqstate_t flags = spin_lock_irqsave(&ctx->udc->lock);
          was_armed = ctx->udc->ep0_out_armed;
          ctx->udc->ep0_out_armed = false;
          spin_unlock_irqrestore(&ctx->udc->lock, flags);
          if (was_armed)
            {
              os_usb_udc_on_ep_out_done(ctx->port, 0x00u, 64u);
            }
        }
      os_usb_udc_on_ep_in_done(ctx->port, 0x80u, 0u);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_usb_ep_open_and_ep0_arm_vs_unregister(void)
{
  static os_usb_dev_instance inst;
  static os_usb_dev_family_config_t fcfg;
  static os_device_desc desc;
  static r4_udc_hw udc;
  os_usb_dev udev_h = OS_USB_DEV_INVALID;
  uint8_t ep;
  uint32_t iter;

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.device_desc.data = g_rt_usb_dev_desc;
  fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  fcfg.string_table.data = g_rt_usb_str_tbl;
  fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  fcfg.ep0_buf = g_rt_usb_ep0_buf;
  fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  fcfg.max_endpoints = 8u;

  memset(&desc, 0, sizeof(desc));
  desc.name = "usb_dev_r4";
  desc.family = OS_FAMILY_USB_DEV;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&inst;
  desc.family_config = (uint8_t *)&fcfg;

  os_usb_dev_family_reset();
  memset(&inst, 0, sizeof(inst));
  memset(&udc, 0, sizeof(udc));
  spin_lock_init(&udc.lock);
  udc.base.ops = &g_r4_udc_ops;
  udc.port = (os_usb_dev_register_device(&desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
  TEST_CHECK(udc.port != NULL);
  TEST_CHECK(os_usb_dev_open_device(&desc, &udev_h).code == OS_OK);

  /* Part A1 (R3-A1-Bug1): os_usb_dev_ep_open rejects unregistered fn & resetting */
  {
    r4_usb_test_fn unreg_fn;

    memset(&unreg_fn, 0, sizeof(unreg_fn));
    unreg_fn.base.ops = &g_r4_usb_fn_ops;
    unreg_fn.base.first_interface = 0u;
    unreg_fn.base.interface_count = 1u;

    /* owner->parent == NULL -> OS_UNAVAILABLE */
    TEST_CHECK(rt_usb_ep_open(udc.port, &unreg_fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code ==
               OS_UNAVAILABLE);

    /* Register fn, connect UDC, then verify phase == RESETTING -> OS_UNAVAILABLE */
    TEST_CHECK(os_usb_dev_register_function(udc.port, &unreg_fn.base).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_RESETTING);
    TEST_CHECK(rt_usb_ep_open(udc.port, &unreg_fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code ==
               OS_UNAVAILABLE);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_CONNECTED);

    /* Unregister fn while connected -> Disconnect-First -> OS_UNAVAILABLE */
    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &unreg_fn.base).code ==
               OS_OK);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    TEST_CHECK(rt_usb_ep_open(udc.port, &unreg_fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code ==
               OS_UNAVAILABLE);
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
  }

  /* Part A2 (R3-A1-Bug1): concurrent set_config opening EPs vs unregister */
  {
    r4_usb_test_fn *fn = (r4_usb_test_fn *)calloc(1u, sizeof(*fn));
    r2_delayed_post_ctx pctx;
    test_thread_t cfg_th;
    test_thread_t rel_th;

    TEST_CHECK(fn != NULL);
    fn->base.ops = &g_r4_usb_fn_ops;
    fn->base.first_interface = 0u;
    fn->base.interface_count = 1u;
    fn->saved_parent = udc.port;
    fn->hold_set_config = true;
    TEST_CHECK(nxsem_init(&fn->entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn->release_sem, 0, 0) == 0);

    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn->base).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

    TEST_CHECK(test_thread_start(&cfg_th, r4_usb_set_config_worker, udc.port));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn->entered_sem) == 0);

    /* Unregister while set_config is paused mid-execution after opening 0x81 */
    pctx.sem = &fn->release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn->base).code ==
               OS_OK);

    /* Unregister MUST have drained set_config AND closed all EPs of fn */
    TEST_CHECK(__atomic_load_n(&fn->set_config_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(fn->early_ep_open_res.code == OS_OK);
    TEST_CHECK(fn->late_ep_open_res.code == OS_UNAVAILABLE);

    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    for (ep = 1u; ep < udc.port->config.max_endpoints; ep++)
      {
        TEST_CHECK(!udc.port->ep_in[ep].hw_open);
        TEST_CHECK(udc.port->ep_in[ep].owner == NULL);
        TEST_CHECK(!udc.port->ep_out[ep].hw_open);
        TEST_CHECK(udc.port->ep_out[ep].owner == NULL);
      }

    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(cfg_th));
    (void)nxsem_destroy(&fn->entered_sem);
    (void)nxsem_destroy(&fn->release_sem);
    free(fn);
  }

  /* Part B (R3-A1-Bug4): ep0_arm_next_out_chunk vs unregister_function */
  for (iter = 0u; iter < 30u; iter++)
    {
      r4_usb_test_fn *fn = (r4_usb_test_fn *)calloc(1u, sizeof(*fn));
      r4_usb_ep0_stress_ctx sctx;
      test_thread_t ep0_th;
      irqstate_t flags;
      bool armed;

      TEST_CHECK(fn != NULL);
      fn->base.ops = &g_r4_usb_fn_ops;
      fn->base.first_interface = 0u;
      fn->base.interface_count = 1u;
      fn->saved_parent = udc.port;

      TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
      TEST_CHECK(os_usb_dev_register_function(udc.port, &fn->base).code ==
                 OS_OK);
      TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
      rt_usb_enter_configured(udc.port, NULL);

      sctx.port = udc.port;
      sctx.udc = &udc;
      sctx.stop = false;
      TEST_CHECK(test_thread_start(&ep0_th, r4_usb_ep0_out_worker, &sctx));
      test_sleep_ms(1u);

      TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn->base).code ==
                 OS_OK);
      __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(ep0_th));

      /* After unregister (with worker stopped), EP0 must be IDLE & unarmed */
      flags = spin_lock_irqsave(&udc.lock);
      armed = udc.ep0_out_armed;
      spin_unlock_irqrestore(&udc.lock, flags);

      TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_IDLE);
      TEST_CHECK(udc.port->ep0_out_fn == NULL);
      TEST_CHECK(!armed);
      TEST_CHECK(udc.ep0_rx_without_inflight == 0u);
      free(fn);
    }

  TEST_CHECK(udc.ep0_rx_count > 0u);
  TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
  os_usb_dev_family_reset();
  return 0;
}

/* --- (2) R3-A1-Bug2: UART backend ISR upcalls vs os_uart_family_reset --- */

typedef struct r4_uart_listener
{
  os_uart_listener base;
  uint32_t         magic;
  uint32_t         events_seen;
} r4_uart_listener;

static void r4_uart_on_event(os_uart_listener *self, uint32_t events)
{
  r4_uart_listener *l = OS_CONTAINER_OF(self, r4_uart_listener, base);
  if (l->magic == UINT32_C(0xA1B2C3D4))
    {
      __atomic_fetch_add(&l->events_seen, events != 0u ? 1u : 0u,
                         __ATOMIC_RELAXED);
    }
}

typedef struct r4_uart_upcall_ctx
{
  os_uart_port *port;
  os_uart       uart;
  volatile bool stop;
} r4_uart_upcall_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_uart_rx_upcall_worker(void *arg)
{
  r4_uart_upcall_ctx *ctx = (r4_uart_upcall_ctx *)arg;
  const uint8_t sample[4] = { 'r', '4', 'o', 'k' };

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_uart_backend_rx_push(ctx->port, sample, 4u, 0u);
      os_uart_backend_rx_event(ctx->port, OS_UART_RX_IDLE_END);
      os_uart_backend_rx_drop(ctx->port, 1u);
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_uart_tx_upcall_worker(void *arg)
{
  r4_uart_upcall_ctx *ctx = (r4_uart_upcall_ctx *)arg;
  const uint8_t tx_buf[4] = { 'T', 'X', '0', '1' };
  uint8_t rx_buf[16];
  uint32_t sent = 0u;
  os_uart_rx_info info;
  uint32_t n = 0u;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if ((n & 1u) == 0u)
        {
          os_uart_backend_tx_done(ctx->port);
        }
      else
        {
          os_uart_backend_tx_error(ctx->port, 1u);
        }
      (void)os_uart_read(ctx->uart, rx_buf, sizeof(rx_buf),
                         OS_DEADLINE_IMMEDIATE, &info);
      (void)os_uart_send(ctx->uart, tx_buf, sizeof(tx_buf),
                         OS_DEADLINE_IMMEDIATE, &sent);
      n++;
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_uart_backend_upcalls_vs_family_reset(void)
{
  static _Alignas(32) uint8_t rx_ring[128];
  static os_uart_dev udev;
  static os_uart_family_config_t fcfg;
  static os_device_desc dev;
  static rt_uart_hw hw;
  uint32_t iter;

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.initial_line.baudrate = 115200u;
  fcfg.initial_line.data_bits = 8u;
  fcfg.initial_line.parity = OS_UART_PARITY_NONE;
  fcfg.initial_line.stop_half_bits = 2u;
  fcfg.rx_ring = rx_ring;
  fcfg.rx_ring_bytes = (uint32_t)sizeof(rx_ring);
  fcfg.rx_mode = OS_UART_RX_RAW;
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

  memset(&dev, 0, sizeof(dev));
  dev.name = "uart_r4_upcall";
  dev.family = OS_FAMILY_UART;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&udev;
  dev.family_config = (uint8_t *)&fcfg;

  for (iter = 0u; iter < 30u; iter++)
    {
      os_uart uart = OS_UART_INVALID;
      r4_uart_listener *listener;
      r4_uart_upcall_ctx uctx;
      test_thread_t rx_th;
      test_thread_t tx_th;

      os_uart_family_reset();
      memset(&udev, 0, sizeof(udev));
      memset(&hw, 0, sizeof(hw));
      hw.base.ops = &g_rt_uart_ops;
      TEST_CHECK(nxsem_init(&hw.tx_entered_sem, 0, 0) == 0);
      hw.port = (os_uart_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.port != NULL);
      TEST_CHECK(os_uart_open_device(&dev, &uart).code == OS_OK);

      listener = (r4_uart_listener *)calloc(1u, sizeof(*listener));
      TEST_CHECK(listener != NULL);
      listener->base.on_event = r4_uart_on_event;
      listener->magic = UINT32_C(0xA1B2C3D4);
      TEST_CHECK(os_uart_set_listener(uart, &listener->base,
                                      OS_UART_EV_RX_READY |
                                      OS_UART_EV_TX_DONE |
                                      OS_UART_EV_ERROR).code == OS_OK);

      uctx.port = hw.port;
      uctx.uart = uart;
      uctx.stop = false;
      TEST_CHECK(test_thread_start(&rx_th, r4_uart_rx_upcall_worker, &uctx));
      TEST_CHECK(test_thread_start(&tx_th, r4_uart_tx_upcall_worker, &uctx));
      test_sleep_ms(1u);

      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 3u);
      os_uart_family_reset();
      host_fault_inject_reset();

      /* Listener MUST be completely drained before family_reset returns */
      free(listener);

      __atomic_store_n(&uctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(rx_th));
      TEST_CHECK(test_thread_join(tx_th));
      TEST_CHECK(udev.port.hw == NULL);
      (void)nxsem_destroy(&hw.tx_entered_sem);
    }

  return 0;
}

/* --- (3) R3-A1-Bug3: SDMMC notify_xfer_done & notify_card_detect vs reset --- */

typedef struct r4_sd_hc
{
  os_sdmmc_hc_backend base;
  spinlock_t          lock;
  bool                present;
  bool                app_cmd_next;
  bool                hold_wake;
  sem_t               wake_entered_sem;
  sem_t               wake_release_sem;
  volatile bool       hw_deinited;
  uint32_t            wake_waiters_calls;
  uint32_t            wake_waiters_after_deinit;
  uint32_t            deinit_calls;
} r4_sd_hc;

static os_result r4_sd_get_signals(os_sdmmc_hc_backend *hc,
                                   bool *out_present,
                                   bool *out_wp)
{
  r4_sd_hc *m = OS_CONTAINER_OF(hc, r4_sd_hc, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  *out_present = m->present;
  *out_wp = false;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result r4_sd_exec_cmd(os_sdmmc_hc_backend *hc,
                                os_sdmmc_cmd *cmd,
                                os_deadline deadline,
                                const volatile bool *abort_flag)
{
  r4_sd_hc *m = OS_CONTAINER_OF(hc, r4_sd_hc, base);
  bool present;
  bool is_app;
  irqstate_t flags;
  (void)deadline;

  if (abort_flag != NULL && *abort_flag)
    {
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  flags = spin_lock_irqsave(&m->lock);
  present = m->present;
  is_app = m->app_cmd_next;
  m->app_cmd_next = (cmd->cmd_index == 55u);
  spin_unlock_irqrestore(&m->lock, flags);

  if (!present)
    {
      return os_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  memset(cmd->resp, 0, sizeof(cmd->resp));
  if (is_app && cmd->cmd_index == 41u)
    {
      cmd->resp[0] = UINT32_C(0xC0FF8000);
      return OS_RESULT_OK;
    }

  switch (cmd->cmd_index)
    {
      case 0u:
        return OS_RESULT_OK;
      case 8u:
        cmd->resp[0] = cmd->arg;
        return OS_RESULT_OK;
      case 2u:
        rt_set_r2_bits(cmd->resp, 127u, 120u, 0x03u);
        return OS_RESULT_OK;
      case 3u:
        cmd->resp[0] = (UINT32_C(0x1234) << 16u) | (3u << 9u);
        return OS_RESULT_OK;
      case 9u:
        rt_set_r2_bits(cmd->resp, 127u, 126u, 1u);
        rt_set_r2_bits(cmd->resp, 69u, 48u, 32767u);
        return OS_RESULT_OK;
      case 55u:
        cmd->resp[0] = (4u << 9u) | UINT32_C(0x00000120);
        return OS_RESULT_OK;
      default:
        cmd->resp[0] = (4u << 9u) | UINT32_C(0x00000100);
        return OS_RESULT_OK;
    }
}

static os_result r4_sd_xfer_irq(os_sdmmc_hc_backend *hc,
                                os_sdmmc_cmd *cmd,
                                const uint8_t *tx_buf,
                                uint8_t *rx_buf,
                                uint32_t byte_len,
                                uint8_t block_size_log2,
                                uint32_t data_timeout_ms,
                                os_deadline deadline)
{
  r4_sd_hc *m = OS_CONTAINER_OF(hc, r4_sd_hc, base);
  bool present;
  irqstate_t flags;
  (void)tx_buf;
  (void)block_size_log2;
  (void)data_timeout_ms;
  (void)deadline;

  flags = spin_lock_irqsave(&m->lock);
  present = m->present;
  m->app_cmd_next = false;
  spin_unlock_irqrestore(&m->lock, flags);

  if (!present)
    {
      return os_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  cmd->resp[0] = (4u << 9u) | UINT32_C(0x00000100);
  if (rx_buf != NULL && byte_len > 0u)
    {
      if (cmd->cmd_index == 51u && byte_len == 8u)
        {
          memset(rx_buf, 0, 8u);
          rx_buf[0] = 0x02u;
          rx_buf[1] = 0x01u;
        }
      else
        {
          memset(rx_buf, 0x5Au, byte_len);
        }
    }
  return OS_RESULT_OK;
}

static void r4_sd_wake_waiters(os_sdmmc_hc_backend *hc)
{
  r4_sd_hc *m = OS_CONTAINER_OF(hc, r4_sd_hc, base);
  __atomic_fetch_add(&m->wake_waiters_calls, 1u, __ATOMIC_RELAXED);
  if (__atomic_load_n(&m->hold_wake, __ATOMIC_ACQUIRE))
    {
      (void)nxsem_post(&m->wake_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->wake_release_sem);
    }
  if (__atomic_load_n(&m->hw_deinited, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->wake_waiters_after_deinit, 1u, __ATOMIC_RELAXED);
    }
}

static void r4_sd_deinit_hw(os_sdmmc_hc_backend *hc)
{
  r4_sd_hc *m = OS_CONTAINER_OF(hc, r4_sd_hc, base);
  __atomic_store_n(&m->hw_deinited, true, __ATOMIC_RELEASE);
  __atomic_fetch_add(&m->deinit_calls, 1u, __ATOMIC_RELAXED);
}

static const os_sdmmc_hc_backend_ops g_r4_sd_ops =
{
  .acquire_bus_hw   = rt_sd_acquire_bus_hw,
  .release_bus_hw   = rt_sd_release_bus_hw,
  .set_bus          = rt_sd_set_bus,
  .power_up_clocks  = rt_sd_power_up,
  .power_off        = rt_sd_power_off,
  .get_slot_signals = r4_sd_get_signals,
  .exec_cmd         = r4_sd_exec_cmd,
  .wait_busy        = rt_sd_wait_busy,
  .xfer_irq         = r4_sd_xfer_irq,
  .abort_halt       = rt_sd_abort_halt,
  .wake_waiters     = r4_sd_wake_waiters,
  .deinit_hw        = r4_sd_deinit_hw
};

static test_thread_ret_t TEST_THREAD_CALL r4_sd_cd_once_worker(void *arg)
{
  os_sdmmc_slot *slot = (os_sdmmc_slot *)arg;
  os_sdmmc_hc_notify_card_detect(slot, false);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r4_sd_notify_stress_ctx
{
  os_sdmmc_slot        *slot;
  const os_device_desc *dev;
  volatile bool         stop;
} r4_sd_notify_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL r4_sd_notify_spam_worker(void *arg)
{
  r4_sd_notify_stress_ctx *ctx = (r4_sd_notify_stress_ctx *)arg;
  uint32_t n = 0u;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_sdmmc_hc_notify_xfer_done(ctx->slot, OS_RESULT_OK);
      if ((n & 7u) == 0u)
        {
          os_sdmmc_hc_notify_card_detect(ctx->slot, (n & 8u) != 0u);
        }
      n++;
    }
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_sd_io_worker(void *arg)
{
  r4_sd_notify_stress_ctx *ctx = (r4_sd_notify_stress_ctx *)arg;
  uint8_t buf[512];

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_block h = OS_BLOCK_INVALID;
      if (os_block_open_device(ctx->dev, &h).code == OS_OK)
        {
          (void)os_block_read(h, 0u, buf, 1u, OS_DEADLINE_MS(20));
          (void)os_block_close(h, OS_DEADLINE_MS(20));
        }
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_sdmmc_notify_vs_cleanup_reset(void)
{
  static _Alignas(64) os_sdmmc_slot slot;
  static os_block_dev bdev;
  static os_block_family_config_t fcfg;
  static os_device_desc dev;
  static r4_sd_hc hc;
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * 512u,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  uint32_t iter;

  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.vfs_path = "/dev/r4sd0";
  fcfg.max_hz = 25000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

  memset(&dev, 0, sizeof(dev));
  dev.name = "sdmmc_r4";
  dev.family = OS_FAMILY_BLOCK;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&bdev;
  dev.family_config = (uint8_t *)&fcfg;

  /* Part A (deterministic): cleanup MUST drain in-flight wake_waiters BEFORE
   * calling deinit_hw(hc) and destroying xfer_done_sem.
   */
  {
    r2_delayed_post_ctx pctx;
    test_thread_t cd_th;
    test_thread_t rel_th;

    os_block_family_reset();
    host_fs_reset_blockdrivers();
    memset(&slot, 0, sizeof(slot));
    memset(&bdev, 0, sizeof(bdev));
    memset(&hc, 0, sizeof(hc));
    spin_lock_init(&hc.lock);
    hc.base.ops = &g_r4_sd_ops;
    hc.present = true;
    hc.hold_wake = true;
    TEST_CHECK(nxsem_init(&hc.wake_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&hc.wake_release_sem, 0, 0) == 0);

    TEST_CHECK(os_sdmmc_slot_init(&slot, &dev, &hc.base, &caps).code == OS_OK);

    TEST_CHECK(test_thread_start(&cd_th, r4_sd_cd_once_worker, &slot));
    TEST_CHECK(nxsem_wait_uninterruptible(&hc.wake_entered_sem) == 0);
    __atomic_store_n(&hc.hold_wake, false, __ATOMIC_RELEASE);

    pctx.sem = &hc.wake_release_sem;
    pctx.delay_ms = 5u;
    TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

    os_block_family_reset();

    TEST_CHECK(test_thread_join(rel_th));
    TEST_CHECK(test_thread_join(cd_th));
    TEST_CHECK(hc.wake_waiters_calls == 2u);
    TEST_CHECK(hc.deinit_calls == 1u);
    TEST_CHECK(hc.wake_waiters_after_deinit == 0u);
    (void)nxsem_destroy(&hc.wake_entered_sem);
    (void)nxsem_destroy(&hc.wake_release_sem);
    host_fs_reset_blockdrivers();
  }

  /* Part B (tight stress): notify_xfer_done & notify_card_detect vs reset */
  for (iter = 0u; iter < 30u; iter++)
    {
      r4_sd_notify_stress_ctx sctx;
      test_thread_t notify_th;
      test_thread_t io_th;
      bool with_io = ((iter & 1u) == 0u);

      memset(&io_th, 0, sizeof(io_th));
      os_block_family_reset();
      host_fs_reset_blockdrivers();
      memset(&slot, 0, sizeof(slot));
      memset(&bdev, 0, sizeof(bdev));
      memset(&hc, 0, sizeof(hc));
      spin_lock_init(&hc.lock);
      hc.base.ops = &g_r4_sd_ops;
      hc.present = true;
      hc.hold_wake = false;

      TEST_CHECK(os_sdmmc_slot_init(&slot, &dev, &hc.base, &caps).code ==
                 OS_OK);

      sctx.slot = &slot;
      sctx.dev = &dev;
      sctx.stop = false;
      TEST_CHECK(test_thread_start(&notify_th, r4_sd_notify_spam_worker, &sctx));
      if (with_io)
        {
          TEST_CHECK(test_thread_start(&io_th, r4_sd_io_worker, &sctx));
        }
      test_sleep_ms(1u);

      if (with_io)
        {
          os_block_family_reset();
        }
      else
        {
          os_sdmmc_reset_all();
          os_block_family_reset();
        }

      __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(notify_th));
      if (with_io)
        {
          TEST_CHECK(test_thread_join(io_th));
        }
      TEST_CHECK(hc.deinit_calls == 1u);
      TEST_CHECK(hc.wake_waiters_after_deinit == 0u);
      host_fs_reset_blockdrivers();
    }

  return 0;
}

/* --- (4) R3-A2-Bug3: set_listener(NULL) drain vs close() / family_reset() --- */

typedef struct r4_drain_sync
{
  sem_t         in_cb_sem;
  sem_t         release_cb_sem;
  volatile bool cb_done;
} r4_drain_sync;

typedef struct r4_uart_drain_l
{
  os_uart_listener base;
  uint32_t         magic;
  r4_drain_sync   *sync;
} r4_uart_drain_l;

static void r4_uart_drain_cb(os_uart_listener *self, uint32_t ev)
{
  r4_uart_drain_l *l = OS_CONTAINER_OF(self, r4_uart_drain_l, base);
  (void)ev;
  (void)nxsem_post(&l->sync->in_cb_sem);
  (void)nxsem_wait_uninterruptible(&l->sync->release_cb_sem);
  if (l->magic == UINT32_C(0xD4A10001))
    {
      __atomic_store_n(&l->sync->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct r4_blk_drain_l
{
  os_block_listener base;
  uint32_t          magic;
  r4_drain_sync    *sync;
} r4_blk_drain_l;

static void r4_blk_drain_cb(os_block_listener *self, uint32_t ev)
{
  r4_blk_drain_l *l = OS_CONTAINER_OF(self, r4_blk_drain_l, base);
  (void)ev;
  (void)nxsem_post(&l->sync->in_cb_sem);
  (void)nxsem_wait_uninterruptible(&l->sync->release_cb_sem);
  if (l->magic == UINT32_C(0xD4A10002))
    {
      __atomic_store_n(&l->sync->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct r4_ser_drain_l
{
  os_usb_serial_listener base;
  uint32_t               magic;
  r4_drain_sync         *sync;
} r4_ser_drain_l;

static void r4_ser_drain_cb(os_usb_serial_listener *self, uint32_t ev)
{
  r4_ser_drain_l *l = OS_CONTAINER_OF(self, r4_ser_drain_l, base);
  (void)ev;
  (void)nxsem_post(&l->sync->in_cb_sem);
  (void)nxsem_wait_uninterruptible(&l->sync->release_cb_sem);
  if (l->magic == UINT32_C(0xD4A10003))
    {
      __atomic_store_n(&l->sync->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct r4_bulk_drain_l
{
  os_usb_bulk_listener base;
  uint32_t             magic;
  r4_drain_sync       *sync;
} r4_bulk_drain_l;

static void r4_bulk_drain_cb(os_usb_bulk_listener *self, uint32_t ev)
{
  r4_bulk_drain_l *l = OS_CONTAINER_OF(self, r4_bulk_drain_l, base);
  (void)ev;
  (void)nxsem_post(&l->sync->in_cb_sem);
  (void)nxsem_wait_uninterruptible(&l->sync->release_cb_sem);
  if (l->magic == UINT32_C(0xD4A10004))
    {
      __atomic_store_n(&l->sync->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct r4_net_drain_l
{
  os_usb_net_listener base;
  uint32_t            magic;
  r4_drain_sync      *sync;
} r4_net_drain_l;

static void r4_net_drain_cb(os_usb_net_listener *self, uint32_t ev)
{
  r4_net_drain_l *l = OS_CONTAINER_OF(self, r4_net_drain_l, base);
  (void)ev;
  (void)nxsem_post(&l->sync->in_cb_sem);
  (void)nxsem_wait_uninterruptible(&l->sync->release_cb_sem);
  if (l->magic == UINT32_C(0xD4A10005))
    {
      __atomic_store_n(&l->sync->cb_done, true, __ATOMIC_RELEASE);
    }
}

typedef struct r4_msc_drain_l
{
  os_usb_msc_listener base;
  uint32_t            magic;
  r4_drain_sync      *sync;
} r4_msc_drain_l;

static void r4_msc_drain_cb(os_usb_msc_listener *self, uint32_t ev)
{
  r4_msc_drain_l *l = OS_CONTAINER_OF(self, r4_msc_drain_l, base);
  (void)ev;
  (void)nxsem_post(&l->sync->in_cb_sem);
  (void)nxsem_wait_uninterruptible(&l->sync->release_cb_sem);
  if (l->magic == UINT32_C(0xD4A10006))
    {
      __atomic_store_n(&l->sync->cb_done, true, __ATOMIC_RELEASE);
    }
}

static test_thread_ret_t TEST_THREAD_CALL r4_uart_close_worker(void *arg)
{
  os_uart h = *(const os_uart *)arg;
  (void)os_uart_close(h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_uart_reset_worker(void *arg)
{
  (void)arg;
  os_uart_family_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_blk_close_worker(void *arg)
{
  os_block h = *(const os_block *)arg;
  (void)os_block_close(h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_blk_reset_worker(void *arg)
{
  (void)arg;
  os_block_family_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_ser_close_worker(void *arg)
{
  os_usb_serial h = *(const os_usb_serial *)arg;
  (void)os_usb_serial_close(h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_ser_reset_worker(void *arg)
{
  (void)arg;
  os_usb_serial_family_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_bulk_close_worker(void *arg)
{
  os_usb_bulk h = *(const os_usb_bulk *)arg;
  (void)os_usb_bulk_close(h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_bulk_reset_worker(void *arg)
{
  (void)arg;
  os_usb_bulk_family_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_net_close_worker(void *arg)
{
  os_usb_net h = *(const os_usb_net *)arg;
  (void)os_usb_net_close(h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_net_reset_worker(void *arg)
{
  (void)arg;
  os_usb_net_family_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_msc_close_worker(void *arg)
{
  os_usb_msc h = *(const os_usb_msc *)arg;
  (void)os_usb_msc_close(h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_msc_reset_worker(void *arg)
{
  (void)arg;
  os_usb_msc_family_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_usb_net_link_up_worker(void *arg)
{
  os_usb_function *fn = (os_usb_function *)arg;
  (void)fn->ops->set_config(fn, true, OS_USB_SPEED_FULL);
  (void)fn->ops->set_interface(fn, (uint8_t)(fn->first_interface + 1u), 1u);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r4_usb_msc_disc_worker(void *arg)
{
  os_usb_function *fn = (os_usb_function *)arg;
  fn->ops->on_reset(fn);
  return TEST_THREAD_RET_ZERO;
}

static int test_r4_set_listener_null_drain_vs_close_reset(void)
{
  uint8_t mode;

  /* 1) UART: set_listener(NULL) vs close() (mode=0) & family_reset() (mode=1) */
  for (mode = 0u; mode < 2u; mode++)
    {
      static _Alignas(32) uint8_t rx_ring[128];
      static os_uart_dev udev;
      static os_uart_family_config_t fcfg;
      static os_device_desc dev;
      static rt_uart_hw hw;
      r4_drain_sync sync;
      r4_uart_drain_l *l;
      r2_delayed_post_ctx pctx;
      test_thread_t cb_th;
      test_thread_t td_th;
      test_thread_t rel_th;
      os_uart h = OS_UART_INVALID;
      os_result res;

      os_uart_family_reset();
      memset(&udev, 0, sizeof(udev));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&dev, 0, sizeof(dev));
      memset(&hw, 0, sizeof(hw));
      memset(&sync, 0, sizeof(sync));

      fcfg.initial_line.baudrate = 115200u;
      fcfg.initial_line.data_bits = 8u;
      fcfg.initial_line.parity = OS_UART_PARITY_NONE;
      fcfg.initial_line.stop_half_bits = 2u;
      fcfg.rx_ring = rx_ring;
      fcfg.rx_ring_bytes = (uint32_t)sizeof(rx_ring);
      fcfg.rx_mode = OS_UART_RX_RAW;
      fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
      fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

      dev.name = "uart_r4_l";
      dev.family = OS_FAMILY_UART;
      dev.state = OS_DEVICE_STATE_READY;
      dev.runtime = (uint8_t *)&udev;
      dev.family_config = (uint8_t *)&fcfg;

      hw.base.ops = &g_rt_uart_ops;
      TEST_CHECK(nxsem_init(&hw.tx_entered_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
      hw.port = (os_uart_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.port != NULL);
      TEST_CHECK(os_uart_open_device(&dev, &h).code == OS_OK);

      l = (r4_uart_drain_l *)calloc(1u, sizeof(*l));
      TEST_CHECK(l != NULL);
      l->base.on_event = r4_uart_drain_cb;
      l->magic = UINT32_C(0xD4A10001);
      l->sync = &sync;
      TEST_CHECK(os_uart_set_listener(h, &l->base, OS_UART_EV_ERROR).code ==
                 OS_OK);

      TEST_CHECK(test_thread_start(&cb_th, rt_uart_cb_trigger_worker, hw.port));
      TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

      TEST_CHECK(test_thread_start(&td_th,
                                   mode == 0u ? r4_uart_close_worker
                                              : r4_uart_reset_worker,
                                   &h));
      test_sleep_ms(3u);

      pctx.sem = &sync.release_cb_sem;
      pctx.delay_ms = 6u;
      TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

      res = os_uart_set_listener(h, NULL, 0u);
      TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
      TEST_CHECK(res.code != OS_OK);
      free(l); /* ASan immediately traps if callback was still running */

      TEST_CHECK(test_thread_join(rel_th));
      TEST_CHECK(test_thread_join(td_th));
      TEST_CHECK(test_thread_join(cb_th));
      os_uart_family_reset();
      (void)nxsem_destroy(&sync.in_cb_sem);
      (void)nxsem_destroy(&sync.release_cb_sem);
      (void)nxsem_destroy(&hw.tx_entered_sem);
    }

  /* 2) Block: set_listener(NULL) vs close() (mode=0) & family_reset() (mode=1) */
  for (mode = 0u; mode < 2u; mode++)
    {
      static os_block_dev bdev;
      static os_block_family_config_t fcfg;
      static os_device_desc dev;
      static rt_blk_hw hw;
      r4_drain_sync sync;
      r4_blk_drain_l *l;
      r2_delayed_post_ctx pctx;
      test_thread_t cb_th;
      test_thread_t td_th;
      test_thread_t rel_th;
      os_block h = OS_BLOCK_INVALID;
      os_result res;

      os_block_family_reset();
      host_fs_reset_blockdrivers();
      memset(&bdev, 0, sizeof(bdev));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&dev, 0, sizeof(dev));
      memset(&hw, 0, sizeof(hw));
      memset(&sync, 0, sizeof(sync));

      fcfg.vfs_path = "/dev/r4blkl0";
      fcfg.max_hz = 25000000u;
      fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
      fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

      dev.name = "blk_r4_l";
      dev.family = OS_FAMILY_BLOCK;
      dev.state = OS_DEVICE_STATE_READY;
      dev.runtime = (uint8_t *)&bdev;
      dev.family_config = (uint8_t *)&fcfg;

      spin_lock_init(&hw.lock);
      hw.base.ops = &g_rt_blk_ops;
      hw.present = true;
      hw.media_gen = 1u;
      TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
      hw.port = (os_block_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.port != NULL);
      TEST_CHECK(os_block_open_device(&dev, &h).code == OS_OK);

      l = (r4_blk_drain_l *)calloc(1u, sizeof(*l));
      TEST_CHECK(l != NULL);
      l->base.on_event = r4_blk_drain_cb;
      l->magic = UINT32_C(0xD4A10002);
      l->sync = &sync;
      TEST_CHECK(os_block_set_listener(h, &l->base, OS_BLOCK_EV_IO_ERROR).code ==
                 OS_OK);

      TEST_CHECK(test_thread_start(&cb_th, rt_blk_notify_worker, hw.port));
      TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

      TEST_CHECK(test_thread_start(&td_th,
                                   mode == 0u ? r4_blk_close_worker
                                              : r4_blk_reset_worker,
                                   &h));
      test_sleep_ms(3u);

      pctx.sem = &sync.release_cb_sem;
      pctx.delay_ms = 6u;
      TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

      res = os_block_set_listener(h, NULL, 0u);
      TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
      TEST_CHECK(res.code != OS_OK);
      free(l);

      TEST_CHECK(test_thread_join(rel_th));
      TEST_CHECK(test_thread_join(td_th));
      TEST_CHECK(test_thread_join(cb_th));
      os_block_family_reset();
      host_fs_reset_blockdrivers();
      (void)nxsem_destroy(&sync.in_cb_sem);
      (void)nxsem_destroy(&sync.release_cb_sem);
    }

  /* 3..6) USB Serial / Bulk / Net / MSC */
  {
    static os_usb_dev_instance udev_inst;
    static os_usb_dev_family_config_t udev_fcfg;
    static os_device_desc udev_desc;
    static rt_udc_hw udc;

    memset(&udev_fcfg, 0, sizeof(udev_fcfg));
    udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
    udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
    udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
    udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
    udev_fcfg.string_table.data = g_rt_usb_str_tbl;
    udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
    udev_fcfg.ep0_buf = g_rt_usb_ep0_buf;
    udev_fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
    udev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    udev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
    udev_fcfg.max_endpoints = 8u;

    memset(&udev_desc, 0, sizeof(udev_desc));
    udev_desc.name = "usb_dev_r4_l";
    udev_desc.family = OS_FAMILY_USB_DEV;
    udev_desc.state = OS_DEVICE_STATE_READY;
    udev_desc.runtime = (uint8_t *)&udev_inst;
    udev_desc.family_config = (uint8_t *)&udev_fcfg;

    /* 3) USB Serial */
    for (mode = 0u; mode < 2u; mode++)
      {
        static os_usb_serial_instance ser_inst;
        static os_usb_serial_family_config_t ser_fcfg;
        static os_device_desc ser_desc;
        r4_drain_sync sync;
        r4_ser_drain_l *l;
        r2_delayed_post_ctx pctx;
        test_thread_t cb_th;
        test_thread_t td_th;
        test_thread_t rel_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_serial h = OS_USB_SERIAL_INVALID;
        os_result res;

        os_usb_serial_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&ser_inst, 0, sizeof(ser_inst));
        memset(&ser_fcfg, 0, sizeof(ser_fcfg));
        ser_fcfg.rx_ring_buf = g_rt_ser_rx_ring;
        ser_fcfg.rx_ring_bytes = (uint32_t)sizeof(g_rt_ser_rx_ring);
        ser_fcfg.rx_pkt_buf = g_rt_ser_rx_pkt;
        ser_fcfg.rx_pkt_bytes = (uint32_t)sizeof(g_rt_ser_rx_pkt);
        ser_fcfg.tx_buf = g_rt_ser_tx_buf;
        ser_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_ser_tx_buf);
        ser_fcfg.fs_mps = 64u;
        ser_fcfg.hs_mps = 64u;
        ser_fcfg.first_interface = 0u;
        ser_fcfg.interface_count = 2u;
        ser_fcfg.ep_int_in = 1u;
        ser_fcfg.ep_bulk_in = 2u;
        ser_fcfg.ep_bulk_out = 2u;

        memset(&ser_desc, 0, sizeof(ser_desc));
        ser_desc.name = "usb_ser_r4_l";
        ser_desc.family = OS_FAMILY_USB_SERIAL;
        ser_desc.state = OS_DEVICE_STATE_READY;
        ser_desc.parent = &udev_desc;
        ser_desc.runtime = (uint8_t *)&ser_inst;
        ser_desc.family_config = (uint8_t *)&ser_fcfg;

        memset(&sync, 0, sizeof(sync));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_serial_driver.probe(&ser_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_serial_open_device(&ser_desc, &h).code == OS_OK);

        l = (r4_ser_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_ser_drain_cb;
        l->magic = UINT32_C(0xD4A10003);
        l->sync = &sync;
        TEST_CHECK(os_usb_serial_set_listener(h, &l->base,
                                              OS_USB_SERIAL_EV_ALL).code ==
                   OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, rt_usb_fn_set_config_worker,
                                     &ser_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        TEST_CHECK(test_thread_start(&td_th,
                                     mode == 0u ? r4_ser_close_worker
                                                : r4_ser_reset_worker,
                                     &h));
        test_sleep_ms(3u);

        pctx.sem = &sync.release_cb_sem;
        pctx.delay_ms = 6u;
        TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

        res = os_usb_serial_set_listener(h, NULL, 0u);
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(rel_th));
        TEST_CHECK(test_thread_join(td_th));
        TEST_CHECK(test_thread_join(cb_th));
        os_usb_serial_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }

    /* 4) USB Bulk */
    for (mode = 0u; mode < 2u; mode++)
      {
        static os_usb_bulk_instance bulk_inst;
        static os_usb_bulk_family_config_t bulk_fcfg;
        static os_device_desc bulk_desc;
        r4_drain_sync sync;
        r4_bulk_drain_l *l;
        r2_delayed_post_ctx pctx;
        test_thread_t cb_th;
        test_thread_t td_th;
        test_thread_t rel_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_bulk h = OS_USB_BULK_INVALID;
        os_result res;

        os_usb_bulk_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&bulk_inst, 0, sizeof(bulk_inst));
        memset(&bulk_fcfg, 0, sizeof(bulk_fcfg));
        bulk_fcfg.rx_buf = g_rt_bulk_rx_buf;
        bulk_fcfg.rx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_rx_buf);
        bulk_fcfg.tx_buf = g_rt_bulk_tx_buf;
        bulk_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_tx_buf);
        bulk_fcfg.fs_mps = 64u;
        bulk_fcfg.hs_mps = 64u;
        bulk_fcfg.first_interface = 0u;
        bulk_fcfg.ep_bulk_in = 1u;
        bulk_fcfg.ep_bulk_out = 1u;

        memset(&bulk_desc, 0, sizeof(bulk_desc));
        bulk_desc.name = "usb_bulk_r4_l";
        bulk_desc.family = OS_FAMILY_USB_BULK;
        bulk_desc.state = OS_DEVICE_STATE_READY;
        bulk_desc.parent = &udev_desc;
        bulk_desc.runtime = (uint8_t *)&bulk_inst;
        bulk_desc.family_config = (uint8_t *)&bulk_fcfg;

        memset(&sync, 0, sizeof(sync));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_bulk_driver.probe(&bulk_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_bulk_open_device(&bulk_desc, &h).code == OS_OK);

        l = (r4_bulk_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_bulk_drain_cb;
        l->magic = UINT32_C(0xD4A10004);
        l->sync = &sync;
        TEST_CHECK(os_usb_bulk_set_listener(h, &l->base,
                                            OS_USB_BULK_EV_ALL).code == OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, rt_usb_fn_set_config_worker,
                                     &bulk_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        TEST_CHECK(test_thread_start(&td_th,
                                     mode == 0u ? r4_bulk_close_worker
                                                : r4_bulk_reset_worker,
                                     &h));
        test_sleep_ms(3u);

        pctx.sem = &sync.release_cb_sem;
        pctx.delay_ms = 6u;
        TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

        res = os_usb_bulk_set_listener(h, NULL, 0u);
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(rel_th));
        TEST_CHECK(test_thread_join(td_th));
        TEST_CHECK(test_thread_join(cb_th));
        os_usb_bulk_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }

    /* 5) USB Net */
    for (mode = 0u; mode < 2u; mode++)
      {
        static os_usb_net_instance net_inst;
        static os_usb_net_family_config_t net_fcfg;
        static os_device_desc net_desc;
        r4_drain_sync sync;
        r4_net_drain_l *l;
        r2_delayed_post_ctx pctx;
        test_thread_t cb_th;
        test_thread_t td_th;
        test_thread_t rel_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_net h = OS_USB_NET_INVALID;
        os_result res;

        os_usb_net_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&net_inst, 0, sizeof(net_inst));
        memset(&net_fcfg, 0, sizeof(net_fcfg));
        net_fcfg.netif_prefix = "usb";
        net_fcfg.mac.data = g_rt_net_mac;
        net_fcfg.mac.len = 6u;
        net_fcfg.ntb_rx_buf = g_rt_net_ntb_rx;
        net_fcfg.ntb_rx_bytes = (uint32_t)sizeof(g_rt_net_ntb_rx);
        net_fcfg.ntb_tx_buf = g_rt_net_ntb_tx;
        net_fcfg.ntb_tx_bytes = (uint32_t)sizeof(g_rt_net_ntb_tx);
        net_fcfg.notify_buf = g_rt_net_notify;
        net_fcfg.notify_buf_bytes = (uint32_t)sizeof(g_rt_net_notify);
        net_fcfg.ntb_in_max_bytes = 2048u;
        net_fcfg.ntb_out_max_bytes = 2048u;
        net_fcfg.fs_mps = 64u;
        net_fcfg.hs_mps = 64u;
        net_fcfg.first_interface = 0u;
        net_fcfg.interface_count = 2u;
        net_fcfg.ep_int_in = 1u;
        net_fcfg.ep_bulk_in = 2u;
        net_fcfg.ep_bulk_out = 2u;

        memset(&net_desc, 0, sizeof(net_desc));
        net_desc.name = "usb_net_r4_l";
        net_desc.family = OS_FAMILY_USB_NET;
        net_desc.state = OS_DEVICE_STATE_READY;
        net_desc.parent = &udev_desc;
        net_desc.runtime = (uint8_t *)&net_inst;
        net_desc.family_config = (uint8_t *)&net_fcfg;

        memset(&sync, 0, sizeof(sync));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_net_driver.probe(&net_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_net_open_device(&net_desc, &h).code == OS_OK);

        l = (r4_net_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_net_drain_cb;
        l->magic = UINT32_C(0xD4A10005);
        l->sync = &sync;
        TEST_CHECK(os_usb_net_set_listener(h, &l->base,
                                           OS_USB_NET_EV_ALL).code == OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, r4_usb_net_link_up_worker,
                                     &net_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        TEST_CHECK(test_thread_start(&td_th,
                                     mode == 0u ? r4_net_close_worker
                                                : r4_net_reset_worker,
                                     &h));
        test_sleep_ms(3u);

        pctx.sem = &sync.release_cb_sem;
        pctx.delay_ms = 6u;
        TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

        res = os_usb_net_set_listener(h, NULL, 0u);
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(rel_th));
        TEST_CHECK(test_thread_join(td_th));
        TEST_CHECK(test_thread_join(cb_th));
        os_usb_net_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }

    /* 6) USB MSC */
    for (mode = 0u; mode < 2u; mode++)
      {
        static os_usb_msc_instance msc_inst;
        static os_usb_msc_family_config_t msc_fcfg;
        static os_device_desc msc_desc;
        r4_drain_sync sync;
        r4_msc_drain_l *l;
        r2_delayed_post_ctx pctx;
        test_thread_t cb_th;
        test_thread_t td_th;
        test_thread_t rel_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_msc h = OS_USB_MSC_INVALID;
        os_result res;

        os_usb_msc_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&msc_inst, 0, sizeof(msc_inst));
        memset(&msc_fcfg, 0, sizeof(msc_fcfg));
        msc_fcfg.vendor_str = "TEST";
        msc_fcfg.product_str = "R4_MSC";
        msc_fcfg.revision_str = "1.0";
        msc_fcfg.io_buf = g_rt_msc_io_buf;
        msc_fcfg.io_buf_bytes = (uint32_t)sizeof(g_rt_msc_io_buf);
        msc_fcfg.cbw_csw_buf = g_rt_msc_cbw_buf;
        msc_fcfg.cbw_csw_bytes = (uint32_t)sizeof(g_rt_msc_cbw_buf);
        msc_fcfg.fs_mps = 64u;
        msc_fcfg.hs_mps = 64u;
        msc_fcfg.first_interface = 0u;
        msc_fcfg.ep_bulk_in = 1u;
        msc_fcfg.ep_bulk_out = 1u;

        memset(&msc_desc, 0, sizeof(msc_desc));
        msc_desc.name = "usb_msc_r4_l";
        msc_desc.family = OS_FAMILY_USB_MSC;
        msc_desc.state = OS_DEVICE_STATE_READY;
        msc_desc.parent = &udev_desc;
        msc_desc.runtime = (uint8_t *)&msc_inst;
        msc_desc.family_config = (uint8_t *)&msc_fcfg;

        memset(&sync, 0, sizeof(sync));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_msc_open_device(&msc_desc, &h).code == OS_OK);

        /* Configure first so on_reset emits OS_USB_MSC_EV_DISCONNECTED */
        TEST_CHECK(msc_inst.port.fn.ops->set_config(
                     &msc_inst.port.fn, true, OS_USB_SPEED_FULL).code == OS_OK);

        l = (r4_msc_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_msc_drain_cb;
        l->magic = UINT32_C(0xD4A10006);
        l->sync = &sync;
        TEST_CHECK(os_usb_msc_set_listener(h, &l->base,
                                           OS_USB_MSC_EV_ALL).code == OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, r4_usb_msc_disc_worker,
                                     &msc_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        TEST_CHECK(test_thread_start(&td_th,
                                     mode == 0u ? r4_msc_close_worker
                                                : r4_msc_reset_worker,
                                     &h));
        test_sleep_ms(3u);

        pctx.sem = &sync.release_cb_sem;
        pctx.delay_ms = 6u;
        TEST_CHECK(test_thread_start(&rel_th, r2_delayed_post_worker, &pctx));

        res = os_usb_msc_set_listener(h, NULL, 0u);
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(rel_th));
        TEST_CHECK(test_thread_join(td_th));
        TEST_CHECK(test_thread_join(cb_th));
        os_usb_msc_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }
  }

  return 0;
}

/* =========================================================================
 * Round-5 Regression Tests (R4-A1-F1 & R4-A1-F2)
 * ========================================================================= */

typedef struct r5_udc_dma_hw
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  spinlock_t         lock;
  volatile bool      stopped;
  volatile bool      reset_completed;
  volatile uint32_t  post_stop_hw_ops;
  volatile uint32_t  post_reset_hw_ops;
  volatile uint32_t  arm_setup_calls;
  volatile uint32_t  tx_dma_calls;
  volatile uint32_t  rx_dma_calls;
} r5_udc_dma_hw;

static void r5_udc_record_hw_op(r5_udc_dma_hw *m)
{
  if (__atomic_load_n(&m->stopped, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->post_stop_hw_ops, 1u, __ATOMIC_RELAXED);
    }
  if (__atomic_load_n(&m->reset_completed, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->post_reset_hw_ops, 1u, __ATOMIC_RELAXED);
    }
}

static os_result r5_udc_start(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  (void)setup_dma;
  __atomic_store_n(&m->stopped, false, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static void r5_udc_stop(os_usb_udc_backend *hw)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  __atomic_store_n(&m->stopped, true, __ATOMIC_RELEASE);
}

static os_result r5_udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  (void)addr;
  r5_udc_record_hw_op(m);
  return OS_RESULT_OK;
}

static os_result r5_udc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  (void)setup_dma;
  __atomic_fetch_add(&m->arm_setup_calls, 1u, __ATOMIC_RELAXED);
  r5_udc_record_hw_op(m);
  return OS_RESULT_OK;
}

static os_result r5_udc_ep_open(os_usb_udc_backend *hw,
                                uint8_t ep_addr,
                                os_usb_ep_type type,
                                uint16_t mps)
{
  (void)hw;
  (void)ep_addr;
  (void)type;
  (void)mps;
  return OS_RESULT_OK;
}

static void r5_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
}

static os_result r5_udc_ep_stall(os_usb_udc_backend *hw,
                                 uint8_t ep_addr,
                                 bool stall)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  (void)ep_addr;
  (void)stall;
  r5_udc_record_hw_op(m);
  return OS_RESULT_OK;
}

static bool r5_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
  return false;
}

static os_result r5_udc_ep_tx_dma(os_usb_udc_backend *hw,
                                  uint8_t ep_in,
                                  uintptr_t dma_addr,
                                  uint32_t len)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  (void)ep_in;
  (void)dma_addr;
  (void)len;
  __atomic_fetch_add(&m->tx_dma_calls, 1u, __ATOMIC_RELAXED);
  r5_udc_record_hw_op(m);
  return OS_RESULT_OK;
}

static os_result r5_udc_ep_rx_dma(os_usb_udc_backend *hw,
                                  uint8_t ep_out,
                                  uintptr_t dma_addr,
                                  uint32_t max_len)
{
  r5_udc_dma_hw *m = OS_CONTAINER_OF(hw, r5_udc_dma_hw, base);
  (void)ep_out;
  (void)dma_addr;
  (void)max_len;
  __atomic_fetch_add(&m->rx_dma_calls, 1u, __ATOMIC_RELAXED);
  r5_udc_record_hw_op(m);
  return OS_RESULT_OK;
}

static void r5_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  (void)hw;
  (void)ep_addr;
}

static const os_usb_udc_backend_ops g_r5_udc_dma_ops =
{
  .start         = r5_udc_start,
  .stop          = r5_udc_stop,
  .set_address   = r5_udc_set_address,
  .ep0_arm_setup = r5_udc_arm_setup,
  .ep_open       = r5_udc_ep_open,
  .ep_close      = r5_udc_ep_close,
  .ep_stall      = r5_udc_ep_stall,
  .ep_is_stalled = r5_udc_ep_is_stalled,
  .ep_tx_dma     = r5_udc_ep_tx_dma,
  .ep_rx_dma     = r5_udc_ep_rx_dma,
  .ep_abort      = r5_udc_ep_abort
};

typedef struct r5_usb_watcher
{
  os_usb_dev_listener base;
  uint32_t            magic;
  volatile uint32_t  *uaf_errors;
  volatile uint32_t  *ev_count;
} r5_usb_watcher;

static void r5_usb_watcher_cb(os_usb_dev_listener *self, uint32_t events)
{
  r5_usb_watcher *w = OS_CONTAINER_OF(self, r5_usb_watcher, base);
  (void)events;
  if (w->magic != UINT32_C(0x52355741))
    {
      __atomic_fetch_add(w->uaf_errors, 1u, __ATOMIC_RELAXED);
      return;
    }
  __atomic_fetch_add(w->ev_count, 1u, __ATOMIC_RELAXED);
}

typedef struct r5_usb_fn
{
  os_usb_function base;
  sem_t           entered_sem;
  sem_t           release_sem;
  volatile bool   hold_next;
  volatile bool   cb_exited;
} r5_usb_fn;

static void r5_usb_fn_maybe_hold(r5_usb_fn *f)
{
  if (__atomic_exchange_n(&f->hold_next, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->entered_sem);
      (void)nxsem_wait_uninterruptible(&f->release_sem);
      __atomic_store_n(&f->cb_exited, true, __ATOMIC_RELEASE);
    }
}

static os_result r5_usb_fn_set_config(os_usb_function *fn,
                                      bool active,
                                      os_usb_speed speed)
{
  r5_usb_fn *f = OS_CONTAINER_OF(fn, r5_usb_fn, base);
  (void)speed;
  if (active)
    {
      (void)rt_usb_ep_open(fn->parent, fn, 0x81u, OS_USB_EP_TYPE_BULK, 64u);
      (void)rt_usb_ep_open(fn->parent, fn, 0x01u, OS_USB_EP_TYPE_BULK, 64u);
    }
  r5_usb_fn_maybe_hold(f);
  return OS_RESULT_OK;
}

static void r5_usb_fn_on_reset(os_usb_function *fn)
{
  r5_usb_fn *f = OS_CONTAINER_OF(fn, r5_usb_fn, base);
  r5_usb_fn_maybe_hold(f);
}

static os_result r5_usb_fn_get_interface(os_usb_function *fn,
                                         uint8_t iface,
                                         uint8_t *out_alt)
{
  r5_usb_fn *f = OS_CONTAINER_OF(fn, r5_usb_fn, base);
  (void)iface;
  *out_alt = 0u;
  r5_usb_fn_maybe_hold(f);
  return OS_RESULT_OK;
}

static os_result r5_usb_fn_set_interface(os_usb_function *fn,
                                         uint8_t iface,
                                         uint8_t alt)
{
  r5_usb_fn *f = OS_CONTAINER_OF(fn, r5_usb_fn, base);
  (void)iface;
  (void)alt;
  r5_usb_fn_maybe_hold(f);
  return OS_RESULT_OK;
}

static os_result r5_usb_fn_class_setup(os_usb_function *fn,
                                       const os_usb_setup_packet *setup,
                                       uint8_t *buf,
                                       uint32_t cap,
                                       uint32_t *out_len)
{
  r5_usb_fn *f = OS_CONTAINER_OF(fn, r5_usb_fn, base);
  (void)setup;
  if (buf != NULL && cap > 0u)
    {
      buf[0] = 0x5Au;
      *out_len = 1u;
    }
  else
    {
      *out_len = 0u;
    }
  r5_usb_fn_maybe_hold(f);
  return OS_RESULT_OK;
}

static void r5_usb_fn_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  r5_usb_fn *f = OS_CONTAINER_OF(fn, r5_usb_fn, base);
  (void)ep_addr;
  r5_usb_fn_maybe_hold(f);
}

static void r5_usb_fn_ep_in_done(os_usb_function *fn,
                                 uint8_t ep_in,
                                 uint32_t ep_gen,
                                 uint32_t xferred,
                                 os_result status)
{
  (void)fn;
  (void)ep_in;
  (void)ep_gen;
  (void)xferred;
  (void)status;
}

static void r5_usb_fn_ep_out_done(os_usb_function *fn,
                                  uint8_t ep_out,
                                  uint32_t ep_gen,
                                  uint32_t xferred,
                                  os_result status)
{
  (void)fn;
  (void)ep_out;
  (void)ep_gen;
  (void)xferred;
  (void)status;
}

static const os_usb_function_ops g_r5_usb_fn_ops =
{
  .set_config       = r5_usb_fn_set_config,
  .on_reset         = r5_usb_fn_on_reset,
  .get_interface    = r5_usb_fn_get_interface,
  .set_interface    = r5_usb_fn_set_interface,
  .class_setup      = r5_usb_fn_class_setup,
  .on_ep_clear_halt = r5_usb_fn_ep_clear_halt,
  .on_ep_in_done    = r5_usb_fn_ep_in_done,
  .on_ep_out_done   = r5_usb_fn_ep_out_done
};

typedef struct r5_usb_upcall_ctx
{
  os_usb_dev_port *port;
  uint8_t         *setup_dma_buf;
  uint8_t          kind;
  uint8_t          setup_pkt[8];
  volatile bool   *stop;
  volatile bool    done;
} r5_usb_upcall_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_usb_single_upcall_worker(void *arg)
{
  r5_usb_upcall_ctx *ctx = (r5_usb_upcall_ctx *)arg;
  switch (ctx->kind)
    {
      case 0u:
        os_usb_udc_on_reset(ctx->port, OS_USB_SPEED_FULL);
        break;
      case 1u:
        os_usb_udc_on_disconnect(ctx->port);
        break;
      default:
        memcpy(ctx->setup_dma_buf, ctx->setup_pkt, 8u);
        os_usb_udc_on_setup_dma(ctx->port, ctx->port->setup_dma_addr);
        break;
    }
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_usb_storm_upcall_worker(void *arg)
{
  r5_usb_upcall_ctx *ctx = (r5_usb_upcall_ctx *)arg;
  static const uint8_t k_get_dev_desc[8] =
  {
    0x80u, OS_USB_REQ_GET_DESCRIPTOR, 0x00u, OS_USB_DESC_DEVICE,
    0x00u, 0x00u, 0x12u, 0x00u
  };
  uint32_t i = 0u;

  while (!__atomic_load_n(ctx->stop, __ATOMIC_ACQUIRE) && i < 1400u)
    {
      uint8_t op = (uint8_t)((ctx->kind + i) % 7u);
      switch (op)
        {
          case 0u:
            os_usb_udc_on_reset(ctx->port, OS_USB_SPEED_FULL);
            break;
          case 1u:
            memcpy(ctx->setup_dma_buf, k_get_dev_desc, 8u);
            os_usb_udc_on_setup_dma(ctx->port, ctx->port->setup_dma_addr);
            break;
          case 2u:
            os_usb_udc_on_ep_in_done(ctx->port, 0x80u, 18u);
            os_usb_udc_on_ep_in_done(ctx->port, 0x81u, 16u);
            break;
          case 3u:
            os_usb_udc_on_ep_out_done(ctx->port, 0x00u, 0u);
            os_usb_udc_on_ep_out_done(ctx->port, 0x01u, 16u);
            break;
          case 4u:
            os_usb_udc_on_suspend(ctx->port);
            break;
          case 5u:
            os_usb_udc_on_resume(ctx->port);
            break;
          default:
            os_usb_udc_on_disconnect(ctx->port);
            break;
        }
      i++;
    }

  return TEST_THREAD_RET_ZERO;
}

typedef struct r5_usb_reset_ctx
{
  r5_udc_dma_hw *hw;
  volatile bool  done;
} r5_usb_reset_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_usb_reset_worker(void *arg)
{
  r5_usb_reset_ctx *ctx = (r5_usb_reset_ctx *)arg;
  os_usb_dev_family_reset();
  __atomic_store_n(&ctx->hw->reset_completed, true, __ATOMIC_RELEASE);
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static int test_r5_usb_udc_isr_vs_family_reset(void)
{
  static _Alignas(64) uint8_t dma_pool[512];
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static r5_udc_dma_hw udc;
  os_memory_window win;
  os_memory_topology topo;
  uint8_t *setup_dma_buf = &dma_pool[0];
  uint8_t *ep0_buf = &dma_pool[128];
  uint8_t scenario;
  uint32_t iter;

  os_dma_reset();
  memset(&win, 0, sizeof(win));
  memset(&topo, 0, sizeof(topo));
  win.name = "USB_R5_DMA";
  win.cpu_base = (uintptr_t)dma_pool;
  win.dma_base = (uintptr_t)dma_pool;
  win.size = sizeof(dma_pool);
  win.master_mask = UINT64_C(1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_NONE;
  topo.windows = &win;
  topo.window_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = ep0_buf;
  udev_fcfg.ep0_buf_bytes = 256u;
  udev_fcfg.setup_dma_buf = setup_dma_buf;
  udev_fcfg.setup_dma_buf_bytes = 64u;
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.tx_master_id = 0u;
  udev_fcfg.dma.rx_master_id = 0u;
  udev_fcfg.dma.tx_align_bytes = 4u;
  udev_fcfg.dma.rx_align_bytes = 4u;
  udev_fcfg.max_endpoints = 8u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_r5";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  /* Part A: deterministic callback barriers across on_reset, on_disconnect,
   * SET_CONFIGURATION, GET_INTERFACE, SET_INTERFACE, CLEAR_FEATURE(HALT),
   * CLASS_SETUP(IN), CLASS_SETUP(OUT) racing with os_usb_dev_family_reset().
   */
  for (scenario = 0u; scenario < 8u; scenario++)
    {
      static const uint8_t k_set_cfg1[8] =
      {
        0x00u, OS_USB_REQ_SET_CONFIGURATION, 0x01u, 0x00u,
        0x00u, 0x00u, 0x00u, 0x00u
      };
      static const uint8_t k_get_iface[8] =
      {
        0x81u, OS_USB_REQ_GET_INTERFACE, 0x00u, 0x00u,
        0x00u, 0x00u, 0x01u, 0x00u
      };
      static const uint8_t k_set_iface[8] =
      {
        0x01u, OS_USB_REQ_SET_INTERFACE, 0x00u, 0x00u,
        0x00u, 0x00u, 0x00u, 0x00u
      };
      static const uint8_t k_clr_halt[8] =
      {
        0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
        0x81u, 0x00u, 0x00u, 0x00u
      };
      static const uint8_t k_cls_in[8] =
      {
        0xA1u, 0x01u, 0x00u, 0x00u,
        0x00u, 0x00u, 0x04u, 0x00u
      };
      static const uint8_t k_cls_out0[8] =
      {
        0x21u, 0x02u, 0x00u, 0x00u,
        0x00u, 0x00u, 0x00u, 0x00u
      };
      r5_usb_fn fn;
      r5_usb_watcher *watcher;
      volatile uint32_t uaf_errors = 0u;
      volatile uint32_t ev_count = 0u;
      os_usb_dev udev_h = OS_USB_DEV_INVALID;
      r5_usb_upcall_ctx uctx;
      r5_usb_reset_ctx rctx;
      test_thread_t up_th;
      test_thread_t rst_th;
      uint8_t ep;

      os_usb_dev_family_reset();
      memset(&udev_inst, 0, sizeof(udev_inst));
      memset(&udc, 0, sizeof(udc));
      memset(&fn, 0, sizeof(fn));
      memset(&uctx, 0, sizeof(uctx));
      memset(&rctx, 0, sizeof(rctx));

      spin_lock_init(&udc.lock);
      udc.base.ops = &g_r5_udc_dma_ops;
      udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
      TEST_CHECK(udc.port != NULL);

      fn.base.ops = &g_r5_usb_fn_ops;
      fn.base.first_interface = 0u;
      fn.base.interface_count = 1u;
      TEST_CHECK(nxsem_init(&fn.entered_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&fn.release_sem, 0, 0) == 0);
      TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);

      watcher = (r5_usb_watcher *)calloc(1u, sizeof(*watcher));
      TEST_CHECK(watcher != NULL);
      watcher->base.on_event = r5_usb_watcher_cb;
      watcher->magic = UINT32_C(0x52355741);
      watcher->uaf_errors = &uaf_errors;
      watcher->ev_count = &ev_count;
      TEST_CHECK(os_usb_dev_watch_device(&udev_desc, &watcher->base,
                                         OS_USB_DEV_EV_ALL, NULL).code == OS_OK);

      TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
      TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
      os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);

      /* Scenarios 3..7 require CONFIGURED state first */
      if (scenario >= 3u)
        {
          rt_usb_enter_address(udc.port, setup_dma_buf);
          memcpy(setup_dma_buf, k_set_cfg1, 8u);
          os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
          os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);
          TEST_CHECK(udc.port->state == OS_USB_STATE_CONFIGURED);
        }

      uctx.port = udc.port;
      uctx.setup_dma_buf = setup_dma_buf;
      if (scenario == 0u)
        {
          uctx.kind = 0u;
        }
      else if (scenario == 1u)
        {
          uctx.kind = 1u;
        }
      else
        {
          uctx.kind = 2u;
          if (scenario == 2u)
            {
              rt_usb_enter_address(udc.port, setup_dma_buf);
              memcpy(uctx.setup_pkt, k_set_cfg1, 8u);
            }
          else if (scenario == 3u)
            {
              memcpy(uctx.setup_pkt, k_get_iface, 8u);
            }
          else if (scenario == 4u)
            {
              memcpy(uctx.setup_pkt, k_set_iface, 8u);
            }
          else if (scenario == 5u)
            {
              memcpy(uctx.setup_pkt, k_clr_halt, 8u);
            }
          else if (scenario == 6u)
            {
              memcpy(uctx.setup_pkt, k_cls_in, 8u);
            }
          else
            {
              memcpy(uctx.setup_pkt, k_cls_out0, 8u);
            }
        }

      __atomic_store_n(&fn.hold_next, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_start(&up_th, r5_usb_single_upcall_worker, &uctx));
      TEST_CHECK(nxsem_wait_uninterruptible(&fn.entered_sem) == 0);

      rctx.hw = &udc;
      TEST_CHECK(test_thread_start(&rst_th, r5_usb_reset_worker, &rctx));
      test_sleep_ms(5u);

      /* family_reset MUST block while udc_isr_inflight/fn_cb_inflight > 0 */
      TEST_CHECK(!__atomic_load_n(&rctx.done, __ATOMIC_ACQUIRE));

      (void)nxsem_post(&fn.release_sem);
      TEST_CHECK(test_thread_join(rst_th));
      TEST_CHECK(__atomic_load_n(&fn.cb_exited, __ATOMIC_ACQUIRE));

      /* Free watcher immediately after family_reset(): any late dispatch traps */
      watcher->magic = 0u;
      free(watcher);

      TEST_CHECK(test_thread_join(up_th));
      TEST_CHECK(__atomic_load_n(&udc.post_stop_hw_ops, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.post_reset_hw_ops, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&uaf_errors, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
      TEST_CHECK(usb_dev_state_load_acq(udc.port) != OS_USB_STATE_CONFIGURED);
      TEST_CHECK(!udc.port->ep0_setup_armed);
      TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
      TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
      for (ep = 0u; ep < udev_fcfg.max_endpoints; ep++)
        {
          TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[ep].dma));
          TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[ep].dma));
        }

      (void)nxsem_destroy(&fn.entered_sem);
      (void)nxsem_destroy(&fn.release_sem);
    }

  /* Part B: UDC ISR stream cycling all 7 os_usb_udc_on_* upcalls concurrently
   * with os_usb_dev_family_reset() -> zero post-reset HW/DMA arm, zero DMA
   * leak, zero watcher UAF.
   */
  for (iter = 0u; iter < 28u; iter++)
    {
      r5_usb_fn fn;
      r5_usb_watcher *watcher;
      volatile uint32_t uaf_errors = 0u;
      volatile uint32_t ev_count = 0u;
      volatile bool stop_storm = false;
      os_usb_dev udev_h = OS_USB_DEV_INVALID;
      r5_usb_upcall_ctx sctx;
      test_thread_t sth;
      uint8_t ep;

      os_usb_dev_family_reset();
      memset(&udev_inst, 0, sizeof(udev_inst));
      memset(&udc, 0, sizeof(udc));
      memset(&fn, 0, sizeof(fn));
      memset(&sctx, 0, sizeof(sctx));

      spin_lock_init(&udc.lock);
      udc.base.ops = &g_r5_udc_dma_ops;
      udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
      TEST_CHECK(udc.port != NULL);

      fn.base.ops = &g_r5_usb_fn_ops;
      fn.base.first_interface = 0u;
      fn.base.interface_count = 1u;
      TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);

      watcher = (r5_usb_watcher *)calloc(1u, sizeof(*watcher));
      TEST_CHECK(watcher != NULL);
      watcher->base.on_event = r5_usb_watcher_cb;
      watcher->magic = UINT32_C(0x52355741);
      watcher->uaf_errors = &uaf_errors;
      watcher->ev_count = &ev_count;
      TEST_CHECK(os_usb_dev_watch_device(&udev_desc, &watcher->base,
                                         OS_USB_DEV_EV_ALL, NULL).code == OS_OK);

      TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
      TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
      os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);

      sctx.port = udc.port;
      sctx.setup_dma_buf = setup_dma_buf;
      sctx.kind = (uint8_t)(iter % 7u);
      sctx.stop = &stop_storm;
      TEST_CHECK(test_thread_start(&sth, r5_usb_storm_upcall_worker, &sctx));

      test_sleep_ms(1u);
      os_usb_dev_family_reset();
      __atomic_store_n(&udc.reset_completed, true, __ATOMIC_RELEASE);

      /* Free watcher immediately after family_reset() while ISR thread runs */
      watcher->magic = 0u;
      free(watcher);

      test_sleep_ms(1u);
      __atomic_store_n(&stop_storm, true, __ATOMIC_RELEASE);
      TEST_CHECK(test_thread_join(sth));

      TEST_CHECK(__atomic_load_n(&udc.post_stop_hw_ops, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.post_reset_hw_ops, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&uaf_errors, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
      TEST_CHECK(!udc.port->ep0_setup_armed);
      TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
      TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
      for (ep = 0u; ep < udev_fcfg.max_endpoints; ep++)
        {
          TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[ep].dma));
          TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[ep].dma));
        }
    }

  os_dma_reset();
  return 0;
}

typedef struct r5_reopen_worker_ctx
{
  uint32_t  handle_v;
  os_result close_res;
  os_result unreg_res;
} r5_reopen_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL r5_uart_close_res_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_uart h = { ctx->handle_v };
  ctx->close_res = os_uart_close(h, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_uart_unreg_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_uart h = { ctx->handle_v };
  ctx->unreg_res = os_uart_set_listener(h, NULL, 0u);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_ser_close_res_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_serial h = { ctx->handle_v };
  ctx->close_res = os_usb_serial_close(h, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_ser_unreg_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_serial h = { ctx->handle_v };
  ctx->unreg_res = os_usb_serial_set_listener(h, NULL, 0u);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_bulk_close_res_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_bulk h = { ctx->handle_v };
  ctx->close_res = os_usb_bulk_close(h, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_bulk_unreg_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_bulk h = { ctx->handle_v };
  ctx->unreg_res = os_usb_bulk_set_listener(h, NULL, 0u);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_net_close_res_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_net h = { ctx->handle_v };
  ctx->close_res = os_usb_net_close(h, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_net_unreg_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_net h = { ctx->handle_v };
  ctx->unreg_res = os_usb_net_set_listener(h, NULL, 0u);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_msc_close_res_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_msc h = { ctx->handle_v };
  ctx->close_res = os_usb_msc_close(h, OS_DEADLINE_MS(2000u));
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r5_msc_unreg_worker(void *arg)
{
  r5_reopen_worker_ctx *ctx = (r5_reopen_worker_ctx *)arg;
  os_usb_msc h = { ctx->handle_v };
  ctx->unreg_res = os_usb_msc_set_listener(h, NULL, 0u);
  return TEST_THREAD_RET_ZERO;
}

static int test_r5_set_listener_null_reopen_no_spurious_busy(void)
{
  uint32_t iter;

  /* 1) UART: set_listener(NULL) during close() -> immediate reopen == OS_OK */
  for (iter = 0u; iter < 5u; iter++)
    {
      static _Alignas(32) uint8_t rx_ring[128];
      static os_uart_dev udev;
      static os_uart_family_config_t fcfg;
      static os_device_desc dev;
      static rt_uart_hw hw;
      r4_drain_sync sync;
      r4_uart_drain_l *l;
      r5_reopen_worker_ctx wctx;
      test_thread_t cb_th;
      test_thread_t close_th;
      test_thread_t unreg_th;
      os_uart h = OS_UART_INVALID;
      os_uart h2 = OS_UART_INVALID;
      os_result reopen_res;

      os_uart_family_reset();
      memset(&udev, 0, sizeof(udev));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&dev, 0, sizeof(dev));
      memset(&hw, 0, sizeof(hw));
      memset(&sync, 0, sizeof(sync));
      memset(&wctx, 0, sizeof(wctx));

      fcfg.initial_line.baudrate = 115200u;
      fcfg.initial_line.data_bits = 8u;
      fcfg.initial_line.parity = OS_UART_PARITY_NONE;
      fcfg.initial_line.stop_half_bits = 2u;
      fcfg.rx_ring = rx_ring;
      fcfg.rx_ring_bytes = (uint32_t)sizeof(rx_ring);
      fcfg.rx_mode = OS_UART_RX_RAW;
      fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
      fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;

      dev.name = "uart_r5_reopen";
      dev.family = OS_FAMILY_UART;
      dev.state = OS_DEVICE_STATE_READY;
      dev.runtime = (uint8_t *)&udev;
      dev.family_config = (uint8_t *)&fcfg;

      hw.base.ops = &g_rt_uart_ops;
      TEST_CHECK(nxsem_init(&hw.tx_entered_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
      hw.port = (os_uart_register_device(&dev, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(hw.port != NULL);
      TEST_CHECK(os_uart_open_device(&dev, &h).code == OS_OK);

      l = (r4_uart_drain_l *)calloc(1u, sizeof(*l));
      TEST_CHECK(l != NULL);
      l->base.on_event = r4_uart_drain_cb;
      l->magic = UINT32_C(0xD4A10001);
      l->sync = &sync;
      TEST_CHECK(os_uart_set_listener(h, &l->base, OS_UART_EV_ERROR).code ==
                 OS_OK);

      TEST_CHECK(test_thread_start(&cb_th, rt_uart_cb_trigger_worker, hw.port));
      TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

      wctx.handle_v = h.v;
      TEST_CHECK(test_thread_start(&close_th, r5_uart_close_res_worker, &wctx));
      test_sleep_ms(3u);

      TEST_CHECK(test_thread_start(&unreg_th, r5_uart_unreg_worker, &wctx));
      test_sleep_ms(3u);

      (void)nxsem_post(&sync.release_cb_sem);
      TEST_CHECK(test_thread_join(close_th));
      TEST_CHECK(wctx.close_res.code == OS_OK);

      reopen_res = os_uart_open_device(&dev, &h2);
      TEST_CHECK(reopen_res.code == OS_OK);

      TEST_CHECK(test_thread_join(unreg_th));
      TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
      TEST_CHECK(wctx.unreg_res.code != OS_OK);
      free(l);

      TEST_CHECK(test_thread_join(cb_th));
      TEST_CHECK(os_uart_close(h2, OS_DEADLINE_MS(2000u)).code == OS_OK);
      os_uart_family_reset();
      (void)nxsem_destroy(&sync.in_cb_sem);
      (void)nxsem_destroy(&sync.release_cb_sem);
      (void)nxsem_destroy(&hw.tx_entered_sem);
    }

  /* 2..5) USB Serial / Bulk / Net / MSC */
  {
    static os_usb_dev_instance udev_inst;
    static os_usb_dev_family_config_t udev_fcfg;
    static os_device_desc udev_desc;
    static rt_udc_hw udc;

    memset(&udev_fcfg, 0, sizeof(udev_fcfg));
    udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
    udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
    udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
    udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
    udev_fcfg.string_table.data = g_rt_usb_str_tbl;
    udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
    udev_fcfg.ep0_buf = g_rt_usb_ep0_buf;
    udev_fcfg.ep0_buf_bytes = (uint32_t)sizeof(g_rt_usb_ep0_buf);
    udev_fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    udev_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
    udev_fcfg.max_endpoints = 8u;

    memset(&udev_desc, 0, sizeof(udev_desc));
    udev_desc.name = "usb_dev_r5_reopen";
    udev_desc.family = OS_FAMILY_USB_DEV;
    udev_desc.state = OS_DEVICE_STATE_READY;
    udev_desc.runtime = (uint8_t *)&udev_inst;
    udev_desc.family_config = (uint8_t *)&udev_fcfg;

    /* 2) USB Serial */
    for (iter = 0u; iter < 5u; iter++)
      {
        static os_usb_serial_instance ser_inst;
        static os_usb_serial_family_config_t ser_fcfg;
        static os_device_desc ser_desc;
        r4_drain_sync sync;
        r4_ser_drain_l *l;
        r5_reopen_worker_ctx wctx;
        test_thread_t cb_th;
        test_thread_t close_th;
        test_thread_t unreg_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_serial h = OS_USB_SERIAL_INVALID;
        os_usb_serial h2 = OS_USB_SERIAL_INVALID;
        os_result reopen_res;

        os_usb_serial_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&ser_inst, 0, sizeof(ser_inst));
        memset(&ser_fcfg, 0, sizeof(ser_fcfg));
        ser_fcfg.rx_ring_buf = g_rt_ser_rx_ring;
        ser_fcfg.rx_ring_bytes = (uint32_t)sizeof(g_rt_ser_rx_ring);
        ser_fcfg.rx_pkt_buf = g_rt_ser_rx_pkt;
        ser_fcfg.rx_pkt_bytes = (uint32_t)sizeof(g_rt_ser_rx_pkt);
        ser_fcfg.tx_buf = g_rt_ser_tx_buf;
        ser_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_ser_tx_buf);
        ser_fcfg.fs_mps = 64u;
        ser_fcfg.hs_mps = 64u;
        ser_fcfg.first_interface = 0u;
        ser_fcfg.interface_count = 2u;
        ser_fcfg.ep_int_in = 1u;
        ser_fcfg.ep_bulk_in = 2u;
        ser_fcfg.ep_bulk_out = 2u;

        memset(&ser_desc, 0, sizeof(ser_desc));
        ser_desc.name = "usb_ser_r5_reopen";
        ser_desc.family = OS_FAMILY_USB_SERIAL;
        ser_desc.state = OS_DEVICE_STATE_READY;
        ser_desc.parent = &udev_desc;
        ser_desc.runtime = (uint8_t *)&ser_inst;
        ser_desc.family_config = (uint8_t *)&ser_fcfg;

        memset(&sync, 0, sizeof(sync));
        memset(&wctx, 0, sizeof(wctx));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_serial_driver.probe(&ser_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_serial_open_device(&ser_desc, &h).code == OS_OK);

        l = (r4_ser_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_ser_drain_cb;
        l->magic = UINT32_C(0xD4A10003);
        l->sync = &sync;
        TEST_CHECK(os_usb_serial_set_listener(h, &l->base,
                                              OS_USB_SERIAL_EV_ALL).code ==
                   OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, rt_usb_fn_set_config_worker,
                                     &ser_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        wctx.handle_v = h.v;
        TEST_CHECK(test_thread_start(&close_th, r5_ser_close_res_worker, &wctx));
        test_sleep_ms(3u);

        TEST_CHECK(test_thread_start(&unreg_th, r5_ser_unreg_worker, &wctx));
        test_sleep_ms(3u);

        (void)nxsem_post(&sync.release_cb_sem);
        TEST_CHECK(test_thread_join(close_th));
        TEST_CHECK(wctx.close_res.code == OS_OK);

        reopen_res = os_usb_serial_open_device(&ser_desc, &h2);
        TEST_CHECK(reopen_res.code == OS_OK);

        TEST_CHECK(test_thread_join(unreg_th));
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(wctx.unreg_res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(cb_th));
        TEST_CHECK(os_usb_serial_close(h2, OS_DEADLINE_MS(2000u)).code == OS_OK);
        os_usb_serial_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }

    /* 3) USB Bulk */
    for (iter = 0u; iter < 5u; iter++)
      {
        static os_usb_bulk_instance bulk_inst;
        static os_usb_bulk_family_config_t bulk_fcfg;
        static os_device_desc bulk_desc;
        r4_drain_sync sync;
        r4_bulk_drain_l *l;
        r5_reopen_worker_ctx wctx;
        test_thread_t cb_th;
        test_thread_t close_th;
        test_thread_t unreg_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_bulk h = OS_USB_BULK_INVALID;
        os_usb_bulk h2 = OS_USB_BULK_INVALID;
        os_result reopen_res;

        os_usb_bulk_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&bulk_inst, 0, sizeof(bulk_inst));
        memset(&bulk_fcfg, 0, sizeof(bulk_fcfg));
        bulk_fcfg.rx_buf = g_rt_bulk_rx_buf;
        bulk_fcfg.rx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_rx_buf);
        bulk_fcfg.tx_buf = g_rt_bulk_tx_buf;
        bulk_fcfg.tx_buf_bytes = (uint32_t)sizeof(g_rt_bulk_tx_buf);
        bulk_fcfg.fs_mps = 64u;
        bulk_fcfg.hs_mps = 64u;
        bulk_fcfg.first_interface = 0u;
        bulk_fcfg.ep_bulk_in = 1u;
        bulk_fcfg.ep_bulk_out = 1u;

        memset(&bulk_desc, 0, sizeof(bulk_desc));
        bulk_desc.name = "usb_bulk_r5_reopen";
        bulk_desc.family = OS_FAMILY_USB_BULK;
        bulk_desc.state = OS_DEVICE_STATE_READY;
        bulk_desc.parent = &udev_desc;
        bulk_desc.runtime = (uint8_t *)&bulk_inst;
        bulk_desc.family_config = (uint8_t *)&bulk_fcfg;

        memset(&sync, 0, sizeof(sync));
        memset(&wctx, 0, sizeof(wctx));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_bulk_driver.probe(&bulk_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_bulk_open_device(&bulk_desc, &h).code == OS_OK);

        l = (r4_bulk_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_bulk_drain_cb;
        l->magic = UINT32_C(0xD4A10004);
        l->sync = &sync;
        TEST_CHECK(os_usb_bulk_set_listener(h, &l->base,
                                            OS_USB_BULK_EV_ALL).code == OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, rt_usb_fn_set_config_worker,
                                     &bulk_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        wctx.handle_v = h.v;
        TEST_CHECK(test_thread_start(&close_th, r5_bulk_close_res_worker, &wctx));
        test_sleep_ms(3u);

        TEST_CHECK(test_thread_start(&unreg_th, r5_bulk_unreg_worker, &wctx));
        test_sleep_ms(3u);

        (void)nxsem_post(&sync.release_cb_sem);
        TEST_CHECK(test_thread_join(close_th));
        TEST_CHECK(wctx.close_res.code == OS_OK);

        reopen_res = os_usb_bulk_open_device(&bulk_desc, &h2);
        TEST_CHECK(reopen_res.code == OS_OK);

        TEST_CHECK(test_thread_join(unreg_th));
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(wctx.unreg_res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(cb_th));
        TEST_CHECK(os_usb_bulk_close(h2, OS_DEADLINE_MS(2000u)).code == OS_OK);
        os_usb_bulk_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }

    /* 4) USB Net */
    for (iter = 0u; iter < 5u; iter++)
      {
        static os_usb_net_instance net_inst;
        static os_usb_net_family_config_t net_fcfg;
        static os_device_desc net_desc;
        r4_drain_sync sync;
        r4_net_drain_l *l;
        r5_reopen_worker_ctx wctx;
        test_thread_t cb_th;
        test_thread_t close_th;
        test_thread_t unreg_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_net h = OS_USB_NET_INVALID;
        os_usb_net h2 = OS_USB_NET_INVALID;
        os_result reopen_res;

        os_usb_net_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&net_inst, 0, sizeof(net_inst));
        memset(&net_fcfg, 0, sizeof(net_fcfg));
        net_fcfg.netif_prefix = "usb";
        net_fcfg.mac.data = g_rt_net_mac;
        net_fcfg.mac.len = 6u;
        net_fcfg.ntb_rx_buf = g_rt_net_ntb_rx;
        net_fcfg.ntb_rx_bytes = (uint32_t)sizeof(g_rt_net_ntb_rx);
        net_fcfg.ntb_tx_buf = g_rt_net_ntb_tx;
        net_fcfg.ntb_tx_bytes = (uint32_t)sizeof(g_rt_net_ntb_tx);
        net_fcfg.notify_buf = g_rt_net_notify;
        net_fcfg.notify_buf_bytes = (uint32_t)sizeof(g_rt_net_notify);
        net_fcfg.ntb_in_max_bytes = 2048u;
        net_fcfg.ntb_out_max_bytes = 2048u;
        net_fcfg.fs_mps = 64u;
        net_fcfg.hs_mps = 64u;
        net_fcfg.first_interface = 0u;
        net_fcfg.interface_count = 2u;
        net_fcfg.ep_int_in = 1u;
        net_fcfg.ep_bulk_in = 2u;
        net_fcfg.ep_bulk_out = 2u;

        memset(&net_desc, 0, sizeof(net_desc));
        net_desc.name = "usb_net_r5_reopen";
        net_desc.family = OS_FAMILY_USB_NET;
        net_desc.state = OS_DEVICE_STATE_READY;
        net_desc.parent = &udev_desc;
        net_desc.runtime = (uint8_t *)&net_inst;
        net_desc.family_config = (uint8_t *)&net_fcfg;

        memset(&sync, 0, sizeof(sync));
        memset(&wctx, 0, sizeof(wctx));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_net_driver.probe(&net_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_net_open_device(&net_desc, &h).code == OS_OK);

        l = (r4_net_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_net_drain_cb;
        l->magic = UINT32_C(0xD4A10005);
        l->sync = &sync;
        TEST_CHECK(os_usb_net_set_listener(h, &l->base,
                                           OS_USB_NET_EV_ALL).code == OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, r4_usb_net_link_up_worker,
                                     &net_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        wctx.handle_v = h.v;
        TEST_CHECK(test_thread_start(&close_th, r5_net_close_res_worker, &wctx));
        test_sleep_ms(3u);

        TEST_CHECK(test_thread_start(&unreg_th, r5_net_unreg_worker, &wctx));
        test_sleep_ms(3u);

        (void)nxsem_post(&sync.release_cb_sem);
        TEST_CHECK(test_thread_join(close_th));
        TEST_CHECK(wctx.close_res.code == OS_OK);

        reopen_res = os_usb_net_open_device(&net_desc, &h2);
        TEST_CHECK(reopen_res.code == OS_OK);

        TEST_CHECK(test_thread_join(unreg_th));
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(wctx.unreg_res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(cb_th));
        TEST_CHECK(os_usb_net_close(h2, OS_DEADLINE_MS(2000u)).code == OS_OK);
        os_usb_net_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }

    /* 5) USB MSC */
    for (iter = 0u; iter < 5u; iter++)
      {
        static os_usb_msc_instance msc_inst;
        static os_usb_msc_family_config_t msc_fcfg;
        static os_device_desc msc_desc;
        r4_drain_sync sync;
        r4_msc_drain_l *l;
        r5_reopen_worker_ctx wctx;
        test_thread_t cb_th;
        test_thread_t close_th;
        test_thread_t unreg_th;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        os_usb_msc h = OS_USB_MSC_INVALID;
        os_usb_msc h2 = OS_USB_MSC_INVALID;
        os_result reopen_res;

        os_usb_msc_family_reset();
        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc, 0, sizeof(udc));
        udc.base.ops = &g_rt_udc_ops;
        udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
        TEST_CHECK(udc.port != NULL);

        memset(&msc_inst, 0, sizeof(msc_inst));
        memset(&msc_fcfg, 0, sizeof(msc_fcfg));
        msc_fcfg.vendor_str = "TEST";
        msc_fcfg.product_str = "R5_MSC";
        msc_fcfg.revision_str = "1.0";
        msc_fcfg.io_buf = g_rt_msc_io_buf;
        msc_fcfg.io_buf_bytes = (uint32_t)sizeof(g_rt_msc_io_buf);
        msc_fcfg.cbw_csw_buf = g_rt_msc_cbw_buf;
        msc_fcfg.cbw_csw_bytes = (uint32_t)sizeof(g_rt_msc_cbw_buf);
        msc_fcfg.fs_mps = 64u;
        msc_fcfg.hs_mps = 64u;
        msc_fcfg.first_interface = 0u;
        msc_fcfg.ep_bulk_in = 1u;
        msc_fcfg.ep_bulk_out = 1u;

        memset(&msc_desc, 0, sizeof(msc_desc));
        msc_desc.name = "usb_msc_r5_reopen";
        msc_desc.family = OS_FAMILY_USB_MSC;
        msc_desc.state = OS_DEVICE_STATE_READY;
        msc_desc.parent = &udev_desc;
        msc_desc.runtime = (uint8_t *)&msc_inst;
        msc_desc.family_config = (uint8_t *)&msc_fcfg;

        memset(&sync, 0, sizeof(sync));
        memset(&wctx, 0, sizeof(wctx));
        TEST_CHECK(nxsem_init(&sync.in_cb_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&sync.release_cb_sem, 0, 0) == 0);
        TEST_CHECK(os_usb_msc_driver.probe(&msc_desc, NULL).code == OS_OK);
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_msc_open_device(&msc_desc, &h).code == OS_OK);

        TEST_CHECK(msc_inst.port.fn.ops->set_config(
                     &msc_inst.port.fn, true, OS_USB_SPEED_FULL).code == OS_OK);

        l = (r4_msc_drain_l *)calloc(1u, sizeof(*l));
        TEST_CHECK(l != NULL);
        l->base.on_event = r4_msc_drain_cb;
        l->magic = UINT32_C(0xD4A10006);
        l->sync = &sync;
        TEST_CHECK(os_usb_msc_set_listener(h, &l->base,
                                           OS_USB_MSC_EV_ALL).code == OS_OK);

        TEST_CHECK(test_thread_start(&cb_th, r4_usb_msc_disc_worker,
                                     &msc_inst.port.fn));
        TEST_CHECK(nxsem_wait_uninterruptible(&sync.in_cb_sem) == 0);

        wctx.handle_v = h.v;
        TEST_CHECK(test_thread_start(&close_th, r5_msc_close_res_worker, &wctx));
        test_sleep_ms(3u);

        TEST_CHECK(test_thread_start(&unreg_th, r5_msc_unreg_worker, &wctx));
        test_sleep_ms(3u);

        (void)nxsem_post(&sync.release_cb_sem);
        TEST_CHECK(test_thread_join(close_th));
        TEST_CHECK(wctx.close_res.code == OS_OK);

        reopen_res = os_usb_msc_open_device(&msc_desc, &h2);
        TEST_CHECK(reopen_res.code == OS_OK);

        TEST_CHECK(test_thread_join(unreg_th));
        TEST_CHECK(__atomic_load_n(&sync.cb_done, __ATOMIC_ACQUIRE));
        TEST_CHECK(wctx.unreg_res.code != OS_OK);
        free(l);

        TEST_CHECK(test_thread_join(cb_th));
        TEST_CHECK(os_usb_msc_close(h2, OS_DEADLINE_MS(2000u)).code == OS_OK);
        os_usb_msc_family_reset();
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
        os_usb_dev_family_reset();
        (void)nxsem_destroy(&sync.in_cb_sem);
        (void)nxsem_destroy(&sync.release_cb_sem);
      }
  }

  return 0;
}

/* =========================================================================
 * Round-6 Regression Test (R5-A1-P1-1 & R5-A1-P1-2)
 * ========================================================================= */

static bool r6_spinlock_is_held(spinlock_t *lock)
{
#ifdef _WIN32
  if (TryAcquireSRWLockExclusive((PSRWLOCK)(uintptr_t)&lock->opaque) != 0)
    {
      ReleaseSRWLockExclusive((PSRWLOCK)(uintptr_t)&lock->opaque);
      return false;
    }
  return true;
#else
  (void)lock;
  return true;
#endif
}

typedef struct r6_udc_dma_hw
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  volatile bool      stopped;
  volatile bool      in_stop;
  volatile bool      set_config_exited;
  volatile bool      in_on_reset;
  volatile bool      disconnect_finished;
  bool               check_lock_held;
  bool               fail_start;
  bool               fail_arm_setup;
  volatile bool      hold_in_start;
  volatile bool      hold_in_stop;
  bool               start_saw_soft_connected;
  bool               start_saw_connecting;
  sem_t              start_entered_sem;
  sem_t              start_release_sem;
  sem_t              stop_entered_sem;
  sem_t              stop_release_sem;
  volatile uint32_t  start_calls;
  volatile uint32_t  stop_calls;
  volatile uint32_t  stop_before_set_config_exit;
  volatile uint32_t  concurrent_stop_hw_ops;
  volatile uint32_t  post_stop_active_hw_ops;
  volatile uint32_t  on_reset_hw_ops;
  volatile uint32_t  post_disconnect_hw_ops;
  volatile uint32_t  unlocked_hw_ops;
  volatile uint32_t  arm_setup_calls;
  volatile uint32_t  ep_open_calls;
  volatile uint32_t  ep_close_calls;
  volatile uint32_t  ep_stall_calls;
  volatile uint32_t  ep_is_stalled_calls;
  volatile uint32_t  ep_abort_calls;
  volatile uint32_t  ep_abort_ep0_out_calls;
  volatile uint32_t  ep_stall_closed_ep_calls;
  volatile uint32_t  ep_is_stalled_closed_ep_calls;
  uint32_t           ep_abort_at_stop_entry;
  uint32_t           ep_close_at_stop_entry;
  bool               setup_dma_active_at_stop_entry;
  bool               ep1_in_dma_active_at_stop_entry;
  bool               ep1_out_dma_active_at_stop_entry;
} r6_udc_dma_hw;

static void r6_udc_note_hw_op(r6_udc_dma_hw *m, bool active_op)
{
  if (__atomic_load_n(&m->in_stop, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->concurrent_stop_hw_ops, 1u, __ATOMIC_RELAXED);
    }
  if (active_op && __atomic_load_n(&m->stopped, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->post_stop_active_hw_ops, 1u, __ATOMIC_RELAXED);
    }
  if (__atomic_load_n(&m->in_on_reset, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->on_reset_hw_ops, 1u, __ATOMIC_RELAXED);
    }
  if (__atomic_load_n(&m->disconnect_finished, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->post_disconnect_hw_ops, 1u, __ATOMIC_RELAXED);
    }
}

static void r6_udc_check_locked(r6_udc_dma_hw *m)
{
  if (m->check_lock_held && m->port != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(m->port);
      if (!r6_spinlock_is_held(&priv->lock))
        {
          __atomic_fetch_add(&m->unlocked_hw_ops, 1u, __ATOMIC_RELAXED);
        }
    }
}

static os_result r6_udc_start(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)setup_dma;
  __atomic_fetch_add(&m->start_calls, 1u, __ATOMIC_RELAXED);
  if (m->port != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(m->port);
      irqstate_t flags = spin_lock_irqsave(&priv->lock);
      os_usb_dev_phase ph = usb_dev_phase_load_rlx(m->port);
      m->start_saw_soft_connected = (ph == OS_USB_DEV_PHASE_CONNECTED);
      m->start_saw_connecting = (ph == OS_USB_DEV_PHASE_STARTING);
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  if (__atomic_exchange_n(&m->hold_in_start, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&m->start_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->start_release_sem);
    }
  if (m->fail_start)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  __atomic_store_n(&m->stopped, false, __ATOMIC_RELEASE);
  __atomic_store_n(&m->disconnect_finished, false, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static void r6_udc_stop(os_usb_udc_backend *hw)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  __atomic_store_n(&m->in_stop, true, __ATOMIC_RELEASE);
  __atomic_fetch_add(&m->stop_calls, 1u, __ATOMIC_RELAXED);
  m->ep_abort_at_stop_entry =
    __atomic_load_n(&m->ep_abort_calls, __ATOMIC_ACQUIRE);
  m->ep_close_at_stop_entry =
    __atomic_load_n(&m->ep_close_calls, __ATOMIC_ACQUIRE);
  if (m->port != NULL)
    {
      m->setup_dma_active_at_stop_entry =
        os_dma_mapping_is_active(&m->port->setup_dma_map) &&
        os_dma_mapping_is_active(&m->port->ep0_dma_map);
      m->ep1_in_dma_active_at_stop_entry =
        os_dma_mapping_is_active(&m->port->ep_in[1].dma);
      m->ep1_out_dma_active_at_stop_entry =
        os_dma_mapping_is_active(&m->port->ep_out[1].dma);
    }
  if (!__atomic_load_n(&m->set_config_exited, __ATOMIC_ACQUIRE))
    {
      __atomic_fetch_add(&m->stop_before_set_config_exit, 1u, __ATOMIC_RELAXED);
    }
  __atomic_store_n(&m->stopped, true, __ATOMIC_RELEASE);
  if (__atomic_exchange_n(&m->hold_in_stop, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&m->stop_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->stop_release_sem);
    }
  __atomic_store_n(&m->in_stop, false, __ATOMIC_RELEASE);
}

static os_result r6_udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)addr;
  r6_udc_note_hw_op(m, true);
  return OS_RESULT_OK;
}

static os_result r6_udc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)setup_dma;
  r6_udc_check_locked(m);
  __atomic_fetch_add(&m->arm_setup_calls, 1u, __ATOMIC_RELAXED);
  r6_udc_note_hw_op(m, true);
  if (m->fail_arm_setup)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result r6_udc_ep_open(os_usb_udc_backend *hw,
                                uint8_t ep_addr,
                                os_usb_ep_type type,
                                uint16_t mps)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)ep_addr;
  (void)type;
  (void)mps;
  r6_udc_check_locked(m);
  __atomic_fetch_add(&m->ep_open_calls, 1u, __ATOMIC_RELAXED);
  r6_udc_note_hw_op(m, true);
  return OS_RESULT_OK;
}

static void r6_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)ep_addr;
  r6_udc_check_locked(m);
  __atomic_fetch_add(&m->ep_close_calls, 1u, __ATOMIC_RELAXED);
  r6_udc_note_hw_op(m, true);
}

static os_result r6_udc_ep_stall(os_usb_udc_backend *hw,
                                 uint8_t ep_addr,
                                 bool stall)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)stall;
  r6_udc_check_locked(m);
  __atomic_fetch_add(&m->ep_stall_calls, 1u, __ATOMIC_RELAXED);
  if (os_usb_ep_num(ep_addr) == 2u)
    {
      __atomic_fetch_add(&m->ep_stall_closed_ep_calls, 1u, __ATOMIC_RELAXED);
    }
  r6_udc_note_hw_op(m, true);
  return OS_RESULT_OK;
}

static bool r6_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  r6_udc_check_locked(m);
  __atomic_fetch_add(&m->ep_is_stalled_calls, 1u, __ATOMIC_RELAXED);
  if (os_usb_ep_num(ep_addr) == 2u)
    {
      __atomic_fetch_add(&m->ep_is_stalled_closed_ep_calls, 1u,
                         __ATOMIC_RELAXED);
    }
  r6_udc_note_hw_op(m, true);
  return false;
}

static os_result r6_udc_ep_tx_dma(os_usb_udc_backend *hw,
                                  uint8_t ep_in,
                                  uintptr_t dma_addr,
                                  uint32_t len)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)ep_in;
  (void)dma_addr;
  (void)len;
  r6_udc_check_locked(m);
  r6_udc_note_hw_op(m, true);
  return OS_RESULT_OK;
}

static os_result r6_udc_ep_rx_dma(os_usb_udc_backend *hw,
                                  uint8_t ep_out,
                                  uintptr_t dma_addr,
                                  uint32_t max_len)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  (void)ep_out;
  (void)dma_addr;
  (void)max_len;
  r6_udc_check_locked(m);
  r6_udc_note_hw_op(m, true);
  return OS_RESULT_OK;
}

static void r6_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r6_udc_dma_hw *m = OS_CONTAINER_OF(hw, r6_udc_dma_hw, base);
  r6_udc_check_locked(m);
  __atomic_fetch_add(&m->ep_abort_calls, 1u, __ATOMIC_RELAXED);
  if (ep_addr == os_usb_ep_addr_out(0u))
    {
      __atomic_fetch_add(&m->ep_abort_ep0_out_calls, 1u, __ATOMIC_RELAXED);
    }
  r6_udc_note_hw_op(m, true);
}

static const os_usb_udc_backend_ops g_r6_udc_dma_ops =
{
  .start         = r6_udc_start,
  .stop          = r6_udc_stop,
  .set_address   = r6_udc_set_address,
  .ep0_arm_setup = r6_udc_arm_setup,
  .ep_open       = r6_udc_ep_open,
  .ep_close      = r6_udc_ep_close,
  .ep_stall      = r6_udc_ep_stall,
  .ep_is_stalled = r6_udc_ep_is_stalled,
  .ep_tx_dma     = r6_udc_ep_tx_dma,
  .ep_rx_dma     = r6_udc_ep_rx_dma,
  .ep_abort      = r6_udc_ep_abort
};

typedef struct r6_usb_fn
{
  os_usb_function base;
  r6_udc_dma_hw  *hw;
  uint8_t        *tx_dma_buf;
  uint8_t        *rx_dma_buf;
  sem_t           entered_sem;
  sem_t           release_sem;
  sem_t           bind_entered_sem;
  sem_t           bind_release_sem;
  sem_t           cb_entered_sem;
  sem_t           cb_release_sem;
  volatile bool   hold_next;
  volatile bool   hold_bind;
  volatile bool   hold_ep_in_done;
  bool            fail_bind;
  bool            rollback_on_late_fail;
  os_result       ep_in_open_res;
  os_result       ep_in_tx_res;
  os_result       ep_out_open_res;
  os_result       on_reset_tx_res;
  os_result       on_reset_rx_res;
  os_result       on_reset_open_res;
  uint32_t        stop_seen_inside_cb;
  volatile uint32_t on_reset_calls;
  volatile uint32_t ep_in_done_calls;
  volatile uint32_t ep_out_done_calls;
  volatile uint32_t class_setup_calls;
} r6_usb_fn;

static os_result r6_usb_fn_bind(os_usb_function *fn, os_usb_dev_port *parent)
{
  r6_usb_fn *f = OS_CONTAINER_OF(fn, r6_usb_fn, base);
  (void)parent;
  if (__atomic_exchange_n(&f->hold_bind, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->bind_entered_sem);
      (void)nxsem_wait_uninterruptible(&f->bind_release_sem);
    }
  if (f->fail_bind)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result r6_usb_fn_class_setup(os_usb_function *fn,
                                       const os_usb_setup_packet *setup,
                                       uint8_t *data,
                                       uint32_t data_len,
                                       uint32_t *out_len)
{
  r6_usb_fn *f = OS_CONTAINER_OF(fn, r6_usb_fn, base);
  (void)setup;
  (void)data;
  (void)data_len;
  __atomic_fetch_add(&f->class_setup_calls, 1u, __ATOMIC_RELAXED);
  if (out_len != NULL)
    {
      *out_len = 0u;
    }
  return OS_RESULT_OK;
}

static void r6_usb_fn_on_ep_in_done(os_usb_function *fn,
                                    uint8_t ep_in,
                                    uint32_t ep_gen,
                                    uint32_t xferred,
                                    os_result status)
{
  r6_usb_fn *f = OS_CONTAINER_OF(fn, r6_usb_fn, base);
  (void)ep_in;
  (void)ep_gen;
  (void)xferred;
  (void)status;
  __atomic_fetch_add(&f->ep_in_done_calls, 1u, __ATOMIC_RELAXED);
  if (__atomic_exchange_n(&f->hold_ep_in_done, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->cb_entered_sem);
      (void)nxsem_wait_uninterruptible(&f->cb_release_sem);
    }
}

static void r6_usb_fn_on_ep_out_done(os_usb_function *fn,
                                     uint8_t ep_out,
                                     uint32_t ep_gen,
                                     uint32_t xferred,
                                     os_result status)
{
  r6_usb_fn *f = OS_CONTAINER_OF(fn, r6_usb_fn, base);
  (void)ep_out;
  (void)ep_gen;
  (void)xferred;
  (void)status;
  __atomic_fetch_add(&f->ep_out_done_calls, 1u, __ATOMIC_RELAXED);
}

static os_result r6_usb_fn_set_config(os_usb_function *fn,
                                      bool active,
                                      os_usb_speed speed)
{
  r6_usb_fn *f = OS_CONTAINER_OF(fn, r6_usb_fn, base);
  (void)speed;

  if (!active)
    {
      return OS_RESULT_OK;
    }

  f->ep_in_open_res = rt_usb_ep_open(fn->parent, fn, 0x81u,
                                         OS_USB_EP_TYPE_BULK, 64u);
  if (f->ep_in_open_res.code == OS_OK && f->tx_dma_buf != NULL)
    {
      f->ep_in_tx_res = rt_usb_ep_tx(fn->parent, 0x81u, f->tx_dma_buf, 16u);
    }

  if (__atomic_exchange_n(&f->hold_next, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->entered_sem);
      (void)nxsem_wait_uninterruptible(&f->release_sem);
    }

  f->stop_seen_inside_cb = __atomic_load_n(&f->hw->stop_calls, __ATOMIC_ACQUIRE);

  f->ep_out_open_res = rt_usb_ep_open(fn->parent, fn, 0x01u,
                                          OS_USB_EP_TYPE_BULK, 64u);
  if (f->ep_out_open_res.code != OS_OK && f->rollback_on_late_fail)
    {
      rt_usb_ep_close(fn->parent, 0x81u);
      __atomic_store_n(&f->hw->set_config_exited, true, __ATOMIC_RELEASE);
      return f->ep_out_open_res;
    }

  __atomic_store_n(&f->hw->set_config_exited, true, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static void r6_usb_fn_on_reset(os_usb_function *fn)
{
  r6_usb_fn *f = OS_CONTAINER_OF(fn, r6_usb_fn, base);
  __atomic_fetch_add(&f->on_reset_calls, 1u, __ATOMIC_RELAXED);
  if (fn->parent != NULL && !usb_dev_is_connected(fn->parent))
    {
      __atomic_store_n(&f->hw->in_on_reset, true, __ATOMIC_RELEASE);
      rt_usb_ep_abort(fn->parent, 0x81u);
      rt_usb_ep_abort(fn->parent, 0x01u);
      (void)rt_usb_ep_stall(fn->parent, 0x81u, true);
      (void)rt_usb_ep_stall(fn->parent, 0x01u, true);
      rt_usb_ep_close(fn->parent, 0x81u);
      rt_usb_ep_close(fn->parent, 0x01u);
      f->on_reset_tx_res = rt_usb_ep_tx(fn->parent, 0x81u,
                                            f->tx_dma_buf,
                                            f->tx_dma_buf != NULL ? 16u : 0u);
      f->on_reset_rx_res = rt_usb_ep_rx(fn->parent, 0x01u,
                                            f->rx_dma_buf,
                                            f->rx_dma_buf != NULL ? 16u : 0u);
      f->on_reset_open_res = rt_usb_ep_open(fn->parent, fn, 0x81u,
                                                OS_USB_EP_TYPE_BULK, 64u);
      __atomic_store_n(&f->hw->in_on_reset, false, __ATOMIC_RELEASE);
    }
}

static const os_usb_function_ops g_r6_usb_fn_ops =
{
  .bind           = r6_usb_fn_bind,
  .set_config     = r6_usb_fn_set_config,
  .class_setup    = r6_usb_fn_class_setup,
  .on_ep_in_done  = r6_usb_fn_on_ep_in_done,
  .on_ep_out_done = r6_usb_fn_on_ep_out_done,
  .on_reset       = r6_usb_fn_on_reset
};

typedef struct r6_usb_setup_ctx
{
  os_usb_dev_port *port;
  uint8_t         *setup_dma_buf;
  uint8_t          setup_pkt[8];
} r6_usb_setup_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_setup_worker(void *arg)
{
  r6_usb_setup_ctx *ctx = (r6_usb_setup_ctx *)arg;
  memcpy(ctx->setup_dma_buf, ctx->setup_pkt, 8u);
  os_usb_udc_on_setup_dma(ctx->port, ctx->port->setup_dma_addr);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r6_usb_disc_ctx
{
  os_usb_dev     udev_h;
  r6_udc_dma_hw *hw;
  os_result      res;
  volatile bool  done;
} r6_usb_disc_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_disc_worker(void *arg)
{
  r6_usb_disc_ctx *ctx = (r6_usb_disc_ctx *)arg;
  ctx->res = os_usb_dev_disconnect(ctx->udev_h);
  __atomic_store_n(&ctx->hw->disconnect_finished, true, __ATOMIC_RELEASE);
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static int test_r6_usb_dev_disconnect_and_ep_ctrl_guards(void)
{
  static _Alignas(64) uint8_t dma_pool[512];
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static r6_udc_dma_hw udc;
  static const uint8_t k_set_cfg1[8] =
  {
    0x00u, OS_USB_REQ_SET_CONFIGURATION, 0x01u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  os_memory_window win;
  os_memory_topology topo;
  uint8_t *setup_dma_buf = &dma_pool[0];
  uint8_t *ep0_buf = &dma_pool[128];
  uint8_t *tx_dma_buf = &dma_pool[384];
  uint8_t *rx_dma_buf = &dma_pool[448];
  uint8_t mode;

  os_dma_reset();
  memset(&win, 0, sizeof(win));
  memset(&topo, 0, sizeof(topo));
  win.name = "USB_R6_DMA";
  win.cpu_base = (uintptr_t)dma_pool;
  win.dma_base = (uintptr_t)dma_pool;
  win.size = sizeof(dma_pool);
  win.master_mask = UINT64_C(1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_NONE;
  topo.windows = &win;
  topo.window_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = ep0_buf;
  udev_fcfg.ep0_buf_bytes = 256u;
  udev_fcfg.setup_dma_buf = setup_dma_buf;
  udev_fcfg.setup_dma_buf_bytes = 64u;
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.tx_master_id = 0u;
  udev_fcfg.dma.rx_master_id = 0u;
  udev_fcfg.dma.tx_align_bytes = 4u;
  udev_fcfg.dma.rx_align_bytes = 4u;
  udev_fcfg.max_endpoints = 8u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_r6";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  /* Part A (R5-A1-P1-1): os_usb_dev_disconnect() drains in-flight
   * os_usb_udc_on_setup -> SET_CONFIGURATION -> fn->ops->set_config(true)
   * before calling hw->ops->stop(), leaves zero leaked DMA mappings, and
   * allows clean reconnect + SET_CONFIGURATION without OS_BUSY wedge.
   * mode 0: set_config returns OS_OK (disconnect tears down EP 0x81 + DMA).
   * mode 1: set_config rolls back EP 0x81 on late ep_open OS_UNAVAILABLE.
   */
  for (mode = 0u; mode < 2u; mode++)
    {
      r6_usb_fn fn;
      r6_usb_setup_ctx sctx;
      r6_usb_disc_ctx dctx;
      os_usb_dev udev_h = OS_USB_DEV_INVALID;
      test_thread_t setup_th;
      test_thread_t disc_th;
      uint8_t ep;

      os_usb_dev_family_reset();
      memset(&udev_inst, 0, sizeof(udev_inst));
      memset(&udc, 0, sizeof(udc));
      memset(&fn, 0, sizeof(fn));
      memset(&sctx, 0, sizeof(sctx));
      memset(&dctx, 0, sizeof(dctx));
      memset(tx_dma_buf, 0xA5, 64u);

      udc.base.ops = &g_r6_udc_dma_ops;
      udc.check_lock_held = true;
      udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
      TEST_CHECK(udc.port != NULL);

      fn.base.ops = &g_r6_usb_fn_ops;
      fn.base.first_interface = 0u;
      fn.base.interface_count = 1u;
      fn.hw = &udc;
      fn.tx_dma_buf = tx_dma_buf;
      fn.rx_dma_buf = rx_dma_buf;
      fn.rollback_on_late_fail = (mode != 0u);
      TEST_CHECK(nxsem_init(&fn.entered_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&fn.release_sem, 0, 0) == 0);
      TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);

      TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
      TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
      TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 0u);
      os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
      TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 1u);
      rt_usb_enter_address(udc.port, setup_dma_buf);

      __atomic_store_n(&udc.set_config_exited, false, __ATOMIC_RELEASE);
      __atomic_store_n(&fn.hold_next, true, __ATOMIC_RELEASE);

      sctx.port = udc.port;
      sctx.setup_dma_buf = setup_dma_buf;
      memcpy(sctx.setup_pkt, k_set_cfg1, 8u);
      TEST_CHECK(test_thread_start(&setup_th, r6_usb_setup_worker, &sctx));
      TEST_CHECK(nxsem_wait_uninterruptible(&fn.entered_sem) == 0);

      /* EP 0x81 IN and its DMA TX mapping are active while set_config blocks */
      TEST_CHECK(fn.ep_in_open_res.code == OS_OK);
      TEST_CHECK(fn.ep_in_tx_res.code == OS_OK);
      TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep_in[1].dma));

      dctx.udev_h = udev_h;
      dctx.hw = &udc;
      TEST_CHECK(test_thread_start(&disc_th, r6_usb_disc_worker, &dctx));
      {
        usb_dev_sync_priv *priv = usb_dev_priv(udc.port);
        uint32_t spins;
        bool cleared = false;
        for (spins = 0u; spins < 20000u; spins++)
          {
            irqstate_t flags = spin_lock_irqsave(&priv->lock);
            cleared = !usb_dev_is_connected_locked(udc.port);
            spin_unlock_irqrestore(&priv->lock, flags);
            if (cleared)
              {
                break;
              }
            os_typed_sleep_us(100u);
          }
        TEST_CHECK(cleared);
      }

      /* hw->ops->stop() MUST NOT run while set_config(true) is in-flight */
      TEST_CHECK(!__atomic_load_n(&dctx.done, __ATOMIC_ACQUIRE));
      TEST_CHECK(__atomic_load_n(&udc.stop_calls, __ATOMIC_ACQUIRE) == 0u);

      /* Release set_config(true) and wait for both threads */
      (void)nxsem_post(&fn.release_sem);
      TEST_CHECK(test_thread_join(setup_th));
      TEST_CHECK(test_thread_join(disc_th));

      TEST_CHECK(dctx.res.code == OS_OK);
      TEST_CHECK(fn.stop_seen_inside_cb == 0u);
      TEST_CHECK(fn.ep_out_open_res.code == OS_UNAVAILABLE);
      TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 2u);
      TEST_CHECK(fn.on_reset_tx_res.code == OS_DISCONNECTED);
      TEST_CHECK(fn.on_reset_rx_res.code == OS_DISCONNECTED);
      TEST_CHECK(fn.on_reset_open_res.code == OS_UNAVAILABLE);
      TEST_CHECK(__atomic_load_n(&udc.stop_calls, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(__atomic_load_n(&udc.stop_before_set_config_exit,
                                 __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.concurrent_stop_hw_ops,
                                 __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                                 __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops,
                                 __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.on_reset_hw_ops, __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.post_disconnect_hw_ops,
                                 __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
      TEST_CHECK(!udc.port->ep0_setup_armed);
      TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
      TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
      for (ep = 0u; ep < udev_fcfg.max_endpoints; ep++)
        {
          TEST_CHECK(!udc.port->ep_in[ep].hw_open);
          TEST_CHECK(!udc.port->ep_out[ep].hw_open);
          TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[ep].dma));
          TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[ep].dma));
        }

      /* Reconnect + SET_CONFIGURATION MUST succeed cleanly (no OS_BUSY wedge) */
      fn.tx_dma_buf = NULL;
      fn.ep_in_open_res = (os_result){ .code = OS_INVALID_ARGUMENT };
      fn.ep_out_open_res = (os_result){ .code = OS_INVALID_ARGUMENT };
      TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
      os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
      TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 3u);
      rt_usb_enter_address(udc.port, setup_dma_buf);
      memcpy(setup_dma_buf, k_set_cfg1, 8u);
      os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
      os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);
      TEST_CHECK(fn.ep_in_open_res.code == OS_OK);
      TEST_CHECK(fn.ep_out_open_res.code == OS_OK);
      TEST_CHECK(usb_dev_state_load_acq(udc.port) == OS_USB_STATE_CONFIGURED);
      TEST_CHECK(udc.port->ep_in[1].hw_open);
      TEST_CHECK(udc.port->ep_out[1].hw_open);

      /* Part B (R5-A1-P1-2): endpoint control guards on closed non-EP0 and
       * disconnected EP0 / non-EP0 endpoints -> zero HW ops on closed/stopped
       * UDC.
       */
      if (mode == 0u)
        {
          uint32_t abort_before;
          uint32_t stall_before;
          uint32_t close_before;
          uint32_t open_before;

          /* Sub-case B1: close EP 0x81 IN while connected, then verify
           * ep_abort / ep_stall / ep_close on closed 0x81 & never-opened 0x02
           * do NOT touch hw->ops.
           */
          close_before = __atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE);
          abort_before = __atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE);
          rt_usb_ep_close(udc.port, 0x81u);
          TEST_CHECK(__atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE) ==
                     close_before + 1u);
          TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
                     abort_before + 1u);

          abort_before = __atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE);
          stall_before = __atomic_load_n(&udc.ep_stall_calls, __ATOMIC_ACQUIRE);
          close_before = __atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE);

          rt_usb_ep_abort(udc.port, 0x81u);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x81u, true).code ==
                     OS_DISCONNECTED);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x81u, false).code ==
                     OS_DISCONNECTED);
          rt_usb_ep_close(udc.port, 0x81u);

          rt_usb_ep_abort(udc.port, 0x02u);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x02u, true).code ==
                     OS_DISCONNECTED);
          rt_usb_ep_close(udc.port, 0x02u);

          TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
                     abort_before);
          TEST_CHECK(__atomic_load_n(&udc.ep_stall_calls, __ATOMIC_ACQUIRE) ==
                     stall_before);
          TEST_CHECK(__atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE) ==
                     close_before);

          /* Positive control: open EP 0x01 OUT still forwards stall & abort */
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x01u, true).code == OS_OK);
          rt_usb_ep_abort(udc.port, 0x01u);
          TEST_CHECK(__atomic_load_n(&udc.ep_stall_calls, __ATOMIC_ACQUIRE) ==
                     stall_before + 1u);
          TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
                     abort_before + 1u);

          /* Sub-case B2: disconnect -> clocks gated -> ep_abort / ep_stall /
           * ep_close / ep_open on non-EP0 and EP0 MUST perform ZERO HW calls.
           */
          TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
          TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 4u);
          __atomic_store_n(&udc.disconnect_finished, true, __ATOMIC_RELEASE);

          abort_before = __atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE);
          stall_before = __atomic_load_n(&udc.ep_stall_calls, __ATOMIC_ACQUIRE);
          close_before = __atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE);
          open_before = __atomic_load_n(&udc.ep_open_calls, __ATOMIC_ACQUIRE);

          rt_usb_ep_abort(udc.port, 0x80u);
          rt_usb_ep_abort(udc.port, 0x00u);
          rt_usb_ep_abort(udc.port, 0x81u);
          rt_usb_ep_abort(udc.port, 0x01u);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x80u, true).code ==
                     OS_INVALID_ARGUMENT);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x00u, true).code ==
                     OS_INVALID_ARGUMENT);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x81u, true).code ==
                     OS_DISCONNECTED);
          TEST_CHECK(rt_usb_ep_stall(udc.port, 0x01u, true).code ==
                     OS_DISCONNECTED);
          TEST_CHECK(rt_usb_ep_tx(udc.port, 0x80u, NULL, 0u).code ==
                     OS_INVALID_ARGUMENT);
          TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, tx_dma_buf, 16u).code ==
                     OS_DISCONNECTED);
          TEST_CHECK(rt_usb_ep_rx(udc.port, 0x00u, NULL, 0u).code ==
                     OS_INVALID_ARGUMENT);
          TEST_CHECK(rt_usb_ep_rx(udc.port, 0x01u, rx_dma_buf, 16u).code ==
                     OS_DISCONNECTED);
          rt_usb_ep_close(udc.port, 0x81u);
          rt_usb_ep_close(udc.port, 0x01u);
          TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x81u,
                                        OS_USB_EP_TYPE_BULK, 64u).code ==
                     OS_UNAVAILABLE);
          TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x01u,
                                        OS_USB_EP_TYPE_BULK, 64u).code ==
                     OS_UNAVAILABLE);

          TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
                     abort_before);
          TEST_CHECK(__atomic_load_n(&udc.ep_stall_calls, __ATOMIC_ACQUIRE) ==
                     stall_before);
          TEST_CHECK(__atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE) ==
                     close_before);
          TEST_CHECK(__atomic_load_n(&udc.ep_open_calls, __ATOMIC_ACQUIRE) ==
                     open_before);
          TEST_CHECK(__atomic_load_n(&udc.post_disconnect_hw_ops,
                                     __ATOMIC_ACQUIRE) == 0u);
          TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                                     __ATOMIC_ACQUIRE) == 0u);
          TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops,
                                     __ATOMIC_ACQUIRE) == 0u);
        }

      TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
      os_usb_dev_family_reset();
      TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 4u);
      TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                                 __ATOMIC_ACQUIRE) == 0u);
      TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops,
                                 __ATOMIC_ACQUIRE) == 0u);
      (void)nxsem_destroy(&fn.entered_sem);
      (void)nxsem_destroy(&fn.release_sem);
    }

  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Round-6 Closure Regression Tests (R6-BUG-1 .. R6-BUG-8)
 * ========================================================================= */

typedef struct r6_mock_clk_state
{
  volatile uint32_t enable_calls;
  volatile uint32_t disable_calls;
} r6_mock_clk_state;

static r6_mock_clk_state g_r6_clk_state;

static os_result r6_clk_enable(const os_clock_provider *self,
                               const uint8_t *cfg)
{
  (void)self;
  (void)cfg;
  __atomic_fetch_add(&g_r6_clk_state.enable_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static os_result r6_clk_disable(const os_clock_provider *self,
                                const uint8_t *cfg)
{
  (void)self;
  (void)cfg;
  __atomic_fetch_add(&g_r6_clk_state.disable_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static const os_clock_provider g_r6_mock_clk_provider =
{
  .base = {
    .symbol = "r6_clk",
    .kind = OS_RESOURCE_CLOCK,
    .config_size = 0u,
    .config_align = 1u,
    .validate_config = NULL,
    .conflicts = NULL
  },
  .enable = r6_clk_enable,
  .disable = r6_clk_disable,
  .get_rate_hz = NULL
};

typedef struct r6_mock_irq_state
{
  os_usb_dev_port  *port;
  bool              fail_enable;
  bool              saw_soft_connected_on_enable;
  volatile uint32_t enable_calls;
  volatile uint32_t disable_calls;
} r6_mock_irq_state;

static r6_mock_irq_state g_r6_irq_state;

static os_result r6_irq_enable(const os_irq_provider *self,
                               const uint8_t *cfg)
{
  (void)self;
  (void)cfg;
  __atomic_fetch_add(&g_r6_irq_state.enable_calls, 1u, __ATOMIC_RELAXED);
  if (g_r6_irq_state.port != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(g_r6_irq_state.port);
      irqstate_t flags = spin_lock_irqsave(&priv->lock);
      g_r6_irq_state.saw_soft_connected_on_enable =
        usb_dev_is_connected_locked(g_r6_irq_state.port);
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  if (g_r6_irq_state.fail_enable)
    {
      return os_typed_res(OS_UNAVAILABLE, OS_DOMAIN_PLATFORM, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result r6_irq_disable(const os_irq_provider *self,
                                const uint8_t *cfg)
{
  (void)self;
  (void)cfg;
  __atomic_fetch_add(&g_r6_irq_state.disable_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static const os_irq_provider g_r6_mock_irq_provider =
{
  .base = {
    .symbol = "r6_irq",
    .kind = OS_RESOURCE_IRQ,
    .config_size = 0u,
    .config_align = 1u,
    .validate_config = NULL,
    .conflicts = NULL
  },
  .enable = r6_irq_enable,
  .disable = r6_irq_disable,
  .attach = NULL
};

typedef struct r6_usb_watcher_ctx
{
  os_usb_dev_listener listener;
  volatile uint32_t   events_seen;
  volatile uint32_t   callbacks;
} r6_usb_watcher_ctx;

static void r6_usb_on_event(os_usb_dev_listener *l, uint32_t events)
{
  r6_usb_watcher_ctx *ctx =
    OS_CONTAINER_OF(l, r6_usb_watcher_ctx, listener);
  __atomic_fetch_or(&ctx->events_seen, events, __ATOMIC_RELAXED);
  __atomic_fetch_add(&ctx->callbacks, 1u, __ATOMIC_RELAXED);
}

typedef struct r6_usb_conn_ctx
{
  os_usb_dev udev_h;
  os_result  res;
} r6_usb_conn_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_conn_worker(void *arg)
{
  r6_usb_conn_ctx *ctx = (r6_usb_conn_ctx *)arg;
  ctx->res = os_usb_dev_connect(ctx->udev_h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r6_usb_reg_ctx
{
  os_usb_dev_port *port;
  os_usb_function *fn;
  os_result        res;
} r6_usb_reg_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_reg_worker(void *arg)
{
  r6_usb_reg_ctx *ctx = (r6_usb_reg_ctx *)arg;
  ctx->res = os_usb_dev_register_function(ctx->port, ctx->fn);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL r6_usb_unreg_worker(void *arg)
{
  r6_usb_reg_ctx *ctx = (r6_usb_reg_ctx *)arg;
  ctx->res = os_usb_dev_unregister_function(ctx->port, ctx->fn);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r6_usb_ep_in_done_ctx
{
  os_usb_dev_port *port;
  uint8_t          ep_in;
  uint32_t         xferred;
} r6_usb_ep_in_done_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_ep_in_done_worker(void *arg)
{
  r6_usb_ep_in_done_ctx *ctx = (r6_usb_ep_in_done_ctx *)arg;
  os_usb_udc_on_ep_in_done(ctx->port, ctx->ep_in, ctx->xferred);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r6_usb_hammer_ctx
{
  os_usb_dev_port *port;
  os_usb_function *fn;
  uint8_t         *tx_buf;
  uint8_t         *rx_buf;
  os_result        tx0_res;
  os_result        tx1_zlp_res;
  os_result        tx1_dma_res;
  os_result        rx0_res;
  os_result        rx1_zlp_res;
  os_result        rx1_dma_res;
  os_result        stall0_res;
  os_result        stall1_res;
  os_result        open1_res;
  os_result        unreg_res;
  volatile bool    ep_ops_done;
  volatile bool    unreg_done;
} r6_usb_hammer_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_hammer_worker(void *arg)
{
  r6_usb_hammer_ctx *ctx = (r6_usb_hammer_ctx *)arg;
  ctx->tx0_res = rt_usb_ep_tx(ctx->port, 0x80u, NULL, 0u);
  ctx->tx1_zlp_res = rt_usb_ep_tx(ctx->port, 0x81u, NULL, 0u);
  ctx->tx1_dma_res = rt_usb_ep_tx(ctx->port, 0x81u, ctx->tx_buf, 16u);
  ctx->rx0_res = rt_usb_ep_rx(ctx->port, 0x00u, NULL, 0u);
  ctx->rx1_zlp_res = rt_usb_ep_rx(ctx->port, 0x01u, NULL, 0u);
  ctx->rx1_dma_res = rt_usb_ep_rx(ctx->port, 0x01u, ctx->rx_buf, 16u);
  ctx->stall0_res = rt_usb_ep_stall(ctx->port, 0x80u, true);
  ctx->stall1_res = rt_usb_ep_stall(ctx->port, 0x81u, true);
  rt_usb_ep_abort(ctx->port, 0x80u);
  rt_usb_ep_abort(ctx->port, 0x00u);
  ctx->open1_res = rt_usb_ep_open(ctx->port, ctx->fn, 0x81u,
                                      OS_USB_EP_TYPE_BULK, 64u);
  __atomic_store_n(&ctx->ep_ops_done, true, __ATOMIC_RELEASE);
  /* Non-EP0 abort/close wait on the STOPPING teardown barrier until stop()
   * returns, issuing zero concurrent or post-stop HW ops.
   */
  rt_usb_ep_abort(ctx->port, 0x81u);
  rt_usb_ep_abort(ctx->port, 0x01u);
  rt_usb_ep_close(ctx->port, 0x81u);
  rt_usb_ep_close(ctx->port, 0x01u);
  ctx->unreg_res = os_usb_dev_unregister_function(ctx->port, ctx->fn);
  __atomic_store_n(&ctx->unreg_done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r6_usb_reset_flag_ctx
{
  volatile bool done;
} r6_usb_reset_flag_ctx;

static test_thread_ret_t TEST_THREAD_CALL r6_usb_family_reset_worker(void *arg)
{
  r6_usb_reset_flag_ctx *ctx = (r6_usb_reset_flag_ctx *)arg;
  os_usb_dev_family_reset();
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

static int test_r6_usb_dev_r6_bugs_1_to_8(void)
{
  static _Alignas(64) uint8_t dma_pool[512];
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static os_resource udev_resources[2];
  static r6_udc_dma_hw udc;
  static const uint8_t k_set_cfg1[8] =
  {
    0x00u, OS_USB_REQ_SET_CONFIGURATION, 0x01u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_class_out_if0_16b[8] =
  {
    0x21u, 0x20u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x10u, 0x00u
  };
  static const uint8_t k_get_status_dev[8] =
  {
    0x80u, OS_USB_REQ_GET_STATUS, 0x00u, 0x00u,
    0x00u, 0x00u, 0x02u, 0x00u
  };
  static const uint8_t k_get_dev_desc[8] =
  {
    0x80u, OS_USB_REQ_GET_DESCRIPTOR, 0x00u, OS_USB_DESC_DEVICE,
    0x00u, 0x00u, 0x12u, 0x00u
  };
  static const uint8_t k_get_status_ep81[8] =
  {
    0x82u, OS_USB_REQ_GET_STATUS, 0x00u, 0x00u,
    0x81u, 0x00u, 0x02u, 0x00u
  };
  static const uint8_t k_get_status_ep02[8] =
  {
    0x82u, OS_USB_REQ_GET_STATUS, 0x00u, 0x00u,
    0x02u, 0x00u, 0x02u, 0x00u
  };
  static const uint8_t k_set_halt_ep81[8] =
  {
    0x02u, OS_USB_REQ_SET_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    0x81u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_clr_halt_ep81[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    0x81u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_clr_halt_ep00[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_set_halt_ep02[8] =
  {
    0x02u, OS_USB_REQ_SET_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    0x02u, 0x00u, 0x00u, 0x00u
  };
  os_memory_window win;
  os_memory_topology topo;
  uint8_t *setup_dma_buf = &dma_pool[0];
  uint8_t *ep0_buf = &dma_pool[128];
  uint8_t *tx_dma_buf = &dma_pool[384];
  uint8_t *rx_dma_buf = &dma_pool[448];
  uint8_t ep;

  os_dma_reset();
  memset(&win, 0, sizeof(win));
  memset(&topo, 0, sizeof(topo));
  win.name = "USB_R6_CLOSURE_DMA";
  win.cpu_base = (uintptr_t)dma_pool;
  win.dma_base = (uintptr_t)dma_pool;
  win.size = sizeof(dma_pool);
  win.master_mask = UINT64_C(1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_NONE;
  topo.windows = &win;
  topo.window_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = ep0_buf;
  udev_fcfg.ep0_buf_bytes = 256u;
  udev_fcfg.setup_dma_buf = setup_dma_buf;
  udev_fcfg.setup_dma_buf_bytes = 64u;
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.tx_master_id = 0u;
  udev_fcfg.dma.rx_master_id = 0u;
  udev_fcfg.dma.tx_align_bytes = 4u;
  udev_fcfg.dma.rx_align_bytes = 4u;
  udev_fcfg.max_endpoints = 8u;

  udev_resources[0].kind = OS_RESOURCE_CLOCK;
  udev_resources[0].provider = &g_r6_mock_clk_provider.base;
  udev_resources[0].config = NULL;
  udev_resources[0].config_size = 0u;
  udev_resources[1].kind = OS_RESOURCE_IRQ;
  udev_resources[1].provider = &g_r6_mock_irq_provider.base;
  udev_resources[1].config = NULL;
  udev_resources[1].config_size = 0u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_r6_closure";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.resources = udev_resources;
  udev_desc.resource_count = 2u;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  /* -----------------------------------------------------------------------
   * Subtest 1 (R6-BUG-1 + R6-BUG-8 disconnecting):
   * Barrier inside hw->ops->stop() verifies EP0 abort & non-EP0 abort/close
   * run STRICTLY BEFORE stop(), SETUP DMA stays held until AFTER stop(),
   * register_function returns OS_BUSY while disconnecting, and concurrent
   * task-thread ep_tx/ep_rx/ep_stall/ep_abort/ep_close/ep_open/unregister
   * issue ZERO concurrent or post-stop HW ops.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    r6_usb_fn fn2;
    r6_usb_disc_ctx dctx;
    r6_usb_hammer_ctx hctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t disc_th;
    test_thread_t hammer_th;
    uint32_t aborts_before;
    uint32_t closes_before;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&fn2, 0, sizeof(fn2));
    memset(&dctx, 0, sizeof(dctx));
    memset(&hctx, 0, sizeof(hctx));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    memset(tx_dma_buf, 0x5A, 64u);
    memset(rx_dma_buf, 0x00, 64u);

    TEST_CHECK(nxsem_init(&udc.stop_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&udc.stop_release_sem, 0, 0) == 0);
    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    fn.tx_dma_buf = tx_dma_buf;
    fn.rx_dma_buf = rx_dma_buf;
    fn2.base.ops = &g_r6_usb_fn_ops;
    fn2.base.first_interface = 1u;
    fn2.base.interface_count = 1u;
    fn2.hw = &udc;

    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x01u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, tx_dma_buf, 16u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_rx(udc.port, 0x01u, rx_dma_buf, 16u).code == OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep_in[1].dma));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep_out[1].dma));
    TEST_CHECK(udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));

    /* Non-EP0 ep_tx/ep_rx/ep_stall must reject phase != CONNECTED even when open */
    {
      usb_dev_sync_priv *priv = usb_dev_priv(udc.port);
      irqstate_t flags = spin_lock_irqsave(&priv->lock);
      usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_STOPPED);
      spin_unlock_irqrestore(&priv->lock, flags);
      TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, NULL, 0u).code ==
                 OS_DISCONNECTED);
      TEST_CHECK(rt_usb_ep_rx(udc.port, 0x01u, NULL, 0u).code ==
                 OS_DISCONNECTED);
      TEST_CHECK(rt_usb_ep_stall(udc.port, 0x81u, true).code ==
                 OS_DISCONNECTED);
      flags = spin_lock_irqsave(&priv->lock);
      usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_CONNECTED);
      spin_unlock_irqrestore(&priv->lock, flags);
    }

    aborts_before = __atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE);
    closes_before = __atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE);
    __atomic_store_n(&udc.hold_in_stop, true, __ATOMIC_RELEASE);

    dctx.udev_h = udev_h;
    dctx.hw = &udc;
    TEST_CHECK(test_thread_start(&disc_th, r6_usb_disc_worker, &dctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&udc.stop_entered_sem) == 0);

    /* EP0 IN/OUT + EP1 IN/OUT aborts & EP1 IN/OUT closes happened BEFORE stop() */
    TEST_CHECK(udc.ep_abort_at_stop_entry == aborts_before + 4u);
    TEST_CHECK(udc.ep_close_at_stop_entry == closes_before + 2u);
    TEST_CHECK(!udc.ep1_in_dma_active_at_stop_entry);
    TEST_CHECK(!udc.ep1_out_dma_active_at_stop_entry);
    /* RM0468: SETUP DMA must still be active until AFTER stop() returns */
    TEST_CHECK(udc.setup_dma_active_at_stop_entry);

    /* R6-BUG-8: register_function during disconnecting -> OS_BUSY */
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_BUSY);

    /* Concurrent task thread hammering every EP API + unregister inside stop().
     * EP APIs complete immediately while stop() runs; unregister_function()
     * serializes behind lifecycle_lock until stop_release_sem is posted.
     */
    memset(&hctx, 0, sizeof(hctx));
    hctx.port = udc.port;
    hctx.fn = &fn.base;
    hctx.tx_buf = tx_dma_buf;
    hctx.rx_buf = rx_dma_buf;
    TEST_CHECK(test_thread_start(&hammer_th, r6_usb_hammer_worker, &hctx));
    {
      uint32_t spins;
      for (spins = 0u; spins < 20000u; spins++)
        {
          if (__atomic_load_n(&hctx.ep_ops_done, __ATOMIC_ACQUIRE))
            {
              break;
            }
          os_typed_sleep_us(100u);
        }
      TEST_CHECK(__atomic_load_n(&hctx.ep_ops_done, __ATOMIC_ACQUIRE));
    }

    TEST_CHECK(hctx.tx0_res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(hctx.tx1_zlp_res.code == OS_DISCONNECTED);
    TEST_CHECK(hctx.tx1_dma_res.code == OS_DISCONNECTED);
    TEST_CHECK(hctx.rx0_res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(hctx.rx1_zlp_res.code == OS_DISCONNECTED);
    TEST_CHECK(hctx.rx1_dma_res.code == OS_DISCONNECTED);
    TEST_CHECK(hctx.stall0_res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(hctx.stall1_res.code == OS_DISCONNECTED);
    TEST_CHECK(hctx.open1_res.code == OS_UNAVAILABLE);
    test_sleep_ms(5u);
    TEST_CHECK(!__atomic_load_n(&hctx.unreg_done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&udc.stop_release_sem);
    TEST_CHECK(test_thread_join(disc_th));
    TEST_CHECK(test_thread_join(hammer_th));
    TEST_CHECK(hctx.unreg_res.code == OS_OK);

    TEST_CHECK(dctx.res.code == OS_OK);
    TEST_CHECK(__atomic_load_n(&udc.concurrent_stop_hw_ops,
                               __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                               __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    for (ep = 0u; ep < udev_fcfg.max_endpoints; ep++)
      {
        TEST_CHECK(!udc.port->ep_in[ep].hw_open);
        TEST_CHECK(!udc.port->ep_out[ep].hw_open);
        TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[ep].dma));
        TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[ep].dma));
      }

    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&udc.stop_entered_sem);
    (void)nxsem_destroy(&udc.stop_release_sem);
  }

  /* -----------------------------------------------------------------------
   * Subtest 2 (R6-BUG-2, v3 Disconnect-First + persistent EP0/SETUP DMA):
   * unregister_function() during DATA_OUT + in-flight ep_in_done performs
   * Disconnect-First (CONNECTED -> STOPPING -> STOPPED), rejects SETUP #2
   * arriving during STOPPING, stops HW once, releases persistent mappings,
   * and ep0_arm_setup() failure retains persistent setup_dma_map.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    r6_usb_ep_in_done_ctx done_ctx;
    r6_usb_reg_ctx unreg_ctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t done_th;
    test_thread_t unreg_th;
    uint32_t gen_before;
    uintptr_t addr2;
    uint32_t arm_before;
    uint32_t iter;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    TEST_CHECK(nxsem_init(&fn.cb_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn.cb_release_sem, 0, 0) == 0);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, NULL, 0u).code == OS_OK);

    /* Part 2a: SETUP #2 arrives while unregister_function drains bus_ref */
    rt_usb_enter_configured(udc.port, setup_dma_buf);
    memcpy(setup_dma_buf, k_class_out_if0_16b, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);
    TEST_CHECK(udc.port->ep0_out_fn == &fn.base);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!udc.port->ep0_setup_armed);

    __atomic_store_n(&fn.hold_ep_in_done, true, __ATOMIC_RELEASE);
    done_ctx.port = udc.port;
    done_ctx.ep_in = 0x81u;
    done_ctx.xferred = 0u;
    TEST_CHECK(test_thread_start(&done_th, r6_usb_ep_in_done_worker, &done_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn.cb_entered_sem) == 0);

    unreg_ctx.port = udc.port;
    unreg_ctx.fn = &fn.base;
    TEST_CHECK(test_thread_start(&unreg_th, r6_usb_unreg_worker, &unreg_ctx));
    {
      uint32_t spins;
      bool stopping = false;
      for (spins = 0u; spins < 20000u; spins++)
        {
          stopping =
            (usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPING);
          if (stopping)
            {
              break;
            }
          os_typed_sleep_us(100u);
        }
      TEST_CHECK(stopping);
    }

    /* SETUP #2 during STOPPING is rejected by usb_dev_bus_enter() */
    arm_before = __atomic_load_n(&udc.arm_setup_calls, __ATOMIC_ACQUIRE);
    memcpy(setup_dma_buf, k_get_status_dev, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(__atomic_load_n(&udc.arm_setup_calls,
                               __ATOMIC_ACQUIRE) == arm_before);

    (void)nxsem_post(&fn.cb_release_sem);
    TEST_CHECK(test_thread_join(done_th));
    TEST_CHECK(test_thread_join(unreg_th));
    TEST_CHECK(unreg_ctx.res.code == OS_OK);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    TEST_CHECK(__atomic_load_n(&udc.stop_calls, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_IDLE);
    TEST_CHECK(udc.port->ep0_out_fn == NULL);
    TEST_CHECK(udc.port->function_count == 0u);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(__atomic_load_n(&udc.arm_setup_calls,
                               __ATOMIC_ACQUIRE) == arm_before);

    /* Part 2b: reconnect advances ep0_gen on disconnect/reset & rebinds DMA */
    gen_before = udc.port->ep0_gen;
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(!udc.port->ep0_setup_armed);
    addr2 = udc.port->setup_dma_addr;

    /* Part 2c: ep0_arm_setup() failure keeps persistent setup_dma_map intact */
    udc.fail_arm_setup = true;
    TEST_CHECK(usb_dev_arm_setup(udc.port).code == OS_IO_ERROR);
    udc.fail_arm_setup = false;
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(udc.port->setup_dma_addr == addr2);
    TEST_CHECK(usb_dev_arm_setup(udc.port).code == OS_OK);
    TEST_CHECK(udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(udc.port->ep0_gen == gen_before + 1u);

    /* Part 2d: concurrent unregister(DATA_OUT) vs disconnect -> connect */
    for (iter = 0u; iter < 16u; iter++)
      {
        r6_usb_disc_ctx dctx;
        test_thread_t disc_th;
        os_usb_dev_phase ph;

        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
        TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code ==
                   OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
        rt_usb_enter_configured(udc.port, setup_dma_buf);
        memcpy(setup_dma_buf, k_class_out_if0_16b, 8u);
        os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
        TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);

        unreg_ctx.port = udc.port;
        unreg_ctx.fn = &fn.base;
        memset(&dctx, 0, sizeof(dctx));
        dctx.udev_h = udev_h;
        dctx.hw = &udc;
        TEST_CHECK(test_thread_start(&unreg_th, r6_usb_unreg_worker,
                                     &unreg_ctx));
        TEST_CHECK(test_thread_start(&disc_th, r6_usb_disc_worker, &dctx));
        TEST_CHECK(test_thread_join(disc_th));
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        TEST_CHECK(test_thread_join(unreg_th));
        TEST_CHECK(unreg_ctx.res.code == OS_OK);
        TEST_CHECK(dctx.res.code == OS_OK);
        TEST_CHECK(udc.port->function_count == 0u);
        TEST_CHECK(udc.port->ep0_out_fn == NULL);

        ph = usb_dev_phase_load_acq(udc.port);
        if (ph == OS_USB_DEV_PHASE_CONNECTED)
          {
            /* unreg completed before reconnect: persistent DMA intact */
            TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
            TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
          }
        else
          {
            /* unreg acquired lifecycle_lock after reconnect: Disconnect-First */
            TEST_CHECK(ph == OS_USB_DEV_PHASE_STOPPED);
            TEST_CHECK(!udc.port->ep0_setup_armed);
            TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
            TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
            TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
            TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
            TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
          }
      }

    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                               __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&fn.cb_entered_sem);
    (void)nxsem_destroy(&fn.cb_release_sem);
  }

  /* -----------------------------------------------------------------------
   * Subtest 3 (R6-BUG-3):
   * Real concurrent os_usb_dev_family_reset() thread paused in Step 3 via
   * port_ref barrier (never mutating port->phase directly). While paused:
   *  - ep_abort() / ep_close() are no-ops;
   *  - public ep_tx/rx/stall on EP0 return OS_INVALID_ARGUMENT;
   *  - set_serial_string() returns OS_NOT_FOUND (RESETTING phase);
   *  - unregister_function() clears slot->owner & ep0_out_fn while preserving
   *    slot->hw_open & slot->dma + persistent EP0/SETUP DMA;
   * Releasing port_ref lets family_reset() Step 4 execute 1 stop() and full
   * EP + DMA teardown.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    r6_usb_reset_flag_ctx rctx;
    test_thread_t reset_th;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    usb_dev_sync_priv *priv;
    irqstate_t flags;
    uint32_t aborts_before;
    uint32_t closes_before;
    uint32_t spins;
    bool in_reset = false;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&rctx, 0, sizeof(rctx));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x01u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    /* Public endpoint API rejects EP0 */
    TEST_CHECK(rt_usb_ep_tx(udc.port, 0x80u, ep0_buf, 8u).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(rt_usb_ep_rx(udc.port, 0x00u, ep0_buf + 64u, 64u).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(rt_usb_ep_stall(udc.port, 0x80u, true).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(rt_usb_ep_stall(udc.port, 0x00u, true).code ==
               OS_INVALID_ARGUMENT);

    /* Arm active DATA_OUT on EP0 (sets ep0_out_fn = &fn.base) + EP1 IN/OUT */
    rt_usb_enter_configured(udc.port, setup_dma_buf);
    memcpy(setup_dma_buf, k_class_out_if0_16b, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.port->ep0_out_fn == &fn.base);
    TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, tx_dma_buf, 16u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_rx(udc.port, 0x01u, rx_dma_buf, 16u).code == OS_OK);

    /* Hold port_ref barrier to pause real family_reset() at Step 3 */
    flags = spin_lock_irqsave(&priv->lock);
    TEST_CHECK(os_typed_drain_try_enter_locked(&priv->port_ref));
    spin_unlock_irqrestore(&priv->lock, flags);

    TEST_CHECK(test_thread_start(&reset_th, r6_usb_family_reset_worker, &rctx));
    for (spins = 0u; spins < 20000u; spins++)
      {
        if (usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_RESETTING)
          {
            in_reset = true;
            break;
          }
        os_typed_sleep_us(100u);
      }
    TEST_CHECK(in_reset);
    TEST_CHECK(!__atomic_load_n(&rctx.done, __ATOMIC_ACQUIRE));
    TEST_CHECK(__atomic_load_n(&udc.stop_calls, __ATOMIC_ACQUIRE) == 0u);

    /* §10.2 #12: set_serial_string() in RESETTING returns OS_NOT_FOUND */
    TEST_CHECK(os_usb_dev_set_serial_string(udev_h, "RST01").code ==
               OS_NOT_FOUND);

    aborts_before = __atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE);
    closes_before = __atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE);

    /* SMP v3 RESETTING (!ep_teardown_active): EP0 calls remain ignored, while
     * non-EP0 abort/close immediately invoke hw->ops->ep_abort() to halt HW DMA
     * without closing slots or stealing DMA mappings (owned by unregister /
     * reset_pass2()).
     */
    rt_usb_ep_abort(udc.port, 0x80u);
    rt_usb_ep_abort(udc.port, 0x00u);
    rt_usb_ep_abort(udc.port, 0x81u);
    rt_usb_ep_abort(udc.port, 0x01u);
    rt_usb_ep_close(udc.port, 0x81u);
    rt_usb_ep_close(udc.port, 0x01u);
    TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
               aborts_before + 4u);
    TEST_CHECK(__atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE) ==
               closes_before);

    /* v3 USB contract: unregister_function() in RESETTING (post-bus_ref == 0,
     * under lifecycle_lock + priv->lock) eagerly detaches fn-owned slots and
     * releases their DMA mappings before returning while leaving EP0 & setup
     * DMA for family_reset() Step 4.
     */
    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn.base).code == OS_OK);

    TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
               aborts_before + 6u);
    TEST_CHECK(__atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE) ==
               closes_before + 2u);
    TEST_CHECK(udc.port->ep0_out_fn == NULL);
    TEST_CHECK(udc.port->function_count == 0u);
    TEST_CHECK(fn.base.parent == NULL);
    TEST_CHECK(!udc.port->ep_in[1].hw_open);
    TEST_CHECK(!udc.port->ep_out[1].hw_open);
    TEST_CHECK(udc.port->ep_in[1].owner == NULL);
    TEST_CHECK(udc.port->ep_out[1].owner == NULL);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[1].dma));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[1].dma));

    /* Release Step 3 port_ref barrier -> family_reset() Step 4 stops HW once */
    os_typed_drain_leave(&priv->port_ref, &priv->lock);
    TEST_CHECK(test_thread_join(reset_th));
    TEST_CHECK(__atomic_load_n(&udc.stop_calls, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(__atomic_load_n(&udc.ep_abort_calls, __ATOMIC_ACQUIRE) ==
               aborts_before + 8u);
    TEST_CHECK(__atomic_load_n(&udc.ep_close_calls, __ATOMIC_ACQUIRE) ==
               closes_before + 2u);
    TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                               __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    for (ep = 0u; ep < udev_fcfg.max_endpoints; ep++)
      {
        TEST_CHECK(!udc.port->ep_in[ep].hw_open);
        TEST_CHECK(!udc.port->ep_out[ep].hw_open);
        TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[ep].dma));
        TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[ep].dma));
      }
  }

  /* -----------------------------------------------------------------------
   * Subtest 4 (R6-BUG-4):
   * UDC ISR upcalls while !port->soft_connected are immediately rejected
   * inside usb_dev_udc_isr_enter(), keeping ep_*_dma & setup_dma_map intact.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    usb_dev_sync_priv *priv;
    irqstate_t flags;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_open(udc.port, &fn.base, 0x01u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_tx(udc.port, 0x81u, tx_dma_buf, 16u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_rx(udc.port, 0x01u, rx_dma_buf, 16u).code == OS_OK);

    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_STOPPED);
    spin_unlock_irqrestore(&priv->lock, flags);

    os_usb_udc_on_ep_in_done(udc.port, 0x81u, 16u);
    os_usb_udc_on_ep_out_done(udc.port, 0x01u, 16u);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);
    os_usb_udc_on_ep_out_done(udc.port, 0x00u, 0u);
    memcpy(setup_dma_buf, k_get_status_dev, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    os_usb_udc_on_suspend(udc.port);
    os_usb_udc_on_resume(udc.port);
    os_usb_udc_on_disconnect(udc.port);

    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep_in[1].dma));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep_out[1].dma));
    TEST_CHECK(udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(__atomic_load_n(&fn.ep_in_done_calls, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&fn.ep_out_done_calls, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 1u);

    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_CONNECTED);
    spin_unlock_irqrestore(&priv->lock, flags);
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_in[1].dma));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep_out[1].dma));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
  }

  /* -----------------------------------------------------------------------
   * Subtest 5 (R6-BUG-5 + R6-BUG-8 connecting):
   * soft_connected == false & connecting == true during hw->ops->start(),
   * start() failure rollback, and os_device_irq_enable() failure rollback via
   * usb_dev_do_disconnect(port, false).
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    r6_usb_fn fn2;
    r6_usb_conn_ctx cctx;
    r6_usb_watcher_ctx wctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t conn_th;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&fn2, 0, sizeof(fn2));
    memset(&wctx, 0, sizeof(wctx));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    TEST_CHECK(nxsem_init(&udc.start_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&udc.start_release_sem, 0, 0) == 0);
    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    fn2.base.ops = &g_r6_usb_fn_ops;
    fn2.base.first_interface = 1u;
    fn2.base.interface_count = 1u;
    fn2.hw = &udc;
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);

    wctx.listener.on_event = r6_usb_on_event;
    TEST_CHECK(os_usb_dev_watch_device(&udev_desc,
                                       &wctx.listener,
                                       OS_USB_DEV_EV_CONNECTED |
                                       OS_USB_DEV_EV_DISCONNECTED,
                                       NULL).code ==
               OS_OK);

    /* Part 5a: hold inside hw->ops->start(), inject start() failure */
    __atomic_store_n(&udc.hold_in_start, true, __ATOMIC_RELEASE);
    udc.fail_start = true;
    cctx.udev_h = udev_h;
    TEST_CHECK(test_thread_start(&conn_th, r6_usb_conn_worker, &cctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&udc.start_entered_sem) == 0);

    TEST_CHECK(!udc.start_saw_soft_connected);
    TEST_CHECK(udc.start_saw_connecting);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STARTING);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_BUSY);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 0u);

    (void)nxsem_post(&udc.start_release_sem);
    TEST_CHECK(test_thread_join(conn_th));
    TEST_CHECK(cctx.res.code == OS_IO_ERROR);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(g_r6_clk_state.enable_calls == 1u);
    TEST_CHECK(g_r6_clk_state.disable_calls == 1u);
    TEST_CHECK(g_r6_irq_state.enable_calls == 0u);
    TEST_CHECK(wctx.callbacks == 0u);

    /* Part 5b: start() succeeds, os_device_irq_enable() fails -> full rollback
     * (irq_enabled == false so os_device_irq_disable is not called).
     */
    udc.fail_start = false;
    g_r6_irq_state.fail_enable = true;
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_UNAVAILABLE);
    TEST_CHECK(!udc.start_saw_soft_connected);
    TEST_CHECK(udc.start_saw_connecting);
    TEST_CHECK(g_r6_irq_state.saw_soft_connected_on_enable);
    TEST_CHECK(g_r6_irq_state.enable_calls == 1u);
    TEST_CHECK(g_r6_irq_state.disable_calls == 0u);
    TEST_CHECK(g_r6_clk_state.enable_calls == 2u);
    TEST_CHECK(g_r6_clk_state.disable_calls == 2u);
    TEST_CHECK(__atomic_load_n(&udc.stop_calls, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                               __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&fn.on_reset_calls, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_STOPPED);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(wctx.callbacks == 0u);

    /* Subsequent clean connect succeeds */
    g_r6_irq_state.fail_enable = false;
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_CONNECTED);
    TEST_CHECK(wctx.events_seen == OS_USB_DEV_EV_CONNECTED);
    TEST_CHECK(os_usb_dev_unwatch_device(&udev_desc,
                                         &wctx.listener).code == OS_OK);
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&udc.start_entered_sem);
    (void)nxsem_destroy(&udc.start_release_sem);
  }

  /* -----------------------------------------------------------------------
   * Subtest 6 (R6-BUG-6 & R6-BUG-7):
   * EP0 GET_STATUS / CLEAR_FEATURE / SET_FEATURE use locked guards (no HW
   * ep_stall / ep_is_stalled on closed endpoints), and ALL EP0 ep_abort paths
   * execute with priv->lock held.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

    /* os_usb_udc_on_reset EP0 ep_abort under priv->lock */
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    rt_usb_enter_address(udc.port, setup_dma_buf);
    memcpy(setup_dma_buf, k_set_cfg1, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);
    TEST_CHECK(usb_dev_state_load_acq(udc.port) == OS_USB_STATE_CONFIGURED);
    TEST_CHECK(udc.port->ep_in[1].hw_open);
    TEST_CHECK(!udc.port->ep_out[2].hw_open);

    /* GET_STATUS on open EP 0x81 vs closed EP 0x02 */
    memcpy(setup_dma_buf, k_get_status_ep81, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 2u);
    os_usb_udc_on_ep_out_done(udc.port, 0x00u, 0u);
    TEST_CHECK(udc.ep_is_stalled_calls == 1u);

    memcpy(setup_dma_buf, k_get_status_ep02, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.ep_is_stalled_closed_ep_calls == 0u);
    TEST_CHECK(udc.ep_is_stalled_calls == 1u);

    /* SET_FEATURE / CLEAR_FEATURE on open 0x81, EP0 0x00, closed 0x02 */
    memcpy(setup_dma_buf, k_set_halt_ep81, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);

    memcpy(setup_dma_buf, k_clr_halt_ep81, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);

    memcpy(setup_dma_buf, k_clr_halt_ep00, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);

    memcpy(setup_dma_buf, k_set_halt_ep02, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.ep_stall_closed_ep_calls == 0u);

    /* Preemptive SETUP during DATA_IN -> usb_ep0_handle_setup EP0 ep_abort */
    memcpy(setup_dma_buf, k_get_dev_desc, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_IN);
    memcpy(setup_dma_buf, k_get_dev_desc, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_IN);

    /* Premature Status OUT during DATA_IN -> usb_ep0_on_out_done EP0 ep_abort */
    os_usb_udc_on_ep_out_done(udc.port, 0x00u, 0u);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_IDLE);

    /* os_usb_udc_on_disconnect EP0 ep_abort under priv->lock */
    os_usb_udc_on_disconnect(udc.port);

    /* usb_dev_do_disconnect EP0 ep_abort under priv->lock before stop() */
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(udc.ep_abort_calls >= 9u);
    TEST_CHECK(udc.ep_stall_calls >= 5u);
    TEST_CHECK(udc.ep_is_stalled_calls == 1u);
    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.post_stop_active_hw_ops,
                               __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
  }

  /* -----------------------------------------------------------------------
   * Subtest 7 (R6-BUG-8):
   * register_function() guards for connected / resetting / unregistered /
   * uninitialized, plus binding_count blocking os_usb_dev_connect() during
   * fn->ops->bind() and clean unlink on bind() failure.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    r6_usb_fn fn2;
    r6_usb_reg_ctx rctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t reg_th;
    usb_dev_sync_priv *priv;
    irqstate_t flags;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&fn2, 0, sizeof(fn2));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc;
    fn2.base.ops = &g_r6_usb_fn_ops;
    fn2.base.first_interface = 1u;
    fn2.base.interface_count = 1u;
    fn2.hw = &udc;
    TEST_CHECK(nxsem_init(&fn.bind_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn.bind_release_sem, 0, 0) == 0);

    /* Uninitialized port -> OS_UNAVAILABLE */
    TEST_CHECK(os_usb_dev_register_function(&udev_inst.port, &fn.base).code ==
               OS_UNAVAILABLE);

    udc.base.ops = &g_r6_udc_dma_ops;
    udc.check_lock_held = true;
    udc.set_config_exited = true;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);

    /* Hold inside fn->ops->bind(): connect() serializes on lifecycle_lock
     * and fn is NOT inserted before bind() succeeds.
     */
    {
      r6_usb_conn_ctx cctx;
      test_thread_t conn_th;

      __atomic_store_n(&fn.hold_bind, true, __ATOMIC_RELEASE);
      fn.fail_bind = true;
      rctx.port = udc.port;
      rctx.fn = &fn.base;
      TEST_CHECK(test_thread_start(&reg_th, r6_usb_reg_worker, &rctx));
      TEST_CHECK(nxsem_wait_uninterruptible(&fn.bind_entered_sem) == 0);
      TEST_CHECK(udc.port->function_count == 0u);

      memset(&cctx, 0, sizeof(cctx));
      cctx.udev_h = udev_h;
      TEST_CHECK(test_thread_start(&conn_th, r6_usb_conn_worker, &cctx));
      test_sleep_ms(10u);
      TEST_CHECK(__atomic_load_n(&udc.start_calls, __ATOMIC_ACQUIRE) == 0u);

      (void)nxsem_post(&fn.bind_release_sem);
      TEST_CHECK(test_thread_join(reg_th));
      TEST_CHECK(test_thread_join(conn_th));
      TEST_CHECK(rctx.res.code == OS_IO_ERROR);
      TEST_CHECK(udc.port->function_count == 0u);
      TEST_CHECK(fn.base.parent == NULL);
      TEST_CHECK(cctx.res.code == OS_OK);
      TEST_CHECK(__atomic_load_n(&udc.start_calls, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    }

    /* Phase guards: RESETTING / UNINIT -> OS_UNAVAILABLE;
     * STARTING / STOPPING / CONNECTED -> OS_BUSY.
     */
    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_RESETTING);
    spin_unlock_irqrestore(&priv->lock, flags);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_UNAVAILABLE);
    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_STARTING);
    spin_unlock_irqrestore(&priv->lock, flags);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_BUSY);
    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_STOPPING);
    spin_unlock_irqrestore(&priv->lock, flags);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_BUSY);
    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_UNINIT);
    spin_unlock_irqrestore(&priv->lock, flags);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_UNAVAILABLE);
    flags = spin_lock_irqsave(&priv->lock);
    usb_dev_phase_store_rel(udc.port, OS_USB_DEV_PHASE_STOPPED);
    spin_unlock_irqrestore(&priv->lock, flags);

    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code ==
               OS_BUSY);
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn2.base).code == OS_OK);

    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&fn.bind_entered_sem);
    (void)nxsem_destroy(&fn.bind_release_sem);
  }

  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Round-7 Tiny USB Core Closure Regression Tests (R7-BUG-1 .. R7-BUG-5)
 * ========================================================================= */

typedef struct r7_udc_hw
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  sem_t              stall_entered_sem;
  sem_t              stall_release_sem;
  volatile bool      pause_in_ep81_clear_stall;
  uint16_t           fail_arm_setup_code;
  volatile uint32_t  arm_setup_calls;
  volatile uint32_t  arm_setup_inactive_dma_calls;
  volatile uintptr_t last_arm_setup_addr;
  volatile uint32_t  ep_abort_ep0_in_calls;
  volatile uint32_t  conn_gen_at_ep0_abort;
  volatile uint32_t  setup_dma_active_at_ep0_abort;
  volatile uint32_t  ep_stall_calls;
  volatile uint32_t  unlocked_hw_ops;
} r7_udc_hw;

static void r7_udc_check_locked(r7_udc_hw *m)
{
  if (m->port != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(m->port);
      if (!r6_spinlock_is_held(&priv->lock))
        {
          __atomic_fetch_add(&m->unlocked_hw_ops, 1u, __ATOMIC_RELAXED);
        }
    }
}

static os_result r7_udc_start(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  (void)hw;
  (void)setup_dma;
  return OS_RESULT_OK;
}

static void r7_udc_stop(os_usb_udc_backend *hw)
{
  (void)hw;
}

static os_result r7_udc_set_address(os_usb_udc_backend *hw, uint8_t addr)
{
  (void)hw;
  (void)addr;
  return OS_RESULT_OK;
}

static os_result r7_udc_arm_setup(os_usb_udc_backend *hw, uintptr_t setup_dma)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  r7_udc_check_locked(m);
  __atomic_fetch_add(&m->arm_setup_calls, 1u, __ATOMIC_RELAXED);
  __atomic_store_n(&m->last_arm_setup_addr, setup_dma, __ATOMIC_RELEASE);
  if (m->port != NULL && m->port->use_dma &&
      (!os_dma_mapping_is_active(&m->port->setup_dma_map) ||
       !os_dma_mapping_is_active(&m->port->ep0_dma_map) ||
       setup_dma != m->port->setup_dma_addr))
    {
      __atomic_fetch_add(&m->arm_setup_inactive_dma_calls, 1u,
                         __ATOMIC_RELAXED);
    }
  if (m->fail_arm_setup_code != 0u)
    {
      return os_typed_res(m->fail_arm_setup_code, OS_DOMAIN_USB, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result r7_udc_ep_open(os_usb_udc_backend *hw,
                                uint8_t ep_addr,
                                os_usb_ep_type type,
                                uint16_t mps)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  (void)ep_addr;
  (void)type;
  (void)mps;
  r7_udc_check_locked(m);
  return OS_RESULT_OK;
}

static void r7_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  (void)ep_addr;
  r7_udc_check_locked(m);
}

static os_result r7_udc_ep_stall(os_usb_udc_backend *hw,
                                 uint8_t ep_addr,
                                 bool stall)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  r7_udc_check_locked(m);
  __atomic_fetch_add(&m->ep_stall_calls, 1u, __ATOMIC_RELAXED);
  if (ep_addr == 0x81u && !stall &&
      __atomic_exchange_n(&m->pause_in_ep81_clear_stall, false,
                          __ATOMIC_ACQ_REL))
    {
      /* Open the exact preemption window between rt_usb_ep_stall()
       * releasing priv->lock and ep0_handle_feature() re-acquiring it.
       */
      usb_dev_sync_priv *priv = usb_dev_priv(m->port);
      spin_unlock_irqrestore(&priv->lock, 0u);
      (void)nxsem_post(&m->stall_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->stall_release_sem);
      (void)spin_lock_irqsave(&priv->lock);
    }
  return OS_RESULT_OK;
}

static bool r7_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  (void)ep_addr;
  r7_udc_check_locked(m);
  return false;
}

static os_result r7_udc_ep_tx_dma(os_usb_udc_backend *hw,
                                  uint8_t ep_in,
                                  uintptr_t dma_addr,
                                  uint32_t len)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  (void)ep_in;
  (void)dma_addr;
  (void)len;
  r7_udc_check_locked(m);
  return OS_RESULT_OK;
}

static os_result r7_udc_ep_rx_dma(os_usb_udc_backend *hw,
                                  uint8_t ep_out,
                                  uintptr_t dma_addr,
                                  uint32_t max_len)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  (void)ep_out;
  (void)dma_addr;
  (void)max_len;
  r7_udc_check_locked(m);
  return OS_RESULT_OK;
}

static void r7_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  r7_udc_hw *m = OS_CONTAINER_OF(hw, r7_udc_hw, base);
  r7_udc_check_locked(m);
  if (ep_addr == os_usb_ep_addr_in(0u) && m->port != NULL)
    {
      __atomic_fetch_add(&m->ep_abort_ep0_in_calls, 1u, __ATOMIC_RELAXED);
      __atomic_store_n(&m->conn_gen_at_ep0_abort,
                       m->port->ep0_gen,
                       __ATOMIC_RELEASE);
      __atomic_store_n(&m->setup_dma_active_at_ep0_abort,
                       os_dma_mapping_is_active(&m->port->setup_dma_map)
                         ? 1u : 0u,
                       __ATOMIC_RELEASE);
    }
}

static const os_usb_udc_backend_ops g_r7_udc_dma_ops =
{
  .start         = r7_udc_start,
  .stop          = r7_udc_stop,
  .set_address   = r7_udc_set_address,
  .ep0_arm_setup = r7_udc_arm_setup,
  .ep_open       = r7_udc_ep_open,
  .ep_close      = r7_udc_ep_close,
  .ep_stall      = r7_udc_ep_stall,
  .ep_is_stalled = r7_udc_ep_is_stalled,
  .ep_tx_dma     = r7_udc_ep_tx_dma,
  .ep_rx_dma     = r7_udc_ep_rx_dma,
  .ep_abort      = r7_udc_ep_abort
};

typedef struct r7_usb_fn
{
  os_usb_function      base;
  uint32_t             magic;
  volatile uint32_t   *clear_halt_counter;
  sem_t                bind_entered_sem;
  sem_t                bind_release_sem;
  sem_t                reset_entered_sem;
  sem_t                reset_release_sem;
  volatile bool        hold_bind;
  volatile bool        fail_bind;
  volatile bool        bind_exited;
  volatile bool        hold_on_reset;
  volatile uint32_t    bind_calls;
  volatile uint32_t    on_reset_calls;
  volatile uint32_t    class_setup_calls;
  os_usb_setup_packet  last_setup;
} r7_usb_fn;

static os_result r7_usb_fn_bind(os_usb_function *fn, os_usb_dev_port *parent)
{
  r7_usb_fn *f = OS_CONTAINER_OF(fn, r7_usb_fn, base);
  bool fail;
  (void)parent;
  __atomic_fetch_add(&f->bind_calls, 1u, __ATOMIC_RELAXED);
  if (__atomic_exchange_n(&f->hold_bind, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->bind_entered_sem);
      (void)nxsem_wait_uninterruptible(&f->bind_release_sem);
    }
  /* Dereference heap-owned fields right before exit so ASan catches early free */
  if (f->magic != 0x5237464Eu)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }
  fail = __atomic_load_n(&f->fail_bind, __ATOMIC_ACQUIRE);
  __atomic_store_n(&f->bind_exited, true, __ATOMIC_RELEASE);
  return fail ? os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u)
              : OS_RESULT_OK;
}

static os_result r7_usb_fn_set_config(os_usb_function *fn,
                                      bool active,
                                      os_usb_speed speed)
{
  (void)speed;
  if (!active)
    {
      return OS_RESULT_OK;
    }
  return rt_usb_ep_open(fn->parent, fn, 0x81u,
                            OS_USB_EP_TYPE_BULK, 64u);
}

static os_result r7_usb_fn_class_setup(os_usb_function *fn,
                                       const os_usb_setup_packet *setup,
                                       uint8_t *data,
                                       uint32_t data_len,
                                       uint32_t *out_len)
{
  r7_usb_fn *f = OS_CONTAINER_OF(fn, r7_usb_fn, base);
  (void)data;
  (void)data_len;
  f->last_setup = *setup;
  __atomic_fetch_add(&f->class_setup_calls, 1u, __ATOMIC_RELAXED);
  if (out_len != NULL)
    {
      *out_len = 0u;
    }
  return OS_RESULT_OK;
}

static void r7_usb_fn_on_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  r7_usb_fn *f = OS_CONTAINER_OF(fn, r7_usb_fn, base);
  (void)ep_addr;
  if (f->magic != 0u && f->clear_halt_counter != NULL)
    {
      __atomic_fetch_add(f->clear_halt_counter, 1u, __ATOMIC_RELAXED);
    }
}

static void r7_usb_fn_on_reset(os_usb_function *fn)
{
  r7_usb_fn *f = OS_CONTAINER_OF(fn, r7_usb_fn, base);
  __atomic_fetch_add(&f->on_reset_calls, 1u, __ATOMIC_RELAXED);
  if (__atomic_exchange_n(&f->hold_on_reset, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&f->reset_entered_sem);
      (void)nxsem_wait_uninterruptible(&f->reset_release_sem);
    }
}

static const os_usb_function_ops g_r7_usb_fn_ops =
{
  .bind             = r7_usb_fn_bind,
  .set_config       = r7_usb_fn_set_config,
  .class_setup      = r7_usb_fn_class_setup,
  .on_ep_clear_halt = r7_usb_fn_on_ep_clear_halt,
  .on_reset         = r7_usb_fn_on_reset
};

static test_thread_ret_t TEST_THREAD_CALL r7_family_reset_worker(void *arg)
{
  (void)arg;
  os_usb_dev_family_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct r7_disc_only_ctx
{
  os_usb_dev udev_h;
  os_result  res;
} r7_disc_only_ctx;

static test_thread_ret_t TEST_THREAD_CALL r7_disc_only_worker(void *arg)
{
  r7_disc_only_ctx *ctx = (r7_disc_only_ctx *)arg;
  ctx->res = os_usb_dev_disconnect(ctx->udev_h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct r7_udc_event_ctx
{
  os_usb_dev_port *port;
  bool             do_disconnect;
} r7_udc_event_ctx;

static test_thread_ret_t TEST_THREAD_CALL r7_udc_event_worker(void *arg)
{
  r7_udc_event_ctx *ctx = (r7_udc_event_ctx *)arg;
  if (ctx->do_disconnect)
    {
      os_usb_udc_on_disconnect(ctx->port);
    }
  else
    {
      os_usb_udc_on_reset(ctx->port, OS_USB_SPEED_FULL);
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r7_rearm_stress_ctx
{
  os_usb_dev_port *port;
  bool             do_release;
  uint32_t         iters;
} r7_rearm_stress_ctx;

static test_thread_ret_t TEST_THREAD_CALL r7_rearm_stress_worker(void *arg)
{
  r7_rearm_stress_ctx *ctx = (r7_rearm_stress_ctx *)arg;
  uint32_t i;
  for (i = 0u; i < ctx->iters; i++)
    {
      if (ctx->do_release)
        {
          os_usb_udc_on_reset(ctx->port, OS_USB_SPEED_FULL);
        }
      else
        {
          (void)usb_dev_arm_setup(ctx->port);
        }
    }
  return TEST_THREAD_RET_ZERO;
}

typedef struct r7_unreg_flag_ctx
{
  os_usb_dev_port *port;
  r7_usb_fn       *fn;
  bool             reregister_after;
  os_result        unreg_res;
  os_result        rereg_res;
  volatile bool    unreg_done;
} r7_unreg_flag_ctx;

static test_thread_ret_t TEST_THREAD_CALL r7_unreg_flag_worker(void *arg)
{
  r7_unreg_flag_ctx *ctx = (r7_unreg_flag_ctx *)arg;
  ctx->unreg_res = os_usb_dev_unregister_function(ctx->port, &ctx->fn->base);
  __atomic_store_n(&ctx->unreg_done, true, __ATOMIC_RELEASE);
  if (ctx->reregister_after &&
      (ctx->unreg_res.code == OS_OK || ctx->unreg_res.code == OS_NOT_FOUND))
    {
      __atomic_store_n(&ctx->fn->fail_bind, false, __ATOMIC_RELEASE);
      ctx->rereg_res = os_usb_dev_register_function(ctx->port, &ctx->fn->base);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_r7_usb_dev_r7_bugs_1_to_5(void)
{
  static _Alignas(64) uint8_t dma_pool[512];
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static os_resource udev_resources[2];
  static r7_udc_hw udc;
  static const uint8_t k_set_cfg1[8] =
  {
    0x00u, OS_USB_REQ_SET_CONFIGURATION, 0x01u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_clr_halt_ep81[8] =
  {
    0x02u, OS_USB_REQ_CLEAR_FEATURE, OS_USB_FEAT_ENDPOINT_HALT, 0x00u,
    0x81u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_class_out_if0_16b[8] =
  {
    0x21u, 0x20u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x10u, 0x00u
  };
  static const uint8_t k_class_out_if0_128b[8] =
  {
    0x21u, 0x31u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x80u, 0x00u
  };
  static const uint8_t k_bogus_chunk0_setup[8] =
  {
    0x21u, 0xAAu, 0x11u, 0x22u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_bogus_setup_buf_pkt[8] =
  {
    0x21u, 0xEEu, 0x77u, 0x66u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_real_setup2_at_64[8] =
  {
    0x21u, 0x5Bu, 0x34u, 0x12u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_real_setup3_at_72[8] =
  {
    0x21u, 0x6Cu, 0x78u, 0x56u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  os_memory_window win;
  os_memory_topology topo;
  uint8_t *setup_dma_buf = &dma_pool[0];
  uint8_t *ep0_buf = &dma_pool[128];

  os_dma_reset();
  memset(&win, 0, sizeof(win));
  memset(&topo, 0, sizeof(topo));
  win.name = "USB_R7_CLOSURE_DMA";
  win.cpu_base = (uintptr_t)dma_pool;
  win.dma_base = (uintptr_t)dma_pool + (uintptr_t)0x10000u;
  win.size = sizeof(dma_pool);
  win.master_mask = UINT64_C(1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_NONE;
  topo.windows = &win;
  topo.window_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = ep0_buf;
  udev_fcfg.ep0_buf_bytes = 256u;
  udev_fcfg.setup_dma_buf = setup_dma_buf;
  udev_fcfg.setup_dma_buf_bytes = 64u;
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.tx_master_id = 0u;
  udev_fcfg.dma.rx_master_id = 0u;
  udev_fcfg.dma.tx_align_bytes = 4u;
  udev_fcfg.dma.rx_align_bytes = 4u;
  udev_fcfg.max_endpoints = 8u;

  udev_resources[0].kind = OS_RESOURCE_CLOCK;
  udev_resources[0].provider = &g_r6_mock_clk_provider.base;
  udev_resources[0].config = NULL;
  udev_resources[0].config_size = 0u;
  udev_resources[1].kind = OS_RESOURCE_IRQ;
  udev_resources[1].provider = &g_r6_mock_irq_provider.base;
  udev_resources[1].config = NULL;
  udev_resources[1].config_size = 0u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_r7_closure";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.resources = udev_resources;
  udev_desc.resource_count = 2u;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  /* -----------------------------------------------------------------------
   * Subtest A (R7-BUG-1):
   * CLEAR_FEATURE(ENDPOINT_HALT, 0x81) paused right after hw->ops->ep_stall()
   * raced against:
   *   (A1) family_reset() (resetting=true) + unregister_function() + free(fn)
   *   (A2) os_usb_dev_disconnect() (soft_connected=false)
   * -> on_ep_clear_halt MUST NOT be called, zero ASan heap-use-after-free.
   * ----------------------------------------------------------------------- */
  {
    volatile uint32_t clear_halt_calls = 0u;
    r7_usb_fn *fn;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    r6_usb_setup_ctx sctx;
    r7_disc_only_ctx dctx;
    test_thread_t setup_th;
    test_thread_t reset_th;
    test_thread_t disc_th;
    usb_dev_sync_priv *priv;
    uint32_t spins;
    bool observed = false;

    /* Part A1 */
    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&udc.stall_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&udc.stall_release_sem, 0, 0) == 0);

    udc.base.ops = &g_r7_udc_dma_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;

    fn = (r7_usb_fn *)malloc(sizeof(r7_usb_fn));
    TEST_CHECK(fn != NULL);
    memset(fn, 0, sizeof(*fn));
    fn->base.ops = &g_r7_usb_fn_ops;
    fn->base.first_interface = 0u;
    fn->base.interface_count = 1u;
    fn->magic = 0x5237464Eu;
    fn->clear_halt_counter = &clear_halt_calls;

    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn->base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    rt_usb_enter_address(udc.port, setup_dma_buf);
    memcpy(setup_dma_buf, k_set_cfg1, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);
    TEST_CHECK(usb_dev_state_load_acq(udc.port) == OS_USB_STATE_CONFIGURED);
    TEST_CHECK(udc.port->ep_in[1].hw_open);
    TEST_CHECK(udc.port->ep_in[1].owner == &fn->base);

    __atomic_store_n(&udc.pause_in_ep81_clear_stall, true, __ATOMIC_RELEASE);
    sctx.port = udc.port;
    sctx.setup_dma_buf = setup_dma_buf;
    memcpy(sctx.setup_pkt, k_clr_halt_ep81, 8u);
    TEST_CHECK(test_thread_start(&setup_th, r6_usb_setup_worker, &sctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&udc.stall_entered_sem) == 0);

    TEST_CHECK(test_thread_start(&reset_th, r7_family_reset_worker, NULL));
    for (spins = 0u; spins < 20000u; spins++)
      {
        irqstate_t flags = spin_lock_irqsave(&priv->lock);
        observed =
          (usb_dev_phase_load_rlx(udc.port) == OS_USB_DEV_PHASE_RESETTING);
        spin_unlock_irqrestore(&priv->lock, flags);
        if (observed)
          {
            break;
          }
        os_typed_sleep_us(100u);
      }
    TEST_CHECK(observed);

    /* v3 Invariant I4: unregister_function() during RESETTING drains bus_ref
     * before returning so caller can safely free(fn) with zero UAF.
     */
    {
      r7_unreg_flag_ctx uctx;
      test_thread_t unreg_th;

      memset(&uctx, 0, sizeof(uctx));
      uctx.port = udc.port;
      uctx.fn = fn;
      TEST_CHECK(test_thread_start(&unreg_th, r7_unreg_flag_worker, &uctx));
      test_sleep_ms(10u);
      TEST_CHECK(!__atomic_load_n(&uctx.unreg_done, __ATOMIC_ACQUIRE));

      (void)nxsem_post(&udc.stall_release_sem);
      TEST_CHECK(test_thread_join(unreg_th));
      TEST_CHECK(uctx.unreg_res.code == OS_OK ||
                 uctx.unreg_res.code == OS_UNAVAILABLE);
      fn->magic = 0xDEAD5237u;
      free(fn);
      fn = NULL;
    }

    TEST_CHECK(test_thread_join(setup_th));
    TEST_CHECK(test_thread_join(reset_th));
    TEST_CHECK(usb_dev_phase_load_acq(udc.port) == OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(__atomic_load_n(&clear_halt_calls, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    (void)nxsem_destroy(&udc.stall_entered_sem);
    (void)nxsem_destroy(&udc.stall_release_sem);

    /* Part A2: os_usb_dev_disconnect() clears soft_connected mid-CLEAR_FEATURE */
    observed = false;
    clear_halt_calls = 0u;
    udev_h = OS_USB_DEV_INVALID;

    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&udc.stall_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&udc.stall_release_sem, 0, 0) == 0);

    udc.base.ops = &g_r7_udc_dma_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;

    fn = (r7_usb_fn *)malloc(sizeof(r7_usb_fn));
    TEST_CHECK(fn != NULL);
    memset(fn, 0, sizeof(*fn));
    fn->base.ops = &g_r7_usb_fn_ops;
    fn->base.first_interface = 0u;
    fn->base.interface_count = 1u;
    fn->magic = 0x5237464Eu;
    fn->clear_halt_counter = &clear_halt_calls;

    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn->base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    rt_usb_enter_address(udc.port, setup_dma_buf);
    memcpy(setup_dma_buf, k_set_cfg1, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);

    __atomic_store_n(&udc.pause_in_ep81_clear_stall, true, __ATOMIC_RELEASE);
    sctx.port = udc.port;
    sctx.setup_dma_buf = setup_dma_buf;
    memcpy(sctx.setup_pkt, k_clr_halt_ep81, 8u);
    TEST_CHECK(test_thread_start(&setup_th, r6_usb_setup_worker, &sctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&udc.stall_entered_sem) == 0);

    memset(&dctx, 0, sizeof(dctx));
    dctx.udev_h = udev_h;
    TEST_CHECK(test_thread_start(&disc_th, r7_disc_only_worker, &dctx));
    for (spins = 0u; spins < 20000u; spins++)
      {
        irqstate_t flags = spin_lock_irqsave(&priv->lock);
        observed = !usb_dev_is_connected_locked(udc.port);
        spin_unlock_irqrestore(&priv->lock, flags);
        if (observed)
          {
            break;
          }
        os_typed_sleep_us(100u);
      }
    TEST_CHECK(observed);

    (void)nxsem_post(&udc.stall_release_sem);
    TEST_CHECK(test_thread_join(setup_th));
    TEST_CHECK(test_thread_join(disc_th));
    TEST_CHECK(dctx.res.code == OS_OK);
    TEST_CHECK(__atomic_load_n(&clear_halt_calls, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn->base).code ==
               OS_OK);
    free(fn);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&udc.stall_entered_sem);
    (void)nxsem_destroy(&udc.stall_release_sem);
  }

  /* -----------------------------------------------------------------------
   * Subtest B (R7-BUG-2):
   *   (b1) conn_generation bumped in FIRST priv->lock section before
   *        usb_dev_release_setup_dma() in both on_reset and on_disconnect,
   *        stale rearm_setup_gen rejected, and on_reset preempted mid-reset
   *        by on_disconnect does NOT rearm setup DMA on detached port.
   *        Also stress rearm_setup() vs release_setup_dma() on same conn_gen.
   *   (b2) Multi-threaded stress racing unregister_function(DATA_OUT) vs
   *        os_usb_udc_on_disconnect() and os_usb_udc_on_reset().
   * ----------------------------------------------------------------------- */
  {
    r7_usb_fn fn;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    uint32_t gen0;
    uint32_t gen1;
    uint32_t gen2;
    uint32_t arm_before;
    uint32_t iter;
    r7_udc_event_ctx ev_ctx;
    test_thread_t ev_th;
    r7_rearm_stress_ctx rs_rearm;
    r7_rearm_stress_ctx rs_rel;
    test_thread_t rs_th1;
    test_thread_t rs_th2;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&fn.reset_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn.reset_release_sem, 0, 0) == 0);

    udc.base.ops = &g_r7_udc_dma_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r7_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.magic = 0x5237464Eu;
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(!udc.port->ep0_setup_armed);

    /* (b1a) on_reset keeps persistent setup_dma pinned & advances ep0_gen */
    gen0 = udc.port->ep0_gen;
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(__atomic_load_n(&udc.setup_dma_active_at_ep0_abort,
                               __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(udc.port->ep0_gen == gen0 + 1u);
    TEST_CHECK(udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));

    /* (b1b) on_reset preempted inside fn->on_reset by on_disconnect */
    gen1 = udc.port->ep0_gen + 1u;
    __atomic_store_n(&fn.hold_on_reset, true, __ATOMIC_RELEASE);
    ev_ctx.port = udc.port;
    ev_ctx.do_disconnect = false;
    TEST_CHECK(test_thread_start(&ev_th, r7_udc_event_worker, &ev_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn.reset_entered_sem) == 0);
    TEST_CHECK(udc.port->ep0_gen == gen1);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));

    os_usb_udc_on_disconnect(udc.port);
    gen2 = gen1 + 1u;
    TEST_CHECK(udc.port->ep0_gen == gen2);
    TEST_CHECK(usb_dev_state_load_acq(udc.port) == OS_USB_STATE_DETACHED);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));

    arm_before = __atomic_load_n(&udc.arm_setup_calls, __ATOMIC_ACQUIRE);
    (void)nxsem_post(&fn.reset_release_sem);
    TEST_CHECK(test_thread_join(ev_th));
    TEST_CHECK(__atomic_load_n(&udc.arm_setup_calls,
                               __ATOMIC_ACQUIRE) == arm_before);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(usb_dev_state_load_acq(udc.port) == OS_USB_STATE_DETACHED);

    /* (b1c) on_disconnect keeps persistent DMA pinned, clears armed, bumps gen */
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    TEST_CHECK(udc.port->ep0_setup_armed);
    gen0 = udc.port->ep0_gen;
    os_usb_udc_on_disconnect(udc.port);
    TEST_CHECK(__atomic_load_n(&udc.setup_dma_active_at_ep0_abort,
                               __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(udc.port->ep0_gen == gen0 + 1u);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));

    /* (b1d) Concurrent usb_dev_arm_setup vs on_reset with persistent DMA */
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    rs_rearm.port = udc.port;
    rs_rearm.do_release = false;
    rs_rearm.iters = 200u;
    rs_rel.port = udc.port;
    rs_rel.do_release = true;
    rs_rel.iters = 200u;
    TEST_CHECK(test_thread_start(&rs_th1, r7_rearm_stress_worker, &rs_rearm));
    TEST_CHECK(test_thread_start(&rs_th2, r7_rearm_stress_worker, &rs_rel));
    TEST_CHECK(test_thread_join(rs_th1));
    TEST_CHECK(test_thread_join(rs_th2));
    TEST_CHECK(__atomic_load_n(&udc.arm_setup_inactive_dma_calls,
                               __ATOMIC_ACQUIRE) == 0u);

    /* (b2) Multi-threaded stress: Disconnect-First unregister(DATA_OUT) vs
     * on_disconnect / on_reset always ends STOPPED with all DMA released.
     */
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn.base).code ==
               OS_OK);
    for (iter = 0u; iter < 32u; iter++)
      {
        r6_usb_reg_ctx unreg_ctx;
        test_thread_t unreg_th;
        bool is_disc = ((iter & 1u) == 0u);

        TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code ==
                   OS_OK);
        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
        rt_usb_enter_configured(udc.port, setup_dma_buf);
        memcpy(setup_dma_buf, k_class_out_if0_16b, 8u);
        os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
        TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);

        unreg_ctx.port = udc.port;
        unreg_ctx.fn = &fn.base;
        ev_ctx.port = udc.port;
        ev_ctx.do_disconnect = is_disc;
        TEST_CHECK(test_thread_start(&unreg_th, r6_usb_unreg_worker,
                                     &unreg_ctx));
        TEST_CHECK(test_thread_start(&ev_th, r7_udc_event_worker, &ev_ctx));
        TEST_CHECK(test_thread_join(unreg_th));
        TEST_CHECK(test_thread_join(ev_th));
        TEST_CHECK(unreg_ctx.res.code == OS_OK);
        TEST_CHECK(__atomic_load_n(&udc.arm_setup_inactive_dma_calls,
                                   __ATOMIC_ACQUIRE) == 0u);
        TEST_CHECK(usb_dev_phase_load_acq(udc.port) ==
                   OS_USB_DEV_PHASE_STOPPED);
        TEST_CHECK(usb_dev_state_load_acq(udc.port) == OS_USB_STATE_DETACHED);
        TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_IDLE);
        TEST_CHECK(udc.port->ep0_out_fn == NULL);
        TEST_CHECK(!udc.port->ep0_setup_armed);
        TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
        TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
        TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
      }

    TEST_CHECK(__atomic_load_n(&udc.unlocked_hw_ops, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&fn.reset_entered_sem);
    (void)nxsem_destroy(&fn.reset_release_sem);
  }

  /* -----------------------------------------------------------------------
   * Subtest C (R7-BUG-3, v3 Option B persistent setup_dma_map):
   * When ep0_arm_setup() returns OS_BUSY or OS_IO_ERROR, persistent
   * setup_dma_map MUST remain active at unchanged setup_dma_addr and
   * ep0_setup_armed MUST stay false.
   * ----------------------------------------------------------------------- */
  {
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    uintptr_t addr_before;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    udc.base.ops = &g_r7_udc_dma_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    g_r6_irq_state.port = udc.port;

    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(!udc.port->ep0_setup_armed);
    addr_before = udc.port->setup_dma_addr;

    udc.fail_arm_setup_code = OS_BUSY;
    TEST_CHECK(usb_dev_arm_setup(udc.port).code == OS_BUSY);
    udc.fail_arm_setup_code = 0u;
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(udc.port->setup_dma_addr == addr_before);

    udc.fail_arm_setup_code = OS_IO_ERROR;
    TEST_CHECK(usb_dev_arm_setup(udc.port).code == OS_IO_ERROR);
    udc.fail_arm_setup_code = 0u;
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(udc.port->setup_dma_addr == addr_before);

    TEST_CHECK(usb_dev_arm_setup(udc.port).code == OS_OK);
    TEST_CHECK(udc.port->ep0_setup_armed);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->setup_dma_map));

    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(!udc.port->ep0_setup_armed);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
  }

  /* -----------------------------------------------------------------------
   * Subtest D (R7-BUG-4, v3 bind-before-insert + lifecycle_lock):
   *   (d1) unregister_function() serializes behind in-flight bind() via
   *        lifecycle_lock, allowing immediate free(fn) with 0 ASan UAF.
   *   (d2) failing bind() never inserts fn into port->functions[] (zero
   *        rollback unlink), so concurrent unregister returns OS_NOT_FOUND
   *        and fresh fn2 / same-pointer fn1 registration succeeds cleanly.
   * ----------------------------------------------------------------------- */
  {
    r7_usb_fn *fn1;
    r7_usb_fn fn2;
    r6_usb_reg_ctx reg_ctx;
    r6_usb_reg_ctx reg2_ctx;
    r7_unreg_flag_ctx uctx;
    test_thread_t reg_th;
    test_thread_t reg2_th;
    test_thread_t unreg_th;
    usb_dev_sync_priv *priv;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));

    udc.base.ops = &g_r7_udc_dma_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;

    /* (d1) unregister blocks until bind() completes, then immediate free(fn) */
    fn1 = (r7_usb_fn *)malloc(sizeof(r7_usb_fn));
    TEST_CHECK(fn1 != NULL);
    memset(fn1, 0, sizeof(*fn1));
    fn1->base.ops = &g_r7_usb_fn_ops;
    fn1->base.first_interface = 0u;
    fn1->base.interface_count = 1u;
    fn1->magic = 0x5237464Eu;
    TEST_CHECK(nxsem_init(&fn1->bind_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn1->bind_release_sem, 0, 0) == 0);
    __atomic_store_n(&fn1->hold_bind, true, __ATOMIC_RELEASE);

    reg_ctx.port = udc.port;
    reg_ctx.fn = &fn1->base;
    TEST_CHECK(test_thread_start(&reg_th, r6_usb_reg_worker, &reg_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn1->bind_entered_sem) == 0);
    TEST_CHECK(udc.port->function_count == 0u);
    TEST_CHECK(priv->port_ref.count == 1u);

    memset(&uctx, 0, sizeof(uctx));
    uctx.port = udc.port;
    uctx.fn = fn1;
    TEST_CHECK(test_thread_start(&unreg_th, r7_unreg_flag_worker, &uctx));
    test_sleep_ms(10u);
    TEST_CHECK(!__atomic_load_n(&uctx.unreg_done, __ATOMIC_ACQUIRE));
    TEST_CHECK(!__atomic_load_n(&fn1->bind_exited, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&fn1->bind_release_sem);
    TEST_CHECK(test_thread_join(unreg_th));
    TEST_CHECK(uctx.unreg_res.code == OS_OK);
    TEST_CHECK(__atomic_load_n(&fn1->bind_exited, __ATOMIC_ACQUIRE));
    (void)nxsem_destroy(&fn1->bind_entered_sem);
    (void)nxsem_destroy(&fn1->bind_release_sem);
    fn1->magic = 0xDEAD5237u;
    free(fn1);
    fn1 = NULL;

    TEST_CHECK(test_thread_join(reg_th));
    TEST_CHECK(reg_ctx.res.code == OS_OK);
    TEST_CHECK(udc.port->function_count == 0u);
    TEST_CHECK(priv->bus_ref.count == 0u);
    TEST_CHECK(priv->port_ref.count == 0u);

    /* (d2a) Failing bind() vs concurrent unregister + fresh fn2 on same iface */
    fn1 = (r7_usb_fn *)malloc(sizeof(r7_usb_fn));
    TEST_CHECK(fn1 != NULL);
    memset(fn1, 0, sizeof(*fn1));
    fn1->base.ops = &g_r7_usb_fn_ops;
    fn1->base.first_interface = 0u;
    fn1->base.interface_count = 1u;
    fn1->magic = 0x5237464Eu;
    TEST_CHECK(nxsem_init(&fn1->bind_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn1->bind_release_sem, 0, 0) == 0);
    __atomic_store_n(&fn1->hold_bind, true, __ATOMIC_RELEASE);
    __atomic_store_n(&fn1->fail_bind, true, __ATOMIC_RELEASE);

    memset(&fn2, 0, sizeof(fn2));
    fn2.base.ops = &g_r7_usb_fn_ops;
    fn2.base.first_interface = 0u;
    fn2.base.interface_count = 1u;
    fn2.magic = 0x5237464Eu;

    reg_ctx.port = udc.port;
    reg_ctx.fn = &fn1->base;
    TEST_CHECK(test_thread_start(&reg_th, r6_usb_reg_worker, &reg_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn1->bind_entered_sem) == 0);

    memset(&uctx, 0, sizeof(uctx));
    uctx.port = udc.port;
    uctx.fn = fn1;
    reg2_ctx.port = udc.port;
    reg2_ctx.fn = &fn2.base;
    TEST_CHECK(test_thread_start(&unreg_th, r7_unreg_flag_worker, &uctx));
    TEST_CHECK(test_thread_start(&reg2_th, r6_usb_reg_worker, &reg2_ctx));
    test_sleep_ms(10u);
    TEST_CHECK(!__atomic_load_n(&uctx.unreg_done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&fn1->bind_release_sem);
    TEST_CHECK(test_thread_join(reg_th));
    TEST_CHECK(test_thread_join(unreg_th));
    TEST_CHECK(test_thread_join(reg2_th));
    TEST_CHECK(reg_ctx.res.code == OS_IO_ERROR);
    TEST_CHECK(uctx.unreg_res.code == OS_NOT_FOUND);
    TEST_CHECK(reg2_ctx.res.code == OS_OK);
    TEST_CHECK(udc.port->function_count == 1u);
    TEST_CHECK(udc.port->functions[0] == &fn2.base);
    TEST_CHECK(fn2.base.parent == udc.port);
    TEST_CHECK(fn1->base.parent == NULL);
    TEST_CHECK(priv->bus_ref.count == 0u);
    TEST_CHECK(priv->port_ref.count == 0u);
    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn2.base).code ==
               OS_OK);
    (void)nxsem_destroy(&fn1->bind_entered_sem);
    (void)nxsem_destroy(&fn1->bind_release_sem);
    free(fn1);
    fn1 = NULL;

    /* (d2b) Failing bind() vs unregister + immediate same-pointer re-register */
    fn1 = (r7_usb_fn *)malloc(sizeof(r7_usb_fn));
    TEST_CHECK(fn1 != NULL);
    memset(fn1, 0, sizeof(*fn1));
    fn1->base.ops = &g_r7_usb_fn_ops;
    fn1->base.first_interface = 0u;
    fn1->base.interface_count = 1u;
    fn1->magic = 0x5237464Eu;
    TEST_CHECK(nxsem_init(&fn1->bind_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn1->bind_release_sem, 0, 0) == 0);
    __atomic_store_n(&fn1->hold_bind, true, __ATOMIC_RELEASE);
    __atomic_store_n(&fn1->fail_bind, true, __ATOMIC_RELEASE);

    reg_ctx.port = udc.port;
    reg_ctx.fn = &fn1->base;
    TEST_CHECK(test_thread_start(&reg_th, r6_usb_reg_worker, &reg_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn1->bind_entered_sem) == 0);

    memset(&uctx, 0, sizeof(uctx));
    uctx.port = udc.port;
    uctx.fn = fn1;
    uctx.reregister_after = true;
    TEST_CHECK(test_thread_start(&unreg_th, r7_unreg_flag_worker, &uctx));
    test_sleep_ms(10u);
    TEST_CHECK(!__atomic_load_n(&uctx.unreg_done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&fn1->bind_release_sem);
    TEST_CHECK(test_thread_join(reg_th));
    TEST_CHECK(test_thread_join(unreg_th));
    TEST_CHECK(reg_ctx.res.code == OS_IO_ERROR);
    TEST_CHECK(uctx.unreg_res.code == OS_NOT_FOUND);
    TEST_CHECK(uctx.rereg_res.code == OS_OK);
    TEST_CHECK(udc.port->function_count == 1u);
    TEST_CHECK(udc.port->functions[0] == &fn1->base);
    TEST_CHECK(fn1->base.parent == udc.port);
    TEST_CHECK(__atomic_load_n(&fn1->bind_calls, __ATOMIC_ACQUIRE) == 2u);
    TEST_CHECK(priv->bus_ref.count == 0u);
    TEST_CHECK(priv->port_ref.count == 0u);
    TEST_CHECK(os_usb_dev_unregister_function(udc.port, &fn1->base).code ==
               OS_OK);
    (void)nxsem_destroy(&fn1->bind_entered_sem);
    (void)nxsem_destroy(&fn1->bind_release_sem);
    free(fn1);

    os_usb_dev_family_reset();
  }

  /* -----------------------------------------------------------------------
   * Subtest E (R7-BUG-5):
   * Multi-chunk DMA Class OUT (>64B, ep_out_dma[0] mapped at ep0_buf + 64)
   * followed by ep0_stage = IDLE & ep0_out_received = 0 (as done by
   * unregister_function()), then preemptive SETUP #2 delivered at
   * ep0_buf + 64 with setup_hint = bus_addr(ep0_buf + 64) (and offset +8).
   * -> os_usb_udc_on_setup() MUST decode ep0_buf[64..71], NOT ep0_buf[0..7]!
   * ----------------------------------------------------------------------- */
  {
    r7_usb_fn fn;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    usb_dev_sync_priv *priv;
    os_dma_mapping_info info;
    irqstate_t flags;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    memset(dma_pool, 0, sizeof(dma_pool));

    udc.base.ops = &g_r7_udc_dma_ops;
    udc.port = (os_usb_dev_register_device(&udev_desc, &udc.base).code == OS_OK) ? udc.base.owner : NULL;
    TEST_CHECK(udc.port != NULL);
    priv = usb_dev_priv(udc.port);
    g_r6_irq_state.port = udc.port;

    fn.base.ops = &g_r7_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.magic = 0x5237464Eu;
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);

    /* Case E1: hint = bus_addr(ep0_buf + 64) */
    rt_usb_enter_configured(udc.port, setup_dma_buf);
    memcpy(setup_dma_buf, k_class_out_if0_128b, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);
    TEST_CHECK(udc.port->ep0_out_expected == 128u);
    TEST_CHECK(udc.port->ep0_out_received == 0u);

    memcpy(ep0_buf, k_bogus_chunk0_setup, 8u);
    os_usb_udc_on_ep_out_done(udc.port, 0x00u, 64u);
    TEST_CHECK(udc.port->ep0_stage == OS_USB_EP0_DATA_OUT);
    TEST_CHECK(udc.port->ep0_out_received == 64u);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(os_dma_mapping_get_info(&udc.port->ep0_dma_map, &info).code ==
               OS_OK);
    TEST_CHECK(info.cpu_addr == ep0_buf);
    TEST_CHECK(info.bus_addr == (uintptr_t)ep0_buf + 0x10000u);
    TEST_CHECK(info.length == 256u);

    memcpy(setup_dma_buf, k_bogus_setup_buf_pkt, 8u);
    memcpy(ep0_buf + 64u, k_real_setup2_at_64, 8u);

    /* Simulate reset of ep0_stage/ep0_out_received before preemptive SETUP */
    flags = spin_lock_irqsave(&priv->lock);
    udc.port->ep0_stage = OS_USB_EP0_IDLE;
    udc.port->ep0_out_received = 0u;
    udc.port->ep0_out_expected = 0u;
    udc.port->ep0_out_fn = NULL;
    spin_unlock_irqrestore(&priv->lock, flags);

    os_usb_udc_on_setup_dma(udc.port, info.bus_addr + 64u);
    TEST_CHECK(os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(__atomic_load_n(&fn.class_setup_calls, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(fn.last_setup.bm_request_type == 0x21u);
    TEST_CHECK(fn.last_setup.b_request == 0x5Bu);
    TEST_CHECK(fn.last_setup.w_value == 0x1234u);
    TEST_CHECK(fn.last_setup.w_index == 0x0000u);
    TEST_CHECK(fn.last_setup.w_length == 0x0000u);

    /* Case E2: non-zero offset (+8) inside chunk-1 ep0_buf[72..79] */
    os_usb_udc_on_ep_in_done(udc.port, 0x80u, 0u);
    memcpy(setup_dma_buf, k_class_out_if0_128b, 8u);
    os_usb_udc_on_setup_dma(udc.port, udc.port->setup_dma_addr);
    memcpy(ep0_buf, k_bogus_chunk0_setup, 8u);
    os_usb_udc_on_ep_out_done(udc.port, 0x00u, 64u);
    TEST_CHECK(os_dma_mapping_get_info(&udc.port->ep0_dma_map, &info).code ==
               OS_OK);
    memcpy(setup_dma_buf, k_bogus_setup_buf_pkt, 8u);
    memcpy(ep0_buf + 64u, k_bogus_chunk0_setup, 8u);
    memcpy(ep0_buf + 72u, k_real_setup3_at_72, 8u);

    flags = spin_lock_irqsave(&priv->lock);
    udc.port->ep0_stage = OS_USB_EP0_IDLE;
    udc.port->ep0_out_received = 0u;
    udc.port->ep0_out_expected = 0u;
    udc.port->ep0_out_fn = NULL;
    spin_unlock_irqrestore(&priv->lock, flags);

    os_usb_udc_on_setup_dma(udc.port, info.bus_addr + 72u);
    TEST_CHECK(__atomic_load_n(&fn.class_setup_calls, __ATOMIC_ACQUIRE) == 2u);
    TEST_CHECK(fn.last_setup.b_request == 0x6Cu);
    TEST_CHECK(fn.last_setup.w_value == 0x5678u);

    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->ep0_dma_map));
    TEST_CHECK(!os_dma_mapping_is_active(&udc.port->setup_dma_map));
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
  }

  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Wave 0 (USB Device Core v3) Concurrency & -ECANCELED Regression Suite
 * Covers usb-dev-v3.md §10.2 items #1, #3, #4, #5, #6 (concurrent prepare),
 * and #11 with worker-thread TLS -ECANCELED fault injection.
 * ========================================================================= */

typedef struct v3_usb_cache_hook_state
{
  sem_t         clean_entered_sem;
  sem_t         clean_release_sem;
  volatile bool hold_clean;
} v3_usb_cache_hook_state;

static v3_usb_cache_hook_state g_v3_usb_cache;

static void v3_usb_cache_clean(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  if (__atomic_exchange_n(&g_v3_usb_cache.hold_clean, false, __ATOMIC_ACQ_REL))
    {
      (void)nxsem_post(&g_v3_usb_cache.clean_entered_sem);
      (void)nxsem_wait_uninterruptible(&g_v3_usb_cache.clean_release_sem);
    }
}

static void v3_usb_cache_inv(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static const os_cache_ops g_v3_usb_cache_ops =
{
  .clean            = v3_usb_cache_clean,
  .invalidate       = v3_usb_cache_inv,
  .clean_invalidate = v3_usb_cache_inv
};

typedef struct v3_cancel_reset_ctx
{
  uint32_t      inject_count;
  uint32_t      worker_hits;
  volatile bool done;
} v3_cancel_reset_ctx;

static test_thread_ret_t TEST_THREAD_CALL v3_cancel_reset_worker(void *arg)
{
  v3_cancel_reset_ctx *ctx = (v3_cancel_reset_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  os_usb_dev_family_reset();
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

typedef struct v3_cancel_unreg_ctx
{
  os_usb_dev_port *port;
  os_usb_function *fn;
  uint32_t         inject_count;
  uint32_t         worker_hits;
  os_result        res;
  volatile bool    done;
} v3_cancel_unreg_ctx;

static test_thread_ret_t TEST_THREAD_CALL v3_cancel_unreg_worker(void *arg)
{
  v3_cancel_unreg_ctx *ctx = (v3_cancel_unreg_ctx *)arg;
  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  ctx->res = os_usb_dev_unregister_function(ctx->port, ctx->fn);
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

typedef struct v3_bus_waiter_ctx
{
  os_usb_dev_port *port;
  uint32_t         inject_count;
  uint32_t         worker_hits;
  volatile bool    done;
} v3_bus_waiter_ctx;

static test_thread_ret_t TEST_THREAD_CALL v3_bus_waiter_worker(void *arg)
{
  v3_bus_waiter_ctx *ctx = (v3_bus_waiter_ctx *)arg;
  usb_dev_sync_priv *priv = usb_dev_priv(ctx->port);
  os_typed_waiter *ready = NULL;
  irqstate_t flags;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
  flags = spin_lock_irqsave(&priv->lock);
  if (os_typed_drain_try_enter_locked(&priv->port_ref))
    {
      os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
      ready = os_typed_drain_leave_locked(&priv->port_ref);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_drain_post(ready);
  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  __atomic_store_n(&ctx->done, true, __ATOMIC_RELEASE);
  return TEST_THREAD_RET_ZERO;
}

typedef struct v3_ep_tx_ctx
{
  os_usb_dev_port *port;
  uint8_t          ep_in;
  const uint8_t   *buf;
  uint32_t         len;
  os_result        res;
} v3_ep_tx_ctx;

static test_thread_ret_t TEST_THREAD_CALL v3_ep_tx_worker(void *arg)
{
  v3_ep_tx_ctx *ctx = (v3_ep_tx_ctx *)arg;
  ctx->res = rt_usb_ep_tx(ctx->port, ctx->ep_in, ctx->buf, ctx->len);
  return TEST_THREAD_RET_ZERO;
}

typedef struct v3_ep_stop_ctx
{
  os_usb_dev_port *port;
  bool             do_close;
} v3_ep_stop_ctx;

static test_thread_ret_t TEST_THREAD_CALL v3_ep_stop_worker(void *arg)
{
  v3_ep_stop_ctx *ctx = (v3_ep_stop_ctx *)arg;
  if (ctx->do_close)
    {
      rt_usb_ep_close(ctx->port, 0x81u);
    }
  else
    {
      rt_usb_ep_abort(ctx->port, 0x81u);
    }
  return TEST_THREAD_RET_ZERO;
}

static int test_v3_usb_dev_concurrency_and_cancel(void)
{
  static _Alignas(64) uint8_t dma_pool[512];
  static os_usb_dev_instance udev_inst;
  static os_usb_dev_family_config_t udev_fcfg;
  static os_device_desc udev_desc;
  static os_resource udev_resources[2];
  static r6_udc_dma_hw udc6;
  static r7_udc_hw udc7;
  static const uint8_t k_set_cfg1[8] =
  {
    0x00u, OS_USB_REQ_SET_CONFIGURATION, 0x01u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  static const uint8_t k_bad_setup[8] =
  {
    0x80u, 0xFFu, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
  };
  os_memory_window win;
  os_memory_topology topo;
  uint8_t *setup_dma_buf = &dma_pool[0];
  uint8_t *ep0_buf = &dma_pool[64];
  uint8_t *tx_dma_buf = &dma_pool[384];

  os_dma_reset();
  memset(&win, 0, sizeof(win));
  memset(&topo, 0, sizeof(topo));
  win.name = "USB_V3_WB_DMA";
  win.cpu_base = (uintptr_t)dma_pool;
  win.dma_base = (uintptr_t)dma_pool + (uintptr_t)0x20000u;
  win.size = sizeof(dma_pool);
  win.master_mask = UINT64_C(1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  win.cache_line_bytes = 32u;
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = &g_v3_usb_cache_ops;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&udev_fcfg, 0, sizeof(udev_fcfg));
  udev_fcfg.device_desc.data = g_rt_usb_dev_desc;
  udev_fcfg.device_desc.len = (uint32_t)sizeof(g_rt_usb_dev_desc);
  udev_fcfg.fs_config_desc.data = g_rt_usb_fs_cfg_desc;
  udev_fcfg.fs_config_desc.len = (uint32_t)sizeof(g_rt_usb_fs_cfg_desc);
  udev_fcfg.string_table.data = g_rt_usb_str_tbl;
  udev_fcfg.string_table.len = (uint32_t)sizeof(g_rt_usb_str_tbl);
  udev_fcfg.ep0_buf = ep0_buf;
  udev_fcfg.ep0_buf_bytes = 256u;
  udev_fcfg.setup_dma_buf = setup_dma_buf;
  udev_fcfg.setup_dma_buf_bytes = 64u;
  udev_fcfg.dma.tx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.rx_mode = OS_TRANSPORT_DMA;
  udev_fcfg.dma.tx_master_id = 0u;
  udev_fcfg.dma.rx_master_id = 0u;
  udev_fcfg.dma.tx_align_bytes = 4u;
  udev_fcfg.dma.rx_align_bytes = 4u;
  udev_fcfg.max_endpoints = 8u;

  udev_resources[0].kind = OS_RESOURCE_CLOCK;
  udev_resources[0].provider = &g_r6_mock_clk_provider.base;
  udev_resources[0].config = NULL;
  udev_resources[0].config_size = 0u;
  udev_resources[1].kind = OS_RESOURCE_IRQ;
  udev_resources[1].provider = &g_r6_mock_irq_provider.base;
  udev_resources[1].config = NULL;
  udev_resources[1].config_size = 0u;

  memset(&udev_desc, 0, sizeof(udev_desc));
  udev_desc.name = "usb_dev_v3_rt";
  udev_desc.family = OS_FAMILY_USB_DEV;
  udev_desc.state = OS_DEVICE_STATE_READY;
  udev_desc.resources = udev_resources;
  udev_desc.resource_count = 2u;
  udev_desc.runtime = (uint8_t *)&udev_inst;
  udev_desc.family_config = (uint8_t *)&udev_fcfg;

  /* -----------------------------------------------------------------------
   * Case V3-1 (§10.2 #1): Multi-waiter os_typed_drain_ref bus_ref stress
   * (family_reset + unregister_function x2 + peer bus_ref waiter) with
   * worker-thread TLS -ECANCELED fault injection (zero P0-1 deadlock).
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn *fn_a = (r6_usb_fn *)calloc(1u, sizeof(*fn_a));
    r6_usb_fn *fn_b = (r6_usb_fn *)calloc(1u, sizeof(*fn_b));
    r6_usb_setup_ctx sctx;
    v3_cancel_reset_ctx rctx;
    v3_cancel_unreg_ctx uctx_a;
    v3_cancel_unreg_ctx uctx_b;
    v3_bus_waiter_ctx bw_ctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t setup_th;
    test_thread_t reset_th;
    test_thread_t unreg_a_th;
    test_thread_t unreg_b_th;
    test_thread_t bw_th;
    usb_dev_sync_priv *priv;
    irqstate_t flags;
    uint32_t spins;
    bool two_waiters = false;

    TEST_CHECK(fn_a != NULL && fn_b != NULL);
    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc6, 0, sizeof(udc6));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&fn_a->entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn_a->release_sem, 0, 0) == 0);

    udc6.base.ops = &g_r6_udc_dma_ops;
    udc6.check_lock_held = true;
    udc6.set_config_exited = true;
    udc6.port = (os_usb_dev_register_device(&udev_desc, &udc6.base).code == OS_OK) ? udc6.base.owner : NULL;
    TEST_CHECK(udc6.port != NULL);
    priv = usb_dev_priv(udc6.port);
    g_r6_irq_state.port = udc6.port;

    fn_a->base.ops = &g_r6_usb_fn_ops;
    fn_a->base.first_interface = 0u;
    fn_a->base.interface_count = 1u;
    fn_a->hw = &udc6;
    fn_b->base.ops = &g_r6_usb_fn_ops;
    fn_b->base.first_interface = 1u;
    fn_b->base.interface_count = 1u;
    fn_b->hw = &udc6;
    TEST_CHECK(os_usb_dev_register_function(udc6.port, &fn_a->base).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_register_function(udc6.port, &fn_b->base).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc6.port, OS_USB_SPEED_FULL);
    rt_usb_enter_address(udc6.port, setup_dma_buf);

    __atomic_store_n(&udc6.set_config_exited, false, __ATOMIC_RELEASE);
    __atomic_store_n(&fn_a->hold_next, true, __ATOMIC_RELEASE);
    sctx.port = udc6.port;
    sctx.setup_dma_buf = setup_dma_buf;
    memcpy(sctx.setup_pkt, k_set_cfg1, 8u);
    TEST_CHECK(test_thread_start(&setup_th, r6_usb_setup_worker, &sctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn_a->entered_sem) == 0);

    /* Pin port_ref so family_reset pauses in Step 3 without lifecycle_lock */
    flags = spin_lock_irqsave(&priv->lock);
    TEST_CHECK(os_typed_drain_try_enter_locked(&priv->port_ref));
    spin_unlock_irqrestore(&priv->lock, flags);

    memset(&rctx, 0, sizeof(rctx));
    rctx.inject_count = 4u;
    TEST_CHECK(test_thread_start(&reset_th, v3_cancel_reset_worker, &rctx));
    for (spins = 0u; spins < 20000u; spins++)
      {
        if (usb_dev_phase_load_acq(udc6.port) == OS_USB_DEV_PHASE_RESETTING)
          {
            break;
          }
        os_typed_sleep_us(100u);
      }
    TEST_CHECK(usb_dev_phase_load_acq(udc6.port) == OS_USB_DEV_PHASE_RESETTING);

    memset(&uctx_a, 0, sizeof(uctx_a));
    uctx_a.port = udc6.port;
    uctx_a.fn = &fn_a->base;
    uctx_a.inject_count = 4u;
    memset(&uctx_b, 0, sizeof(uctx_b));
    uctx_b.port = udc6.port;
    uctx_b.fn = &fn_b->base;
    uctx_b.inject_count = 4u;
    memset(&bw_ctx, 0, sizeof(bw_ctx));
    bw_ctx.port = udc6.port;
    bw_ctx.inject_count = 4u;

    TEST_CHECK(test_thread_start(&unreg_a_th, v3_cancel_unreg_worker, &uctx_a));
    TEST_CHECK(test_thread_start(&bw_th, v3_bus_waiter_worker, &bw_ctx));
    TEST_CHECK(test_thread_start(&unreg_b_th, v3_cancel_unreg_worker, &uctx_b));

    for (spins = 0u; spins < 20000u; spins++)
      {
        flags = spin_lock_irqsave(&priv->lock);
        two_waiters = (priv->bus_ref.waiters.head != NULL &&
                       priv->bus_ref.waiters.head->next != NULL);
        spin_unlock_irqrestore(&priv->lock, flags);
        if (two_waiters)
          {
            break;
          }
        os_typed_sleep_us(100u);
      }
    TEST_CHECK(two_waiters);
    os_typed_drain_leave(&priv->port_ref, &priv->lock);
    test_sleep_ms(5u);

    TEST_CHECK(!__atomic_load_n(&rctx.done, __ATOMIC_ACQUIRE));
    TEST_CHECK(!__atomic_load_n(&uctx_a.done, __ATOMIC_ACQUIRE));
    TEST_CHECK(!__atomic_load_n(&uctx_b.done, __ATOMIC_ACQUIRE));
    TEST_CHECK(!__atomic_load_n(&bw_ctx.done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&fn_a->release_sem);
    TEST_CHECK(test_thread_join(bw_th));
    TEST_CHECK(test_thread_join(unreg_a_th));
    TEST_CHECK(test_thread_join(unreg_b_th));
    TEST_CHECK(uctx_a.res.code == OS_OK);
    TEST_CHECK(uctx_b.res.code == OS_OK);
    (void)nxsem_destroy(&fn_a->entered_sem);
    (void)nxsem_destroy(&fn_a->release_sem);
    free(fn_a);
    free(fn_b);

    TEST_CHECK(test_thread_join(setup_th));
    TEST_CHECK(test_thread_join(reset_th));
    TEST_CHECK(rctx.worker_hits > 0u);
    TEST_CHECK(uctx_a.worker_hits > 0u || uctx_b.worker_hits > 0u);
    TEST_CHECK(bw_ctx.worker_hits > 0u);
    TEST_CHECK(__atomic_load_n(&udc6.stop_calls, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(g_r6_clk_state.enable_calls == g_r6_clk_state.disable_calls);
    TEST_CHECK(usb_dev_phase_load_acq(udc6.port) == OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  }

  /* -----------------------------------------------------------------------
   * Case V3-2 (§10.2 #3): Bidirectional concurrent family_reset() paused in
   * Step 4 fn->ops->on_reset() vs unregister_function() + free(fn) under
   * worker-thread TLS -ECANCELED fault injection.
   * ----------------------------------------------------------------------- */
  {
    r7_usb_fn *fn = (r7_usb_fn *)calloc(1u, sizeof(*fn));
    v3_cancel_reset_ctx rctx;
    v3_cancel_unreg_ctx uctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t reset_th;
    test_thread_t unreg_th;

    TEST_CHECK(fn != NULL);
    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc7, 0, sizeof(udc7));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&fn->reset_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn->reset_release_sem, 0, 0) == 0);

    udc7.base.ops = &g_r7_udc_dma_ops;
    udc7.port = (os_usb_dev_register_device(&udev_desc, &udc7.base).code == OS_OK) ? udc7.base.owner : NULL;
    TEST_CHECK(udc7.port != NULL);
    g_r6_irq_state.port = udc7.port;

    fn->base.ops = &g_r7_usb_fn_ops;
    fn->base.first_interface = 0u;
    fn->base.interface_count = 1u;
    fn->magic = 0x5237464Eu;
    TEST_CHECK(os_usb_dev_register_function(udc7.port, &fn->base).code ==
               OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc7.port, OS_USB_SPEED_FULL);

    __atomic_store_n(&fn->hold_on_reset, true, __ATOMIC_RELEASE);
    memset(&rctx, 0, sizeof(rctx));
    TEST_CHECK(test_thread_start(&reset_th, v3_cancel_reset_worker, &rctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn->reset_entered_sem) == 0);

    memset(&uctx, 0, sizeof(uctx));
    uctx.port = udc7.port;
    uctx.fn = &fn->base;
    uctx.inject_count = 4u;
    TEST_CHECK(test_thread_start(&unreg_th, v3_cancel_unreg_worker, &uctx));
    test_sleep_ms(10u);
    TEST_CHECK(!__atomic_load_n(&uctx.done, __ATOMIC_ACQUIRE));

    (void)nxsem_post(&fn->reset_release_sem);
    TEST_CHECK(test_thread_join(unreg_th));
    TEST_CHECK(uctx.res.code == OS_OK);
    TEST_CHECK(uctx.worker_hits > 0u);
    (void)nxsem_destroy(&fn->reset_entered_sem);
    (void)nxsem_destroy(&fn->reset_release_sem);
    fn->magic = 0xDEAD5237u;
    free(fn);

    TEST_CHECK(test_thread_join(reset_th));
    TEST_CHECK(g_r6_clk_state.enable_calls == 1u);
    TEST_CHECK(g_r6_clk_state.disable_calls == 1u);
    TEST_CHECK(usb_dev_phase_load_acq(udc7.port) == OS_USB_DEV_PHASE_UNINIT);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  }

  /* -----------------------------------------------------------------------
   * Case V3-3 (§10.2 #4): STARTING meets family_reset() (start() == OS_OK
   * -> stop == 1; start() == OS_IO_ERROR -> stop == 0) + start() failure
   * rollback order (unbind DMA + disable clock strictly BEFORE STOPPED).
   * ----------------------------------------------------------------------- */
  {
    uint32_t sub;
    for (sub = 0u; sub < 3u; sub++)
      {
        r6_usb_conn_ctx cctx;
        v3_cancel_reset_ctx rctx;
        os_usb_dev udev_h = OS_USB_DEV_INVALID;
        test_thread_t conn_th;
        test_thread_t reset_th;
        uint32_t spins;

        os_usb_dev_family_reset();
        memset(&udev_inst, 0, sizeof(udev_inst));
        memset(&udc6, 0, sizeof(udc6));
        memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
        memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
        TEST_CHECK(nxsem_init(&udc6.start_entered_sem, 0, 0) == 0);
        TEST_CHECK(nxsem_init(&udc6.start_release_sem, 0, 0) == 0);

        udc6.base.ops = &g_r6_udc_dma_ops;
        udc6.check_lock_held = true;
        udc6.set_config_exited = true;
        udc6.port = (os_usb_dev_register_device(&udev_desc, &udc6.base).code == OS_OK) ? udc6.base.owner : NULL;
        TEST_CHECK(udc6.port != NULL);
        g_r6_irq_state.port = udc6.port;
        TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);

        __atomic_store_n(&udc6.hold_in_start, true, __ATOMIC_RELEASE);
        udc6.fail_start = (sub != 0u);
        memset(&cctx, 0, sizeof(cctx));
        cctx.udev_h = udev_h;
        TEST_CHECK(test_thread_start(&conn_th, r6_usb_conn_worker, &cctx));
        TEST_CHECK(nxsem_wait_uninterruptible(&udc6.start_entered_sem) == 0);
        TEST_CHECK(usb_dev_phase_load_acq(udc6.port) ==
                   OS_USB_DEV_PHASE_STARTING);

        if (sub < 2u)
          {
            memset(&rctx, 0, sizeof(rctx));
            rctx.inject_count = 3u;
            TEST_CHECK(test_thread_start(&reset_th, v3_cancel_reset_worker,
                                         &rctx));
            for (spins = 0u; spins < 20000u; spins++)
              {
                if (usb_dev_phase_load_acq(udc6.port) ==
                    OS_USB_DEV_PHASE_RESETTING)
                  {
                    break;
                  }
                os_typed_sleep_us(100u);
              }
            TEST_CHECK(usb_dev_phase_load_acq(udc6.port) ==
                       OS_USB_DEV_PHASE_RESETTING);
            test_sleep_ms(5u);
            TEST_CHECK(!__atomic_load_n(&rctx.done, __ATOMIC_ACQUIRE));

            (void)nxsem_post(&udc6.start_release_sem);
            TEST_CHECK(test_thread_join(conn_th));
            TEST_CHECK(test_thread_join(reset_th));
            TEST_CHECK(cctx.res.code ==
                       (sub == 0u ? OS_UNAVAILABLE : OS_IO_ERROR));
            TEST_CHECK(__atomic_load_n(&udc6.stop_calls, __ATOMIC_ACQUIRE) ==
                       (sub == 0u ? 1u : 0u));
            TEST_CHECK(rctx.worker_hits > 0u);
            TEST_CHECK(g_r6_clk_state.enable_calls == 1u);
            TEST_CHECK(g_r6_clk_state.disable_calls == 1u);
            TEST_CHECK(g_r6_irq_state.enable_calls == 0u);
            TEST_CHECK(usb_dev_phase_load_acq(udc6.port) ==
                       OS_USB_DEV_PHASE_UNINIT);
          }
        else
          {
            /* At exact instant STOPPED is published, clk & DMA are already off */
            (void)nxsem_post(&udc6.start_release_sem);
            for (spins = 0u; spins < 500000u; spins++)
              {
                if (usb_dev_phase_load_acq(udc6.port) ==
                    OS_USB_DEV_PHASE_STOPPED)
                  {
                    TEST_CHECK(__atomic_load_n(&g_r6_clk_state.disable_calls,
                                               __ATOMIC_ACQUIRE) == 1u);
                    TEST_CHECK(!os_dma_mapping_is_active(
                                 &udc6.port->setup_dma_map));
                    TEST_CHECK(!os_dma_mapping_is_active(
                                 &udc6.port->ep0_dma_map));
                    break;
                  }
              }
            TEST_CHECK(spins < 500000u);
            TEST_CHECK(test_thread_join(conn_th));
            TEST_CHECK(cctx.res.code == OS_IO_ERROR);
            TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code ==
                       OS_OK);
            os_usb_dev_family_reset();
          }

        TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
        (void)nxsem_destroy(&udc6.start_entered_sem);
        (void)nxsem_destroy(&udc6.start_release_sem);
      }
  }

  /* -----------------------------------------------------------------------
   * Case V3-4 (§10.2 #5 & #6-concurrent):
   *  (4a) ep_tx() paused inside os_dma_prepare_tx() (WB cache_ops.clean)
   *       holds bus_ref -> disconnect() blocks until prepare/release exits,
   *       then os_dma_set_memory_topology() immediately returns OS_OK.
   *  (4b) ep_abort() / ep_close() pin bus_ref across os_dma_mapping_release;
   *       on bus_ref overflow (UINT32_MAX) slot->dma is retained for teardown,
   *       and concurrent ep_abort/ep_close vs disconnect leaves 0 mappings.
   * ----------------------------------------------------------------------- */
  {
    r6_usb_fn fn;
    r6_usb_disc_ctx dctx;
    v3_ep_tx_ctx tctx;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    test_thread_t tx_th;
    test_thread_t disc_th;
    usb_dev_sync_priv *priv;
    irqstate_t flags;
    uint32_t spins;
    uint32_t iter;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc6, 0, sizeof(udc6));
    memset(&fn, 0, sizeof(fn));
    memset(&g_v3_usb_cache, 0, sizeof(g_v3_usb_cache));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&g_v3_usb_cache.clean_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&g_v3_usb_cache.clean_release_sem, 0, 0) == 0);

    udc6.base.ops = &g_r6_udc_dma_ops;
    udc6.check_lock_held = true;
    udc6.set_config_exited = true;
    udc6.port = (os_usb_dev_register_device(&udev_desc, &udc6.base).code == OS_OK) ? udc6.base.owner : NULL;
    TEST_CHECK(udc6.port != NULL);
    priv = usb_dev_priv(udc6.port);
    g_r6_irq_state.port = udc6.port;

    fn.base.ops = &g_r6_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.hw = &udc6;
    TEST_CHECK(os_usb_dev_register_function(udc6.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc6.port, OS_USB_SPEED_FULL);
    TEST_CHECK(rt_usb_ep_open(udc6.port, &fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);

    /* (4a) Pause ep_tx inside os_dma_prepare_tx() WB cache clean */
    memset(tx_dma_buf, 0x5Au, 32u);
    __atomic_store_n(&g_v3_usb_cache.hold_clean, true, __ATOMIC_RELEASE);
    memset(&tctx, 0, sizeof(tctx));
    tctx.port = udc6.port;
    tctx.ep_in = 0x81u;
    tctx.buf = tx_dma_buf;
    tctx.len = 32u;
    TEST_CHECK(test_thread_start(&tx_th, v3_ep_tx_worker, &tctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&g_v3_usb_cache.clean_entered_sem) ==
               0);

    memset(&dctx, 0, sizeof(dctx));
    dctx.udev_h = udev_h;
    dctx.hw = &udc6;
    TEST_CHECK(test_thread_start(&disc_th, r6_usb_disc_worker, &dctx));
    for (spins = 0u; spins < 20000u; spins++)
      {
        if (usb_dev_phase_load_acq(udc6.port) == OS_USB_DEV_PHASE_STOPPING)
          {
            break;
          }
        os_typed_sleep_us(100u);
      }
    TEST_CHECK(usb_dev_phase_load_acq(udc6.port) == OS_USB_DEV_PHASE_STOPPING);
    test_sleep_ms(10u);
    TEST_CHECK(!__atomic_load_n(&dctx.done, __ATOMIC_ACQUIRE));
    TEST_CHECK(__atomic_load_n(&udc6.stop_calls, __ATOMIC_ACQUIRE) == 0u);

    (void)nxsem_post(&g_v3_usb_cache.clean_release_sem);
    TEST_CHECK(test_thread_join(tx_th));
    TEST_CHECK(test_thread_join(disc_th));
    TEST_CHECK(tctx.res.code == OS_DISCONNECTED);
    TEST_CHECK(dctx.res.code == OS_OK);
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* (4b-1) bus_ref overflow retains slot->dma for teardown (no unpinned pop) */
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc6.port, OS_USB_SPEED_FULL);
    TEST_CHECK(rt_usb_ep_open(udc6.port, &fn.base, 0x81u,
                                  OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
    TEST_CHECK(rt_usb_ep_tx(udc6.port, 0x81u, tx_dma_buf, 32u).code ==
               OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&udc6.port->ep_in[1].dma));
    flags = spin_lock_irqsave(&priv->lock);
    priv->bus_ref.count = UINT32_MAX;
    spin_unlock_irqrestore(&priv->lock, flags);
    rt_usb_ep_abort(udc6.port, 0x81u);
    TEST_CHECK(os_dma_mapping_is_active(&udc6.port->ep_in[1].dma));
    flags = spin_lock_irqsave(&priv->lock);
    priv->bus_ref.count = 0u;
    spin_unlock_irqrestore(&priv->lock, flags);
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(!os_dma_mapping_is_active(&udc6.port->ep_in[1].dma));
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* (4b-2) Concurrent ep_abort / ep_close vs disconnect() stress */
    for (iter = 0u; iter < 32u; iter++)
      {
        v3_ep_stop_ctx stop_ctx;
        test_thread_t stop_th;

        TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
        os_usb_udc_on_reset(udc6.port, OS_USB_SPEED_FULL);
        TEST_CHECK(rt_usb_ep_open(udc6.port, &fn.base, 0x81u,
                                      OS_USB_EP_TYPE_BULK, 64u).code == OS_OK);
        TEST_CHECK(rt_usb_ep_tx(udc6.port, 0x81u, tx_dma_buf, 32u).code ==
                   OS_OK);

        stop_ctx.port = udc6.port;
        stop_ctx.do_close = ((iter & 1u) != 0u);
        memset(&dctx, 0, sizeof(dctx));
        dctx.udev_h = udev_h;
        dctx.hw = &udc6;
        TEST_CHECK(test_thread_start(&stop_th, v3_ep_stop_worker, &stop_ctx));
        TEST_CHECK(test_thread_start(&disc_th, r6_usb_disc_worker, &dctx));
        TEST_CHECK(test_thread_join(disc_th));
        TEST_CHECK(dctx.res.code == OS_OK);
        /* Immediately after disconnect(), zero DMA mappings may remain */
        TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
        TEST_CHECK(test_thread_join(stop_th));
        TEST_CHECK(!os_dma_mapping_is_active(&udc6.port->ep_in[1].dma));
      }

    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&g_v3_usb_cache.clean_entered_sem);
    (void)nxsem_destroy(&g_v3_usb_cache.clean_release_sem);
  }

  /* -----------------------------------------------------------------------
   * Case V3-5 (§10.2 #11): Split-IRQ on_reset() ABA via ep0_gen where
   * state == DEFAULT, ep0_stage == IDLE, !ep0_setup_armed all still match
   * and ONLY ep0_gen changed due to concurrent os_usb_udc_on_setup().
   * ----------------------------------------------------------------------- */
  {
    r7_usb_fn fn;
    r7_udc_event_ctx ev_ctx;
    test_thread_t ev_th;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    uint32_t gen1;
    uint32_t arm_before;

    os_usb_dev_family_reset();
    memset(&udev_inst, 0, sizeof(udev_inst));
    memset(&udc7, 0, sizeof(udc7));
    memset(&fn, 0, sizeof(fn));
    memset(&g_r6_clk_state, 0, sizeof(g_r6_clk_state));
    memset(&g_r6_irq_state, 0, sizeof(g_r6_irq_state));
    TEST_CHECK(nxsem_init(&fn.reset_entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&fn.reset_release_sem, 0, 0) == 0);

    udc7.base.ops = &g_r7_udc_dma_ops;
    udc7.port = (os_usb_dev_register_device(&udev_desc, &udc7.base).code == OS_OK) ? udc7.base.owner : NULL;
    TEST_CHECK(udc7.port != NULL);
    g_r6_irq_state.port = udc7.port;

    fn.base.ops = &g_r7_usb_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;
    fn.magic = 0x5237464Eu;
    TEST_CHECK(os_usb_dev_register_function(udc7.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&udev_desc, &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

    __atomic_store_n(&fn.hold_on_reset, true, __ATOMIC_RELEASE);
    ev_ctx.port = udc7.port;
    ev_ctx.do_disconnect = false;
    TEST_CHECK(test_thread_start(&ev_th, r7_udc_event_worker, &ev_ctx));
    TEST_CHECK(nxsem_wait_uninterruptible(&fn.reset_entered_sem) == 0);
    gen1 = udc7.port->ep0_gen;

    /* Concurrent unsupported SETUP advances ep0_gen while keeping
     * state == DEFAULT, ep0_stage == IDLE, !ep0_setup_armed (arm returns BUSY).
     */
    udc7.fail_arm_setup_code = OS_BUSY;
    memcpy(setup_dma_buf, k_bad_setup, 8u);
    os_usb_udc_on_setup_dma(udc7.port, udc7.port->setup_dma_addr);
    udc7.fail_arm_setup_code = 0u;
    TEST_CHECK(usb_dev_state_load_acq(udc7.port) == OS_USB_STATE_DEFAULT);
    TEST_CHECK(udc7.port->ep0_stage == OS_USB_EP0_IDLE);
    TEST_CHECK(!udc7.port->ep0_setup_armed);
    TEST_CHECK(udc7.port->ep0_gen == gen1 + 1u);

    arm_before = __atomic_load_n(&udc7.arm_setup_calls, __ATOMIC_ACQUIRE);
    (void)nxsem_post(&fn.reset_release_sem);
    TEST_CHECK(test_thread_join(ev_th));
    TEST_CHECK(__atomic_load_n(&udc7.arm_setup_calls, __ATOMIC_ACQUIRE) ==
               arm_before);
    TEST_CHECK(!udc7.port->ep0_setup_armed);

    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(500)).code == OS_OK);
    os_usb_dev_family_reset();
    (void)nxsem_destroy(&fn.reset_entered_sem);
    (void)nxsem_destroy(&fn.reset_release_sem);
  }

  os_dma_reset();
  return 0;
}

int main(void)
{
  host_fault_inject_reset();

  if (test_core_sem_drain_guaranteed_post_cancel() != 0)
    {
      return 1;
    }
  if (test_core_session_wait_quiesce_force_cancel() != 0)
    {
      return 1;
    }
  if (test_core_pi_lock_acquire_force_cancel() != 0)
    {
      return 1;
    }
  if (test_core_listener_slot_cancel() != 0)
    {
      return 1;
    }
  if (test_core_watcher_list_detach_and_drain_cancel() != 0)
    {
      return 1;
    }
  if (test_uart_family_reset_cancel() != 0)
    {
      return 1;
    }
  if (test_spi_cancel_and_reset_stress() != 0)
    {
      return 1;
    }
  if (test_i2c_cancel_and_reset_stress() != 0)
    {
      return 1;
    }
  if (test_mtd_family_reset_cancel() != 0)
    {
      return 1;
    }
  if (test_block_cancel_and_reset_stress() != 0)
    {
      return 1;
    }
  if (test_usb_families_reset_and_msc_cancel() != 0)
    {
      return 1;
    }
  if (test_dma_validate_concurrent_topology_swap() != 0)
    {
      return 1;
    }
  if (test_sdmmc_concurrent_transfer_vs_remove_reset() != 0)
    {
      return 1;
    }
  if (test_r2_core_session_open_close_quiesce_posting_cancel() != 0)
    {
      return 1;
    }
  if (test_r2_core_listener_slot_notify_inflight_cancel() != 0)
    {
      return 1;
    }
  if (test_r2_usb_dev_close_vs_family_reset_no_deadlock() != 0)
    {
      return 1;
    }
  if (test_r2_usb_msc_open_close_vs_family_reset_cancel() != 0)
    {
      return 1;
    }
  if (test_r2_spi_i2c_open_lifecycle_vs_reset_cancel() != 0)
    {
      return 1;
    }
  if (test_r2_delayed_open_vs_family_reset_cancel() != 0)
    {
      return 1;
    }
  if (test_r2_block_watch_and_abort_cancel() != 0)
    {
      return 1;
    }
  if (test_r3_core_try_open_and_active_ops_busy() != 0)
    {
      return 1;
    }
  if (test_r3_usb_dev_reset_quiesce_notify_and_fn_unregister() != 0)
    {
      return 1;
    }
  if (test_r3_usb_msc_poll_media_lost_cancel() != 0)
    {
      return 1;
    }
  if (test_r3_uart_spi_i2c_abort_vs_family_reset() != 0)
    {
      return 1;
    }
  if (test_r4_usb_ep_open_and_ep0_arm_vs_unregister() != 0)
    {
      return 1;
    }
  if (test_r4_uart_backend_upcalls_vs_family_reset() != 0)
    {
      return 1;
    }
  if (test_r4_sdmmc_notify_vs_cleanup_reset() != 0)
    {
      return 1;
    }
  if (test_r4_set_listener_null_drain_vs_close_reset() != 0)
    {
      return 1;
    }
  if (test_r5_usb_udc_isr_vs_family_reset() != 0)
    {
      return 1;
    }
  if (test_r5_set_listener_null_reopen_no_spurious_busy() != 0)
    {
      return 1;
    }
  if (test_r6_usb_dev_disconnect_and_ep_ctrl_guards() != 0)
    {
      return 1;
    }
  if (test_r6_usb_dev_r6_bugs_1_to_8() != 0)
    {
      return 1;
    }
  if (test_r7_usb_dev_r7_bugs_1_to_5() != 0)
    {
      return 1;
    }
  if (test_v3_usb_dev_concurrency_and_cancel() != 0)
    {
      return 1;
    }

  printf("test_redteam_cancel_core_bus: ALL 34 TESTS PASSED\n");
  return 0;
}
