#ifndef __HOST_INCLUDE_NUTTX_SEMAPHORE_H
#define __HOST_INCLUDE_NUTTX_SEMAPHORE_H

#include <stdint.h>
#include <time.h>

#ifndef SEM_PRIO_NONE
#  define SEM_PRIO_NONE 0
#endif

typedef struct host_sem_s
{
  uintptr_t opaque[2];
} sem_t;

int nxsem_init(sem_t *sem, int pshared, int32_t value);
int nxsem_destroy(sem_t *sem);
int nxsem_wait(sem_t *sem);
int nxsem_trywait(sem_t *sem);
int nxsem_post(sem_t *sem);
int nxsem_set_protocol(sem_t *sem, int protocol);
int nxsem_wait_uninterruptible(sem_t *sem);
int nxsem_timedwait_uninterruptible(sem_t *sem, const struct timespec *abstime);
int nxsem_clockwait_uninterruptible(sem_t *sem, int clockid,
                                    const struct timespec *abstime);

#endif /* __HOST_INCLUDE_NUTTX_SEMAPHORE_H */
