#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include "drivers/typed/tests/host_runtime.h"

#include <errno.h>
#include <limits.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <stdalign.h>

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

_Static_assert(sizeof(spinlock_t) >= sizeof(SRWLOCK) &&
               alignof(spinlock_t) >= alignof(SRWLOCK),
               "spinlock_t must fit Win32 SRWLOCK");
_Static_assert(sizeof(sem_t) >= sizeof(HANDLE),
               "sem_t must fit Win32 HANDLE");
_Static_assert(sizeof(mutex_t) >= sizeof(HANDLE) + sizeof(uintptr_t),
               "mutex_t must fit Win32 HANDLE and lock state");

bool g_host_in_isr = false;

bool up_interrupt_context(void)
{
  return g_host_in_isr;
}

irqstate_t up_irq_save(void)
{
  return 0u;
}

void up_irq_restore(irqstate_t flags)
{
  (void)flags;
}

void spin_lock_init(volatile spinlock_t *lock)
{
  if (lock != NULL)
    {
      InitializeSRWLock((PSRWLOCK)(uintptr_t)(volatile void *)&lock->opaque);
    }
}

irqstate_t spin_lock_irqsave(volatile spinlock_t *lock)
{
  if (lock != NULL)
    {
      AcquireSRWLockExclusive(
        (PSRWLOCK)(uintptr_t)(volatile void *)&lock->opaque);
    }

  return up_irq_save();
}

void spin_unlock_irqrestore(volatile spinlock_t *lock, irqstate_t flags)
{
  if (lock != NULL)
    {
      ReleaseSRWLockExclusive(
        (PSRWLOCK)(uintptr_t)(volatile void *)&lock->opaque);
    }

  up_irq_restore(flags);
}

uint64_t host_qpc_now_ns(void)
{
  LARGE_INTEGER freq;
  LARGE_INTEGER counter;
  uint64_t f;
  uint64_t c;
  uint64_t sec;
  uint64_t rem;

  if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0 ||
      !QueryPerformanceCounter(&counter) || counter.QuadPart < 0)
    {
      return 0u;
    }

  f = (uint64_t)freq.QuadPart;
  c = (uint64_t)counter.QuadPart;
  sec = c / f;
  rem = c % f;
  return sec * UINT64_C(1000000000) + (rem * UINT64_C(1000000000)) / f;
}

_Static_assert((uint64_t)INFINITE == (uint64_t)UINT32_MAX,
               "Win32 INFINITE must equal UINT32_MAX");

uint32_t host_abstime_to_timeout_ms_at(const struct timespec *abstime,
                                       uint64_t now_ns)
{
  const uint64_t max_timeout_ms = (uint64_t)UINT32_MAX - UINT64_C(1);
  const uint64_t max_diff_sec = max_timeout_ms / UINT64_C(1000);
  uint64_t target_sec;
  uint32_t target_nsec;
  uint64_t now_sec;
  uint32_t now_nsec;
  uint64_t diff_sec;
  uint32_t diff_nsec;
  uint64_t diff_ms;

  if (abstime == NULL || abstime->tv_sec < 0 || abstime->tv_nsec < 0 ||
      abstime->tv_nsec >= 1000000000L)
    {
      return 0u;
    }

  target_sec = (uint64_t)abstime->tv_sec;
  target_nsec = (uint32_t)abstime->tv_nsec;
  now_sec = now_ns / UINT64_C(1000000000);
  now_nsec = (uint32_t)(now_ns % UINT64_C(1000000000));

  if (target_sec < now_sec ||
      (target_sec == now_sec && target_nsec <= now_nsec))
    {
      return 0u;
    }

  diff_sec = target_sec - now_sec;
  if (target_nsec >= now_nsec)
    {
      diff_nsec = target_nsec - now_nsec;
    }
  else
    {
      diff_sec -= UINT64_C(1);
      diff_nsec = (uint32_t)(UINT32_C(1000000000) + target_nsec - now_nsec);
    }

  if (diff_sec > max_diff_sec)
    {
      return (uint32_t)max_timeout_ms;
    }

  diff_ms = diff_sec * UINT64_C(1000) +
            ((uint64_t)diff_nsec + UINT64_C(999999)) / UINT64_C(1000000);
  if (diff_ms > max_timeout_ms)
    {
      return (uint32_t)max_timeout_ms;
    }

  return (uint32_t)diff_ms;
}

static DWORD abstime_to_timeout_ms(const struct timespec *abstime)
{
  return (DWORD)host_abstime_to_timeout_ms_at(abstime, host_qpc_now_ns());
}

int nxsem_init(sem_t *sem, int pshared, int32_t value)
{
  HANDLE h;
  (void)pshared;

  if (sem == NULL || value < 0)
    {
      return -EINVAL;
    }

  h = CreateSemaphoreW(NULL, (LONG)value, LONG_MAX, NULL);
  if (h == NULL)
    {
      return -EINVAL;
    }

  sem->opaque[0] = (uintptr_t)h;
  sem->opaque[1] = 0u;
  return 0;
}

int nxsem_destroy(sem_t *sem)
{
  HANDLE h;

  if (sem == NULL)
    {
      return -EINVAL;
    }

  h = (HANDLE)sem->opaque[0];
  if (h != NULL)
    {
      CloseHandle(h);
    }

  sem->opaque[0] = 0u;
  sem->opaque[1] = 0u;
  return 0;
}

int nxsem_wait(sem_t *sem)
{
  HANDLE h;

  if (sem == NULL || sem->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)sem->opaque[0];
  return WaitForSingleObject(h, INFINITE) == WAIT_OBJECT_0 ? 0 : -EINVAL;
}

int nxsem_trywait(sem_t *sem)
{
  HANDLE h;
  DWORD rc;

  if (sem == NULL || sem->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)sem->opaque[0];
  rc = WaitForSingleObject(h, 0u);
  if (rc == WAIT_OBJECT_0)
    {
      return 0;
    }

  return rc == WAIT_TIMEOUT ? -EAGAIN : -EINVAL;
}

int nxsem_post(sem_t *sem)
{
  HANDLE h;

  if (sem == NULL || sem->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)sem->opaque[0];
  return ReleaseSemaphore(h, 1, NULL) ? 0 : -EINVAL;
}

int nxsem_set_protocol(sem_t *sem, int protocol)
{
  (void)sem;
  (void)protocol;
  return 0;
}

int nxsem_wait_uninterruptible(sem_t *sem)
{
  return nxsem_wait(sem);
}

int nxsem_timedwait_uninterruptible(sem_t *sem, const struct timespec *abstime)
{
  HANDLE h;
  DWORD timeout_ms;
  DWORD rc;

  if (sem == NULL || sem->opaque[0] == 0u || abstime == NULL ||
      abstime->tv_sec < 0 || abstime->tv_nsec < 0 ||
      abstime->tv_nsec >= 1000000000L)
    {
      return -EINVAL;
    }

  h = (HANDLE)sem->opaque[0];
  timeout_ms = abstime_to_timeout_ms(abstime);
  rc = WaitForSingleObject(h, timeout_ms);
  if (rc == WAIT_OBJECT_0)
    {
      return 0;
    }

  return rc == WAIT_TIMEOUT ? -ETIMEDOUT : -EINVAL;
}

int nxsem_clockwait_uninterruptible(sem_t *sem, int clockid,
                                    const struct timespec *abstime)
{
  (void)clockid;
  return nxsem_timedwait_uninterruptible(sem, abstime);
}

int nxmutex_init(mutex_t *mutex)
{
  HANDLE h;

  if (mutex == NULL)
    {
      return -EINVAL;
    }

  h = CreateSemaphoreW(NULL, 1, 1, NULL);
  if (h == NULL)
    {
      return -EINVAL;
    }

  mutex->opaque[0] = (uintptr_t)h;
  mutex->opaque[1] = 0u;
  return 0;
}

int nxmutex_destroy(mutex_t *mutex)
{
  HANDLE h;

  if (mutex == NULL)
    {
      return -EINVAL;
    }

  h = (HANDLE)mutex->opaque[0];
  if (h != NULL)
    {
      CloseHandle(h);
    }

  mutex->opaque[0] = 0u;
  mutex->opaque[1] = 0u;
  return 0;
}

int nxmutex_lock(mutex_t *mutex)
{
  HANDLE h;

  if (mutex == NULL || mutex->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)mutex->opaque[0];
  if (WaitForSingleObject(h, INFINITE) != WAIT_OBJECT_0)
    {
      return -EINVAL;
    }

  InterlockedExchange((volatile LONG *)&mutex->opaque[1], 1);
  return 0;
}

int nxmutex_trylock(mutex_t *mutex)
{
  HANDLE h;
  DWORD rc;

  if (mutex == NULL || mutex->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)mutex->opaque[0];
  rc = WaitForSingleObject(h, 0u);
  if (rc == WAIT_OBJECT_0)
    {
      InterlockedExchange((volatile LONG *)&mutex->opaque[1], 1);
      return 0;
    }

  return rc == WAIT_TIMEOUT ? -EAGAIN : -EINVAL;
}

int nxmutex_unlock(mutex_t *mutex)
{
  HANDLE h;

  if (mutex == NULL || mutex->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)mutex->opaque[0];
  InterlockedExchange((volatile LONG *)&mutex->opaque[1], 0);
  return ReleaseSemaphore(h, 1, NULL) ? 0 : -EINVAL;
}

bool nxmutex_is_locked(mutex_t *mutex)
{
  if (mutex == NULL || mutex->opaque[0] == 0u)
    {
      return false;
    }

  return InterlockedCompareExchange((volatile LONG *)&mutex->opaque[1], 0, 0) != 0;
}
