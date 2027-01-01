#include <drivers/typed/arch/armv7m/mpu_range_eval.h>
#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/irq.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d) last_boot_err='%s'\n", \
                  #cond, __FILE__, __LINE__, \
                  os_platform_last_boot_error() ? os_platform_last_boot_error() : ""); \
          return 1; \
        } \
    } \
  while (0)

/* =========================================================================
 * Minimal Big-Endian ICS FDT Builder (with CRC32)
 * ========================================================================= */

#define FDT_MAGIC      UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

typedef struct fdt_builder
{
  uint8_t  struct_buf[1024];
  uint32_t struct_len;
  char     str_buf[256];
  uint32_t str_len;
  uint32_t crc_sblk_off;
} fdt_builder;

static void put_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t fb_add_str(fdt_builder *fb, const char *s)
{
  uint32_t off = 0u;
  size_t slen = strlen(s) + 1u;

  while (off < fb->str_len)
    {
      if (strcmp(fb->str_buf + off, s) == 0)
        {
          return off;
        }
      off += (uint32_t)(strlen(fb->str_buf + off) + 1u);
    }
  off = fb->str_len;
  memcpy(fb->str_buf + off, s, slen);
  fb->str_len += (uint32_t)slen;
  return off;
}

static void fb_u32(fdt_builder *fb, uint32_t v)
{
  put_be32(fb->struct_buf + fb->struct_len, v);
  fb->struct_len += 4u;
}

static void fb_begin(fdt_builder *fb, const char *name)
{
  size_t len = strlen(name) + 1u;
  size_t padded = (len + 3u) & ~(size_t)3u;

  fb_u32(fb, FDT_BEGIN_NODE);
  memset(fb->struct_buf + fb->struct_len, 0, padded);
  memcpy(fb->struct_buf + fb->struct_len, name, len);
  fb->struct_len += (uint32_t)padded;
}

static void fb_end(fdt_builder *fb)
{
  fb_u32(fb, FDT_END_NODE);
}

static void fb_prop_raw(fdt_builder *fb,
                        const char *name,
                        const void *data,
                        uint32_t len)
{
  uint32_t nameoff = fb_add_str(fb, name);
  uint32_t padded = (len + 3u) & ~UINT32_C(3);

  fb_u32(fb, FDT_PROP);
  fb_u32(fb, len);
  fb_u32(fb, nameoff);
  if (padded > 0u)
    {
      memset(fb->struct_buf + fb->struct_len, 0, padded);
      if (len > 0u && data != NULL)
        {
          memcpy(fb->struct_buf + fb->struct_len, data, len);
        }
      fb->struct_len += padded;
    }
}

static void fb_prop_str(fdt_builder *fb, const char *name, const char *val)
{
  fb_prop_raw(fb, name, val, (uint32_t)(strlen(val) + 1u));
}

static void fb_prop_u32(fdt_builder *fb, const char *name, uint32_t val)
{
  uint8_t be[4];

  put_be32(be, val);
  fb_prop_raw(fb, name, be, 4u);
}

static uint32_t build_minimal_dtb(uint8_t *out, uint32_t cap)
{
  static const uint8_t k_zero_fp[OS_DTB_FINGERPRINT_BYTES] = { 0u };
  fdt_builder fb;
  uint32_t off_mem_rsvmap = 40u;
  uint32_t off_dt_struct = 56u;
  uint32_t off_dt_strings;
  uint32_t total;
  uint32_t crc_off;
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;

  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_sblk_off = fb.struct_len + 12u;
  fb_prop_u32(&fb, "crc32", 0u);
  fb_prop_raw(&fb, "firmware-fingerprint", k_zero_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&fb, "board", "chainload-test-board");
  fb_begin(&fb, "chosen");
  fb_end(&fb);
  fb_begin(&fb, "aliases");
  fb_end(&fb);
  fb_begin(&fb, "providers");
    fb_prop_u32(&fb, "count", 0u);
  fb_end(&fb);
  fb_begin(&fb, "devices");
    fb_prop_u32(&fb, "count", 0u);
  fb_end(&fb);
  fb_end(&fb);
  fb_u32(&fb, FDT_END);

  off_dt_strings = off_dt_struct + fb.struct_len;
  total = off_dt_strings + fb.str_len;
  if (total > cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  put_be32(out + 0u, FDT_MAGIC);
  put_be32(out + 4u, total);
  put_be32(out + 8u, off_dt_struct);
  put_be32(out + 12u, off_dt_strings);
  put_be32(out + 16u, off_mem_rsvmap);
  put_be32(out + 20u, 17u);
  put_be32(out + 24u, 16u);
  put_be32(out + 28u, 0u);
  put_be32(out + 32u, fb.str_len);
  put_be32(out + 36u, fb.struct_len);
  memcpy(out + off_dt_struct, fb.struct_buf, fb.struct_len);
  memcpy(out + off_dt_strings, fb.str_buf, fb.str_len);

  crc_off = off_dt_struct + fb.crc_sblk_off;
  for (i = 0u; i < total; i++)
    {
      uint32_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : out[i];
      int bit;
      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320))
                                 : (crc >> 1);
        }
    }
  put_be32(out + crc_off, crc ^ UINT32_C(0xFFFFFFFF));
  return total;
}

/* =========================================================================
 * Trace & Mock Callbacks
 * ========================================================================= */

typedef enum trace_event
{
  EV_VALIDATE        = 1,
  EV_EARLY_RETIRE    = 2,
  EV_CONSOLE_QUIESCE = 3,
  EV_JUMP            = 4,
  EV_FAMILY_RESET    = 5,
  EV_CONSOLE_HANDOFF = 6
} trace_event;

static trace_event g_trace[32];
static uint32_t    g_trace_len;

static os_result   g_validate_result = OS_RESULT_OK;
static uintptr_t   g_last_validate_base;
static const os_memory_window *g_last_validate_windows;
static uint32_t    g_last_validate_count;
static uintptr_t   g_last_jump_base;
static uint32_t    g_quiesce_calls;
static uint32_t    g_early_retire_calls;
static uint32_t    g_jump_calls;

static void record_ev(trace_event ev)
{
  if (g_trace_len < (uint32_t)(sizeof(g_trace) / sizeof(g_trace[0])))
    {
      g_trace[g_trace_len++] = ev;
    }
}

static void reset_trace(void)
{
  memset(g_trace, 0, sizeof(g_trace));
  g_trace_len = 0u;
  g_last_validate_base = 0u;
  g_last_validate_windows = NULL;
  g_last_validate_count = 0u;
  g_last_jump_base = 0u;
  g_quiesce_calls = 0u;
  g_early_retire_calls = 0u;
  g_jump_calls = 0u;
}

static os_result mock_validate(uintptr_t image_base,
                               const os_memory_window *windows,
                               uint32_t window_count)
{
  record_ev(EV_VALIDATE);
  g_last_validate_base = image_base;
  g_last_validate_windows = windows;
  g_last_validate_count = window_count;
  return g_validate_result;
}

static void mock_jump(uintptr_t image_base)
{
  record_ev(EV_JUMP);
  g_last_jump_base = image_base;
  g_jump_calls++;
}

static void mock_early_retire(void)
{
  record_ev(EV_EARLY_RETIRE);
  g_early_retire_calls++;
}

static os_result mock_console_handoff(void)
{
  record_ev(EV_CONSOLE_HANDOFF);
  return OS_RESULT_OK;
}

static void mock_console_quiesce(void)
{
  record_ev(EV_CONSOLE_QUIESCE);
  g_quiesce_calls++;
}

static void mock_family_reset(void)
{
  record_ev(EV_FAMILY_RESET);
}

static const os_platform_chainload_ops g_mock_chainload_ops =
{
  .validate = mock_validate,
  .jump     = mock_jump
};

static const os_platform_chainload_ops g_missing_validate_ops =
{
  .validate = NULL,
  .jump     = mock_jump
};

static const os_platform_chainload_ops g_missing_jump_ops =
{
  .validate = mock_validate,
  .jump     = NULL
};

static const os_platform_console_ops g_mock_console_ops =
{
  .handoff = mock_console_handoff,
  .quiesce = mock_console_quiesce
};

static const os_memory_window g_test_windows[2] =
{
  {
    .name = "flash",
    .cpu_base = (uintptr_t)0x08000000u,
    .dma_base = (uintptr_t)0x08000000u,
    .size = 0x00100000u,
    .master_mask = 0u,
    .access = (uint8_t)(OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE),
    .cache_policy = OS_CACHE_POLICY_NONE,
    .cache_line_bytes = 0u
  },
  {
    .name = "sram",
    .cpu_base = (uintptr_t)0x20000000u,
    .dma_base = (uintptr_t)0x20000000u,
    .size = 0x00020000u,
    .master_mask = 0u,
    .access = (uint8_t)OS_MEMORY_ACCESS_RW,
    .cache_policy = OS_CACHE_POLICY_NONE,
    .cache_line_bytes = 0u
  }
};

static const os_family_entry g_test_families[1] =
{
  {
    .name = "mock-fam",
    .family = OS_FAMILY_UART,
    .reset = mock_family_reset
  }
};

static uint32_t make_rasr(uint8_t size_field, uint8_t ap, uint8_t srd, bool en)
{
  return (en ? UINT32_C(1) : UINT32_C(0)) |
         ((uint32_t)(size_field & 0x1Fu) << 1u) |
         ((uint32_t)srd << 8u) |
         ((uint32_t)(ap & 7u) << 24u);
}

static int test_mpu_range_accessible(void)
{
  armv7m_mpu_region_desc regs[ARMV7M_MPU_MAX_REGIONS];

  /* Arch/none stub overflow checks */
  TEST_CHECK(!os_platform_mem_range_accessible(0x1000u, 0u, false));
  TEST_CHECK(!os_platform_mem_range_accessible(UINTPTR_MAX - 3u, 8u, false));
  TEST_CHECK(os_platform_mem_range_accessible(0x20000000u, 64u, true));

  /* Setup H723-like MPU table:
   *   MPU[0]: 0x00000000..4GB   SIZE=31 AP=0 (catch-all fault)
   *   MPU[1]: 0x08000000..1MB   SIZE=19 AP=5 (internal Flash P:RO)
   *   MPU[2]: 0x24000000..512KB SIZE=18 AP=3 (AXI SRAM P:RW)
   *   MPU[15]: 0x080F9000..1KB  SIZE=9  AP=0 (interior VAC blob hole)
   */
  memset(regs, 0, sizeof(regs));
  armv7m_mpu_decode_region(UINT32_C(0x00000000),
                           make_rasr(31u, 0u, 0u, true), &regs[0]);
  armv7m_mpu_decode_region(UINT32_C(0x08000000),
                           make_rasr(19u, 5u, 0u, true), &regs[1]);
  armv7m_mpu_decode_region(UINT32_C(0x24000000),
                           make_rasr(18u, 3u, 0u, true), &regs[2]);
  armv7m_mpu_decode_region(UINT32_C(0x080F9000),
                           make_rasr(9u, 0u, 0u, true), &regs[15]);

  /* Null page guard & Flash interior VAC hole */
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x00000000u, 4u, false,
                                               true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x080F8000u, 0x2000u, false,
                                               true, false, regs, 16u));
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x080F8000u, 0x1000u, false,
                                              true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x080F8000u, 0x1000u, true,
                                               true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x080F9000u, 0x400u, false,
                                               true, false, regs, 16u));
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x080F9400u, 0xC00u, false,
                                              true, false, regs, 16u));

  /* AXI SRAM RW ok, 4 bytes past end fails on catch-all MPU[0] */
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x24000000u, 0x80000u, true,
                                              true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x24000000u, 0x80004u, false,
                                               true, false, regs, 16u));

  /* System PPB [0xE0000000, 0xE0100000) bypasses MPU; straddling rejected */
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0xE000ED00u, 0x100u, true,
                                              true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0xDFFFFFFCu, 8u, false,
                                               true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0xE00FFFFCu, 8u, false,
                                               true, false, regs, 16u));

  /* Top of 32-bit space & wraparound */
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0xFFFFFFFCu, 4u, false,
                                               true, false, regs, 16u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0xFFFFFFFCu, 8u, false,
                                               true, false, regs, 16u));
  armv7m_mpu_decode_region(UINT32_C(0x00000000),
                           make_rasr(31u, 3u, 0u, true), &regs[0]);
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0xFFFFFFFCu, 4u, true,
                                              true, false, regs, 16u));

  /* Subregion disable (SRD) holes on matched and higher-priority regions */
  memset(regs, 0, sizeof(regs));
  armv7m_mpu_decode_region(UINT32_C(0x20000000),
                           make_rasr(15u, 3u, 0x04u, true), &regs[0]); /* SR2 off */
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x20000000u, 0x4000u, true,
                                              true, false, regs, 2u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x20000000u, 0x8000u, false,
                                               true, false, regs, 2u));
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x20000000u, 0x8000u, true,
                                              true, true, regs, 2u));

  /* Higher-priority AP=0 region active only in subregion 3 (SRD=0xF7) */
  memset(regs, 0, sizeof(regs));
  armv7m_mpu_decode_region(UINT32_C(0x20000000),
                           make_rasr(15u, 3u, 0u, true), &regs[0]);
  armv7m_mpu_decode_region(UINT32_C(0x20000000),
                           make_rasr(15u, 0u, 0xF7u, true), &regs[1]);
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x20000000u, 0x10000u, false,
                                               true, false, regs, 2u));
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x20000000u, 0x6000u, true,
                                              true, false, regs, 2u));
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x20008000u, 0x8000u, true,
                                              true, false, regs, 2u));

  /* Region < 256B (SIZE=4, 32B) ignores SRD=0xFF; AP=4 reserved denied */
  memset(regs, 0, sizeof(regs));
  armv7m_mpu_decode_region(UINT32_C(0x20000000),
                           make_rasr(4u, 0u, 0xFFu, true), &regs[0]);
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x20000000u, 32u, false,
                                               true, true, regs, 1u));
  armv7m_mpu_decode_region(UINT32_C(0x20000000),
                           make_rasr(10u, 4u, 0u, true), &regs[0]);
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0x20000000u, 32u, false,
                                               true, true, regs, 1u));

  /* MPU disabled allows normal ranges, still rejects straddling PPB / zero */
  TEST_CHECK(armv7m_mpu_eval_range_accessible(0x00000000u, 64u, true,
                                              false, false, NULL, 0u));
  TEST_CHECK(!armv7m_mpu_eval_range_accessible(0xDFFFFFFCu, 8u, false,
                                               false, false, NULL, 0u));
  return 0;
}

int main(void)
{
  uint8_t dtb_blob[1024];
  uint32_t dtb_len;
  os_platform_boot_desc bd;
  os_result res;
  const uintptr_t target_base = (uintptr_t)0x08040000u;

  dtb_len = build_minimal_dtb(dtb_blob, (uint32_t)sizeof(dtb_blob));
  TEST_CHECK(dtb_len > 40u);

  memset(&bd, 0, sizeof(bd));
  bd.families = g_test_families;
  bd.family_count = 1u;
  bd.memory_windows = g_test_windows;
  bd.memory_window_count = 2u;
  bd.default_dtb = dtb_blob;
  bd.default_dtb_size = dtb_len;

  /* Clean slate */
  os_platform_set_console_ops(NULL);
  os_platform_set_early_retire_hook(NULL);
  os_platform_set_chainload_ops(NULL);
  os_platform_reset();

  /* 1. Default arch/none backend -> OS_UNSUPPORTED and chainload_valid == false */
  TEST_CHECK(os_platform_arch_default_chainload_ops() == NULL);
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  res = os_platform_chainload(target_base);
  TEST_CHECK(res.code == OS_UNSUPPORTED);

  TEST_CHECK(os_platform_boot(dtb_blob, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  res = os_platform_chainload(target_base);
  TEST_CHECK(res.code == OS_UNSUPPORTED);

  /* Partial ops missing validate or jump also fail closed with OS_UNSUPPORTED */
  os_platform_set_chainload_ops(&g_missing_validate_ops);
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  TEST_CHECK(os_platform_chainload(target_base).code == OS_UNSUPPORTED);
  os_platform_set_chainload_ops(&g_missing_jump_ops);
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  TEST_CHECK(os_platform_chainload(target_base).code == OS_UNSUPPORTED);

  /* 2. Unbooted platform -> OS_UNAVAILABLE, zero side effects */
  os_platform_reset();
  os_platform_set_chainload_ops(&g_mock_chainload_ops);
  os_platform_set_console_ops(&g_mock_console_ops);
  os_platform_set_early_retire_hook(mock_early_retire);
  reset_trace();
  g_validate_result = OS_RESULT_OK;

  TEST_CHECK(!os_platform_chainload_valid(target_base));
  res = os_platform_chainload(target_base);
  TEST_CHECK(res.code == OS_UNAVAILABLE);
  TEST_CHECK(g_trace_len == 0u);
  TEST_CHECK(g_early_retire_calls == 0u);
  TEST_CHECK(g_quiesce_calls == 0u);
  TEST_CHECK(g_jump_calls == 0u);

  /* ISR / bad thread context -> OS_INVALID_CONTEXT */
  g_host_in_isr = true;
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  TEST_CHECK(os_platform_chainload(target_base).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Boot platform (with windows) */
  TEST_CHECK(os_platform_boot_late(dtb_blob, dtb_len, &bd).code == OS_OK);

  /* 3. Invalid image -> reversible failure, zero retire/quiesce/jump, not latched busy */
  reset_trace();
  g_validate_result = os_plat_res(OS_INVALID_ARGUMENT);
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  TEST_CHECK(g_trace_len == 1u);
  TEST_CHECK(g_trace[0] == EV_VALIDATE);
  TEST_CHECK(g_last_validate_base == target_base);
  TEST_CHECK(g_last_validate_windows == g_test_windows);
  TEST_CHECK(g_last_validate_count == 2u);

  reset_trace();
  res = os_platform_chainload(target_base);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(g_trace_len == 1u);
  TEST_CHECK(g_trace[0] == EV_VALIDATE);
  TEST_CHECK(g_early_retire_calls == 0u);
  TEST_CHECK(g_quiesce_calls == 0u);
  TEST_CHECK(g_jump_calls == 0u);

  /* Verify g_boot_running was released (subsequent valid check succeeds) */
  g_validate_result = OS_RESULT_OK;
  TEST_CHECK(os_platform_chainload_valid(target_base));

  /* 4. Valid image -> exact sequence: validate -> early_retire -> console_quiesce -> jump */
  reset_trace();
  g_validate_result = OS_RESULT_OK;
  res = os_platform_chainload(target_base);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_trace_len == 4u);
  TEST_CHECK(g_trace[0] == EV_VALIDATE);
  TEST_CHECK(g_trace[1] == EV_EARLY_RETIRE);
  TEST_CHECK(g_trace[2] == EV_CONSOLE_QUIESCE);
  TEST_CHECK(g_trace[3] == EV_JUMP);
  TEST_CHECK(g_last_validate_base == target_base);
  TEST_CHECK(g_last_validate_windows == g_test_windows);
  TEST_CHECK(g_last_validate_count == 2u);
  TEST_CHECK(g_last_jump_base == target_base);
  TEST_CHECK(g_early_retire_calls == 1u);
  TEST_CHECK(g_quiesce_calls == 1u);
  TEST_CHECK(g_jump_calls == 1u);

  /* On Host mock, g_boot_running is released after jump returns */
  TEST_CHECK(os_platform_chainload_valid(target_base));

  /* 5. Symmetric console quiesce during os_platform_reset() AND hot re-boot teardown */
  reset_trace();
  os_platform_reset();
  TEST_CHECK(g_quiesce_calls == 1u);
  TEST_CHECK(g_trace_len == 2u);
  TEST_CHECK(g_trace[0] == EV_CONSOLE_QUIESCE);
  TEST_CHECK(g_trace[1] == EV_FAMILY_RESET);

  /* Boot again, then hot re-boot over active boot -> teardown runs console_quiesce -> family_reset */
  reset_trace();
  TEST_CHECK(os_platform_boot(dtb_blob, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_quiesce_calls == 0u);

  reset_trace();
  TEST_CHECK(os_platform_boot(dtb_blob, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_quiesce_calls == 1u);
  TEST_CHECK(g_trace_len == 2u);
  TEST_CHECK(g_trace[0] == EV_CONSOLE_QUIESCE);
  TEST_CHECK(g_trace[1] == EV_FAMILY_RESET);

  /* Clearing override restores arch/none -> OS_UNSUPPORTED */
  os_platform_set_chainload_ops(NULL);
  TEST_CHECK(!os_platform_chainload_valid(target_base));
  TEST_CHECK(os_platform_chainload(target_base).code == OS_UNSUPPORTED);

  /* Cleanup */
  os_platform_set_console_ops(NULL);
  os_platform_set_early_retire_hook(NULL);
  os_platform_reset();

  if (test_mpu_range_accessible() != 0)
    {
      return 1;
    }

  printf("PASS: test_chainload\n");
  return 0;
}
