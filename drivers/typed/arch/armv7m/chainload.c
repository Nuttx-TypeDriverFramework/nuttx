#include <nuttx/config.h>

#include <arch/arm/src/armv7-m/mpu.h>
#include <arch/arm/src/armv7-m/nvic.h>
#include <drivers/typed/core/internal.h>
#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/irq.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ARMV7M_MIN_VTOR_ALIGN_BYTES   UINT32_C(128)
#define ARMV7M_MIN_STACK_BYTES        UINT32_C(1024)
#define ARMV7M_MAX_ICTR_WORDS         UINT32_C(16)

#define ARMV7M_SCB_ASM_BASE           (ARMV7M_NVIC_BASE + UINT32_C(0x0d00))

_Static_assert(NVIC_CFGCON == ARMV7M_SCB_ASM_BASE + UINT32_C(0x014),
               "NVIC_CFGCON offset mismatch");
_Static_assert(NVIC_CCSIDR == ARMV7M_SCB_ASM_BASE + UINT32_C(0x080),
               "NVIC_CCSIDR offset mismatch");
_Static_assert(NVIC_CSSELR == ARMV7M_SCB_ASM_BASE + UINT32_C(0x084),
               "NVIC_CSSELR offset mismatch");
_Static_assert(NVIC_DCCISW == ARMV7M_SCB_ASM_BASE + UINT32_C(0x274),
               "NVIC_DCCISW offset mismatch");
_Static_assert(NVIC_CFGCON_DC == UINT32_C(0x10000),
               "NVIC_CFGCON_DC bit mismatch");

static inline uint32_t armv7m_mmio_read32(uintptr_t addr)
{
  return *(const volatile uint32_t *)addr;
}

static inline void armv7m_mmio_write32(uintptr_t addr, uint32_t val)
{
  *(volatile uint32_t *)addr = val;
}

static size_t armv7m_vtor_table_bytes(void)
{
  size_t vectors = ((size_t)NR_IRQS > (size_t)NVIC_IRQ_FIRST)
                     ? (size_t)NR_IRQS
                     : (size_t)NVIC_IRQ_FIRST;
  return vectors * sizeof(uint32_t);
}

static size_t armv7m_vtor_align_bytes(size_t table_bytes)
{
  size_t align = os_typed_next_pow2_size(table_bytes);
  return align < ARMV7M_MIN_VTOR_ALIGN_BYTES ? ARMV7M_MIN_VTOR_ALIGN_BYTES
                                             : align;
}

static bool armv7m_mpu_ap_priv_readable(uint32_t ap)
{
  switch (ap)
    {
      case 1u: /* P:RW U:None */
      case 2u: /* P:RW U:RO   */
      case 3u: /* P:RW U:RW   */
      case 5u: /* P:RO U:None */
      case 6u: /* P:RO U:RO   */
      case 7u: /* P:RO U:RO (architectural alias) */
        return true;

      default:
        return false;
    }
}

/* Check whether a single byte address is readable in privileged mode under
 * the live PMSAv7 MPU configuration (caller holds critical section and
 * saves/restores MPU_RNR).
 */
static bool armv7m_mpu_addr_priv_readable_locked(uint32_t addr,
                                                 uint32_t ctrl,
                                                 uint32_t dregion)
{
  uint32_t r;

  for (r = dregion; r > 0u; r--)
    {
      uint32_t idx = r - 1u;
      uint32_t rbar;
      uint32_t rasr;
      uint32_t size_field;

      armv7m_mmio_write32(MPU_RNR, idx);
      rbar = armv7m_mmio_read32(MPU_RBAR);
      rasr = armv7m_mmio_read32(MPU_RASR);

      if ((rasr & MPU_RASR_ENABLE) == 0u)
        {
          continue;
        }

      size_field = (rasr & MPU_RASR_SIZE_MASK) >> MPU_RASR_SIZE_SHIFT;
      if (size_field < 4u)
        {
          continue;
        }

      if (size_field < 31u)
        {
          uint32_t region_size = UINT32_C(1) << (size_field + 1u);
          uint32_t region_mask = ~(region_size - 1u);

          if ((addr & region_mask) != (rbar & region_mask))
            {
              continue;
            }
        }

      /* Subregion disable bits apply only to regions >= 256 bytes (SIZE >= 7). */
      if (size_field >= 7u)
        {
          uint32_t srd = (rasr & MPU_RASR_SRD_MASK) >> MPU_RASR_SRD_SHIFT;
          uint32_t sr_idx = (addr >> (size_field - 2u)) & 7u;

          if ((srd & (UINT32_C(1) << sr_idx)) != 0u)
            {
              continue;
            }
        }

      /* Highest-numbered matching enabled region wins. */
      return armv7m_mpu_ap_priv_readable(
          (rasr & MPU_RASR_AP_MASK) >> MPU_RASR_AP_SHIFT);
    }

  /* No MPU region matched: fall back to background map iff PRIVDEFENA == 1. */
  return (ctrl & MPU_CTRL_PRIVDEFENA) != 0u;
}

static bool armv7m_mpu_range_priv_readable(uintptr_t start, size_t len)
{
  irqstate_t flags;
  uint32_t dregion;
  uint32_t ctrl;
  uint32_t saved_rnr;
  bool ok;

  if (len == 0u || start > UINTPTR_MAX - (len - 1u))
    {
      return false;
    }

  flags = enter_critical_section();
  dregion = (armv7m_mmio_read32(MPU_TYPE) & MPU_TYPE_DREGION_MASK) >>
            MPU_TYPE_DREGION_SHIFT;
  ctrl = armv7m_mmio_read32(MPU_CTRL);

  if (dregion == 0u || (ctrl & MPU_CTRL_ENABLE) == 0u)
    {
      leave_critical_section(flags);
      return true;
    }

  saved_rnr = armv7m_mmio_read32(MPU_RNR);
  ok = armv7m_mpu_addr_priv_readable_locked((uint32_t)start, ctrl, dregion) &&
       armv7m_mpu_addr_priv_readable_locked((uint32_t)(start + len - 1u),
                                            ctrl, dregion);
  armv7m_mmio_write32(MPU_RNR, saved_rnr);
  leave_critical_section(flags);
  return ok;
}

static const os_memory_window *find_exec_window(
    const os_memory_window *windows,
    uint32_t window_count,
    uintptr_t image_base,
    size_t vtor_table_bytes)
{
  const uint8_t req_rx =
      (uint8_t)(OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE);
  const os_memory_window *best = NULL;
  size_t best_rem = 0u;
  uint32_t i;

  for (i = 0u; i < window_count; i++)
    {
      const os_memory_window *w = &windows[i];
      size_t offset;
      size_t rem;

      if (w->cpu_base == 0u || w->size == 0u ||
          w->cpu_base > UINTPTR_MAX - (w->size - 1u))
        {
          continue;
        }
      if ((w->access & req_rx) != req_rx)
        {
          continue;
        }
      if (image_base < w->cpu_base)
        {
          continue;
        }
      offset = (size_t)(image_base - w->cpu_base);
      if (offset >= w->size)
        {
          continue;
        }
      rem = w->size - offset;
      if (vtor_table_bytes > rem)
        {
          continue;
        }
      if (best == NULL || rem > best_rem)
        {
          best = w;
          best_rem = rem;
        }
    }

  return best;
}

static bool has_rw_stack_window(const os_memory_window *windows,
                                uint32_t window_count,
                                uintptr_t app_msp)
{
  uintptr_t stack_lo;
  uint32_t i;

  if (app_msp < ARMV7M_MIN_STACK_BYTES || (app_msp & 7u) != 0u)
    {
      return false;
    }

  stack_lo = app_msp - ARMV7M_MIN_STACK_BYTES;

  for (i = 0u; i < window_count; i++)
    {
      const os_memory_window *w = &windows[i];

      if (w->cpu_base == 0u || w->size < ARMV7M_MIN_STACK_BYTES ||
          w->cpu_base > UINTPTR_MAX - (w->size - 1u))
        {
          continue;
        }
      if ((w->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
        {
          continue;
        }
      if (stack_lo >= w->cpu_base &&
          (size_t)(stack_lo - w->cpu_base) <= w->size - ARMV7M_MIN_STACK_BYTES)
        {
          return true;
        }
    }

  return false;
}

static os_result armv7m_chainload_validate(uintptr_t image_base,
                                           const os_memory_window *windows,
                                           uint32_t window_count)
{
  size_t vtor_table_bytes = armv7m_vtor_table_bytes();
  size_t vtor_align = armv7m_vtor_align_bytes(vtor_table_bytes);
  const os_memory_window *exec_win;
  const volatile uint32_t *vec;
  uint32_t app_msp;
  uint32_t app_reset;
  uintptr_t reset_pc;

  if (windows == NULL || window_count == 0u ||
      image_base == 0u || vtor_table_bytes < 8u ||
      (image_base & (vtor_align - 1u)) != 0u ||
      image_base > UINTPTR_MAX - vtor_table_bytes)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  exec_win = find_exec_window(windows, window_count,
                              image_base, vtor_table_bytes);
  if (exec_win == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  if (!armv7m_mpu_range_priv_readable(image_base, 8u))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  vec = (const volatile uint32_t *)image_base;
  app_msp = vec[0];
  app_reset = vec[1];

  if (!has_rw_stack_window(windows, window_count, (uintptr_t)app_msp))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  if (app_reset == UINT32_C(0xFFFFFFFF) || (app_reset & 1u) == 0u)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  reset_pc = (uintptr_t)(app_reset & ~UINT32_C(1));
  if (reset_pc < image_base + vtor_table_bytes ||
      (size_t)(reset_pc - exec_win->cpu_base) >= exec_win->size)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  return OS_RESULT_OK;
}

/* Pure-register, zero-stack-access D-Cache disable + full set/way clean &
 * invalidate sequence (ARMv7-M ARM B2.2.7) required when the stack lives in
 * Write-Back Write-Allocate RAM.
 */
static void __attribute__((noinline)) armv7m_disable_dcache_regonly(void)
{
  uint32_t scb = ARMV7M_SCB_ASM_BASE;
  uint32_t sets;
  uint32_t ways;
  uint32_t sshift;
  uint32_t wshift;
  uint32_t t0;
  uint32_t t1;
  uint32_t t2;

  __asm__ volatile (
    "movs %[t0], #0\n\t"
    "str  %[t0], [%[scb], #0x084]\n\t"   /* CSSELR = 0 (L1 D-Cache) */
    "dsb  sy\n\t"
    "ldr  %[t0], [%[scb], #0x014]\n\t"   /* t0 = CFGCON (CCR) */
    "bic  %[t0], %[t0], #0x10000\n\t"    /* clear CCR.DC */
    "str  %[t0], [%[scb], #0x014]\n\t"   /* CFGCON = t0 */
    "dsb  sy\n\t"
    "ldr  %[t0], [%[scb], #0x080]\n\t"   /* t0 = CCSIDR */
    "and  %[sshift], %[t0], #7\n\t"
    "adds %[sshift], %[sshift], #4\n\t"  /* log2(line_bytes) */
    "ubfx %[ways], %[t0], #3, #10\n\t"   /* Assoc - 1 */
    "ubfx %[sets], %[t0], #13, #15\n\t"  /* NumSets - 1 */
    "clz  %[wshift], %[ways]\n\t"
    "and  %[wshift], %[wshift], #31\n\t" /* way bit shift */
    "1:\n\t"
    "lsl  %[t2], %[sets], %[sshift]\n\t"
    "mov  %[t0], %[ways]\n\t"
    "2:\n\t"
    "lsl  %[t1], %[t0], %[wshift]\n\t"
    "orr  %[t1], %[t1], %[t2]\n\t"
    "str  %[t1], [%[scb], #0x274]\n\t"   /* DCCISW */
    "subs %[t0], %[t0], #1\n\t"
    "bpl  2b\n\t"
    "subs %[sets], %[sets], #1\n\t"
    "bpl  1b\n\t"
    "dsb  sy\n\t"
    "isb  sy\n\t"
    : [sets] "=&r"(sets),
      [ways] "=&r"(ways),
      [sshift] "=&r"(sshift),
      [wshift] "=&r"(wshift),
      [t0] "=&r"(t0),
      [t1] "=&r"(t1),
      [t2] "=&r"(t2)
    : [scb] "r"(scb)
    : "cc", "memory"
  );
}

static void __attribute__((noinline)) armv7m_chainload_jump(
    uintptr_t image_base)
{
  const volatile uint32_t *vec = (const volatile uint32_t *)image_base;
  uint32_t app_msp = vec[0];
  uint32_t app_reset = vec[1];
  uint32_t ictr_words;
  uint32_t cfgcon;
  uint32_t w;

  __asm__ volatile ("cpsid i" ::: "memory");

  armv7m_mmio_write32(NVIC_SYSTICK_CTRL, 0u);
  armv7m_mmio_write32(NVIC_SYSTICK_RELOAD, 0u);
  armv7m_mmio_write32(NVIC_SYSTICK_CURRENT, 0u);
  armv7m_mmio_write32(NVIC_INTCTRL,
                      NVIC_INTCTRL_PENDSTCLR | NVIC_INTCTRL_PENDSVCLR);

  ictr_words = (armv7m_mmio_read32(NVIC_ICTR) & NVIC_ICTR_INTLINESNUM_MASK) + 1u;
  if (ictr_words > ARMV7M_MAX_ICTR_WORDS)
    {
      ictr_words = ARMV7M_MAX_ICTR_WORDS;
    }

  for (w = 0u; w < ictr_words; w++)
    {
      uint32_t irq_base = w * 32u;
      armv7m_mmio_write32(NVIC_IRQ_CLEAR(irq_base), UINT32_C(0xFFFFFFFF));
      armv7m_mmio_write32(NVIC_IRQ_CLRPEND(irq_base), UINT32_C(0xFFFFFFFF));
    }

  __asm__ volatile ("dsb sy\n\tisb sy" ::: "memory");

  if ((armv7m_mmio_read32(NVIC_CFGCON) & NVIC_CFGCON_DC) != 0u)
    {
      armv7m_disable_dcache_regonly();
    }

  cfgcon = armv7m_mmio_read32(NVIC_CFGCON);
  if ((cfgcon & NVIC_CFGCON_IC) != 0u)
    {
      armv7m_mmio_write32(NVIC_CFGCON, cfgcon & ~(uint32_t)NVIC_CFGCON_IC);
      armv7m_mmio_write32(NVIC_ICIALLU, 0u);
      armv7m_mmio_write32(NVIC_BPIALL, 0u);
      __asm__ volatile ("dsb sy\n\tisb sy" ::: "memory");
    }

  armv7m_mmio_write32(MPU_CTRL, 0u);
  __asm__ volatile ("dsb sy\n\tisb sy" ::: "memory");

#ifdef CONFIG_ARCH_FPU
  armv7m_mmio_write32(NVIC_FPCCR,
                      armv7m_mmio_read32(NVIC_FPCCR) &
                      ~(uint32_t)(NVIC_FPCCR_ASPEN |
                                  NVIC_FPCCR_LSPEN |
                                  NVIC_FPCCR_LSPACT));
#endif

  armv7m_mmio_write32(NVIC_VECTAB, (uint32_t)image_base);
  __asm__ volatile ("dsb sy\n\tisb sy" ::: "memory");

  __asm__ volatile (
    "movs r2, #0\n\t"
    "msr  basepri, r2\n\t"
    "msr  control, r2\n\t"
    "isb\n\t"
    "msr  msp, %0\n\t"
    "dsb\n\t"
    "isb\n\t"
    "bx   %1\n\t"
    :
    : "r"(app_msp), "r"(app_reset)
    : "r2", "memory"
  );

  for (; ; )
    {
      __asm__ volatile ("");
    }
}

static const os_platform_chainload_ops g_armv7m_chainload_ops =
{
  .validate = armv7m_chainload_validate,
  .jump     = armv7m_chainload_jump
};

const os_platform_chainload_ops *os_platform_arch_default_chainload_ops(void)
{
  return &g_armv7m_chainload_ops;
}
