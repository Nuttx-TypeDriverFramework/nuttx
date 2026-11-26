#ifndef N1_HOST_NUTTX_SEMAPHORE_H
#define N1_HOST_NUTTX_SEMAPHORE_H

#include <windows.h>
#include <time.h>

typedef struct { HANDLE handle; } sem_t;
#define SEM_INITIALIZER(count) { NULL }
int nxsem_init(sem_t *sem, int pshared, unsigned int value);
int nxsem_destroy(sem_t *sem);
int nxsem_post(sem_t *sem);
int nxsem_trywait(sem_t *sem);
int nxsem_wait_uninterruptible(sem_t *sem);
int nxsem_clockwait_uninterruptible(sem_t *sem, int clock_id,
                                    const struct timespec *abstime);

#endif
