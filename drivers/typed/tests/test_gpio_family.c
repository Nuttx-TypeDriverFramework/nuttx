#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/wdog.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#include <drivers/typed/platform/platform_internal.h>
#include <host_fault_inject.h>

static os_gpio_dev *test_gpio_reg(const os_device_desc *dev, os_gpio_backend *hw)
{
  if (os_gpio_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }
  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}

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

typedef struct mock_gpio_hw
{
  os_gpio_backend base;
  os_gpio_dev    *line;
  spinlock_t      lock;
  bool            phys_high;
  uint32_t        irq_edge_mask;
  uint32_t        read_calls;
  uint32_t        write_calls;
  uint32_t        toggle_calls;
  uint32_t        set_irq_calls;
  uint32_t        shutdown_calls;
  volatile LONG   set_irq_inflight;
  volatile LONG   set_irq_max_inflight;
  bool            set_irq_yield;
  bool            fail_next_set_irq_none;
  bool            fail_next_shutdown;
} mock_gpio_hw;

static uint32_t mock_gpio_irq_mask(mock_gpio_hw *hw)
{
  uint32_t mask;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  mask = hw->irq_edge_mask;
  spin_unlock_irqrestore(&hw->lock, flags);
  return mask;
}

static os_result mock_read_phys(os_gpio_backend *b, bool *out_high)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->read_calls++;
  *out_high = hw->phys_high;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_write_phys(os_gpio_backend *b, bool high)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->write_calls++;
  hw->phys_high = high;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_toggle_phys(os_gpio_backend *b)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->toggle_calls++;
  hw->phys_high = !hw->phys_high;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_set_irq_edge(os_gpio_backend *b, uint32_t phys_edge_mask)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  LONG cur = InterlockedIncrement(&hw->set_irq_inflight);
  LONG prev_max;
  irqstate_t flags;

  do
    {
      prev_max = InterlockedCompareExchange(&hw->set_irq_max_inflight, 0, 0);
      if (cur <= prev_max)
        {
          break;
        }
    }
  while (InterlockedCompareExchange(&hw->set_irq_max_inflight, cur, prev_max) !=
         prev_max);

  if (hw->set_irq_yield)
    {
      SwitchToThread();
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->set_irq_calls++;
  if (phys_edge_mask == OS_GPIO_PHYS_EDGE_NONE && hw->fail_next_set_irq_none)
    {
      hw->fail_next_set_irq_none = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      InterlockedDecrement(&hw->set_irq_inflight);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  hw->irq_edge_mask = phys_edge_mask;
  spin_unlock_irqrestore(&hw->lock, flags);

  InterlockedDecrement(&hw->set_irq_inflight);
  return OS_RESULT_OK;
}

static os_result mock_shutdown(os_gpio_backend *b)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->shutdown_calls++;
  if (hw->fail_next_shutdown)
    {
      hw->fail_next_shutdown = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0u };
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_mock_ops_full =
{
  .read_phys    = mock_read_phys,
  .write_phys   = mock_write_phys,
  .toggle_phys  = mock_toggle_phys,
  .set_irq_edge = mock_set_irq_edge,
  .shutdown     = mock_shutdown
};

static const os_gpio_backend_ops g_mock_ops_no_toggle =
{
  .read_phys    = mock_read_phys,
  .write_phys   = mock_write_phys,
  .toggle_phys  = NULL,
  .set_irq_edge = NULL,
  .shutdown     = mock_shutdown
};

#define MOCK_GPIO_COUNT 6u

static os_gpio_dev             g_gpio_devs[MOCK_GPIO_COUNT];
static mock_gpio_hw            g_hw[MOCK_GPIO_COUNT];
static os_gpio_family_config_t g_fcfg[MOCK_GPIO_COUNT];
static os_device_desc          g_devs[MOCK_GPIO_COUNT];
static os_alias_entry          g_aliases[7];

static const char *const k_dev_names[MOCK_GPIO_COUNT] =
{
  "gpio_led",      /* 0: active-high output (with toggle_phys) */
  "gpio_rst",      /* 1: active-low output (without toggle_phys -> fallback) */
  "gpio_dip",      /* 2: input-only, no IRQ */
  "gpio_key",      /* 3: active-low input + IRQ + 25ms debounce */
  "gpio_irq_ah",   /* 4: active-high input + IRQ, 0ms debounce */
  "gpio_irq_al"    /* 5: active-low input + IRQ, 0ms debounce */
};

static int find_mock_idx(const char *name)
{
  uint32_t i;

  for (i = 0u; i < MOCK_GPIO_COUNT; i++)
    {
      if (strcmp(name, k_dev_names[i]) == 0)
        {
          return (int)i;
        }
    }
  return -1;
}

static os_result mock_gpio_probe(const os_device_desc *d, const uint8_t *c)
{
  int idx = find_mock_idx(d->name);
  (void)c;

  if (idx < 0)
    {
      return (os_result){ OS_NOT_FOUND, OS_DOMAIN_GPIO, 0u, 0u };
    }

  ((os_device_desc *)(uintptr_t)d)->family_config = (uint8_t *)&g_fcfg[idx];
  g_hw[idx].line = test_gpio_reg(d, &g_hw[idx].base);
  return g_hw[idx].line != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_GPIO, 0u, 0u };
}

static const os_driver g_mock_drv =
{
  .name = "mock_gpio",
  .probe = mock_gpio_probe,
  .hw_config_size = 0u,
  .hw_config_align = 1u,
  .priv_size = 0u,
  .priv_align = 0u,
  .exclusive_mmio_base = NULL,
  .flags = 0u
};

static const os_driver_entry g_drv_entries[1] =
{
  { .compatible = "test,gpio", .driver = &g_mock_drv, .family = OS_FAMILY_GPIO }
};

static const os_family_entry g_fam_entries[1] =
{
  {
    .name = "gpio",
    .family = OS_FAMILY_GPIO,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = 0u,
    .dev_pool = (uint8_t *)g_gpio_devs,
    .dev_align = _Alignof(os_gpio_dev),
    .dev_stride = sizeof(os_gpio_dev),
    .dev_capacity = MOCK_GPIO_COUNT,
    .reset = os_gpio_family_reset
  }
};

static int setup_mock_gpio_platform(void)
{
  static uint8_t blob[4096];
  static _Alignas(8) uint8_t arena[1024];
  static os_platform_boot_desc bd;
  uint8_t sblk[2048];
  size_t slen = 0u;
  uint32_t crc_sblk_off;
  uint32_t i;
  os_result boot_res;

  static const char strs[] =
    "board\0"                /* 0 */
    "count\0"                /* 6 */
    "led0\0"                 /* 12 */
    "phy_rst\0"              /* 17 */
    "dip0\0"                 /* 25 */
    "key0\0"                 /* 30 */
    "irq_ah\0"               /* 35 */
    "irq_al\0"               /* 42 */
    "phandle\0"              /* 49 */
    "compatible\0"           /* 57 */
    "family\0"               /* 68 */
    "init-level\0"           /* 75 */
    "format-version\0"       /* 86 */
    "crc32\0"                /* 101 */
    "firmware-fingerprint\0"; /* 107 (total 128) */
  size_t str_len = sizeof(strs) - 1u;

  os_platform_reset();

  for (i = 0u; i < MOCK_GPIO_COUNT; i++)
    {
      memset(&g_hw[i], 0, sizeof(g_hw[i]));
      spin_lock_init(&g_hw[i].lock);
      g_hw[i].base.ops = (i == 1u) ? &g_mock_ops_no_toggle : &g_mock_ops_full;
      memset(&g_fcfg[i], 0, sizeof(g_fcfg[i]));
    }

  /* 0: led0 - active-high push-pull output, initially INACTIVE (phys LOW) */
  g_fcfg[0].caps              = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT;
  g_fcfg[0].debounce_ms       = 0u;
  g_fcfg[0].initial_direction = OS_GPIO_DIR_OUTPUT;
  g_fcfg[0].initial_drive     = OS_GPIO_DRIVE_PUSH_PULL;
  g_fcfg[0].initial_pull      = OS_GPIO_PULL_NONE;
  g_fcfg[0].initial_level     = OS_GPIO_INACTIVE;
  g_fcfg[0].active_low        = false;
  g_hw[0].phys_high           = false;

  /* 1: phy_rst - active-low push-pull output, initially INACTIVE (phys HIGH) */
  g_fcfg[1].caps              = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT;
  g_fcfg[1].debounce_ms       = 0u;
  g_fcfg[1].initial_direction = OS_GPIO_DIR_OUTPUT;
  g_fcfg[1].initial_drive     = OS_GPIO_DRIVE_PUSH_PULL;
  g_fcfg[1].initial_pull      = OS_GPIO_PULL_NONE;
  g_fcfg[1].initial_level     = OS_GPIO_INACTIVE;
  g_fcfg[1].active_low        = true;
  g_hw[1].phys_high           = true;

  /* 2: dip0 - input-only, no IRQ */
  g_fcfg[2].caps              = OS_GPIO_CAP_INPUT;
  g_fcfg[2].debounce_ms       = 0u;
  g_fcfg[2].initial_direction = OS_GPIO_DIR_INPUT;
  g_fcfg[2].initial_drive     = OS_GPIO_DRIVE_PUSH_PULL;
  g_fcfg[2].initial_pull      = OS_GPIO_PULL_UP;
  g_fcfg[2].initial_level     = OS_GPIO_INACTIVE;
  g_fcfg[2].active_low        = false;
  g_hw[2].phys_high           = false;

  /* 3: key0 - active-low input + IRQ + 25ms debounce */
  g_fcfg[3].caps              = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  g_fcfg[3].debounce_ms       = 25u;
  g_fcfg[3].initial_direction = OS_GPIO_DIR_INPUT;
  g_fcfg[3].initial_drive     = OS_GPIO_DRIVE_PUSH_PULL;
  g_fcfg[3].initial_pull      = OS_GPIO_PULL_UP;
  g_fcfg[3].initial_level     = OS_GPIO_INACTIVE;
  g_fcfg[3].active_low        = true;
  g_hw[3].phys_high           = true;

  /* 4: irq_ah - active-high input + IRQ, 0ms debounce */
  g_fcfg[4].caps              = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  g_fcfg[4].debounce_ms       = 0u;
  g_fcfg[4].initial_direction = OS_GPIO_DIR_INPUT;
  g_fcfg[4].initial_drive     = OS_GPIO_DRIVE_PUSH_PULL;
  g_fcfg[4].initial_pull      = OS_GPIO_PULL_DOWN;
  g_fcfg[4].initial_level     = OS_GPIO_INACTIVE;
  g_fcfg[4].active_low        = false;
  g_hw[4].phys_high           = false;

  /* 5: irq_al - active-low input + IRQ, 0ms debounce */
  g_fcfg[5].caps              = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  g_fcfg[5].debounce_ms       = 0u;
  g_fcfg[5].initial_direction = OS_GPIO_DIR_INPUT;
  g_fcfg[5].initial_drive     = OS_GPIO_DRIVE_PUSH_PULL;
  g_fcfg[5].initial_pull      = OS_GPIO_PULL_UP;
  g_fcfg[5].initial_level     = OS_GPIO_INACTIVE;
  g_fcfg[5].active_low        = true;
  g_hw[5].phys_high           = true;

#define W32(v) \
  do { \
    sblk[slen]     = (uint8_t)((v) >> 24); \
    sblk[slen + 1] = (uint8_t)((v) >> 16); \
    sblk[slen + 2] = (uint8_t)((v) >> 8); \
    sblk[slen + 3] = (uint8_t)(v); \
    slen += 4u; \
  } while (0)
#define NODE(nm) \
  do { \
    size_t l = strlen(nm) + 1u; \
    W32(1u); \
    memcpy(sblk + slen, nm, l); \
    slen = (slen + l + 3u) & ~3u; \
  } while (0)
#define ENDN() W32(2u)
#define PU32(off, val) \
  do { W32(3u); W32(4u); W32(off); W32(val); } while (0)
#define PSTR(off, s) \
  do { \
    size_t l = strlen(s) + 1u; \
    W32(3u); W32((uint32_t)l); W32(off); \
    memcpy(sblk + slen, s, l); \
    slen = (slen + l + 3u) & ~3u; \
  } while (0)
#define PZERO(off, n) \
  do { W32(3u); W32((uint32_t)(n)); W32(off); slen += (((size_t)(n)) + 3u) & ~3u; } while (0)

  memset(sblk, 0, sizeof(sblk));
  NODE("");
  PU32(86u, OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(slen + 12u);
  PU32(101u, 0u);
  PZERO(107u, OS_DTB_FINGERPRINT_BYTES);
  PSTR(0u, "mock-gpio");
  NODE("chosen"); ENDN();
  NODE("aliases");
    PSTR(12u, "gpio_led");
    PSTR(17u, "gpio_rst");
    PSTR(25u, "gpio_dip");
    PSTR(30u, "gpio_key");
    PSTR(35u, "gpio_irq_ah");
    PSTR(42u, "gpio_irq_al");
  ENDN();
  NODE("providers"); PU32(6u, 0u); ENDN();
  NODE("devices"); PU32(6u, MOCK_GPIO_COUNT);
  for (i = 0u; i < MOCK_GPIO_COUNT; i++)
    {
      NODE(k_dev_names[i]);
        PU32(49u, i + 1u);
        PSTR(57u, "test,gpio");
        PSTR(68u, "gpio");
        PU32(75u, OS_INIT_LEVEL_SOC_INFRA);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
    }
  ENDN();
  ENDN();
  W32(9u);

#undef W32
#undef NODE
#undef ENDN
#undef PU32
#undef PSTR
#undef PZERO

  {
    uint32_t tot = 56u + (uint32_t)slen + (uint32_t)str_len;
    uint32_t crc_off = 56u + crc_sblk_off;
    uint32_t crc = UINT32_C(0xFFFFFFFF);

    TEST_CHECK(tot <= sizeof(blob));
    memset(blob, 0, tot);
#define WB32(p, v) \
  do { \
    (p)[0] = (uint8_t)((v) >> 24); \
    (p)[1] = (uint8_t)((v) >> 16); \
    (p)[2] = (uint8_t)((v) >> 8); \
    (p)[3] = (uint8_t)(v); \
  } while (0)
    WB32(blob + 0u, 0xd00dfeedu);
    WB32(blob + 4u, tot);
    WB32(blob + 8u, 56u);
    WB32(blob + 12u, 56u + (uint32_t)slen);
    WB32(blob + 16u, 40u);
    WB32(blob + 20u, 17u);
    WB32(blob + 24u, 16u);
    WB32(blob + 32u, (uint32_t)str_len);
    WB32(blob + 36u, (uint32_t)slen);
    memcpy(blob + 56u, sblk, slen);
    memcpy(blob + 56u + slen, strs, str_len);

    for (i = 0u; i < tot; i++)
      {
        uint8_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : blob[i];
        int bit;
        crc ^= b;
        for (bit = 0; bit < 8; bit++)
          {
            crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
          }
      }
    crc ^= UINT32_C(0xFFFFFFFF);
    WB32(blob + crc_off, crc);
#undef WB32

    g_aliases[0] = (os_alias_entry){ .alias = "led0",        .family = OS_FAMILY_GPIO, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[1] = (os_alias_entry){ .alias = "phy_rst",     .family = OS_FAMILY_GPIO, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[2] = (os_alias_entry){ .alias = "dip0",        .family = OS_FAMILY_GPIO, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[3] = (os_alias_entry){ .alias = "key0",        .family = OS_FAMILY_GPIO, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[4] = (os_alias_entry){ .alias = "irq_ah",      .family = OS_FAMILY_GPIO, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[5] = (os_alias_entry){ .alias = "irq_al",      .family = OS_FAMILY_GPIO, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[6] = (os_alias_entry){ .alias = "missing_opt", .family = OS_FAMILY_GPIO, .optional = true,  .target = NULL, .compatible = NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers            = g_drv_entries;
    bd.driver_count       = 1u;
    bd.families           = g_fam_entries;
    bd.family_count       = 1u;
    bd.devices            = g_devs;
    bd.device_capacity    = MOCK_GPIO_COUNT;
    bd.config_arena       = arena;
    bd.config_arena_bytes = sizeof(arena);
    bd.aliases            = g_aliases;
    bd.alias_count        = 7u;
    bd.system_clock_hz    = UINT64_C(550000000);

    boot_res = os_platform_boot(blob, tot, &bd);
    TEST_CHECK(boot_res.code == OS_OK);
  }

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 1: Open/close, open_path, open_device, single-session busy, stale gen
 * ------------------------------------------------------------------------ */
static int test_lifecycle_and_handles(void)
{
  static const os_gpio_alias k_led = { "led0", false };
  static const os_gpio_alias k_opt = { "missing_opt", true };
  static const os_gpio_alias k_req_missing = { "nonexistent_req", false };
  os_gpio h1 = OS_GPIO_INVALID;
  os_gpio h2 = OS_GPIO_INVALID;
  os_gpio_level lvl = OS_GPIO_ACTIVE;
  os_gpio_info info;
  os_gpio_state state;

  TEST_CHECK(setup_mock_gpio_platform() == 0);

  /* Invalid handles */
  TEST_CHECK(os_gpio_read(OS_GPIO_INVALID, &lvl).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_write(OS_GPIO_INVALID, OS_GPIO_ACTIVE).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_close(OS_GPIO_INVALID, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Missing optional vs required alias */
  TEST_CHECK(os_gpio_open(&k_opt, &h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_open(&k_req_missing, &h1).code == OS_INVALID_ARGUMENT);

  /* Open via alias */
  TEST_CHECK(os_gpio_open(&k_led, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u);

  /* Single session exclusivity across open, open_path, open_device */
  TEST_CHECK(os_gpio_open(&k_led, &h2).code == OS_BUSY);
  TEST_CHECK(h2.v == 0u);
  TEST_CHECK(os_gpio_open_path("/dev/typed/led0", &h2).code == OS_BUSY);
  TEST_CHECK(os_gpio_open_path("/dev/typed/gpio_led", &h2).code == OS_BUSY);
  TEST_CHECK(os_gpio_open_device(&g_devs[0], &h2).code == OS_BUSY);

  /* Close and verify stale generation rejection */
  TEST_CHECK(os_gpio_close(h1, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(g_hw[0].shutdown_calls == 1u);
  TEST_CHECK(os_gpio_read(h1, &lvl).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_write(h1, OS_GPIO_ACTIVE).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_toggle(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_get_info(h1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_get_state(h1, &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_abort(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Reopen via open_path (alias & device name) and verify generation advanced */
  TEST_CHECK(os_gpio_open_path("/dev/typed/led0", &h2).code == OS_OK);
  TEST_CHECK(h2.v != 0u && h2.v != h1.v);
  TEST_CHECK(os_gpio_read(h1, &lvl).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(1000)).code == OS_OK);

  TEST_CHECK(os_gpio_open_path("/dev/typed/gpio_led", &h2).code == OS_OK);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* Open via open_device directly */
  TEST_CHECK(os_gpio_open_device(&g_devs[0], &h2).code == OS_OK);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(1000)).code == OS_OK);

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 2: activeLow true/false read/write/toggle & toggle_phys fallback
 * ------------------------------------------------------------------------ */
static int test_polarity_and_io(void)
{
  static const os_gpio_alias k_led = { "led0", false };
  static const os_gpio_alias k_rst = { "phy_rst", false };
  os_gpio led = OS_GPIO_INVALID;
  os_gpio rst = OS_GPIO_INVALID;
  os_gpio_level lvl = OS_GPIO_INACTIVE;

  TEST_CHECK(setup_mock_gpio_platform() == 0);

  /* Active-high LED */
  TEST_CHECK(os_gpio_open(&k_led, &led).code == OS_OK);
  TEST_CHECK(os_gpio_read(led, &lvl).code == OS_OK);
  TEST_CHECK(lvl == OS_GPIO_INACTIVE && g_hw[0].phys_high == false);

  TEST_CHECK(os_gpio_write(led, OS_GPIO_ACTIVE).code == OS_OK);
  TEST_CHECK(g_hw[0].phys_high == true);
  TEST_CHECK(os_gpio_read(led, &lvl).code == OS_OK);
  TEST_CHECK(lvl == OS_GPIO_ACTIVE);

  TEST_CHECK(os_gpio_toggle(led).code == OS_OK);
  TEST_CHECK(g_hw[0].toggle_calls == 1u);
  TEST_CHECK(g_hw[0].phys_high == false);
  TEST_CHECK(os_gpio_read(led, &lvl).code == OS_OK);
  TEST_CHECK(lvl == OS_GPIO_INACTIVE);

  TEST_CHECK(os_gpio_write(led, (os_gpio_level)99u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_gpio_close(led, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* Active-low RESET pin (no toggle_phys -> exercises read+write fallback) */
  TEST_CHECK(os_gpio_open(&k_rst, &rst).code == OS_OK);
  TEST_CHECK(os_gpio_read(rst, &lvl).code == OS_OK);
  TEST_CHECK(lvl == OS_GPIO_INACTIVE && g_hw[1].phys_high == true);

  TEST_CHECK(os_gpio_write(rst, OS_GPIO_ACTIVE).code == OS_OK);
  TEST_CHECK(g_hw[1].phys_high == false);
  TEST_CHECK(os_gpio_read(rst, &lvl).code == OS_OK);
  TEST_CHECK(lvl == OS_GPIO_ACTIVE);

  TEST_CHECK(os_gpio_toggle(rst).code == OS_OK);
  TEST_CHECK(g_hw[1].phys_high == true);
  TEST_CHECK(os_gpio_read(rst, &lvl).code == OS_OK);
  TEST_CHECK(lvl == OS_GPIO_INACTIVE);

  TEST_CHECK(os_gpio_close(rst, OS_DEADLINE_MS(1000)).code == OS_OK);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 3: Capability guards, get_info vs get_state
 * ------------------------------------------------------------------------ */
static void dummy_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  (void)self;
  (void)ev;
}

static int test_caps_and_info_state(void)
{
  static const os_gpio_alias k_dip = { "dip0", false };
  static const os_gpio_alias k_key = { "key0", false };
  static const os_gpio_alias k_led = { "led0", false };
  os_gpio dip = OS_GPIO_INVALID;
  os_gpio key = OS_GPIO_INVALID;
  os_gpio led = OS_GPIO_INVALID;
  os_gpio_listener dummy = { .on_edge = dummy_on_edge };
  os_gpio_event ev;
  os_gpio_info info;
  os_gpio_state state;
  os_gpio_level lvl = OS_GPIO_INACTIVE;

  TEST_CHECK(setup_mock_gpio_platform() == 0);

  /* Input-only pin without IRQ */
  TEST_CHECK(os_gpio_open(&k_dip, &dip).code == OS_OK);
  TEST_CHECK(os_gpio_write(dip, OS_GPIO_ACTIVE).code == OS_PERMISSION_DENIED);
  TEST_CHECK(os_gpio_toggle(dip).code == OS_PERMISSION_DENIED);
  TEST_CHECK(os_gpio_set_listener(dip, &dummy, OS_GPIO_EDGE_ACTIVATE).code == OS_UNSUPPORTED);
  TEST_CHECK(os_gpio_wait_edge(dip, OS_GPIO_EDGE_ACTIVATE, &ev,
                               OS_DEADLINE_IMMEDIATE).code == OS_UNSUPPORTED);
  g_hw[2].phys_high = true;
  TEST_CHECK(os_gpio_read(dip, &lvl).code == OS_OK && lvl == OS_GPIO_ACTIVE);

  TEST_CHECK(os_gpio_get_info(dip, &info).code == OS_OK);
  TEST_CHECK(info.direction == OS_GPIO_DIR_INPUT);
  TEST_CHECK(info.pull == OS_GPIO_PULL_UP);
  TEST_CHECK(info.caps == OS_GPIO_CAP_INPUT);
  TEST_CHECK(info.debounce_ms == 0u);
  TEST_CHECK(info.active_low == false);

  TEST_CHECK(os_gpio_get_state(dip, &state).code == OS_OK);
  TEST_CHECK(state.edge_count == 0u);
  TEST_CHECK(os_gpio_close(dip, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* Output pin without IRQ */
  TEST_CHECK(os_gpio_open(&k_led, &led).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(led, &dummy, OS_GPIO_EDGE_BOTH).code == OS_UNSUPPORTED);
  TEST_CHECK(os_gpio_wait_edge(led, OS_GPIO_EDGE_BOTH, &ev,
                               OS_DEADLINE_IMMEDIATE).code == OS_UNSUPPORTED);
  TEST_CHECK(os_gpio_close(led, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* Button pin static info */
  TEST_CHECK(os_gpio_open(&k_key, &key).code == OS_OK);
  TEST_CHECK(os_gpio_get_info(key, &info).code == OS_OK);
  TEST_CHECK(info.direction == OS_GPIO_DIR_INPUT);
  TEST_CHECK(info.pull == OS_GPIO_PULL_UP);
  TEST_CHECK(info.caps == (OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ));
  TEST_CHECK(info.debounce_ms == 25u);
  TEST_CHECK(info.active_low == true);
  TEST_CHECK(os_gpio_close(key, OS_DEADLINE_MS(1000)).code == OS_OK);

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 4: Logical-to-physical edge mapping & listener|wait union
 * ------------------------------------------------------------------------ */
typedef struct capture_listener
{
  os_gpio_listener base;
  uint32_t         count;
  os_gpio_event    last;
} capture_listener;

static void capture_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  capture_listener *cl = OS_CONTAINER_OF(self, capture_listener, base);
  cl->count++;
  cl->last = *ev;
}

typedef struct wait_thread_arg
{
  os_gpio       gpio;
  uint32_t      mask;
  os_deadline   deadline;
  HANDLE        started;
  os_gpio_event ev;
  os_result     res;
} wait_thread_arg;

static DWORD WINAPI wait_edge_thread_fn(LPVOID param)
{
  wait_thread_arg *arg = (wait_thread_arg *)param;
  SetEvent(arg->started);
  arg->res = os_gpio_wait_edge(arg->gpio, arg->mask, &arg->ev, arg->deadline);
  return 0u;
}

static int test_edge_mapping_and_union(void)
{
  static const os_gpio_alias k_ah = { "irq_ah", false };
  static const os_gpio_alias k_al = { "irq_al", false };
  os_gpio ah = OS_GPIO_INVALID;
  os_gpio al = OS_GPIO_INVALID;
  capture_listener cl;
  wait_thread_arg warg;
  HANDLE th;
  uint32_t tries;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  memset(&cl, 0, sizeof(cl));
  cl.base.on_edge = capture_on_edge;

  /* Active-high: ACTIVATE->RISING, DEACTIVATE->FALLING, BOTH->BOTH */
  TEST_CHECK(os_gpio_open(&k_ah, &ah).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

  TEST_CHECK(os_gpio_set_listener(ah, &cl.base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);

  os_gpio_backend_irq_event(g_hw[4].line, OS_GPIO_PHYS_EDGE_NONE, true);
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(cl.last.level == OS_GPIO_ACTIVE);
  TEST_CHECK(cl.last.seq == 1u);
  TEST_CHECK(cl.last.timestamp_ns > 0u);

  TEST_CHECK(os_gpio_set_listener(ah, &cl.base, OS_GPIO_EDGE_DEACTIVATE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_FALLING);

  os_gpio_backend_irq_event(g_hw[4].line, OS_GPIO_PHYS_EDGE_NONE, false);
  TEST_CHECK(cl.count == 2u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_DEACTIVATE);
  TEST_CHECK(cl.last.level == OS_GPIO_INACTIVE);

  TEST_CHECK(os_gpio_set_listener(ah, &cl.base, OS_GPIO_EDGE_BOTH).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

  TEST_CHECK(os_gpio_set_listener(ah, NULL, OS_GPIO_EDGE_NONE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
  TEST_CHECK(os_gpio_close(ah, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* Active-low: ACTIVATE->FALLING, DEACTIVATE->RISING, union with wait_edge */
  memset(&cl, 0, sizeof(cl));
  cl.base.on_edge = capture_on_edge;
  TEST_CHECK(os_gpio_open(&k_al, &al).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(al, &cl.base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  TEST_CHECK(g_hw[5].irq_edge_mask == OS_GPIO_PHYS_EDGE_FALLING);

  memset(&warg, 0, sizeof(warg));
  warg.gpio = al;
  warg.mask = OS_GPIO_EDGE_DEACTIVATE;
  warg.deadline = OS_DEADLINE_MS(3000);
  warg.started = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(warg.started != NULL);

  th = CreateThread(NULL, 0u, wait_edge_thread_fn, &warg, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(warg.started, 2000u) == WAIT_OBJECT_0);

  /* Poll until wait_edge has armed union mask BOTH = FALLING | RISING */
  for (tries = 0u; tries < 200u && mock_gpio_irq_mask(&g_hw[5]) != OS_GPIO_PHYS_EDGE_BOTH; tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(mock_gpio_irq_mask(&g_hw[5]) == OS_GPIO_PHYS_EDGE_BOTH);

  /* Fire FALLING (ACTIVATE): listener receives it, wait_edge stays blocked */
  os_gpio_backend_irq_event(g_hw[5].line, OS_GPIO_PHYS_EDGE_NONE, false);
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(WaitForSingleObject(th, 20u) == WAIT_TIMEOUT);

  /* Fire RISING (DEACTIVATE): wait_edge receives it, listener does not */
  os_gpio_backend_irq_event(g_hw[5].line, OS_GPIO_PHYS_EDGE_NONE, true);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  CloseHandle(warg.started);

  TEST_CHECK(warg.res.code == OS_OK);
  TEST_CHECK(warg.ev.edge == OS_GPIO_EDGE_DEACTIVATE);
  TEST_CHECK(warg.ev.level == OS_GPIO_INACTIVE);
  TEST_CHECK(cl.count == 1u);

  /* After wait_edge exits, HW mask returns to listener-only FALLING */
  TEST_CHECK(g_hw[5].irq_edge_mask == OS_GPIO_PHYS_EDGE_FALLING);

  /* Verify dynamic edge_count == 2 */
  {
    os_gpio_state st;
    TEST_CHECK(os_gpio_get_state(al, &st).code == OS_OK);
    TEST_CHECK(st.edge_count == 2u);
  }

  TEST_CHECK(os_gpio_close(al, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(g_hw[5].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 5: wait_edge timeout, concurrent busy, cross-task abort & close cancel
 * ------------------------------------------------------------------------ */
static int test_wait_edge_timeout_and_abort(void)
{
  static const os_gpio_alias k_ah = { "irq_ah", false };
  os_gpio ah = OS_GPIO_INVALID;
  os_gpio_event ev;
  wait_thread_arg warg;
  HANDLE th;
  uint32_t tries;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  TEST_CHECK(os_gpio_open(&k_ah, &ah).code == OS_OK);

  /* Invalid edge masks */
  TEST_CHECK(os_gpio_wait_edge(ah, OS_GPIO_EDGE_NONE, &ev,
                               OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_gpio_wait_edge(ah, 0xFFu, &ev,
                               OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  /* Immediate & short timeout */
  TEST_CHECK(os_gpio_wait_edge(ah, OS_GPIO_EDGE_ACTIVATE, &ev,
                               OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

  TEST_CHECK(os_gpio_wait_edge(ah, OS_GPIO_EDGE_ACTIVATE, &ev,
                               OS_DEADLINE_MS(20)).code == OS_TIMEOUT);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

  /* Cross-task abort + concurrent waiter OS_BUSY */
  memset(&warg, 0, sizeof(warg));
  warg.gpio = ah;
  warg.mask = OS_GPIO_EDGE_BOTH;
  warg.deadline = OS_DEADLINE_MS(5000);
  warg.started = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(warg.started != NULL);

  th = CreateThread(NULL, 0u, wait_edge_thread_fn, &warg, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(warg.started, 2000u) == WAIT_OBJECT_0);
  for (tries = 0u; tries < 200u && mock_gpio_irq_mask(&g_hw[4]) != OS_GPIO_PHYS_EDGE_BOTH; tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(mock_gpio_irq_mask(&g_hw[4]) == OS_GPIO_PHYS_EDGE_BOTH);

  /* Second concurrent waiter must fail immediately with OS_BUSY */
  TEST_CHECK(os_gpio_wait_edge(ah, OS_GPIO_EDGE_ACTIVATE, &ev,
                               OS_DEADLINE_MS(100)).code == OS_BUSY);

  /* Cross-task abort unblocks waiter with OS_CANCELLED */
  TEST_CHECK(os_gpio_abort(ah).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  CloseHandle(warg.started);
  TEST_CHECK(warg.res.code == OS_CANCELLED);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

  /* Close unblocks active waiter with OS_CANCELLED */
  memset(&warg, 0, sizeof(warg));
  warg.gpio = ah;
  warg.mask = OS_GPIO_EDGE_ACTIVATE;
  warg.deadline = OS_DEADLINE_MS(5000);
  warg.started = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(warg.started != NULL);

  th = CreateThread(NULL, 0u, wait_edge_thread_fn, &warg, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(warg.started, 2000u) == WAIT_OBJECT_0);
  for (tries = 0u; tries < 200u && mock_gpio_irq_mask(&g_hw[4]) != OS_GPIO_PHYS_EDGE_RISING; tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(mock_gpio_irq_mask(&g_hw[4]) == OS_GPIO_PHYS_EDGE_RISING);

  TEST_CHECK(os_gpio_close(ah, OS_DEADLINE_MS(2000)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  CloseHandle(warg.started);
  TEST_CHECK(warg.res.code == OS_CANCELLED);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 6: Safe listener unregister & close drain (anti-UAF under ASan)
 * ------------------------------------------------------------------------ */
typedef struct blocking_listener
{
  os_gpio_listener base;
  HANDLE           entered;
  HANDLE           allow_exit;
  uint32_t         canary;
  uint32_t         calls;
} blocking_listener;

static void blocking_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  blocking_listener *bl = OS_CONTAINER_OF(self, blocking_listener, base);
  (void)ev;
  bl->calls++;
  SetEvent(bl->entered);
  (void)WaitForSingleObject(bl->allow_exit, 5000u);
  /* Touch heap-allocated listener state after wait; ASan catches any UAF */
  if (bl->canary == UINT32_C(0xA55A1234))
    {
      bl->canary = UINT32_C(0x5AA54321);
    }
}

typedef struct isr_fire_arg
{
  os_gpio_dev *line;
  bool         phys_high;
} isr_fire_arg;

static DWORD WINAPI isr_fire_thread_fn(LPVOID param)
{
  isr_fire_arg *arg = (isr_fire_arg *)param;
  os_gpio_backend_irq_event(arg->line, OS_GPIO_PHYS_EDGE_NONE, arg->phys_high);
  return 0u;
}

typedef struct unregister_arg
{
  os_gpio   gpio;
  os_result res;
} unregister_arg;

static DWORD WINAPI unregister_thread_fn(LPVOID param)
{
  unregister_arg *arg = (unregister_arg *)param;
  arg->res = os_gpio_set_listener(arg->gpio, NULL, OS_GPIO_EDGE_NONE);
  return 0u;
}

static DWORD WINAPI close_drain_thread_fn(LPVOID param)
{
  unregister_arg *arg = (unregister_arg *)param;
  arg->res = os_gpio_close(arg->gpio, OS_DEADLINE_MS(5000));
  return 0u;
}

static int test_listener_drain_no_uaf(void)
{
  static const os_gpio_alias k_ah = { "irq_ah", false };
  os_gpio ah = OS_GPIO_INVALID;
  blocking_listener *bl;
  isr_fire_arg farg;
  unregister_arg uarg;
  HANDLE isr_th;
  HANDLE unreg_th;
  HANDLE close_th;
  uint32_t tries;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  TEST_CHECK(os_gpio_open(&k_ah, &ah).code == OS_OK);

  /* Case A: set_listener(NULL, 0) must drain in-flight callback before returning */
  bl = (blocking_listener *)calloc(1u, sizeof(*bl));
  TEST_CHECK(bl != NULL);
  bl->base.on_edge = blocking_on_edge;
  bl->entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  bl->allow_exit = CreateEventW(NULL, TRUE, FALSE, NULL);
  bl->canary = UINT32_C(0xA55A1234);

  TEST_CHECK(os_gpio_set_listener(ah, &bl->base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);

  farg.line = g_hw[4].line;
  farg.phys_high = true;
  isr_th = CreateThread(NULL, 0u, isr_fire_thread_fn, &farg, 0u, NULL);
  TEST_CHECK(isr_th != NULL);
  TEST_CHECK(WaitForSingleObject(bl->entered, 2000u) == WAIT_OBJECT_0);

  uarg.gpio = ah;
  uarg.res = OS_RESULT_OK;
  unreg_th = CreateThread(NULL, 0u, unregister_thread_fn, &uarg, 0u, NULL);
  TEST_CHECK(unreg_th != NULL);

  /* set_listener MUST still be waiting while callback is in flight */
  TEST_CHECK(WaitForSingleObject(unreg_th, 50u) == WAIT_TIMEOUT);
  /* Hardware EXTI must already be disarmed; poll safely under lock */
  for (tries = 0u;
       tries < 200u && mock_gpio_irq_mask(&g_hw[4]) != OS_GPIO_PHYS_EDGE_NONE;
       tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(mock_gpio_irq_mask(&g_hw[4]) == OS_GPIO_PHYS_EDGE_NONE);
  TEST_CHECK(WaitForSingleObject(unreg_th, 0u) == WAIT_TIMEOUT);

  /* Release callback -> set_listener finishes -> safe to free(bl) under ASan */
  SetEvent(bl->allow_exit);
  TEST_CHECK(WaitForSingleObject(unreg_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(unreg_th);
  CloseHandle(isr_th);
  TEST_CHECK(uarg.res.code == OS_OK);
  TEST_CHECK(bl->calls == 1u && bl->canary == UINT32_C(0x5AA54321));
  CloseHandle(bl->entered);
  CloseHandle(bl->allow_exit);
  free(bl);

  /* Case B: os_gpio_close timeout MUST roll back & re-arm EXTI preserving listener,
   * and subsequent os_gpio_close must drain in-flight callback before returning.
   */
  bl = (blocking_listener *)calloc(1u, sizeof(*bl));
  TEST_CHECK(bl != NULL);
  bl->base.on_edge = blocking_on_edge;
  bl->entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  bl->allow_exit = CreateEventW(NULL, TRUE, FALSE, NULL);
  bl->canary = UINT32_C(0xA55A1234);

  TEST_CHECK(os_gpio_set_listener(ah, &bl->base, OS_GPIO_EV_ALL).code == OS_OK);

  isr_th = CreateThread(NULL, 0u, isr_fire_thread_fn, &farg, 0u, NULL);
  TEST_CHECK(isr_th != NULL);
  TEST_CHECK(WaitForSingleObject(bl->entered, 2000u) == WAIT_OBJECT_0);

  /* Short-deadline close times out while callback is active -> rollback re-arms EXTI */
  TEST_CHECK(os_gpio_close(ah, OS_DEADLINE_MS(25)).code == OS_TIMEOUT);
  TEST_CHECK(mock_gpio_irq_mask(&g_hw[4]) == OS_GPIO_PHYS_EDGE_BOTH);

  uarg.gpio = ah;
  uarg.res = OS_RESULT_OK;
  close_th = CreateThread(NULL, 0u, close_drain_thread_fn, &uarg, 0u, NULL);
  TEST_CHECK(close_th != NULL);
  TEST_CHECK(WaitForSingleObject(close_th, 50u) == WAIT_TIMEOUT);
  for (tries = 0u;
       tries < 200u && mock_gpio_irq_mask(&g_hw[4]) != OS_GPIO_PHYS_EDGE_NONE;
       tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(mock_gpio_irq_mask(&g_hw[4]) == OS_GPIO_PHYS_EDGE_NONE);
  TEST_CHECK(WaitForSingleObject(close_th, 0u) == WAIT_TIMEOUT);

  SetEvent(bl->allow_exit);
  TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(close_th);
  CloseHandle(isr_th);
  TEST_CHECK(uarg.res.code == OS_OK);
  TEST_CHECK(bl->calls == 1u && bl->canary == UINT32_C(0x5AA54321));
  CloseHandle(bl->entered);
  CloseHandle(bl->allow_exit);
  free(bl);

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 7: Software debounce (debounce_ms > 0) bounce suppression
 * ------------------------------------------------------------------------ */
static int test_debounce_suppression(void)
{
  static const os_gpio_alias k_key = { "key0", false };
  os_gpio key = OS_GPIO_INVALID;
  capture_listener cl;
  os_gpio_state st;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  memset(&cl, 0, sizeof(cl));
  cl.base.on_edge = capture_on_edge;

  TEST_CHECK(os_gpio_open(&k_key, &key).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(key, &cl.base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  /* Debounced pin arms BOTH edges to track full press/release transitions */
  TEST_CHECK(g_hw[3].irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

  /* Burst of 6 rapid bounces within debounce window (debounce_ms = 25) */
  g_hw[3].phys_high = false;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, false);
  g_hw[3].phys_high = true;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, true);
  g_hw[3].phys_high = false;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, false);
  g_hw[3].phys_high = true;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, true);
  g_hw[3].phys_high = false;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, false);
  TEST_CHECK(cl.count == 0u);
  host_wdog_advance_ticks(50u);

  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(cl.last.level == OS_GPIO_ACTIVE);
  TEST_CHECK(os_gpio_get_state(key, &st).code == OS_OK && st.edge_count == 1u);

  /* Release button (phys HIGH -> DEACTIVATE) and settle via host wdog */
  g_hw[3].phys_high = true;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, true);
  host_wdog_advance_ticks(50u);
  /* Listener only watches ACTIVATE -> release updates stable state, no callback */
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(os_gpio_get_state(key, &st).code == OS_OK && st.edge_count == 1u);

  /* Second clean press -> delivered after settling debounce window */
  g_hw[3].phys_high = false;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, false);
  host_wdog_advance_ticks(50u);
  TEST_CHECK(cl.count == 2u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(cl.last.seq == 2u);
  TEST_CHECK(os_gpio_get_state(key, &st).code == OS_OK && st.edge_count == 2u);

  TEST_CHECK(os_gpio_close(key, OS_DEADLINE_MS(1000)).code == OS_OK);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 8: os_gpio_family_reset / os_platform_reset reboot hygiene
 * ------------------------------------------------------------------------ */
static int test_family_reset_across_reboot(void)
{
  static const os_gpio_alias k_ah = { "irq_ah", false };
  os_gpio h1 = OS_GPIO_INVALID;
  os_gpio h2 = OS_GPIO_INVALID;
  capture_listener cl;
  os_gpio_level lvl = OS_GPIO_INACTIVE;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  memset(&cl, 0, sizeof(cl));
  cl.base.on_edge = capture_on_edge;

  TEST_CHECK(os_gpio_open(&k_ah, &h1).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(h1, &cl.base, OS_GPIO_EDGE_BOTH).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

  /* Platform reset invokes os_gpio_family_reset() via boot.c teardown */
  os_platform_reset();
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
  TEST_CHECK(g_hw[4].shutdown_calls == 1u);
  TEST_CHECK(os_gpio_read(h1, &lvl).code == OS_NOT_FOUND);

  /* Clean reboot and re-open works without handle or semaphore leaks */
  TEST_CHECK(setup_mock_gpio_platform() == 0);
  TEST_CHECK(os_gpio_open(&k_ah, &h2).code == OS_OK);
  TEST_CHECK(os_gpio_read(h2, &lvl).code == OS_OK);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(1000)).code == OS_OK);

  os_platform_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 9: Repeated open -> read/write -> close -> open -> read/write -> close
 * ------------------------------------------------------------------------ */
static int test_repeated_reopen_cycles(void)
{
  static const os_gpio_alias k_led = { "led0", false };
  static const os_gpio_alias k_rst = { "phy_rst", false };
  os_gpio prev_led = OS_GPIO_INVALID;
  os_gpio prev_rst = OS_GPIO_INVALID;
  uint32_t iter;

  TEST_CHECK(setup_mock_gpio_platform() == 0);

  for (iter = 0u; iter < 5u; iter++)
    {
      os_gpio led = OS_GPIO_INVALID;
      os_gpio rst = OS_GPIO_INVALID;
      os_gpio_level lvl = OS_GPIO_INACTIVE;

      TEST_CHECK(os_gpio_open(&k_led, &led).code == OS_OK);
      TEST_CHECK(led.v != 0u && led.v != prev_led.v);
      if (prev_led.v != 0u)
        {
          TEST_CHECK(os_gpio_read(prev_led, &lvl).code == OS_NOT_FOUND);
        }

      TEST_CHECK(os_gpio_write(led, OS_GPIO_ACTIVE).code == OS_OK);
      TEST_CHECK(os_gpio_read(led, &lvl).code == OS_OK && lvl == OS_GPIO_ACTIVE);
      TEST_CHECK(os_gpio_toggle(led).code == OS_OK);
      TEST_CHECK(os_gpio_read(led, &lvl).code == OS_OK && lvl == OS_GPIO_INACTIVE);
      TEST_CHECK(os_gpio_close(led, OS_DEADLINE_MS(1000)).code == OS_OK);
      prev_led = led;

      TEST_CHECK(os_gpio_open(&k_rst, &rst).code == OS_OK);
      TEST_CHECK(rst.v != 0u && rst.v != prev_rst.v);
      TEST_CHECK(os_gpio_write(rst, OS_GPIO_ACTIVE).code == OS_OK);
      TEST_CHECK(g_hw[1].phys_high == false);
      TEST_CHECK(os_gpio_read(rst, &lvl).code == OS_OK && lvl == OS_GPIO_ACTIVE);
      TEST_CHECK(os_gpio_write(rst, OS_GPIO_INACTIVE).code == OS_OK);
      TEST_CHECK(g_hw[1].phys_high == true);
      TEST_CHECK(os_gpio_close(rst, OS_DEADLINE_MS(1000)).code == OS_OK);
      prev_rst = rst;
    }

  TEST_CHECK(g_hw[0].shutdown_calls == 5u);
  TEST_CHECK(g_hw[1].shutdown_calls == 5u);
  os_platform_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 10: Untrusted DTB validation in os_gpio_backend_register
 * ------------------------------------------------------------------------ */
static int test_register_untrusted_dtb_validation(void)
{
  os_gpio_dev tmp_dev;
  mock_gpio_hw tmp_hw;
  os_gpio_family_config_t cfg;
  os_device_desc desc;

  os_platform_reset();
  memset(&tmp_dev, 0, sizeof(tmp_dev));
  memset(&tmp_hw, 0, sizeof(tmp_hw));
  spin_lock_init(&tmp_hw.lock);
  tmp_hw.base.ops = &g_mock_ops_full;

  memset(&desc, 0, sizeof(desc));
  desc.name = "gpio_bad";
  desc.family = OS_FAMILY_GPIO;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&tmp_dev;
  desc.family_config = (uint8_t *)&cfg;

  /* 1. debounce_ms > 60000u must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 60001u;
  TEST_CHECK(test_gpio_reg(&desc, &tmp_hw.base) == NULL);

  /* 2. OUTPUT direction with IRQ capability must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_OUTPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_OUTPUT;
  cfg.debounce_ms = 0u;
  TEST_CHECK(test_gpio_reg(&desc, &tmp_hw.base) == NULL);

  /* 3. INPUT direction with OUTPUT capability must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 0u;
  TEST_CHECK(test_gpio_reg(&desc, &tmp_hw.base) == NULL);

  /* 4. debounce_ms > 0 without IRQ capability must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 10u;
  TEST_CHECK(test_gpio_reg(&desc, &tmp_hw.base) == NULL);

  /* 5. Boundary debounce_ms == 60000u with valid INPUT|IRQ must succeed */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 60000u;
  TEST_CHECK(test_gpio_reg(&desc, &tmp_hw.base) == &tmp_dev);

  os_gpio_family_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 11: Concurrent set_listener + wait_edge HW edge mask consistency
 * ------------------------------------------------------------------------ */
typedef struct listener_churn_arg
{
  os_gpio          gpio;
  capture_listener cl;
  uint32_t         iterations;
  uint32_t         final_mask;
  bool             failed;
} listener_churn_arg;

static DWORD WINAPI listener_churn_thread_fn(LPVOID param)
{
  listener_churn_arg *arg = (listener_churn_arg *)param;
  static const uint32_t k_masks[4] =
  {
    OS_GPIO_EDGE_ACTIVATE,
    OS_GPIO_EDGE_DEACTIVATE,
    OS_GPIO_EDGE_BOTH,
    OS_GPIO_EDGE_NONE
  };
  uint32_t i;

  for (i = 0u; i < arg->iterations; i++)
    {
      uint32_t m = k_masks[i & 3u];
      os_gpio_listener *cb = (m != OS_GPIO_EDGE_NONE) ? &arg->cl.base : NULL;
      os_result r = os_gpio_set_listener(arg->gpio, cb, m);
      if (r.code != OS_OK)
        {
          arg->failed = true;
          return 1u;
        }
    }

  if (arg->final_mask != OS_GPIO_EDGE_NONE)
    {
      if (os_gpio_set_listener(arg->gpio, &arg->cl.base, arg->final_mask).code != OS_OK)
        {
          arg->failed = true;
          return 1u;
        }
    }
  return 0u;
}

typedef struct wait_churn_arg
{
  os_gpio      gpio;
  os_gpio_dev *line;
  uint32_t     iterations;
  bool         failed;
} wait_churn_arg;

static DWORD WINAPI wait_churn_thread_fn(LPVOID param)
{
  wait_churn_arg *arg = (wait_churn_arg *)param;
  uint32_t i;

  for (i = 0u; i < arg->iterations; i++)
    {
      os_gpio_event ev;
      uint32_t m = (i & 1u) != 0u ? OS_GPIO_EDGE_ACTIVATE : OS_GPIO_EDGE_DEACTIVATE;
      os_result r = os_gpio_wait_edge(arg->gpio, m, &ev, OS_DEADLINE_IMMEDIATE);
      if (r.code != OS_OK && r.code != OS_TIMEOUT)
        {
          arg->failed = true;
          return 1u;
        }
      if ((i & 7u) == 0u)
        {
          os_gpio_backend_irq_event(arg->line, OS_GPIO_PHYS_EDGE_NONE,
                                    (i & 8u) != 0u);
        }
    }
  return 0u;
}

static int test_concurrent_listener_and_wait_edge(void)
{
  static const os_gpio_alias k_ah = { "irq_ah", false };
  os_gpio ah = OS_GPIO_INVALID;
  listener_churn_arg larg1;
  listener_churn_arg larg2;
  wait_churn_arg warg;
  HANDLE ths[3];
  uint32_t expected_phys;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  g_hw[4].set_irq_yield = true;

  TEST_CHECK(os_gpio_open(&k_ah, &ah).code == OS_OK);

  memset(&larg1, 0, sizeof(larg1));
  larg1.gpio = ah;
  larg1.cl.base.on_edge = capture_on_edge;
  larg1.iterations = 150u;
  larg1.final_mask = OS_GPIO_EDGE_NONE;

  memset(&larg2, 0, sizeof(larg2));
  larg2.gpio = ah;
  larg2.cl.base.on_edge = capture_on_edge;
  larg2.iterations = 150u;
  larg2.final_mask = OS_GPIO_EDGE_NONE;

  memset(&warg, 0, sizeof(warg));
  warg.gpio = ah;
  warg.line = g_hw[4].line;
  warg.iterations = 150u;

  ths[0] = CreateThread(NULL, 0u, listener_churn_thread_fn, &larg1, 0u, NULL);
  ths[1] = CreateThread(NULL, 0u, listener_churn_thread_fn, &larg2, 0u, NULL);
  ths[2] = CreateThread(NULL, 0u, wait_churn_thread_fn, &warg, 0u, NULL);
  TEST_CHECK(ths[0] != NULL && ths[1] != NULL && ths[2] != NULL);

  TEST_CHECK(WaitForMultipleObjects(3u, ths, TRUE, 10000u) == WAIT_OBJECT_0);
  CloseHandle(ths[0]);
  CloseHandle(ths[1]);
  CloseHandle(ths[2]);

  TEST_CHECK(!larg1.failed && !larg2.failed && !warg.failed);
  /* Mutex serialization must guarantee at most 1 concurrent set_irq_edge call */
  TEST_CHECK(g_hw[4].set_irq_max_inflight == 1);

  /* HW edge mask must exactly match current logical listener_mask | wait_mask */
  expected_phys = OS_GPIO_PHYS_EDGE_NONE;
  if ((g_hw[4].line->listener_mask & OS_GPIO_EDGE_ACTIVATE) != 0u)
    {
      expected_phys |= OS_GPIO_PHYS_EDGE_RISING;
    }
  if ((g_hw[4].line->listener_mask & OS_GPIO_EDGE_DEACTIVATE) != 0u)
    {
      expected_phys |= OS_GPIO_PHYS_EDGE_FALLING;
    }
  TEST_CHECK(g_hw[4].line->wait_mask == OS_GPIO_EDGE_NONE);
  TEST_CHECK(g_hw[4].irq_edge_mask == expected_phys);
  TEST_CHECK(g_hw[4].line->hw_phys_edge_mask == expected_phys);

  /* Explicitly set final logical mask and verify exact HW consistency */
  TEST_CHECK(os_gpio_set_listener(ah, &larg1.cl.base, OS_GPIO_EDGE_DEACTIVATE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_FALLING);
  TEST_CHECK(os_gpio_set_listener(ah, NULL, OS_GPIO_EDGE_NONE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

  TEST_CHECK(os_gpio_close(ah, OS_DEADLINE_MS(1000)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 12 [T-W3-GPIO-1]: close timeout/-ECANCELED rollback + irq_cfg_seq +
 *                        concurrent close/read/reset & set_listener(&cb, 0)
 * ------------------------------------------------------------------------ */
typedef struct w3_gpio_slow_hw
{
  os_gpio_backend base;
  spinlock_t      lock;
  bool            phys_high;
  uint32_t        irq_edge_mask;
  uint32_t        shutdown_calls;
  uint32_t        read_calls;
  uint32_t        write_calls;
  uint32_t        lost_flips;
  bool            has_prev_write;
  bool            prev_written;
  bool            yield_in_read;
  bool            fail_io_zero_domain;
  atomic_bool     hold_read;
  atomic_bool     in_read;
  atomic_bool     release_read;
} w3_gpio_slow_hw;

static os_result w3_slow_read(os_gpio_backend *b, bool *out_high)
{
  w3_gpio_slow_hw *hw = OS_CONTAINER_OF(b, w3_gpio_slow_hw, base);
  irqstate_t flags;

  if (hw->fail_io_zero_domain)
    {
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x42u };
    }

  if (atomic_exchange(&hw->hold_read, false))
    {
      atomic_store(&hw->in_read, true);
      while (!atomic_load(&hw->release_read))
        {
          SwitchToThread();
        }
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->read_calls++;
  *out_high = hw->phys_high;
  spin_unlock_irqrestore(&hw->lock, flags);

  if (hw->yield_in_read)
    {
      SwitchToThread();
    }

  return OS_RESULT_OK;
}

static os_result w3_slow_write(os_gpio_backend *b, bool high)
{
  w3_gpio_slow_hw *hw = OS_CONTAINER_OF(b, w3_gpio_slow_hw, base);
  irqstate_t flags;

  if (hw->fail_io_zero_domain)
    {
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x42u };
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->write_calls++;
  if (hw->has_prev_write && hw->prev_written == high)
    {
      hw->lost_flips++;
    }
  hw->prev_written = high;
  hw->has_prev_write = true;
  hw->phys_high = high;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result w3_slow_set_irq(os_gpio_backend *b, uint32_t mask)
{
  w3_gpio_slow_hw *hw = OS_CONTAINER_OF(b, w3_gpio_slow_hw, base);
  irqstate_t flags;

  if (hw->fail_io_zero_domain)
    {
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x42u };
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->irq_edge_mask = mask;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result w3_slow_shutdown(os_gpio_backend *b)
{
  w3_gpio_slow_hw *hw = OS_CONTAINER_OF(b, w3_gpio_slow_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->shutdown_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_w3_slow_ops =
{
  .read_phys    = w3_slow_read,
  .write_phys   = w3_slow_write,
  .toggle_phys  = NULL,
  .set_irq_edge = w3_slow_set_irq,
  .shutdown     = w3_slow_shutdown
};

typedef struct w3_gpio_read_arg
{
  os_gpio       h;
  os_gpio_level lvl;
  os_result     res;
} w3_gpio_read_arg;

static DWORD WINAPI w3_gpio_read_worker(LPVOID param)
{
  w3_gpio_read_arg *a = (w3_gpio_read_arg *)param;
  a->res = os_gpio_read(a->h, &a->lvl);
  return 0u;
}

typedef struct w3_gpio_close_arg
{
  os_gpio     h;
  os_deadline dl;
  bool        inject_cancel;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} w3_gpio_close_arg;

static DWORD WINAPI w3_gpio_close_worker(LPVOID param)
{
  w3_gpio_close_arg *a = (w3_gpio_close_arg *)param;

  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_gpio_close(a->h, a->dl);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return 0u;
}

typedef struct w3_gpio_unreg_mask0_arg
{
  os_gpio           h;
  os_gpio_listener *cb;
  os_result         res;
} w3_gpio_unreg_mask0_arg;

static DWORD WINAPI w3_gpio_unreg_mask0_worker(LPVOID param)
{
  w3_gpio_unreg_mask0_arg *a = (w3_gpio_unreg_mask0_arg *)param;
  a->res = os_gpio_set_listener(a->h, a->cb, OS_GPIO_EDGE_NONE);
  return 0u;
}

static int test_w3_gpio_1_close_timeout_rollback_concurrency(void)
{
  os_gpio_dev dev_store;
  os_gpio_family_config_t cfg;
  os_device_desc desc;
  w3_gpio_slow_hw hw;
  os_gpio_listener lst = { .on_edge = dummy_on_edge };
  uint32_t iter;
  uint32_t total_hits = 0u;

  os_gpio_family_reset();
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
  cfg.initial_pull = OS_GPIO_PULL_NONE;
  cfg.initial_level = OS_GPIO_INACTIVE;

  /* Part A: close timeout/-ECANCELED rollback keeps state strictly OPEN (no
   * hybrid CLOSE_ACTIVE && !closing), bumps irq_cfg_seq, re-arms EXTI, and a
   * subsequent concurrent close observes OS_TIMEOUT (never bogus OS_NOT_FOUND).
   */
  for (iter = 0u; iter < 12u; iter++)
    {
      os_gpio h = OS_GPIO_INVALID;
      w3_gpio_read_arg rarg;
      w3_gpio_close_arg carg;
      HANDLE rt;
      HANDLE ct;
      uint32_t seq_before;
      os_result c2;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&hw, 0, sizeof(hw));
      spin_lock_init(&hw.lock);
      hw.base.ops = &g_w3_slow_ops;
      memset(&desc, 0, sizeof(desc));
      desc.name = "gpio_w3_rb";
      desc.family = OS_FAMILY_GPIO;
      desc.state = OS_DEVICE_STATE_READY;
      desc.runtime = (uint8_t *)&dev_store;
      desc.family_config = (uint8_t *)&cfg;

      TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
      TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
      TEST_CHECK(os_gpio_set_listener(h, &lst, OS_GPIO_EDGE_BOTH).code == OS_OK);
      TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

      memset(&rarg, 0, sizeof(rarg));
      rarg.h = h;
      atomic_store(&hw.hold_read, true);
      rt = CreateThread(NULL, 0u, w3_gpio_read_worker, &rarg, 0u, NULL);
      TEST_CHECK(rt != NULL);
      while (!atomic_load(&hw.in_read))
        {
          SwitchToThread();
        }

      seq_before = dev_store.irq_cfg_seq;
      memset(&carg, 0, sizeof(carg));
      carg.h = h;
      carg.dl = OS_DEADLINE_MS(200);
      carg.inject_cancel = true;
      ct = CreateThread(NULL, 0u, w3_gpio_close_worker, &carg, 0u, NULL);
      TEST_CHECK(ct != NULL);
      TEST_CHECK(WaitForSingleObject(ct, 2000u) == WAIT_OBJECT_0);
      CloseHandle(ct);

      TEST_CHECK(carg.worker_hits > 0u);
      total_hits += carg.worker_hits;
      TEST_CHECK(carg.res.code != OS_OK);
      TEST_CHECK(dev_store.irq_cfg_seq > seq_before);
      TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);
      TEST_CHECK(dev_store.hw_phys_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

      /* Immediately follow with another close while read is still held:
       * MUST return OS_TIMEOUT, NEVER bogus OS_NOT_FOUND!
       */
      c2 = os_gpio_close(h, OS_DEADLINE_IMMEDIATE);
      TEST_CHECK(c2.code == OS_TIMEOUT);
      TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

      atomic_store(&hw.release_read, true);
      TEST_CHECK(WaitForSingleObject(rt, 2000u) == WAIT_OBJECT_0);
      CloseHandle(rt);
      TEST_CHECK(rarg.res.code == OS_OK);
      TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
      TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
      os_gpio_family_reset();
    }
  TEST_CHECK(total_hits > 0u);

  /* Part B: 16 iterations racing -ECANCELED close rollback vs family_reset */
  total_hits = 0u;
  for (iter = 0u; iter < 16u; iter++)
    {
      os_gpio h = OS_GPIO_INVALID;
      w3_gpio_read_arg rarg;
      w3_gpio_close_arg carg;
      HANDLE rt;
      HANDLE ct;

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&hw, 0, sizeof(hw));
      spin_lock_init(&hw.lock);
      hw.base.ops = &g_w3_slow_ops;
      memset(&desc, 0, sizeof(desc));
      desc.name = "gpio_w3_rbr";
      desc.family = OS_FAMILY_GPIO;
      desc.state = OS_DEVICE_STATE_READY;
      desc.runtime = (uint8_t *)&dev_store;
      desc.family_config = (uint8_t *)&cfg;

      TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
      TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
      TEST_CHECK(os_gpio_set_listener(h, &lst, OS_GPIO_EDGE_BOTH).code == OS_OK);

      memset(&rarg, 0, sizeof(rarg));
      rarg.h = h;
      atomic_store(&hw.hold_read, true);
      rt = CreateThread(NULL, 0u, w3_gpio_read_worker, &rarg, 0u, NULL);
      TEST_CHECK(rt != NULL);
      while (!atomic_load(&hw.in_read))
        {
          SwitchToThread();
        }

      memset(&carg, 0, sizeof(carg));
      carg.h = h;
      carg.dl = OS_DEADLINE_MS(200);
      carg.inject_cancel = true;
      ct = CreateThread(NULL, 0u, w3_gpio_close_worker, &carg, 0u, NULL);
      TEST_CHECK(ct != NULL);
      while (!atomic_load(&carg.started))
        {
          SwitchToThread();
        }
      Sleep(1u);
      atomic_store(&hw.release_read, true);
      os_gpio_family_reset();

      TEST_CHECK(WaitForSingleObject(ct, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(rt, 2000u) == WAIT_OBJECT_0);
      CloseHandle(ct);
      CloseHandle(rt);
      total_hits += carg.worker_hits;
      TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
      TEST_CHECK(hw.shutdown_calls == 1u);
      TEST_CHECK(!os_typed_dev_is_ready_acq(&((const os_typed_dev_sync *)(const void *)dev_store.sync_storage)->slot_state));
    }
  TEST_CHECK(total_hits > 0u);

  /* Part C: set_listener(h, &cb, 0) during close teardown drains callback */
  {
    os_gpio h = OS_GPIO_INVALID;
    blocking_listener *bl;
    isr_fire_arg farg;
    w3_gpio_close_arg carg;
    w3_gpio_unreg_mask0_arg uarg;
    HANDLE isr_th;
    HANDLE close_th;
    HANDLE unreg_th;

    memset(&dev_store, 0, sizeof(dev_store));
    memset(&hw, 0, sizeof(hw));
    spin_lock_init(&hw.lock);
    hw.base.ops = &g_w3_slow_ops;
    memset(&desc, 0, sizeof(desc));
    desc.name = "gpio_w3_m0";
    desc.family = OS_FAMILY_GPIO;
    desc.state = OS_DEVICE_STATE_READY;
    desc.runtime = (uint8_t *)&dev_store;
    desc.family_config = (uint8_t *)&cfg;

    TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
    TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

    bl = (blocking_listener *)calloc(1u, sizeof(*bl));
    TEST_CHECK(bl != NULL);
    bl->base.on_edge = blocking_on_edge;
    bl->entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    bl->allow_exit = CreateEventW(NULL, TRUE, FALSE, NULL);
    bl->canary = UINT32_C(0xA55A1234);
    TEST_CHECK(os_gpio_set_listener(h, &bl->base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);

    farg.line = &dev_store;
    farg.phys_high = true;
    isr_th = CreateThread(NULL, 0u, isr_fire_thread_fn, &farg, 0u, NULL);
    TEST_CHECK(isr_th != NULL);
    TEST_CHECK(WaitForSingleObject(bl->entered, 2000u) == WAIT_OBJECT_0);

    memset(&carg, 0, sizeof(carg));
    carg.h = h;
    carg.dl = OS_DEADLINE_MS(3000);
    close_th = CreateThread(NULL, 0u, w3_gpio_close_worker, &carg, 0u, NULL);
    TEST_CHECK(close_th != NULL);
    while (os_gpio_abort(h).code == OS_OK)
      {
        SwitchToThread();
      }

    uarg.h = h;
    uarg.cb = &bl->base;
    uarg.res = OS_RESULT_OK;
    unreg_th = CreateThread(NULL, 0u, w3_gpio_unreg_mask0_worker, &uarg, 0u, NULL);
    TEST_CHECK(unreg_th != NULL);
    TEST_CHECK(WaitForSingleObject(unreg_th, 200u) == WAIT_TIMEOUT);

    SetEvent(bl->allow_exit);
    TEST_CHECK(WaitForSingleObject(unreg_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(unreg_th);
    CloseHandle(close_th);
    CloseHandle(isr_th);
    TEST_CHECK(uarg.res.code == OS_CANCELLED);
    TEST_CHECK(bl->canary == UINT32_C(0x5AA54321));
    CloseHandle(bl->entered);
    CloseHandle(bl->allow_exit);
    free(bl);
    os_gpio_family_reset();
  }

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 13 [T-W3-GPIO-2]: Debounce burst vs family_reset + sync_state reset
 * ------------------------------------------------------------------------ */
typedef struct w3_debounce_burst_arg
{
  os_gpio_dev *line;
  atomic_bool  stop;
} w3_debounce_burst_arg;

static DWORD WINAPI w3_debounce_burst_worker(LPVOID param)
{
  w3_debounce_burst_arg *a = (w3_debounce_burst_arg *)param;
  bool high = false;

  while (!atomic_load(&a->stop))
    {
      os_gpio_backend_irq_event(a->line, OS_GPIO_PHYS_EDGE_NONE, high);
      high = !high;
    }
  return 0u;
}

typedef struct w3_atomic_listener
{
  os_gpio_listener base;
  atomic_bool      reset_done;
  atomic_uint      calls;
  atomic_uint      late_calls;
} w3_atomic_listener;

static void w3_atomic_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  w3_atomic_listener *l = OS_CONTAINER_OF(self, w3_atomic_listener, base);
  (void)ev;
  atomic_fetch_add(&l->calls, 1u);
  if (atomic_load(&l->reset_done))
    {
      atomic_fetch_add(&l->late_calls, 1u);
    }
}

static int test_w3_gpio_2_debounce_reset_no_late_callback(void)
{
  static const os_gpio_alias k_key = { "key0", false };
  os_gpio key = OS_GPIO_INVALID;
  w3_atomic_listener al;
  uint32_t iter;

  for (iter = 0u; iter < 12u; iter++)
    {
      w3_debounce_burst_arg barg;
      HANDLE bt;

      TEST_CHECK(setup_mock_gpio_platform() == 0);
      memset(&al, 0, sizeof(al));
      al.base.on_edge = w3_atomic_on_edge;
      TEST_CHECK(os_gpio_open(&k_key, &key).code == OS_OK);
      TEST_CHECK(os_gpio_set_listener(key, &al.base, OS_GPIO_EDGE_BOTH).code == OS_OK);

      /* Simulate pending debounce window active before reset */
      g_hw[3].line->debounce_pending = true;
      barg.line = g_hw[3].line;
      atomic_store(&barg.stop, false);
      bt = CreateThread(NULL, 0u, w3_debounce_burst_worker, &barg, 0u, NULL);
      TEST_CHECK(bt != NULL);
      Sleep(1u);

      os_gpio_family_reset();
      atomic_store(&al.reset_done, true);
      Sleep(1u);
      atomic_store(&barg.stop, true);
      TEST_CHECK(WaitForSingleObject(bt, 2000u) == WAIT_OBJECT_0);
      CloseHandle(bt);

      TEST_CHECK(atomic_load(&al.late_calls) == 0u);
      TEST_CHECK(!g_gpio_devs[3].debounce_pending);
      TEST_CHECK(g_hw[3].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
    }

  /* Verify host debounce state in gpio_sync_state resets cleanly on reopen */
  TEST_CHECK(setup_mock_gpio_platform() == 0);
  memset(&al, 0, sizeof(al));
  al.base.on_edge = w3_atomic_on_edge;
  TEST_CHECK(os_gpio_open(&k_key, &key).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(key, &al.base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  g_hw[3].phys_high = false;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, false);
  host_wdog_advance_ticks(50u);
  TEST_CHECK(atomic_load(&al.calls) == 1u);
  os_gpio_family_reset();

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  TEST_CHECK(os_gpio_open(&k_key, &key).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(key, &al.base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  /* Immediately after prior reset: MUST NOT be suppressed */
  g_hw[3].phys_high = false;
  os_gpio_backend_irq_event(g_hw[3].line, OS_GPIO_PHYS_EDGE_NONE, false);
  host_wdog_advance_ticks(50u);
  TEST_CHECK(atomic_load(&al.calls) == 2u);
  TEST_CHECK(os_gpio_close(key, OS_DEADLINE_MS(500)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 14 [T-W3-GPIO-3]: Concurrent fallback toggle, rereg busy, bad ctx,
 *                        and OS_DOMAIN_GPIO normalization
 * ------------------------------------------------------------------------ */
typedef struct w3_toggle_arg
{
  os_gpio  h;
  uint32_t count;
  bool     failed;
} w3_toggle_arg;

static DWORD WINAPI w3_toggle_worker(LPVOID param)
{
  w3_toggle_arg *a = (w3_toggle_arg *)param;
  uint32_t i;

  for (i = 0u; i < a->count; i++)
    {
      if (os_gpio_toggle(a->h).code != OS_OK)
        {
          a->failed = true;
          return 1u;
        }
    }
  return 0u;
}

static int test_w3_gpio_3_toggle_fallback_rereg_and_bad_ctx(void)
{
  os_gpio_dev dev_store;
  os_gpio_family_config_t cfg;
  os_device_desc desc;
  w3_gpio_slow_hw hw;
  w3_gpio_slow_hw alt_hw;
  os_gpio h = OS_GPIO_INVALID;
  os_gpio h2 = OS_GPIO_INVALID;
  os_gpio_level lvl = OS_GPIO_ACTIVE;
  os_gpio_info info;
  os_gpio_state st;
  os_gpio_event ev;
  os_gpio_listener lst = { .on_edge = dummy_on_edge };
  w3_toggle_arg targs[4];
  HANDLE ths[4];
  uint32_t i;
  os_result res;

  os_gpio_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&hw, 0, sizeof(hw));
  memset(&alt_hw, 0, sizeof(alt_hw));
  spin_lock_init(&hw.lock);
  spin_lock_init(&alt_hw.lock);
  hw.base.ops = &g_w3_slow_ops;
  alt_hw.base.ops = &g_w3_slow_ops;
  hw.yield_in_read = true;
  hw.phys_high = false;

  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT;
  cfg.initial_direction = OS_GPIO_DIR_OUTPUT;
  cfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
  cfg.initial_pull = OS_GPIO_PULL_NONE;
  cfg.initial_level = OS_GPIO_INACTIVE;

  memset(&desc, 0, sizeof(desc));
  desc.name = "gpio_w3_tog";
  desc.family = OS_FAMILY_GPIO;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&dev_store;
  desc.family_config = (uint8_t *)&cfg;

  TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
  TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

  /* Part A: 4 threads x 250 fallback toggles = 1000 flips, zero lost */
  for (i = 0u; i < 4u; i++)
    {
      targs[i].h = h;
      targs[i].count = 250u;
      targs[i].failed = false;
      ths[i] = CreateThread(NULL, 0u, w3_toggle_worker, &targs[i], 0u, NULL);
      TEST_CHECK(ths[i] != NULL);
    }
  TEST_CHECK(WaitForMultipleObjects(4u, ths, TRUE, 10000u) == WAIT_OBJECT_0);
  for (i = 0u; i < 4u; i++)
    {
      CloseHandle(ths[i]);
      TEST_CHECK(!targs[i].failed);
    }
  TEST_CHECK(hw.write_calls == 1000u);
  TEST_CHECK(hw.lost_flips == 0u);
  TEST_CHECK(hw.phys_high == false);

  /* Part B: active-session re-registration rejected without clobbering hw */
  TEST_CHECK(test_gpio_reg(&desc, &alt_hw.base) == NULL);
  hw.yield_in_read = false;
  TEST_CHECK(os_gpio_write(h, OS_GPIO_ACTIVE).code == OS_OK);
  TEST_CHECK(hw.phys_high == true && alt_hw.write_calls == 0u);

  /* Part C: bad context (ISR) rejects thread-only APIs and clears *out */
  g_host_in_isr = true;
  TEST_CHECK(os_gpio_read(h, &lvl).code == OS_OK && lvl == OS_GPIO_ACTIVE);
  TEST_CHECK(os_gpio_write(h, OS_GPIO_INACTIVE).code == OS_OK);
  TEST_CHECK(os_gpio_toggle(h).code == OS_OK);
  TEST_CHECK(os_gpio_get_info(h, &info).code == OS_OK);
  TEST_CHECK(os_gpio_get_state(h, &st).code == OS_OK);
  TEST_CHECK(os_gpio_abort(h).code == OS_OK);

  {
    static const os_gpio_alias k_alias = { "led0", false };
    h2.v = UINT32_C(0xDEADBEEF);
    res = os_gpio_open(&k_alias, &h2);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_GPIO && h2.v == 0u);
    h2.v = UINT32_C(0xDEADBEEF);
    res = os_gpio_open_path("/dev/typed/led0", &h2);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_GPIO && h2.v == 0u);
    h2.v = UINT32_C(0xDEADBEEF);
    res = os_gpio_open_device(&desc, &h2);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_GPIO && h2.v == 0u);
    TEST_CHECK(os_gpio_close(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_gpio_set_listener(h, &lst, OS_GPIO_EDGE_BOTH).code == OS_INVALID_CONTEXT);
    ev.seq = 99u;
    res = os_gpio_wait_edge(h, OS_GPIO_EDGE_BOTH, &ev, OS_DEADLINE_IMMEDIATE);
    TEST_CHECK(res.code == OS_INVALID_CONTEXT && ev.seq == 0u);
  }
  g_host_in_isr = false;

  /* Part D: backend domain == 0 normalized to OS_DOMAIN_GPIO */
  hw.fail_io_zero_domain = true;
  res = os_gpio_read(h, &lvl);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_GPIO && res.detail == 0x42u);
  res = os_gpio_write(h, OS_GPIO_ACTIVE);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_GPIO && res.detail == 0x42u);
  res = os_gpio_toggle(h);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_GPIO && res.detail == 0x42u);
  hw.fail_io_zero_domain = false;

  /* After close, re-registration succeeds and swaps to alt_hw */
  TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(test_gpio_reg(&desc, &alt_hw.base) == &dev_store);
  TEST_CHECK(os_gpio_open_device(&desc, &h2).code == OS_OK);
  TEST_CHECK(os_gpio_write(h2, OS_GPIO_ACTIVE).code == OS_OK);
  TEST_CHECK(alt_hw.write_calls == 1u && alt_hw.phys_high == true);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);

  os_gpio_family_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 15 [GB-P3-GPIO-R2-P3-1]: os_gpio_set_listener during real
 *                               family_reset() Pass 1b returns
 *                               OS_UNAVAILABLE and detach drains cleanly
 * ------------------------------------------------------------------------ */
static DWORD WINAPI gb_gpio_reset_worker(LPVOID param)
{
  (void)param;
  os_gpio_family_reset();
  return 0u;
}

static int test_gb_p3_gpio_r2_set_listener_during_reset_pass1b(void)
{
  os_gpio_dev dev_store;
  os_gpio_family_config_t cfg;
  os_device_desc desc;
  w3_gpio_slow_hw hw;
  os_gpio_listener alt_lst = { .on_edge = dummy_on_edge };
  os_gpio h = OS_GPIO_INVALID;
  blocking_listener *bl;
  isr_fire_arg farg;
  w3_gpio_unreg_mask0_arg uarg;
  w3_gpio_close_arg carg;
  HANDLE isr_th;
  HANDLE reset_th;
  HANDLE unreg_th;
  HANDLE close_th;
  os_result res;

  os_gpio_family_reset();
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
  cfg.initial_pull = OS_GPIO_PULL_NONE;
  cfg.initial_level = OS_GPIO_INACTIVE;

  /* Part A: Real os_gpio_family_reset() Pass 1b blocked inside callback */
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&hw, 0, sizeof(hw));
  spin_lock_init(&hw.lock);
  hw.base.ops = &g_w3_slow_ops;
  memset(&desc, 0, sizeof(desc));
  desc.name = "gpio_gb_r2_rst";
  desc.family = OS_FAMILY_GPIO;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&dev_store;
  desc.family_config = (uint8_t *)&cfg;

  TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
  TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

  bl = (blocking_listener *)calloc(1u, sizeof(*bl));
  TEST_CHECK(bl != NULL);
  bl->base.on_edge = blocking_on_edge;
  bl->entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  bl->allow_exit = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(bl->entered != NULL && bl->allow_exit != NULL);
  bl->canary = UINT32_C(0xA55A1234);
  TEST_CHECK(os_gpio_set_listener(h, &bl->base,
                                  OS_GPIO_EDGE_ACTIVATE).code == OS_OK);

  farg.line = &dev_store;
  farg.phys_high = true;
  isr_th = CreateThread(NULL, 0u, isr_fire_thread_fn, &farg, 0u, NULL);
  TEST_CHECK(isr_th != NULL);
  TEST_CHECK(WaitForSingleObject(bl->entered, 2000u) == WAIT_OBJECT_0);

  reset_th = CreateThread(NULL, 0u, gb_gpio_reset_worker, NULL, 0u, NULL);
  TEST_CHECK(reset_th != NULL);
  while (os_gpio_abort(h).code == OS_OK)
    {
      SwitchToThread();
    }
  TEST_CHECK(WaitForSingleObject(reset_th, 15u) == WAIT_TIMEOUT);

  /* Install during Pass 1b MUST return OS_UNAVAILABLE (not OS_CANCELLED) */
  res = os_gpio_set_listener(h, &alt_lst, OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(res.code == OS_UNAVAILABLE && res.domain == OS_DOMAIN_GPIO);

  /* Detach during Pass 1b MUST block until active callback finishes */
  uarg.h = h;
  uarg.cb = NULL;
  uarg.res = OS_RESULT_OK;
  unreg_th = CreateThread(NULL, 0u, w3_gpio_unreg_mask0_worker, &uarg, 0u, NULL);
  TEST_CHECK(unreg_th != NULL);
  TEST_CHECK(WaitForSingleObject(unreg_th, 40u) == WAIT_TIMEOUT);

  SetEvent(bl->allow_exit);
  TEST_CHECK(WaitForSingleObject(unreg_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(reset_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(unreg_th);
  CloseHandle(reset_th);
  CloseHandle(isr_th);
  TEST_CHECK(uarg.res.code == OS_UNAVAILABLE &&
             uarg.res.domain == OS_DOMAIN_GPIO);
  TEST_CHECK(bl->canary == UINT32_C(0x5AA54321));
  CloseHandle(bl->entered);
  CloseHandle(bl->allow_exit);
  free(bl);

  /* Post-Pass-2 (unlinked): both install and detach return OS_NOT_FOUND */
  res = os_gpio_set_listener(h, &alt_lst, OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(res.code == OS_NOT_FOUND && res.domain == OS_DOMAIN_GPIO);
  res = os_gpio_set_listener(h, NULL, OS_GPIO_EDGE_NONE);
  TEST_CHECK(res.code == OS_NOT_FOUND && res.domain == OS_DOMAIN_GPIO);

  /* Part B: Install during normal close teardown still returns OS_CANCELLED */
  h = OS_GPIO_INVALID;
  memset(&hw, 0, sizeof(hw));
  spin_lock_init(&hw.lock);
  hw.base.ops = &g_w3_slow_ops;
  TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
  TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

  bl = (blocking_listener *)calloc(1u, sizeof(*bl));
  TEST_CHECK(bl != NULL);
  bl->base.on_edge = blocking_on_edge;
  bl->entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  bl->allow_exit = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(bl->entered != NULL && bl->allow_exit != NULL);
  bl->canary = UINT32_C(0xA55A1234);
  TEST_CHECK(os_gpio_set_listener(h, &bl->base,
                                  OS_GPIO_EDGE_ACTIVATE).code == OS_OK);

  isr_th = CreateThread(NULL, 0u, isr_fire_thread_fn, &farg, 0u, NULL);
  TEST_CHECK(isr_th != NULL);
  TEST_CHECK(WaitForSingleObject(bl->entered, 2000u) == WAIT_OBJECT_0);

  memset(&carg, 0, sizeof(carg));
  carg.h = h;
  carg.dl = OS_DEADLINE_MS(3000);
  close_th = CreateThread(NULL, 0u, w3_gpio_close_worker, &carg, 0u, NULL);
  TEST_CHECK(close_th != NULL);
  while (os_gpio_abort(h).code == OS_OK)
    {
      SwitchToThread();
    }

  res = os_gpio_set_listener(h, &alt_lst, OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(res.code == OS_CANCELLED && res.domain == OS_DOMAIN_GPIO);

  SetEvent(bl->allow_exit);
  TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(close_th);
  CloseHandle(isr_th);
  TEST_CHECK(carg.res.code == OS_OK);
  TEST_CHECK(bl->canary == UINT32_C(0x5AA54321));
  CloseHandle(bl->entered);
  CloseHandle(bl->allow_exit);
  free(bl);

  os_gpio_family_reset();
  return 0;
}

static int test_v3_gpio_latched_edge_and_caps(void)
{
  static const os_gpio_alias k_irq = { "irq_ah", false };
  os_gpio h = OS_GPIO_INVALID;
  capture_listener cl;
  static os_gpio_dev bad_dev;
  os_gpio_family_config_t bad_cfg;
  os_device_desc bad_desc;
  mock_gpio_hw bad_hw;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  memset(&cl, 0, sizeof(cl));
  cl.base.on_edge = capture_on_edge;
  TEST_CHECK(os_gpio_open(&k_irq, &h).code == OS_OK);
  TEST_CHECK(os_gpio_set_listener(h, &cl.base, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  /* Narrow rising pulse that already returned LOW before ISR reads the pin */
  g_hw[4].phys_high = false;
  os_gpio_backend_irq_event(g_hw[4].line, OS_GPIO_PHYS_EDGE_RISING, false);
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  /* DIR_INPUT with OS_GPIO_CAP_NONE rejected at registration */
  memset(&bad_dev, 0, sizeof(bad_dev));
  memset(&bad_cfg, 0, sizeof(bad_cfg));
  memset(&bad_desc, 0, sizeof(bad_desc));
  memset(&bad_hw, 0, sizeof(bad_hw));
  bad_hw.base.ops = g_hw[1].base.ops;
  bad_cfg.initial_direction = OS_GPIO_DIR_INPUT;
  bad_cfg.caps = OS_GPIO_CAP_NONE;
  bad_desc.name = "bad_in";
  bad_desc.family = OS_FAMILY_GPIO;
  bad_desc.state = OS_DEVICE_STATE_READY;
  bad_desc.family_config = (uint8_t *)&bad_cfg;
  bad_desc.runtime = (uint8_t *)&bad_dev;
  TEST_CHECK(os_gpio_register_device(&bad_desc, &bad_hw.base).code ==
             OS_INVALID_ARGUMENT);
  os_gpio_family_reset();
  return 0;
}

typedef struct d2_gpio_spy
{
  os_gpio_listener base;
  uint32_t         calls;
} d2_gpio_spy;

static void d2_gpio_on_edge(os_gpio_listener *self, const os_gpio_event *ev)
{
  d2_gpio_spy *spy = OS_CONTAINER_OF(self, d2_gpio_spy, base);
  (void)ev;
  spy->calls++;
}

static int test_d2_gpio_fail_closed_close(void)
{
  static const os_gpio_alias k_irq_ah = { "irq_ah", false };
  static const os_gpio_alias k_led = { "led0", false };
  os_gpio h = OS_GPIO_INVALID;
  os_gpio h2 = OS_GPIO_INVALID;
  d2_gpio_spy spy;
  uint32_t shutdown_before;
  os_result res;

  TEST_CHECK(setup_mock_gpio_platform() == 0);
  TEST_CHECK(os_gpio_open(&k_irq_ah, &h).code == OS_OK);
  memset(&spy, 0, sizeof(spy));
  spy.base.on_edge = d2_gpio_on_edge;
  TEST_CHECK(os_gpio_set_listener(h, &spy.base,
                                  OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);

  /* 1. Failed set_irq_edge(NONE) cancels close, skips shutdown(), preserves listener */
  shutdown_before = g_hw[4].shutdown_calls;
  g_hw[4].fail_next_set_irq_none = true;
  res = os_gpio_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_GPIO);
  TEST_CHECK(g_hw[4].shutdown_calls == shutdown_before);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);
  TEST_CHECK(os_gpio_open(&k_irq_ah, &h2).code == OS_BUSY);
  os_gpio_backend_irq_event(g_hw[4].line, OS_GPIO_PHYS_EDGE_RISING, true);
  TEST_CHECK(spy.calls == 1u);

  /* 2. set_irq_edge(NONE) succeeds, shutdown() fails -> re-arms IRQ, blocks reopen */
  g_hw[4].fail_next_shutdown = true;
  res = os_gpio_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_GPIO);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);
  TEST_CHECK(os_gpio_open(&k_irq_ah, &h2).code == OS_BUSY);
  os_gpio_backend_irq_event(g_hw[4].line, OS_GPIO_PHYS_EDGE_RISING, true);
  TEST_CHECK(spy.calls == 2u);

  /* 3. Retry close succeeds cleanly; stale handle invalid; reopen succeeds */
  TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
  TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_gpio_open(&k_irq_ah, &h2).code == OS_OK);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  /* 4. Non-IRQ output pin failed shutdown() also fails closed and retries cleanly */
  TEST_CHECK(os_gpio_open(&k_led, &h).code == OS_OK);
  g_hw[0].fail_next_shutdown = true;
  res = os_gpio_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_GPIO);
  TEST_CHECK(os_gpio_open(&k_led, &h2).code == OS_BUSY);
  TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_gpio_open(&k_led, &h2).code == OS_OK);
  TEST_CHECK(os_gpio_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  os_platform_reset();
  return 0;
}

static int test_f7_gpio_shutdown_quarantine(void)
{
  static const os_gpio_alias k_irq_ah = { "irq_ah", false };
  os_gpio h = OS_GPIO_INVALID;
  os_gpio_dev alt_dev;
  os_device_desc alt_desc;

  /* 1. Failed shutdown() during family_reset retains hw->owner and quarantines slot */
  TEST_CHECK(setup_mock_gpio_platform() == 0);
  TEST_CHECK(os_gpio_open(&k_irq_ah, &h).code == OS_OK);
  g_hw[4].fail_next_shutdown = true;
  os_gpio_family_reset();
  TEST_CHECK(g_hw[4].base.owner == &g_gpio_devs[4]);
  TEST_CHECK(os_gpio_register_device(&g_devs[4], &g_hw[4].base).code == OS_BUSY);

  memset(&alt_dev, 0, sizeof(alt_dev));
  alt_desc = g_devs[4];
  alt_desc.runtime = (uint8_t *)&alt_dev;
  TEST_CHECK(os_gpio_register_device(&alt_desc, &g_hw[4].base).code == OS_BUSY);

  /* Clear mock quarantine state for clean fixture reuse */
  g_hw[4].base.owner = NULL;
  memset(&g_gpio_devs[4], 0, sizeof(g_gpio_devs[4]));

  /* 2. Failed set_irq_edge(NONE) during family_reset must skip shutdown(),
   *    latch hw_quarantined, and retain hw->owner.
   */
  {
    uint32_t shutdown_before;

    TEST_CHECK(setup_mock_gpio_platform() == 0);
    TEST_CHECK(os_gpio_open(&k_irq_ah, &h).code == OS_OK);
    shutdown_before = g_hw[4].shutdown_calls;
    g_hw[4].fail_next_set_irq_none = true;
    os_gpio_family_reset();
    TEST_CHECK(g_hw[4].shutdown_calls == shutdown_before);
    TEST_CHECK(g_hw[4].base.owner == &g_gpio_devs[4]);
    TEST_CHECK(os_gpio_register_device(&g_devs[4], &g_hw[4].base).code == OS_BUSY);

    memset(&alt_dev, 0, sizeof(alt_dev));
    alt_desc = g_devs[4];
    alt_desc.runtime = (uint8_t *)&alt_dev;
    TEST_CHECK(os_gpio_register_device(&alt_desc, &g_hw[4].base).code == OS_BUSY);

    g_hw[4].base.owner = NULL;
    memset(&g_gpio_devs[4], 0, sizeof(g_gpio_devs[4]));
  }
  os_platform_reset();
  return 0;
}

typedef struct f1_race_hw
{
  os_gpio_backend base;
  spinlock_t      lock;
  bool            phys_high;
  uint32_t        irq_edge_mask;
  uint32_t        set_irq_calls;
  uint32_t        saw_mask_bits;
  bool            fail_both_once;
  bool            fail_next_any;
  HANDLE          entered_both_ev;
  HANDLE          release_both_ev;
} f1_race_hw;

static os_result f1_read_phys(os_gpio_backend *b, bool *out_high)
{
  f1_race_hw *hw = OS_CONTAINER_OF(b, f1_race_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  *out_high = hw->phys_high;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result f1_set_irq_edge(os_gpio_backend *b, uint32_t phys_edge_mask)
{
  f1_race_hw *hw = OS_CONTAINER_OF(b, f1_race_hw, base);
  bool do_fail_both = false;
  bool do_fail_any = false;
  HANDLE ent = NULL;
  HANDLE rel = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&hw->lock);
  hw->set_irq_calls++;
  hw->saw_mask_bits |= (1u << (phys_edge_mask & 7u));
  if (phys_edge_mask == OS_GPIO_PHYS_EDGE_BOTH && hw->fail_both_once)
    {
      hw->fail_both_once = false;
      do_fail_both = true;
      ent = hw->entered_both_ev;
      rel = hw->release_both_ev;
    }
  else if (hw->fail_next_any)
    {
      hw->fail_next_any = false;
      do_fail_any = true;
    }
  else
    {
      hw->irq_edge_mask = phys_edge_mask;
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (do_fail_both)
    {
      if (ent != NULL)
        {
          SetEvent(ent);
        }
      if (rel != NULL)
        {
          (void)WaitForSingleObject(rel, 3000u);
        }
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_GPIO, 0u, 0u };
    }
  if (do_fail_any)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_GPIO, 0u, 0u };
    }
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_f1_race_ops =
{
  .read_phys    = f1_read_phys,
  .write_phys   = NULL,
  .toggle_phys  = NULL,
  .set_irq_edge = f1_set_irq_edge,
  .shutdown     = NULL
};

typedef struct f1_wait_arg
{
  os_gpio       h;
  uint32_t      mask;
  os_gpio_event ev;
  os_result     res;
} f1_wait_arg;

static DWORD WINAPI f1_wait_edge_worker(LPVOID param)
{
  f1_wait_arg *a = (f1_wait_arg *)param;
  a->res = os_gpio_wait_edge(a->h, a->mask, &a->ev, OS_DEADLINE_MS(500));
  return 0u;
}

static int test_f1_listener_detach_close_cancel_and_error_sync_race(void)
{
  os_gpio_dev dev_store;
  os_gpio_family_config_t cfg;
  os_device_desc desc;
  f1_race_hw hw;

  os_gpio_family_reset();
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.initial_drive = OS_GPIO_DRIVE_PUSH_PULL;
  cfg.initial_pull = OS_GPIO_PULL_NONE;
  cfg.initial_level = OS_GPIO_INACTIVE;

  /* Part A: Close-cancel during reg_drain_listener_on_teardown_impl() MUST
   * invoke post_change_unlocked() (and converge HW EXTI to NONE even while
   * another thread holds irq_cfg_lock in a failing set_irq_edge()).
   */
  {
    os_gpio h = OS_GPIO_INVALID;
    blocking_listener *bl;
    isr_fire_arg farg;
    f1_wait_arg warg;
    w3_gpio_close_arg carg;
    unregister_arg uarg;
    HANDLE isr_th;
    HANDLE wait_th;
    HANDLE close_th;
    HANDLE unreg_th;

    memset(&dev_store, 0, sizeof(dev_store));
    memset(&hw, 0, sizeof(hw));
    spin_lock_init(&hw.lock);
    hw.base.ops = &g_f1_race_ops;
    hw.entered_both_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    hw.release_both_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(hw.entered_both_ev != NULL && hw.release_both_ev != NULL);

    memset(&desc, 0, sizeof(desc));
    desc.name = "gpio_f1_a";
    desc.family = OS_FAMILY_GPIO;
    desc.state = OS_DEVICE_STATE_READY;
    desc.runtime = (uint8_t *)&dev_store;
    desc.family_config = (uint8_t *)&cfg;

    TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
    TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);

    bl = (blocking_listener *)calloc(1u, sizeof(*bl));
    TEST_CHECK(bl != NULL);
    bl->base.on_edge = blocking_on_edge;
    bl->entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    bl->allow_exit = CreateEventW(NULL, TRUE, FALSE, NULL);
    bl->canary = UINT32_C(0xA55A1234);

    TEST_CHECK(os_gpio_set_listener(h, &bl->base,
                                    OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
    TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);

    /* Pin callback in flight so detach drains in teardown path */
    farg.line = &dev_store;
    farg.phys_high = true;
    isr_th = CreateThread(NULL, 0u, isr_fire_thread_fn, &farg, 0u, NULL);
    TEST_CHECK(isr_th != NULL);
    TEST_CHECK(WaitForSingleObject(bl->entered, 2000u) == WAIT_OBJECT_0);

    /* Thread C acquires irq_cfg_lock and pauses inside failing set_irq_edge(BOTH) */
    hw.fail_both_once = true;
    memset(&warg, 0, sizeof(warg));
    warg.h = h;
    warg.mask = OS_GPIO_EDGE_DEACTIVATE;
    wait_th = CreateThread(NULL, 0u, f1_wait_edge_worker, &warg, 0u, NULL);
    TEST_CHECK(wait_th != NULL);
    TEST_CHECK(WaitForSingleObject(hw.entered_both_ev, 2000u) == WAIT_OBJECT_0);

    /* Thread A enters CLOSING and blocks on irq_cfg_lock until timeout */
    memset(&carg, 0, sizeof(carg));
    carg.h = h;
    carg.dl = OS_DEADLINE_MS(60);
    close_th = CreateThread(NULL, 0u, w3_gpio_close_worker, &carg, 0u, NULL);
    TEST_CHECK(close_th != NULL);
    while (os_gpio_abort(h).code == OS_OK)
      {
        SwitchToThread();
      }

    /* Thread B enters reg_drain_listener_on_teardown_impl() during CLOSING,
     * detaches listener, and waits to drain bl.
     */
    uarg.gpio = h;
    uarg.res = OS_RESULT_OK;
    unreg_th = CreateThread(NULL, 0u, unregister_thread_fn, &uarg, 0u, NULL);
    TEST_CHECK(unreg_th != NULL);

    /* Wait for Thread A to time out & roll back CLOSING -> OPEN (OS_BUSY) */
    TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(close_th);
    TEST_CHECK(carg.res.code == OS_TIMEOUT);
    TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);

    /* Release callback -> Thread B wakes on OPEN and MUST invoke
     * post_change_unlocked() (blocking on irq_cfg_lock held by Thread C).
     */
    SetEvent(bl->allow_exit);
    TEST_CHECK(WaitForSingleObject(isr_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(isr_th);
    TEST_CHECK(WaitForSingleObject(unreg_th, 40u) == WAIT_TIMEOUT);

    /* Release Thread C -> returns OS_IO_ERROR, loops to converge, and releases
     * irq_cfg_lock; HW EXTI MUST end strictly disarmed (NONE).
     */
    SetEvent(hw.release_both_ev);
    TEST_CHECK(WaitForSingleObject(unreg_th, 2000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(wait_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(unreg_th);
    CloseHandle(wait_th);

    TEST_CHECK(uarg.res.code == OS_OK);
    TEST_CHECK(warg.res.code == OS_IO_ERROR);
    TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
    TEST_CHECK(dev_store.hw_phys_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
    TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

    CloseHandle(bl->entered);
    CloseHandle(bl->allow_exit);
    free(bl);
    CloseHandle(hw.entered_both_ev);
    CloseHandle(hw.release_both_ev);
    os_gpio_family_reset();
  }

  /* Part B: Isolate sync_hw_irq_edge() error-path convergence when detach
   * completes during CLOSING (returns OS_CANCELLED without post_change) and
   * close rollback discards OS_BUSY while Thread C fails set_irq_edge(BOTH).
   */
  {
    os_gpio h = OS_GPIO_INVALID;
    os_gpio_listener lst = { .on_edge = dummy_on_edge };
    f1_wait_arg warg;
    w3_gpio_close_arg carg;
    HANDLE wait_th;
    HANDLE close_th;
    os_result dret;

    memset(&dev_store, 0, sizeof(dev_store));
    memset(&hw, 0, sizeof(hw));
    spin_lock_init(&hw.lock);
    hw.base.ops = &g_f1_race_ops;
    hw.entered_both_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    hw.release_both_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    TEST_CHECK(hw.entered_both_ev != NULL && hw.release_both_ev != NULL);

    memset(&desc, 0, sizeof(desc));
    desc.name = "gpio_f1_b";
    desc.family = OS_FAMILY_GPIO;
    desc.state = OS_DEVICE_STATE_READY;
    desc.runtime = (uint8_t *)&dev_store;
    desc.family_config = (uint8_t *)&cfg;

    TEST_CHECK(test_gpio_reg(&desc, &hw.base) == &dev_store);
    TEST_CHECK(os_gpio_open_device(&desc, &h).code == OS_OK);
    TEST_CHECK(os_gpio_set_listener(h, &lst, OS_GPIO_EDGE_ACTIVATE).code == OS_OK);
    TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);

    hw.fail_both_once = true;
    memset(&warg, 0, sizeof(warg));
    warg.h = h;
    warg.mask = OS_GPIO_EDGE_DEACTIVATE;
    wait_th = CreateThread(NULL, 0u, f1_wait_edge_worker, &warg, 0u, NULL);
    TEST_CHECK(wait_th != NULL);
    TEST_CHECK(WaitForSingleObject(hw.entered_both_ev, 2000u) == WAIT_OBJECT_0);

    memset(&carg, 0, sizeof(carg));
    carg.h = h;
    carg.dl = OS_DEADLINE_MS(60);
    close_th = CreateThread(NULL, 0u, w3_gpio_close_worker, &carg, 0u, NULL);
    TEST_CHECK(close_th != NULL);
    while (os_gpio_abort(h).code == OS_OK)
      {
        SwitchToThread();
      }

    /* Detach during CLOSING returns OS_CANCELLED immediately (no active cb) */
    dret = os_gpio_set_listener(h, NULL, OS_GPIO_EDGE_NONE);
    TEST_CHECK(dret.code == OS_CANCELLED);

    /* Close times out and cancels back to OPEN while Thread C holds irq_cfg_lock */
    TEST_CHECK(WaitForSingleObject(close_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(close_th);
    TEST_CHECK(carg.res.code == OS_TIMEOUT);

    /* Release Thread C: on OS_IO_ERROR, sync_hw_irq_edge() MUST re-observe
     * bumped irq_cfg_seq and converge to FALLING (wait_mask only), then
     * wait_edge's out_disarm disarms to NONE.
     */
    hw.saw_mask_bits = 0u;
    SetEvent(hw.release_both_ev);
    TEST_CHECK(WaitForSingleObject(wait_th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(wait_th);
    TEST_CHECK(warg.res.code == OS_IO_ERROR);
    TEST_CHECK((hw.saw_mask_bits & (1u << OS_GPIO_PHYS_EDGE_FALLING)) != 0u);
    TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
    TEST_CHECK(dev_store.hw_phys_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

    /* Part C: Persistent failure on unchanged irq_cfg_seq MUST terminate
     * immediately without infinite retry (single backend call).
     */
    {
      uint32_t calls_before = hw.set_irq_calls;
      hw.fail_next_any = true;
      TEST_CHECK(os_gpio_set_listener(h, &lst,
                                      OS_GPIO_EDGE_ACTIVATE).code == OS_IO_ERROR);
      /* install fails on RISING (+1 call); rollback sees desired NONE == NONE (0) */
      TEST_CHECK(hw.set_irq_calls == calls_before + 1u);
      TEST_CHECK(hw.irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);
    }

    TEST_CHECK(os_gpio_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    CloseHandle(hw.entered_both_ev);
    CloseHandle(hw.release_both_ev);
    os_gpio_family_reset();
  }

  return 0;
}

int main(void)
{
  if (test_lifecycle_and_handles() != 0)
    {
      return 1;
    }
  if (test_polarity_and_io() != 0)
    {
      return 1;
    }
  if (test_caps_and_info_state() != 0)
    {
      return 1;
    }
  if (test_edge_mapping_and_union() != 0)
    {
      return 1;
    }
  if (test_wait_edge_timeout_and_abort() != 0)
    {
      return 1;
    }
  if (test_listener_drain_no_uaf() != 0)
    {
      return 1;
    }
  if (test_debounce_suppression() != 0)
    {
      return 1;
    }
  if (test_family_reset_across_reboot() != 0)
    {
      return 1;
    }
  if (test_repeated_reopen_cycles() != 0)
    {
      return 1;
    }
  if (test_register_untrusted_dtb_validation() != 0)
    {
      return 1;
    }
  if (test_concurrent_listener_and_wait_edge() != 0)
    {
      return 1;
    }
  if (test_w3_gpio_1_close_timeout_rollback_concurrency() != 0)
    {
      return 1;
    }
  if (test_w3_gpio_2_debounce_reset_no_late_callback() != 0)
    {
      return 1;
    }
  if (test_w3_gpio_3_toggle_fallback_rereg_and_bad_ctx() != 0)
    {
      return 1;
    }
  if (test_gb_p3_gpio_r2_set_listener_during_reset_pass1b() != 0)
    {
      return 1;
    }
  if (test_v3_gpio_latched_edge_and_caps() != 0)
    {
      return 1;
    }
  if (test_d2_gpio_fail_closed_close() != 0)
    {
      return 1;
    }
  if (test_f7_gpio_shutdown_quarantine() != 0)
    {
      return 1;
    }
  if (test_f1_listener_detach_close_cancel_and_error_sync_race() != 0)
    {
      return 1;
    }

  printf("ALL typed_gpio_family tests PASSED\n");
  return 0;
}
