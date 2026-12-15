#ifndef __HOST_INCLUDE_NUTTX_IRQ_H
#define __HOST_INCLUDE_NUTTX_IRQ_H

#include <stdbool.h>
#include <stdint.h>

typedef uintptr_t irqstate_t;

extern _Thread_local bool g_host_in_isr;

bool up_interrupt_context(void);
irqstate_t up_irq_save(void);
void up_irq_restore(irqstate_t flags);
irqstate_t enter_critical_section(void);
void leave_critical_section(irqstate_t flags);

#endif /* __HOST_INCLUDE_NUTTX_IRQ_H */
