#include "tests/typed/core_uart/host_compat.h"

#include <errno.h>
#include <limits.h>
#include <malloc.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>
#include <nuttx/cache.h>
#include <nuttx/kmalloc.h>
#include <nuttx/kthread.h>
#include <nuttx/mm/mm.h>
#include <nuttx/sched.h>
#include <nuttx/semaphore.h>

#ifndef ECANCELED
#define ECANCELED 125
#endif

#define N1_THREADS 2

struct host_thread
{
  struct tcb_s tcb;
  struct task_group_s group;
  HANDLE cancel;
  HANDLE handle;
  int (*entry)(int argc, char *argv[]);
  pid_t pid;
  DWORD observed_tid;
  size_t requested_bytes;
  uintptr_t stack_low;
  uintptr_t stack_high;
  uintptr_t stack_local;
  bool live;
};

static struct host_thread g_threads[N1_THREADS];
static SRWLOCK g_thread_lock = SRWLOCK_INIT;
static _Thread_local pid_t g_current_pid = 1;
static _Thread_local HANDLE g_cancel_event;
static volatile LONG64 g_allocated_bytes;

struct host_allocation
{
  size_t bytes;
  size_t reserved;
};

static struct host_thread *find_thread(pid_t pid)
{
  unsigned i;
  for (i = 0; i < N1_THREADS; i++)
    {
      if (g_threads[i].live && g_threads[i].pid == pid)
        {
          return &g_threads[i];
        }
    }

  return NULL;
}

int clock_gettime(int clock_id, struct timespec *value)
{
  LARGE_INTEGER tick;
  LARGE_INTEGER rate;
  uint64_t ns;
  if (clock_id != CLOCK_MONOTONIC || value == NULL ||
      !QueryPerformanceCounter(&tick) || !QueryPerformanceFrequency(&rate) ||
      rate.QuadPart <= 0)
    {
      return -1;
    }

  ns = (uint64_t)(tick.QuadPart / rate.QuadPart) * UINT64_C(1000000000) +
       (uint64_t)(tick.QuadPart % rate.QuadPart) * UINT64_C(1000000000) /
       (uint64_t)rate.QuadPart;
  value->tv_sec = (time_t)(ns / UINT64_C(1000000000));
  value->tv_nsec = (long)(ns % UINT64_C(1000000000));
  return 0;
}

int nxsem_init(sem_t *sem, int pshared, unsigned int value)
{
  if (sem == NULL || pshared != 0 || value > LONG_MAX)
    {
      return -EINVAL;
    }

  sem->handle = CreateSemaphoreW(NULL, (LONG)value, LONG_MAX, NULL);
  return sem->handle == NULL ? -ENOMEM : 0;
}

static HANDLE sem_handle(sem_t *sem)
{
  HANDLE handle = InterlockedCompareExchangePointer(
      (PVOID volatile *)&sem->handle, NULL, NULL);
  if (handle == NULL)
    {
      HANDLE created = CreateSemaphoreW(NULL, 0, LONG_MAX, NULL);
      if (created == NULL)
        {
          return NULL;
        }

      handle = InterlockedCompareExchangePointer(
          (PVOID volatile *)&sem->handle, created, NULL);
      if (handle == NULL)
        {
          handle = created;
        }
      else
        {
          CloseHandle(created);
        }
    }

  return handle;
}

int nxsem_destroy(sem_t *sem)
{
  if (sem == NULL || sem->handle == NULL)
    {
      return -EINVAL;
    }

  return CloseHandle(sem->handle) ? (sem->handle = NULL, 0) : -EIO;
}

int nxsem_post(sem_t *sem)
{
  HANDLE handle = sem == NULL ? NULL : sem_handle(sem);
  return handle != NULL && ReleaseSemaphore(handle, 1, NULL) ? 0 : -EIO;
}

static int wait_sem(sem_t *sem, DWORD timeout)
{
  HANDLE handles[2];
  DWORD count = g_cancel_event == NULL ? 1 : 2;
  DWORD status;
  if (sem == NULL || sem_handle(sem) == NULL)
    {
      return -EINVAL;
    }

  handles[0] = sem->handle;
  handles[1] = g_cancel_event;
  status = WaitForMultipleObjects(count, handles, FALSE, timeout);
  if (status == WAIT_OBJECT_0)
    {
      return 0;
    }

  if (count == 2 && status == WAIT_OBJECT_0 + 1)
    {
      return -ECANCELED;
    }

  return status == WAIT_TIMEOUT ? -ETIMEDOUT : -EIO;
}

int nxsem_wait_uninterruptible(sem_t *sem)
{
  return wait_sem(sem, INFINITE);
}

int nxsem_trywait(sem_t *sem)
{
  int r = wait_sem(sem, 0);
  return r == -ETIMEDOUT ? -EAGAIN : r;
}

int nxsem_clockwait_uninterruptible(sem_t *sem, int clock_id,
                                    const struct timespec *abstime)
{
  struct timespec now;
  uint64_t target;
  uint64_t current;
  uint64_t delta;
  DWORD milliseconds;
  if (clock_id != CLOCK_MONOTONIC || abstime == NULL ||
      abstime->tv_sec < 0 || abstime->tv_nsec < 0 ||
      abstime->tv_nsec >= 1000000000 ||
      clock_gettime(clock_id, &now) < 0)
    {
      return -EINVAL;
    }

  target = (uint64_t)abstime->tv_sec * UINT64_C(1000000000) +
           (uint64_t)abstime->tv_nsec;
  current = (uint64_t)now.tv_sec * UINT64_C(1000000000) +
            (uint64_t)now.tv_nsec;
  if (target <= current)
    {
      return -ETIMEDOUT;
    }

  delta = target - current;
  milliseconds = delta / UINT64_C(1000000) >= 0xfffffffeu ?
                 0xfffffffeu : (DWORD)((delta + 999999u) / 1000000u);
  return wait_sem(sem, milliseconds);
}

static DWORD WINAPI thread_entry(LPVOID opaque)
{
  struct host_thread *thread = opaque;
  ULONG_PTR low;
  ULONG_PTR high;
  volatile unsigned char stack_probe = 0;
  int result;
  g_current_pid = thread->pid;
  g_cancel_event = thread->cancel;
  GetCurrentThreadStackLimits(&low, &high);
  thread->observed_tid = GetCurrentThreadId();
  thread->stack_low = (uintptr_t)low;
  thread->stack_high = (uintptr_t)high;
  thread->stack_local = (uintptr_t)&stack_probe;
  thread->tcb.stack_alloc_ptr = (void *)low;
  thread->tcb.stack_base_ptr = (void *)low;
  thread->tcb.adj_stack_size = (size_t)(high - low);
  thread->tcb.native_tid = thread->observed_tid;
  thread->tcb.native_handle = thread->handle;
  result = thread->entry(0, NULL);
  return (DWORD)result;
}

int kthread_create_with_stack(const char *name, int priority, void *stack,
                               size_t stack_size,
                               int (*entry)(int argc, char *argv[]),
                               char *const argv[])
{
  struct host_thread *thread = NULL;
  unsigned i;
  DWORD native_tid;
  (void)name;
  (void)priority;
  (void)argv;
  if (stack == NULL || stack_size == 0 || entry == NULL)
    {
      return -EINVAL;
    }

  AcquireSRWLockExclusive(&g_thread_lock);
  for (i = 0; i < N1_THREADS; i++)
    {
      if (!g_threads[i].live)
        {
          thread = &g_threads[i];
          break;
        }
    }

  if (thread == NULL)
    {
      ReleaseSRWLockExclusive(&g_thread_lock);
      return -ENOMEM;
    }

  memset(thread, 0, sizeof(*thread));
  thread->pid = 100 + (pid_t)i;
  thread->entry = entry;
  thread->requested_bytes = stack_size;
  thread->tcb.group = &thread->group;
  thread->tcb.flags = TCB_FLAG_FREE_STACK;
  thread->cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
  if (thread->cancel == NULL)
    {
      ReleaseSRWLockExclusive(&g_thread_lock);
      return -ENOMEM;
    }

  thread->live = true;
  thread->handle = CreateThread(NULL, stack_size, thread_entry, thread,
                                CREATE_SUSPENDED |
                                STACK_SIZE_PARAM_IS_A_RESERVATION,
                                &native_tid);
  if (thread->handle == NULL)
    {
      CloseHandle(thread->cancel);
      thread->live = false;
      ReleaseSRWLockExclusive(&g_thread_lock);
      return -ENOMEM;
    }

  thread->tcb.native_handle = thread->handle;
  if (ResumeThread(thread->handle) == (DWORD)-1)
    {
      CloseHandle(thread->handle);
      CloseHandle(thread->cancel);
      thread->live = false;
      ReleaseSRWLockExclusive(&g_thread_lock);
      return -EIO;
    }

  ReleaseSRWLockExclusive(&g_thread_lock);
  return thread->pid;
}

pid_t nxsched_getpid(void)
{
  return g_current_pid;
}

pid_t nxsched_gettid(void)
{
  return g_current_pid;
}

struct tcb_s *nxsched_get_tcb(pid_t pid)
{
  struct host_thread *thread;
  struct tcb_s *out;
  AcquireSRWLockShared(&g_thread_lock);
  thread = find_thread(pid);
  out = thread == NULL ? NULL : &thread->tcb;
  ReleaseSRWLockShared(&g_thread_lock);
  return out;
}

bool os_typed_host_stack_verify(pid_t pid, size_t requested_bytes)
{
  struct host_thread *thread;
  bool good;
  AcquireSRWLockShared(&g_thread_lock);
  thread = find_thread(pid);
  good = thread != NULL && thread->handle != NULL &&
         WaitForSingleObject(thread->handle, 0) == WAIT_TIMEOUT &&
         thread->requested_bytes == requested_bytes &&
         thread->observed_tid != 0 &&
         thread->observed_tid == thread->tcb.native_tid &&
         thread->tcb.native_handle == thread->handle &&
         thread->stack_low < thread->stack_high &&
         thread->stack_local >= thread->stack_low &&
         thread->stack_local < thread->stack_high &&
         thread->tcb.stack_alloc_ptr == (void *)thread->stack_low &&
         thread->tcb.stack_base_ptr == (void *)thread->stack_low &&
         thread->tcb.adj_stack_size == thread->stack_high - thread->stack_low;
  ReleaseSRWLockShared(&g_thread_lock);
  return good;
}

int nxtask_delete(pid_t pid)
{
  struct host_thread *thread;
  HANDLE handle;
  HANDLE cancel;
  DWORD status;
  AcquireSRWLockExclusive(&g_thread_lock);
  thread = find_thread(pid);
  if (thread == NULL)
    {
      ReleaseSRWLockExclusive(&g_thread_lock);
      return -ESRCH;
    }

  handle = thread->handle;
  cancel = thread->cancel;
  SetEvent(cancel);
  ReleaseSRWLockExclusive(&g_thread_lock);
  status = WaitForSingleObject(handle, 5000);
  if (status != WAIT_OBJECT_0)
    {
      return -EBUSY;
    }

  AcquireSRWLockExclusive(&g_thread_lock);
  thread->live = false;
  thread->tcb.native_handle = NULL;
  CloseHandle(handle);
  CloseHandle(cancel);
  thread->handle = NULL;
  thread->cancel = NULL;
  ReleaseSRWLockExclusive(&g_thread_lock);
  return 0;
}

void *kmm_malloc(size_t size)
{
  struct host_allocation *raw;
  if (size > SIZE_MAX - sizeof(*raw))
    {
      return NULL;
    }

  raw = _aligned_malloc(size + sizeof(*raw), 16u);
  if (raw != NULL)
    {
      raw->bytes = size;
      InterlockedAdd64(&g_allocated_bytes, (LONG64)size);
      return raw + 1;
    }

  return NULL;
}

void *kmm_zalloc(size_t size)
{
  void *memory = kmm_malloc(size);
  if (memory != NULL)
    {
      memset(memory, 0, size);
    }

  return memory;
}

void kmm_free(void *ptr)
{
  struct host_allocation *raw;
  if (ptr == NULL)
    {
      return;
    }

  raw = (struct host_allocation *)ptr - 1;
  InterlockedAdd64(&g_allocated_bytes, -(LONG64)raw->bytes);
  _aligned_free(raw);
}

struct mallinfo kmm_mallinfo(void)
{
  struct mallinfo info;
  LONG64 bytes = InterlockedCompareExchange64(&g_allocated_bytes, 0, 0);
  info.uordblks = bytes > INT_MAX ? -1 : (int)bytes;
  return info;
}

void up_invalidate_icache(uintptr_t start, uintptr_t end)
{
  if (end > start)
    {
      FlushInstructionCache(GetCurrentProcess(), (const void *)start,
                             end - start);
    }
}
