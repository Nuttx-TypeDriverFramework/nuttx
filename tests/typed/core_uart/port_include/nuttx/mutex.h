#ifndef N1_HOST_NUTTX_MUTEX_H
#define N1_HOST_NUTTX_MUTEX_H

#include <windows.h>

typedef SRWLOCK mutex_t;
#define NXMUTEX_INITIALIZER SRWLOCK_INIT
static inline int nxmutex_lock(mutex_t *mutex)
{
  AcquireSRWLockExclusive(mutex);
  return 0;
}
static inline int nxmutex_unlock(mutex_t *mutex)
{
  ReleaseSRWLockExclusive(mutex);
  return 0;
}

#endif
