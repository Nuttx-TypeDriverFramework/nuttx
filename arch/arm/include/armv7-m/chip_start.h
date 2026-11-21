/* Early hardware initialization supplied by the selected SoC. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Called with initialized .data/.bss, FPU configured and interrupts masked.
 * Establish the board-selected hardware configuration and return the active
 * processor clock in Hz for the core timer and performance counter.
 */
uint32_t armv7m_chip_initialize(void);

#ifdef __cplusplus
}
#endif
