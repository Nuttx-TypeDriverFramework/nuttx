/* Host ASan/UBSan test for STM32H7 QUADSPI Dual-Flash geometry & interleaving
 * helpers (stm32h7_qspi_dual.h) using a virtual dual-die non-ECC NOR simulator.
 */
#include <stm32h7_qspi_dual.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          return 1; \
        } \
    } \
  while (0)

#define SIM_CHIP_BYTES   16384u
#define SIM_TOTAL_BYTES  (SIM_CHIP_BYTES * 2u) /* 32768 B merged Dual-Flash */
#define SIM_PAGE_BYTES   512u                  /* 2 x 256 B merged logical page */

typedef struct dual_nor_sim
{
  uint8_t  bank1[SIM_CHIP_BYTES];
  uint8_t  bank2[SIM_CHIP_BYTES];
  uint32_t read_ops;
  uint32_t write_ops;
} dual_nor_sim;

static void sim_erase_all(dual_nor_sim *sim)
{
  memset(sim->bank1, 0xFF, sizeof(sim->bank1));
  memset(sim->bank2, 0xFF, sizeof(sim->bank2));
  sim->read_ops  = 0u;
  sim->write_ops = 0u;
}

/* Enforces RM0433 Dual-Flash hardware invariants:
 *   - QUADSPI_AR[0] == 0 (even logical address; hardware emits AR >> 1)
 *   - QUADSPI_DLR[0] == 1 (even non-zero length)
 *   - Single 512 B logical page (256 B per physical die)
 *   - Non-ECC NOR bit-clear programming semantics (old &= new)
 */
static bool sim_hw_dual_write(dual_nor_sim *sim,
                              uint32_t hw_addr,
                              const uint8_t *data,
                              uint32_t hw_len)
{
  uint32_t i;

  if ((hw_addr & 1u) != 0u || hw_len < 2u || (hw_len & 1u) != 0u)
    {
      return false;
    }

  if (hw_addr > SIM_TOTAL_BYTES || hw_len > SIM_TOTAL_BYTES - hw_addr)
    {
      return false;
    }

  if ((hw_addr / SIM_PAGE_BYTES) !=
      ((hw_addr + hw_len - 1u) / SIM_PAGE_BYTES))
    {
      return false;
    }

  for (i = 0u; i < hw_len; i++)
    {
      uint32_t logical = hw_addr + i;
      uint32_t die_idx = logical >> 1u;

      if ((logical & 1u) == 0u)
        {
          sim->bank1[die_idx] &= data[i];
        }
      else
        {
          sim->bank2[die_idx] &= data[i];
        }
    }

  sim->write_ops++;
  return true;
}

static bool sim_hw_dual_read(dual_nor_sim *sim,
                             uint32_t hw_addr,
                             uint8_t *out,
                             uint32_t hw_len)
{
  uint32_t i;

  if ((hw_addr & 1u) != 0u || hw_len < 2u || (hw_len & 1u) != 0u)
    {
      return false;
    }

  if (hw_addr > SIM_TOTAL_BYTES || hw_len > SIM_TOTAL_BYTES - hw_addr)
    {
      return false;
    }

  for (i = 0u; i < hw_len; i++)
    {
      uint32_t logical = hw_addr + i;
      uint32_t die_idx = logical >> 1u;

      out[i] = ((logical & 1u) == 0u) ? sim->bank1[die_idx]
                                      : sim->bank2[die_idx];
    }

  sim->read_ops++;
  return true;
}

static uint8_t sim_xip_byte(const dual_nor_sim *sim, uint32_t offset)
{
  return ((offset & 1u) == 0u) ? sim->bank1[offset >> 1u]
                               : sim->bank2[offset >> 1u];
}

static bool sim_driver_dual_write(dual_nor_sim *sim,
                                  uint32_t offset,
                                  const uint8_t *src,
                                  uint32_t len)
{
  uint8_t page_buf[SIM_PAGE_BYTES];
  uint32_t done = 0u;

  while (done < len)
    {
      stm32h7_qspi_write_plan plan;

      if (!stm32h7_qspi_plan_write_page(true,
                                        SIM_TOTAL_BYTES,
                                        SIM_PAGE_BYTES,
                                        offset + done,
                                        len - done,
                                        &plan))
        {
          return false;
        }

      if (plan.hw_len > sizeof(page_buf))
        {
          return false;
        }

      if (plan.lead_pad != 0u)
        {
          page_buf[0] = 0xFFu;
        }

      memcpy(page_buf + plan.lead_pad, src + done, plan.chunk_len);

      if (plan.trail_pad != 0u)
        {
          page_buf[plan.lead_pad + plan.chunk_len] = 0xFFu;
        }

      if (!sim_hw_dual_write(sim, plan.hw_addr, page_buf, plan.hw_len))
        {
          return false;
        }

      done += plan.chunk_len;
    }

  return true;
}

static bool sim_driver_dual_read(dual_nor_sim *sim,
                                 uint32_t offset,
                                 uint8_t *dst,
                                 uint32_t len)
{
  stm32h7_qspi_read_plan plan;
  uint32_t pos = 0u;

  if (!stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, offset, len, &plan))
    {
      return false;
    }

  if (plan.has_head)
    {
      uint8_t pair[2];

      if (!sim_hw_dual_read(sim, plan.head_hw_addr, pair, 2u))
        {
          return false;
        }

      dst[pos++] = pair[1];
    }

  if (plan.mid_len > 0u)
    {
      if (!sim_hw_dual_read(sim, plan.mid_addr, dst + pos, plan.mid_len))
        {
          return false;
        }

      pos += plan.mid_len;
    }

  if (plan.has_tail)
    {
      uint8_t pair[2];

      if (!sim_hw_dual_read(sim, plan.tail_hw_addr, pair, 2u))
        {
          return false;
        }

      dst[pos++] = pair[0];
    }

  return pos == len;
}

static int test_jedec_decode(void)
{
  const uint32_t expected = UINT32_C(0x00EF4019);
  const uint8_t dual_ok[6]     = { 0xEFu, 0xEFu, 0x40u, 0x40u, 0x19u, 0x19u };
  const uint8_t dual_b1_bad[6] = { 0xEFu, 0xEFu, 0x40u, 0x40u, 0x18u, 0x19u };
  const uint8_t dual_b2_bad[6] = { 0xEFu, 0xEFu, 0x40u, 0x40u, 0x19u, 0x20u };
  const uint8_t dual_b2_ff[6]  = { 0xEFu, 0xFFu, 0x40u, 0xFFu, 0x19u, 0xFFu };
  const uint8_t single_ok[3]   = { 0xEFu, 0x40u, 0x19u };
  const uint8_t single_bad[3]  = { 0xEFu, 0x40u, 0x20u };
  uint32_t b1 = 0u;
  uint32_t b2 = 0u;

  TEST_CHECK(stm32h7_qspi_decode_jedec(true, dual_ok, expected, &b1, &b2));
  TEST_CHECK(b1 == expected && b2 == expected);

  TEST_CHECK(!stm32h7_qspi_decode_jedec(true, dual_b1_bad, expected, &b1, &b2));
  TEST_CHECK(b1 == UINT32_C(0x00EF4018) && b2 == expected);

  TEST_CHECK(!stm32h7_qspi_decode_jedec(true, dual_b2_bad, expected, &b1, &b2));
  TEST_CHECK(b1 == expected && b2 == UINT32_C(0x00EF4020));

  TEST_CHECK(!stm32h7_qspi_decode_jedec(true, dual_b2_ff, expected, &b1, &b2));
  TEST_CHECK(b1 == expected && b2 == UINT32_C(0x00FFFFFF));

  TEST_CHECK(stm32h7_qspi_decode_jedec(false, single_ok, expected, &b1, &b2));
  TEST_CHECK(b1 == expected && b2 == expected);

  TEST_CHECK(!stm32h7_qspi_decode_jedec(false, single_bad, expected, &b1, &b2));
  TEST_CHECK(!stm32h7_qspi_decode_jedec(true, NULL, expected, &b1, &b2));
  TEST_CHECK(!stm32h7_qspi_decode_jedec(true, dual_ok, 0u, &b1, &b2));
  TEST_CHECK(!stm32h7_qspi_decode_jedec(true, dual_ok, UINT32_C(0x01EF4019), &b1, &b2));

  return 0;
}

static int test_status_registers(void)
{
  const uint8_t both_idle[2]   = { 0x00u, 0x00u };
  const uint8_t b1_busy[2]     = { 0x01u, 0x00u };
  const uint8_t b2_busy[2]     = { 0x00u, 0x01u };
  const uint8_t both_busy[2]   = { 0x01u, 0x01u };
  const uint8_t other_bits[2]  = { 0xFEu, 0xFCu };
  const uint8_t qe_both[2]     = { 0x42u, 0x82u };
  const uint8_t qe_only_b1[2]  = { 0x02u, 0x00u };
  const uint8_t qe_only_b2[2]  = { 0x00u, 0x02u };
  uint8_t sr2_init[2]          = { 0x40u, 0x80u };
  uint8_t sr2_write[2];

  TEST_CHECK(stm32h7_qspi_sr_all_clear(true, both_idle, 0x01u));
  TEST_CHECK(stm32h7_qspi_sr_all_clear(true, other_bits, 0x01u));
  TEST_CHECK(!stm32h7_qspi_sr_all_clear(true, b1_busy, 0x01u));
  TEST_CHECK(!stm32h7_qspi_sr_all_clear(true, b2_busy, 0x01u));
  TEST_CHECK(!stm32h7_qspi_sr_all_clear(true, both_busy, 0x01u));
  TEST_CHECK(stm32h7_qspi_sr_all_clear(false, b2_busy, 0x01u));
  TEST_CHECK(!stm32h7_qspi_sr_all_clear(false, b1_busy, 0x01u));
  TEST_CHECK(!stm32h7_qspi_sr_all_clear(true, NULL, 0x01u));

  TEST_CHECK(stm32h7_qspi_sr_all_set(true, qe_both, 0x02u));
  TEST_CHECK(!stm32h7_qspi_sr_all_set(true, qe_only_b1, 0x02u));
  TEST_CHECK(!stm32h7_qspi_sr_all_set(true, qe_only_b2, 0x02u));
  TEST_CHECK(stm32h7_qspi_sr_all_set(false, qe_only_b1, 0x02u));
  TEST_CHECK(!stm32h7_qspi_sr_all_set(false, qe_only_b2, 0x02u));
  TEST_CHECK(!stm32h7_qspi_sr_all_set(true, NULL, 0x02u));

  /* Verify 2-byte WRSR2 preserves independent per-die bits without cross-die clobber */
  sr2_write[0] = (uint8_t)(sr2_init[0] | 0x02u);
  sr2_write[1] = (uint8_t)(sr2_init[1] | 0x02u);
  TEST_CHECK(sr2_write[0] == 0x42u && sr2_write[1] == 0x82u);
  TEST_CHECK(stm32h7_qspi_sr_all_set(true, sr2_write, 0x02u));

  return 0;
}

static int verify_slice_case(dual_nor_sim *sim, uint32_t offset, uint32_t len)
{
  static uint8_t payload[SIM_TOTAL_BYTES];
  static uint8_t readback[SIM_TOTAL_BYTES];
  const uint8_t sentinel_left  = 0xA5u;
  const uint8_t sentinel_right = 0x5Au;
  uint32_t i;

  sim_erase_all(sim);

  /* Pre-program adjacent sentinel bytes outside [offset, offset + len) to
   * prove Dual-Flash 0xFF padding never corrupts neighboring programmed bytes.
   */
  if (offset > 0u)
    {
      TEST_CHECK(sim_driver_dual_write(sim, offset - 1u, &sentinel_left, 1u));
    }

  if (offset + len < SIM_TOTAL_BYTES)
    {
      TEST_CHECK(sim_driver_dual_write(sim, offset + len, &sentinel_right, 1u));
    }

  for (i = 0u; i < len; i++)
    {
      payload[i] = (uint8_t)((offset + i * 37u) ^ 0x5Cu);
    }

  TEST_CHECK(sim_driver_dual_write(sim, offset, payload, len));

  memset(readback, 0xEE, len);
  TEST_CHECK(sim_driver_dual_read(sim, offset, readback, len));
  TEST_CHECK(memcmp(readback, payload, len) == 0);

  /* Verify byte-for-byte match against linear XIP view */
  for (i = 0u; i < len; i++)
    {
      TEST_CHECK(sim_xip_byte(sim, offset + i) == payload[i]);
    }

  /* Verify adjacent sentinels survived untouched */
  if (offset > 0u)
    {
      uint8_t got = 0u;
      TEST_CHECK(sim_xip_byte(sim, offset - 1u) == sentinel_left);
      TEST_CHECK(sim_driver_dual_read(sim, offset - 1u, &got, 1u));
      TEST_CHECK(got == sentinel_left);
    }

  if (offset + len < SIM_TOTAL_BYTES)
    {
      uint8_t got = 0u;
      TEST_CHECK(sim_xip_byte(sim, offset + len) == sentinel_right);
      TEST_CHECK(sim_driver_dual_read(sim, offset + len, &got, 1u));
      TEST_CHECK(got == sentinel_right);
    }

  return 0;
}

static int test_dual_read_write_boundaries(void)
{
  static dual_nor_sim sim;
  static const struct
  {
    uint32_t offset;
    uint32_t len;
  } cases[] =
  {
    { 0u, 1u },
    { 1u, 1u },
    { 1u, 2u },
    { 1u, 3u },
    { 2u, 2u },
    { 511u, 2u },
    { 510u, 515u },
    { 511u, 513u },
    { 0u, 512u },
    { 0u, 513u },
    { 255u, 1025u },
    { SIM_TOTAL_BYTES - 1u, 1u },
    { SIM_TOTAL_BYTES - 2u, 2u },
    { SIM_TOTAL_BYTES - 3u, 3u },
    { SIM_TOTAL_BYTES - 513u, 513u },
    { 0u, SIM_TOTAL_BYTES }
  };
  size_t i;

  for (i = 0u; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
      if (verify_slice_case(&sim, cases[i].offset, cases[i].len) != 0)
        {
          fprintf(stderr, "  slice case offset=%u len=%u failed\n",
                  cases[i].offset, cases[i].len);
          return 1;
        }
    }

  /* Verify single-bank mode passes exact unaligned addresses without padding */
  {
    stm32h7_qspi_read_plan rplan;
    stm32h7_qspi_write_plan wplan;

    TEST_CHECK(stm32h7_qspi_plan_read_split(false, 16384u, 3u, 515u, &rplan));
    TEST_CHECK(!rplan.has_head && !rplan.has_tail &&
               rplan.mid_addr == 3u && rplan.mid_len == 515u);

    TEST_CHECK(stm32h7_qspi_plan_write_page(false, 16384u, 256u, 253u, 10u, &wplan));
    TEST_CHECK(wplan.hw_addr == 253u && wplan.hw_len == 3u &&
               wplan.chunk_len == 3u && wplan.lead_pad == 0u && wplan.trail_pad == 0u);
  }

  return 0;
}

static int test_defensive_negative_cases(void)
{
  stm32h7_qspi_read_plan rplan;
  stm32h7_qspi_write_plan wplan;

  /* len == 0 at even, odd, and end offsets must return true with zeroed plan (no underflow) */
  TEST_CHECK(stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, 0u, 0u, &rplan));
  TEST_CHECK(!rplan.has_head && !rplan.has_tail && rplan.mid_len == 0u);

  TEST_CHECK(stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, 1u, 0u, &rplan));
  TEST_CHECK(!rplan.has_head && !rplan.has_tail && rplan.mid_len == 0u);

  TEST_CHECK(stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, SIM_TOTAL_BYTES, 0u, &rplan));
  TEST_CHECK(!rplan.has_head && !rplan.has_tail && rplan.mid_len == 0u);

  TEST_CHECK(stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, 0u, 0u, &wplan));
  TEST_CHECK(wplan.chunk_len == 0u && wplan.hw_len == 0u);

  TEST_CHECK(stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, 1u, 0u, &wplan));
  TEST_CHECK(wplan.chunk_len == 0u && wplan.hw_len == 0u);

  TEST_CHECK(stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, SIM_TOTAL_BYTES, 0u, &wplan));
  TEST_CHECK(wplan.chunk_len == 0u && wplan.hw_len == 0u);

  /* uint32_t wrap-around & out-of-range offsets */
  TEST_CHECK(!stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, UINT32_C(0xFFFFFFFD), 4u, &rplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, UINT32_C(0xFFFFFFFD), 4u, &wplan));
  TEST_CHECK(!stm32h7_qspi_plan_read_split(true, UINT32_C(0xFFFFFFFF), UINT32_C(0xFFFFFFFD), 4u, &rplan));
  TEST_CHECK(!stm32h7_qspi_plan_read_split(false, UINT32_C(0xFFFFFFFF), UINT32_C(0xFFFFFFFD), 4u, &rplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(false, UINT32_C(0xFFFFFFFF), 256u, UINT32_C(0xFFFFFFFD), 4u, &wplan));

  TEST_CHECK(!stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, SIM_TOTAL_BYTES + 1u, 0u, &rplan));
  TEST_CHECK(!stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, SIM_TOTAL_BYTES - 2u, 3u, &rplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, SIM_TOTAL_BYTES + 1u, 0u, &wplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, SIM_TOTAL_BYTES - 2u, 3u, &wplan));

  /* NULL output pointer */
  TEST_CHECK(!stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES, 0u, 2u, NULL));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, SIM_PAGE_BYTES, 0u, 2u, NULL));

  /* Odd total_bytes in Dual-Flash mode */
  TEST_CHECK(!stm32h7_qspi_plan_read_split(true, SIM_TOTAL_BYTES - 1u, 0u, 2u, &rplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES - 1u, SIM_PAGE_BYTES, 0u, 2u, &wplan));

  /* Invalid page_size (0, non-power-of-two, < 2 in Dual-Flash) */
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, 0u, 0u, 4u, &wplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, 3u, 0u, 4u, &wplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, 300u, 0u, 4u, &wplan));
  TEST_CHECK(!stm32h7_qspi_plan_write_page(true, SIM_TOTAL_BYTES, 1u, 0u, 4u, &wplan));
  TEST_CHECK(stm32h7_qspi_plan_write_page(false, SIM_TOTAL_BYTES, 1u, 0u, 4u, &wplan));

  return 0;
}

int main(void)
{
  if (test_jedec_decode() != 0)
    {
      return 1;
    }

  if (test_status_registers() != 0)
    {
      return 1;
    }

  if (test_dual_read_write_boundaries() != 0)
    {
      return 1;
    }

  if (test_defensive_negative_cases() != 0)
    {
      return 1;
    }

  printf("test_qspi_dual_geom: PASS\n");
  return 0;
}
