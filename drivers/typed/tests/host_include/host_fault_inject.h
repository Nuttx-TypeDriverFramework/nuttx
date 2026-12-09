#ifndef __HOST_INCLUDE_HOST_FAULT_INJECT_H
#define __HOST_INCLUDE_HOST_FAULT_INJECT_H

#include <stdint.h>

void host_fault_inject_reset(void);
void host_fault_inject_sem_init_err(int err, uint32_t count);
void host_fault_inject_sem_wait_err(int err, uint32_t count);
void host_fault_inject_mutex_lock_err(int err, uint32_t count);
uint32_t host_fault_inject_sem_init_hits(void);
uint32_t host_fault_inject_sem_wait_hits(void);
uint32_t host_fault_inject_mutex_lock_hits(void);

#endif /* __HOST_INCLUDE_HOST_FAULT_INJECT_H */
