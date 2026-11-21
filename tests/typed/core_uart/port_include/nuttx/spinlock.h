#ifndef N1_HOST_NUTTX_SPINLOCK_H
#define N1_HOST_NUTTX_SPINLOCK_H

#include <windows.h>
#include <nuttx/irq.h>

typedef SRWLOCK spinlock_t;
#define SP_UNLOCKED SRWLOCK_INIT
static inline irqstate_t spin_lock_irqsave(spinlock_t *lock)
{
  AcquireSRWLockExclusive(lock);
  return 0;
}
static inline void spin_unlock_irqrestore(spinlock_t *lock,
                                            irqstate_t state)
{
  (void)state;
  ReleaseSRWLockExclusive(lock);
}

#endif
