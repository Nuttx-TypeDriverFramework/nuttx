#include <drivers/typed/core/internal.h>

#include <errno.h>
#include <time.h>

#ifdef __NuttX__
#  include <nuttx/clock.h>
#  include <nuttx/sched.h>
#endif

#ifndef CLOCK_MONOTONIC
#  define CLOCK_MONOTONIC 1
#endif

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

#ifdef __NuttX__
uint64_t os_typed_now_ns(void)
{
  struct timespec ts = { 0, 0 };

  clock_systime_timespec(&ts);
  if (ts.tv_sec < 0 || ts.tv_nsec < 0)
    {
      return 0u;
    }

  return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

void os_typed_sleep_us(uint32_t us)
{
  if (us == 0u || up_interrupt_context())
    {
      return;
    }

  nxsched_usleep((useconds_t)us);
}
#endif

os_result os_typed_sem_wait_deadline(sem_t *sem,
                                     os_deadline deadline,
                                     uint8_t domain)
{
  int rc;

  if (sem == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == 0u)
    {
      rc = nxsem_trywait(sem);
      if (rc == 0)
        {
          return OS_RESULT_OK;
        }

      return os_typed_res(rc == -EAGAIN ? OS_TIMEOUT : OS_IO_ERROR,
                          domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      rc = nxsem_wait_uninterruptible(sem);
      return rc == 0 ? OS_RESULT_OK :
             os_typed_res(OS_IO_ERROR, domain, 0u, 0u);
    }

  {
    struct timespec abstime;
    uint64_t sec = deadline.monotonic_ns / UINT64_C(1000000000);
    uint64_t nsec = deadline.monotonic_ns % UINT64_C(1000000000);

    if (nxsem_trywait(sem) == 0)
      {
        return OS_RESULT_OK;
      }

    if (os_typed_now_ns() >= deadline.monotonic_ns)
      {
        return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
      }

    abstime.tv_sec = (time_t)sec;
    abstime.tv_nsec = (long)nsec;
    rc = nxsem_clockwait_uninterruptible(sem, CLOCK_MONOTONIC, &abstime);
    if (rc == 0)
      {
        return OS_RESULT_OK;
      }

    return os_typed_res(rc == -ETIMEDOUT ? OS_TIMEOUT : OS_IO_ERROR,
                        domain, 0u, 0u);
  }
}

void os_typed_sem_drain(sem_t *sem)
{
  if (sem == NULL)
    {
      return;
    }

  while (nxsem_trywait(sem) == 0)
    {
    }
}
