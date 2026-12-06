#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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
} mock_gpio_hw;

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
      prev_max = hw->set_irq_max_inflight;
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
  g_hw[idx].line = os_gpio_backend_register(d, &g_hw[idx].base);
  return g_hw[idx].line != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_GPIO, 0u, 0u };
}

static const os_driver g_mock_drv =
{
  "mock_gpio", mock_gpio_probe, 0u, 1u, 0u, 0u
};

static const os_driver_entry g_drv_entries[1] =
{
  { "test,gpio", &g_mock_drv, NULL, 0u, NULL, 0u, 0u }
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

    g_aliases[0] = (os_alias_entry){ "led0", OS_FAMILY_GPIO, false, NULL };
    g_aliases[1] = (os_alias_entry){ "phy_rst", OS_FAMILY_GPIO, false, NULL };
    g_aliases[2] = (os_alias_entry){ "dip0", OS_FAMILY_GPIO, false, NULL };
    g_aliases[3] = (os_alias_entry){ "key0", OS_FAMILY_GPIO, false, NULL };
    g_aliases[4] = (os_alias_entry){ "irq_ah", OS_FAMILY_GPIO, false, NULL };
    g_aliases[5] = (os_alias_entry){ "irq_al", OS_FAMILY_GPIO, false, NULL };
    g_aliases[6] = (os_alias_entry){ "missing_opt", OS_FAMILY_GPIO, true, NULL };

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

  os_gpio_backend_irq_event(g_hw[4].line, true);
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(cl.last.level == OS_GPIO_ACTIVE);
  TEST_CHECK(cl.last.seq == 1u);
  TEST_CHECK(cl.last.timestamp_ns > 0u);

  TEST_CHECK(os_gpio_set_listener(ah, &cl.base, OS_GPIO_EDGE_DEACTIVATE).code == OS_OK);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_FALLING);

  os_gpio_backend_irq_event(g_hw[4].line, false);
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
  for (tries = 0u; tries < 200u && g_hw[5].irq_edge_mask != OS_GPIO_PHYS_EDGE_BOTH; tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(g_hw[5].irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

  /* Fire FALLING (ACTIVATE): listener receives it, wait_edge stays blocked */
  os_gpio_backend_irq_event(g_hw[5].line, false);
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(WaitForSingleObject(th, 20u) == WAIT_TIMEOUT);

  /* Fire RISING (DEACTIVATE): wait_edge receives it, listener does not */
  os_gpio_backend_irq_event(g_hw[5].line, true);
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
  for (tries = 0u; tries < 200u && g_hw[4].irq_edge_mask != OS_GPIO_PHYS_EDGE_BOTH; tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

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
  for (tries = 0u; tries < 200u && g_hw[4].irq_edge_mask != OS_GPIO_PHYS_EDGE_RISING; tries++)
    {
      Sleep(5);
    }
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_RISING);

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
  os_gpio_backend_irq_event(arg->line, arg->phys_high);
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
  /* Hardware EXTI must already be disarmed */
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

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
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_BOTH);

  uarg.gpio = ah;
  uarg.res = OS_RESULT_OK;
  close_th = CreateThread(NULL, 0u, close_drain_thread_fn, &uarg, 0u, NULL);
  TEST_CHECK(close_th != NULL);
  TEST_CHECK(WaitForSingleObject(close_th, 50u) == WAIT_TIMEOUT);
  TEST_CHECK(g_hw[4].irq_edge_mask == OS_GPIO_PHYS_EDGE_NONE);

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

  /* Burst of 6 rapid bounces within < 5ms (debounce_ms = 25) */
  os_gpio_backend_irq_event(g_hw[3].line, false);
  os_gpio_backend_irq_event(g_hw[3].line, true);
  os_gpio_backend_irq_event(g_hw[3].line, false);
  os_gpio_backend_irq_event(g_hw[3].line, true);
  os_gpio_backend_irq_event(g_hw[3].line, false);
  os_gpio_backend_irq_event(g_hw[3].line, true);

  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(cl.last.edge == OS_GPIO_EDGE_ACTIVATE);
  TEST_CHECK(cl.last.level == OS_GPIO_ACTIVE);
  TEST_CHECK(os_gpio_get_state(key, &st).code == OS_OK && st.edge_count == 1u);

  /* Wait past 25ms debounce window, release button (phys HIGH -> DEACTIVATE) */
  Sleep(35);
  os_gpio_backend_irq_event(g_hw[3].line, true);
  /* Listener only watches ACTIVATE -> release updates stable state, no callback */
  TEST_CHECK(cl.count == 1u);
  TEST_CHECK(os_gpio_get_state(key, &st).code == OS_OK && st.edge_count == 1u);

  /* Wait past 25ms debounce window, second clean press -> delivered */
  Sleep(35);
  os_gpio_backend_irq_event(g_hw[3].line, false);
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
  TEST_CHECK(os_gpio_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 2. OUTPUT direction with IRQ capability must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_OUTPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_OUTPUT;
  cfg.debounce_ms = 0u;
  TEST_CHECK(os_gpio_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 3. INPUT direction with OUTPUT capability must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_OUTPUT;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 0u;
  TEST_CHECK(os_gpio_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 4. debounce_ms > 0 without IRQ capability must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 10u;
  TEST_CHECK(os_gpio_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 5. Boundary debounce_ms == 60000u with valid INPUT|IRQ must succeed */
  memset(&cfg, 0, sizeof(cfg));
  cfg.caps = OS_GPIO_CAP_INPUT | OS_GPIO_CAP_IRQ;
  cfg.initial_direction = OS_GPIO_DIR_INPUT;
  cfg.debounce_ms = 60000u;
  TEST_CHECK(os_gpio_backend_register(&desc, &tmp_hw.base) == &tmp_dev);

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
          os_gpio_backend_irq_event(arg->line, (i & 8u) != 0u);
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

  printf("ALL typed_gpio_family tests PASSED\n");
  return 0;
}
