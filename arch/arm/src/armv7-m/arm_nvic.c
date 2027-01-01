/* ARMv7-M exception controller used by CONFIG_ARMV7M_COMMON_STARTUP. */
#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <arch/armv7-m/nvicpri.h>
#include <arch/barriers.h>
#include <errno.h>

#include "arm_internal.h"
#include "nvic.h"
#include "ram_vectors.h"

static void set_enabled(int irq, bool enable)
{
  uintptr_t reg = NVIC_SYSHCON;
  uint32_t bit;

  if (irq >= NVIC_IRQ_FIRST && irq < NR_IRQS)
    {
      unsigned int line = irq - NVIC_IRQ_FIRST;
      putreg32(1u << (line % 32),
               enable ? NVIC_IRQ_ENABLE(line) : NVIC_IRQ_CLEAR(line));
      return;
    }

  switch (irq)
    {
      case NVIC_IRQ_MEMFAULT:
        bit = NVIC_SYSHCON_MEMFAULTENA;
        break;
      case NVIC_IRQ_BUSFAULT:
        bit = NVIC_SYSHCON_BUSFAULTENA;
        break;
      case NVIC_IRQ_USAGEFAULT:
        bit = NVIC_SYSHCON_USGFAULTENA;
        break;
      case NVIC_IRQ_SYSTICK:
        reg = NVIC_SYSTICK_CTRL;
        bit = NVIC_SYSTICK_CTRL_ENABLE;
        break;
      default:
        return;
    }

  modifyreg32(reg, enable ? 0 : bit, enable ? bit : 0);
}

void up_enable_irq(int irq)
{
  set_enabled(irq, true);
}

void up_disable_irq(int irq)
{
  set_enabled(irq, false);
}

void arm_ack_irq(int irq)
{
  /* The NVIC acknowledges on exception entry. Peripheral flags belong to the ISR. */
  (void)irq;
}

static void set_priority(int irq, uint8_t priority)
{
  uintptr_t reg = irq >= NVIC_IRQ_FIRST
                ? NVIC_IRQ0_3_PRIORITY + (irq - NVIC_IRQ_FIRST)
                : NVIC_SYSH4_7_PRIORITY + (irq - NVIC_IRQ_MEMFAULT);
  putreg8(priority, reg);
}

#ifdef CONFIG_ARCH_IRQPRIO
int up_prioritize_irq(int irq, int priority)
{
  if (irq < NVIC_IRQ_MEMFAULT || irq >= NR_IRQS ||
      (unsigned int)priority > NVIC_SYSH_PRIORITY_MIN)
    {
      return -EINVAL;
    }

  set_priority(irq, priority);
  return 0;
}
#endif

void up_irqinitialize(void)
{
  for (int line = 0; line < NR_IRQS - NVIC_IRQ_FIRST; line += 32)
    {
      putreg32(UINT32_MAX, NVIC_IRQ_CLEAR(line));
    }

  for (int irq = NVIC_IRQ_MEMFAULT; irq < NR_IRQS; ++irq)
    {
      set_priority(irq, NVIC_SYSH_PRIORITY_DEFAULT);
    }

  set_priority(NVIC_IRQ_SVCALL, NVIC_SYSH_SVCALL_PRIORITY);
  putreg32((uintptr_t)_vectors, NVIC_VECTAB);
  UP_MB();
#ifdef CONFIG_ARCH_RAMVECTORS
  arm_ramvec_initialize();
#endif
  irq_attach(NVIC_IRQ_SVCALL, arm_svcall, NULL);
  irq_attach(NVIC_IRQ_HARDFAULT, arm_hardfault, NULL);
#if defined(CONFIG_ARM_MPU) || defined(CONFIG_ENABLE_ALL_SIGNALS)
  irq_attach(NVIC_IRQ_MEMFAULT, arm_memfault, NULL);
  up_enable_irq(NVIC_IRQ_MEMFAULT);
#endif
#if defined(CONFIG_DEBUG_FEATURES) || defined(CONFIG_ENABLE_ALL_SIGNALS)
  irq_attach(NVIC_IRQ_BUSFAULT, arm_busfault, NULL);
  up_enable_irq(NVIC_IRQ_BUSFAULT);
  irq_attach(NVIC_IRQ_USAGEFAULT, arm_usagefault, NULL);
  up_enable_irq(NVIC_IRQ_USAGEFAULT);
#endif
#ifdef CONFIG_ENABLE_ALL_SIGNALS
  modifyreg32(NVIC_CFGCON, 0, NVIC_CFGCON_DIV0TRP);
#endif
#ifdef CONFIG_ARCH_HAVE_DEBUG
  irq_attach(NVIC_IRQ_DBGMONITOR, arm_dbgmonitor, NULL);
  arm_enable_dbgmonitor();
#endif
}
