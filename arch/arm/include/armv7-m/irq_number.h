/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

/* CMSIS external IRQn 0 starts after the Cortex-M system vectors. */
#define NVIC_IRQ_FIRST          16
#define ARMV7M_IRQ_NUMBER(irqn) (NVIC_IRQ_FIRST + (irqn))
