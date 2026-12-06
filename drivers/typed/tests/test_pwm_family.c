#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/pwm.h>
#include <nuttx/typed/backend/pwm_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/types.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#endif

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

typedef struct mock_pwm_hw
{
  os_pwm_backend base;
  os_pwm_dev    *ch;
  spinlock_t     lock;
  uint32_t       timer_clk_hz;
  uint64_t       period_ns;
  uint64_t       pulse_ns;
  uint32_t       duty_ppm;
  uint32_t       resolution_steps;
  bool           is_open;
  bool           is_running;
  bool           fail_next_open;
  bool           block_next_set_duty;
  sem_t          duty_entered_sem;
  sem_t          duty_release_sem;
  uint32_t       open_calls;
  uint32_t       close_calls;
  uint32_t       start_calls;
  uint32_t       stop_calls;
  uint32_t       set_duty_calls;
  uint32_t       set_pulse_calls;
  uint32_t       set_period_duty_calls;
  uint32_t       set_period_pulse_calls;
  uint32_t       get_info_calls;
  uint32_t       get_state_calls;
  uint32_t       shutdown_calls;
} mock_pwm_hw;

static uint32_t calc_resolution_steps(uint32_t clk_hz, uint64_t period_ns)
{
  uint64_t ticks = ((uint64_t)clk_hz * period_ns) / UINT64_C(1000000000);
  if (ticks == 0u)
    {
      return 1u;
    }
  if (ticks > UINT32_C(65534))
    {
      return UINT32_C(65534);
    }
  return (uint32_t)ticks;
}

static os_result mock_pwm_open(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->open_calls++;
  if (hw->fail_next_open)
    {
      hw->fail_next_open = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_PWM, 0u, 0u };
    }

  hw->is_open = true;
  if (hw->ch != NULL)
    {
      hw->period_ns = hw->ch->config.initial_period_ns;
      hw->duty_ppm  = hw->ch->config.initial_duty_ppm;
      hw->pulse_ns  = (hw->period_ns * (uint64_t)hw->duty_ppm) /
                      (uint64_t)OS_PWM_DUTY_PPM_MAX;
      hw->resolution_steps = calc_resolution_steps(hw->timer_clk_hz,
                                                   hw->period_ns);
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_close(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->close_calls++;
  hw->is_open = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_start(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->start_calls++;
  hw->is_running = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_stop(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->stop_calls++;
  hw->is_running = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_set_duty_ppm(os_pwm_backend *b, uint32_t duty_ppm)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  bool should_block = false;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  if (hw->block_next_set_duty)
    {
      hw->block_next_set_duty = false;
      should_block = true;
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (should_block)
    {
      (void)nxsem_post(&hw->duty_entered_sem);
      (void)nxsem_wait_uninterruptible(&hw->duty_release_sem);
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->set_duty_calls++;
  hw->duty_ppm = duty_ppm;
  hw->pulse_ns = (hw->period_ns * (uint64_t)duty_ppm) /
                 (uint64_t)OS_PWM_DUTY_PPM_MAX;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_set_pulse_ns(os_pwm_backend *b, uint64_t pulse_ns)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  if (pulse_ns > hw->period_ns)
    {
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_PWM, 0u, 0u };
    }

  hw->set_pulse_calls++;
  hw->pulse_ns = pulse_ns;
  hw->duty_ppm = (uint32_t)((pulse_ns * (uint64_t)OS_PWM_DUTY_PPM_MAX) /
                            hw->period_ns);
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_set_period_duty(os_pwm_backend *b,
                                          uint64_t period_ns,
                                          uint32_t duty_ppm)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->set_period_duty_calls++;
  hw->period_ns = period_ns;
  hw->duty_ppm = duty_ppm;
  hw->pulse_ns = (period_ns * (uint64_t)duty_ppm) /
                 (uint64_t)OS_PWM_DUTY_PPM_MAX;
  hw->resolution_steps = calc_resolution_steps(hw->timer_clk_hz, period_ns);
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_set_period_pulse(os_pwm_backend *b,
                                           uint64_t period_ns,
                                           uint64_t pulse_ns)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->set_period_pulse_calls++;
  hw->period_ns = period_ns;
  hw->pulse_ns = pulse_ns;
  hw->duty_ppm = (uint32_t)((pulse_ns * (uint64_t)OS_PWM_DUTY_PPM_MAX) /
                            period_ns);
  hw->resolution_steps = calc_resolution_steps(hw->timer_clk_hz, period_ns);
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_get_info(os_pwm_backend *b, os_pwm_info *out)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->get_info_calls++;
  out->timer_clk_hz = hw->timer_clk_hz;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_get_state(os_pwm_backend *b, os_pwm_state *out)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->get_state_calls++;
  out->actual_period_ns = hw->period_ns;
  out->actual_pulse_ns  = hw->pulse_ns;
  out->actual_duty_ppm  = hw->duty_ppm;
  out->resolution_steps = hw->resolution_steps;
  out->running          = hw->is_running;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_pwm_shutdown(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->shutdown_calls++;
  hw->is_running = false;
  hw->is_open = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_pwm_backend_ops g_mock_ops_full =
{
  .open             = mock_pwm_open,
  .close            = mock_pwm_close,
  .start            = mock_pwm_start,
  .stop             = mock_pwm_stop,
  .set_duty_ppm     = mock_pwm_set_duty_ppm,
  .set_pulse_ns     = mock_pwm_set_pulse_ns,
  .set_period_duty  = mock_pwm_set_period_duty,
  .set_period_pulse = mock_pwm_set_period_pulse,
  .get_info         = mock_pwm_get_info,
  .get_state        = mock_pwm_get_state,
  .shutdown         = mock_pwm_shutdown
};

static const os_pwm_backend_ops g_mock_ops_fixed_only =
{
  .open             = mock_pwm_open,
  .close            = mock_pwm_close,
  .start            = mock_pwm_start,
  .stop             = mock_pwm_stop,
  .set_duty_ppm     = mock_pwm_set_duty_ppm,
  .set_pulse_ns     = mock_pwm_set_pulse_ns,
  .set_period_duty  = NULL,
  .set_period_pulse = NULL,
  .get_info         = mock_pwm_get_info,
  .get_state        = mock_pwm_get_state,
  .shutdown         = mock_pwm_shutdown
};

#define MOCK_PWM_COUNT 3u

static os_pwm_dev             g_pwm_devs[MOCK_PWM_COUNT];
static mock_pwm_hw            g_hw[MOCK_PWM_COUNT];
static os_pwm_family_config_t g_fcfg[MOCK_PWM_COUNT];
static os_device_desc         g_devs[MOCK_PWM_COUNT];
static os_alias_entry         g_aliases[4];

static const char *const k_dev_names[MOCK_PWM_COUNT] =
{
  "pwm_led",   /* 0: mutable 1 kHz, ACTIVE_HIGH, IDLE_LOW */
  "pwm_ch1",   /* 1: fixed 20 kHz, ACTIVE_HIGH, IDLE_LOW */
  "pwm_ch2"    /* 2: fixed 20 kHz, ACTIVE_LOW, IDLE_HIGH */
};

static int find_mock_idx(const char *name)
{
  uint32_t i;

  for (i = 0u; i < MOCK_PWM_COUNT; i++)
    {
      if (strcmp(name, k_dev_names[i]) == 0)
        {
          return (int)i;
        }
    }
  return -1;
}

static os_result mock_pwm_probe(const os_device_desc *d, const uint8_t *c)
{
  int idx = find_mock_idx(d->name);
  (void)c;

  if (idx < 0)
    {
      return (os_result){ OS_NOT_FOUND, OS_DOMAIN_PWM, 0u, 0u };
    }

  ((os_device_desc *)(uintptr_t)d)->family_config = (uint8_t *)&g_fcfg[idx];
  g_hw[idx].ch = os_pwm_backend_register(d, &g_hw[idx].base);
  return g_hw[idx].ch != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_PWM, 0u, 0u };
}

static const os_driver g_mock_drv =
{
  "mock_pwm", mock_pwm_probe, 0u, 1u, 0u, 0u
};

static const os_driver_entry g_drv_entries[1] =
{
  { "test,pwm", &g_mock_drv, NULL, 0u, NULL, 0u, 0u }
};

static const os_family_entry g_fam_entries[1] =
{
  {
    .name = "pwm",
    .family = OS_FAMILY_PWM,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = 0u,
    .dev_pool = (uint8_t *)g_pwm_devs,
    .dev_stride = sizeof(os_pwm_dev),
    .dev_capacity = MOCK_PWM_COUNT,
    .reset = os_pwm_family_reset
  }
};

static int setup_mock_pwm_platform(void)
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
    "led_pwm\0"              /* 12 */
    "fan_pwm\0"              /* 20 */
    "aux_pwm\0"              /* 28 */
    "phandle\0"              /* 36 */
    "compatible\0"           /* 44 */
    "family\0"               /* 55 */
    "init-level\0"           /* 62 */
    "format-version\0"       /* 73 */
    "crc32\0"                /* 88 */
    "firmware-fingerprint\0"; /* 94 */
  size_t str_len = sizeof(strs) - 1u;

  os_platform_reset();

  for (i = 0u; i < MOCK_PWM_COUNT; i++)
    {
      memset(&g_hw[i], 0, sizeof(g_hw[i]));
      spin_lock_init(&g_hw[i].lock);
      g_hw[i].timer_clk_hz = UINT32_C(275000000);
      memset(&g_fcfg[i], 0, sizeof(g_fcfg[i]));
    }

  /* 0: pwm_led - mutable 1 kHz (1,000,000 ns), ACTIVE_HIGH, IDLE_LOW */
  g_fcfg[0].initial_period_ns = OS_PWM_FREQ_HZ(1000u);
  g_fcfg[0].initial_duty_ppm  = 0u;
  g_fcfg[0].polarity          = OS_PWM_POLARITY_ACTIVE_HIGH;
  g_fcfg[0].idle_level        = OS_PWM_IDLE_LOW;
  g_fcfg[0].period_mutable    = true;
  g_hw[0].base.ops            = &g_mock_ops_full;
  g_hw[0].period_ns           = g_fcfg[0].initial_period_ns;
  g_hw[0].duty_ppm            = g_fcfg[0].initial_duty_ppm;
  g_hw[0].pulse_ns            = 0u;
  g_hw[0].resolution_steps    = calc_resolution_steps(g_hw[0].timer_clk_hz,
                                                      g_hw[0].period_ns);

  /* 1: pwm_ch1 - fixed 20 kHz (50,000 ns), ACTIVE_HIGH, IDLE_LOW */
  g_fcfg[1].initial_period_ns = OS_PWM_FREQ_HZ(20000u);
  g_fcfg[1].initial_duty_ppm  = UINT32_C(250000);
  g_fcfg[1].polarity          = OS_PWM_POLARITY_ACTIVE_HIGH;
  g_fcfg[1].idle_level        = OS_PWM_IDLE_LOW;
  g_fcfg[1].period_mutable    = false;
  g_hw[1].base.ops            = &g_mock_ops_fixed_only;
  g_hw[1].period_ns           = g_fcfg[1].initial_period_ns;
  g_hw[1].duty_ppm            = g_fcfg[1].initial_duty_ppm;
  g_hw[1].pulse_ns            = (g_hw[1].period_ns * g_hw[1].duty_ppm) /
                                OS_PWM_DUTY_PPM_MAX;
  g_hw[1].resolution_steps    = calc_resolution_steps(g_hw[1].timer_clk_hz,
                                                      g_hw[1].period_ns);

  /* 2: pwm_ch2 - fixed 20 kHz (50,000 ns), ACTIVE_LOW, IDLE_HIGH */
  g_fcfg[2].initial_period_ns = OS_PWM_FREQ_HZ(20000u);
  g_fcfg[2].initial_duty_ppm  = UINT32_C(500000);
  g_fcfg[2].polarity          = OS_PWM_POLARITY_ACTIVE_LOW;
  g_fcfg[2].idle_level        = OS_PWM_IDLE_HIGH;
  g_fcfg[2].period_mutable    = false;
  g_hw[2].base.ops            = &g_mock_ops_full;
  g_hw[2].period_ns           = g_fcfg[2].initial_period_ns;
  g_hw[2].duty_ppm            = g_fcfg[2].initial_duty_ppm;
  g_hw[2].pulse_ns            = (g_hw[2].period_ns * g_hw[2].duty_ppm) /
                                OS_PWM_DUTY_PPM_MAX;
  g_hw[2].resolution_steps    = calc_resolution_steps(g_hw[2].timer_clk_hz,
                                                      g_hw[2].period_ns);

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
  PU32(73u, OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(slen + 12u);
  PU32(88u, 0u);
  PZERO(94u, OS_DTB_FINGERPRINT_BYTES);
  PSTR(0u, "mock-pwm");
  NODE("chosen"); ENDN();
  NODE("aliases");
    PSTR(12u, "pwm_led");
    PSTR(20u, "pwm_ch1");
    PSTR(28u, "pwm_ch2");
  ENDN();
  NODE("providers"); PU32(6u, 0u); ENDN();
  NODE("devices"); PU32(6u, MOCK_PWM_COUNT);
  for (i = 0u; i < MOCK_PWM_COUNT; i++)
    {
      NODE(k_dev_names[i]);
        PU32(36u, i + 1u);
        PSTR(44u, "test,pwm");
        PSTR(55u, "pwm");
        PU32(62u, OS_INIT_LEVEL_BUS);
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

    g_aliases[0] = (os_alias_entry){ "led_pwm", OS_FAMILY_PWM, false, NULL };
    g_aliases[1] = (os_alias_entry){ "fan_pwm", OS_FAMILY_PWM, false, NULL };
    g_aliases[2] = (os_alias_entry){ "aux_pwm", OS_FAMILY_PWM, false, NULL };
    g_aliases[3] = (os_alias_entry){ "missing_opt", OS_FAMILY_PWM, true, NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers            = g_drv_entries;
    bd.driver_count       = 1u;
    bd.families           = g_fam_entries;
    bd.family_count       = 1u;
    bd.devices            = g_devs;
    bd.device_capacity    = MOCK_PWM_COUNT;
    bd.config_arena       = arena;
    bd.config_arena_bytes = sizeof(arena);
    bd.aliases            = g_aliases;
    bd.alias_count        = 4u;
    bd.system_clock_hz    = UINT64_C(550000000);

    boot_res = os_platform_boot(blob, tot, &bd);
    TEST_CHECK(boot_res.code == OS_OK);
  }

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 1: open/open_path/close/reopen/busy/stale-gen & open failure rollback
 * ------------------------------------------------------------------------ */
static int test_lifecycle_and_handles(void)
{
  static const os_pwm_alias k_led = { "led_pwm", false };
  static const os_pwm_alias k_opt = { "missing_opt", true };
  static const os_pwm_alias k_req_missing = { "nonexistent_req", false };
  os_pwm h1 = OS_PWM_INVALID;
  os_pwm h2 = OS_PWM_INVALID;
  os_pwm_info info;
  os_pwm_state state;

  TEST_CHECK(setup_mock_pwm_platform() == 0);

  /* Invalid handles & NULL arguments */
  TEST_CHECK(os_pwm_open(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_open(&k_led, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_open_path(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_open_path("/dev/typed/led_pwm", NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_start(OS_PWM_INVALID).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_stop(OS_PWM_INVALID).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_duty_ppm(OS_PWM_INVALID, 0u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_pulse_ns(OS_PWM_INVALID, 0u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_period_duty(OS_PWM_INVALID, 1000u, 500000u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_period_pulse(OS_PWM_INVALID, 1000u, 500u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_get_info(OS_PWM_INVALID, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_get_state(OS_PWM_INVALID, &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_close(OS_PWM_INVALID, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Missing optional vs required alias */
  TEST_CHECK(os_pwm_open(&k_opt, &h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_open(&k_req_missing, &h1).code == OS_INVALID_ARGUMENT);

  /* Backend open failure must roll back session state so retry succeeds */
  g_hw[0].fail_next_open = true;
  TEST_CHECK(os_pwm_open(&k_led, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u);
  TEST_CHECK(!g_hw[0].is_open);

  /* Open via alias */
  TEST_CHECK(os_pwm_open(&k_led, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u);
  TEST_CHECK(g_hw[0].is_open);

  /* Single-channel exclusivity across open & open_path (alias & device name) */
  TEST_CHECK(os_pwm_open(&k_led, &h2).code == OS_BUSY);
  TEST_CHECK(h2.v == 0u);
  TEST_CHECK(os_pwm_open_path("/dev/typed/led_pwm", &h2).code == OS_BUSY);
  TEST_CHECK(os_pwm_open_path("/dev/typed/pwm_led", &h2).code == OS_BUSY);

  /* Close and verify stale handle rejection across all APIs */
  TEST_CHECK(os_pwm_close(h1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(!g_hw[0].is_open);
  TEST_CHECK(g_hw[0].close_calls == 1u);
  TEST_CHECK(os_pwm_start(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_stop(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_duty_ppm(h1, 500000u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_pulse_ns(h1, 1000u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_period_duty(h1, 100000u, 500000u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_set_period_pulse(h1, 100000u, 50000u).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_get_info(h1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_get_state(h1, &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Reopen via open_path (alias) and confirm generation incremented */
  TEST_CHECK(os_pwm_open_path("/dev/typed/led_pwm", &h2).code == OS_OK);
  TEST_CHECK(h2.v != 0u && h2.v != h1.v);
  TEST_CHECK(os_pwm_start(h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_pwm_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Reopen via open_path (physical device name) */
  TEST_CHECK(os_pwm_open_path("/dev/typed/pwm_led", &h2).code == OS_OK);
  TEST_CHECK(os_pwm_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 2: start/stop idempotency, auto-stop on close, repeated reopen cycles
 * ------------------------------------------------------------------------ */
static int test_start_stop_and_auto_stop_on_close(void)
{
  static const os_pwm_alias k_led = { "led_pwm", false };
  os_pwm h = OS_PWM_INVALID;
  os_pwm prev = OS_PWM_INVALID;
  os_pwm_state st;
  uint32_t cycle;

  TEST_CHECK(setup_mock_pwm_platform() == 0);

  /* Start -> idempotent start -> stop -> idempotent stop -> close (no extra stop) */
  TEST_CHECK(os_pwm_open(&k_led, &h).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(h, &st).code == OS_OK && !st.running);

  TEST_CHECK(os_pwm_stop(h).code == OS_OK);
  TEST_CHECK(g_hw[0].stop_calls == 0u);

  TEST_CHECK(os_pwm_start(h).code == OS_OK);
  TEST_CHECK(g_hw[0].start_calls == 1u && g_hw[0].is_running);
  TEST_CHECK(os_pwm_get_state(h, &st).code == OS_OK && st.running);

  /* Idempotent start does not double-invoke backend start */
  TEST_CHECK(os_pwm_start(h).code == OS_OK);
  TEST_CHECK(g_hw[0].start_calls == 1u);

  TEST_CHECK(os_pwm_stop(h).code == OS_OK);
  TEST_CHECK(g_hw[0].stop_calls == 1u && !g_hw[0].is_running);
  TEST_CHECK(os_pwm_get_state(h, &st).code == OS_OK && !st.running);

  /* Closing already-stopped channel calls close without extra stop */
  TEST_CHECK(os_pwm_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hw[0].stop_calls == 1u);
  TEST_CHECK(g_hw[0].close_calls == 1u);

  /* Closing while running MUST automatically stop before closing */
  TEST_CHECK(os_pwm_open(&k_led, &h).code == OS_OK);
  TEST_CHECK(os_pwm_start(h).code == OS_OK);
  TEST_CHECK(g_hw[0].is_running);
  TEST_CHECK(os_pwm_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(!g_hw[0].is_running);
  TEST_CHECK(!g_hw[0].is_open);
  TEST_CHECK(g_hw[0].stop_calls == 2u);
  TEST_CHECK(g_hw[0].close_calls == 2u);

  /* Repeated open -> start -> stop -> close -> open cycles */
  for (cycle = 0u; cycle < 5u; cycle++)
    {
      TEST_CHECK(os_pwm_open(&k_led, &h).code == OS_OK);
      TEST_CHECK(h.v != prev.v);
      if (prev.v != 0u)
        {
          TEST_CHECK(os_pwm_start(prev).code == OS_NOT_FOUND);
        }
      TEST_CHECK(os_pwm_set_duty_ppm(h, cycle * UINT32_C(200000)).code == OS_OK);
      TEST_CHECK(os_pwm_start(h).code == OS_OK);
      TEST_CHECK(os_pwm_get_state(h, &st).code == OS_OK && st.running);
      TEST_CHECK(os_pwm_stop(h).code == OS_OK);
      TEST_CHECK(os_pwm_get_state(h, &st).code == OS_OK && !st.running);
      TEST_CHECK(os_pwm_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
      prev = h;
    }

  TEST_CHECK(g_hw[0].open_calls == 7u);
  TEST_CHECK(g_hw[0].close_calls == 7u);
  TEST_CHECK(g_hw[0].start_calls == 7u);
  TEST_CHECK(g_hw[0].stop_calls == 7u);

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 3: duty_ppm (0% / 50% / 100% / out-of-range) & pulse_ns bounds
 * ------------------------------------------------------------------------ */
static int test_duty_ppm_and_pulse_ns(void)
{
  static const os_pwm_alias k_fan = { "fan_pwm", false };
  os_pwm fan = OS_PWM_INVALID;
  os_pwm_state st;

  TEST_CHECK(setup_mock_pwm_platform() == 0);
  TEST_CHECK(os_pwm_open(&k_fan, &fan).code == OS_OK);

  /* 0% duty */
  TEST_CHECK(os_pwm_set_duty_ppm(fan, 0u).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(fan, &st).code == OS_OK);
  TEST_CHECK(st.actual_duty_ppm == 0u && st.actual_pulse_ns == 0u);

  /* 50% duty on 20 kHz (50,000 ns period -> 25,000 ns pulse) */
  TEST_CHECK(os_pwm_set_duty_ppm(fan, UINT32_C(500000)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(fan, &st).code == OS_OK);
  TEST_CHECK(st.actual_period_ns == UINT64_C(50000));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(500000));
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(25000));

  /* 100% full duty */
  TEST_CHECK(os_pwm_set_duty_ppm(fan, OS_PWM_DUTY_PPM_MAX).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(fan, &st).code == OS_OK);
  TEST_CHECK(st.actual_duty_ppm == OS_PWM_DUTY_PPM_MAX);
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(50000));

  /* Out-of-range duty_ppm rejected without touching backend */
  {
    uint32_t before = g_hw[1].set_duty_calls;
    TEST_CHECK(os_pwm_set_duty_ppm(fan, OS_PWM_DUTY_PPM_MAX + 1u).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_pwm_set_duty_ppm(fan, UINT32_MAX).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(g_hw[1].set_duty_calls == before);
  }

  /* pulse_ns valid boundary values: 0, 12500 (25%), 50000 (100%) */
  TEST_CHECK(os_pwm_set_pulse_ns(fan, 0u).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(fan, &st).code == OS_OK && st.actual_pulse_ns == 0u);

  TEST_CHECK(os_pwm_set_pulse_ns(fan, UINT64_C(12500)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(fan, &st).code == OS_OK);
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(12500));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(250000));

  TEST_CHECK(os_pwm_set_pulse_ns(fan, UINT64_C(50000)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(fan, &st).code == OS_OK);
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(50000));
  TEST_CHECK(st.actual_duty_ppm == OS_PWM_DUTY_PPM_MAX);

  /* Out-of-range pulse_ns (> 50000 ns) rejected without touching backend */
  {
    uint32_t before = g_hw[1].set_pulse_calls;
    TEST_CHECK(os_pwm_set_pulse_ns(fan, UINT64_C(50001)).code ==
               OS_INVALID_ARGUMENT);
    TEST_CHECK(os_pwm_set_pulse_ns(fan, UINT64_MAX).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(g_hw[1].set_pulse_calls == before);
  }

  TEST_CHECK(os_pwm_close(fan, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 4: Fixed vs mutable period policy & set_period_duty/set_period_pulse
 * ------------------------------------------------------------------------ */
static int test_period_policy_and_updates(void)
{
  static const os_pwm_alias k_led = { "led_pwm", false };
  static const os_pwm_alias k_fan = { "fan_pwm", false };
  static const os_pwm_alias k_aux = { "aux_pwm", false };
  os_pwm led = OS_PWM_INVALID;
  os_pwm fan = OS_PWM_INVALID;
  os_pwm aux = OS_PWM_INVALID;
  os_pwm_state st;

  TEST_CHECK(setup_mock_pwm_platform() == 0);
  TEST_CHECK(os_pwm_open(&k_led, &led).code == OS_OK);
  TEST_CHECK(os_pwm_open(&k_fan, &fan).code == OS_OK);
  TEST_CHECK(os_pwm_open(&k_aux, &aux).code == OS_OK);

  /* Fixed-period channels MUST return OS_PERMISSION_DENIED even if backend has ops */
  TEST_CHECK(os_pwm_set_period_duty(fan, OS_PWM_FREQ_HZ(10000u), UINT32_C(500000)).code ==
             OS_PERMISSION_DENIED);
  TEST_CHECK(os_pwm_set_period_pulse(fan, OS_PWM_FREQ_HZ(10000u), UINT64_C(50000)).code ==
             OS_PERMISSION_DENIED);
  TEST_CHECK(os_pwm_set_period_duty(aux, OS_PWM_FREQ_HZ(10000u), UINT32_C(500000)).code ==
             OS_PERMISSION_DENIED);
  TEST_CHECK(os_pwm_set_period_pulse(aux, OS_PWM_FREQ_HZ(10000u), UINT64_C(50000)).code ==
             OS_PERMISSION_DENIED);
  TEST_CHECK(g_hw[2].set_period_duty_calls == 0u);
  TEST_CHECK(g_hw[2].set_period_pulse_calls == 0u);

  /* Invalid arguments on set_period_* return OS_INVALID_ARGUMENT */
  TEST_CHECK(os_pwm_set_period_duty(led, 0u, UINT32_C(500000)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_set_period_duty(led, UINT64_C(100000), OS_PWM_DUTY_PPM_MAX + 1u).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_set_period_pulse(led, 0u, 0u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_set_period_pulse(led, UINT64_C(100000), UINT64_C(100001)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(g_hw[0].set_period_duty_calls == 0u);
  TEST_CHECK(g_hw[0].set_period_pulse_calls == 0u);

  /* Mutable-period channel: set_period_duty -> 5 kHz (200,000 ns), 40% */
  TEST_CHECK(os_pwm_set_period_duty(led, OS_PWM_FREQ_HZ(5000u), UINT32_C(400000)).code ==
             OS_OK);
  TEST_CHECK(g_hw[0].set_period_duty_calls == 1u);
  TEST_CHECK(os_pwm_get_state(led, &st).code == OS_OK);
  TEST_CHECK(st.actual_period_ns == UINT64_C(200000));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(400000));
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(80000));

  /* After period shrank to 200,000 ns, pulse_ns > 200,000 ns must be rejected */
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(200001)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(100000)).code == OS_OK);

  /* Mutable-period channel: set_period_pulse -> 250 Hz (4,000,000 ns), 1,000,000 ns (25%) */
  TEST_CHECK(os_pwm_set_period_pulse(led, UINT64_C(4000000), UINT64_C(1000000)).code ==
             OS_OK);
  TEST_CHECK(g_hw[0].set_period_pulse_calls == 1u);
  TEST_CHECK(os_pwm_get_state(led, &st).code == OS_OK);
  TEST_CHECK(st.actual_period_ns == UINT64_C(4000000));
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(1000000));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(250000));

  /* After period expanded to 4,000,000 ns, pulse_ns == 3,000,000 ns is accepted */
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(3000000)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(led, &st).code == OS_OK);
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(3000000));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(750000));

  /* Multi-instance isolation: closing fan does not affect led or aux */
  TEST_CHECK(os_pwm_start(led).code == OS_OK);
  TEST_CHECK(os_pwm_start(aux).code == OS_OK);
  TEST_CHECK(os_pwm_close(fan, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(led, &st).code == OS_OK && st.running);
  TEST_CHECK(os_pwm_get_state(aux, &st).code == OS_OK && st.running);

  TEST_CHECK(os_pwm_close(led, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_pwm_close(aux, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 5: Static get_info vs dynamic get_state separation
 * ------------------------------------------------------------------------ */
static int test_get_info_and_get_state(void)
{
  static const os_pwm_alias k_led = { "led_pwm", false };
  static const os_pwm_alias k_aux = { "aux_pwm", false };
  os_pwm led = OS_PWM_INVALID;
  os_pwm aux = OS_PWM_INVALID;
  os_pwm_info info;
  os_pwm_state st;

  TEST_CHECK(setup_mock_pwm_platform() == 0);
  TEST_CHECK(os_pwm_open(&k_led, &led).code == OS_OK);
  TEST_CHECK(os_pwm_open(&k_aux, &aux).code == OS_OK);

  /* NULL output pointers rejected */
  TEST_CHECK(os_pwm_get_info(led, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_get_state(led, NULL).code == OS_INVALID_ARGUMENT);

  /* Static info on mutable ACTIVE_HIGH / IDLE_LOW channel */
  TEST_CHECK(os_pwm_get_info(led, &info).code == OS_OK);
  TEST_CHECK(info.timer_clk_hz == UINT32_C(275000000));
  TEST_CHECK(info.polarity == OS_PWM_POLARITY_ACTIVE_HIGH);
  TEST_CHECK(info.idle_level == OS_PWM_IDLE_LOW);
  TEST_CHECK(info.period_mutable == true);

  /* Static info on fixed ACTIVE_LOW / IDLE_HIGH channel */
  TEST_CHECK(os_pwm_get_info(aux, &info).code == OS_OK);
  TEST_CHECK(info.timer_clk_hz == UINT32_C(275000000));
  TEST_CHECK(info.polarity == OS_PWM_POLARITY_ACTIVE_LOW);
  TEST_CHECK(info.idle_level == OS_PWM_IDLE_HIGH);
  TEST_CHECK(info.period_mutable == false);

  /* Dynamic state reflects initial values and updates after start/duty changes */
  TEST_CHECK(os_pwm_get_state(aux, &st).code == OS_OK);
  TEST_CHECK(st.actual_period_ns == UINT64_C(50000));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(500000));
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(25000));
  TEST_CHECK(st.resolution_steps == UINT32_C(13750));
  TEST_CHECK(!st.running);

  TEST_CHECK(os_pwm_start(aux).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(aux, &st).code == OS_OK);
  TEST_CHECK(st.running);

  TEST_CHECK(os_pwm_close(led, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_pwm_close(aux, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 6: Untrusted DTB validation in os_pwm_backend_register & family reset
 * ------------------------------------------------------------------------ */
static int test_untrusted_dtb_and_family_reset(void)
{
  os_pwm_dev tmp_dev;
  mock_pwm_hw tmp_hw;
  os_pwm_family_config_t cfg;
  os_device_desc desc;
  os_pwm_backend_ops broken_ops;

  os_platform_reset();
  memset(&tmp_dev, 0, sizeof(tmp_dev));
  memset(&tmp_hw, 0, sizeof(tmp_hw));
  spin_lock_init(&tmp_hw.lock);
  tmp_hw.base.ops = &g_mock_ops_full;

  memset(&desc, 0, sizeof(desc));
  desc.name = "pwm_bad";
  desc.family = OS_FAMILY_PWM;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&tmp_dev;
  desc.family_config = (uint8_t *)&cfg;

  /* 1. initial_period_ns == 0 must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.initial_period_ns = 0u;
  cfg.initial_duty_ppm  = 0u;
  cfg.polarity          = OS_PWM_POLARITY_ACTIVE_HIGH;
  cfg.idle_level        = OS_PWM_IDLE_LOW;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 2. initial_duty_ppm > OS_PWM_DUTY_PPM_MAX must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.initial_period_ns = OS_PWM_FREQ_HZ(1000u);
  cfg.initial_duty_ppm  = OS_PWM_DUTY_PPM_MAX + 1u;
  cfg.polarity          = OS_PWM_POLARITY_ACTIVE_HIGH;
  cfg.idle_level        = OS_PWM_IDLE_LOW;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 3. Invalid polarity enum must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.initial_period_ns = OS_PWM_FREQ_HZ(1000u);
  cfg.initial_duty_ppm  = 0u;
  cfg.polarity          = (os_pwm_polarity)2u;
  cfg.idle_level        = OS_PWM_IDLE_LOW;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 4. Invalid idle_level enum must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.initial_period_ns = OS_PWM_FREQ_HZ(1000u);
  cfg.initial_duty_ppm  = 0u;
  cfg.polarity          = OS_PWM_POLARITY_ACTIVE_HIGH;
  cfg.idle_level        = (os_pwm_idle_level)99u;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 5. Wrong device family must be rejected */
  memset(&cfg, 0, sizeof(cfg));
  cfg.initial_period_ns = OS_PWM_FREQ_HZ(1000u);
  cfg.initial_duty_ppm  = OS_PWM_DUTY_PPM_MAX;
  cfg.polarity          = OS_PWM_POLARITY_ACTIVE_HIGH;
  cfg.idle_level        = OS_PWM_IDLE_LOW;
  desc.family = OS_FAMILY_GPIO;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);
  desc.family = OS_FAMILY_PWM;

  /* 6. period_mutable == true without set_period_* ops must be rejected */
  cfg.period_mutable = true;
  tmp_hw.base.ops = &g_mock_ops_fixed_only;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 7. Missing mandatory ops (e.g. start == NULL) must be rejected */
  broken_ops = g_mock_ops_full;
  broken_ops.start = NULL;
  tmp_hw.base.ops = &broken_ops;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == NULL);

  /* 8. Valid boundary config (duty == MAX, mutable with full ops) succeeds */
  tmp_hw.base.ops = &g_mock_ops_full;
  TEST_CHECK(os_pwm_backend_register(&desc, &tmp_hw.base) == &tmp_dev);

  os_pwm_family_reset();
  TEST_CHECK(tmp_hw.shutdown_calls == 1u);
  TEST_CHECK(!tmp_dev.initialized && !tmp_dev.registered);

  /* 9. Running channel during os_platform_reset() auto-stops, closes & shuts down */
  {
    static const os_pwm_alias k_led = { "led_pwm", false };
    os_pwm h1 = OS_PWM_INVALID;
    os_pwm h2 = OS_PWM_INVALID;

    TEST_CHECK(setup_mock_pwm_platform() == 0);
    TEST_CHECK(os_pwm_open(&k_led, &h1).code == OS_OK);
    TEST_CHECK(os_pwm_start(h1).code == OS_OK);
    TEST_CHECK(g_hw[0].is_running && g_hw[0].is_open);

    os_platform_reset();
    TEST_CHECK(!g_hw[0].is_running);
    TEST_CHECK(!g_hw[0].is_open);
    TEST_CHECK(g_hw[0].stop_calls == 1u);
    TEST_CHECK(g_hw[0].close_calls == 1u);
    TEST_CHECK(g_hw[0].shutdown_calls == 1u);

    /* Old handle is rejected after reset */
    TEST_CHECK(os_pwm_start(h1).code == OS_NOT_FOUND);
    TEST_CHECK(os_pwm_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

    /* Rebooting fresh platform succeeds cleanly */
    TEST_CHECK(setup_mock_pwm_platform() == 0);
    TEST_CHECK(os_pwm_open(&k_led, &h2).code == OS_OK);
    TEST_CHECK(os_pwm_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);
    os_platform_reset();
  }

  return 0;
}

/* ------------------------------------------------------------------------
 * Test 7: Reopen resets mutable period bounds to initial_period_ns
 * ------------------------------------------------------------------------ */
static int test_reopen_resets_mutable_period_bounds(void)
{
  static const os_pwm_alias k_led = { "led_pwm", false };
  os_pwm led = OS_PWM_INVALID;
  os_pwm_state st;
  uint32_t before_pulse_calls;

  TEST_CHECK(setup_mock_pwm_platform() == 0);

  /* Case A: Shorten period (1,000,000 ns -> 200,000 ns) -> close -> reopen ->
   * pulse within restored initial period (500,000 ns) must succeed.
   */
  TEST_CHECK(os_pwm_open(&k_led, &led).code == OS_OK);
  TEST_CHECK(os_pwm_set_period_duty(led, UINT64_C(200000), UINT32_C(500000)).code ==
             OS_OK);
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(500000)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_close(led, OS_DEADLINE_MS(500)).code == OS_OK);

  TEST_CHECK(os_pwm_open(&k_led, &led).code == OS_OK);
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(500000)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(led, &st).code == OS_OK);
  TEST_CHECK(st.actual_period_ns == UINT64_C(1000000));
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(500000));
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(500000));

  /* Case B: Expand period (1,000,000 ns -> 4,000,000 ns) -> close -> reopen ->
   * pulse exceeding restored initial period (2,000,000 ns) must be rejected
   * at the family layer before reaching the backend.
   */
  TEST_CHECK(os_pwm_set_period_duty(led, UINT64_C(4000000), UINT32_C(500000)).code ==
             OS_OK);
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(2000000)).code == OS_OK);
  TEST_CHECK(os_pwm_close(led, OS_DEADLINE_MS(500)).code == OS_OK);

  TEST_CHECK(os_pwm_open(&k_led, &led).code == OS_OK);
  before_pulse_calls = g_hw[0].set_pulse_calls;
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(2000000)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(g_hw[0].set_pulse_calls == before_pulse_calls);

  /* Boundary of restored initial period (1,000,000 ns) still succeeds */
  TEST_CHECK(os_pwm_set_pulse_ns(led, UINT64_C(1000000)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(led, &st).code == OS_OK);
  TEST_CHECK(st.actual_period_ns == UINT64_C(1000000));
  TEST_CHECK(st.actual_pulse_ns == UINT64_C(1000000));
  TEST_CHECK(st.actual_duty_ppm == OS_PWM_DUTY_PPM_MAX);

  TEST_CHECK(os_pwm_close(led, OS_DEADLINE_MS(500)).code == OS_OK);
  os_platform_reset();
  return 0;
}

/* ------------------------------------------------------------------------
 * Test 8: os_pwm_open_device & rollback-safe os_pwm_close(pwm, deadline)
 * ------------------------------------------------------------------------ */
typedef struct pwm_duty_worker_arg
{
  os_pwm    h;
  uint32_t  duty_ppm;
  os_result res;
} pwm_duty_worker_arg;

#ifdef _WIN32
static DWORD WINAPI pwm_duty_worker_fn(LPVOID param)
{
  pwm_duty_worker_arg *arg = (pwm_duty_worker_arg *)param;
  arg->res = os_pwm_set_duty_ppm(arg->h, arg->duty_ppm);
  return 0u;
}
#else
static void *pwm_duty_worker_fn(void *param)
{
  pwm_duty_worker_arg *arg = (pwm_duty_worker_arg *)param;
  arg->res = os_pwm_set_duty_ppm(arg->h, arg->duty_ppm);
  return NULL;
}
#endif

static int test_open_device_and_close_deadline(void)
{
  os_pwm h = OS_PWM_INVALID;
  os_pwm dup = OS_PWM_INVALID;
  os_pwm_state st;
  pwm_duty_worker_arg arg;
  os_device_desc wrong_fam;

  TEST_CHECK(setup_mock_pwm_platform() == 0);

  /* Invalid & ISR open_device checks */
  TEST_CHECK(os_pwm_open_device(NULL, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_pwm_open_device(&g_devs[0], NULL).code == OS_INVALID_ARGUMENT);
  wrong_fam = g_devs[0];
  wrong_fam.family = OS_FAMILY_GPIO;
  TEST_CHECK(os_pwm_open_device(&wrong_fam, &h).code == OS_TYPE_MISMATCH);

  g_host_in_isr = true;
  TEST_CHECK(os_pwm_open_device(&g_devs[0], &h).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Valid open_device + exclusivity + ISR close rejection */
  TEST_CHECK(os_pwm_open_device(&g_devs[0], &h).code == OS_OK && h.v != 0u);
  TEST_CHECK(os_pwm_open_device(&g_devs[0], &dup).code == OS_BUSY && dup.v == 0u);

  g_host_in_isr = true;
  TEST_CHECK(os_pwm_close(h, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Rollback-safe os_pwm_close(h, deadline) timeout while an op is in flight */
  TEST_CHECK(nxsem_init(&g_hw[0].duty_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_hw[0].duty_release_sem, 0, 0) == 0);
  g_hw[0].block_next_set_duty = true;

  memset(&arg, 0, sizeof(arg));
  arg.h = h;
  arg.duty_ppm = UINT32_C(333333);
  {
#ifdef _WIN32
    HANDLE th = CreateThread(NULL, 0u, pwm_duty_worker_fn, &arg, 0u, NULL);
    TEST_CHECK(th != NULL);
#else
    pthread_t th;
    TEST_CHECK(pthread_create(&th, NULL, pwm_duty_worker_fn, &arg) == 0);
#endif
    TEST_CHECK(os_typed_sem_wait_deadline(&g_hw[0].duty_entered_sem,
                                          OS_DEADLINE_MS(1000),
                                          OS_DOMAIN_PWM).code == OS_OK);

    /* Close with short deadline MUST time out and roll back cleanly */
    TEST_CHECK(os_pwm_close(h, OS_DEADLINE_MS(25)).code == OS_TIMEOUT);

    /* Unblock worker -> handle must remain 100% usable after rollback */
    (void)nxsem_post(&g_hw[0].duty_release_sem);
#ifdef _WIN32
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
#else
    TEST_CHECK(pthread_join(th, NULL) == 0);
#endif
  }
  (void)nxsem_destroy(&g_hw[0].duty_entered_sem);
  (void)nxsem_destroy(&g_hw[0].duty_release_sem);

  TEST_CHECK(arg.res.code == OS_OK);
  TEST_CHECK(os_pwm_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.actual_duty_ppm == UINT32_C(333333));

  /* Now real close succeeds cleanly */
  TEST_CHECK(os_pwm_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_pwm_get_state(h, &st).code == OS_NOT_FOUND);
  os_platform_reset();
  return 0;
}

int main(void)
{
  if (test_lifecycle_and_handles() != 0)
    {
      return 1;
    }
  if (test_start_stop_and_auto_stop_on_close() != 0)
    {
      return 1;
    }
  if (test_duty_ppm_and_pulse_ns() != 0)
    {
      return 1;
    }
  if (test_period_policy_and_updates() != 0)
    {
      return 1;
    }
  if (test_get_info_and_get_state() != 0)
    {
      return 1;
    }
  if (test_untrusted_dtb_and_family_reset() != 0)
    {
      return 1;
    }
  if (test_reopen_resets_mutable_period_bounds() != 0)
    {
      return 1;
    }
  if (test_open_device_and_close_deadline() != 0)
    {
      return 1;
    }

  printf("ALL typed_pwm_family tests PASSED\n");
  return 0;
}
