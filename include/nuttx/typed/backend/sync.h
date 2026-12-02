#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SYNC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SYNC_H

#include <nuttx/semaphore.h>
#include <nuttx/typed/types.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

os_result os_typed_sem_wait_deadline(sem_t *sem,
                                     os_deadline deadline,
                                     uint8_t domain);

void os_typed_sem_drain(sem_t *sem);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SYNC_H */
