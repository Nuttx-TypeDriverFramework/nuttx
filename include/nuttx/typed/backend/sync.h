#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SYNC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SYNC_H

#include <nuttx/semaphore.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Portable CPU pause/yield hint for short bounded SMP spin-wait loops.
 * Memory ordering is enforced separately via C11 atomic acquire/seq_cst ops.
 */
static inline void os_typed_cpu_relax(void)
{
#if defined(__x86_64__) || defined(__i386__)
  __asm__ __volatile__("pause" ::: "memory");
#elif defined(__aarch64__) || \
      (defined(__arm__) && (defined(__ARM_ARCH_6M__) || \
                            (defined(__ARM_ARCH) && __ARM_ARCH >= 7)))
  __asm__ __volatile__("yield" ::: "memory");
#elif defined(__GNUC__) || defined(__clang__)
  __asm__ __volatile__("" ::: "memory");
#else
  (void)0;
#endif
}

/* Canonical SMP acquire-load helper for backend poll loops observing an
 * external volatile bool *abort_flag on weakly-ordered architectures.
 */
static inline bool os_typed_abort_requested(const volatile bool *flag)
{
  return flag != NULL && __atomic_load_n(flag, __ATOMIC_ACQUIRE);
}

os_result os_typed_sem_wait_deadline(sem_t *sem,
                                     os_deadline deadline,
                                     uint8_t domain);

void os_typed_sem_drain(sem_t *sem);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SYNC_H */
