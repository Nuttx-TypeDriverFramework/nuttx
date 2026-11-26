#include "drivers/typed/core/internal.h"

#include <sched.h>
#include <nuttx/kthread.h>
#include <nuttx/sched.h>

static _Alignas(STACK_ALIGNMENT)
    uint8_t g_engine_stack[OS_CFG_CORE_ENGINE_STACK_BYTES];
static _Alignas(STACK_ALIGNMENT)
    uint8_t g_dispatch_stack[OS_CFG_CORE_DISPATCHER_STACK_BYTES];

static spinlock_t g_worker_lock = SP_UNLOCKED;
static sem_t g_engine_wake;
static sem_t g_dispatch_wake;
static sem_t g_engine_ready;
static sem_t g_dispatch_ready;
static pid_t g_engine_tid;
static pid_t g_dispatch_tid;
static bool g_workers_started;
static bool g_workers_starting;
static bool g_engine_signaled;
static bool g_dispatch_signaled;

bool os_typed_in_engine(void)
{
  pid_t tid = g_engine_tid;
  return tid > 0 && nxsched_gettid() == tid;
}

bool os_typed_in_dispatcher(void)
{
  pid_t tid = g_dispatch_tid;
  return tid > 0 && nxsched_gettid() == tid;
}

void os_typed_engine_notify(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_worker_lock);
  bool do_post = g_workers_started && !g_engine_signaled;
  if (do_post)
    {
      g_engine_signaled = true;
    }

  spin_unlock_irqrestore(&g_worker_lock, flags);
  if (do_post)
    {
      nxsem_post(&g_engine_wake);
    }
}

void os_typed_dispatch_notify(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_worker_lock);
  bool do_post = g_workers_started && !g_dispatch_signaled;
  if (do_post)
    {
      g_dispatch_signaled = true;
    }

  spin_unlock_irqrestore(&g_worker_lock, flags);
  if (do_post)
    {
      nxsem_post(&g_dispatch_wake);
    }
}

static int engine_thread_main(int argc, char *argv[])
{
  (void)argc;
  (void)argv;

  g_engine_tid = nxsched_gettid();
  nxsem_post(&g_engine_ready);

  for (;;)
    {
      irqstate_t flags = spin_lock_irqsave(&g_worker_lock);
      g_engine_signaled = false;
      spin_unlock_irqrestore(&g_worker_lock, flags);

      uint32_t steps = 0u;
      while (steps < OS_CFG_CORE_ENGINE_STEPS_PER_ROUND &&
             os_typed_engine_pump_once())
        {
          steps++;
        }

      if (steps >= OS_CFG_CORE_ENGINE_STEPS_PER_ROUND)
        {
          sched_yield();
          continue;
        }

      flags = spin_lock_irqsave(&g_worker_lock);
      bool already = g_engine_signaled;
      spin_unlock_irqrestore(&g_worker_lock, flags);
      if (!already)
        {
          (void)os_typed_wait_sem(&g_engine_wake,
                                  os_typed_engine_next_deadline());
        }
    }

  return 0;
}

static int dispatch_thread_main(int argc, char *argv[])
{
  (void)argc;
  (void)argv;

  g_dispatch_tid = nxsched_gettid();
  nxsem_post(&g_dispatch_ready);

  for (;;)
    {
      irqstate_t flags = spin_lock_irqsave(&g_worker_lock);
      g_dispatch_signaled = false;
      spin_unlock_irqrestore(&g_worker_lock, flags);

      uint32_t events = 0u;
      while (events < OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND &&
             os_typed_dispatch_pump_once())
        {
          events++;
        }

      if (events >= OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND)
        {
          sched_yield();
          continue;
        }

      flags = spin_lock_irqsave(&g_worker_lock);
      bool already = g_dispatch_signaled;
      spin_unlock_irqrestore(&g_worker_lock, flags);
      if (!already)
        {
          (void)os_typed_wait_sem(&g_dispatch_wake, OS_DEADLINE_INFINITE);
        }
    }

  return 0;
}

os_result os_typed_workers_ensure_started(void)
{
  irqstate_t flags;
  int pid1;
  int pid2;

  flags = spin_lock_irqsave(&g_worker_lock);
  if (g_workers_started)
    {
      spin_unlock_irqrestore(&g_worker_lock, flags);
      return OS_RESULT_OK;
    }

  if (g_workers_starting)
    {
      spin_unlock_irqrestore(&g_worker_lock, flags);
      return os_core_res(OS_BUSY);
    }

  g_workers_starting = true;
  spin_unlock_irqrestore(&g_worker_lock, flags);

  (void)nxsem_init(&g_engine_wake, 0, 0);
  (void)nxsem_init(&g_dispatch_wake, 0, 0);
  (void)nxsem_init(&g_engine_ready, 0, 0);
  (void)nxsem_init(&g_dispatch_ready, 0, 0);

  pid1 = kthread_create_with_stack("typed_engine",
                                   OS_CFG_CORE_ENGINE_PRIORITY,
                                   g_engine_stack,
                                   sizeof(g_engine_stack),
                                   engine_thread_main, NULL);
  if (pid1 < 0)
    {
      flags = spin_lock_irqsave(&g_worker_lock);
      g_workers_starting = false;
      spin_unlock_irqrestore(&g_worker_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  pid2 = kthread_create_with_stack("typed_dispatch",
                                   OS_CFG_CORE_DISPATCHER_PRIORITY,
                                   g_dispatch_stack,
                                   sizeof(g_dispatch_stack),
                                   dispatch_thread_main, NULL);
  if (pid2 < 0)
    {
      (void)nxtask_delete(pid1);
      flags = spin_lock_irqsave(&g_worker_lock);
      g_workers_starting = false;
      spin_unlock_irqrestore(&g_worker_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  (void)os_typed_wait_sem(&g_engine_ready, OS_DEADLINE_INFINITE);
  (void)os_typed_wait_sem(&g_dispatch_ready, OS_DEADLINE_INFINITE);

  flags = spin_lock_irqsave(&g_worker_lock);
  g_workers_started = true;
  g_workers_starting = false;
  spin_unlock_irqrestore(&g_worker_lock, flags);
  return OS_RESULT_OK;
}
