#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <drivers/typed/tests/host_wqueue.h>
#include <errno.h>
#include <nuttx/wqueue.h>

static SRWLOCK            g_host_wq_lock = SRWLOCK_INIT;
static CONDITION_VARIABLE g_host_wq_cv   = CONDITION_VARIABLE_INIT;
static struct work_s     *g_host_wq_head = NULL;

static void host_wq_unlink_locked(struct work_s *work)
{
  struct work_s **pp = &g_host_wq_head;

  while (*pp != NULL)
    {
      if (*pp == work)
        {
          *pp = work->next;
          break;
        }
      pp = &(*pp)->next;
    }
  work->next = NULL;
  work->queued = false;
}

int work_queue(int qid, FAR struct work_s *work, worker_t worker,
               FAR void *arg, clock_t delay)
{
  struct work_s **pp;

  if (work == NULL || worker == NULL)
    {
      return -EINVAL;
    }

  AcquireSRWLockExclusive(&g_host_wq_lock);
  if (work->queued)
    {
      host_wq_unlink_locked(work);
    }

  work->worker = worker;
  work->arg = arg;
  work->delay = delay;
  work->qid = qid;
  work->queued = true;
  work->next = NULL;

  pp = &g_host_wq_head;
  while (*pp != NULL)
    {
      pp = &(*pp)->next;
    }
  *pp = work;
  ReleaseSRWLockExclusive(&g_host_wq_lock);
  return 0;
}

int work_cancel_sync(int qid, FAR struct work_s *work)
{
  (void)qid;
  if (work == NULL)
    {
      return -EINVAL;
    }

  AcquireSRWLockExclusive(&g_host_wq_lock);
  if (work->queued)
    {
      host_wq_unlink_locked(work);
    }
  while (work->running > 0u)
    {
      SleepConditionVariableSRW(&g_host_wq_cv, &g_host_wq_lock, INFINITE, 0u);
    }
  ReleaseSRWLockExclusive(&g_host_wq_lock);
  return 0;
}

bool os_host_lpwork_pump_once(void *target_arg)
{
  struct work_s **pp;
  struct work_s *chosen = NULL;
  worker_t fn = NULL;
  FAR void *arg = NULL;

  AcquireSRWLockExclusive(&g_host_wq_lock);
  pp = &g_host_wq_head;
  while (*pp != NULL)
    {
      struct work_s *cur = *pp;
      if (cur->qid == LPWORK && (target_arg == NULL || cur->arg == target_arg))
        {
          *pp = cur->next;
          cur->next = NULL;
          cur->queued = false;
          cur->running++;
          chosen = cur;
          fn = cur->worker;
          arg = cur->arg;
          break;
        }
      pp = &cur->next;
    }
  ReleaseSRWLockExclusive(&g_host_wq_lock);

  if (chosen == NULL)
    {
      return false;
    }

  fn(arg);

  AcquireSRWLockExclusive(&g_host_wq_lock);
  chosen->running--;
  WakeAllConditionVariable(&g_host_wq_cv);
  ReleaseSRWLockExclusive(&g_host_wq_lock);
  return true;
}

uint32_t os_host_lpwork_pending_count(void *target_arg)
{
  struct work_s *cur;
  uint32_t count = 0u;

  AcquireSRWLockExclusive(&g_host_wq_lock);
  for (cur = g_host_wq_head; cur != NULL; cur = cur->next)
    {
      if (cur->qid == LPWORK && (target_arg == NULL || cur->arg == target_arg))
        {
          count++;
        }
    }
  ReleaseSRWLockExclusive(&g_host_wq_lock);
  return count;
}
