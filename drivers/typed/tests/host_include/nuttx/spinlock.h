#ifndef __HOST_INCLUDE_NUTTX_SPINLOCK_H
#define __HOST_INCLUDE_NUTTX_SPINLOCK_H

#include <nuttx/irq.h>
#include <stdint.h>

#if defined(CONFIG_SPINLOCK) && defined(CONFIG_TICKET_SPINLOCK)
typedef struct host_ticket_spinlock_s
{
  uint32_t owner;
  uint32_t next;
} spinlock_t;

_Static_assert(sizeof(spinlock_t) == 8u,
               "host ticket spinlock_t must be 8 bytes");

#  define SP_UNLOCKED ((spinlock_t){ 0u, 0u })
#else
typedef struct host_spinlock_s
{
  uintptr_t opaque;
} spinlock_t;

#  define SP_UNLOCKED ((spinlock_t){ 0u })
#endif

void spin_lock_init(volatile spinlock_t *lock);
irqstate_t spin_lock_irqsave(volatile spinlock_t *lock);
void spin_unlock_irqrestore(volatile spinlock_t *lock, irqstate_t flags);

#endif /* __HOST_INCLUDE_NUTTX_SPINLOCK_H */
