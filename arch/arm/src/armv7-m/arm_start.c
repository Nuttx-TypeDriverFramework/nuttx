/* Common ARMv7-M flat-image entry for chips using the core-clock SysTick. */
#include <nuttx/config.h>
#include <nuttx/arch.h>
#include <nuttx/cache.h>
#include <nuttx/init.h>
#include <nuttx/timers/arch_timer.h>
#include <arch/armv7-m/chip_start.h>

#include "arm_internal.h"
#include "irq/irq.h"
#include "mpu.h"
#include "systick.h"

const uintptr_t g_idle_topstack = (uintptr_t)_ebss + CONFIG_IDLETHREAD_STACKSIZE;
static uint32_t g_core_clock_hz;

/* The opt-in linker script exports _sidata as LOADADDR(.data). */
extern const uint32_t _sidata[];

static noinstrument_function void clear_bss(void)
{
  volatile uint32_t *dst = (uint32_t *)_sbss;
  while (dst < (uint32_t *)_ebss)
    {
      *dst++ = 0;
    }
}

static noinstrument_function void copy_initialized_section(
    uint8_t *start, uint8_t *end, const uint32_t *load)
{
  volatile uint32_t *dst = (uint32_t *)start;
  while (dst < (uint32_t *)end)
    {
      *dst++ = *load++;
    }
}

void __start(void) noinstrument_function;
void __start(void)
{
  cpsid();
#ifdef CONFIG_ARMV7M_STACKCHECK
  __asm__ volatile("sub r10, sp, %0" : :
                   "r"(CONFIG_IDLETHREAD_STACKSIZE - 64));
#endif
  mpu_early_reset();
  clear_bss();
  copy_initialized_section(_sdata, _edata, _sidata);
#ifdef CONFIG_ARCH_RAMFUNCS
  copy_initialized_section(_sramfuncs, _eramfuncs,
                           (const uint32_t *)_framfuncs);
#endif

  /* nx_start unmasks IRQs after the scheduler has initialized its task table. */
  irq_initialize();
#ifdef CONFIG_ARMV7M_STACKCHECK
  arm_stack_check_init();
#endif
  arm_fpuconfig();
  g_core_clock_hz = armv7m_chip_initialize();
  arm_lowputc('A');
  up_enable_icache();
  arm_lowputc('B');
  up_enable_dcache();
  arm_lowputc('C');
#ifdef CONFIG_ARCH_PERF_EVENTS
  up_perf_init((void *)(uintptr_t)g_core_clock_hz);
#endif
#ifdef CONFIG_ARM_MPU
  mpu_reset();
  mpu_control(true, false, true);
#endif
  arm_lowputc('D');
  nx_start();
}

void up_timer_initialize(void)
{
  up_timer_set_lowerhalf(systick_initialize(true, g_core_clock_hz, -1));
}
