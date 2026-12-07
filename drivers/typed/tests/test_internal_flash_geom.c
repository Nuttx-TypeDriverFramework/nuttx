/* Host Clang ASan/UBSan exhaustive unit test for STM32H7 on-chip Internal Flash
 * pure-C zero-HAL safety geometry header (stm32h7_internal_flash_geom.h).
 *
 * Covers:
 *   1. Firmware LMA overlap defense & UINT64_MAX align_up overflow guard.
 *   2. 1 MB Dual-Bank middle physical hole interception (0x08080000..0x080FFFFF).
 *   3. Strong linker symbol [__os_flash_base, __os_flash_end) clamping.
 *   4. Sector 0 ban, 64-bit wrap-around & degenerate geometry argument checks.
 *   5. Exhaustive H743 2 MB Dual-Bank (16 sectors) & H723 1 MB Single-Bank (8 sectors)
 *      (bank, sector) coordinate mapping.
 *   6. Dual-Bank RWW vs Single-Bank / cross-bank firmware same-bank detection.
 *   7. 256-bit (32 B) ECC Flash Word alignment & all-0xFF blank verification.
 *   8. Half-open interval overlap edge cases & wrap-around fail-closed behavior.
 */
#include <stm32h7_internal_flash_geom.h>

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

#define FLASH_B1_BASE     UINT64_C(0x08000000)
#define FLASH_B2_BASE     UINT64_C(0x08100000)
#define SECTOR_128K       UINT32_C(0x00020000)
#define BANK_1M           UINT64_C(0x00100000)
#define BANK_512K         UINT64_C(0x00080000)
#define FLASH_2M_END      UINT64_C(0x08200000)
#define FLASH_1M_END      UINT64_C(0x08100000)
#define ECC_WORD_32B      UINT32_C(32)

static int test_regions_overlap(void)
{
  /* Adjacent intervals must NOT overlap */
  TEST_CHECK(!stm32h7_iflash_regions_overlap(0x081C0000u, SECTOR_128K,
                                             0x081E0000u, SECTOR_128K));
  TEST_CHECK(!stm32h7_iflash_regions_overlap(0x081E0000u, SECTOR_128K,
                                             0x081C0000u, SECTOR_128K));

  /* Identical, partial, and contained intervals MUST overlap */
  TEST_CHECK(stm32h7_iflash_regions_overlap(0x081E0000u, SECTOR_128K,
                                            0x081E0000u, SECTOR_128K));
  TEST_CHECK(stm32h7_iflash_regions_overlap(0x081C0000u, SECTOR_128K * 2u,
                                            0x081E0000u, SECTOR_128K));
  TEST_CHECK(stm32h7_iflash_regions_overlap(0x081E0000u, SECTOR_128K,
                                            0x081FFFFFu, 1u));
  TEST_CHECK(!stm32h7_iflash_regions_overlap(0x081E0000u, SECTOR_128K,
                                             0x08200000u, 1u));

  /* Zero-size interval never overlaps */
  TEST_CHECK(!stm32h7_iflash_regions_overlap(0x081E0000u, 0u,
                                             0x081E0000u, SECTOR_128K));
  TEST_CHECK(!stm32h7_iflash_regions_overlap(0x081E0000u, SECTOR_128K,
                                             0x081E0000u, 0u));

  /* 64-bit wrap-around fails closed (conservatively treated as overlapping) */
  TEST_CHECK(stm32h7_iflash_regions_overlap(UINT64_MAX - 16u, 32u,
                                            0x081E0000u, SECTOR_128K));
  TEST_CHECK(stm32h7_iflash_regions_overlap(0x081E0000u, SECTOR_128K,
                                            UINT64_MAX - 16u, 32u));

  return 0;
}

static int test_fw_overlap_and_overflow_guards(void)
{
  /* Firmware occupies [0x08000000, 0x08040004) -> touches Sector 2 [0x08040000, 0x08060000) */
  const uint64_t fw_start = FLASH_B1_BASE;
  const uint64_t fw_end   = UINT64_C(0x08040004);

  /* Mapping Sector 2 (0x08040000, 128 KB) MUST be rejected with FW_OVERLAP */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08040000), SECTOR_128K) == STM32H7_IFLASH_GEOM_FW_OVERLAP);

  /* Mapping Sector 1..2 spanning firmware end MUST be rejected */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08020000), (uint64_t)SECTOR_128K * 2u) == STM32H7_IFLASH_GEOM_FW_OVERLAP);

  /* Mapping Sector 3 (0x08060000, 128 KB) immediately after rounded fw_prot_end MUST pass */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08060000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  /* Mapping H743 DTB partition Bank 2 Sector 7 (0x081E0000, 128 KB) MUST pass */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  /* Exact sector-aligned fw_end = 0x08040000 must NOT over-protect Sector 2 */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, UINT64_C(0x08040000),
      UINT64_C(0x08040000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  /* Invalid firmware bounds: fw_end <= fw_start, out of linker/flash bounds */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_start,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_FW_BOUNDS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      UINT64_C(0x08020000), UINT64_C(0x08010000),
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_FW_BOUNDS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      UINT64_C(0x07FE0000), UINT64_C(0x08020000),
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_FW_BOUNDS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, FLASH_2M_END + 4u,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_FW_BOUNDS);

  /* Explicit UINT64_MAX align_up overflow guard on fw_end */
  {
    const uint64_t high_b1 = UINT64_MAX - UINT64_C(0x001FFFFF); /* 128 KB aligned? check: */
    const uint64_t aligned_high_b1 = high_b1 & ~((uint64_t)SECTOR_128K - 1u);
    const uint64_t high_b1_end = aligned_high_b1 + BANK_1M;
    /* Construct valid high bank where fw_end triggers fw_end > UINT64_MAX - (sector_bytes - 1u) */
    TEST_CHECK(stm32h7_iflash_validate_region(
        false, aligned_high_b1, 0u, BANK_1M,
        aligned_high_b1, high_b1_end, SECTOR_128K,
        aligned_high_b1, UINT64_MAX - 16u,
        aligned_high_b1 + (uint64_t)SECTOR_128K * 2u, SECTOR_128K) ==
        STM32H7_IFLASH_GEOM_FW_BOUNDS);

    /* Direct near-UINT64_MAX fw_end with normal flash window */
    TEST_CHECK(stm32h7_iflash_validate_region(
        true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
        FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
        FLASH_B1_BASE, UINT64_MAX - (SECTOR_128K - 2u),
        UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_FW_BOUNDS);
  }

  return 0;
}

static int test_1mb_dual_bank_hole_and_linker_clamp(void)
{
  /* 1 MB Dual-Bank STM32H743xG:
   *   Bank 1: [0x08000000, 0x08080000) (512 KB, S0..S3)
   *   HOLE  : [0x08080000, 0x08100000) (512 KB unimplemented physical gap!)
   *   Bank 2: [0x08100000, 0x08180000) (512 KB, S0..S3)
   */
  const uint64_t fw_start = FLASH_B1_BASE;
  const uint64_t fw_end   = UINT64_C(0x08040000);
  const uint64_t b2_end   = FLASH_B2_BASE + BANK_512K; /* 0x08180000 */
  uint32_t bank = 0u;
  uint32_t sec  = 0u;

  /* Valid Bank 1 Sector 3 (0x08060000) & Bank 2 Sector 3 (0x08160000) */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K,
      FLASH_B1_BASE, b2_end, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08060000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K,
      FLASH_B1_BASE, b2_end, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08160000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  /* Inside physical hole: 0x08080000 and 0x080E0000 MUST be rejected */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K,
      FLASH_B1_BASE, b2_end, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08080000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K,
      FLASH_B1_BASE, b2_end, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x080E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  /* Spanning from Bank 1 S3 across the hole into Bank 2 S0 MUST be rejected */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K,
      FLASH_B1_BASE, b2_end, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08060000), UINT64_C(0x000C0000)) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  /* Past Bank 2 end (0x08180000) MUST be rejected */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x08180000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  /* addr_to_bank_sector must return false for addresses inside the hole */
  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K, SECTOR_128K,
      UINT64_C(0x08080000), &bank, &sec));
  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K, SECTOR_128K,
      UINT64_C(0x080FFFFF), &bank, &sec));
  TEST_CHECK(stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_512K, SECTOR_128K,
      UINT64_C(0x08160000), &bank, &sec) && bank == 2u && sec == 3u);

  /* Strong linker symbol clamping: even if hardware Bank 2 has 0x081E0000,
   * tightening __os_flash_end to 0x081E0000 must reject 0x081E0000..0x08200000!
   */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x081E0000), SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x081E0000), SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x081C0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  /* Contiguous 2 MB Dual-Bank spanning Bank 1 S7 -> Bank 2 S0 (both outside fw) passes */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      UINT64_C(0x080E0000), (uint64_t)SECTOR_128K * 2u) == STM32H7_IFLASH_GEOM_OK);

  return 0;
}

static int test_sector0_and_bad_args(void)
{
  const uint64_t fw_start = UINT64_C(0x08020000);
  const uint64_t fw_end   = UINT64_C(0x08040000);

  /* Sector 0 ban even if fw_start were moved to Sector 1 */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      fw_start, fw_end,
      FLASH_B1_BASE, SECTOR_128K) == STM32H7_IFLASH_GEOM_SECTOR0_BANNED);

  /* 64-bit wrap-around on region_base + region_size */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_MAX - UINT64_C(0xFFFF), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  /* 32-bit wrap-like address 0xFFFFFF00 + 0x20000 (unaligned + out of flash) */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0xFFFFFF00), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  /* Zero size, unaligned base, unaligned size, bad sector_bytes, bad bank_size */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), 0u) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E1000), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), UINT64_C(0x00010000)) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, 0u,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, UINT32_C(0x00030000),
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, UINT64_C(0x00010000),
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  /* Dual-bank with bank2 overlapping bank1 */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, UINT64_C(0x08080000), BANK_1M,
      FLASH_B1_BASE, FLASH_2M_END, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_BAD_ARGS);

  /* Inverted linker_flash_base/end */
  TEST_CHECK(stm32h7_iflash_validate_region(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_2M_END, FLASH_B1_BASE, SECTOR_128K,
      FLASH_B1_BASE, fw_end,
      UINT64_C(0x081E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  return 0;
}

static int test_bank_sector_mapping(void)
{
  uint32_t s;
  uint32_t bank = 0u;
  uint32_t sec  = 0u;

  /* 1. H743 2 MB Dual-Bank: all 16 sectors (Bank 1 S0..S7 + Bank 2 S0..S7) */
  for (s = 0u; s < 8u; s++)
    {
      uint64_t b1_start = FLASH_B1_BASE + (uint64_t)s * SECTOR_128K;
      uint64_t b1_last  = b1_start + SECTOR_128K - 1u;
      uint64_t b2_start = FLASH_B2_BASE + (uint64_t)s * SECTOR_128K;
      uint64_t b2_last  = b2_start + SECTOR_128K - 1u;

      TEST_CHECK(stm32h7_iflash_addr_to_bank_sector(
          true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
          b1_start, &bank, &sec));
      TEST_CHECK(bank == 1u && sec == s);

      TEST_CHECK(stm32h7_iflash_addr_to_bank_sector(
          true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
          b1_last, &bank, &sec));
      TEST_CHECK(bank == 1u && sec == s);

      TEST_CHECK(stm32h7_iflash_addr_to_bank_sector(
          true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
          b2_start, &bank, &sec));
      TEST_CHECK(bank == 2u && sec == s);

      TEST_CHECK(stm32h7_iflash_addr_to_bank_sector(
          true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
          b2_last, &bank, &sec));
      TEST_CHECK(bank == 2u && sec == s);
    }

  /* Out-of-bounds below Bank 1 and above Bank 2 */
  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
      FLASH_B1_BASE - 1u, &bank, &sec));
  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
      FLASH_2M_END, &bank, &sec));

  /* 2. H723 1 MB Single-Bank: 8 sectors (Bank 1 S0..S7), Bank 2 base rejected */
  for (s = 0u; s < 8u; s++)
    {
      uint64_t addr = FLASH_B1_BASE + (uint64_t)s * SECTOR_128K;
      TEST_CHECK(stm32h7_iflash_addr_to_bank_sector(
          false, FLASH_B1_BASE, 0u, BANK_1M, SECTOR_128K,
          addr, &bank, &sec));
      TEST_CHECK(bank == 1u && sec == s);
    }

  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      false, FLASH_B1_BASE, 0u, BANK_1M, SECTOR_128K,
      FLASH_B2_BASE, &bank, &sec));

  /* H723 Single-Bank validate_region accepts Bank 1 S7 (0x080E0000) & rejects 0x08100000 */
  TEST_CHECK(stm32h7_iflash_validate_region(
      false, FLASH_B1_BASE, 0u, BANK_1M,
      FLASH_B1_BASE, FLASH_1M_END, SECTOR_128K,
      FLASH_B1_BASE, UINT64_C(0x080A0000),
      UINT64_C(0x080E0000), SECTOR_128K) == STM32H7_IFLASH_GEOM_OK);

  TEST_CHECK(stm32h7_iflash_validate_region(
      false, FLASH_B1_BASE, 0u, BANK_1M,
      FLASH_B1_BASE, FLASH_1M_END, SECTOR_128K,
      FLASH_B1_BASE, UINT64_C(0x080A0000),
      FLASH_B2_BASE, SECTOR_128K) == STM32H7_IFLASH_GEOM_OUT_OF_FLASH);

  /* NULL output pointers rejected cleanly */
  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
      UINT64_C(0x081E0000), NULL, &sec));
  TEST_CHECK(!stm32h7_iflash_addr_to_bank_sector(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M, SECTOR_128K,
      UINT64_C(0x081E0000), &bank, NULL));

  return 0;
}

static int test_same_bank_detection(void)
{
  /* H743 Dual-Bank: firmware fits in Bank 1 [0x08000000, 0x080A0000) */
  TEST_CHECK(!stm32h7_iflash_addr_is_same_bank_as_fw(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x080A0000), UINT64_C(0x081E0000)));
  TEST_CHECK(stm32h7_iflash_addr_is_same_bank_as_fw(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x080A0000), UINT64_C(0x080E0000)));

  /* H743 Dual-Bank: firmware > 1 MB spills into Bank 2 [0x08000000, 0x08120000) */
  TEST_CHECK(stm32h7_iflash_addr_is_same_bank_as_fw(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x08120000), UINT64_C(0x081E0000)));
  TEST_CHECK(stm32h7_iflash_addr_is_same_bank_as_fw(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x08120000), UINT64_C(0x080E0000)));

  /* H723 Single-Bank: ALWAYS same bank (true) */
  TEST_CHECK(stm32h7_iflash_addr_is_same_bank_as_fw(
      false, FLASH_B1_BASE, 0u, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x080A0000), UINT64_C(0x080E0000)));

  /* Out-of-window address conservatively returns true (fail-safe IRQ save) */
  TEST_CHECK(stm32h7_iflash_addr_is_same_bank_as_fw(
      true, FLASH_B1_BASE, FLASH_B2_BASE, BANK_1M,
      FLASH_B1_BASE, UINT64_C(0x080A0000), UINT64_C(0x08300000)));

  return 0;
}

static int test_ecc_word_alignment_and_blank(void)
{
  uint8_t word[ECC_WORD_32B];
  const uint32_t bad_vals[] = { 1u, 4u, 16u, 31u, 33u, 63u, 65u };
  size_t i;

  /* Valid 32 B aligned spans */
  TEST_CHECK(stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, 0u, 0u));
  TEST_CHECK(stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, 0u, 32u));
  TEST_CHECK(stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, 32u, 64u));
  TEST_CHECK(stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, 0u, SECTOR_128K));
  TEST_CHECK(stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, SECTOR_128K, 0u));
  TEST_CHECK(stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, SECTOR_128K - 32u, 32u));

  /* Unaligned offset or length MUST fail */
  for (i = 0u; i < sizeof(bad_vals) / sizeof(bad_vals[0]); i++)
    {
      TEST_CHECK(!stm32h7_iflash_validate_write_span(
          SECTOR_128K, ECC_WORD_32B, bad_vals[i], 32u));
      TEST_CHECK(!stm32h7_iflash_validate_write_span(
          SECTOR_128K, ECC_WORD_32B, 0u, bad_vals[i]));
    }

  /* Out-of-bounds, 64-bit wrap-around, bad word_bytes */
  TEST_CHECK(!stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, SECTOR_128K, 32u));
  TEST_CHECK(!stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, SECTOR_128K - 32u, 64u));
  TEST_CHECK(!stm32h7_iflash_validate_write_span(SECTOR_128K, ECC_WORD_32B, UINT64_MAX - 16u, 32u));
  TEST_CHECK(!stm32h7_iflash_validate_write_span(SECTOR_128K, 0u, 0u, 32u));
  TEST_CHECK(!stm32h7_iflash_validate_write_span(SECTOR_128K, 24u, 0u, 24u));

  /* All-0xFF blank verification */
  memset(word, 0xFF, sizeof(word));
  TEST_CHECK(stm32h7_iflash_is_erased_word(word, ECC_WORD_32B));

  /* Any single bit cleared at byte 0, 15, or 31 MUST fail */
  word[0] = 0xFEu;
  TEST_CHECK(!stm32h7_iflash_is_erased_word(word, ECC_WORD_32B));
  word[0] = 0xFFu;

  word[15] = 0x7Fu;
  TEST_CHECK(!stm32h7_iflash_is_erased_word(word, ECC_WORD_32B));
  word[15] = 0xFFu;

  word[31] = 0xDFu;
  TEST_CHECK(!stm32h7_iflash_is_erased_word(word, ECC_WORD_32B));
  word[31] = 0xFFu;

  /* NULL / 0 length rejected cleanly */
  TEST_CHECK(!stm32h7_iflash_is_erased_word(NULL, ECC_WORD_32B));
  TEST_CHECK(!stm32h7_iflash_is_erased_word(word, 0u));

  return 0;
}

int main(void)
{
  if (test_regions_overlap() != 0)
    {
      return 1;
    }

  if (test_fw_overlap_and_overflow_guards() != 0)
    {
      return 1;
    }

  if (test_1mb_dual_bank_hole_and_linker_clamp() != 0)
    {
      return 1;
    }

  if (test_sector0_and_bad_args() != 0)
    {
      return 1;
    }

  if (test_bank_sector_mapping() != 0)
    {
      return 1;
    }

  if (test_same_bank_detection() != 0)
    {
      return 1;
    }

  if (test_ecc_word_alignment_and_blank() != 0)
    {
      return 1;
    }

  printf("test_internal_flash_geom: PASS\n");
  return 0;
}
