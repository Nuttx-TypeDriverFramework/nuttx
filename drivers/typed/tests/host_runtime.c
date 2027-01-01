#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include "host_runtime.h"

#include <drivers/typed/core/internal.h>
#include <drivers/typed/core/thread_internal.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <limits.h>
#include <nuttx/fs/fs.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/sched.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/wdog.h>
#include <stdalign.h>
#include <stdlib.h>
#include <string.h>

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

_Static_assert(sizeof(spinlock_t) >= sizeof(SRWLOCK) &&
               alignof(spinlock_t) >= alignof(SRWLOCK),
               "spinlock_t must fit Win32 SRWLOCK");
_Static_assert(sizeof(sem_t) >= sizeof(HANDLE),
               "sem_t must fit Win32 HANDLE");
_Static_assert(sizeof(mutex_t) >= sizeof(HANDLE) + 2u * sizeof(uintptr_t),
               "mutex_t must fit Win32 HANDLE, lock state, and owner TID");
_Static_assert(sizeof(((os_typed_thread *)0)->opaque) >= sizeof(HANDLE),
               "os_typed_thread.opaque must fit Win32 HANDLE");

_Thread_local bool g_host_in_isr = false;

static _Thread_local int      g_tls_sem_init_err;
static _Thread_local uint32_t g_tls_sem_init_count;
static _Thread_local uint32_t g_tls_sem_init_hits;
static _Thread_local int      g_tls_sem_wait_err;
static _Thread_local uint32_t g_tls_sem_wait_count;
static _Thread_local uint32_t g_tls_sem_wait_hits;
static _Thread_local int      g_tls_mutex_lock_err;
static _Thread_local uint32_t g_tls_mutex_lock_count;
static _Thread_local uint32_t g_tls_mutex_lock_hits;
static _Thread_local int      g_tls_wd_start_err;
static _Thread_local uint32_t g_tls_wd_start_count;
static _Thread_local uint32_t g_tls_wd_start_hits;
static _Thread_local uint32_t g_tls_zalloc_skip;
static _Thread_local uint32_t g_tls_zalloc_fail_count;
static _Thread_local uint32_t g_tls_zalloc_hits;
static host_sem_post_after_hook_fn g_host_sem_post_after_hook;

void host_fault_inject_reset(void)
{
  g_tls_sem_init_err = 0;
  g_tls_sem_init_count = 0u;
  g_tls_sem_init_hits = 0u;
  g_tls_sem_wait_err = 0;
  g_tls_sem_wait_count = 0u;
  g_tls_sem_wait_hits = 0u;
  g_tls_mutex_lock_err = 0;
  g_tls_mutex_lock_count = 0u;
  g_tls_mutex_lock_hits = 0u;
  g_tls_wd_start_err = 0;
  g_tls_wd_start_count = 0u;
  g_tls_wd_start_hits = 0u;
  g_tls_zalloc_skip = 0u;
  g_tls_zalloc_fail_count = 0u;
  g_tls_zalloc_hits = 0u;
  __atomic_store_n(&g_host_sem_post_after_hook, NULL, __ATOMIC_RELEASE);
}

void host_fault_inject_sem_init_err(int err, uint32_t count)
{
  g_tls_sem_init_err = err;
  g_tls_sem_init_count = count;
}

void host_fault_inject_sem_wait_err(int err, uint32_t count)
{
  g_tls_sem_wait_err = err;
  g_tls_sem_wait_count = count;
}

void host_fault_inject_mutex_lock_err(int err, uint32_t count)
{
  g_tls_mutex_lock_err = err;
  g_tls_mutex_lock_count = count;
}

void host_fault_inject_wd_start_err(int err, uint32_t count)
{
  g_tls_wd_start_err = err;
  g_tls_wd_start_count = count;
}

void host_fault_inject_zalloc_fail(uint32_t skip, uint32_t count)
{
  g_tls_zalloc_skip = skip;
  g_tls_zalloc_fail_count = count;
  g_tls_zalloc_hits = 0u;
}

void host_fault_inject_set_sem_post_after_hook(host_sem_post_after_hook_fn fn)
{
  __atomic_store_n(&g_host_sem_post_after_hook, fn, __ATOMIC_RELEASE);
}

uint32_t host_fault_inject_sem_init_hits(void)
{
  return g_tls_sem_init_hits;
}

uint32_t host_fault_inject_sem_wait_hits(void)
{
  return g_tls_sem_wait_hits;
}

uint32_t host_fault_inject_mutex_lock_hits(void)
{
  return g_tls_mutex_lock_hits;
}

uint32_t host_fault_inject_wd_start_hits(void)
{
  return g_tls_wd_start_hits;
}

uint32_t host_fault_inject_zalloc_hits(void)
{
  return g_tls_zalloc_hits;
}

void *os_typed_malloc(size_t size)
{
  return malloc(size);
}

void *os_typed_zalloc(size_t size)
{
  if (g_tls_zalloc_fail_count > 0u)
    {
      if (g_tls_zalloc_skip > 0u)
        {
          g_tls_zalloc_skip--;
        }
      else
        {
          g_tls_zalloc_fail_count--;
          g_tls_zalloc_hits++;
          return NULL;
        }
    }
  return calloc(1u, size);
}

void os_typed_free(void *ptr)
{
  free(ptr);
}

static bool host_fault_consume_sem_init(int *out_err)
{
  if (g_tls_sem_init_count > 0u)
    {
      g_tls_sem_init_count--;
      g_tls_sem_init_hits++;
      *out_err = g_tls_sem_init_err;
      return true;
    }

  return false;
}

static bool host_fault_consume_sem_wait(int *out_err)
{
  if (g_tls_sem_wait_count > 0u)
    {
      g_tls_sem_wait_count--;
      g_tls_sem_wait_hits++;
      *out_err = g_tls_sem_wait_err;
      return true;
    }

  return false;
}

static bool host_fault_consume_mutex_lock(int *out_err)
{
  if (g_tls_mutex_lock_count > 0u)
    {
      g_tls_mutex_lock_count--;
      g_tls_mutex_lock_hits++;
      *out_err = g_tls_mutex_lock_err;
      return true;
    }

  return false;
}

static bool host_fault_consume_wd_start(int *out_err)
{
  if (g_tls_wd_start_count > 0u)
    {
      g_tls_wd_start_count--;
      g_tls_wd_start_hits++;
      *out_err = g_tls_wd_start_err;
      return true;
    }

  return false;
}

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

static INIT_ONCE g_host_csection_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_host_csection_cs;

static BOOL CALLBACK host_csection_init_cb(PINIT_ONCE once,
                                           PVOID param,
                                           PVOID *context)
{
  (void)once;
  (void)param;
  (void)context;
  InitializeCriticalSection(&g_host_csection_cs);
  return TRUE;
}

irqstate_t enter_critical_section(void)
{
  (void)InitOnceExecuteOnce(&g_host_csection_once, host_csection_init_cb,
                            NULL, NULL);
  EnterCriticalSection(&g_host_csection_cs);
  return 0u;
}

void leave_critical_section(irqstate_t flags)
{
  (void)flags;
  (void)InitOnceExecuteOnce(&g_host_csection_once, host_csection_init_cb,
                            NULL, NULL);
  LeaveCriticalSection(&g_host_csection_cs);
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
  int inj_err = 0;
  (void)pshared;

  if (sem == NULL || value < 0)
    {
      return -EINVAL;
    }

  if (host_fault_consume_sem_init(&inj_err))
    {
      sem->opaque[0] = 0u;
      sem->opaque[1] = 0u;
      return inj_err;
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
  int rc;

  if (sem == NULL || sem->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  h = (HANDLE)sem->opaque[0];
  rc = ReleaseSemaphore(h, 1, NULL) ? 0 : -EINVAL;
  if (rc == 0)
    {
      host_sem_post_after_hook_fn hook =
        __atomic_load_n(&g_host_sem_post_after_hook, __ATOMIC_ACQUIRE);
      if (hook != NULL)
        {
          hook(sem);
        }
    }
  return rc;
}

int nxsem_set_protocol(sem_t *sem, int protocol)
{
  (void)sem;
  (void)protocol;
  return 0;
}

int nxsem_wait_uninterruptible(sem_t *sem)
{
  int inj_err = 0;

  if (sem == NULL || sem->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  if (host_fault_consume_sem_wait(&inj_err))
    {
      return inj_err;
    }

  return nxsem_wait(sem);
}

int nxsem_timedwait_uninterruptible(sem_t *sem, const struct timespec *abstime)
{
  HANDLE h;
  DWORD timeout_ms;
  DWORD rc;
  int inj_err = 0;

  if (sem == NULL || sem->opaque[0] == 0u || abstime == NULL ||
      abstime->tv_sec < 0 || abstime->tv_nsec < 0 ||
      abstime->tv_nsec >= 1000000000L)
    {
      return -EINVAL;
    }

  if (host_fault_consume_sem_wait(&inj_err))
    {
      return inj_err;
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

static SRWLOCK g_host_mutex_init_lock = SRWLOCK_INIT;

static HANDLE host_mutex_ensure_handle(mutex_t *mutex)
{
  uintptr_t raw;

  if (mutex == NULL)
    {
      return NULL;
    }

  raw = __atomic_load_n(&mutex->opaque[0], __ATOMIC_ACQUIRE);
  if (raw == 0u)
    {
      return NULL;
    }
  if (raw != UINTPTR_MAX)
    {
      return (HANDLE)raw;
    }

  AcquireSRWLockExclusive(&g_host_mutex_init_lock);
  raw = __atomic_load_n(&mutex->opaque[0], __ATOMIC_ACQUIRE);
  if (raw == UINTPTR_MAX)
    {
      HANDLE h = CreateSemaphoreW(NULL, 1, 1, NULL);
      if (h != NULL)
        {
          raw = (uintptr_t)h;
          __atomic_store_n(&mutex->opaque[2], 0u, __ATOMIC_RELAXED);
          __atomic_store_n(&mutex->opaque[1], 0u, __ATOMIC_RELAXED);
          __atomic_store_n(&mutex->opaque[0], raw, __ATOMIC_RELEASE);
        }
      else
        {
          raw = 0u;
        }
    }
  ReleaseSRWLockExclusive(&g_host_mutex_init_lock);
  return (HANDLE)raw;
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

  __atomic_store_n(&mutex->opaque[2], 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&mutex->opaque[1], 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&mutex->opaque[0], (uintptr_t)h, __ATOMIC_RELEASE);
  return 0;
}

int nxmutex_destroy(mutex_t *mutex)
{
  uintptr_t raw;

  if (mutex == NULL)
    {
      return -EINVAL;
    }

  raw = __atomic_load_n(&mutex->opaque[0], __ATOMIC_ACQUIRE);
  if (raw != 0u && raw != UINTPTR_MAX)
    {
      CloseHandle((HANDLE)raw);
    }

  __atomic_store_n(&mutex->opaque[0], 0u, __ATOMIC_RELEASE);
  __atomic_store_n(&mutex->opaque[2], 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&mutex->opaque[1], 0u, __ATOMIC_RELEASE);
  return 0;
}

int nxmutex_lock(mutex_t *mutex)
{
  HANDLE h;
  int inj_err = 0;

  h = host_mutex_ensure_handle(mutex);
  if (h == NULL)
    {
      return -EINVAL;
    }

  if (host_fault_consume_mutex_lock(&inj_err))
    {
      return inj_err;
    }

  if (WaitForSingleObject(h, INFINITE) != WAIT_OBJECT_0)
    {
      return -EINVAL;
    }

  __atomic_store_n(&mutex->opaque[2], (uintptr_t)GetCurrentThreadId(),
                   __ATOMIC_RELAXED);
  __atomic_store_n(&mutex->opaque[1], 1u, __ATOMIC_RELEASE);
  return 0;
}

int nxmutex_ticklock(mutex_t *mutex, uint32_t delay)
{
  HANDLE h;
  DWORD timeout_ms;
  DWORD rc;
  int inj_err = 0;

  h = host_mutex_ensure_handle(mutex);
  if (h == NULL)
    {
      return -EINVAL;
    }

  if (host_fault_consume_mutex_lock(&inj_err))
    {
      return inj_err;
    }

  timeout_ms = (delay == UINT32_MAX) ? (UINT32_MAX - 1u) : (DWORD)delay;
  rc = WaitForSingleObject(h, timeout_ms);
  if (rc == WAIT_OBJECT_0)
    {
      __atomic_store_n(&mutex->opaque[2], (uintptr_t)GetCurrentThreadId(),
                       __ATOMIC_RELAXED);
      __atomic_store_n(&mutex->opaque[1], 1u, __ATOMIC_RELEASE);
      return 0;
    }

  return rc == WAIT_TIMEOUT ? -ETIMEDOUT : -EINVAL;
}

int nxmutex_trylock(mutex_t *mutex)
{
  HANDLE h;
  DWORD rc;

  h = host_mutex_ensure_handle(mutex);
  if (h == NULL)
    {
      return -EINVAL;
    }

  rc = WaitForSingleObject(h, 0u);
  if (rc == WAIT_OBJECT_0)
    {
      __atomic_store_n(&mutex->opaque[2], (uintptr_t)GetCurrentThreadId(),
                       __ATOMIC_RELAXED);
      __atomic_store_n(&mutex->opaque[1], 1u, __ATOMIC_RELEASE);
      return 0;
    }

  return rc == WAIT_TIMEOUT ? -EAGAIN : -EINVAL;
}

int nxmutex_unlock(mutex_t *mutex)
{
  HANDLE h;

  h = host_mutex_ensure_handle(mutex);
  if (h == NULL)
    {
      return -EINVAL;
    }

  __atomic_store_n(&mutex->opaque[2], 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&mutex->opaque[1], 0u, __ATOMIC_RELEASE);
  return ReleaseSemaphore(h, 1, NULL) ? 0 : -EINVAL;
}

bool nxmutex_is_locked(mutex_t *mutex)
{
  uintptr_t raw;

  if (mutex == NULL)
    {
      return false;
    }

  raw = __atomic_load_n(&mutex->opaque[0], __ATOMIC_ACQUIRE);
  if (raw == 0u || raw == UINTPTR_MAX)
    {
      return false;
    }

  return __atomic_load_n(&mutex->opaque[1], __ATOMIC_ACQUIRE) != 0u;
}

bool nxmutex_is_hold(mutex_t *mutex)
{
  uintptr_t raw;

  if (mutex == NULL)
    {
      return false;
    }

  raw = __atomic_load_n(&mutex->opaque[0], __ATOMIC_ACQUIRE);
  if (raw == 0u || raw == UINTPTR_MAX)
    {
      return false;
    }

  if (__atomic_load_n(&mutex->opaque[1], __ATOMIC_ACQUIRE) == 0u)
    {
      return false;
    }

  return __atomic_load_n(&mutex->opaque[2], __ATOMIC_RELAXED) ==
         (uintptr_t)GetCurrentThreadId();
}

typedef struct host_thread_state
{
  HANDLE                handle;
  sem_t                 exit_sem;
  os_typed_thread_task *task;
  uint8_t               exited;
} host_thread_state;

_Static_assert(sizeof(host_thread_state) <=
                 sizeof(((os_typed_thread *)0)->opaque) &&
               alignof(host_thread_state) <= alignof(uint64_t),
               "os_typed_thread.opaque must fit host_thread_state");

static DWORD WINAPI host_thread_trampoline(LPVOID param)
{
  host_thread_state *st = (host_thread_state *)param;

  if (st != NULL)
    {
      os_typed_thread_task *task = st->task;
      if (task != NULL && task->run != NULL)
        {
          task->run(task);
        }
      (void)sched_lock();
      (void)nxsem_post(&st->exit_sem);
      __atomic_store_n(&st->exited, 1u, __ATOMIC_RELEASE);
      (void)sched_unlock();
    }
  return 0u;
}

#define HOST_THREAD_SPAWN_TRACK_SLOTS 16u

typedef struct host_thread_spawn_entry
{
  char     name[32];
  uint32_t count;
} host_thread_spawn_entry;

static SRWLOCK g_host_spawn_lock = SRWLOCK_INIT;
static host_thread_spawn_entry g_host_spawn_entries[HOST_THREAD_SPAWN_TRACK_SLOTS];
static uint32_t g_host_spawn_total;

static void host_thread_record_spawn(const char *name)
{
  uint32_t i;

  AcquireSRWLockExclusive(&g_host_spawn_lock);
  g_host_spawn_total++;
  if (name != NULL && name[0] != '\0')
    {
      for (i = 0u; i < HOST_THREAD_SPAWN_TRACK_SLOTS; i++)
        {
          if (g_host_spawn_entries[i].name[0] == '\0')
            {
              size_t len = strlen(name);
              if (len >= sizeof(g_host_spawn_entries[i].name))
                {
                  len = sizeof(g_host_spawn_entries[i].name) - 1u;
                }
              memcpy(g_host_spawn_entries[i].name, name, len);
              g_host_spawn_entries[i].name[len] = '\0';
              g_host_spawn_entries[i].count = 1u;
              break;
            }
          if (strcmp(g_host_spawn_entries[i].name, name) == 0)
            {
              g_host_spawn_entries[i].count++;
              break;
            }
        }
    }
  ReleaseSRWLockExclusive(&g_host_spawn_lock);
}

uint32_t host_thread_spawn_count(const char *name)
{
  uint32_t count = 0u;
  uint32_t i;

  AcquireSRWLockExclusive(&g_host_spawn_lock);
  if (name == NULL || name[0] == '\0')
    {
      count = g_host_spawn_total;
    }
  else
    {
      for (i = 0u; i < HOST_THREAD_SPAWN_TRACK_SLOTS; i++)
        {
          if (g_host_spawn_entries[i].name[0] != '\0' &&
              strcmp(g_host_spawn_entries[i].name, name) == 0)
            {
              count = g_host_spawn_entries[i].count;
              break;
            }
        }
    }
  ReleaseSRWLockExclusive(&g_host_spawn_lock);
  return count;
}

void host_thread_reset_spawn_count(void)
{
  AcquireSRWLockExclusive(&g_host_spawn_lock);
  memset(g_host_spawn_entries, 0, sizeof(g_host_spawn_entries));
  g_host_spawn_total = 0u;
  ReleaseSRWLockExclusive(&g_host_spawn_lock);
}

bool os_typed_thread_priority_valid(int priority)
{
  return priority >= 1 && priority <= 255;
}

bool os_typed_thread_spawn(os_typed_thread *th,
                           const char *name,
                           int priority,
                           uint32_t stack_bytes,
                           os_typed_thread_task *task)
{
  host_thread_state *st;
  HANDLE h;

  if (th == NULL || task == NULL || task->run == NULL ||
      !os_typed_thread_priority_valid(priority))
    {
      return false;
    }

  memset(th, 0, sizeof(*th));
  st = (host_thread_state *)(uintptr_t)th->opaque;
  if (nxsem_init(&st->exit_sem, 0, 0) < 0)
    {
      memset(th, 0, sizeof(*th));
      return false;
    }

  (void)nxsem_set_protocol(&st->exit_sem, SEM_PRIO_NONE);
  st->task = task;
  st->exited = 0u;
  h = CreateThread(NULL, (SIZE_T)stack_bytes, host_thread_trampoline,
                   st, CREATE_SUSPENDED, NULL);
  if (h == NULL)
    {
      (void)nxsem_destroy(&st->exit_sem);
      memset(th, 0, sizeof(*th));
      return false;
    }

  st->handle = h;
  th->active = true;
  if (ResumeThread(h) == (DWORD)-1)
    {
      CloseHandle(h);
      (void)nxsem_destroy(&st->exit_sem);
      memset(th, 0, sizeof(*th));
      return false;
    }

  host_thread_record_spawn(name);
  return true;
}

void os_typed_thread_join(os_typed_thread *th)
{
  host_thread_state *st;
  HANDLE h;

  if (th == NULL || !th->active)
    {
      return;
    }

  st = (host_thread_state *)(uintptr_t)th->opaque;
  while (nxsem_wait_uninterruptible(&st->exit_sem) != 0)
    {
      if (st->exit_sem.opaque[0] == 0u)
        {
          break;
        }
      SwitchToThread();
    }

  while (__atomic_load_n(&st->exited, __ATOMIC_ACQUIRE) == 0u)
    {
      YieldProcessor();
    }

  (void)nxsem_destroy(&st->exit_sem);
  h = st->handle;
  if (h != NULL)
    {
      (void)WaitForSingleObject(h, INFINITE);
      CloseHandle(h);
    }

  memset(th, 0, sizeof(*th));
}

uintptr_t os_typed_thread_self(void)
{
  return (uintptr_t)GetCurrentThreadId();
}

static SRWLOCK g_host_wdog_lock = SRWLOCK_INIT;
static struct wdog_s *g_host_wdog_head;
static uint64_t g_host_wdog_tick;

static void host_wdog_unlink_locked(struct wdog_s *wdog)
{
  struct wdog_s **pp = &g_host_wdog_head;

  while (*pp != NULL)
    {
      if (*pp == wdog)
        {
          *pp = wdog->next;
          break;
        }
      pp = &(*pp)->next;
    }
  wdog->next = NULL;
  wdog->active = false;
}

int wd_start(struct wdog_s *wdog, int32_t delay, wdentry_t wdentry,
             wdparm_t arg)
{
  irqstate_t flags;
  int inj_err = 0;

  if (wdog == NULL || wdentry == NULL || delay < 0)
    {
      return -EINVAL;
    }

  flags = enter_critical_section();
  if (host_fault_consume_wd_start(&inj_err))
    {
      leave_critical_section(flags);
      return inj_err;
    }

  AcquireSRWLockExclusive(&g_host_wdog_lock);
  host_wdog_unlink_locked(wdog);
  wdog->cb = wdentry;
  wdog->arg = arg;
  wdog->expire_tick = g_host_wdog_tick + (uint64_t)delay;
  wdog->active = true;
  wdog->next = g_host_wdog_head;
  g_host_wdog_head = wdog;
  ReleaseSRWLockExclusive(&g_host_wdog_lock);
  leave_critical_section(flags);
  return 0;
}

int wd_cancel(struct wdog_s *wdog)
{
  irqstate_t flags;

  if (wdog == NULL)
    {
      return -EINVAL;
    }

  flags = enter_critical_section();
  AcquireSRWLockExclusive(&g_host_wdog_lock);
  host_wdog_unlink_locked(wdog);
  ReleaseSRWLockExclusive(&g_host_wdog_lock);
  leave_critical_section(flags);
  return 0;
}

void host_wdog_advance_ticks(uint32_t ticks)
{
  irqstate_t flags;
  uint64_t now;

  flags = enter_critical_section();
  AcquireSRWLockExclusive(&g_host_wdog_lock);
  g_host_wdog_tick += (uint64_t)ticks;
  now = g_host_wdog_tick;
  for (;;)
    {
      struct wdog_s **pp = &g_host_wdog_head;
      wdentry_t cb = NULL;
      wdparm_t arg = 0u;

      while (*pp != NULL)
        {
          struct wdog_s *cur = *pp;
          if (cur->active && cur->expire_tick <= now)
            {
              *pp = cur->next;
              cur->next = NULL;
              cur->active = false;
              cb = cur->cb;
              arg = cur->arg;
              break;
            }
          pp = &cur->next;
        }
      if (cb == NULL)
        {
          break;
        }
      ReleaseSRWLockExclusive(&g_host_wdog_lock);
      {
        bool prev_isr = g_host_in_isr;
        g_host_in_isr = true;
        cb(arg);
        g_host_in_isr = prev_isr;
      }
      AcquireSRWLockExclusive(&g_host_wdog_lock);
    }
  ReleaseSRWLockExclusive(&g_host_wdog_lock);
  leave_critical_section(flags);
}

#define HOST_FS_MAX_BLK_SLOTS 16u

typedef struct host_blk_slot
{
  bool active;
  char path[128];
  struct inode node;
} host_blk_slot;

static SRWLOCK g_host_blk_lock = SRWLOCK_INIT;
static host_blk_slot g_host_blk_slots[HOST_FS_MAX_BLK_SLOTS];

static bool host_typed_namespace_blocks_path(const char *path)
{
  if (path == NULL)
    {
      return false;
    }

  while (*path == '/')
    {
      path++;
    }

  if (path[0] != 'd' || path[1] != 'e' || path[2] != 'v' || path[3] != '/')
    {
      return false;
    }

  path += 4;
  while (*path == '/')
    {
      path++;
    }

  if (path[0] != 't' || path[1] != 'y' || path[2] != 'p' ||
      path[3] != 'e' || path[4] != 'd')
    {
      return false;
    }

  return path[5] == '\0' || path[5] == '/';
}

int register_blockdriver(FAR const char *path,
                         FAR const struct block_operations *bops,
                         mode_t mode,
                         FAR void *priv)
{
  size_t len;
  const char *leaf;
  size_t leaf_len;
  uint32_t free_idx = HOST_FS_MAX_BLK_SLOTS;
  uint32_t i;

  if (path == NULL || path[0] != '/' || bops == NULL ||
      host_typed_namespace_blocks_path(path))
    {
      return -EINVAL;
    }

  len = strlen(path);
  if (len == 0u || len >= sizeof(g_host_blk_slots[0].path))
    {
      return -EINVAL;
    }

  leaf = strrchr(path, '/');
  leaf = leaf != NULL ? (leaf + 1) : path;
  leaf_len = strlen(leaf);
  if (leaf_len == 0u || leaf_len >= sizeof(g_host_blk_slots[0].node.i_name))
    {
      return -EINVAL;
    }

  AcquireSRWLockExclusive(&g_host_blk_lock);
  for (i = 0u; i < HOST_FS_MAX_BLK_SLOTS; i++)
    {
      if (g_host_blk_slots[i].active &&
          strcmp(g_host_blk_slots[i].path, path) == 0)
        {
          ReleaseSRWLockExclusive(&g_host_blk_lock);
          return -EEXIST;
        }
      if (!g_host_blk_slots[i].active && free_idx == HOST_FS_MAX_BLK_SLOTS)
        {
          free_idx = i;
        }
    }

  if (free_idx == HOST_FS_MAX_BLK_SLOTS)
    {
      ReleaseSRWLockExclusive(&g_host_blk_lock);
      return -ENOMEM;
    }

  memset(&g_host_blk_slots[free_idx], 0, sizeof(g_host_blk_slots[free_idx]));
  g_host_blk_slots[free_idx].active = true;
  memcpy(g_host_blk_slots[free_idx].path, path, len + 1u);
  g_host_blk_slots[free_idx].node.u.i_bops = bops;
  g_host_blk_slots[free_idx].node.i_mode = mode;
  g_host_blk_slots[free_idx].node.i_private = priv;
  memcpy(g_host_blk_slots[free_idx].node.i_name, leaf, leaf_len + 1u);

  ReleaseSRWLockExclusive(&g_host_blk_lock);
  return 0;
}

int unregister_blockdriver(FAR const char *path)
{
  uint32_t i;

  if (path == NULL || path[0] == '\0')
    {
      return -EINVAL;
    }

  AcquireSRWLockExclusive(&g_host_blk_lock);
  for (i = 0u; i < HOST_FS_MAX_BLK_SLOTS; i++)
    {
      if (g_host_blk_slots[i].active &&
          strcmp(g_host_blk_slots[i].path, path) == 0)
        {
          memset(&g_host_blk_slots[i], 0, sizeof(g_host_blk_slots[i]));
          ReleaseSRWLockExclusive(&g_host_blk_lock);
          return 0;
        }
    }

  ReleaseSRWLockExclusive(&g_host_blk_lock);
  return -ENOENT;
}

FAR struct inode *host_fs_find_blockdriver(FAR const char *path)
{
  FAR struct inode *found = NULL;
  uint32_t i;

  if (path == NULL)
    {
      return NULL;
    }

  AcquireSRWLockExclusive(&g_host_blk_lock);
  for (i = 0u; i < HOST_FS_MAX_BLK_SLOTS; i++)
    {
      if (g_host_blk_slots[i].active &&
          strcmp(g_host_blk_slots[i].path, path) == 0)
        {
          found = &g_host_blk_slots[i].node;
          break;
        }
    }
  ReleaseSRWLockExclusive(&g_host_blk_lock);
  return found;
}

uint32_t host_fs_blockdriver_count(void)
{
  uint32_t count = 0u;
  uint32_t i;

  AcquireSRWLockExclusive(&g_host_blk_lock);
  for (i = 0u; i < HOST_FS_MAX_BLK_SLOTS; i++)
    {
      if (g_host_blk_slots[i].active)
        {
          count++;
        }
    }
  ReleaseSRWLockExclusive(&g_host_blk_lock);
  return count;
}

void host_fs_reset_blockdrivers(void)
{
  AcquireSRWLockExclusive(&g_host_blk_lock);
  memset(g_host_blk_slots, 0, sizeof(g_host_blk_slots));
  ReleaseSRWLockExclusive(&g_host_blk_lock);
}

static host_clock_settime_hook_fn g_host_clock_settime_hook;
static host_fs_mount_hook_fn g_host_fs_mount_hook;
static host_fs_umount2_hook_fn g_host_fs_umount2_hook;

void host_set_clock_settime_hook(host_clock_settime_hook_fn fn)
{
  __atomic_store_n(&g_host_clock_settime_hook, fn, __ATOMIC_RELEASE);
}

int clock_settime(clockid_t clockid, const struct timespec *tp)
{
  host_clock_settime_hook_fn hook;

  if (clockid != CLOCK_REALTIME || tp == NULL ||
      tp->tv_sec < 0 || tp->tv_nsec < 0 || tp->tv_nsec >= 1000000000L)
    {
      return -1;
    }

  hook = __atomic_load_n(&g_host_clock_settime_hook, __ATOMIC_ACQUIRE);
  return hook != NULL ? hook((int64_t)tp->tv_sec, (uint32_t)tp->tv_nsec) : 0;
}

void host_fs_set_mount_hooks(host_fs_mount_hook_fn mount_fn,
                             host_fs_umount2_hook_fn umount2_fn)
{
  __atomic_store_n(&g_host_fs_mount_hook, mount_fn, __ATOMIC_RELEASE);
  __atomic_store_n(&g_host_fs_umount2_hook, umount2_fn, __ATOMIC_RELEASE);
}

int nx_mount(FAR const char *source, FAR const char *target,
             FAR const char *filesystemtype, unsigned long mountflags,
             FAR const void *data)
{
  host_fs_mount_hook_fn hook =
    __atomic_load_n(&g_host_fs_mount_hook, __ATOMIC_ACQUIRE);

  if (hook != NULL)
    {
      return hook(source, target, filesystemtype, mountflags, data);
    }

  return -ENOSYS;
}

int nx_umount2(FAR const char *target, unsigned int flags)
{
  host_fs_umount2_hook_fn hook =
    __atomic_load_n(&g_host_fs_umount2_hook, __ATOMIC_ACQUIRE);

  if (hook != NULL)
    {
      return hook(target, flags);
    }

  return -ENOSYS;
}
