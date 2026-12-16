#ifndef __HOST_INCLUDE_HOST_FAULT_INJECT_H
#define __HOST_INCLUDE_HOST_FAULT_INJECT_H

#include <nuttx/semaphore.h>
#include <stdint.h>

typedef void (*host_sem_post_after_hook_fn)(sem_t *sem);

void host_fault_inject_reset(void);
void host_fault_inject_sem_init_err(int err, uint32_t count);
void host_fault_inject_sem_wait_err(int err, uint32_t count);
void host_fault_inject_mutex_lock_err(int err, uint32_t count);
void host_fault_inject_wd_start_err(int err, uint32_t count);
void host_fault_inject_zalloc_fail(uint32_t skip, uint32_t count);
void host_fault_inject_set_sem_post_after_hook(host_sem_post_after_hook_fn fn);
uint32_t host_fault_inject_sem_init_hits(void);
uint32_t host_fault_inject_sem_wait_hits(void);
uint32_t host_fault_inject_mutex_lock_hits(void);
uint32_t host_fault_inject_wd_start_hits(void);
uint32_t host_fault_inject_zalloc_hits(void);

#endif /* __HOST_INCLUDE_HOST_FAULT_INJECT_H */
