#include "session_private.h"
#include "service_private.h"
#include "workers.h"
#include "console_admission.h"
#include "publication_internal.h"
#include "soc_clock_binding_internal.h"
#include "../platform/memory_internal.h"

#include <errno.h>
#include <limits.h>
#include <malloc.h>
#include <sched.h>
#include <string.h>
#include <time.h>
#include <nuttx/irq.h>
#include <nuttx/kthread.h>
#include <nuttx/mm/mm.h>
#include <nuttx/sched.h>
#include <generated/typed/product_profile.h>

#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
extern bool os_typed_host_stack_verify(pid_t pid, size_t requested_bytes);
#endif

_Static_assert(OS_CFG_CORE_ENGINE_STACK_BYTES > 0 &&
               OS_CFG_CORE_ENGINE_STACK_BYTES <= INT_MAX &&
               OS_CFG_CORE_ENGINE_STACK_BYTES % STACK_ALIGNMENT == 0,
               "engine caller stack must satisfy target stack alignment");
_Static_assert(OS_CFG_CORE_DISPATCHER_STACK_BYTES > 0 &&
               OS_CFG_CORE_DISPATCHER_STACK_BYTES <= INT_MAX &&
               OS_CFG_CORE_DISPATCHER_STACK_BYTES % STACK_ALIGNMENT == 0,
               "dispatcher caller stack must satisfy target stack alignment");

enum typed_worker_phase
{
  TYPED_WORKERS_FREE = 0,
  TYPED_WORKERS_CREATING,
  TYPED_WORKERS_PARKED,
  TYPED_WORKERS_RUNNING,
  TYPED_WORKERS_STOPPING
};

static _Alignas(STACK_ALIGNMENT)
    uint8_t g_engine_stack[OS_CFG_CORE_ENGINE_STACK_BYTES];
static _Alignas(STACK_ALIGNMENT)
    uint8_t g_dispatch_stack[OS_CFG_CORE_DISPATCHER_STACK_BYTES];
static sem_t g_engine_start;
static sem_t g_dispatch_start;
static sem_t g_engine_parked;
static sem_t g_dispatch_parked;
static sem_t g_engine_quiet;
static sem_t g_dispatch_quiet;
static sem_t g_exit_hold;
static pid_t g_engine_pid;
static pid_t g_dispatch_pid;
static struct tcb_s *g_engine_tcb_identity;
static struct tcb_s *g_dispatch_tcb_identity;
static uint32_t g_workers_phase;
static bool g_stop_requested;
static bool g_engine_quiet_seen;
static bool g_dispatch_quiet_seen;
static bool g_engine_delete_requested;
static bool g_dispatch_delete_requested;

static bool typed_workers_stopping(void)
{
  irqstate_t flags;
  bool stop;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  stop = g_stop_requested;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return stop;
}

bool os_typed_workers_running(void)
{
  irqstate_t flags;
  bool running;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  running = g_workers_phase == TYPED_WORKERS_RUNNING;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return running;
}

static bool typed_budget_done(uint64_t start_ns, uint64_t limit_ns,
                              uint32_t steps, uint32_t maximum_steps)
{
  uint64_t now_ns = os_typed_now_ns();
  return steps >= maximum_steps ||
         (steps != 0 && now_ns >= start_ns &&
          now_ns - start_ns >= limit_ns);
}

static os_deadline typed_earlier(os_deadline a, os_deadline b)
{
  return a.monotonic_ns <= b.monotonic_ns ? a : b;
}

static int typed_engine_entry(int argc, char *argv[])
{
  os_deadline request_due;
  os_deadline cleanup_due;
  os_deadline dma_due;
  os_deadline retire_due;
  os_deadline clock_due;
  os_deadline wait_until;
  os_result result;
  uint64_t round_start;
  uint32_t steps;
  bool progress;
  bool cleanup_pending;
  bool dma_pending;
  bool retire_pending;
  bool clock_pending;
  bool clock_attempted;
  bool advanced;
  bool done;
  struct os_typed_service_cleanup_status fault;

  (void)argc;
  (void)argv;
  nxsem_post(&g_engine_parked);
  nxsem_wait_uninterruptible(&g_engine_start);
  while (!typed_workers_stopping())
    {
      round_start = os_typed_now_ns();
      steps = 0;
      progress = false;
      clock_attempted = false;
      do
        {
          advanced = false;
          if (typed_workers_stopping())
            {
              break;
            }

          result = os_typed_engine_pump_once();
          if (result.code == OS_OK)
            {
              progress = true;
              advanced = true;
              steps++;
            }

          os_typed_publication_reap_retired();
          if (typed_budget_done(round_start, OS_CFG_CORE_ENGINE_TIME_NS,
                                steps, OS_CFG_CORE_ENGINE_STEPS_PER_ROUND))
            {
              break;
            }

          cleanup_pending = os_typed_services_cleanup_pending(&cleanup_due);
          if (cleanup_pending &&
              !os_typed_services_cleanup_fault(&fault) &&
              (cleanup_due.monotonic_ns == 0 ||
               cleanup_due.monotonic_ns <= os_typed_now_ns()))
            {
              result = os_typed_services_cleanup_step(&cleanup_due, &done);
              if (result.code == OS_OK)
                {
                  progress = true;
                  advanced = true;
                  steps++;
                }
            }

          if (typed_budget_done(round_start, OS_CFG_CORE_ENGINE_TIME_NS,
                                steps, OS_CFG_CORE_ENGINE_STEPS_PER_ROUND))
            {
              break;
            }

          dma_pending = os_typed_dma_cleanup_pending(&dma_due);
          if (dma_pending &&
              (dma_due.monotonic_ns == 0 ||
               dma_due.monotonic_ns <= os_typed_now_ns()))
            {
              result = os_typed_dma_cleanup_step(&dma_due, &done);
              if (result.code == OS_OK)
                {
                  progress = true;
                  advanced = true;
                  steps++;
                }
            }

          if (typed_budget_done(round_start, OS_CFG_CORE_ENGINE_TIME_NS,
                                steps, OS_CFG_CORE_ENGINE_STEPS_PER_ROUND))
            {
              break;
            }

          if (!clock_attempted &&
              os_typed_clock_binding_fault_pending(&clock_due))
            {
              result = os_typed_clock_binding_retry_faults();
              if (result.code == OS_OK)
                {
                  progress = true;
                  advanced = true;
                  steps++;
                }
              else
                {
                  clock_attempted = true;
                }
            }

          if (!advanced)
            {
              break;
            }
        }
      while (!typed_budget_done(round_start, OS_CFG_CORE_ENGINE_TIME_NS,
                                steps, OS_CFG_CORE_ENGINE_STEPS_PER_ROUND));

      if (typed_workers_stopping())
        {
          break;
        }

      if (progress && typed_budget_done(round_start,
                                        OS_CFG_CORE_ENGINE_TIME_NS, steps,
                                        OS_CFG_CORE_ENGINE_STEPS_PER_ROUND))
        {
          sched_yield();
          continue;
        }

      request_due = os_typed_engine_next_deadline();
      cleanup_pending = os_typed_services_cleanup_pending(&cleanup_due);
      if (cleanup_pending && os_typed_services_cleanup_fault(&fault))
        {
          cleanup_pending = false;
        }

      wait_until = cleanup_pending ? typed_earlier(request_due,
                                                   cleanup_due) :
                    request_due;
      dma_pending = os_typed_dma_cleanup_pending(&dma_due);
      if (dma_pending)
        {
          wait_until = typed_earlier(wait_until, dma_due);
        }
      retire_pending = os_typed_publication_retire_pending(&retire_due);
      if (retire_pending)
        {
          wait_until = typed_earlier(wait_until, retire_due);
        }
      clock_pending = os_typed_clock_binding_fault_pending(&clock_due);
      if (clock_pending)
        {
          wait_until = typed_earlier(wait_until, clock_due);
        }
      if (wait_until.monotonic_ns == 0)
        {
          wait_until.monotonic_ns = UINT64_MAX;
        }

      os_typed_engine_wait(wait_until);
    }

  nxsem_post(&g_engine_quiet);
  for (;;)
    {
      if (nxsem_wait_uninterruptible(&g_exit_hold) == -ECANCELED)
        {
          return 0;
        }
    }
}

static int typed_dispatch_entry(int argc, char *argv[])
{
  os_deadline infinite = {UINT64_MAX};
  os_result result;
  uint64_t round_start;
  uint32_t events;
  bool progress;

  (void)argc;
  (void)argv;
  nxsem_post(&g_dispatch_parked);
  nxsem_wait_uninterruptible(&g_dispatch_start);
  while (!typed_workers_stopping())
    {
      round_start = os_typed_now_ns();
      events = 0;
      progress = false;
      do
        {
          if (typed_workers_stopping())
            {
              break;
            }

          result = os_typed_dispatch_pump_once();
          if (result.code != OS_OK)
            {
              break;
            }

          progress = true;
          events++;
        }
      while (!typed_budget_done(round_start, OS_CFG_CORE_DISPATCH_TIME_NS,
                                events,
                                OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND));

      if (typed_workers_stopping())
        {
          break;
        }

      if (progress && typed_budget_done(round_start,
                                        OS_CFG_CORE_DISPATCH_TIME_NS, events,
                                        OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND))
        {
          sched_yield();
          continue;
        }

      os_typed_dispatch_wait(infinite);
    }

  nxsem_post(&g_dispatch_quiet);
  for (;;)
    {
      if (nxsem_wait_uninterruptible(&g_exit_hold) == -ECANCELED)
        {
          return 0;
        }
    }
}

static os_result typed_worker_sems_init(void)
{
  sem_t *sems[] =
  {
    &g_engine_start, &g_dispatch_start, &g_engine_parked,
    &g_dispatch_parked, &g_engine_quiet, &g_dispatch_quiet,
    &g_exit_hold
  };
  uint32_t i;

  for (i = 0; i < sizeof(sems) / sizeof(sems[0]); i++)
    {
      if (nxsem_init(sems[i], 0, 0) < 0)
        {
          while (i > 0)
            {
              nxsem_destroy(sems[--i]);
            }

          return os_typed_result(OS_NO_MEMORY);
        }
    }

  os_result result = os_typed_request_worker_sems_init();
  if (result.code != OS_OK)
    {
      nxsem_destroy(&g_exit_hold);
      nxsem_destroy(&g_dispatch_quiet);
      nxsem_destroy(&g_engine_quiet);
      nxsem_destroy(&g_dispatch_parked);
      nxsem_destroy(&g_engine_parked);
      nxsem_destroy(&g_dispatch_start);
      nxsem_destroy(&g_engine_start);
    }

  return result;
}

static void typed_worker_sems_destroy(void)
{
  nxsem_destroy(&g_exit_hold);
  nxsem_destroy(&g_dispatch_quiet);
  nxsem_destroy(&g_engine_quiet);
  nxsem_destroy(&g_dispatch_parked);
  nxsem_destroy(&g_engine_parked);
  nxsem_destroy(&g_dispatch_start);
  nxsem_destroy(&g_engine_start);
  os_typed_request_worker_sems_destroy();
}

static os_result typed_check_group(const struct task_group_s *group)
{
  const struct fdlist *fdlist;
  os_result result;
  uint32_t i;

  if (group == NULL)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  result = os_typed_internal_range_check(group, sizeof(*group));
  if (result.code != OS_OK)
    {
      return result;
    }

  if (group->tg_info != NULL)
    {
      result = os_typed_internal_range_check(group->tg_info,
                                              sizeof(*group->tg_info));
      if (result.code != OS_OK)
        {
          return result;
        }
    }

#ifndef CONFIG_DISABLE_ENVIRON
  if (group->tg_envp != NULL)
    {
      if (group->tg_envpc < 0 || group->tg_envc < 0 ||
          group->tg_envc > group->tg_envpc ||
          (size_t)group->tg_envpc > SIZE_MAX / sizeof(char *))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      result = os_typed_internal_range_check(
          group->tg_envp, (size_t)group->tg_envpc * sizeof(char *));
      if (result.code != OS_OK)
        {
          return result;
        }

      for (i = 0; i < (uint32_t)group->tg_envc; i++)
        {
          if (group->tg_envp[i] != NULL)
            {
              result = os_typed_internal_cstring_check(group->tg_envp[i]);
              if (result.code != OS_OK)
                {
                  return result;
                }
            }
        }
    }
#endif

  fdlist = &group->tg_fdlist;
  if (fdlist->fl_prefd != NULL)
    {
      result = os_typed_internal_range_check(fdlist->fl_prefd,
                                              sizeof(*fdlist->fl_prefd));
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  if (fdlist->fl_fds != NULL)
    {
      result = os_typed_internal_range_check(
          fdlist->fl_fds, fdlist->fl_rows * sizeof(struct fd *));
      if (result.code != OS_OK)
        {
          return result;
        }

      for (i = 0; i < fdlist->fl_rows; i++)
        {
          if (fdlist->fl_fds[i] != NULL)
            {
              result = os_typed_internal_range_check(
                  fdlist->fl_fds[i],
                  CONFIG_NFILE_DESCRIPTORS_PER_BLOCK * sizeof(struct fd));
              if (result.code != OS_OK)
                {
                  return result;
                }
            }
        }
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_worker_tcb_placement_check(pid_t pid,
    const void *stack, size_t stack_size)
{
  struct tcb_s *tcb = nxsched_get_tcb(pid);
  os_result result;

  if (tcb == NULL || tcb->group == NULL)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_internal_range_check(tcb, sizeof(*tcb));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = typed_check_group(tcb->group);
  if (result.code != OS_OK)
    {
      return result;
    }

#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
  if ((pid == g_engine_pid && stack == g_engine_stack &&
       stack_size == sizeof(g_engine_stack)) ||
      (pid == g_dispatch_pid && stack == g_dispatch_stack &&
       stack_size == sizeof(g_dispatch_stack)))
    {
      if (!os_typed_host_stack_verify(pid, stack_size))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      return os_typed_internal_range_check(stack, stack_size);
    }
#endif

  if ((tcb->flags & TCB_FLAG_FREE_STACK) != 0 ||
      tcb->stack_alloc_ptr != stack ||
      tcb->adj_stack_size > stack_size ||
      (uintptr_t)tcb->stack_base_ptr < (uintptr_t)stack ||
      (uintptr_t)tcb->stack_base_ptr >= (uintptr_t)stack + stack_size)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  return os_typed_internal_range_check(stack, stack_size);
}

static os_result typed_check_placement(void)
{
  os_result result = os_typed_internal_range_check(&g_workers_phase,
                                                   sizeof(g_workers_phase));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_pid,
                                          sizeof(g_engine_pid));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_pid,
                                          sizeof(g_dispatch_pid));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_stop_requested,
                                          sizeof(g_stop_requested));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_quiet_seen,
                                          sizeof(g_engine_quiet_seen));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_quiet_seen,
                                          sizeof(g_dispatch_quiet_seen));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_delete_requested,
                                          sizeof(g_engine_delete_requested));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_delete_requested,
                                          sizeof(g_dispatch_delete_requested));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_tcb_identity,
                                          sizeof(g_engine_tcb_identity));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_tcb_identity,
                                          sizeof(g_dispatch_tcb_identity));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_engine_stack,
                                          sizeof(g_engine_stack));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_dispatch_stack,
                                          sizeof(g_dispatch_stack));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_start,
                                          sizeof(g_engine_start));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_start,
                                          sizeof(g_dispatch_start));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_parked,
                                          sizeof(g_engine_parked));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_parked,
                                          sizeof(g_dispatch_parked));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_quiet,
                                          sizeof(g_engine_quiet));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_dispatch_quiet,
                                          sizeof(g_dispatch_quiet));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_exit_hold,
                                          sizeof(g_exit_hold));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_request_sync_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_pool_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_registry_pool_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_namespace_pool_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_console_admission_pool_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_control_guard_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_services_placement_check();
}

static os_result typed_management_deadline(os_deadline *deadline)
{
  struct timespec now_time;
  uint64_t now;

  if (clock_gettime(CLOCK_MONOTONIC, &now_time) < 0 ||
      now_time.tv_sec < 0 || now_time.tv_nsec < 0 ||
      now_time.tv_nsec >= 1000000000 ||
      (uint64_t)now_time.tv_sec >
          (UINT64_MAX - (uint64_t)now_time.tv_nsec) / 1000000000ull)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  now = (uint64_t)now_time.tv_sec * 1000000000ull + now_time.tv_nsec;
  if (deadline == NULL || OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS == 0 ||
      OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS == UINT64_MAX ||
      now > UINT64_MAX - OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS)
    {
      return os_typed_result(OS_TIMEOUT);
    }

  deadline->monotonic_ns = now + OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS;
  return os_typed_result(OS_OK);
}

/* A created parked task still owns its caller stack even if the creator's
 * acknowledgement wait fails. Record a retryable stop state before any
 * cleanup precondition can fail, and wake a task that has not run yet. */
static void typed_startup_stop_intent(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_workers_phase == TYPED_WORKERS_CREATING)
    {
      g_workers_phase = TYPED_WORKERS_STOPPING;
      g_stop_requested = true;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_engine_start);
  nxsem_post(&g_dispatch_start);
  os_typed_engine_notify();
  os_typed_dispatch_notify();
}

os_result os_typed_workers_create_parked(
    struct os_typed_worker_boot_report *out)
{
  struct mallinfo before;
  struct mallinfo after;
  os_result result;
  os_deadline deadline;
  irqstate_t flags;
  int pid;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  if (!os_typed_registry_gate_is_closed() ||
      OS_CFG_CORE_ENGINE_PRIORITY < SCHED_PRIORITY_MIN ||
      OS_CFG_CORE_ENGINE_PRIORITY > SCHED_PRIORITY_MAX ||
      OS_CFG_CORE_DISPATCHER_PRIORITY < SCHED_PRIORITY_MIN ||
      OS_CFG_CORE_DISPATCHER_PRIORITY > SCHED_PRIORITY_MAX ||
      OS_CFG_CORE_ENGINE_STEPS_PER_ROUND == 0 ||
      OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND == 0 ||
      OS_CFG_CORE_ENGINE_TIME_NS == 0 ||
      OS_CFG_CORE_DISPATCH_TIME_NS == 0)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  result = typed_management_deadline(&deadline);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_workers_phase != TYPED_WORKERS_FREE)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  g_workers_phase = TYPED_WORKERS_CREATING;
  g_stop_requested = false;
  g_engine_quiet_seen = false;
  g_dispatch_quiet_seen = false;
  g_engine_delete_requested = false;
  g_dispatch_delete_requested = false;
  g_engine_tcb_identity = NULL;
  g_dispatch_tcb_identity = NULL;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  result = typed_worker_sems_init();
  if (result.code != OS_OK)
    {
      goto fail_no_threads;
    }

  result = typed_check_placement();
  if (result.code != OS_OK)
    {
      goto fail_no_threads_destroy;
    }

  before = kmm_mallinfo();
  if (before.uordblks < 0)
    {
      result = os_typed_result(OS_CONFIG_CONFLICT);
      goto fail_no_threads_destroy;
    }

  pid = kthread_create_with_stack("typed-engine",
                                   OS_CFG_CORE_ENGINE_PRIORITY,
                                   g_engine_stack,
                                   OS_CFG_CORE_ENGINE_STACK_BYTES,
                                   typed_engine_entry, NULL);
  if (pid <= 0)
    {
      result = os_typed_result(pid == -ENOMEM ? OS_NO_MEMORY : OS_IO_ERROR);
      goto fail_no_threads_destroy;
    }

  g_engine_pid = pid;
  result = os_typed_wait_changed(&g_engine_parked, deadline);
  if (result.code != OS_OK)
    {
      goto fail_one_thread;
    }

  g_engine_tcb_identity = nxsched_get_tcb(g_engine_pid);
  os_typed_engine_bind_tid(g_engine_pid);

  pid = kthread_create_with_stack("typed-dispatch",
                                   OS_CFG_CORE_DISPATCHER_PRIORITY,
                                   g_dispatch_stack,
                                   OS_CFG_CORE_DISPATCHER_STACK_BYTES,
                                   typed_dispatch_entry, NULL);
  if (pid <= 0)
    {
      result = os_typed_result(pid == -ENOMEM ? OS_NO_MEMORY : OS_IO_ERROR);
      goto fail_one_thread;
    }

  g_dispatch_pid = pid;
  result = os_typed_wait_changed(&g_dispatch_parked, deadline);
  if (result.code != OS_OK)
    {
      goto fail_two_threads;
    }

  g_dispatch_tcb_identity = nxsched_get_tcb(g_dispatch_pid);

  result = os_typed_worker_tcb_placement_check(g_engine_pid, g_engine_stack,
                            sizeof(g_engine_stack));
  if (result.code != OS_OK)
    {
      goto fail_two_threads;
    }

  result = os_typed_worker_tcb_placement_check(g_dispatch_pid,
                                                g_dispatch_stack,
                            sizeof(g_dispatch_stack));
  if (result.code != OS_OK)
    {
      goto fail_two_threads;
    }


  after = kmm_mallinfo();
  if (after.uordblks < before.uordblks || after.uordblks < 0)
    {
      result = os_typed_result(OS_CONFIG_CONFLICT);
      goto fail_two_threads;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  g_workers_phase = TYPED_WORKERS_PARKED;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_dispatch_bind_tid(g_dispatch_pid);
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1;
  out->abi.abi_minor = 0;
  out->engine_pid = g_engine_pid;
  out->dispatcher_pid = g_dispatch_pid;
  out->kmm_before_used = before.uordblks;
  out->kmm_after_used = after.uordblks;
  out->kmm_delta_bytes = after.uordblks - before.uordblks;
  out->placement_verified = 1;
  return os_typed_result(OS_OK);

fail_two_threads:
  {
    os_result cleanup;
    typed_startup_stop_intent();
    cleanup = os_typed_workers_quiesce_delete(deadline);
    return cleanup.code == OS_OK ? result : cleanup;
  }
fail_one_thread:
  {
    os_result cleanup;
    typed_startup_stop_intent();
    cleanup = os_typed_workers_quiesce_delete(deadline);
    return cleanup.code == OS_OK ? result : cleanup;
  }
fail_no_threads_destroy:
  typed_worker_sems_destroy();
fail_no_threads:
  flags = spin_lock_irqsave(&g_typed_core_lock);
  g_workers_phase = TYPED_WORKERS_FREE;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

os_result os_typed_workers_activate(void)
{
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_workers_phase != TYPED_WORKERS_PARKED)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_workers_phase = TYPED_WORKERS_RUNNING;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_engine_start);
  nxsem_post(&g_dispatch_start);
  return os_typed_result(OS_OK);
}

os_result os_typed_workers_quiesce_delete(os_deadline deadline)
{
  irqstate_t flags;
  os_result result;
  int ret;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      (g_engine_pid > 0 && nxsched_gettid() == g_engine_pid))
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (!os_typed_registry_gate_is_closed() ||
      !os_typed_request_runtime_drained() ||
      !os_typed_sessions_drained() ||
      !os_typed_services_runtime_drained())
    {
      return os_typed_result(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_workers_phase != TYPED_WORKERS_PARKED &&
      g_workers_phase != TYPED_WORKERS_RUNNING &&
      g_workers_phase != TYPED_WORKERS_CREATING &&
      g_workers_phase != TYPED_WORKERS_STOPPING)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_workers_phase = TYPED_WORKERS_STOPPING;
  g_stop_requested = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_engine_start);
  nxsem_post(&g_dispatch_start);
  os_typed_engine_notify();
  os_typed_dispatch_notify();

  if (g_engine_pid > 0 && !g_engine_quiet_seen)
    {
      result = os_typed_wait_changed(&g_engine_quiet, deadline);
      if (result.code != OS_OK)
        {
          return result;
        }

      g_engine_quiet_seen = true;
    }

  if (g_dispatch_pid > 0 && !g_dispatch_quiet_seen)
    {
      result = os_typed_wait_changed(&g_dispatch_quiet, deadline);
      if (result.code != OS_OK)
        {
          return result;
        }

      g_dispatch_quiet_seen = true;
    }

  if (g_dispatch_pid > 0)
    {
      if (g_dispatch_tcb_identity == NULL)
        {
          g_dispatch_tcb_identity = nxsched_get_tcb(g_dispatch_pid);
        }

      if (!g_dispatch_delete_requested)
        {
          ret = nxtask_delete(g_dispatch_pid);
          if (ret < 0)
            {
              return os_typed_result(OS_IO_ERROR);
            }

          g_dispatch_delete_requested = true;
        }

      if (nxsched_get_tcb(g_dispatch_pid) == g_dispatch_tcb_identity)
        {
          return os_typed_result(OS_BUSY);
        }

      g_dispatch_pid = 0;
      g_dispatch_tcb_identity = NULL;
      g_dispatch_delete_requested = false;
      os_typed_dispatch_bind_tid(0);
    }

  if (g_engine_pid > 0)
    {
      if (g_engine_tcb_identity == NULL)
        {
          g_engine_tcb_identity = nxsched_get_tcb(g_engine_pid);
        }

      if (!g_engine_delete_requested)
        {
          ret = nxtask_delete(g_engine_pid);
          if (ret < 0)
            {
              return os_typed_result(OS_IO_ERROR);
            }

          g_engine_delete_requested = true;
        }

      if (nxsched_get_tcb(g_engine_pid) == g_engine_tcb_identity)
        {
          return os_typed_result(OS_BUSY);
        }

      g_engine_pid = 0;
      g_engine_tcb_identity = NULL;
      g_engine_delete_requested = false;
      os_typed_engine_bind_tid(0);
    }

  typed_worker_sems_destroy();
  flags = spin_lock_irqsave(&g_typed_core_lock);
  g_workers_phase = TYPED_WORKERS_FREE;
  g_stop_requested = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}
