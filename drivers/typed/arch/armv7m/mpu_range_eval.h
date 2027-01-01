#ifndef __DRIVERS_TYPED_ARCH_ARMV7M_MPU_RANGE_EVAL_H
#define __DRIVERS_TYPED_ARCH_ARMV7M_MPU_RANGE_EVAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ARMV7M_MPU_MAX_REGIONS 16u
#define ARMV7M_MPU_PPB_BASE    UINT64_C(0xE0000000)
#define ARMV7M_MPU_PPB_END     UINT64_C(0xE0100000)

/* Decoded snapshot of a single PMSAv7 MPU region (from RBAR/RASR). */
typedef struct armv7m_mpu_region_desc
{
  uint32_t base;       /* Region base aligned to 2^(size_field + 1) */
  uint8_t  size_field; /* RASR.SIZE [4..31] => size = 2^(size_field + 1) */
  uint8_t  srd;        /* RASR.SRD [0..255], normalized to 0 when size < 7 */
  uint8_t  ap;         /* RASR.AP [0..7] */
  uint8_t  enabled;    /* 1 if active (ENABLE && size >= 4 && srd != 0xFF) */
} armv7m_mpu_region_desc;

static inline bool armv7m_mpu_ap_priv_allowed(uint8_t ap, bool write)
{
  switch (ap)
    {
      case 1u: /* P:RW U:None */
      case 2u: /* P:RW U:RO   */
      case 3u: /* P:RW U:RW   */
        return true;

      case 5u: /* P:RO U:None */
      case 6u: /* P:RO U:RO   */
      case 7u: /* P:RO U:RO (architectural alias) */
        return !write;

      default: /* 0 (P:None U:None) and 4 (Reserved) */
        return false;
    }
}

/* Decode raw PMSAv7 RBAR/RASR register pair into a normalized descriptor. */
static inline void armv7m_mpu_decode_region(uint32_t rbar,
                                            uint32_t rasr,
                                            armv7m_mpu_region_desc *out)
{
  uint32_t size_field;
  uint8_t srd;

  out->base = 0u;
  out->size_field = 0u;
  out->srd = 0u;
  out->ap = 0u;
  out->enabled = 0u;

  if ((rasr & UINT32_C(1)) == 0u) /* RASR.ENABLE */
    {
      return;
    }

  size_field = (rasr >> 1u) & UINT32_C(0x1F); /* RASR.SIZE */
  if (size_field < 4u)
    {
      return;
    }

  /* Subregion disable bits apply only to regions >= 256 bytes (SIZE >= 7). */
  srd = (size_field >= 7u) ? (uint8_t)((rasr >> 8u) & UINT32_C(0xFF)) : 0u;
  if (srd == 0xFFu)
    {
      return; /* All 8 subregions disabled => region matches nothing */
    }

  if (size_field < 31u)
    {
      uint32_t region_size = UINT32_C(1) << (size_field + 1u);
      out->base = rbar & ~(region_size - 1u);
    }
  else
    {
      out->base = 0u;
    }

  out->size_field = (uint8_t)size_field;
  out->srd = srd;
  out->ap = (uint8_t)((rasr >> 24u) & UINT32_C(7)); /* RASR.AP */
  out->enabled = 1u;
}

static inline uint64_t armv7m_mpu_region_end(const armv7m_mpu_region_desc *r)
{
  return (uint64_t)r->base + (UINT64_C(1) << (r->size_field + 1u));
}

/* Given cur in [r->base, region_end(r)), return the exclusive end of the
 * contiguous uniform span (whole region when srd == 0, else current 1/8
 * subregion). Always strictly > cur.
 */
static inline uint64_t armv7m_mpu_region_span_end(
    const armv7m_mpu_region_desc *r,
    uint64_t cur)
{
  if (r->srd == 0u)
    {
      return armv7m_mpu_region_end(r);
    }

  {
    uint32_t sr_shift = (uint32_t)r->size_field - 2u;
    uint64_t sr_idx = ((cur - (uint64_t)r->base) >> sr_shift) & UINT64_C(7);
    return (uint64_t)r->base + ((sr_idx + UINT64_C(1)) << sr_shift);
  }
}

static inline bool armv7m_mpu_region_matches_addr(
    const armv7m_mpu_region_desc *r,
    uint64_t addr)
{
  uint64_t reg_base;
  uint64_t reg_end;

  if (r->enabled == 0u)
    {
      return false;
    }

  reg_base = (uint64_t)r->base;
  reg_end = armv7m_mpu_region_end(r);
  if (addr < reg_base || addr >= reg_end)
    {
      return false;
    }

  if (r->srd != 0u)
    {
      uint32_t sr_shift = (uint32_t)r->size_field - 2u;
      uint32_t sr_idx =
          (uint32_t)(((addr - reg_base) >> sr_shift) & UINT64_C(7));
      if ((r->srd & (1u << sr_idx)) != 0u)
        {
          return false;
        }
    }

  return true;
}

/* Evaluate privileged read/write accessibility for [start, start + len)
 * across a PMSAv7 MPU snapshot without skipping any interior higher-priority
 * regions or subregion holes.
 */
static inline bool armv7m_mpu_eval_range_accessible(
    uint32_t start,
    uint32_t len,
    bool write,
    bool mpu_enabled,
    bool privdefena,
    const armv7m_mpu_region_desc *regions,
    uint32_t region_count)
{
  uint64_t cur;
  uint64_t end;

  if (len == 0u || start > UINT32_MAX - (len - 1u))
    {
      return false;
    }

  cur = (uint64_t)start;
  end = cur + (uint64_t)len;

  /* ARMv7-M §B3.5: Privileged accesses to System PPB always bypass the MPU. */
  if (cur >= ARMV7M_MPU_PPB_BASE && end <= ARMV7M_MPU_PPB_END)
    {
      return true;
    }
  if (cur < ARMV7M_MPU_PPB_END && end > ARMV7M_MPU_PPB_BASE)
    {
      return false;
    }

  if (!mpu_enabled || region_count == 0u)
    {
      return true;
    }

  if (regions == NULL || region_count > ARMV7M_MPU_MAX_REGIONS)
    {
      return false;
    }

  while (cur < end)
    {
      int32_t matched = -1;
      uint64_t step_end = end;
      uint32_t i;

      for (i = region_count; i > 0u; i--)
        {
          uint32_t idx = i - 1u;
          if (armv7m_mpu_region_matches_addr(&regions[idx], cur))
            {
              matched = (int32_t)idx;
              break;
            }
        }

      if (matched >= 0)
        {
          uint64_t m_end;
          if (!armv7m_mpu_ap_priv_allowed(regions[matched].ap, write))
            {
              return false;
            }
          m_end = armv7m_mpu_region_span_end(&regions[matched], cur);
          if (m_end < step_end)
            {
              step_end = m_end;
            }
        }
      else if (!privdefena)
        {
          return false;
        }

      /* Truncate step_end against any higher-priority enabled region that
       * could override the matched region (or background map) before step_end.
       */
      for (i = (matched >= 0) ? (uint32_t)(matched + 1) : 0u;
           i < region_count; i++)
        {
          const armv7m_mpu_region_desc *h = &regions[i];
          uint64_t h_base;
          uint64_t h_end;
          uint64_t bound;

          if (h->enabled == 0u)
            {
              continue;
            }

          h_base = (uint64_t)h->base;
          h_end = armv7m_mpu_region_end(h);
          if (cur >= h_end)
            {
              continue;
            }

          if (cur < h_base)
            {
              bound = h_base;
            }
          else
            {
              /* cur is inside [h_base, h_end) in a disabled subregion. */
              bound = armv7m_mpu_region_span_end(h, cur);
            }

          if (bound < step_end)
            {
              step_end = bound;
            }
        }

      if (step_end <= cur)
        {
          return false; /* Defensive progress guard */
        }

      cur = step_end;
    }

  return true;
}

#endif /* __DRIVERS_TYPED_ARCH_ARMV7M_MPU_RANGE_EVAL_H */
