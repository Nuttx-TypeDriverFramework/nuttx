#ifndef __HOST_INCLUDE_NUTTX_SPINLOCK_H
#define __HOST_INCLUDE_NUTTX_SPINLOCK_H

#include <nuttx/irq.h>
#include <stdint.h>

typedef struct host_spinlock_s
{
  uintptr_t opaque;
} spinlock_t;

#define SP_UNLOCKED ((spinlock_t){ 0u })

void spin_lock_init(volatile spinlock_t *lock);
irqstate_t spin_lock_irqsave(volatile spinlock_t *lock);
void spin_unlock_irqrestore(volatile spinlock_t *lock, irqstate_t flags);

#endif /* __HOST_INCLUDE_NUTTX_SPINLOCK_H */
