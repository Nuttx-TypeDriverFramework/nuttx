#ifndef N1_HOST_NUTTX_IRQ_H
#define N1_HOST_NUTTX_IRQ_H

#include <stdbool.h>
#include <stdint.h>

typedef uintptr_t irqstate_t;
static inline bool up_interrupt_context(void) { return false; }

#endif
