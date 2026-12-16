/* Multi-Core Adversarial SMP Concurrency Test Suite (CONFIG_SMP=1, ASan).
 *
 * Covers all 11 scenarios from the Common Typed Driver Framework SMP spec:
 *   S1:  os_typed_waiter post_done release fence (core, fifo_gate, waitset)
 *   S2:  os_typed_thread_join exited release fence
 *   S3:  usb_dev_event_waiter concurrent callback + reset single-harvest stress
 *   S4:  os_irq_smp_slot + platform boot.c SMP IRQ APIs & fail-closed checks
 *   S5:  Single-lock atomic abort (uart, usb_serial, usb_bulk, usb_msc) +
 *        uart close-rollback IRQ re-enable & split-CRLF incremental scan
 *   S6:  jpeg finish_active_job (job_active=false -> abort_ref drain -> abort_hw)
 *   S7:  gpio debounce_pending + debounce_seq + Level-2 + wd_start<0 rollback
 *   S8:  usb_dev_ep CONNECTED/STOPPING/RESETTING abort quiesce + xfer_active +
 *        usb_net rx_parsing/Stage-2/NTB + 4-class ep_gen stale rejection
 *   S9:  wdt/timer stale backend identity rejection + stop() listener drain
 *   S10: console concurrent lowputc, early/late handoff quiesce, poll_notify
 *   S11: os_dma_reset() & os_dma_reset_heaps() busy refusal without assert
 */

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <sched.h>
#  include <unistd.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <drivers/typed/core/thread_internal.h>
#include <drivers/typed/platform/dma_internal.h>
#include <drivers/typed/platform/platform_internal.h>
#include <drivers/typed/tests/console_host_api.h>
#include <drivers/typed/tests/host_netdev_bridge.h>
#include <drivers/typed/tests/host_runtime.h>
#include <drivers/typed/usb/usb_ep_halt_internal.h>

#include <errno.h>
#include <fcntl.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/sched.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/wdog.h>
#include <poll.h>
#include <termios.h>

#include <nuttx/typed/backend/console_transport.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/backend/irq_smp.h>
#include <nuttx/typed/backend/jpeg.h>
#include <nuttx/typed/backend/jpeg_storage.h>
#include <nuttx/typed/backend/sync.h>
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
#include <nuttx/typed/console.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>
#include <nuttx/typed/usb_bulk.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_msc.h>
#include <nuttx/typed/usb_net.h>
#include <nuttx/typed/usb_serial.h>
#include <nuttx/typed/usb_spec.h>
#include <nuttx/typed/waitset.h>
#include <nuttx/typed/wdt.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef CONFIG_SMP
#  error "test_smp_concurrency.c must be compiled with -DCONFIG_SMP=1"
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

/* =========================================================================
 * Portable Host Thread & Timing Helpers
 * =========================================================================
 */

#ifdef _WIN32
typedef HANDLE smp_thread_t;
typedef DWORD  smp_thread_ret_t;
#  define SMP_THREAD_CALL     WINAPI
#  define SMP_THREAD_RET_ZERO 0u

static bool smp_thread_start(smp_thread_t *out,
                             smp_thread_ret_t (SMP_THREAD_CALL *fn)(void *),
                             void *arg)
{
  HANDLE h = CreateThread(NULL, 0u, (LPTHREAD_START_ROUTINE)fn, arg, 0u, NULL);
  if (h == NULL)
    {
      return false;
    }
  *out = h;
  return true;
}

static bool smp_thread_join(smp_thread_t th)
{
  DWORD rc = WaitForSingleObject(th, 15000u);
  CloseHandle(th);
  return rc == WAIT_OBJECT_0;
}

static void smp_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}

static void smp_yield(void)
{
  SwitchToThread();
}
#else
typedef pthread_t smp_thread_t;
typedef void     *smp_thread_ret_t;
#  define SMP_THREAD_CALL
#  define SMP_THREAD_RET_ZERO NULL

static bool smp_thread_start(smp_thread_t *out,
                             smp_thread_ret_t (SMP_THREAD_CALL *fn)(void *),
                             void *arg)
{
  return pthread_create(out, NULL, fn, arg) == 0;
}

static bool smp_thread_join(smp_thread_t th)
{
  return pthread_join(th, NULL) == 0;
}

static void smp_sleep_ms(uint32_t ms)
{
  usleep((useconds_t)ms * 1000u);
}

static void smp_yield(void)
{
  sched_yield();
}
#endif

static bool smp_wait_u32_eq(const uint32_t *ptr,
                            uint32_t expected,
                            uint32_t timeout_ms)
{
  uint32_t i;
  for (i = 0u; i < timeout_ms; i++)
    {
      if (__atomic_load_n(ptr, __ATOMIC_ACQUIRE) == expected)
        {
          return true;
        }
      smp_sleep_ms(1u);
    }
  return __atomic_load_n(ptr, __ATOMIC_ACQUIRE) == expected;
}

static bool smp_wait_u32_ge(const uint32_t *ptr,
                            uint32_t min_val,
                            uint32_t timeout_ms)
{
  uint32_t i;
  for (i = 0u; i < timeout_ms; i++)
    {
      if (__atomic_load_n(ptr, __ATOMIC_ACQUIRE) >= min_val)
        {
          return true;
        }
      smp_sleep_ms(1u);
    }
  return __atomic_load_n(ptr, __ATOMIC_ACQUIRE) >= min_val;
}

/* =========================================================================
 * Console Host Shims Required by console_host_tu.c
 * =========================================================================
 */

static spinlock_t g_console_shim_lock = OS_TYPED_SPINLOCK_STATIC_INIT;
static uint32_t g_console_poll_notify_calls;
static bool g_console_poll_recursive_cs;

int nxsig_usleep(uint32_t usec)
{
  uint32_t ms = (usec + 999u) / 1000u;
  smp_sleep_ms(ms == 0u ? 1u : ms);
  return 0;
}

int register_driver(FAR const char *path,
                    FAR const struct file_operations *fops,
                    mode_t mode,
                    FAR void *priv)
{
  (void)path;
  (void)fops;
  (void)mode;
  (void)priv;
  return 0;
}

void poll_notify(FAR struct pollfd **fds, int nfds, pollevent_t eventset)
{
  irqstate_t cs_flags = 0u;
  irqstate_t flags;
  int i;
  bool recurse = __atomic_load_n(&g_console_poll_recursive_cs, __ATOMIC_ACQUIRE);

  /* Exercise recursive Level-2 -> Level-4 ordering inside poll_notify(). */
  if (recurse)
    {
      cs_flags = enter_critical_section();
    }

  flags = spin_lock_irqsave(&g_console_shim_lock);
  g_console_poll_notify_calls++;
  for (i = 0; i < nfds; i++)
    {
      if (fds != NULL && fds[i] != NULL)
        {
          fds[i]->revents |= (fds[i]->events & eventset);
        }
    }
  spin_unlock_irqrestore(&g_console_shim_lock, flags);

  if (recurse)
    {
      leave_critical_section(cs_flags);
    }
}

/* =========================================================================
 * Shared DMA Topology Fixture (WB RAM + Cache Hooks + Heap)
 * =========================================================================
 */

#define SMP_CACHE_LINE   32u
#define SMP_DMA_OFFSET   ((uintptr_t)0x10000000u)
#define SMP_MASTER_USB   1u
#define SMP_MASTER_JPEG  5u
#define SMP_WB_BYTES     (128u * 1024u)
#define SMP_HEAP_OFFSET  (64u * 1024u)
#define SMP_HEAP_BYTES   (64u * 1024u)

static _Alignas(64) uint8_t g_smp_wb_ram[SMP_WB_BYTES];
static _Alignas(64) uint8_t g_smp_cpu_only[4096];

typedef void (*smp_cache_hook_fn)(uintptr_t addr, size_t len);
static smp_cache_hook_fn g_smp_inv_hook;
static uint32_t g_smp_clean_calls;
static uint32_t g_smp_inv_calls;

static void smp_sim_clean(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  __atomic_fetch_add(&g_smp_clean_calls, 1u, __ATOMIC_RELAXED);
}

static void smp_sim_invalidate(uintptr_t addr, size_t len)
{
  smp_cache_hook_fn hook;
  __atomic_fetch_add(&g_smp_inv_calls, 1u, __ATOMIC_RELAXED);
  hook = __atomic_load_n(&g_smp_inv_hook, __ATOMIC_ACQUIRE);
  if (hook != NULL)
    {
      hook(addr, len);
    }
}

static void smp_sim_clean_invalidate(uintptr_t addr, size_t len)
{
  smp_sim_clean(addr, len);
  smp_sim_invalidate(addr, len);
}

static const os_cache_ops g_smp_cache_ops =
{
  .clean = smp_sim_clean,
  .invalidate = smp_sim_invalidate,
  .clean_invalidate = smp_sim_clean_invalidate
};

static int smp_setup_dma_topology(void)
{
  static os_memory_window s_wins[2];
  static os_dma_heap_desc s_heap;
  os_memory_topology topo;
  uint64_t all_masters = (UINT64_C(1) << OS_DMA_MASTER_CPU) |
                         (UINT64_C(1) << SMP_MASTER_USB) |
                         (UINT64_C(1) << SMP_MASTER_JPEG);

  __atomic_store_n(&g_smp_inv_hook, NULL, __ATOMIC_RELEASE);
  os_dma_reset();
  __atomic_store_n(&g_smp_clean_calls, 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&g_smp_inv_calls, 0u, __ATOMIC_RELAXED);
  memset(s_wins, 0, sizeof(s_wins));
  memset(&s_heap, 0, sizeof(s_heap));
  memset(&topo, 0, sizeof(topo));

  s_wins[0].name = "WB_SRAM";
  s_wins[0].cpu_base = (uintptr_t)g_smp_wb_ram;
  s_wins[0].dma_base = (uintptr_t)g_smp_wb_ram + SMP_DMA_OFFSET;
  s_wins[0].size = sizeof(g_smp_wb_ram);
  s_wins[0].master_mask = all_masters;
  s_wins[0].access = OS_MEMORY_ACCESS_RW;
  s_wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  s_wins[0].cache_line_bytes = SMP_CACHE_LINE;

  s_wins[1].name = "CPU_ONLY";
  s_wins[1].cpu_base = (uintptr_t)g_smp_cpu_only;
  s_wins[1].dma_base = (uintptr_t)g_smp_cpu_only;
  s_wins[1].size = sizeof(g_smp_cpu_only);
  s_wins[1].master_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU);
  s_wins[1].access = OS_MEMORY_ACCESS_RW;
  s_wins[1].cache_policy = OS_CACHE_POLICY_NONE;
  s_wins[1].cache_line_bytes = 0u;

  s_heap.name = "main_heap";
  s_heap.cpu_base = (uintptr_t)(g_smp_wb_ram + SMP_HEAP_OFFSET);
  s_heap.dma_base = (uintptr_t)(g_smp_wb_ram + SMP_HEAP_OFFSET) + SMP_DMA_OFFSET;
  s_heap.size = SMP_HEAP_BYTES;
  s_heap.master_mask = all_masters;
  s_heap.preference = 0u;
  s_heap.use_krn_heap = false;

  topo.windows = s_wins;
  topo.window_count = 2u;
  topo.cache_ops = &g_smp_cache_ops;
  topo.heaps = &s_heap;
  topo.heap_count = 1u;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

/* =========================================================================
 * S1: os_typed_waiter post_done Release Fence (core, fifo_gate, waitset)
 * =========================================================================
 */

typedef struct s1_fence_state
{
  uint32_t delay_ms;
  uint32_t active;
  uint32_t waiter_unwound;
  uint32_t hook_hits;
  uint32_t violations;
} s1_fence_state;

static s1_fence_state g_s1_fence;

static void s1_sem_post_after_hook(sem_t *sem)
{
  if (__atomic_load_n(&g_s1_fence.active, __ATOMIC_ACQUIRE) == 0u)
    {
      return;
    }

  if (g_s1_fence.delay_ms > 0u)
    {
      smp_sleep_ms(g_s1_fence.delay_ms);
    }
  else
    {
      uint32_t k;
      for (k = 0u; k < 200u; k++)
        {
          os_typed_cpu_relax();
        }
    }

  /* If waiter failed to wait for post_done, nxsem_destroy() already zeroed
   * sem->opaque[0] or popped its stack frame (ASan stack-UAF!).
   */
  if (__atomic_load_n(&sem->opaque[0], __ATOMIC_RELAXED) == 0u)
    {
      __atomic_fetch_add(&g_s1_fence.violations, 1u, __ATOMIC_RELAXED);
    }
  if (__atomic_load_n(&g_s1_fence.waiter_unwound, __ATOMIC_ACQUIRE) != 0u)
    {
      __atomic_fetch_add(&g_s1_fence.violations, 1u, __ATOMIC_RELAXED);
    }

  __atomic_fetch_add(&g_s1_fence.hook_hits, 1u, __ATOMIC_RELEASE);
}

typedef struct s1_wq_ctx
{
  spinlock_t          lock;
  os_typed_wait_queue q;
  uint32_t            busy;
  uint32_t            waiting;
  os_result           res;
} s1_wq_ctx;

static bool s1_wq_still_busy(os_typed_wait_queue *q, uintptr_t arg)
{
  s1_wq_ctx *ctx = (s1_wq_ctx *)arg;
  (void)q;
  return ctx->busy != 0u;
}

static smp_thread_ret_t SMP_THREAD_CALL s1_wq_waiter_thread(void *arg)
{
  s1_wq_ctx *ctx = (s1_wq_ctx *)arg;
  irqstate_t flags = spin_lock_irqsave(&ctx->lock);
  __atomic_store_n(&ctx->waiting, 1u, __ATOMIC_RELEASE);
  ctx->res = os_typed_wq_wait_deadline_locked(
    &ctx->q, &ctx->lock, &flags, 0u, s1_wq_still_busy, (uintptr_t)ctx,
    OS_DEADLINE_MS(500u), OS_DOMAIN_CORE);
  spin_unlock_irqrestore(&ctx->lock, flags);
  __atomic_store_n(&g_s1_fence.waiter_unwound, 1u, __ATOMIC_RELEASE);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s1_gate_ctx
{
  spinlock_t         lock;
  os_typed_fifo_gate gate;
  os_result          res;
} s1_gate_ctx;

static smp_thread_ret_t SMP_THREAD_CALL s1_gate_waiter_thread(void *arg)
{
  s1_gate_ctx *ctx = (s1_gate_ctx *)arg;
  ctx->res = os_typed_fifo_gate_acquire(&ctx->gate, &ctx->lock, 2u, 0u,
                                        OS_DEADLINE_MS(500u), OS_DOMAIN_CORE,
                                        NULL);
  __atomic_store_n(&g_s1_fence.waiter_unwound, 1u, __ATOMIC_RELEASE);
  if (ctx->res.code == OS_OK)
    {
      os_typed_fifo_gate_release(&ctx->gate, &ctx->lock);
    }
  return SMP_THREAD_RET_ZERO;
}

typedef struct s1_ws_ctx
{
  os_waitset       *ws;
  os_waitset_entry *entry;
  uint32_t          started;
  uint32_t          stop;
  uint32_t          events_received;
  uint32_t          errors;
} s1_ws_ctx;

static smp_thread_ret_t SMP_THREAD_CALL s1_ws_waiter_thread(void *arg)
{
  s1_ws_ctx *ctx = (s1_ws_ctx *)arg;
  os_waitset_event evs[4];
  uint32_t count;

  __atomic_fetch_add(&ctx->started, 1u, __ATOMIC_RELEASE);
  while (__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      os_result r = os_waitset_wait(ctx->ws, evs, 4u, &count,
                                    OS_DEADLINE_MS(20u));
      if (r.code == OS_OK)
        {
          __atomic_fetch_add(&ctx->events_received, count, __ATOMIC_RELAXED);
        }
      else if (r.code != OS_TIMEOUT && r.code != OS_CANCELLED)
        {
          __atomic_fetch_add(&ctx->errors, 1u, __ATOMIC_RELAXED);
        }
    }
  return SMP_THREAD_RET_ZERO;
}

static int test_s1_waiter_post_done_fence(void)
{
  uint32_t iter;

  host_fault_inject_reset();
  memset(&g_s1_fence, 0, sizeof(g_s1_fence));
  host_fault_inject_set_sem_post_after_hook(s1_sem_post_after_hook);

  /* 1A. Core wait_queue wake with delayed post_done publication */
  for (iter = 0u; iter < 5u; iter++)
    {
      s1_wq_ctx ctx;
      smp_thread_t th;
      irqstate_t flags;
      os_typed_waiter *ready;

      memset(&ctx, 0, sizeof(ctx));
      spin_lock_init(&ctx.lock);
      os_typed_wq_init(&ctx.q);
      ctx.busy = 1u;

      __atomic_store_n(&g_s1_fence.waiter_unwound, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s1_fence.hook_hits, 0u, __ATOMIC_RELEASE);
      g_s1_fence.delay_ms = 3u;
      __atomic_store_n(&g_s1_fence.active, 1u, __ATOMIC_RELEASE);

      TEST_CHECK(smp_thread_start(&th, s1_wq_waiter_thread, &ctx));
      for (;;)
        {
          bool has_w;
          flags = spin_lock_irqsave(&ctx.lock);
          has_w = !os_typed_wq_empty_locked(&ctx.q);
          spin_unlock_irqrestore(&ctx.lock, flags);
          if (has_w)
            {
              break;
            }
          smp_yield();
        }

      flags = spin_lock_irqsave(&ctx.lock);
      ctx.busy = 0u;
      ready = os_typed_wq_harvest_all_locked(&ctx.q, OS_TYPED_WAIT_WOKEN);
      spin_unlock_irqrestore(&ctx.lock, flags);
      TEST_CHECK(ready != NULL);

      os_typed_wq_post(ready);
      TEST_CHECK(smp_thread_join(th));
      __atomic_store_n(&g_s1_fence.active, 0u, __ATOMIC_RELEASE);

      TEST_CHECK(ctx.res.code == OS_OK);
      TEST_CHECK(__atomic_load_n(&g_s1_fence.hook_hits, __ATOMIC_ACQUIRE) >= 1u);
      TEST_CHECK(__atomic_load_n(&g_s1_fence.violations, __ATOMIC_ACQUIRE) == 0u);
    }

  /* 1B. FIFO gate baton-pass with delayed post_done publication */
  for (iter = 0u; iter < 5u; iter++)
    {
      s1_gate_ctx ctx;
      smp_thread_t th;
      irqstate_t flags;

      memset(&ctx, 0, sizeof(ctx));
      spin_lock_init(&ctx.lock);
      os_typed_fifo_gate_init(&ctx.gate);
      TEST_CHECK(os_typed_fifo_gate_acquire(&ctx.gate, &ctx.lock, 1u, 0u,
                                            OS_DEADLINE_IMMEDIATE,
                                            OS_DOMAIN_CORE, NULL).code == OS_OK);

      __atomic_store_n(&g_s1_fence.waiter_unwound, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s1_fence.hook_hits, 0u, __ATOMIC_RELEASE);
      g_s1_fence.delay_ms = 3u;
      __atomic_store_n(&g_s1_fence.active, 1u, __ATOMIC_RELEASE);

      TEST_CHECK(smp_thread_start(&th, s1_gate_waiter_thread, &ctx));
      for (;;)
        {
          bool has_w;
          flags = spin_lock_irqsave(&ctx.lock);
          has_w = !os_typed_wq_empty_locked(&ctx.gate.q);
          spin_unlock_irqrestore(&ctx.lock, flags);
          if (has_w)
            {
              break;
            }
          smp_yield();
        }

      os_typed_fifo_gate_release(&ctx.gate, &ctx.lock);
      TEST_CHECK(smp_thread_join(th));
      __atomic_store_n(&g_s1_fence.active, 0u, __ATOMIC_RELEASE);

      TEST_CHECK(ctx.res.code == OS_OK);
      TEST_CHECK(__atomic_load_n(&g_s1_fence.hook_hits, __ATOMIC_ACQUIRE) >= 1u);
      TEST_CHECK(__atomic_load_n(&g_s1_fence.violations, __ATOMIC_ACQUIRE) == 0u);
    }

  /* 1C. Waitset loop re-push stress under concurrent os_waitset_signal() */
  {
    os_waitset ws;
    os_waitset_entry e1;
    s1_ws_ctx wctx;
    smp_thread_t t1;
    smp_thread_t t2;

    memset(&ws, 0, sizeof(ws));
    memset(&e1, 0, sizeof(e1));
    memset(&wctx, 0, sizeof(wctx));
    TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
    TEST_CHECK(os_waitset_attach_signal(&ws, &e1, 100u,
                                        OS_WAITSET_FLAG_NONE).code == OS_OK);

    wctx.ws = &ws;
    wctx.entry = &e1;
    __atomic_store_n(&g_s1_fence.waiter_unwound, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_s1_fence.hook_hits, 0u, __ATOMIC_RELEASE);
    g_s1_fence.delay_ms = 0u; /* spin-delay inside nxsem_post */
    __atomic_store_n(&g_s1_fence.active, 1u, __ATOMIC_RELEASE);

    TEST_CHECK(smp_thread_start(&t1, s1_ws_waiter_thread, &wctx));
    TEST_CHECK(smp_thread_start(&t2, s1_ws_waiter_thread, &wctx));
    while (__atomic_load_n(&wctx.started, __ATOMIC_ACQUIRE) < 2u)
      {
        smp_yield();
      }

    for (iter = 0u; iter < 150u; iter++)
      {
        TEST_CHECK(os_waitset_signal(&e1, 1u << (iter & 7u)).code == OS_OK);
        if ((iter & 7u) == 0u)
          {
            TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
          }
        smp_yield();
      }
    while (__atomic_load_n(&wctx.events_received, __ATOMIC_ACQUIRE) == 0u)
      {
        (void)os_waitset_signal(&e1, 1u);
        smp_sleep_ms(1u);
      }

    __atomic_store_n(&wctx.stop, 1u, __ATOMIC_RELEASE);
    TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
    TEST_CHECK(os_waitset_wake(&ws).code == OS_OK);
    TEST_CHECK(smp_thread_join(t1));
    TEST_CHECK(smp_thread_join(t2));
    __atomic_store_n(&g_s1_fence.active, 0u, __ATOMIC_RELEASE);

    TEST_CHECK(wctx.errors == 0u);
    TEST_CHECK(wctx.events_received > 0u);
    TEST_CHECK(__atomic_load_n(&g_s1_fence.violations, __ATOMIC_ACQUIRE) == 0u);
    TEST_CHECK(os_waitset_detach(&e1).code == OS_OK);
    TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);
  }

  host_fault_inject_reset();
  return 0;
}

/* =========================================================================
 * S2: os_typed_thread_join exited Release Fence
 * =========================================================================
 */

typedef struct s2_task_ctx
{
  os_typed_thread_task base;
  uint32_t             ran;
} s2_task_ctx;

static uint32_t g_s2_active;
static uint32_t g_s2_join_returned;
static uint32_t g_s2_hook_hits;
static uint32_t g_s2_violations;

static void s2_sem_post_after_hook(sem_t *sem)
{
  if (__atomic_load_n(&g_s2_active, __ATOMIC_ACQUIRE) == 0u)
    {
      return;
    }

  smp_sleep_ms(4u);
  if (__atomic_load_n(&sem->opaque[0], __ATOMIC_RELAXED) == 0u)
    {
      __atomic_fetch_add(&g_s2_violations, 1u, __ATOMIC_RELAXED);
    }
  if (__atomic_load_n(&g_s2_join_returned, __ATOMIC_ACQUIRE) != 0u)
    {
      __atomic_fetch_add(&g_s2_violations, 1u, __ATOMIC_RELAXED);
    }
  __atomic_fetch_add(&g_s2_hook_hits, 1u, __ATOMIC_RELEASE);
}

static void s2_worker_run(os_typed_thread_task *self)
{
  s2_task_ctx *ctx = OS_CONTAINER_OF(self, s2_task_ctx, base);
  __atomic_store_n(&ctx->ran, 1u, __ATOMIC_RELEASE);
}

static int test_s2_thread_join_exited_fence(void)
{
  uint32_t iter;

  host_fault_inject_reset();
  __atomic_store_n(&g_s2_violations, 0u, __ATOMIC_RELEASE);
  host_fault_inject_set_sem_post_after_hook(s2_sem_post_after_hook);

  for (iter = 0u; iter < 5u; iter++)
    {
      os_typed_thread *th = (os_typed_thread *)malloc(sizeof(*th));
      s2_task_ctx task;

      TEST_CHECK(th != NULL);
      memset(th, 0, sizeof(*th));
      memset(&task, 0, sizeof(task));
      task.base.run = s2_worker_run;

      __atomic_store_n(&g_s2_join_returned, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s2_hook_hits, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s2_active, 1u, __ATOMIC_RELEASE);

      TEST_CHECK(os_typed_thread_spawn(th, "smp_s2", 100, 4096u, &task.base));
      os_typed_thread_join(th);
      __atomic_store_n(&g_s2_join_returned, 1u, __ATOMIC_RELEASE);
      free(th); /* Immediate ASan poison if thread still touching exit_sem! */

      __atomic_store_n(&g_s2_active, 0u, __ATOMIC_RELEASE);
      TEST_CHECK(__atomic_load_n(&task.ran, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(__atomic_load_n(&g_s2_hook_hits, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(__atomic_load_n(&g_s2_violations, __ATOMIC_ACQUIRE) == 0u);
    }

  host_fault_inject_reset();
  return 0;
}

/* =========================================================================
 * Shared Minimal USB Mock UDC & Descriptors (Used by S3, S5, S8)
 * =========================================================================
 */

static _Alignas(64) uint8_t g_usb_desc_dev[32];
static _Alignas(64) uint8_t g_usb_desc_qual[32];
static _Alignas(64) uint8_t g_usb_desc_fs[64];
static _Alignas(64) uint8_t g_usb_desc_hs[64];
static _Alignas(64) uint8_t g_usb_desc_str[64];
static _Alignas(64) uint8_t g_usb_ep0_buf[256];
static _Alignas(64) uint8_t g_usb_setup_buf[64];

typedef struct smp_udc_ep
{
  bool     open;
  bool     stalled;
  bool     armed;
  uint16_t mps;
  uint8_t *buf;
  uint32_t max_len;
  uint32_t last_len;
  uint32_t abort_calls;
  uint32_t fail_rx_count;
} smp_udc_ep;

typedef struct smp_mock_udc smp_mock_udc;

struct smp_mock_udc
{
  os_usb_udc_backend base;
  os_usb_dev_port   *port;
  spinlock_t         lock;
  bool               started;
  uint8_t            address;
  smp_udc_ep         in[OS_USB_DEV_MAX_ENDPOINTS];
  smp_udc_ep         out[OS_USB_DEV_MAX_ENDPOINTS];
  uint32_t           stop_calls;
  void             (*on_stop_hook)(smp_mock_udc *u);
  void             (*on_ep_abort_hook)(smp_mock_udc *u, uint8_t ep_addr);
};

static os_result smp_udc_start(os_usb_udc_backend *hw, uintptr_t setup_dma_addr)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  (void)setup_dma_addr;
  u->started = true;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void smp_udc_stop(os_usb_udc_backend *hw)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  void (*hook)(smp_mock_udc *) = u->on_stop_hook;
  irqstate_t flags;

  if (hook != NULL)
    {
      hook(u);
    }

  flags = spin_lock_irqsave(&u->lock);
  u->started = false;
  u->stop_calls++;
  spin_unlock_irqrestore(&u->lock, flags);
}

static os_result smp_udc_set_addr(os_usb_udc_backend *hw, uint8_t addr)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  u->address = addr;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static os_result smp_udc_arm_setup(os_usb_udc_backend *hw,
                                   uintptr_t setup_dma_addr)
{
  (void)hw;
  (void)setup_dma_addr;
  return OS_RESULT_OK;
}

static os_result smp_udc_ep_open(os_usb_udc_backend *hw,
                                 uint8_t ep_addr,
                                 os_usb_ep_type type,
                                 uint16_t mps)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags;
  (void)type;

  if (n >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_USB, 0u, 0u);
    }
  flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].open = true;
      u->in[n].mps = mps;
      u->in[n].stalled = false;
      u->in[n].armed = false;
    }
  else
    {
      u->out[n].open = true;
      u->out[n].mps = mps;
      u->out[n].stalled = false;
      u->out[n].armed = false;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static void smp_udc_ep_close(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags;

  if (n >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return;
    }
  flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].open = false;
      u->in[n].armed = false;
      u->in[n].stalled = false;
    }
  else
    {
      u->out[n].open = false;
      u->out[n].armed = false;
      u->out[n].stalled = false;
    }
  spin_unlock_irqrestore(&u->lock, flags);
}

static os_result smp_udc_ep_stall(os_usb_udc_backend *hw,
                                  uint8_t ep_addr,
                                  bool stall)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].stalled = stall;
    }
  else
    {
      u->out[n].stalled = stall;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static bool smp_udc_ep_is_stalled(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  bool st;
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  st = os_usb_ep_is_in(ep_addr) ? u->in[n].stalled : u->out[n].stalled;
  spin_unlock_irqrestore(&u->lock, flags);
  return st;
}

static os_result smp_udc_ep_tx_irq(os_usb_udc_backend *hw,
                                   uint8_t ep_in,
                                   const uint8_t *buf,
                                   uint32_t len)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_in);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  (void)buf;
  if (n != 0u && !u->in[n].open)
    {
      spin_unlock_irqrestore(&u->lock, flags);
      return os_typed_res(OS_DISCONNECTED, OS_DOMAIN_USB, 0u, 0u);
    }
  u->in[n].armed = true;
  u->in[n].last_len = len;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static os_result smp_udc_ep_rx_irq(os_usb_udc_backend *hw,
                                   uint8_t ep_out,
                                   uint8_t *buf,
                                   uint32_t max_len)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_out);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (n != 0u && !u->out[n].open)
    {
      spin_unlock_irqrestore(&u->lock, flags);
      return os_typed_res(OS_DISCONNECTED, OS_DOMAIN_USB, 0u, 0u);
    }
  if (n != 0u && u->out[n].fail_rx_count > 0u)
    {
      u->out[n].fail_rx_count--;
      spin_unlock_irqrestore(&u->lock, flags);
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_USB, 0u, 0u);
    }
  u->out[n].armed = true;
  u->out[n].buf = buf;
  u->out[n].max_len = max_len;
  spin_unlock_irqrestore(&u->lock, flags);
  return OS_RESULT_OK;
}

static os_result smp_udc_ep_tx_dma(os_usb_udc_backend *hw,
                                   uint8_t ep_in,
                                   uintptr_t safe_dma_addr,
                                   uint32_t len)
{
  (void)safe_dma_addr;
  return smp_udc_ep_tx_irq(hw, ep_in, NULL, len);
}

static os_result smp_udc_ep_rx_dma(os_usb_udc_backend *hw,
                                   uint8_t ep_out,
                                   uintptr_t safe_dma_addr,
                                   uint32_t max_len)
{
  (void)safe_dma_addr;
  return smp_udc_ep_rx_irq(hw, ep_out, NULL, max_len);
}

static void smp_udc_ep_abort(os_usb_udc_backend *hw, uint8_t ep_addr)
{
  smp_mock_udc *u = OS_CONTAINER_OF(hw, smp_mock_udc, base);
  uint8_t n = os_usb_ep_num(ep_addr);
  irqstate_t flags = spin_lock_irqsave(&u->lock);
  if (os_usb_ep_is_in(ep_addr))
    {
      u->in[n].armed = false;
      u->in[n].abort_calls++;
    }
  else
    {
      u->out[n].armed = false;
      u->out[n].abort_calls++;
    }
  spin_unlock_irqrestore(&u->lock, flags);
  if (u->on_ep_abort_hook != NULL)
    {
      u->on_ep_abort_hook(u, ep_addr);
    }
}

static const os_usb_udc_backend_ops g_smp_udc_ops =
{
  .start = smp_udc_start,
  .stop = smp_udc_stop,
  .set_address = smp_udc_set_addr,
  .ep0_arm_setup = smp_udc_arm_setup,
  .ep_open = smp_udc_ep_open,
  .ep_close = smp_udc_ep_close,
  .ep_stall = smp_udc_ep_stall,
  .ep_is_stalled = smp_udc_ep_is_stalled,
  .ep_tx_irq = smp_udc_ep_tx_irq,
  .ep_rx_irq = smp_udc_ep_rx_irq,
  .ep_tx_dma = smp_udc_ep_tx_dma,
  .ep_rx_dma = smp_udc_ep_rx_dma,
  .ep_abort = smp_udc_ep_abort
};

static void smp_init_usb_dev_cfg(os_usb_dev_family_config_t *cfg,
                                 bool use_dma,
                                 uint8_t max_eps)
{
  static const uint8_t k_dev[18] =
  {
    18u, 0x01u, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 64u,
    0x09u, 0x12u, 0x30u, 0x72u, 0x00u, 0x01u, 1u, 2u, 0u, 1u
  };
  static const uint8_t k_qual[10] =
  {
    10u, 0x06u, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 64u, 1u, 0u
  };
  static const uint8_t k_fs[32] =
  {
    9u, 0x02u, 32u, 0u, 1u, 1u, 0u, 0xC0u, 125u,
    9u, 0x04u, 0u, 0u, 2u, 0xFFu, 0u, 0u, 0u,
    7u, 0x05u, 0x81u, 0x02u, 64u, 0u, 0u,
    7u, 0x05u, 0x01u, 0x02u, 64u, 0u, 0u
  };
  static const uint8_t k_str[18] =
  {
    4u, 0x03u, 0x09u, 0x04u,
    8u, 0x03u, 'I', 0u, 'C', 0u, 'S', 0u,
    6u, 0x03u, 'O', 0u, 'S', 0u
  };

  uint8_t *ep0_ptr = use_dma ? (g_smp_wb_ram + 1024u) : g_usb_ep0_buf;
  uint8_t *setup_ptr = use_dma ? (g_smp_wb_ram + 2048u) : g_usb_setup_buf;
  uint8_t *dev_ptr = use_dma ? (g_smp_wb_ram + 4096u) : g_usb_desc_dev;
  uint8_t *qual_ptr = use_dma ? (g_smp_wb_ram + 4128u) : g_usb_desc_qual;
  uint8_t *fs_ptr = use_dma ? (g_smp_wb_ram + 4160u) : g_usb_desc_fs;
  uint8_t *hs_ptr = use_dma ? (g_smp_wb_ram + 4224u) : g_usb_desc_hs;
  uint8_t *str_ptr = use_dma ? (g_smp_wb_ram + 4288u) : g_usb_desc_str;

  memcpy(dev_ptr, k_dev, sizeof(k_dev));
  memcpy(qual_ptr, k_qual, sizeof(k_qual));
  memcpy(fs_ptr, k_fs, sizeof(k_fs));
  memcpy(hs_ptr, k_fs, sizeof(k_fs));
  memcpy(str_ptr, k_str, sizeof(k_str));

  memset(cfg, 0, sizeof(*cfg));
  cfg->device_desc.data = dev_ptr;
  cfg->device_desc.len = sizeof(k_dev);
  cfg->device_qualifier_desc.data = qual_ptr;
  cfg->device_qualifier_desc.len = sizeof(k_qual);
  cfg->fs_config_desc.data = fs_ptr;
  cfg->fs_config_desc.len = sizeof(k_fs);
  cfg->hs_config_desc.data = hs_ptr;
  cfg->hs_config_desc.len = sizeof(k_fs);
  cfg->string_table.data = str_ptr;
  cfg->string_table.len = sizeof(k_str);
  cfg->ep0_buf = ep0_ptr;
  cfg->ep0_buf_bytes = 256u;
  cfg->setup_dma_buf = setup_ptr;
  cfg->setup_dma_buf_bytes = 64u;
  cfg->max_endpoints = max_eps;
  cfg->hs_capable = true;
  if (use_dma)
    {
      cfg->dma.tx_mode = OS_TRANSPORT_DMA;
      cfg->dma.rx_mode = OS_TRANSPORT_DMA;
      cfg->dma.tx_master_id = SMP_MASTER_USB;
      cfg->dma.rx_master_id = SMP_MASTER_USB;
      cfg->dma.tx_align_bytes = 4u;
      cfg->dma.rx_align_bytes = 4u;
    }
  else
    {
      cfg->dma.tx_mode = OS_TRANSPORT_IRQ;
      cfg->dma.rx_mode = OS_TRANSPORT_IRQ;
    }
}

static void smp_send_ep0_setup_irq(smp_mock_udc *u,
                                   uint8_t bm_req,
                                   uint8_t b_req,
                                   uint16_t w_val,
                                   uint16_t w_idx,
                                   uint16_t w_len)
{
  uint8_t pkt[8];
  pkt[0] = bm_req;
  pkt[1] = b_req;
  os_usb_put_le16(&pkt[2], w_val);
  os_usb_put_le16(&pkt[4], w_idx);
  os_usb_put_le16(&pkt[6], w_len);

  os_usb_udc_on_setup(u->port, pkt);
  if (u->in[0].armed)
    {
      uint32_t sent = u->in[0].last_len;
      u->in[0].armed = false;
      os_usb_udc_on_ep_in_done(u->port, os_usb_ep_addr_in(0u), sent);
    }
  if (u->out[0].armed)
    {
      u->out[0].armed = false;
      os_usb_udc_on_ep_out_done(u->port, os_usb_ep_addr_out(0u), 0u);
    }
}

/* =========================================================================
 * S3: usb_dev_event_waiter Concurrent Callback + Reset Single-Harvest Stress
 * =========================================================================
 */

typedef struct s3_waiter_ctx
{
  const os_device_desc *dev;
  uint32_t              seq;
  os_result             res;
  uint32_t              ev;
} s3_waiter_ctx;

static smp_thread_ret_t SMP_THREAD_CALL s3_event_waiter_thread(void *arg)
{
  s3_waiter_ctx *ctx = (s3_waiter_ctx *)arg;
  uint32_t seq = ctx->seq;
  ctx->res = os_usb_dev_wait_event_device(ctx->dev, OS_USB_DEV_EV_ALL, &seq,
                                          OS_DEADLINE_MS(300u), &ctx->ev);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s3_udc_storm_ctx
{
  os_usb_dev_port *port;
  uint32_t         stop;
} s3_udc_storm_ctx;

static smp_thread_ret_t SMP_THREAD_CALL s3_udc_storm_thread(void *arg)
{
  s3_udc_storm_ctx *ctx = (s3_udc_storm_ctx *)arg;
  while (__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      os_usb_udc_on_suspend(ctx->port);
      os_usb_udc_on_resume(ctx->port);
      os_usb_udc_on_reset(ctx->port, OS_USB_SPEED_FULL);
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

static int test_s3_usb_dev_event_waiter_stress(void)
{
  static os_usb_dev_instance s_inst;
  os_usb_dev_family_config_t fcfg;
  os_device_desc dev;
  smp_mock_udc udc;
  uint32_t iter;

  os_usb_dev_family_reset();
  smp_init_usb_dev_cfg(&fcfg, false, 6u);

  for (iter = 0u; iter < 16u; iter++)
    {
      os_usb_dev h = OS_USB_DEV_INVALID;
      os_usb_dev_state_info st;
      s3_waiter_ctx w1;
      s3_waiter_ctx w2;
      s3_udc_storm_ctx storm;
      smp_thread_t th1;
      smp_thread_t th2;
      smp_thread_t th_storm;

      memset(&s_inst, 0, sizeof(s_inst));
      memset(&dev, 0, sizeof(dev));
      memset(&udc, 0, sizeof(udc));
      spin_lock_init(&udc.lock);
      udc.base.ops = &g_smp_udc_ops;

      dev.name = "usb_s3";
      dev.family = OS_FAMILY_USB_DEV;
      dev.init_level = OS_INIT_LEVEL_BUS;
      dev.state = OS_DEVICE_STATE_READY;
      dev.runtime = (uint8_t *)&s_inst;
      dev.family_config = (uint8_t *)&fcfg;

      TEST_CHECK(os_usb_dev_register_device(&dev, &udc.base).code == OS_OK);
      udc.port = os_usb_dev_port_from_device(&dev);
      TEST_CHECK(udc.port != NULL);

      TEST_CHECK(os_usb_dev_open_device(&dev, &h).code == OS_OK);
      TEST_CHECK(os_usb_dev_connect(h).code == OS_OK);
      TEST_CHECK(os_usb_dev_get_state_device(&dev, &st).code == OS_OK);

      memset(&w1, 0, sizeof(w1));
      memset(&w2, 0, sizeof(w2));
      w1.dev = &dev;
      w1.seq = st.event_seq;
      w2.dev = &dev;
      w2.seq = st.event_seq;

      memset(&storm, 0, sizeof(storm));
      storm.port = udc.port;

      TEST_CHECK(smp_thread_start(&th1, s3_event_waiter_thread, &w1));
      TEST_CHECK(smp_thread_start(&th2, s3_event_waiter_thread, &w2));
      TEST_CHECK(smp_thread_start(&th_storm, s3_udc_storm_thread, &storm));

      smp_sleep_ms(2u);
      /* Race concurrent UDC callbacks directly against family_reset() wake! */
      os_usb_dev_family_reset();
      __atomic_store_n(&storm.stop, 1u, __ATOMIC_RELEASE);

      TEST_CHECK(smp_thread_join(th_storm));
      TEST_CHECK(smp_thread_join(th1));
      TEST_CHECK(smp_thread_join(th2));

      TEST_CHECK(w1.res.code == OS_OK || w1.res.code == OS_UNAVAILABLE ||
                 w1.res.code == OS_NOT_FOUND || w1.res.code == OS_TIMEOUT);
      TEST_CHECK(w2.res.code == OS_OK || w2.res.code == OS_UNAVAILABLE ||
                 w2.res.code == OS_NOT_FOUND || w2.res.code == OS_TIMEOUT);
    }

  os_usb_dev_family_reset();
  return 0;
}

/* =========================================================================
 * S4: os_irq_smp_slot + Platform boot.c SMP IRQ APIs & Fail-Closed Checks
 * =========================================================================
 */

typedef struct s4_irq_cfg
{
  uint32_t line;
} s4_irq_cfg;

static uint32_t g_s4_up_en_calls;
static uint32_t g_s4_up_dis_calls;
static uint32_t g_s4_up_att_calls;

static os_result s4_up_en(const s4_irq_cfg *c)
{
  (void)c;
  __atomic_fetch_add(&g_s4_up_en_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static os_result s4_up_dis(const s4_irq_cfg *c)
{
  (void)c;
  __atomic_fetch_add(&g_s4_up_dis_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static os_result s4_up_att(const s4_irq_cfg *c, os_irq_listener *l)
{
  (void)c;
  (void)l;
  __atomic_fetch_add(&g_s4_up_att_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER(g_s4_up_irq_prov, s4_irq_cfg, s4_up_en, s4_up_dis, s4_up_att);

#define S4_SMP_LINES 4u
static os_irq_smp_slot g_s4_slots[S4_SMP_LINES];
static uint32_t g_s4_smp_en_calls[S4_SMP_LINES];
static uint32_t g_s4_smp_dis_calls[S4_SMP_LINES];
static uint32_t g_s4_smp_sync_calls[S4_SMP_LINES];
static uint32_t g_s4_smp_att_null_seen_inflight;
static uint32_t g_s4_smp_fail_enable_line;
static uint32_t g_s4_smp_isr_active;

static os_result s4_smp_en(const s4_irq_cfg *c)
{
  if (c->line == g_s4_smp_fail_enable_line)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_PLATFORM, 0u, 0u);
    }
  __atomic_fetch_add(&g_s4_smp_en_calls[c->line], 1u, __ATOMIC_RELAXED);
  os_irq_smp_enable(&g_s4_slots[c->line]);
  return OS_RESULT_OK;
}

static os_result s4_smp_dis(const s4_irq_cfg *c)
{
  __atomic_fetch_add(&g_s4_smp_dis_calls[c->line], 1u, __ATOMIC_RELAXED);
  os_irq_smp_disable(&g_s4_slots[c->line]);
  return OS_RESULT_OK;
}

static os_result s4_smp_att(const s4_irq_cfg *c, os_irq_listener *l)
{
  if (l == NULL)
    {
      if (__atomic_load_n(&g_s4_smp_isr_active, __ATOMIC_ACQUIRE) != 0u)
        {
          __atomic_fetch_add(&g_s4_smp_att_null_seen_inflight, 1u,
                             __ATOMIC_RELAXED);
        }
      os_irq_smp_detach(&g_s4_slots[c->line]);
      return OS_RESULT_OK;
    }
  return os_irq_smp_attach(&g_s4_slots[c->line], l);
}

static os_result s4_smp_sync(const s4_irq_cfg *c)
{
  __atomic_fetch_add(&g_s4_smp_sync_calls[c->line], 1u, __ATOMIC_RELAXED);
  os_irq_smp_synchronize(&g_s4_slots[c->line]);
  return OS_RESULT_OK;
}

static bool s4_smp_val(const s4_irq_cfg *c)
{
  return c != NULL && c->line < 2u;
}

static bool s4_smp_conf(const s4_irq_cfg *a, const s4_irq_cfg *b)
{
  return a->line == b->line;
}

OS_IRQ_PROVIDER_SMP(g_s4_smp_irq_prov, s4_irq_cfg,
                    s4_smp_en, s4_smp_dis, s4_smp_att, s4_smp_sync);
OS_IRQ_PROVIDER_SMP_EX(g_s4_smp_irq_prov_ex, s4_irq_cfg,
                       s4_smp_en, s4_smp_dis, s4_smp_att, s4_smp_sync,
                       s4_smp_val, s4_smp_conf);

typedef struct s4_flood_listener
{
  os_irq_listener base;
  uint32_t        hits;
  uint32_t        hold_once;
  uint32_t        hold_entered;
  uint32_t        hold_exited;
} s4_flood_listener;

static void s4_flood_on_irq(os_irq_listener *self)
{
  s4_flood_listener *fl = OS_CONTAINER_OF(self, s4_flood_listener, base);
  __atomic_fetch_add(&g_s4_smp_isr_active, 1u, __ATOMIC_ACQ_REL);
  __atomic_fetch_add(&fl->hits, 1u, __ATOMIC_RELAXED);
  if (__atomic_exchange_n(&fl->hold_once, 0u, __ATOMIC_ACQ_REL) != 0u)
    {
      __atomic_store_n(&fl->hold_entered, 1u, __ATOMIC_RELEASE);
      smp_sleep_ms(20u);
      __atomic_store_n(&fl->hold_exited, 1u, __ATOMIC_RELEASE);
    }
  __atomic_fetch_sub(&g_s4_smp_isr_active, 1u, __ATOMIC_RELEASE);
}

typedef struct s4_flood_arg
{
  os_irq_smp_slot *slot;
  uint32_t         stop;
  uint32_t         dispatches;
} s4_flood_arg;

static smp_thread_ret_t SMP_THREAD_CALL s4_flood_thread(void *arg)
{
  s4_flood_arg *fa = (s4_flood_arg *)arg;
  while (__atomic_load_n(&fa->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      bool prev = g_host_in_isr;
      g_host_in_isr = true;
      os_irq_smp_dispatch(fa->slot);
      g_host_in_isr = prev;
      __atomic_fetch_add(&fa->dispatches, 1u, __ATOMIC_RELAXED);
    }
  return SMP_THREAD_RET_ZERO;
}

typedef struct s4_cas_arg
{
  os_irq_smp_slot *slot;
  os_irq_listener  listener;
  uint32_t        *go;
  os_result        res;
} s4_cas_arg;

static void s4_noop_irq(os_irq_listener *self)
{
  (void)self;
}

static smp_thread_ret_t SMP_THREAD_CALL s4_cas_attach_thread(void *arg)
{
  s4_cas_arg *ca = (s4_cas_arg *)arg;
  while (__atomic_load_n(ca->go, __ATOMIC_ACQUIRE) == 0u)
    {
      smp_yield();
    }
  ca->res = os_irq_smp_attach(ca->slot, &ca->listener);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s4_single_dispatch_arg
{
  os_irq_smp_slot *slot;
} s4_single_dispatch_arg;

static smp_thread_ret_t SMP_THREAD_CALL s4_single_dispatch_thread(void *arg)
{
  s4_single_dispatch_arg *a = (s4_single_dispatch_arg *)arg;
  bool prev = g_host_in_isr;
  g_host_in_isr = true;
  os_irq_smp_dispatch(a->slot);
  g_host_in_isr = prev;
  return SMP_THREAD_RET_ZERO;
}

typedef struct s4_reattach_probe_arg
{
  os_irq_smp_slot *slot;
  os_irq_listener  listener;
  uint32_t        *isr_exited;
  uint32_t         stop;
  uint32_t         early_attach_violations;
  uint32_t         busy_rejects;
} s4_reattach_probe_arg;

static smp_thread_ret_t SMP_THREAD_CALL s4_reattach_probe_thread(void *arg)
{
  s4_reattach_probe_arg *pa = (s4_reattach_probe_arg *)arg;
  while (__atomic_load_n(&pa->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      os_result r = os_irq_smp_attach(pa->slot, &pa->listener);
      if (r.code == OS_BUSY)
        {
          __atomic_fetch_add(&pa->busy_rejects, 1u, __ATOMIC_RELAXED);
        }
      else if (r.code == OS_OK)
        {
          if (__atomic_load_n(pa->isr_exited, __ATOMIC_ACQUIRE) == 0u)
            {
              __atomic_fetch_add(&pa->early_attach_violations, 1u,
                                 __ATOMIC_RELAXED);
            }
          os_irq_smp_detach(pa->slot);
          break;
        }
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

static int test_s4_irq_smp_slot_and_platform_irq(void)
{
  /* 4A. os_irq_smp_slot: zero-init fail-closed, CAS attach, live-enabled flood
   *     synchronize (no livelock!), and detach drain-before-NULL.
   */
  {
    os_irq_smp_slot slot;
    s4_flood_listener fl;
    os_irq_listener bad_l;
    s4_cas_arg cas[4];
    smp_thread_t cas_th[4];
    uint32_t go = 0u;
    uint32_t winners = 0u;
    uint32_t busy_cnt = 0u;
    uint32_t i;

    memset(&slot, 0, sizeof(slot));
    memset(&fl, 0, sizeof(fl));
    memset(&bad_l, 0, sizeof(bad_l));
    fl.base.on_irq = s4_flood_on_irq;

    /* Invalid args rejected */
    TEST_CHECK(os_irq_smp_attach(NULL, &fl.base).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_irq_smp_attach(&slot, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_irq_smp_attach(&slot, &bad_l).code == OS_INVALID_ARGUMENT);

    /* Concurrent CAS attach: strictly 1 winner, 3 OS_BUSY */
    for (i = 0u; i < 4u; i++)
      {
        memset(&cas[i], 0, sizeof(cas[i]));
        cas[i].slot = &slot;
        cas[i].listener.on_irq = s4_noop_irq;
        cas[i].go = &go;
        TEST_CHECK(smp_thread_start(&cas_th[i], s4_cas_attach_thread, &cas[i]));
      }
    __atomic_store_n(&go, 1u, __ATOMIC_RELEASE);
    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(smp_thread_join(cas_th[i]));
        if (cas[i].res.code == OS_OK)
          {
            winners++;
          }
        else if (cas[i].res.code == OS_BUSY)
          {
            busy_cnt++;
          }
      }
    TEST_CHECK(winners == 1u && busy_cnt == 3u);
    os_irq_smp_detach(&slot);

    /* Dekker enabled zero-init fail-closed gate */
    memset(&slot, 0, sizeof(slot));
    TEST_CHECK(os_irq_smp_attach(&slot, &fl.base).code == OS_OK);
    os_irq_smp_dispatch(&slot);
    TEST_CHECK(fl.hits == 0u); /* Must NOT fire while enabled == 0 */

    /* Enable & live-enabled 2-bucket alternating-epoch synchronize under flood */
    os_irq_smp_enable(&slot);
    {
      s4_flood_arg fa1 = { &slot, 0u, 0u };
      s4_flood_arg fa2 = { &slot, 0u, 0u };
      smp_thread_t ft1;
      smp_thread_t ft2;

      TEST_CHECK(smp_thread_start(&ft1, s4_flood_thread, &fa1));
      TEST_CHECK(smp_thread_start(&ft2, s4_flood_thread, &fa2));
      TEST_CHECK(smp_wait_u32_ge(&fl.hits, 100u, 1000u));

      /* 40 live-enabled synchronizations under continuous peer-CPU IRQ flood! */
      for (i = 0u; i < 40u; i++)
        {
          os_irq_smp_synchronize(&slot);
        }

      /* Verify pre-existing in-flight ISR completes before synchronize returns */
      __atomic_store_n(&fl.hold_entered, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_exited, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_once, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_wait_u32_eq(&fl.hold_entered, 1u, 1000u));
      os_irq_smp_synchronize(&slot);
      TEST_CHECK(__atomic_load_n(&fl.hold_exited, __ATOMIC_ACQUIRE) == 1u);

      __atomic_store_n(&fa1.stop, 1u, __ATOMIC_RELEASE);
      __atomic_store_n(&fa2.stop, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_join(ft1));
      TEST_CHECK(smp_thread_join(ft2));
    }

    /* detach() drain-before-NULL: peer attach() must see OS_BUSY until ISR exits */
    {
      s4_single_dispatch_arg darg = { &slot };
      s4_reattach_probe_arg parg;
      smp_thread_t dt;
      smp_thread_t pt;

      memset(&parg, 0, sizeof(parg));
      parg.slot = &slot;
      parg.listener.on_irq = s4_noop_irq;
      parg.isr_exited = &fl.hold_exited;

      __atomic_store_n(&fl.hold_entered, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_exited, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_once, 1u, __ATOMIC_RELEASE);

      TEST_CHECK(smp_thread_start(&dt, s4_single_dispatch_thread, &darg));
      TEST_CHECK(smp_wait_u32_eq(&fl.hold_entered, 1u, 1000u));
      TEST_CHECK(smp_thread_start(&pt, s4_reattach_probe_thread, &parg));
      TEST_CHECK(smp_wait_u32_ge(&parg.busy_rejects, 1u, 1000u));

      os_irq_smp_detach(&slot);
      TEST_CHECK(__atomic_load_n(&fl.hold_exited, __ATOMIC_ACQUIRE) == 1u);
      __atomic_store_n(&parg.stop, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_join(dt));
      TEST_CHECK(smp_thread_join(pt));
      TEST_CHECK(parg.early_attach_violations == 0u);
      TEST_CHECK(parg.busy_rejects > 0u);
    }
  }

  /* 4B. Platform boot.c CONFIG_SMP=1 fail-closed OS_UNSUPPORTED on NULL .synchronize
   *     before ANY hardware mutation across all 5 IRQ APIs.
   */
  {
    s4_irq_cfg c0 = { 0u };
    s4_irq_cfg c1 = { 1u };
    os_resource up_res[1];
    os_resource mixed_res[2];
    os_device_desc up_dev;
    os_device_desc mixed_dev;
    os_irq_listener dummy_l = { .on_irq = s4_noop_irq };

    g_s4_up_en_calls = 0u;
    g_s4_up_dis_calls = 0u;
    g_s4_up_att_calls = 0u;
    memset(g_s4_slots, 0, sizeof(g_s4_slots));
    memset(g_s4_smp_en_calls, 0, sizeof(g_s4_smp_en_calls));
    memset(g_s4_smp_dis_calls, 0, sizeof(g_s4_smp_dis_calls));
    memset(g_s4_smp_sync_calls, 0, sizeof(g_s4_smp_sync_calls));
    g_s4_smp_fail_enable_line = 99u;

    memset(up_res, 0, sizeof(up_res));
    up_res[0].kind = OS_RESOURCE_IRQ;
    up_res[0].provider = &g_s4_up_irq_prov.base;
    up_res[0].config = (const uint8_t *)&c0;
    up_res[0].config_size = sizeof(c0);

    memset(&up_dev, 0, sizeof(up_dev));
    up_dev.name = "up_irq_dev";
    up_dev.resources = up_res;
    up_dev.resource_count = 1u;

    TEST_CHECK(g_s4_smp_irq_prov_ex.synchronize != NULL &&
               g_s4_smp_irq_prov_ex.base.validate_config != NULL &&
               g_s4_smp_irq_prov_ex.base.conflicts != NULL);
    TEST_CHECK(g_s4_smp_irq_prov_ex.base.validate_config(
                 &g_s4_smp_irq_prov_ex.base, (const uint8_t *)&c0));
    TEST_CHECK(g_s4_smp_irq_prov_ex.base.conflicts(
                 &g_s4_smp_irq_prov_ex.base,
                 (const uint8_t *)&c0, (const uint8_t *)&c0));
    TEST_CHECK(!g_s4_smp_irq_prov_ex.base.conflicts(
                 &g_s4_smp_irq_prov_ex.base,
                 (const uint8_t *)&c0, (const uint8_t *)&c1));

    TEST_CHECK(os_device_irq_attach(&up_dev, 0u, &dummy_l).code == OS_UNSUPPORTED);
    TEST_CHECK(os_device_irq_enable(&up_dev).code == OS_UNSUPPORTED);
    TEST_CHECK(os_device_irq_detach(&up_dev, 0u).code == OS_UNSUPPORTED);
    TEST_CHECK(os_device_irq_synchronize(&up_dev, 0u).code == OS_UNSUPPORTED);
    TEST_CHECK(os_device_irq_synchronize_all(&up_dev).code == OS_UNSUPPORTED);
    TEST_CHECK(g_s4_up_en_calls == 0u && g_s4_up_dis_calls == 0u &&
               g_s4_up_att_calls == 0u);

    /* Mixed SMP + UP device: enable() pre-validates all IRQs before touching IRQ 0 */
    memset(mixed_res, 0, sizeof(mixed_res));
    mixed_res[0].kind = OS_RESOURCE_IRQ;
    mixed_res[0].provider = &g_s4_smp_irq_prov.base;
    mixed_res[0].config = (const uint8_t *)&c0;
    mixed_res[0].config_size = sizeof(c0);
    mixed_res[1] = up_res[0];

    memset(&mixed_dev, 0, sizeof(mixed_dev));
    mixed_dev.name = "mixed_irq_dev";
    mixed_dev.resources = mixed_res;
    mixed_dev.resource_count = 2u;

    TEST_CHECK(os_device_irq_enable(&mixed_dev).code == OS_UNSUPPORTED);
    TEST_CHECK(g_s4_smp_en_calls[0] == 0u);
    TEST_CHECK(os_device_irq_synchronize_all(&mixed_dev).code == OS_UNSUPPORTED);
    TEST_CHECK(g_s4_smp_sync_calls[0] == 0u);

    /* 4C. Partial-failure enable() rollback disables + synchronizes IRQ 0 */
    mixed_res[1].provider = &g_s4_smp_irq_prov.base;
    mixed_res[1].config = (const uint8_t *)&c1;
    mixed_res[1].config_size = sizeof(c1);
    g_s4_smp_fail_enable_line = 1u;
    TEST_CHECK(os_device_irq_enable(&mixed_dev).code == OS_IO_ERROR);
    TEST_CHECK(g_s4_smp_en_calls[0] == 1u && g_s4_smp_dis_calls[0] == 1u &&
               g_s4_smp_sync_calls[0] == 1u);

    /* 4D. Full SMP attach -> enable -> in-flight ISR -> synchronize / detach drain */
    g_s4_smp_fail_enable_line = 99u;
    g_s4_smp_att_null_seen_inflight = 0u;
    {
      s4_flood_listener fl;
      s4_single_dispatch_arg darg = { &g_s4_slots[0] };
      smp_thread_t dt;

      memset(&fl, 0, sizeof(fl));
      fl.base.on_irq = s4_flood_on_irq;

      TEST_CHECK(os_device_irq_attach(&mixed_dev, 0u, &fl.base).code == OS_OK);
      TEST_CHECK(os_device_irq_enable(&mixed_dev).code == OS_OK);

      /* os_device_irq_synchronize_all drains in-flight ISR */
      __atomic_store_n(&fl.hold_entered, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_exited, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_once, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_start(&dt, s4_single_dispatch_thread, &darg));
      TEST_CHECK(smp_wait_u32_eq(&fl.hold_entered, 1u, 1000u));
      TEST_CHECK(os_device_irq_synchronize_all(&mixed_dev).code == OS_OK);
      TEST_CHECK(__atomic_load_n(&fl.hold_exited, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(smp_thread_join(dt));

      /* os_device_irq_detach drains in-flight ISR strictly before attach(..., NULL) */
      __atomic_store_n(&fl.hold_entered, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_exited, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&fl.hold_once, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_start(&dt, s4_single_dispatch_thread, &darg));
      TEST_CHECK(smp_wait_u32_eq(&fl.hold_entered, 1u, 1000u));
      TEST_CHECK(os_device_irq_detach(&mixed_dev, 0u).code == OS_OK);
      TEST_CHECK(__atomic_load_n(&fl.hold_exited, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(g_s4_smp_att_null_seen_inflight == 0u);
      TEST_CHECK(smp_thread_join(dt));

      /* ISR context guard on all 4 thread-only IRQ APIs */
      g_host_in_isr = true;
      TEST_CHECK(os_device_irq_attach(&mixed_dev, 0u, &fl.base).code ==
                 OS_INVALID_CONTEXT);
      TEST_CHECK(os_device_irq_detach(&mixed_dev, 0u).code ==
                 OS_INVALID_CONTEXT);
      TEST_CHECK(os_device_irq_synchronize(&mixed_dev, 0u).code ==
                 OS_INVALID_CONTEXT);
      TEST_CHECK(os_device_irq_synchronize_all(&mixed_dev).code ==
                 OS_INVALID_CONTEXT);
      g_host_in_isr = false;
    }
  }

  return 0;
}

/* =========================================================================
 * S5: Single-Lock Atomic Abort (uart, usb_serial, usb_bulk, usb_msc) +
 *     UART Close-Rollback IRQ Re-Enable + Split-CRLF Incremental Scan
 * =========================================================================
 */

typedef struct s5_uart_hw
{
  os_uart_backend base;
  os_result       rx_stop_res;
  os_result       shutdown_res;
  uint32_t        tx_poll_calls;
  uint32_t        rx_stop_calls;
  uint32_t        shutdown_calls;
  uint32_t        poll_saw_stale_abort;
  uint32_t        tx_hold_once;
  uint32_t        tx_hold_entered;
} s5_uart_hw;

static uint32_t g_s5_irq_enabled;
static uint32_t g_s5_irq_en_calls;
static uint32_t g_s5_irq_dis_calls;
static uint32_t g_s5_irq_sync_calls;
static uint32_t g_s5_irq_fail_en;
static uint32_t g_s5_irq_dis_before_rx_stop;

static os_result s5_irq_en(const s4_irq_cfg *c)
{
  (void)c;
  __atomic_fetch_add(&g_s5_irq_en_calls, 1u, __ATOMIC_RELAXED);
  if (__atomic_load_n(&g_s5_irq_fail_en, __ATOMIC_ACQUIRE) != 0u)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_PLATFORM, 0u, 0u);
    }
  __atomic_store_n(&g_s5_irq_enabled, 1u, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result s5_irq_dis(const s4_irq_cfg *c)
{
  (void)c;
  __atomic_fetch_add(&g_s5_irq_dis_calls, 1u, __ATOMIC_RELAXED);
  __atomic_store_n(&g_s5_irq_enabled, 0u, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result s5_irq_att(const s4_irq_cfg *c, os_irq_listener *l)
{
  (void)c;
  (void)l;
  return OS_RESULT_OK;
}

static os_result s5_irq_sync(const s4_irq_cfg *c)
{
  (void)c;
  __atomic_fetch_add(&g_s5_irq_sync_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER_SMP(g_s5_uart_irq_prov, s4_irq_cfg,
                    s5_irq_en, s5_irq_dis, s5_irq_att, s5_irq_sync);

static os_result s5_uart_configure(os_uart_backend *b,
                                   const os_uart_line *line,
                                   os_uart_line *actual)
{
  (void)b;
  *actual = *line;
  return OS_RESULT_OK;
}

static os_result s5_uart_tx_poll(os_uart_backend *b,
                                 const uint8_t *buf,
                                 uint32_t len,
                                 os_deadline deadline,
                                 const volatile bool *abort_flag,
                                 uint32_t *out_sent)
{
  s5_uart_hw *hw = OS_CONTAINER_OF(b, s5_uart_hw, base);
  (void)buf;
  (void)deadline;
  __atomic_fetch_add(&hw->tx_poll_calls, 1u, __ATOMIC_RELAXED);

  if (__atomic_exchange_n(&hw->tx_hold_once, 0u, __ATOMIC_ACQ_REL) != 0u)
    {
      __atomic_store_n(&hw->tx_hold_entered, 1u, __ATOMIC_RELEASE);
      while (!os_typed_abort_requested(abort_flag))
        {
          smp_yield();
        }
      *out_sent = 0u;
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_UART, 0u, 0u);
    }

  if (os_typed_abort_requested(abort_flag))
    {
      __atomic_fetch_add(&hw->poll_saw_stale_abort, 1u, __ATOMIC_RELAXED);
      *out_sent = 0u;
      return os_typed_res(OS_CANCELLED, OS_DOMAIN_UART, 0u, 0u);
    }

  *out_sent = len;
  return OS_RESULT_OK;
}

static os_result s5_uart_tx_irq(os_uart_backend *b,
                                const uint8_t *buf,
                                uint32_t len)
{
  (void)b;
  (void)buf;
  (void)len;
  return OS_RESULT_OK;
}

static uint32_t s5_uart_tx_abort(os_uart_backend *b)
{
  (void)b;
  return 0u;
}

static os_result s5_uart_rx_start_irq(os_uart_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static os_result s5_uart_rx_stop(os_uart_backend *b)
{
  s5_uart_hw *hw = OS_CONTAINER_OF(b, s5_uart_hw, base);
  hw->rx_stop_calls++;
  if (__atomic_load_n(&g_s5_irq_enabled, __ATOMIC_ACQUIRE) == 0u &&
      __atomic_load_n(&g_s5_irq_sync_calls, __ATOMIC_ACQUIRE) > 0u)
    {
      g_s5_irq_dis_before_rx_stop++;
    }
  return hw->rx_stop_res;
}

static os_result s5_uart_shutdown(os_uart_backend *b)
{
  s5_uart_hw *hw = OS_CONTAINER_OF(b, s5_uart_hw, base);
  hw->shutdown_calls++;
  return hw->shutdown_res;
}

static const os_uart_backend_ops g_s5_uart_ops =
{
  .configure = s5_uart_configure,
  .tx_poll = s5_uart_tx_poll,
  .tx_irq = s5_uart_tx_irq,
  .tx_abort = s5_uart_tx_abort,
  .rx_start_irq = s5_uart_rx_start_irq,
  .rx_stop = s5_uart_rx_stop,
  .shutdown = s5_uart_shutdown
};

typedef struct s5_uart_abort_worker_arg
{
  os_uart   u;
  os_result res;
} s5_uart_abort_worker_arg;

static smp_thread_ret_t SMP_THREAD_CALL s5_uart_send_thread(void *arg)
{
  s5_uart_abort_worker_arg *a = (s5_uart_abort_worker_arg *)arg;
  const uint8_t msg[4] = { 'A', 'B', 'C', 'D' };
  uint32_t sent = 0u;
  a->res = os_uart_send(a->u, msg, 4u, OS_DEADLINE_MS(500u), &sent);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s5_crlf_push_arg
{
  os_uart_port  *port;
  const uint8_t *bytes;
  uint32_t       len;
  uint32_t       delay_ms;
  uint32_t       done;
} s5_crlf_push_arg;

static smp_thread_ret_t SMP_THREAD_CALL s5_crlf_push_thread(void *arg)
{
  s5_crlf_push_arg *a = (s5_crlf_push_arg *)arg;
  smp_sleep_ms(a->delay_ms);
  os_uart_backend_rx_push(a->port, a->bytes, a->len, 0u);
  __atomic_store_n(&a->done, 1u, __ATOMIC_RELEASE);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s5_usb_ser_wait_arg
{
  os_usb_serial h;
  uint32_t      started;
  os_result     res;
} s5_usb_ser_wait_arg;

static smp_thread_ret_t SMP_THREAD_CALL s5_usb_ser_read_thread(void *arg)
{
  s5_usb_ser_wait_arg *a = (s5_usb_ser_wait_arg *)arg;
  uint8_t buf[16];
  uint32_t got = 0u;
  __atomic_store_n(&a->started, 1u, __ATOMIC_RELEASE);
  a->res = os_usb_serial_read(a->h, buf, sizeof(buf), OS_DEADLINE_MS(500u),
                              &got);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s5_usb_bulk_wait_arg
{
  os_usb_bulk h;
  uint32_t    started;
  os_result   res;
} s5_usb_bulk_wait_arg;

static smp_thread_ret_t SMP_THREAD_CALL s5_usb_bulk_recv_thread(void *arg)
{
  s5_usb_bulk_wait_arg *a = (s5_usb_bulk_wait_arg *)arg;
  uint8_t buf[64];
  uint32_t got = 0u;
  __atomic_store_n(&a->started, 1u, __ATOMIC_RELEASE);
  a->res = os_usb_bulk_recv_packet(a->h, buf, sizeof(buf),
                                   OS_DEADLINE_MS(500u), &got);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s5_usb_msc_wait_arg
{
  os_usb_msc h;
  uint32_t   started;
  os_result  res;
} s5_usb_msc_wait_arg;

static smp_thread_ret_t SMP_THREAD_CALL s5_usb_msc_poll_thread(void *arg)
{
  s5_usb_msc_wait_arg *a = (s5_usb_msc_wait_arg *)arg;
  __atomic_store_n(&a->started, 1u, __ATOMIC_RELEASE);
  a->res = os_usb_msc_poll_step(a->h, OS_DEADLINE_MS(500u));
  return SMP_THREAD_RET_ZERO;
}

static int test_s5_atomic_abort_and_uart_smp(void)
{
  /* 5A. UART atomic abort (zero post-abort spurious OS_CANCELLED) +
   *     close-rollback unconditional IRQ re-enable (rx_stop fail & TX-only IRQ) +
   *     split-CRLF discard_until_delim incremental scan.
   */
  {
    static os_uart_dev s_udev;
    static _Alignas(32) uint8_t s_rx_ring[64];
    os_uart_family_config_t ucfg;
    os_device_desc desc;
    s5_uart_hw hw;
    s4_irq_cfg icfg = { 0u };
    os_resource ires;
    os_uart u = OS_UART_INVALID;
    uint32_t sent = 0u;

    os_uart_family_reset();
    memset(&s_udev, 0, sizeof(s_udev));
    memset(&ucfg, 0, sizeof(ucfg));
    memset(&desc, 0, sizeof(desc));
    memset(&hw, 0, sizeof(hw));
    memset(&ires, 0, sizeof(ires));

    g_s5_irq_enabled = 0u;
    g_s5_irq_en_calls = 0u;
    g_s5_irq_dis_calls = 0u;
    g_s5_irq_sync_calls = 0u;
    g_s5_irq_fail_en = 0u;
    g_s5_irq_dis_before_rx_stop = 0u;

    ires.kind = OS_RESOURCE_IRQ;
    ires.provider = &g_s5_uart_irq_prov.base;
    ires.config = (const uint8_t *)&icfg;
    ires.config_size = sizeof(icfg);

    ucfg.initial_line.baudrate = 115200u;
    ucfg.initial_line.data_bits = 8u;
    ucfg.initial_line.parity = OS_UART_PARITY_NONE;
    ucfg.initial_line.stop_half_bits = 2u;
    ucfg.rx_ring = s_rx_ring;
    ucfg.rx_ring_bytes = sizeof(s_rx_ring);
    ucfg.rx_mode = OS_UART_RX_DELIMITED;
    ucfg.delimiter = OS_UART_DELIMITER_CRLF;
    ucfg.max_packet_bytes = 8u;
    ucfg.dma.tx_mode = OS_TRANSPORT_POLL;
    ucfg.dma.rx_mode = OS_TRANSPORT_IRQ;

    hw.base.ops = &g_s5_uart_ops;
    hw.rx_stop_res = OS_RESULT_OK;
    hw.shutdown_res = OS_RESULT_OK;

    desc.name = "uart_s5";
    desc.family = OS_FAMILY_UART;
    desc.state = OS_DEVICE_STATE_READY;
    desc.resources = &ires;
    desc.resource_count = 1u;
    desc.runtime = (uint8_t *)&s_udev;
    desc.family_config = (uint8_t *)&ucfg;

    TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_OK);
    TEST_CHECK(g_s5_irq_enabled == 1u && g_s5_irq_en_calls == 1u);

    /* Atomic abort: abort blocked tx_poll, then immediate post-abort send succeeds */
    {
      s5_uart_abort_worker_arg warg;
      smp_thread_t th;
      const uint8_t post_msg[4] = { '1', '2', '3', '4' };

      memset(&warg, 0, sizeof(warg));
      warg.u = u;
      __atomic_store_n(&hw.tx_hold_entered, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&hw.tx_hold_once, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_start(&th, s5_uart_send_thread, &warg));
      TEST_CHECK(smp_wait_u32_eq(&hw.tx_hold_entered, 1u, 1000u));

      TEST_CHECK(os_uart_abort(u).code == OS_OK);
      TEST_CHECK(smp_thread_join(th));
      TEST_CHECK(warg.res.code == OS_CANCELLED);

      /* Post-abort transfer MUST NOT observe stale tx_poll_abort */
      sent = 0u;
      TEST_CHECK(os_uart_send(u, post_msg, 4u, OS_DEADLINE_MS(200u),
                              &sent).code == OS_OK);
      TEST_CHECK(sent == 4u && hw.poll_saw_stale_abort == 0u);
    }

    /* Split-CRLF discard_until_delim incremental scan (!rx_use_dma):
     * 1. Push oversized 11B frame ending in '\r' (> max_packet_bytes=8).
     *    os_uart_read() discards it, sets discard_until_delim=true &
     *    delim_scan_prev_cr=1, and blocks waiting for the terminating '\n'.
     * 2. Peer thread pushes 1-byte '\n': incremental scan recognizes split CRLF,
     *    wakes os_uart_read(), which reports 12 dropped bytes cleanly.
     * 3. Push "OK\r" + async '\n' -> next os_uart_read() delivers "OK\r\n".
     */
    {
      const uint8_t oversized_cr[11] =
      {
        '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '\r'
      };
      const uint8_t chunk_lf[1] = { '\n' };
      const uint8_t chunk_ok[3] = { 'O', 'K', '\r' };
      uint8_t rbuf[16];
      os_uart_rx_info rinfo;
      s5_crlf_push_arg parg;
      smp_thread_t pt;

      os_uart_backend_rx_push(&s_udev.port, oversized_cr,
                              (uint32_t)sizeof(oversized_cr), 0u);

      memset(&parg, 0, sizeof(parg));
      parg.port = &s_udev.port;
      parg.bytes = chunk_lf;
      parg.len = 1u;
      parg.delay_ms = 5u;
      TEST_CHECK(smp_thread_start(&pt, s5_crlf_push_thread, &parg));

      memset(&rinfo, 0, sizeof(rinfo));
      TEST_CHECK(os_uart_read(u, rbuf, sizeof(rbuf), OS_DEADLINE_MS(500u),
                              &rinfo).code == OS_OK);
      TEST_CHECK(smp_thread_join(pt));
      TEST_CHECK(rinfo.bytes_read == 0u);
      TEST_CHECK(rinfo.dropped_bytes == 12u);
      TEST_CHECK((rinfo.flags & (uint32_t)OS_UART_RX_DROPPED) != 0u);

      os_uart_backend_rx_push(&s_udev.port, chunk_ok,
                              (uint32_t)sizeof(chunk_ok), 0u);
      memset(&parg, 0, sizeof(parg));
      parg.port = &s_udev.port;
      parg.bytes = chunk_lf;
      parg.len = 1u;
      parg.delay_ms = 5u;
      TEST_CHECK(smp_thread_start(&pt, s5_crlf_push_thread, &parg));

      memset(&rinfo, 0, sizeof(rinfo));
      TEST_CHECK(os_uart_read(u, rbuf, sizeof(rbuf), OS_DEADLINE_MS(500u),
                              &rinfo).code == OS_OK);
      TEST_CHECK(smp_thread_join(pt));
      TEST_CHECK(rinfo.bytes_read == 4u);
      TEST_CHECK(memcmp(rbuf, "OK\r\n", 4u) == 0);
      TEST_CHECK((rinfo.flags & (uint32_t)OS_UART_RX_PACKET) != 0u);
    }

    /* Close-rollback Subcase 1: rx_stop() fails -> IRQ disabled+synced before
     * rx_stop(), then unconditionally re-enabled on rollback!
     */
    hw.rx_stop_res = os_typed_res(OS_BUSY, OS_DOMAIN_UART, 0u, 0u);
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(200u)).code == OS_BUSY);
    TEST_CHECK(g_s5_irq_dis_before_rx_stop >= 1u);
    TEST_CHECK(g_s5_irq_enabled == 1u && g_s5_irq_en_calls == 2u);

    hw.rx_stop_res = OS_RESULT_OK;
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(200u)).code == OS_OK);
    os_uart_family_reset();

    /* Close-rollback Subcase 2: TX-only IRQ mode (rx_ring_bytes=0, need_restart_rx=false)
     * with shutdown() failure MUST still unconditionally re-enable IRQ!
     */
    memset(&s_udev, 0, sizeof(s_udev));
    memset(&hw, 0, sizeof(hw));
    hw.base.ops = &g_s5_uart_ops;
    hw.rx_stop_res = OS_RESULT_OK;
    hw.shutdown_res = os_typed_res(OS_BUSY, OS_DOMAIN_UART, 0u, 0u);
    ucfg.rx_ring = NULL;
    ucfg.rx_ring_bytes = 0u;
    ucfg.rx_mode = OS_UART_RX_DISABLED;
    ucfg.delimiter = OS_UART_DELIMITER_NONE;
    ucfg.max_packet_bytes = 0u;
    ucfg.dma.tx_mode = OS_TRANSPORT_IRQ;
    ucfg.dma.rx_mode = OS_TRANSPORT_POLL;

    g_s5_irq_enabled = 0u;
    g_s5_irq_en_calls = 0u;
    g_s5_irq_dis_calls = 0u;
    g_s5_irq_sync_calls = 0u;
    g_s5_irq_fail_en = 0u;

    TEST_CHECK(os_uart_register_device(&desc, &hw.base).code == OS_OK);
    TEST_CHECK(os_uart_open_device(&desc, &u).code == OS_OK);
    TEST_CHECK(g_s5_irq_enabled == 1u && g_s5_irq_en_calls == 1u);

    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(200u)).code == OS_BUSY);
    TEST_CHECK(g_s5_irq_enabled == 1u && g_s5_irq_en_calls == 2u);

    hw.shutdown_res = OS_RESULT_OK;
    TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(200u)).code == OS_OK);
    os_uart_family_reset();
  }

  /* 5B. Single-lock atomic abort across usb_serial, usb_bulk, usb_msc */
  {
    static os_usb_dev_instance s_udev;
    static os_usb_serial_instance s_ser;
    static os_usb_bulk_instance s_blk;
    static os_usb_msc_instance s_msc;
    static _Alignas(32) uint8_t s_ser_rx_ring[256];
    static _Alignas(32) uint8_t s_ser_rx_pkt[64];
    static _Alignas(32) uint8_t s_ser_tx[64];
    static _Alignas(32) uint8_t s_blk_rx[64];
    static _Alignas(32) uint8_t s_blk_tx[64];
    static _Alignas(32) uint8_t s_msc_io[1024];
    static _Alignas(32) uint8_t s_msc_cbw[64];

    os_usb_dev_family_config_t dev_cfg;
    os_usb_serial_family_config_t ser_cfg;
    os_usb_bulk_family_config_t blk_cfg;
    os_usb_msc_family_config_t msc_cfg;
    os_device_desc devs[4];
    smp_mock_udc udc;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    os_usb_serial ser_h = OS_USB_SERIAL_INVALID;
    os_usb_bulk blk_h = OS_USB_BULK_INVALID;
    os_usb_msc msc_h = OS_USB_MSC_INVALID;

    os_usb_serial_family_reset();
    os_usb_bulk_family_reset();
    os_usb_msc_family_reset();
    os_usb_dev_family_reset();

    memset(&s_udev, 0, sizeof(s_udev));
    memset(&s_ser, 0, sizeof(s_ser));
    memset(&s_blk, 0, sizeof(s_blk));
    memset(&s_msc, 0, sizeof(s_msc));
    memset(&udc, 0, sizeof(udc));
    memset(devs, 0, sizeof(devs));
    spin_lock_init(&udc.lock);
    udc.base.ops = &g_smp_udc_ops;

    smp_init_usb_dev_cfg(&dev_cfg, false, 8u);
    dev_cfg.hs_capable = false;

    memset(&ser_cfg, 0, sizeof(ser_cfg));
    ser_cfg.rx_ring_buf = s_ser_rx_ring;
    ser_cfg.rx_ring_bytes = sizeof(s_ser_rx_ring);
    ser_cfg.rx_pkt_buf = s_ser_rx_pkt;
    ser_cfg.rx_pkt_bytes = sizeof(s_ser_rx_pkt);
    ser_cfg.tx_buf = s_ser_tx;
    ser_cfg.tx_buf_bytes = sizeof(s_ser_tx);
    ser_cfg.fs_mps = 64u;
    ser_cfg.hs_mps = 64u;
    ser_cfg.first_interface = 0u;
    ser_cfg.interface_count = 2u;
    ser_cfg.ep_int_in = 1u;
    ser_cfg.ep_bulk_in = 2u;
    ser_cfg.ep_bulk_out = 2u;
    ser_cfg.require_dtr = false;

    memset(&blk_cfg, 0, sizeof(blk_cfg));
    blk_cfg.rx_buf = s_blk_rx;
    blk_cfg.rx_buf_bytes = sizeof(s_blk_rx);
    blk_cfg.tx_buf = s_blk_tx;
    blk_cfg.tx_buf_bytes = sizeof(s_blk_tx);
    blk_cfg.fs_mps = 64u;
    blk_cfg.hs_mps = 64u;
    blk_cfg.first_interface = 2u;
    blk_cfg.ep_bulk_in = 3u;
    blk_cfg.ep_bulk_out = 3u;

    memset(&msc_cfg, 0, sizeof(msc_cfg));
    msc_cfg.vendor_str = "ICS     ";
    msc_cfg.product_str = "SMP Test Drive  ";
    msc_cfg.revision_str = "1.00";
    msc_cfg.io_buf = s_msc_io;
    msc_cfg.io_buf_bytes = sizeof(s_msc_io);
    msc_cfg.cbw_csw_buf = s_msc_cbw;
    msc_cfg.cbw_csw_bytes = sizeof(s_msc_cbw);
    msc_cfg.fs_mps = 64u;
    msc_cfg.hs_mps = 64u;
    msc_cfg.first_interface = 3u;
    msc_cfg.ep_bulk_in = 4u;
    msc_cfg.ep_bulk_out = 4u;

    devs[0].name = "usb_s5";
    devs[0].family = OS_FAMILY_USB_DEV;
    devs[0].state = OS_DEVICE_STATE_READY;
    devs[0].runtime = (uint8_t *)&s_udev;
    devs[0].family_config = (uint8_t *)&dev_cfg;

    devs[1].name = "ser_s5";
    devs[1].parent = &devs[0];
    devs[1].family = OS_FAMILY_USB_SERIAL;
    devs[1].state = OS_DEVICE_STATE_READY;
    devs[1].runtime = (uint8_t *)&s_ser;
    devs[1].family_config = (uint8_t *)&ser_cfg;

    devs[2].name = "blk_s5";
    devs[2].parent = &devs[0];
    devs[2].family = OS_FAMILY_USB_BULK;
    devs[2].state = OS_DEVICE_STATE_READY;
    devs[2].runtime = (uint8_t *)&s_blk;
    devs[2].family_config = (uint8_t *)&blk_cfg;

    devs[3].name = "msc_s5";
    devs[3].parent = &devs[0];
    devs[3].family = OS_FAMILY_USB_MSC;
    devs[3].state = OS_DEVICE_STATE_READY;
    devs[3].runtime = (uint8_t *)&s_msc;
    devs[3].family_config = (uint8_t *)&msc_cfg;

    TEST_CHECK(os_usb_dev_register_device(&devs[0], &udc.base).code == OS_OK);
    udc.port = os_usb_dev_port_from_device(&devs[0]);
    TEST_CHECK(os_usb_serial_driver.probe(&devs[1], NULL).code == OS_OK);
    TEST_CHECK(os_usb_bulk_driver.probe(&devs[2], NULL).code == OS_OK);
    TEST_CHECK(os_usb_msc_driver.probe(&devs[3], NULL).code == OS_OK);

    TEST_CHECK(os_usb_dev_open_device(&devs[0], &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    smp_send_ep0_setup_irq(&udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 1u, 0u, 0u);
    smp_send_ep0_setup_irq(&udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, 0u);

    /* usb_serial abort -> wakes waiter, post-abort read succeeds */
    TEST_CHECK(os_usb_serial_open_device(&devs[1], &ser_h).code == OS_OK);
    {
      s5_usb_ser_wait_arg wa = { ser_h, 0u, OS_RESULT_OK };
      smp_thread_t th;
      uint8_t out_b[8];
      uint32_t got = 0u;

      TEST_CHECK(smp_thread_start(&th, s5_usb_ser_read_thread, &wa));
      TEST_CHECK(smp_wait_u32_eq(&wa.started, 1u, 1000u));
      smp_sleep_ms(5u);
      TEST_CHECK(os_usb_serial_abort(ser_h).code == OS_OK);
      TEST_CHECK(smp_thread_join(th));
      TEST_CHECK(wa.res.code == OS_CANCELLED);

      /* Post-abort transfer succeeds cleanly */
      TEST_CHECK(udc.out[2].armed && udc.out[2].buf != NULL);
      memcpy(udc.out[2].buf, "HI", 2u);
      udc.out[2].armed = false;
      os_usb_udc_on_ep_out_done(udc.port, os_usb_ep_addr_out(2u), 2u);
      TEST_CHECK(os_usb_serial_read(ser_h, out_b, sizeof(out_b),
                                    OS_DEADLINE_MS(200u), &got).code == OS_OK);
      TEST_CHECK(got == 2u && memcmp(out_b, "HI", 2u) == 0);
    }

    /* usb_bulk abort -> wakes waiter, post-abort recv succeeds */
    TEST_CHECK(os_usb_bulk_open_device(&devs[2], &blk_h).code == OS_OK);
    {
      s5_usb_bulk_wait_arg wa = { blk_h, 0u, OS_RESULT_OK };
      smp_thread_t th;
      uint8_t out_b[64];
      uint32_t got = 0u;

      TEST_CHECK(smp_thread_start(&th, s5_usb_bulk_recv_thread, &wa));
      TEST_CHECK(smp_wait_u32_eq(&wa.started, 1u, 1000u));
      smp_sleep_ms(5u);
      TEST_CHECK(os_usb_bulk_abort(blk_h).code == OS_OK);
      TEST_CHECK(smp_thread_join(th));
      TEST_CHECK(wa.res.code == OS_CANCELLED);

      TEST_CHECK(udc.out[3].armed && udc.out[3].buf != NULL);
      memcpy(udc.out[3].buf, "PKT", 3u);
      udc.out[3].armed = false;
      os_usb_udc_on_ep_out_done(udc.port, os_usb_ep_addr_out(3u), 3u);
      TEST_CHECK(os_usb_bulk_recv_packet(blk_h, out_b, sizeof(out_b),
                                         OS_DEADLINE_MS(200u),
                                         &got).code == OS_OK);
      TEST_CHECK(got == 3u && memcmp(out_b, "PKT", 3u) == 0);
    }

    /* usb_msc abort -> wakes waiter, post-abort poll_step times out cleanly (not OS_CANCELLED) */
    TEST_CHECK(os_usb_msc_open_device(&devs[3], &msc_h).code == OS_OK);
    {
      s5_usb_msc_wait_arg wa = { msc_h, 0u, OS_RESULT_OK };
      smp_thread_t th;

      TEST_CHECK(smp_thread_start(&th, s5_usb_msc_poll_thread, &wa));
      TEST_CHECK(smp_wait_u32_eq(&wa.started, 1u, 1000u));
      smp_sleep_ms(5u);
      TEST_CHECK(os_usb_msc_abort(msc_h).code == OS_OK);
      TEST_CHECK(smp_thread_join(th));
      TEST_CHECK(wa.res.code == OS_CANCELLED);

      TEST_CHECK(os_usb_msc_poll_step(msc_h, OS_DEADLINE_IMMEDIATE).code ==
                 OS_TIMEOUT);
    }

    TEST_CHECK(os_usb_serial_close(ser_h, OS_DEADLINE_MS(200u)).code == OS_OK);
    TEST_CHECK(os_usb_bulk_close(blk_h, OS_DEADLINE_MS(200u)).code == OS_OK);
    TEST_CHECK(os_usb_msc_close(msc_h, OS_DEADLINE_MS(200u)).code == OS_OK);
    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(200u)).code == OS_OK);

    os_usb_serial_family_reset();
    os_usb_bulk_family_reset();
    os_usb_msc_family_reset();
    os_usb_dev_family_reset();
  }

  return 0;
}

/* =========================================================================
 * S6: jpeg finish_active_job (job_active=false -> abort_ref drain -> abort_hw)
 * =========================================================================
 */

typedef struct s6_jpeg_hw
{
  os_jpeg_backend base;
  uint32_t        in_signal_abort;
  uint32_t        decode_calls;
  uint32_t        abort_hw_calls;
  uint32_t        signal_abort_calls;
  uint32_t        overlap_violations;
  uint32_t        job_started;
} s6_jpeg_hw;

static os_result s6_jpeg_decode_mcu(os_jpeg_backend *b,
                                    const os_jpeg_decode_mcu_req *req,
                                    os_jpeg_mcu_consumer *consumer,
                                    os_deadline deadline)
{
  s6_jpeg_hw *hw = OS_CONTAINER_OF(b, s6_jpeg_hw, base);
  uint32_t i;
  (void)req;
  (void)consumer;
  (void)deadline;

  __atomic_fetch_add(&hw->decode_calls, 1u, __ATOMIC_RELAXED);
  __atomic_store_n(&hw->job_started, 1u, __ATOMIC_RELEASE);
  for (i = 0u; i < 20u; i++)
    {
      if (os_jpeg_backend_is_cancelled(b))
        {
          return os_typed_res(OS_CANCELLED, OS_DOMAIN_JPEG, 0u, 0u);
        }
      smp_sleep_ms(1u);
    }
  return os_typed_res(OS_IO_ERROR, OS_DOMAIN_JPEG, 0u, 0u);
}

static void s6_jpeg_signal_abort(os_jpeg_backend *b)
{
  s6_jpeg_hw *hw = OS_CONTAINER_OF(b, s6_jpeg_hw, base);
  __atomic_fetch_add(&hw->in_signal_abort, 1u, __ATOMIC_ACQ_REL);
  __atomic_fetch_add(&hw->signal_abort_calls, 1u, __ATOMIC_RELAXED);
  smp_sleep_ms(4u);
  __atomic_fetch_sub(&hw->in_signal_abort, 1u, __ATOMIC_RELEASE);
}

static os_result s6_jpeg_abort_hw(os_jpeg_backend *b)
{
  s6_jpeg_hw *hw = OS_CONTAINER_OF(b, s6_jpeg_hw, base);
  if (__atomic_load_n(&hw->in_signal_abort, __ATOMIC_ACQUIRE) != 0u)
    {
      __atomic_fetch_add(&hw->overlap_violations, 1u, __ATOMIC_RELAXED);
    }
  __atomic_fetch_add(&hw->abort_hw_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static const os_jpeg_backend_ops g_s6_jpeg_ops =
{
  .decode_mcu = s6_jpeg_decode_mcu,
  .signal_abort = s6_jpeg_signal_abort,
  .abort_hw = s6_jpeg_abort_hw
};

typedef struct s6_abort_storm_arg
{
  os_jpeg     h;
  s6_jpeg_hw *hw;
  uint32_t    stop;
} s6_abort_storm_arg;

static smp_thread_ret_t SMP_THREAD_CALL s6_abort_storm_thread(void *arg)
{
  s6_abort_storm_arg *a = (s6_abort_storm_arg *)arg;
  while (__atomic_load_n(&a->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      if (__atomic_exchange_n(&a->hw->job_started, 0u, __ATOMIC_ACQ_REL) != 0u)
        {
          (void)os_jpeg_abort(a->h);
        }
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

static size_t s6_build_min_jpeg(uint8_t *out)
{
  size_t n = 0u;
  uint32_t i;

  /* SOI */
  out[n++] = 0xFFu; out[n++] = 0xD8u;
  /* DQT (8-bit, 64 bytes) */
  out[n++] = 0xFFu; out[n++] = 0xDBu;
  out[n++] = 0x00u; out[n++] = 67u;
  out[n++] = 0x00u;
  for (i = 0u; i < 64u; i++) { out[n++] = 16u; }
  /* SOF0: 8x8 grayscale (Nf=1, 8-bit) */
  out[n++] = 0xFFu; out[n++] = 0xC0u;
  out[n++] = 0x00u; out[n++] = 11u;
  out[n++] = 8u;
  out[n++] = 0x00u; out[n++] = 8u;
  out[n++] = 0x00u; out[n++] = 8u;
  out[n++] = 1u;
  out[n++] = 1u; out[n++] = 0x11u; out[n++] = 0u;
  /* SOS */
  out[n++] = 0xFFu; out[n++] = 0xDAu;
  out[n++] = 0x00u; out[n++] = 8u;
  out[n++] = 1u;
  out[n++] = 1u; out[n++] = 0x00u;
  out[n++] = 0u; out[n++] = 63u; out[n++] = 0u;
  /* Minimal entropy payload + EOI */
  out[n++] = 0x00u;
  out[n++] = 0xFFu; out[n++] = 0xD9u;
  return n;
}

static int test_s6_jpeg_finish_active_job_vs_abort(void)
{
  static os_jpeg_dev s_jdev;
  os_jpeg_family_config_t jcfg;
  os_device_desc desc;
  s6_jpeg_hw hw;
  os_jpeg h = OS_JPEG_INVALID;
  os_surface surf;
  os_surface_spec spec;
  uint8_t jpg[160];
  size_t jpg_len;
  s6_abort_storm_arg storm;
  smp_thread_t th;
  uint32_t iter;

  TEST_CHECK(smp_setup_dma_topology() == 0);
  os_jpeg_family_reset();

  memset(&s_jdev, 0, sizeof(s_jdev));
  memset(&jcfg, 0, sizeof(jcfg));
  memset(&desc, 0, sizeof(desc));
  memset(&hw, 0, sizeof(hw));

  hw.base.ops = &g_s6_jpeg_ops;
  hw.base.mode = OS_JPEG_BACKEND_MCU_YCBCR;
  hw.base.dma_master_id = SMP_MASTER_JPEG;
  hw.base.info.caps = (uint32_t)(OS_JPEG_CAP_DECODE |
                                 OS_JPEG_CAP_CHROMA_GRAY |
                                 OS_JPEG_CAP_MJPEG_AUTO_DHT);
  hw.base.info.supported_pixel_formats =
    (uint32_t)OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.clock_hz = 100000000u;
  hw.base.info.mcu_buf_bytes = 768u;
  hw.base.info.max_width = 64u;
  hw.base.info.max_height = 64u;
  hw.base.info.surface_align_bytes = 32u;
  hw.base.info.src_align_bytes = 1u;

  desc.name = "jpeg_s6";
  desc.family = OS_FAMILY_JPEG;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&s_jdev;
  desc.family_config = (uint8_t *)&jcfg;

  TEST_CHECK(os_jpeg_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&desc, &h).code == OS_OK);

  memset(&spec, 0, sizeof(spec));
  spec.width = 8u;
  spec.height = 8u;
  spec.format = OS_PIXEL_FMT_RGB565;
  memset(&surf, 0, sizeof(surf));
  TEST_CHECK(os_jpeg_surface_alloc(h, &spec, OS_DMA_ALLOC_FAST,
                                   &surf).code == OS_OK);

  jpg_len = s6_build_min_jpeg(jpg);

  memset(&storm, 0, sizeof(storm));
  storm.h = h;
  storm.hw = &hw;
  TEST_CHECK(smp_thread_start(&th, s6_abort_storm_thread, &storm));

  for (iter = 0u; iter < 12u; iter++)
    {
      os_result r = os_jpeg_decode(h, jpg, jpg_len, &surf, NULL,
                                   OS_DEADLINE_MS(500u));
      TEST_CHECK(r.code == OS_CANCELLED || r.code == OS_IO_ERROR);
    }

  __atomic_store_n(&storm.stop, 1u, __ATOMIC_RELEASE);
  TEST_CHECK(smp_thread_join(th));

  TEST_CHECK(hw.decode_calls > 0u);
  TEST_CHECK(hw.abort_hw_calls == hw.decode_calls);
  TEST_CHECK(hw.signal_abort_calls > 0u);
  TEST_CHECK(hw.overlap_violations == 0u);

  TEST_CHECK(os_surface_free(&surf).code == OS_OK);
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_MS(200u)).code == OS_OK);
  os_jpeg_family_reset();
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * S7: gpio debounce_pending + debounce_seq + Level-2 + wd_start<0 Rollback
 * =========================================================================
 */

typedef struct s7_gpio_hw
{
  os_gpio_backend base;
  uint32_t        phys_high;
  uint32_t        edge_mask;
} s7_gpio_hw;

static os_result s7_gpio_read(os_gpio_backend *b, bool *out_high)
{
  s7_gpio_hw *hw = OS_CONTAINER_OF(b, s7_gpio_hw, base);
  *out_high = __atomic_load_n(&hw->phys_high, __ATOMIC_ACQUIRE) != 0u;
  return OS_RESULT_OK;
}

static os_result s7_gpio_set_edge(os_gpio_backend *b, uint32_t mask)
{
  s7_gpio_hw *hw = OS_CONTAINER_OF(b, s7_gpio_hw, base);
  __atomic_store_n(&hw->edge_mask, mask, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static os_result s7_gpio_shutdown(os_gpio_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_s7_gpio_ops =
{
  .read_phys = s7_gpio_read,
  .set_irq_edge = s7_gpio_set_edge,
  .shutdown = s7_gpio_shutdown
};

typedef struct s7_listener_ctx
{
  os_gpio_listener base;
  uint32_t         events;
  uint32_t         detached;
  uint32_t         stale_cb_violations;
} s7_listener_ctx;

static void s7_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  s7_listener_ctx *lc = OS_CONTAINER_OF(self, s7_listener_ctx, base);
  (void)ev;
  if (__atomic_load_n(&lc->detached, __ATOMIC_ACQUIRE) != 0u)
    {
      __atomic_fetch_add(&lc->stale_cb_violations, 1u, __ATOMIC_RELAXED);
    }
  __atomic_fetch_add(&lc->events, 1u, __ATOMIC_RELAXED);
}

typedef struct s7_stress_ctx
{
  os_gpio_dev     *line;
  s7_gpio_hw      *hw;
  os_gpio          h;
  s7_listener_ctx *lc;
  uint32_t         stop;
} s7_stress_ctx;

static smp_thread_ret_t SMP_THREAD_CALL s7_edge_thread(void *arg)
{
  s7_stress_ctx *ctx = (s7_stress_ctx *)arg;
  uint32_t toggle = 0u;

  while (__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      bool hi = ((toggle++ & 1u) != 0u);
      bool prev = g_host_in_isr;
      __atomic_store_n(&ctx->hw->phys_high, hi ? 1u : 0u, __ATOMIC_RELEASE);
      g_host_in_isr = true;
      os_gpio_backend_irq_event(ctx->line,
                                hi ? OS_GPIO_PHYS_EDGE_RISING
                                   : OS_GPIO_PHYS_EDGE_FALLING,
                                hi);
      g_host_in_isr = prev;
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

static smp_thread_ret_t SMP_THREAD_CALL s7_wdog_thread(void *arg)
{
  s7_stress_ctx *ctx = (s7_stress_ctx *)arg;
  while (__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      host_wdog_advance_ticks(5u);
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

static int test_s7_gpio_debounce_smp_and_wd_fail(void)
{
  static os_gpio_dev s_gdev;
  os_gpio_family_config_t gcfg;
  os_device_desc desc;
  s7_gpio_hw hw;
  s7_listener_ctx lc;
  os_gpio h = OS_GPIO_INVALID;
  s7_stress_ctx sctx;
  smp_thread_t t_edge;
  smp_thread_t t_wdog;
  uint32_t iter;

  host_fault_inject_reset();
  os_gpio_family_reset();
  memset(&s_gdev, 0, sizeof(s_gdev));
  memset(&gcfg, 0, sizeof(gcfg));
  memset(&desc, 0, sizeof(desc));
  memset(&hw, 0, sizeof(hw));
  memset(&lc, 0, sizeof(lc));

  gcfg.caps = (uint32_t)(OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ);
  gcfg.debounce_ms = 10u;
  gcfg.initial_direction = OS_GPIO_DIR_INPUT;
  gcfg.initial_pull = OS_GPIO_PULL_NONE;
  gcfg.active_low = false;

  hw.base.ops = &g_s7_gpio_ops;
  hw.phys_high = 0u;
  lc.base.on_edge = s7_on_edge;

  desc.name = "gpio_s7";
  desc.family = OS_FAMILY_GPIO;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&s_gdev;
  desc.family_config = (uint8_t *)&gcfg;

  TEST_CHECK(os_gpio_register_device(&desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(h, &lc.base, OS_GPIO_EDGE_BOTH).code == OS_OK);

  /* 7A. wd_start() < 0 rollback clears debounce_pending cleanly */
  host_fault_inject_wd_start_err(-ENOMEM, 1u);
  __atomic_store_n(&hw.phys_high, 1u, __ATOMIC_RELEASE);
  g_host_in_isr = true;
  os_gpio_backend_irq_event(&s_gdev, OS_GPIO_PHYS_EDGE_RISING, true);
  g_host_in_isr = false;
  TEST_CHECK(host_fault_inject_wd_start_hits() == 1u);
  TEST_CHECK(!s_gdev.debounce_pending);
  host_fault_inject_reset();

  /* Subsequent normal edge settles cleanly */
  g_host_in_isr = true;
  os_gpio_backend_irq_event(&s_gdev, OS_GPIO_PHYS_EDGE_RISING, true);
  g_host_in_isr = false;
  TEST_CHECK(s_gdev.debounce_pending);
  host_wdog_advance_ticks(20u);
  TEST_CHECK(!s_gdev.debounce_pending);
  TEST_CHECK(__atomic_load_n(&lc.events, __ATOMIC_ACQUIRE) == 1u);

  /* 7B. Multi-thread concurrent edges + wdog expiry + cancel_debounce_timer() */
  memset(&sctx, 0, sizeof(sctx));
  sctx.line = &s_gdev;
  sctx.hw = &hw;
  sctx.h = h;
  sctx.lc = &lc;

  TEST_CHECK(smp_thread_start(&t_edge, s7_edge_thread, &sctx));
  TEST_CHECK(smp_thread_start(&t_wdog, s7_wdog_thread, &sctx));

  for (iter = 0u; iter < 40u; iter++)
    {
      TEST_CHECK(os_gpio_set_listener(h, NULL, 0u).code == OS_OK);
      __atomic_store_n(&lc.detached, 1u, __ATOMIC_RELEASE);
      smp_sleep_ms(1u);
      __atomic_store_n(&lc.detached, 0u, __ATOMIC_RELEASE);
      TEST_CHECK(os_gpio_set_listener(h, &lc.base,
                                      OS_GPIO_EDGE_BOTH).code == OS_OK);
      smp_sleep_ms(1u);
    }

  __atomic_store_n(&sctx.stop, 1u, __ATOMIC_RELEASE);
  TEST_CHECK(smp_thread_join(t_edge));
  TEST_CHECK(smp_thread_join(t_wdog));

  TEST_CHECK(__atomic_load_n(&lc.stale_cb_violations, __ATOMIC_ACQUIRE) == 0u);
  TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(200u)).code == OS_OK);
  TEST_CHECK(!s_gdev.debounce_pending);
  os_gpio_family_reset();
  return 0;
}

/* =========================================================================
 * S8: usb_dev_ep CONNECTED/STOPPING/RESETTING + xfer_active +
 *     usb_net rx_parsing/Stage-2/NTB + 4-Class ep_gen Stale Rejection
 * =========================================================================
 */

static os_irq_smp_slot g_s8_irq_slot;
static uint32_t g_s8_sync_calls;
static uint32_t g_s8_sync_active_maps[8];
static uint32_t g_s8_sync_record_count;

static os_result s8_irq_en(const s4_irq_cfg *c)
{
  (void)c;
  os_irq_smp_enable(&g_s8_irq_slot);
  return OS_RESULT_OK;
}

static os_result s8_irq_dis(const s4_irq_cfg *c)
{
  (void)c;
  os_irq_smp_disable(&g_s8_irq_slot);
  return OS_RESULT_OK;
}

static os_result s8_irq_att(const s4_irq_cfg *c, os_irq_listener *l)
{
  (void)c;
  if (l == NULL)
    {
      os_irq_smp_detach(&g_s8_irq_slot);
      return OS_RESULT_OK;
    }
  return os_irq_smp_attach(&g_s8_irq_slot, l);
}

static os_result s8_irq_sync(const s4_irq_cfg *c)
{
  uint32_t idx;
  uint32_t active_maps;
  irqstate_t flags;
  (void)c;

  flags = spin_lock_irqsave(&g_os_dma_lock);
  active_maps = g_os_dma_active_mappings;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  idx = __atomic_fetch_add(&g_s8_sync_calls, 1u, __ATOMIC_ACQ_REL);
  if (idx < 8u)
    {
      g_s8_sync_active_maps[idx] = active_maps;
      __atomic_store_n(&g_s8_sync_record_count, idx + 1u, __ATOMIC_RELEASE);
    }

  os_irq_smp_synchronize(&g_s8_irq_slot);
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER_SMP(g_s8_usb_irq_prov, s4_irq_cfg,
                    s8_irq_en, s8_irq_dis, s8_irq_att, s8_irq_sync);

typedef struct s8_mock_fn
{
  os_usb_function base;
  uint32_t        ep_in_calls;
  uint32_t        ep_out_calls;
  uint32_t        last_in_gen;
  uint32_t        last_out_gen;
  uint32_t        reset_calls;
} s8_mock_fn;

static void s8_fn_on_ep_in_done(os_usb_function *fn,
                                uint8_t ep_addr,
                                uint32_t ep_gen,
                                uint32_t xferred,
                                os_result status)
{
  s8_mock_fn *f = OS_CONTAINER_OF(fn, s8_mock_fn, base);
  (void)ep_addr;
  (void)xferred;
  (void)status;
  __atomic_store_n(&f->last_in_gen, ep_gen, __ATOMIC_RELEASE);
  __atomic_fetch_add(&f->ep_in_calls, 1u, __ATOMIC_RELAXED);
}

static void s8_fn_on_ep_out_done(os_usb_function *fn,
                                 uint8_t ep_addr,
                                 uint32_t ep_gen,
                                 uint32_t xferred,
                                 os_result status)
{
  s8_mock_fn *f = OS_CONTAINER_OF(fn, s8_mock_fn, base);
  (void)ep_addr;
  (void)xferred;
  (void)status;
  __atomic_store_n(&f->last_out_gen, ep_gen, __ATOMIC_RELEASE);
  __atomic_fetch_add(&f->ep_out_calls, 1u, __ATOMIC_RELAXED);
}

static void s8_fn_on_reset(os_usb_function *fn)
{
  s8_mock_fn *f = OS_CONTAINER_OF(fn, s8_mock_fn, base);
  __atomic_fetch_add(&f->reset_calls, 1u, __ATOMIC_RELAXED);
}

static const os_usb_function_ops g_s8_fn_ops =
{
  .on_ep_in_done = s8_fn_on_ep_in_done,
  .on_ep_out_done = s8_fn_on_ep_out_done,
  .on_reset = s8_fn_on_reset
};

typedef struct s8_ep_done_isr_ctx
{
  os_irq_listener  irq_l;
  os_usb_dev_port *port;
  uint8_t          ep_out;
  uint32_t         xferred;
  uint32_t         isr_exited;
} s8_ep_done_isr_ctx;

static uint32_t g_s8_inv_pause_arm;
static uint32_t g_s8_inv_entered;
static uint32_t g_s8_inv_release;

static void s8_inv_pause_hook(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  if (__atomic_exchange_n(&g_s8_inv_pause_arm, 0u, __ATOMIC_ACQ_REL) != 0u)
    {
      __atomic_store_n(&g_s8_inv_entered, 1u, __ATOMIC_RELEASE);
      while (__atomic_load_n(&g_s8_inv_release, __ATOMIC_ACQUIRE) == 0u)
        {
          smp_sleep_ms(1u);
        }
    }
}

static void s8_ep_done_on_irq(os_irq_listener *self)
{
  s8_ep_done_isr_ctx *ctx = OS_CONTAINER_OF(self, s8_ep_done_isr_ctx, irq_l);
  os_usb_udc_on_ep_out_done(ctx->port, ctx->ep_out, ctx->xferred);
}

static smp_thread_ret_t SMP_THREAD_CALL s8_ep_done_thread(void *arg)
{
  s8_ep_done_isr_ctx *ctx = (s8_ep_done_isr_ctx *)arg;
  bool prev = g_host_in_isr;
  g_host_in_isr = true;
  os_irq_smp_dispatch(&g_s8_irq_slot);
  g_host_in_isr = prev;
  __atomic_store_n(&ctx->isr_exited, 1u, __ATOMIC_RELEASE);
  return SMP_THREAD_RET_ZERO;
}

typedef struct s8_ep_abort_arg
{
  os_usb_dev_port *port;
  uint8_t          ep_addr;
  uint32_t         ep_gen;
  bool             use_if_seq;
  uint32_t         expected_seq;
  uint32_t         done;
  os_result        res;
} s8_ep_abort_arg;

static smp_thread_ret_t SMP_THREAD_CALL s8_ep_abort_thread(void *arg)
{
  s8_ep_abort_arg *a = (s8_ep_abort_arg *)arg;
  if (a->use_if_seq)
    {
      a->res = usb_dev_ep_abort_if_seq(a->port, a->ep_addr, a->ep_gen,
                                       a->expected_seq);
    }
  else
    {
      os_usb_dev_ep_abort(a->port, a->ep_addr, a->ep_gen);
      a->res = OS_RESULT_OK;
    }
  __atomic_store_n(&a->done, 1u, __ATOMIC_RELEASE);
  return SMP_THREAD_RET_ZERO;
}

static uint32_t g_s8_stop_entered;
static uint32_t g_s8_stop_release;

static void s8_stop_pause_hook(smp_mock_udc *u)
{
  (void)u;
  __atomic_store_n(&g_s8_stop_entered, 1u, __ATOMIC_RELEASE);
  while (__atomic_load_n(&g_s8_stop_release, __ATOMIC_ACQUIRE) == 0u)
    {
      smp_sleep_ms(1u);
    }
}

typedef struct s8_disc_arg
{
  os_usb_dev       dev_h;
  os_usb_dev_port *port;
  os_usb_function *fn;
  bool             use_unregister;
  uint32_t         started;
  os_result        res;
} s8_disc_arg;

static smp_thread_ret_t SMP_THREAD_CALL s8_disc_thread(void *arg)
{
  s8_disc_arg *a = (s8_disc_arg *)arg;
  __atomic_store_n(&a->started, 1u, __ATOMIC_RELEASE);
  if (a->use_unregister)
    {
      a->res = os_usb_dev_unregister_function(a->port, a->fn);
    }
  else
    {
      a->res = os_usb_dev_disconnect(a->dev_h);
    }
  return SMP_THREAD_RET_ZERO;
}

typedef struct s8_watch_pause_ctx
{
  os_usb_dev_listener base;
  uint32_t            arm;
  uint32_t            entered;
  uint32_t            release;
} s8_watch_pause_ctx;

static void s8_watch_on_ev(os_usb_dev_listener *self, uint32_t events)
{
  s8_watch_pause_ctx *wc = OS_CONTAINER_OF(self, s8_watch_pause_ctx, base);
  (void)events;
  if (__atomic_exchange_n(&wc->arm, 0u, __ATOMIC_ACQ_REL) != 0u)
    {
      __atomic_store_n(&wc->entered, 1u, __ATOMIC_RELEASE);
      while (__atomic_load_n(&wc->release, __ATOMIC_ACQUIRE) == 0u)
        {
          smp_sleep_ms(1u);
        }
    }
}

static smp_thread_ret_t SMP_THREAD_CALL s8_suspend_thread(void *arg)
{
  os_usb_dev_port *port = (os_usb_dev_port *)arg;
  os_usb_udc_on_suspend(port);
  return SMP_THREAD_RET_ZERO;
}

static smp_thread_ret_t SMP_THREAD_CALL s8_family_reset_thread(void *arg)
{
  (void)arg;
  os_usb_dev_family_reset();
  return SMP_THREAD_RET_ZERO;
}

static uint32_t s8_build_ntb16(uint8_t *out,
                               uint32_t cap,
                               uint16_t seq,
                               uint32_t dgram_count,
                               uint16_t dgram_len)
{
  uint16_t ndp_len = (uint16_t)(8u + (dgram_count + 1u) * 4u);
  uint16_t payload_off = (uint16_t)((12u + ndp_len + 3u) & ~3u);
  uint32_t cur = payload_off;
  uint32_t i;

  memset(out, 0, cap);
  os_usb_put_le32(&out[12], OS_USB_NCM_NDP16_NOCRC_SIG);
  os_usb_put_le16(&out[16], ndp_len);
  os_usb_put_le16(&out[18], 0u);

  for (i = 0u; i < dgram_count; i++)
    {
      uint32_t aligned = (cur + 3u) & ~3u;
      memset(out + aligned, (int)(0x40u + i), dgram_len);
      /* Valid unicast Ethernet destination + IPv4 ethertype */
      out[aligned + 0u] = 0x02u;
      out[aligned + 6u] = 0x02u;
      out[aligned + 12u] = 0x08u;
      out[aligned + 13u] = 0x00u;
      os_usb_put_le16(&out[20u + i * 4u], (uint16_t)aligned);
      os_usb_put_le16(&out[22u + i * 4u], dgram_len);
      cur = aligned + dgram_len;
    }

  os_usb_put_le16(&out[20u + dgram_count * 4u], 0u);
  os_usb_put_le16(&out[22u + dgram_count * 4u], 0u);

  os_usb_put_le32(&out[0], OS_USB_NCM_NTH16_SIG);
  os_usb_put_le16(&out[4], OS_USB_NCM_NTH16_LEN);
  os_usb_put_le16(&out[6], seq);
  os_usb_put_le16(&out[8], (uint16_t)cur);
  os_usb_put_le16(&out[10], OS_USB_NCM_NTH16_LEN);
  return cur;
}

static int test_s8_usb_dev_ep_and_classes_smp(void)
{
  /* 8A. CONNECTED live DMA quiesce (os_usb_dev_ep_abort & abort_if_seq vs
   *     peer usb_dev_on_ep_done second-lock suppression) + xfer_active reset re-open.
   */
  {
    static os_usb_dev_instance s_inst;
    os_usb_dev_family_config_t fcfg;
    os_device_desc dev;
    s4_irq_cfg icfg = { 0u };
    os_resource ires;
    smp_mock_udc udc;
    s8_mock_fn fn;
    os_usb_dev h = OS_USB_DEV_INVALID;
    uint32_t ep_out_gen = 0u;
    uint32_t ep_in_gen = 0u;
    uint8_t *rx_dma_buf = g_smp_wb_ram + 8192u;
    uint32_t mode;

    TEST_CHECK(smp_setup_dma_topology() == 0);
    os_usb_dev_family_reset();
    memset(&g_s8_irq_slot, 0, sizeof(g_s8_irq_slot));
    memset(&s_inst, 0, sizeof(s_inst));
    memset(&dev, 0, sizeof(dev));
    memset(&udc, 0, sizeof(udc));
    memset(&fn, 0, sizeof(fn));
    memset(&ires, 0, sizeof(ires));

    ires.kind = OS_RESOURCE_IRQ;
    ires.provider = &g_s8_usb_irq_prov.base;
    ires.config = (const uint8_t *)&icfg;
    ires.config_size = sizeof(icfg);

    spin_lock_init(&udc.lock);
    udc.base.ops = &g_smp_udc_ops;
    smp_init_usb_dev_cfg(&fcfg, true, 8u);

    dev.name = "usb_s8a";
    dev.family = OS_FAMILY_USB_DEV;
    dev.state = OS_DEVICE_STATE_READY;
    dev.resources = &ires;
    dev.resource_count = 1u;
    dev.runtime = (uint8_t *)&s_inst;
    dev.family_config = (uint8_t *)&fcfg;

    fn.base.ops = &g_s8_fn_ops;
    fn.base.first_interface = 0u;
    fn.base.interface_count = 1u;

    TEST_CHECK(os_usb_dev_register_device(&dev, &udc.base).code == OS_OK);
    udc.port = os_usb_dev_port_from_device(&dev);
    TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
    TEST_CHECK(os_usb_dev_open_device(&dev, &h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(h).code == OS_OK);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_HIGH);

    TEST_CHECK(os_usb_dev_ep_open(udc.port, &fn.base, os_usb_ep_addr_out(1u),
                                  OS_USB_EP_TYPE_BULK, 512u,
                                  &ep_out_gen).code == OS_OK);

    /* Test BOTH os_usb_dev_ep_abort (mode 0) and usb_dev_ep_abort_if_seq (mode 1) */
    for (mode = 0u; mode < 2u; mode++)
      {
        s8_ep_done_isr_ctx isr_ctx;
        s8_ep_abort_arg ab_arg;
        smp_thread_t t_isr;
        smp_thread_t t_ab;

        memset(&isr_ctx, 0, sizeof(isr_ctx));
        isr_ctx.irq_l.on_irq = s8_ep_done_on_irq;
        isr_ctx.port = udc.port;
        isr_ctx.ep_out = os_usb_ep_addr_out(1u);
        isr_ctx.xferred = 64u;
        fn.ep_out_calls = 0u;

        TEST_CHECK(os_irq_smp_attach(&g_s8_irq_slot, &isr_ctx.irq_l).code ==
                   OS_OK);
        os_irq_smp_enable(&g_s8_irq_slot);

        TEST_CHECK(os_usb_dev_ep_rx(udc.port, os_usb_ep_addr_out(1u),
                                    ep_out_gen, rx_dma_buf, 64u).code == OS_OK);

        /* Pause peer usb_dev_on_ep_done() inside cache invalidate between Lock 1 & Lock 2 */
        __atomic_store_n(&g_s8_inv_entered, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&g_s8_inv_release, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&g_s8_inv_pause_arm, 1u, __ATOMIC_RELEASE);
        __atomic_store_n(&g_smp_inv_hook, s8_inv_pause_hook, __ATOMIC_RELEASE);

        TEST_CHECK(smp_thread_start(&t_isr, s8_ep_done_thread, &isr_ctx));
        TEST_CHECK(smp_wait_u32_eq(&g_s8_inv_entered, 1u, 1000u));

        memset(&ab_arg, 0, sizeof(ab_arg));
        ab_arg.port = udc.port;
        ab_arg.ep_addr = os_usb_ep_addr_out(1u);
        ab_arg.ep_gen = ep_out_gen;
        ab_arg.use_if_seq = (mode == 1u);
        ab_arg.expected_seq = usb_dev_ep_halt_seq_acq(udc.port,
                                                      os_usb_ep_addr_out(1u));
        TEST_CHECK(smp_thread_start(&t_ab, s8_ep_abort_thread, &ab_arg));

        /* abort MUST block in os_device_irq_synchronize_all() while peer ISR is paused */
        smp_sleep_ms(6u);
        TEST_CHECK(__atomic_load_n(&ab_arg.done, __ATOMIC_ACQUIRE) == 0u);

        /* Release peer ISR: enters Lock 2 while slot->aborting != 0u -> callback suppressed! */
        __atomic_store_n(&g_s8_inv_release, 1u, __ATOMIC_RELEASE);
        TEST_CHECK(smp_thread_join(t_isr));
        TEST_CHECK(smp_thread_join(t_ab));
        __atomic_store_n(&g_smp_inv_hook, NULL, __ATOMIC_RELEASE);

        TEST_CHECK(ab_arg.res.code == OS_OK);
        TEST_CHECK(isr_ctx.isr_exited == 1u);
        TEST_CHECK(__atomic_load_n(&fn.ep_out_calls, __ATOMIC_ACQUIRE) == 0u);
        TEST_CHECK(udc.port->ep_error_count == 0u);

        os_irq_smp_detach(&g_s8_irq_slot);
      }

    /* 8A-reopen: generation-scoped slot->aborting allows ISR reconfiguration
     * (close G1 -> open G2 -> submit G2) while thread-context ep_abort(G1)
     * awaits os_device_irq_synchronize_all(), without spurious OS_BUSY.
     */
    {
      s8_ep_done_isr_ctx isr_ctx;
      s8_ep_abort_arg ab_arg;
      smp_thread_t t_isr;
      smp_thread_t t_ab;
      uint32_t g2 = 0u;
      bool prev_isr;

      memset(&isr_ctx, 0, sizeof(isr_ctx));
      isr_ctx.irq_l.on_irq = s8_ep_done_on_irq;
      isr_ctx.port = udc.port;
      isr_ctx.ep_out = os_usb_ep_addr_out(1u);
      isr_ctx.xferred = 64u;
      TEST_CHECK(os_irq_smp_attach(&g_s8_irq_slot, &isr_ctx.irq_l).code ==
                 OS_OK);
      os_irq_smp_enable(&g_s8_irq_slot);

      TEST_CHECK(os_usb_dev_ep_rx(udc.port, os_usb_ep_addr_out(1u), ep_out_gen,
                                  rx_dma_buf, 64u).code == OS_OK);

      __atomic_store_n(&g_s8_inv_entered, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s8_inv_release, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s8_inv_pause_arm, 1u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_smp_inv_hook, s8_inv_pause_hook, __ATOMIC_RELEASE);

      TEST_CHECK(smp_thread_start(&t_isr, s8_ep_done_thread, &isr_ctx));
      TEST_CHECK(smp_wait_u32_eq(&g_s8_inv_entered, 1u, 1000u));

      memset(&ab_arg, 0, sizeof(ab_arg));
      ab_arg.port = udc.port;
      ab_arg.ep_addr = os_usb_ep_addr_out(1u);
      ab_arg.ep_gen = ep_out_gen;
      TEST_CHECK(smp_thread_start(&t_ab, s8_ep_abort_thread, &ab_arg));
      smp_sleep_ms(6u);
      TEST_CHECK(__atomic_load_n(&ab_arg.done, __ATOMIC_ACQUIRE) == 0u);

      /* Simulate ISR-context SET_CONFIGURATION / SET_INTERFACE closing G1 and
       * immediately opening/submitting G2 while t_ab is blocked in sync!
       */
      prev_isr = g_host_in_isr;
      g_host_in_isr = true;
      os_usb_dev_ep_close(udc.port, os_usb_ep_addr_out(1u), ep_out_gen);
      TEST_CHECK(os_usb_dev_ep_open(udc.port, &fn.base, os_usb_ep_addr_out(1u),
                                    OS_USB_EP_TYPE_BULK, 512u, &g2).code == OS_OK);
      TEST_CHECK(g2 != ep_out_gen);
      TEST_CHECK(os_usb_dev_ep_rx(udc.port, os_usb_ep_addr_out(1u), g2,
                                  rx_dma_buf, 64u).code == OS_OK);
      g_host_in_isr = prev_isr;

      __atomic_store_n(&g_s8_inv_release, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_join(t_isr));
      TEST_CHECK(smp_thread_join(t_ab));
      __atomic_store_n(&g_smp_inv_hook, NULL, __ATOMIC_RELEASE);

      TEST_CHECK(ab_arg.res.code == OS_OK);
      TEST_CHECK(udc.port->ep_out[1].open_gen == g2);
      TEST_CHECK(udc.port->ep_out[1].aborting == 0u);
      TEST_CHECK(udc.port->ep_out[1].xfer_active);
      os_usb_dev_ep_close(udc.port, os_usb_ep_addr_out(1u), g2);
      os_irq_smp_detach(&g_s8_irq_slot);
    }

    /* Non-DMA ZLP xfer_active busy gate + USB reset clears xfer_active cleanly */
    TEST_CHECK(os_usb_dev_ep_open(udc.port, &fn.base, os_usb_ep_addr_in(2u),
                                  OS_USB_EP_TYPE_BULK, 512u,
                                  &ep_in_gen).code == OS_OK);
    TEST_CHECK(os_usb_dev_ep_tx(udc.port, os_usb_ep_addr_in(2u), ep_in_gen,
                                NULL, 0u).code == OS_OK);
    TEST_CHECK(os_usb_dev_ep_tx(udc.port, os_usb_ep_addr_in(2u), ep_in_gen,
                                NULL, 0u).code == OS_BUSY);
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_HIGH);
    {
      uint32_t new_gen = 0u;
      TEST_CHECK(os_usb_dev_ep_open(udc.port, &fn.base, os_usb_ep_addr_in(2u),
                                    OS_USB_EP_TYPE_BULK, 512u,
                                    &new_gen).code == OS_OK);
      TEST_CHECK(new_gen != ep_in_gen);
    }

    /* 8B. STOPPING barrier (ep_stop_waiters) across BOTH disconnect() & unregister_function() */
    for (mode = 0u; mode < 2u; mode++)
      {
        s8_disc_arg darg;
        s8_ep_abort_arg ab_arg;
        smp_thread_t t_disc;
        smp_thread_t t_ab;
        uint32_t g1 = 0u;

        if (mode == 1u)
          {
            TEST_CHECK(os_usb_dev_connect(h).code == OS_OK);
            os_usb_udc_on_reset(udc.port, OS_USB_SPEED_HIGH);
          }

        TEST_CHECK(os_usb_dev_ep_open(udc.port, &fn.base, os_usb_ep_addr_in(1u),
                                      OS_USB_EP_TYPE_BULK, 512u,
                                      &g1).code == OS_OK);

        __atomic_store_n(&g_s8_stop_entered, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&g_s8_stop_release, 0u, __ATOMIC_RELEASE);
        udc.on_stop_hook = s8_stop_pause_hook;
        udc.in[1].abort_calls = 0u;

        memset(&darg, 0, sizeof(darg));
        darg.dev_h = h;
        darg.port = udc.port;
        darg.fn = &fn.base;
        darg.use_unregister = (mode == 1u);
        TEST_CHECK(smp_thread_start(&t_disc, s8_disc_thread, &darg));
        TEST_CHECK(smp_wait_u32_eq(&g_s8_stop_entered, 1u, 1000u));

        /* Now in STOPPING (ep_teardown_active==true): ep_abort MUST block on
         * ep_stop_waiters without touching HW ep_abort or entering bus_ref!
         */
        memset(&ab_arg, 0, sizeof(ab_arg));
        ab_arg.port = udc.port;
        ab_arg.ep_addr = os_usb_ep_addr_in(1u);
        ab_arg.ep_gen = g1;
        ab_arg.use_if_seq = true;
        ab_arg.expected_seq = usb_dev_ep_halt_seq_acq(udc.port,
                                                      os_usb_ep_addr_in(1u));
        TEST_CHECK(smp_thread_start(&t_ab, s8_ep_abort_thread, &ab_arg));

        smp_sleep_ms(5u);
        TEST_CHECK(__atomic_load_n(&ab_arg.done, __ATOMIC_ACQUIRE) == 0u);

        __atomic_store_n(&g_s8_stop_release, 1u, __ATOMIC_RELEASE);
        TEST_CHECK(smp_thread_join(t_disc));
        TEST_CHECK(smp_thread_join(t_ab));
        udc.on_stop_hook = NULL;

        TEST_CHECK(darg.res.code == OS_OK);
        TEST_CHECK(ab_arg.res.code == OS_DISCONNECTED);
      }

    /* 8C. RESETTING: ep_abort sync + unregister_function() 5-EP DMA batch
     *     (mid-loop 4-entry sync BEFORE release + final 1-entry sync BEFORE release).
     */
    {
      s8_watch_pause_ctx wp;
      s8_disc_arg unreg_arg;
      smp_thread_t t_susp;
      smp_thread_t t_rst;
      smp_thread_t t_unreg;
      uint32_t ep_gens[5];
      uint32_t k;

      TEST_CHECK(os_usb_dev_register_function(udc.port, &fn.base).code == OS_OK);
      TEST_CHECK(os_usb_dev_connect(h).code == OS_OK);
      os_usb_udc_on_reset(udc.port, OS_USB_SPEED_HIGH);

      /* Open 5 DMA IN endpoints (EP1..EP5) with active DMA TX mappings */
      for (k = 0u; k < 5u; k++)
        {
          uint8_t ep = os_usb_ep_addr_in((uint8_t)(k + 1u));
          uint8_t *buf = g_smp_wb_ram + 12288u + k * 256u;
          TEST_CHECK(os_usb_dev_ep_open(udc.port, &fn.base, ep,
                                        OS_USB_EP_TYPE_BULK, 512u,
                                        &ep_gens[k]).code == OS_OK);
          TEST_CHECK(os_usb_dev_ep_tx(udc.port, ep, ep_gens[k],
                                      buf, 64u).code == OS_OK);
        }

      /* Watch and pause inside suspend event so family_reset enters RESETTING
       * and waits on watchers/bus_ref while leaving all 5 DMA mappings live!
       */
      memset(&wp, 0, sizeof(wp));
      wp.base.on_event = s8_watch_on_ev;
      wp.arm = 1u;
      TEST_CHECK(os_usb_dev_watch_device(&dev, &wp.base, OS_USB_DEV_EV_SUSPENDED,
                                         NULL).code == OS_OK);
      TEST_CHECK(smp_thread_start(&t_susp, s8_suspend_thread, udc.port));
      TEST_CHECK(smp_wait_u32_eq(&wp.entered, 1u, 1000u));

      TEST_CHECK(smp_thread_start(&t_rst, s8_family_reset_thread, NULL));
      for (k = 0u; k < 500u; k++)
        {
          if (__atomic_load_n(&udc.port->phase, __ATOMIC_ACQUIRE) ==
              OS_USB_DEV_PHASE_RESETTING)
            {
              break;
            }
          smp_sleep_ms(1u);
        }
      TEST_CHECK(__atomic_load_n(&udc.port->phase, __ATOMIC_ACQUIRE) ==
                 OS_USB_DEV_PHASE_RESETTING);

      /* Task-context ep_abort during RESETTING (!ep_teardown_active): syncs IRQ
       * without stealing slot->dma (all 5 EP + 2 EP0/setup = 7 maps remain!).
       */
      __atomic_store_n(&g_s8_sync_calls, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s8_sync_record_count, 0u, __ATOMIC_RELEASE);
      os_usb_dev_ep_abort(udc.port, os_usb_ep_addr_in(1u), ep_gens[0]);
      TEST_CHECK(__atomic_load_n(&g_s8_sync_calls, __ATOMIC_ACQUIRE) == 1u);
      TEST_CHECK(g_s8_sync_active_maps[0] == 7u);

      /* Reset sync log, start unregister_function() (blocks on bus_ref in RESETTING) */
      __atomic_store_n(&g_s8_sync_calls, 0u, __ATOMIC_RELEASE);
      __atomic_store_n(&g_s8_sync_record_count, 0u, __ATOMIC_RELEASE);
      memset(&unreg_arg, 0, sizeof(unreg_arg));
      unreg_arg.port = udc.port;
      unreg_arg.fn = &fn.base;
      unreg_arg.use_unregister = true;
      TEST_CHECK(smp_thread_start(&t_unreg, s8_disc_thread, &unreg_arg));
      TEST_CHECK(smp_wait_u32_eq(&unreg_arg.started, 1u, 1000u));
      smp_sleep_ms(10u);

      /* Release watcher -> bus_ref drops to 0 -> unregister_function() runs
       * mid-loop (batch=4) sync+release and final (batch=1) sync+release!
       */
      __atomic_store_n(&wp.release, 1u, __ATOMIC_RELEASE);
      TEST_CHECK(smp_thread_join(t_susp));
      TEST_CHECK(smp_thread_join(t_unreg));
      TEST_CHECK(smp_thread_join(t_rst));

      TEST_CHECK(unreg_arg.res.code == OS_OK);
      /* Sync 0 ran BEFORE mid-loop 4-map release (7 active maps),
       * Sync 1 ran AFTER 4 released and BEFORE final 5th-map release (3 active maps)!
       */
      TEST_CHECK(__atomic_load_n(&g_s8_sync_record_count,
                                 __ATOMIC_ACQUIRE) >= 2u);
      TEST_CHECK(g_s8_sync_active_maps[0] == 7u);
      TEST_CHECK(g_s8_sync_active_maps[1] == 3u);
      TEST_CHECK(g_os_dma_active_mappings == 0u);
    }
  }

  /* 8D. ep_gen stale completion rejection across ALL 4 USB classes +
   *     usb_net rx_parsing refcount (incl. Stage-2 atomic handoff) + stack-local NTB parse.
   */
  {
    static os_usb_dev_instance s_udev;
    static os_usb_serial_instance s_ser;
    static os_usb_bulk_instance s_blk;
    static os_usb_msc_instance s_msc;
    static os_usb_net_instance s_net;
    static _Alignas(32) uint8_t s_ser_rx_ring[256];
    static _Alignas(32) uint8_t s_ser_rx_pkt[64];
    static _Alignas(32) uint8_t s_ser_tx[64];
    static _Alignas(32) uint8_t s_blk_rx[64];
    static _Alignas(32) uint8_t s_blk_tx[64];
    static _Alignas(32) uint8_t s_msc_io[1024];
    static _Alignas(32) uint8_t s_msc_cbw[64];
    static _Alignas(32) uint8_t s_net_rx[2048];
    static _Alignas(32) uint8_t s_net_tx[2048];
    static _Alignas(32) uint8_t s_net_notify[64];
    static const uint8_t k_mac[6] = { 0x02u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u };

    os_usb_dev_family_config_t dev_cfg;
    os_usb_serial_family_config_t ser_cfg;
    os_usb_bulk_family_config_t blk_cfg;
    os_usb_msc_family_config_t msc_cfg;
    os_usb_net_family_config_t net_cfg;
    os_device_desc devs[5];
    smp_mock_udc udc;
    os_usb_dev udev_h = OS_USB_DEV_INVALID;
    uint32_t old_ser_in, old_ser_out;
    uint32_t old_blk_in, old_blk_out;
    uint32_t old_msc_in, old_msc_out;
    uint32_t old_net_int, old_net_in, old_net_out;

    os_usb_serial_family_reset();
    os_usb_bulk_family_reset();
    os_usb_msc_family_reset();
    os_usb_net_family_reset();
    os_usb_dev_family_reset();

    memset(&s_udev, 0, sizeof(s_udev));
    memset(&s_ser, 0, sizeof(s_ser));
    memset(&s_blk, 0, sizeof(s_blk));
    memset(&s_msc, 0, sizeof(s_msc));
    memset(&s_net, 0, sizeof(s_net));
    memset(&udc, 0, sizeof(udc));
    memset(devs, 0, sizeof(devs));
    spin_lock_init(&udc.lock);
    udc.base.ops = &g_smp_udc_ops;

    smp_init_usb_dev_cfg(&dev_cfg, false, 10u);
    dev_cfg.hs_capable = false;

    memset(&ser_cfg, 0, sizeof(ser_cfg));
    ser_cfg.rx_ring_buf = s_ser_rx_ring;
    ser_cfg.rx_ring_bytes = sizeof(s_ser_rx_ring);
    ser_cfg.rx_pkt_buf = s_ser_rx_pkt;
    ser_cfg.rx_pkt_bytes = sizeof(s_ser_rx_pkt);
    ser_cfg.tx_buf = s_ser_tx;
    ser_cfg.tx_buf_bytes = sizeof(s_ser_tx);
    ser_cfg.fs_mps = 64u;
    ser_cfg.hs_mps = 64u;
    ser_cfg.first_interface = 0u;
    ser_cfg.interface_count = 2u;
    ser_cfg.ep_int_in = 1u;
    ser_cfg.ep_bulk_in = 2u;
    ser_cfg.ep_bulk_out = 2u;

    memset(&blk_cfg, 0, sizeof(blk_cfg));
    blk_cfg.rx_buf = s_blk_rx;
    blk_cfg.rx_buf_bytes = sizeof(s_blk_rx);
    blk_cfg.tx_buf = s_blk_tx;
    blk_cfg.tx_buf_bytes = sizeof(s_blk_tx);
    blk_cfg.fs_mps = 64u;
    blk_cfg.hs_mps = 64u;
    blk_cfg.first_interface = 2u;
    blk_cfg.ep_bulk_in = 3u;
    blk_cfg.ep_bulk_out = 3u;

    memset(&msc_cfg, 0, sizeof(msc_cfg));
    msc_cfg.vendor_str = "ICS     ";
    msc_cfg.product_str = "SMP Test Drive  ";
    msc_cfg.revision_str = "1.00";
    msc_cfg.io_buf = s_msc_io;
    msc_cfg.io_buf_bytes = sizeof(s_msc_io);
    msc_cfg.cbw_csw_buf = s_msc_cbw;
    msc_cfg.cbw_csw_bytes = sizeof(s_msc_cbw);
    msc_cfg.fs_mps = 64u;
    msc_cfg.hs_mps = 64u;
    msc_cfg.first_interface = 3u;
    msc_cfg.ep_bulk_in = 4u;
    msc_cfg.ep_bulk_out = 4u;

    memset(&net_cfg, 0, sizeof(net_cfg));
    net_cfg.netif_prefix = "usb";
    net_cfg.mac.data = k_mac;
    net_cfg.mac.len = sizeof(k_mac);
    net_cfg.ntb_rx_buf = s_net_rx;
    net_cfg.ntb_rx_bytes = sizeof(s_net_rx);
    net_cfg.ntb_tx_buf = s_net_tx;
    net_cfg.ntb_tx_bytes = sizeof(s_net_tx);
    net_cfg.notify_buf = s_net_notify;
    net_cfg.notify_buf_bytes = sizeof(s_net_notify);
    net_cfg.ntb_in_max_bytes = 2048u;
    net_cfg.ntb_out_max_bytes = 2048u;
    net_cfg.fs_mps = 64u;
    net_cfg.hs_mps = 512u;
    net_cfg.first_interface = 4u;
    net_cfg.interface_count = 2u;
    net_cfg.ep_int_in = 5u;
    net_cfg.ep_bulk_in = 6u;
    net_cfg.ep_bulk_out = 6u;

    devs[0].name = "usb_s8d";
    devs[0].family = OS_FAMILY_USB_DEV;
    devs[0].state = OS_DEVICE_STATE_READY;
    devs[0].runtime = (uint8_t *)&s_udev;
    devs[0].family_config = (uint8_t *)&dev_cfg;

    devs[1].name = "ser_s8d";
    devs[1].parent = &devs[0];
    devs[1].family = OS_FAMILY_USB_SERIAL;
    devs[1].state = OS_DEVICE_STATE_READY;
    devs[1].runtime = (uint8_t *)&s_ser;
    devs[1].family_config = (uint8_t *)&ser_cfg;

    devs[2].name = "blk_s8d";
    devs[2].parent = &devs[0];
    devs[2].family = OS_FAMILY_USB_BULK;
    devs[2].state = OS_DEVICE_STATE_READY;
    devs[2].runtime = (uint8_t *)&s_blk;
    devs[2].family_config = (uint8_t *)&blk_cfg;

    devs[3].name = "msc_s8d";
    devs[3].parent = &devs[0];
    devs[3].family = OS_FAMILY_USB_MSC;
    devs[3].state = OS_DEVICE_STATE_READY;
    devs[3].runtime = (uint8_t *)&s_msc;
    devs[3].family_config = (uint8_t *)&msc_cfg;

    devs[4].name = "net_s8d";
    devs[4].parent = &devs[0];
    devs[4].family = OS_FAMILY_USB_NET;
    devs[4].state = OS_DEVICE_STATE_READY;
    devs[4].runtime = (uint8_t *)&s_net;
    devs[4].family_config = (uint8_t *)&net_cfg;

    TEST_CHECK(os_usb_dev_register_device(&devs[0], &udc.base).code == OS_OK);
    udc.port = os_usb_dev_port_from_device(&devs[0]);
    TEST_CHECK(os_usb_serial_driver.probe(&devs[1], NULL).code == OS_OK);
    TEST_CHECK(os_usb_bulk_driver.probe(&devs[2], NULL).code == OS_OK);
    TEST_CHECK(os_usb_msc_driver.probe(&devs[3], NULL).code == OS_OK);
    TEST_CHECK(os_usb_net_driver.probe(&devs[4], NULL).code == OS_OK);

    TEST_CHECK(os_usb_dev_open_device(&devs[0], &udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_connect(udev_h).code == OS_OK);

    /* Configure #1 (FS=64B so NTB > 64B exercises Stage-2 atomic handoff!) */
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    smp_send_ep0_setup_irq(&udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 2u, 0u, 0u);
    smp_send_ep0_setup_irq(&udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, 0u);
    /* SET_INTERFACE(iface=5, alt=1) brings usb_net Data IF up */
    smp_send_ep0_setup_irq(&udc, 0x01u, OS_USB_REQ_SET_INTERFACE, 1u, 5u, 0u);

    old_ser_in = udc.port->ep_in[2].open_gen;
    old_ser_out = udc.port->ep_out[2].open_gen;
    old_blk_in = udc.port->ep_in[3].open_gen;
    old_blk_out = udc.port->ep_out[3].open_gen;
    old_msc_in = udc.port->ep_in[4].open_gen;
    old_msc_out = udc.port->ep_out[4].open_gen;
    old_net_int = udc.port->ep_in[5].open_gen;
    old_net_in = udc.port->ep_in[6].open_gen;
    old_net_out = udc.port->ep_out[6].open_gen;

    /* Reset + Re-configure #2 -> strictly new ep_gen on every endpoint */
    os_usb_udc_on_reset(udc.port, OS_USB_SPEED_FULL);
    smp_send_ep0_setup_irq(&udc, 0x00u, OS_USB_REQ_SET_ADDRESS, 3u, 0u, 0u);
    smp_send_ep0_setup_irq(&udc, 0x00u, OS_USB_REQ_SET_CONFIGURATION, 1u, 0u, 0u);
    smp_send_ep0_setup_irq(&udc, 0x01u, OS_USB_REQ_SET_INTERFACE, 1u, 5u, 0u);

    TEST_CHECK(udc.port->ep_in[2].open_gen != old_ser_in);
    TEST_CHECK(udc.port->ep_in[3].open_gen != old_blk_in);
    TEST_CHECK(udc.port->ep_in[4].open_gen != old_msc_in);
    TEST_CHECK(udc.port->ep_in[5].open_gen != old_net_int);
    TEST_CHECK(udc.port->ep_in[6].open_gen != old_net_in);

    /* Inject stale ep_gen completions directly into ALL 4 classes */
    s_ser.port.fn.ops->on_ep_in_done(&s_ser.port.fn, os_usb_ep_addr_in(2u),
                                     old_ser_in, 8u, OS_RESULT_OK);
    s_ser.port.fn.ops->on_ep_out_done(&s_ser.port.fn, os_usb_ep_addr_out(2u),
                                      old_ser_out, 8u, OS_RESULT_OK);
    TEST_CHECK(s_ser.port.rx_bytes == 0u && s_ser.port.rx_armed);

    s_blk.port.fn.ops->on_ep_in_done(&s_blk.port.fn, os_usb_ep_addr_in(3u),
                                     old_blk_in, 8u, OS_RESULT_OK);
    s_blk.port.fn.ops->on_ep_out_done(&s_blk.port.fn, os_usb_ep_addr_out(3u),
                                      old_blk_out, 8u, OS_RESULT_OK);
    TEST_CHECK(s_blk.port.rx_bytes == 0u && !s_blk.port.rx_pkt_ready &&
               s_blk.port.rx_armed);

    s_msc.port.fn.ops->on_ep_in_done(&s_msc.port.fn, os_usb_ep_addr_in(4u),
                                     old_msc_in, 13u, OS_RESULT_OK);
    s_msc.port.fn.ops->on_ep_out_done(&s_msc.port.fn, os_usb_ep_addr_out(4u),
                                      old_msc_out, 31u, OS_RESULT_OK);
    TEST_CHECK(!s_msc.port.cbw_ready);

    /* usb_net checks BOTH ep_int_gen AND ep_in_gen plus ep_out_gen */
    {
      uint8_t saved_notify_stage = s_net.port.notify_stage;
      s_net.port.fn.ops->on_ep_in_done(&s_net.port.fn, os_usb_ep_addr_in(5u),
                                       old_net_int, 8u, OS_RESULT_OK);
      TEST_CHECK(s_net.port.notify_stage == saved_notify_stage);

      s_net.port.fn.ops->on_ep_in_done(&s_net.port.fn, os_usb_ep_addr_in(6u),
                                       old_net_in, 64u, OS_RESULT_OK);
      s_net.port.fn.ops->on_ep_out_done(&s_net.port.fn, os_usb_ep_addr_out(6u),
                                        old_net_out, 64u, OS_RESULT_OK);
      TEST_CHECK(s_net.port.rx_ntb_count == 0u && s_net.port.rx_armed);
    }

    /* usb_net Stage-2 atomic handoff + stack-local multi-datagram NTB16 parse!
     * FS MPS=64B, 3 datagrams x 60B -> NTB ~228B (> 64B), forces Stage-1 -> Stage-2!
     */
    {
      uint8_t ntb[512];
      uint32_t ntb_len = s8_build_ntb16(ntb, sizeof(ntb), 1u, 3u, 60u);
      uint32_t first_chunk = 64u;
      uint32_t rem_chunk = ntb_len - first_chunk;
      os_netdev_host_pkt rx_pkt;
      uint32_t got_frames = 0u;

      TEST_CHECK(ntb_len > 64u && udc.out[6].armed && udc.out[6].buf != NULL);
      /* Stage-1 chunk (64B) triggers atomic rx_parsing-- + Stage-2 RX arm */
      memcpy(udc.out[6].buf, ntb, first_chunk);
      udc.out[6].armed = false;
      os_usb_udc_on_ep_out_done(udc.port, os_usb_ep_addr_out(6u), first_chunk);
      TEST_CHECK(udc.out[6].armed && udc.out[6].max_len >= rem_chunk);

      /* Stage-2 remaining chunk completes NTB, parses 3 datagrams on stack;
       * Bulk OUT pauses under backpressure until all 3 frames are consumed,
       * then immediately re-arms!
       */
      memcpy(udc.out[6].buf, ntb + first_chunk, rem_chunk);
      udc.out[6].armed = false;
      os_usb_udc_on_ep_out_done(udc.port, os_usb_ep_addr_out(6u), rem_chunk);
      TEST_CHECK(s_net.port.rx_ntb_count == 1u);
      TEST_CHECK(!udc.out[6].armed);

      while (os_netdev_bridge_host_receive(&s_net.port.bridge, &rx_pkt))
        {
          TEST_CHECK(rx_pkt.len == 60u);
          got_frames++;
        }
      TEST_CHECK(got_frames == 3u);
      TEST_CHECK(s_net.port.rx_frames == 3u);
      TEST_CHECK(udc.out[6].armed);

      /* Stage-2 submit failure recovery: rx_parsing released and re-arm succeeds */
      udc.out[6].fail_rx_count = 1u;
      memcpy(udc.out[6].buf, ntb, first_chunk);
      udc.out[6].armed = false;
      os_usb_udc_on_ep_out_done(udc.port, os_usb_ep_addr_out(6u), first_chunk);
      /* Fallback re-arm in Stage-2 error path restores armed state! */
      TEST_CHECK(udc.out[6].armed);
    }

    TEST_CHECK(os_usb_dev_disconnect(udev_h).code == OS_OK);
    TEST_CHECK(os_usb_dev_close(udev_h, OS_DEADLINE_MS(200u)).code == OS_OK);

    os_usb_serial_family_reset();
    os_usb_bulk_family_reset();
    os_usb_msc_family_reset();
    os_usb_net_family_reset();
    os_usb_dev_family_reset();
    os_dma_reset();
  }

  return 0;
}

/* =========================================================================
 * S9: wdt / timer Stale Backend Identity Rejection + stop() Listener Drain
 * =========================================================================
 */

typedef struct s9_wdt_hw
{
  os_wdt_backend base;
  uint32_t       stop_calls;
} s9_wdt_hw;

static os_result s9_wdt_start(os_wdt_backend *b,
                              const os_wdt_config *cfg,
                              os_wdt_hw_timing *out)
{
  (void)b;
  out->actual_timeout_us = cfg->timeout_us;
  out->actual_window_min_us = cfg->window_min_us;
  out->actual_pretimeout_us = cfg->pretimeout_us;
  return OS_RESULT_OK;
}

static os_result s9_wdt_feed(os_wdt_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static os_result s9_wdt_stop(os_wdt_backend *b)
{
  s9_wdt_hw *hw = OS_CONTAINER_OF(b, s9_wdt_hw, base);
  hw->stop_calls++;
  return OS_RESULT_OK;
}

static const os_wdt_backend_ops g_s9_wdt_ops =
{
  .start = s9_wdt_start,
  .feed = s9_wdt_feed,
  .stop = s9_wdt_stop
};

typedef struct s9_wdt_cb_ctx
{
  os_wdt_pretimeout_listener base;
  uint32_t                   hits;
  uint32_t                   hold_once;
  uint32_t                   entered;
  uint32_t                   exited;
} s9_wdt_cb_ctx;

static void s9_wdt_on_pretimeout(os_wdt_pretimeout_listener *self,
                                 const os_wdt_pretimeout_event *ev)
{
  s9_wdt_cb_ctx *c = OS_CONTAINER_OF(self, s9_wdt_cb_ctx, base);
  (void)ev;
  __atomic_fetch_add(&c->hits, 1u, __ATOMIC_RELAXED);
  if (__atomic_exchange_n(&c->hold_once, 0u, __ATOMIC_ACQ_REL) != 0u)
    {
      __atomic_store_n(&c->entered, 1u, __ATOMIC_RELEASE);
      smp_sleep_ms(12u);
      __atomic_store_n(&c->exited, 1u, __ATOMIC_RELEASE);
    }
}

static smp_thread_ret_t SMP_THREAD_CALL s9_wdt_isr_thread(void *arg)
{
  os_wdt_backend *hw = (os_wdt_backend *)arg;
  bool prev = g_host_in_isr;
  g_host_in_isr = true;
  os_wdt_backend_on_pretimeout(hw);
  g_host_in_isr = prev;
  return SMP_THREAD_RET_ZERO;
}

typedef struct s9_timer_hw
{
  os_timer_backend base;
  uint32_t         stop_calls;
} s9_timer_hw;

static os_result s9_timer_open(os_timer_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s9_timer_close(os_timer_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result s9_timer_start(os_timer_backend *hw,
                                os_timer_mode mode,
                                uint64_t period_ns,
                                uint64_t *out_actual)
{
  (void)hw;
  (void)mode;
  *out_actual = period_ns;
  return OS_RESULT_OK;
}

static os_result s9_timer_stop(os_timer_backend *hw)
{
  s9_timer_hw *t = OS_CONTAINER_OF(hw, s9_timer_hw, base);
  t->stop_calls++;
  return OS_RESULT_OK;
}

static os_result s9_timer_get_counter(os_timer_backend *hw,
                                      uint64_t *ticks,
                                      uint64_t *ns)
{
  (void)hw;
  *ticks = 1u;
  *ns = 1000u;
  return OS_RESULT_OK;
}

static os_result s9_timer_set_period_ns(os_timer_backend *hw,
                                        uint64_t period_ns,
                                        uint64_t *out_actual)
{
  (void)hw;
  *out_actual = period_ns;
  return OS_RESULT_OK;
}

static const os_timer_backend_ops g_s9_timer_ops =
{
  .open = s9_timer_open,
  .close = s9_timer_close,
  .start = s9_timer_start,
  .stop = s9_timer_stop,
  .get_counter = s9_timer_get_counter,
  .set_period_ns = s9_timer_set_period_ns
};

typedef struct s9_timer_cb_ctx
{
  os_timer_listener base;
  uint32_t          hits;
  uint32_t          hold_once;
  uint32_t          entered;
  uint32_t          exited;
} s9_timer_cb_ctx;

static void s9_timer_on_ev(os_timer_listener *self, const os_timer_event *ev)
{
  s9_timer_cb_ctx *c = OS_CONTAINER_OF(self, s9_timer_cb_ctx, base);
  (void)ev;
  __atomic_fetch_add(&c->hits, 1u, __ATOMIC_RELAXED);
  if (__atomic_exchange_n(&c->hold_once, 0u, __ATOMIC_ACQ_REL) != 0u)
    {
      __atomic_store_n(&c->entered, 1u, __ATOMIC_RELEASE);
      smp_sleep_ms(12u);
      __atomic_store_n(&c->exited, 1u, __ATOMIC_RELEASE);
    }
}

typedef struct s9_timer_isr_arg
{
  os_timer_backend *hw;
  bool              oneshot_stopped;
} s9_timer_isr_arg;

static smp_thread_ret_t SMP_THREAD_CALL s9_timer_isr_thread(void *arg)
{
  s9_timer_isr_arg *a = (s9_timer_isr_arg *)arg;
  bool prev = g_host_in_isr;
  g_host_in_isr = true;
  os_timer_hw_notify_expire(a->hw, a->oneshot_stopped);
  g_host_in_isr = prev;
  return SMP_THREAD_RET_ZERO;
}

static int test_s9_wdt_timer_stale_hw_and_stop_drain(void)
{
  /* 9A. WDT stop() listener drain + stale backend identity rejection */
  {
    static os_wdt_dev s_wdev;
    os_wdt_family_config_t wcfg;
    os_device_desc desc;
    s9_wdt_hw hw1;
    s9_wdt_hw hw2;
    s9_wdt_cb_ctx cb;
    os_wdt w = OS_WDT_INVALID;
    os_wdt_config cfg;
    smp_thread_t th;

    os_wdt_family_reset();
    memset(&s_wdev, 0, sizeof(s_wdev));
    memset(&wcfg, 0, sizeof(wcfg));
    memset(&desc, 0, sizeof(desc));
    memset(&hw1, 0, sizeof(hw1));
    memset(&hw2, 0, sizeof(hw2));
    memset(&cb, 0, sizeof(cb));

    hw1.base.ops = &g_s9_wdt_ops;
    hw1.base.info.min_timeout_us = 1000u;
    hw1.base.info.max_timeout_us = 1000000u;
    hw1.base.info.clock_hz = 32000u;
    hw1.base.info.caps = (uint32_t)(OS_WDT_CAP_STOPPABLE |
                                    OS_WDT_CAP_PRETIMEOUT_IRQ);
    hw2.base = hw1.base;

    desc.name = "wdt_s9";
    desc.family = OS_FAMILY_WDT;
    desc.state = OS_DEVICE_STATE_READY;
    desc.runtime = (uint8_t *)&s_wdev;
    desc.family_config = (uint8_t *)&wcfg;

    TEST_CHECK(os_wdt_register_device(&desc, &hw1.base).code == OS_OK);
    TEST_CHECK(os_wdt_open_device(&desc, &w).code == OS_OK);
    cb.base.on_pretimeout = s9_wdt_on_pretimeout;
    TEST_CHECK(os_wdt_set_pretimeout_listener(w, &cb.base).code == OS_OK);

    memset(&cfg, 0, sizeof(cfg));
    cfg.timeout_us = 100000u;
    cfg.pretimeout_us = 10000u;
    TEST_CHECK(os_wdt_start(w, &cfg).code == OS_OK);

    /* os_wdt_stop() MUST drain active pretimeout listener callback */
    __atomic_store_n(&cb.entered, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&cb.exited, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&cb.hold_once, 1u, __ATOMIC_RELEASE);
    TEST_CHECK(smp_thread_start(&th, s9_wdt_isr_thread, &hw1.base));
    TEST_CHECK(smp_wait_u32_eq(&cb.entered, 1u, 1000u));

    TEST_CHECK(os_wdt_stop(w).code == OS_OK);
    TEST_CHECK(__atomic_load_n(&cb.exited, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(smp_thread_join(th));

    /* Post-stop stray pretimeout while session remains OPEN MUST be rejected */
    {
      uint32_t hits_before = __atomic_load_n(&cb.hits, __ATOMIC_ACQUIRE);
      uint32_t cnt_before = s_wdev.pretimeout_count;
      os_wdt_backend_on_pretimeout(&hw1.base);
      TEST_CHECK(__atomic_load_n(&cb.hits, __ATOMIC_ACQUIRE) == hits_before);
      TEST_CHECK(s_wdev.pretimeout_count == cnt_before);
    }
    TEST_CHECK(os_wdt_close(w, OS_DEADLINE_MS(200u)).code == OS_OK);
    os_wdt_family_reset();

    /* Re-register same os_wdt_dev with hw2 while stale hw1.owner still points to &s_wdev */
    hw1.base.owner = &s_wdev;
    cb.hits = 0u;
    TEST_CHECK(os_wdt_register_device(&desc, &hw2.base).code == OS_OK);
    TEST_CHECK(os_wdt_open_device(&desc, &w).code == OS_OK);
    TEST_CHECK(os_wdt_set_pretimeout_listener(w, &cb.base).code == OS_OK);
    TEST_CHECK(os_wdt_start(w, &cfg).code == OS_OK);

    g_host_in_isr = true;
    os_wdt_backend_on_pretimeout(&hw1.base); /* Stale backend -> rejected! */
    g_host_in_isr = false;
    TEST_CHECK(cb.hits == 0u && s_wdev.pretimeout_count == 0u);

    g_host_in_isr = true;
    os_wdt_backend_on_pretimeout(&hw2.base); /* Live backend -> delivered! */
    g_host_in_isr = false;
    TEST_CHECK(cb.hits == 1u && s_wdev.pretimeout_count == 1u);

    TEST_CHECK(os_wdt_stop(w).code == OS_OK);
    TEST_CHECK(os_wdt_close(w, OS_DEADLINE_MS(200u)).code == OS_OK);
    os_wdt_family_reset();
  }

  /* 9B. Timer stop() listener drain (running AND oneshot-expired) + stale hw reject */
  {
    static os_timer_dev s_tdev;
    os_timer_family_config_t tcfg;
    os_device_desc desc;
    s9_timer_hw hw1;
    s9_timer_hw hw2;
    s9_timer_cb_ctx cb;
    os_timer t = OS_TIMER_INVALID;
    s9_timer_isr_arg isr_arg;
    smp_thread_t th;

    os_timer_family_reset();
    memset(&s_tdev, 0, sizeof(s_tdev));
    memset(&tcfg, 0, sizeof(tcfg));
    memset(&desc, 0, sizeof(desc));
    memset(&hw1, 0, sizeof(hw1));
    memset(&hw2, 0, sizeof(hw2));
    memset(&cb, 0, sizeof(cb));

    tcfg.mode = OS_TIMER_MODE_PERIODIC;
    tcfg.initial_period_ns = 1000000u;
    tcfg.period_mutable = true;

    hw1.base.ops = &g_s9_timer_ops;
    hw1.base.info.caps = (uint32_t)(OS_TIMER_CAP_PERIODIC |
                                    OS_TIMER_CAP_ONESHOT |
                                    OS_TIMER_CAP_WIDTH_32BIT);
    hw1.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
    hw1.base.info.timer_clk_hz = 1000000u;
    hw1.base.info.tick_hz = 1000000u;
    hw1.base.info.counter_bits = 32u;
    hw1.base.info.period_mutable = true;
    hw2.base = hw1.base;

    desc.name = "timer_s9";
    desc.family = OS_FAMILY_TIMER;
    desc.state = OS_DEVICE_STATE_READY;
    desc.runtime = (uint8_t *)&s_tdev;
    desc.family_config = (uint8_t *)&tcfg;

    TEST_CHECK(os_timer_register_device(&desc, &hw1.base).code == OS_OK);
    TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
    cb.base.on_event = s9_timer_on_ev;
    TEST_CHECK(os_timer_set_listener(t, &cb.base,
                                     OS_TIMER_EV_EXPIRE).code == OS_OK);

    /* Case 1: Periodic running -> os_timer_stop() drains in-flight listener */
    TEST_CHECK(os_timer_start_periodic(t, 1000000u).code == OS_OK);
    __atomic_store_n(&cb.entered, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&cb.exited, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&cb.hold_once, 1u, __ATOMIC_RELEASE);
    isr_arg.hw = &hw1.base;
    isr_arg.oneshot_stopped = false;
    TEST_CHECK(smp_thread_start(&th, s9_timer_isr_thread, &isr_arg));
    TEST_CHECK(smp_wait_u32_eq(&cb.entered, 1u, 1000u));

    TEST_CHECK(os_timer_stop(t).code == OS_OK);
    TEST_CHECK(__atomic_load_n(&cb.exited, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(smp_thread_join(th));

    /* Case 2: Oneshot-expired (!d->running) -> os_timer_stop() STILL drains listener */
    TEST_CHECK(os_timer_start_oneshot(t, 1000000u).code == OS_OK);
    __atomic_store_n(&cb.entered, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&cb.exited, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&cb.hold_once, 1u, __ATOMIC_RELEASE);
    isr_arg.hw = &hw1.base;
    isr_arg.oneshot_stopped = true;
    TEST_CHECK(smp_thread_start(&th, s9_timer_isr_thread, &isr_arg));
    TEST_CHECK(smp_wait_u32_eq(&cb.entered, 1u, 1000u));

    TEST_CHECK(os_timer_stop(t).code == OS_OK);
    TEST_CHECK(__atomic_load_n(&cb.exited, __ATOMIC_ACQUIRE) == 1u);
    TEST_CHECK(smp_thread_join(th));
    TEST_CHECK(os_timer_close(t, OS_DEADLINE_MS(200u)).code == OS_OK);
    os_timer_family_reset();

    /* Case 3: Stale backend identity rejection (d->hw != hw) */
    hw1.base.owner = &s_tdev;
    cb.hits = 0u;
    TEST_CHECK(os_timer_register_device(&desc, &hw2.base).code == OS_OK);
    TEST_CHECK(os_timer_open_device(&desc, &t).code == OS_OK);
    TEST_CHECK(os_timer_set_listener(t, &cb.base,
                                     OS_TIMER_EV_EXPIRE).code == OS_OK);
    TEST_CHECK(os_timer_start_periodic(t, 1000000u).code == OS_OK);

    {
      os_timer_capture_sample cap;
      memset(&cap, 0, sizeof(cap));
      g_host_in_isr = true;
      os_timer_hw_notify_expire(&hw1.base, false);
      os_timer_hw_notify_overflow(&hw1.base, 42u);
      os_timer_hw_notify_capture(&hw1.base, &cap, false);
      os_timer_hw_notify_overcapture(&hw1.base);
      g_host_in_isr = false;
      TEST_CHECK(cb.hits == 0u && s_tdev.event_count == 0u);

      g_host_in_isr = true;
      os_timer_hw_notify_expire(&hw2.base, false);
      g_host_in_isr = false;
      TEST_CHECK(cb.hits == 1u && s_tdev.event_count == 1u);
    }

    TEST_CHECK(os_timer_stop(t).code == OS_OK);
    TEST_CHECK(os_timer_close(t, OS_DEADLINE_MS(200u)).code == OS_OK);
    os_timer_family_reset();
  }

  return 0;
}

/* =========================================================================
 * S10: console Concurrent lowputc, Early/Late Handoff Quiesce, poll_notify
 * =========================================================================
 */

#define S10_FDT_MAGIC      UINT32_C(0xd00dfeed)
#define S10_FDT_BEGIN_NODE UINT32_C(1)
#define S10_FDT_END_NODE   UINT32_C(2)
#define S10_FDT_PROP       UINT32_C(3)
#define S10_FDT_END        UINT32_C(9)

typedef struct s10_fdt
{
  uint8_t  sbuf[1024];
  uint32_t slen;
  char     strs[256];
  uint32_t str_len;
  uint32_t crc_off;
} s10_fdt;

static void s10_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t s10_fdt_str(s10_fdt *fb, const char *s)
{
  uint32_t off = 0u;
  size_t len = strlen(s) + 1u;
  while (off < fb->str_len)
    {
      if (strcmp(fb->strs + off, s) == 0)
        {
          return off;
        }
      off += (uint32_t)(strlen(fb->strs + off) + 1u);
    }
  off = fb->str_len;
  memcpy(fb->strs + off, s, len);
  fb->str_len += (uint32_t)len;
  return off;
}

static void s10_fdt_u32(s10_fdt *fb, uint32_t v)
{
  s10_be32(fb->sbuf + fb->slen, v);
  fb->slen += 4u;
}

static void s10_fdt_begin(s10_fdt *fb, const char *name)
{
  size_t len = strlen(name) + 1u;
  size_t pad = (len + 3u) & ~(size_t)3u;
  s10_fdt_u32(fb, S10_FDT_BEGIN_NODE);
  memset(fb->sbuf + fb->slen, 0, pad);
  memcpy(fb->sbuf + fb->slen, name, len);
  fb->slen += (uint32_t)pad;
}

static void s10_fdt_prop_raw(s10_fdt *fb, const char *name,
                             const void *data, uint32_t len)
{
  uint32_t pad = (len + 3u) & ~3u;
  s10_fdt_u32(fb, S10_FDT_PROP);
  s10_fdt_u32(fb, len);
  s10_fdt_u32(fb, s10_fdt_str(fb, name));
  if (pad > 0u)
    {
      memset(fb->sbuf + fb->slen, 0, pad);
      if (len > 0u)
        {
          memcpy(fb->sbuf + fb->slen, data, len);
        }
      fb->slen += pad;
    }
}

static void s10_fdt_prop_u32(s10_fdt *fb, const char *name, uint32_t v)
{
  uint8_t b[4];
  s10_be32(b, v);
  s10_fdt_prop_raw(fb, name, b, 4u);
}

static void s10_fdt_prop_str(s10_fdt *fb, const char *name, const char *s)
{
  s10_fdt_prop_raw(fb, name, s, (uint32_t)(strlen(s) + 1u));
}

static uint32_t s10_fdt_finish(s10_fdt *fb, uint8_t *out, uint32_t cap)
{
  uint32_t off_struct = 56u;
  uint32_t off_strings;
  uint32_t total;
  uint32_t crc_pos;
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;

  s10_fdt_u32(fb, S10_FDT_END);
  off_strings = off_struct + fb->slen;
  total = off_strings + fb->str_len;
  if (total > cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  s10_be32(out + 0u, S10_FDT_MAGIC);
  s10_be32(out + 4u, total);
  s10_be32(out + 8u, off_struct);
  s10_be32(out + 12u, off_strings);
  s10_be32(out + 16u, 40u);
  s10_be32(out + 20u, 17u);
  s10_be32(out + 24u, 16u);
  s10_be32(out + 32u, fb->str_len);
  s10_be32(out + 36u, fb->slen);
  memcpy(out + off_struct, fb->sbuf, fb->slen);
  memcpy(out + off_strings, fb->strs, fb->str_len);

  crc_pos = off_struct + fb->crc_off;
  for (i = 0u; i < total; i++)
    {
      uint32_t b = (i >= crc_pos && i < crc_pos + 4u) ? 0u : out[i];
      int bit;
      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320))
                                 : (crc >> 1);
        }
    }
  s10_be32(out + crc_pos, crc ^ UINT32_C(0xFFFFFFFF));
  return total;
}

typedef struct s10_console_uart_hw
{
  os_uart_backend base;
  os_uart_port   *port;
} s10_console_uart_hw;

static s10_console_uart_hw g_s10_uart_hw;
static os_uart_dev g_s10_uart_devs[1];
static os_uart_family_config_t g_s10_uart_fcfg;
static _Alignas(32) uint8_t g_s10_rx_ring[256];
static uint32_t g_s10_in_open;
static uint32_t g_s10_lowputc_bytes;
static uint32_t g_s10_lowputc_during_open_violations;

static void s10_lowputc_cb(uint8_t ch)
{
  (void)ch;
  __atomic_fetch_add(&g_s10_lowputc_bytes, 1u, __ATOMIC_RELAXED);
  if (__atomic_load_n(&g_s10_in_open, __ATOMIC_ACQUIRE) != 0u)
    {
      __atomic_fetch_add(&g_s10_lowputc_during_open_violations, 1u,
                         __ATOMIC_RELAXED);
    }
}

static os_result s10_uart_configure(os_uart_backend *b,
                                    const os_uart_line *line,
                                    os_uart_line *actual)
{
  (void)b;
  __atomic_store_n(&g_s10_in_open, 1u, __ATOMIC_RELEASE);
  smp_sleep_ms(10u); /* Hold inside open_device() while lowputc writers race! */
  __atomic_store_n(&g_s10_in_open, 0u, __ATOMIC_RELEASE);
  *actual = *line;
  return OS_RESULT_OK;
}

static os_result s10_uart_tx_poll(os_uart_backend *b,
                                  const uint8_t *buf,
                                  uint32_t len,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag,
                                  uint32_t *out_sent)
{
  (void)b;
  (void)buf;
  (void)deadline;
  (void)abort_flag;
  *out_sent = len;
  return OS_RESULT_OK;
}

static os_result s10_uart_rx_start_irq(os_uart_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static os_result s10_uart_rx_stop(os_uart_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static os_result s10_uart_shutdown(os_uart_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_s10_uart_ops =
{
  .configure = s10_uart_configure,
  .tx_poll = s10_uart_tx_poll,
  .rx_start_irq = s10_uart_rx_start_irq,
  .rx_stop = s10_uart_rx_stop,
  .shutdown = s10_uart_shutdown
};

struct s10_dummy_cfg
{
  uint32_t id;
};

static os_result s10_uart_probe(const os_device_desc *dev,
                                const struct s10_dummy_cfg *cfg)
{
  os_device_desc *mdev = (os_device_desc *)(uintptr_t)dev;
  (void)cfg;
  memset(&g_s10_uart_fcfg, 0, sizeof(g_s10_uart_fcfg));
  g_s10_uart_fcfg.initial_line.baudrate = 115200u;
  g_s10_uart_fcfg.initial_line.data_bits = 8u;
  g_s10_uart_fcfg.initial_line.parity = OS_UART_PARITY_NONE;
  g_s10_uart_fcfg.initial_line.stop_half_bits = 2u;
  g_s10_uart_fcfg.rx_ring = g_s10_rx_ring;
  g_s10_uart_fcfg.rx_ring_bytes = sizeof(g_s10_rx_ring);
  g_s10_uart_fcfg.rx_mode = OS_UART_RX_RAW;
  g_s10_uart_fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  g_s10_uart_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  mdev->family_config = (uint8_t *)&g_s10_uart_fcfg;
  memset(&g_s10_uart_hw, 0, sizeof(g_s10_uart_hw));
  g_s10_uart_hw.base.ops = &g_s10_uart_ops;
  g_s10_uart_hw.port = &((os_uart_dev *)dev->runtime)->port;
  return os_uart_register_device(dev, &g_s10_uart_hw.base);
}

OS_DRIVER(g_s10_uart_drv, struct s10_dummy_cfg, s10_uart_probe);

typedef struct s10_writer_arg
{
  const struct file_operations *fops;
  uint32_t                      stop;
} s10_writer_arg;

static smp_thread_ret_t SMP_THREAD_CALL s10_writer_thread(void *arg)
{
  s10_writer_arg *a = (s10_writer_arg *)arg;
  struct file f;
  memset(&f, 0, sizeof(f));
  while (__atomic_load_n(&a->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      (void)a->fops->write(&f, "SMP\n", 4u);
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

typedef struct s10_poll_arg
{
  const struct file_operations *fops;
  uint32_t                      stop;
} s10_poll_arg;

static smp_thread_ret_t SMP_THREAD_CALL s10_poll_thread(void *arg)
{
  s10_poll_arg *a = (s10_poll_arg *)arg;
  struct file f;
  struct pollfd pfd;

  memset(&f, 0, sizeof(f));
  while (__atomic_load_n(&a->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      memset(&pfd, 0, sizeof(pfd));
      pfd.events = POLLIN;
      if (a->fops->poll(&f, &pfd, true) == 0)
        {
          smp_yield();
          (void)a->fops->poll(&f, &pfd, false);
        }
    }
  return SMP_THREAD_RET_ZERO;
}

static smp_thread_ret_t SMP_THREAD_CALL s10_rx_push_thread(void *arg)
{
  s10_poll_arg *a = (s10_poll_arg *)arg;
  const uint8_t ch[2] = { 'x', 'y' };
  while (__atomic_load_n(&a->stop, __ATOMIC_ACQUIRE) == 0u)
    {
      bool prev = g_host_in_isr;
      g_host_in_isr = true;
      os_uart_backend_rx_push(g_s10_uart_hw.port, ch, 2u, 0u);
      g_host_in_isr = prev;
      smp_yield();
    }
  return SMP_THREAD_RET_ZERO;
}

static int test_s10_console_smp_lowputc_handoff_poll(void)
{
  static os_device_desc s_devs[2];
  static os_resource s_res[4];
  static os_alias_entry s_aliases[1];
  static _Alignas(8) uint8_t s_arena[512];
  static uint8_t s_fdt_blob[1536];
  static const uint8_t k_zero_fp[OS_DTB_FINGERPRINT_BYTES] = { 0u };
  static const os_driver_entry k_drvs[] =
  {
    { .compatible = "test,s10-uart", .driver = &g_s10_uart_drv, .family = OS_FAMILY_UART }
  };
  static const os_family_entry k_fams[] =
  {
    {
      .name = "uart",
      .family = OS_FAMILY_UART,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
      .dev_align = (uint32_t)_Alignof(os_uart_dev),
      .dev_pool = (uint8_t *)g_s10_uart_devs,
      .dev_stride = (uint32_t)sizeof(os_uart_dev),
      .dev_capacity = 1u,
      .reset = os_uart_family_reset,
      .console_ops = &g_os_uart_console_ops
    }
  };
  os_platform_boot_desc bdesc;
  s10_fdt fb;
  uint32_t blob_len;
  const struct file_operations *fops;
  s10_writer_arg warg;
  smp_thread_t tw1;
  smp_thread_t tw2;

  os_console_host_reset();
  os_uart_family_reset();
  os_platform_reset();
  memset(g_s10_uart_devs, 0, sizeof(g_s10_uart_devs));
  memset(s_devs, 0, sizeof(s_devs));
  memset(s_res, 0, sizeof(s_res));
  memset(s_aliases, 0, sizeof(s_aliases));
  memset(&bdesc, 0, sizeof(bdesc));

  /* Build minimal FDT with chosen.console = "uart0" */
  memset(&fb, 0, sizeof(fb));
  s10_fdt_begin(&fb, "");
  s10_fdt_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_off = fb.slen + 12u;
  s10_fdt_prop_u32(&fb, "crc32", 0u);
  s10_fdt_prop_raw(&fb, "firmware-fingerprint", k_zero_fp,
                   OS_DTB_FINGERPRINT_BYTES);
  s10_fdt_prop_str(&fb, "board", "smp-s10");
  s10_fdt_begin(&fb, "chosen");
  s10_fdt_prop_str(&fb, "console", "uart0");
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_begin(&fb, "aliases");
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_begin(&fb, "providers");
  s10_fdt_prop_u32(&fb, "count", 0u);
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_begin(&fb, "devices");
  s10_fdt_prop_u32(&fb, "count", 1u);
  s10_fdt_begin(&fb, "uart0");
  s10_fdt_prop_u32(&fb, "phandle", 1u);
  s10_fdt_prop_str(&fb, "compatible", "test,s10-uart");
  s10_fdt_prop_str(&fb, "family", "uart");
  s10_fdt_prop_u32(&fb, "init-level", (uint32_t)OS_INIT_LEVEL_BUS);
  s10_fdt_begin(&fb, "hw-config");
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_begin(&fb, "resources");
  s10_fdt_prop_u32(&fb, "count", 0u);
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_u32(&fb, S10_FDT_END_NODE);
  s10_fdt_u32(&fb, S10_FDT_END_NODE);

  blob_len = s10_fdt_finish(&fb, s_fdt_blob, sizeof(s_fdt_blob));
  TEST_CHECK(blob_len > 0u);

  bdesc.drivers = k_drvs;
  bdesc.driver_count = 1u;
  bdesc.families = k_fams;
  bdesc.family_count = 1u;
  bdesc.devices = s_devs;
  bdesc.device_capacity = 2u;
  bdesc.resource_pool = s_res;
  bdesc.resource_capacity = 4u;
  bdesc.config_arena = s_arena;
  bdesc.config_arena_bytes = sizeof(s_arena);
  bdesc.aliases = s_aliases;
  bdesc.alias_count = 0u;
  bdesc.system_clock_hz = UINT64_C(64000000);
  bdesc.default_dtb = s_fdt_blob;
  bdesc.default_dtb_size = blob_len;

  TEST_CHECK(os_platform_boot(s_fdt_blob, blob_len, &bdesc).code == OS_OK);

  __atomic_store_n(&g_s10_in_open, 0u, __ATOMIC_RELEASE);
  __atomic_store_n(&g_s10_lowputc_bytes, 0u, __ATOMIC_RELEASE);
  __atomic_store_n(&g_s10_lowputc_during_open_violations, 0u, __ATOMIC_RELEASE);
  os_console_host_set_lowputc(s10_lowputc_cb);
  os_console_early_initialize();
  fops = os_console_host_fops();

  /* 10A. Concurrent lowputc writers racing os_console_late_initialize() handoff */
  warg.fops = fops;
  warg.stop = 0u;
  TEST_CHECK(smp_thread_start(&tw1, s10_writer_thread, &warg));
  TEST_CHECK(smp_thread_start(&tw2, s10_writer_thread, &warg));
  TEST_CHECK(smp_wait_u32_ge(&g_s10_lowputc_bytes, 8u, 1000u));

  TEST_CHECK(os_console_late_initialize().code == OS_OK);
  smp_sleep_ms(3u);
  __atomic_store_n(&warg.stop, 1u, __ATOMIC_RELEASE);
  TEST_CHECK(smp_thread_join(tw1));
  TEST_CHECK(smp_thread_join(tw2));

  TEST_CHECK(__atomic_load_n(&g_s10_lowputc_bytes, __ATOMIC_ACQUIRE) >= 8u);
  TEST_CHECK(__atomic_load_n(&g_s10_lowputc_during_open_violations,
                             __ATOMIC_ACQUIRE) == 0u);

  /* 10B. Concurrent console_poll() + poll_notify() + non-blocking read()
   *      under real recursive Level-2 enter_critical_section() + sched_lock().
   */
  {
    s10_poll_arg parg = { fops, 0u };
    smp_thread_t tp1;
    smp_thread_t tp2;
    struct file nf;
    char rbuf[32];
    uint32_t iter;

    memset(&nf, 0, sizeof(nf));
    nf.f_oflags = O_NONBLOCK;
    g_console_poll_notify_calls = 0u;
    __atomic_store_n(&g_console_poll_recursive_cs, true, __ATOMIC_RELEASE);

    TEST_CHECK(smp_thread_start(&tp1, s10_poll_thread, &parg));
    TEST_CHECK(smp_thread_start(&tp2, s10_rx_push_thread, &parg));

    for (iter = 0u; iter < 80u; iter++)
      {
        (void)fops->read(&nf, rbuf, sizeof(rbuf));
        smp_sleep_ms(1u);
      }

    __atomic_store_n(&parg.stop, 1u, __ATOMIC_RELEASE);
    TEST_CHECK(smp_thread_join(tp1));
    TEST_CHECK(smp_thread_join(tp2));
    __atomic_store_n(&g_console_poll_recursive_cs, false, __ATOMIC_RELEASE);
    TEST_CHECK(g_console_poll_notify_calls > 0u);
  }

  os_console_host_reset();
  os_uart_family_reset();
  os_platform_reset();
  return 0;
}

/* =========================================================================
 * S11: os_dma_reset() & os_dma_reset_heaps() Busy Refusal Without Assert
 * =========================================================================
 */

typedef struct s11_topo_wait_arg
{
  uint32_t  entered;
  uint32_t  woken;
  os_result res;
} s11_topo_wait_arg;

static bool s11_topo_wait_pred(os_typed_wait_queue *q, uintptr_t arg)
{
  (void)q;
  (void)arg;
  return g_os_dma_topology_updating;
}

static smp_thread_ret_t SMP_THREAD_CALL s11_topo_waiter_thread(void *arg)
{
  s11_topo_wait_arg *a = (s11_topo_wait_arg *)arg;
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
  __atomic_store_n(&a->entered, 1u, __ATOMIC_RELEASE);
  a->res = os_typed_wq_wait_deadline_locked(
    &g_os_dma_topo_waiters, &g_os_dma_lock, &flags, 0u,
    s11_topo_wait_pred, 0u, OS_DEADLINE_MS(500u), OS_DOMAIN_MEMORY);
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  __atomic_store_n(&a->woken, 1u, __ATOMIC_RELEASE);
  return SMP_THREAD_RET_ZERO;
}

static int test_s11_dma_reset_busy_refusal(void)
{
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  const os_memory_topology *topo;
  uint8_t *buf = g_smp_wb_ram + 4096u;
  irqstate_t flags;

  TEST_CHECK(smp_setup_dma_topology() == 0);

  /* 11A. Active mapping causes os_dma_reset() & os_dma_reset_heaps() to refuse
   *      cleanly without DEBUGASSERT, preserving topology & heaps.
   */
  TEST_CHECK(os_dma_prepare_tx(SMP_MASTER_USB, buf, 64u, 32u, true,
                               &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_is_active(&map));

  os_dma_reset();
  topo = os_dma_get_memory_topology();
  TEST_CHECK(topo != NULL && topo->window_count == 2u);
  TEST_CHECK(os_dma_heap_count() == 1u);
  TEST_CHECK(!g_os_dma_topology_updating);

  os_dma_reset_heaps();
  topo = os_dma_get_memory_topology();
  TEST_CHECK(topo != NULL && topo->window_count == 2u);
  TEST_CHECK(os_dma_heap_count() == 1u);
  TEST_CHECK(!g_os_dma_topology_updating);

  /* Release mapping -> verify active_ops > 0u on a heap ALSO refuses cleanly
   * and wakes g_os_dma_topo_waiters!
   */
  TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);
  TEST_CHECK(g_os_dma_active_mappings == 0u);
  TEST_CHECK(g_os_dma_heaps_head != NULL);

  {
    s11_topo_wait_arg warg;
    smp_thread_t th;

    memset(&warg, 0, sizeof(warg));
    flags = spin_lock_irqsave(&g_os_dma_lock);
    g_os_dma_heaps_head->active_ops++;
    g_os_dma_topology_updating = true;
    spin_unlock_irqrestore(&g_os_dma_lock, flags);

    TEST_CHECK(smp_thread_start(&th, s11_topo_waiter_thread, &warg));
    for (;;)
      {
        bool queued;
        flags = spin_lock_irqsave(&g_os_dma_lock);
        queued = !os_typed_wq_empty_locked(&g_os_dma_topo_waiters);
        spin_unlock_irqrestore(&g_os_dma_lock, flags);
        if (queued)
          {
            break;
          }
        smp_yield();
      }

    /* Clear updating briefly or trigger busy refusal: calling reset_heaps while
     * active_ops > 0u clears updating and posts g_os_dma_topo_waiters!
     */
    flags = spin_lock_irqsave(&g_os_dma_lock);
    g_os_dma_topology_updating = false;
    spin_unlock_irqrestore(&g_os_dma_lock, flags);

    os_dma_reset_heaps();
    TEST_CHECK(smp_thread_join(th));
    TEST_CHECK(warg.woken == 1u && warg.res.code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 1u);

    os_dma_reset();
    topo = os_dma_get_memory_topology();
    TEST_CHECK(topo != NULL && topo->window_count == 2u);
    TEST_CHECK(os_dma_heap_count() == 1u);
    TEST_CHECK(!g_os_dma_topology_updating);

    flags = spin_lock_irqsave(&g_os_dma_lock);
    g_os_dma_heaps_head->active_ops--;
    spin_unlock_irqrestore(&g_os_dma_lock, flags);
  }

  /* Once idle, os_dma_reset_heaps() removes heaps (preserving topology) and
   * os_dma_reset() clears topology cleanly!
   */
  os_dma_reset_heaps();
  TEST_CHECK(os_dma_heap_count() == 0u);
  topo = os_dma_get_memory_topology();
  TEST_CHECK(topo != NULL && topo->window_count == 2u);

  os_dma_reset();
  TEST_CHECK(os_dma_get_memory_topology() == NULL);
  return 0;
}

/* =========================================================================
 * Main Entrypoint
 * =========================================================================
 */

int main(void)
{
  printf("[S1] os_typed_waiter post_done release fence...\n");
  if (test_s1_waiter_post_done_fence() != 0)
    {
      return 1;
    }

  printf("[S2] os_typed_thread_join exited release fence...\n");
  if (test_s2_thread_join_exited_fence() != 0)
    {
      return 1;
    }

  printf("[S3] usb_dev_event_waiter concurrent callback + reset stress...\n");
  if (test_s3_usb_dev_event_waiter_stress() != 0)
    {
      return 1;
    }

  printf("[S4] os_irq_smp_slot + platform SMP IRQ APIs & fail-closed...\n");
  if (test_s4_irq_smp_slot_and_platform_irq() != 0)
    {
      return 1;
    }

  printf("[S5] Single-lock atomic abort + UART rollback & split-CRLF...\n");
  if (test_s5_atomic_abort_and_uart_smp() != 0)
    {
      return 1;
    }

  printf("[S6] jpeg finish_active_job vs concurrent os_jpeg_abort...\n");
  if (test_s6_jpeg_finish_active_job_vs_abort() != 0)
    {
      return 1;
    }

  printf("[S7] gpio debounce SMP + Level-2 + wd_start<0 rollback...\n");
  if (test_s7_gpio_debounce_smp_and_wd_fail() != 0)
    {
      return 1;
    }

  printf("[S8] usb_dev_ep CONNECTED/STOPPING/RESETTING + 4-class ep_gen + usb_net...\n");
  if (test_s8_usb_dev_ep_and_classes_smp() != 0)
    {
      return 1;
    }

  printf("[S9] wdt/timer stale backend reject + stop() listener drain...\n");
  if (test_s9_wdt_timer_stale_hw_and_stop_drain() != 0)
    {
      return 1;
    }

  printf("[S10] console SMP lowputc + handoff quiesce + poll_notify...\n");
  if (test_s10_console_smp_lowputc_handoff_poll() != 0)
    {
      return 1;
    }

  printf("[S11] os_dma_reset() & os_dma_reset_heaps() busy refusal...\n");
  if (test_s11_dma_reset_busy_refusal() != 0)
    {
      return 1;
    }

  printf("test_smp_concurrency: ALL 11 SMP SCENARIOS PASS\n");
  return 0;
}
