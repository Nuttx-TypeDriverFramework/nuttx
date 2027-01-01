#ifndef __HOST_INCLUDE_NUTTX_MUTEX_H
#define __HOST_INCLUDE_NUTTX_MUTEX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct host_mutex_s
{
  uintptr_t opaque[3];
} mutex_t;

#define NXMUTEX_INITIALIZER { { UINTPTR_MAX, 0u, 0u } }

int nxmutex_init(mutex_t *mutex);
int nxmutex_destroy(mutex_t *mutex);
int nxmutex_lock(mutex_t *mutex);
int nxmutex_ticklock(mutex_t *mutex, uint32_t delay);
int nxmutex_trylock(mutex_t *mutex);
int nxmutex_unlock(mutex_t *mutex);
bool nxmutex_is_locked(mutex_t *mutex);
bool nxmutex_is_hold(mutex_t *mutex);

#endif /* __HOST_INCLUDE_NUTTX_MUTEX_H */
