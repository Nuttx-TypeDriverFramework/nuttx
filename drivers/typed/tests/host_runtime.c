#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include "host_runtime.h"

#include <errno.h>
#include <host_fault_inject.h>
#include <limits.h>
#include <nuttx/fs/fs.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <stdalign.h>
#include <string.h>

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

static _Thread_local int      g_tls_sem_init_err;
static _Thread_local uint32_t g_tls_sem_init_count;
static _Thread_local uint32_t g_tls_sem_init_hits;
static _Thread_local int      g_tls_sem_wait_err;
static _Thread_local uint32_t g_tls_sem_wait_count;
static _Thread_local uint32_t g_tls_sem_wait_hits;
static _Thread_local int      g_tls_mutex_lock_err;
static _Thread_local uint32_t g_tls_mutex_lock_count;
static _Thread_local uint32_t g_tls_mutex_lock_hits;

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
  int inj_err = 0;

  if (mutex == NULL || mutex->opaque[0] == 0u)
    {
      return -EINVAL;
    }

  if (host_fault_consume_mutex_lock(&inj_err))
    {
      return inj_err;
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
