#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/adc.h>
#include <nuttx/typed/adc_stream.h>
#include <nuttx/typed/backend/adc.h>
#include <nuttx/typed/backend/adc_storage.h>
#include <nuttx/typed/backend/adc_stream.h>
#include <nuttx/typed/backend/adc_stream_storage.h>
#include <nuttx/typed/dma.h>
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

/* Portable thread wrapper for Windows and POSIX Host builds */
#ifdef _WIN32
typedef HANDLE test_thread_t;
typedef DWORD test_thread_ret_t;
#  define TEST_THREAD_CALL     WINAPI
#  define TEST_THREAD_RET_ZERO 0u

static bool test_thread_start(test_thread_t *t,
                              LPTHREAD_START_ROUTINE fn,
                              void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static bool test_thread_join(test_thread_t t)
{
  DWORD r = WaitForSingleObject(t, 5000u);
  CloseHandle(t);
  return r == WAIT_OBJECT_0;
}

static void test_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t test_thread_t;
typedef void *test_thread_ret_t;
#  define TEST_THREAD_CALL
#  define TEST_THREAD_RET_ZERO NULL

static bool test_thread_start(test_thread_t *t,
                              void *(*fn)(void *),
                              void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static bool test_thread_join(test_thread_t t)
{
  return pthread_join(t, NULL) == 0;
}

static void test_sleep_ms(uint32_t ms)
{
  usleep((useconds_t)ms * 1000u);
}
#endif

/* =========================================================================
 * Mock ADC (OS_FAMILY_ADC) backend
 * ========================================================================= */

#define MOCK_ADC_COUNT 5u
/* 0: adc_se12   - 12-bit single-ended, 1 ch
 * 1: adc_diff16 - 16-bit differential, 1 ch
 * 2: adc_group  - 16-bit single-ended, 3-ch regular group
 * 3: adc_vref   - 12-bit single-ended, OS_ADC_INTERNAL_VREFINT
 * 4: adc_temp   - 12-bit single-ended, OS_ADC_INTERNAL_TEMP_SENSOR
 */

typedef struct mock_adc_hw
{
  os_adc_backend base;
  os_adc_dev    *dev;
  spinlock_t     lock;
  sem_t          block_sem;
  sem_t          entered_sem;
  bool           sems_init;
  bool           is_open;
  bool           calibrated;
  bool           fail_next_open;
  bool           block_sample;
  bool           ignore_abort_in_sample;
  bool           aborted;
  int32_t        next_raw[4];
  uint32_t       open_calls;
  uint32_t       close_calls;
  uint32_t       sample_calls;
  uint32_t       abort_calls;
  uint32_t       calibrate_calls;
  uint32_t       shutdown_calls;
} mock_adc_hw;

static os_result mock_adc_open(os_adc_backend *b)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->open_calls++;
  if (hw->fail_next_open)
    {
      hw->fail_next_open = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u };
    }

  hw->is_open = true;
  hw->aborted = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_adc_close(os_adc_backend *b, os_deadline deadline)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)deadline;

  hw->close_calls++;
  hw->is_open = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_adc_sample(os_adc_backend *b,
                                 int32_t *out_raw,
                                 uint32_t count,
                                 os_deadline deadline)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  irqstate_t flags;
  bool should_block;
  uint32_t i;

  flags = spin_lock_irqsave(&hw->lock);
  hw->sample_calls++;
  hw->aborted = false;
  should_block = hw->block_sample;
  spin_unlock_irqrestore(&hw->lock, flags);

  if (should_block)
    {
      os_result wres;
      (void)nxsem_post(&hw->entered_sem);
      wres = os_typed_sem_wait_deadline(&hw->block_sem,
                                        deadline,
                                        OS_DOMAIN_ADC);
      flags = spin_lock_irqsave(&hw->lock);
      if (hw->aborted)
        {
          spin_unlock_irqrestore(&hw->lock, flags);
          return (os_result){ OS_CANCELLED, OS_DOMAIN_ADC, 0u, 0u };
        }
      spin_unlock_irqrestore(&hw->lock, flags);
      if (wres.code != OS_OK)
        {
          return wres;
        }
    }

  flags = spin_lock_irqsave(&hw->lock);
  for (i = 0u; i < count && i < 4u; i++)
    {
      out_raw[i] = hw->next_raw[i];
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_adc_abort(os_adc_backend *b)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  bool post_wake = false;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->abort_calls++;
  hw->aborted = true;
  if (!hw->ignore_abort_in_sample)
    {
      post_wake = true;
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (post_wake)
    {
      (void)nxsem_post(&hw->block_sem);
    }
  return OS_RESULT_OK;
}

static os_result mock_adc_calc_vref_uv(os_adc_backend *b,
                                       int32_t raw_code,
                                       uint32_t *out_vref_uv)
{
  (void)b;
  if (raw_code <= 0 || out_vref_uv == NULL)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_ADC, 0u, 0u };
    }

  /* Simulated 12-bit factory VREFINT_CAL = 1500 at 3.3V -> vref_uv = 3300000*1500/raw */
  *out_vref_uv = (uint32_t)((UINT64_C(3300000) * UINT64_C(1500)) /
                            (uint64_t)raw_code);
  return OS_RESULT_OK;
}

static os_result mock_adc_calc_temp_mc(os_adc_backend *b,
                                       int32_t raw_code,
                                       uint32_t vref_uv,
                                       int32_t *out_mc)
{
  (void)b;
  if (out_mc == NULL || vref_uv == 0u)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_ADC, 0u, 0u };
    }

  /* Simulated linear formula: at raw=1000, vref=3300000 -> 30000 mC; +100 mC per code */
  {
    int64_t scaled = ((int64_t)raw_code * (int64_t)vref_uv) / INT64_C(3300000);
    *out_mc = (int32_t)(INT64_C(30000) + (scaled - INT64_C(1000)) * INT64_C(100));
  }
  return OS_RESULT_OK;
}

static os_result mock_adc_calibrate(os_adc_backend *b, os_deadline deadline)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)deadline;

  hw->calibrate_calls++;
  hw->calibrated = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_adc_get_calibrated(os_adc_backend *b, bool *out_cal)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  *out_cal = hw->calibrated;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_adc_shutdown(os_adc_backend *b)
{
  mock_adc_hw *hw = OS_CONTAINER_OF(b, mock_adc_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->shutdown_calls++;
  hw->is_open = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_adc_backend_ops g_mock_adc_ops_full =
{
  .open           = mock_adc_open,
  .close          = mock_adc_close,
  .sample         = mock_adc_sample,
  .abort          = mock_adc_abort,
  .calc_vref_uv   = mock_adc_calc_vref_uv,
  .calc_temp_mc   = mock_adc_calc_temp_mc,
  .calibrate      = mock_adc_calibrate,
  .get_calibrated = mock_adc_get_calibrated,
  .shutdown       = mock_adc_shutdown
};

static const os_adc_backend_ops g_mock_adc_ops_minimal =
{
  .open           = mock_adc_open,
  .close          = mock_adc_close,
  .sample         = mock_adc_sample,
  .abort          = NULL,
  .calc_vref_uv   = NULL,
  .calc_temp_mc   = NULL,
  .calibrate      = NULL,
  .get_calibrated = NULL,
  .shutdown       = mock_adc_shutdown
};

/* =========================================================================
 * Mock ADC Stream (OS_FAMILY_ADC_STREAM) backend
 * ========================================================================= */

#define MOCK_STREAM_FRAMES   32u
#define MOCK_STREAM_CHANNELS 2u
#define MOCK_STREAM_SAMPLES  (MOCK_STREAM_FRAMES * MOCK_STREAM_CHANNELS) /* 64 */
#define MOCK_STREAM_HALF     (MOCK_STREAM_SAMPLES / 2u)                  /* 32 */

typedef struct mock_stream_hw mock_stream_hw;
typedef void (*mock_invalidate_hook_fn)(mock_stream_hw *hw,
                                        uint32_t start_sample,
                                        uint32_t sample_count);

struct mock_stream_hw
{
  os_adc_stream_backend   base;
  os_adc_stream_dev      *dev;
  spinlock_t              lock;
  _Alignas(32) uint16_t   ring[MOCK_STREAM_SAMPLES + 16u];
  uint16_t               *override_ring_buf;
  uint32_t                override_ring_samples;
  bool                    use_override_ring;
  bool                    fail_next_open;
  bool                    fail_next_start;
  bool                    fire_ht_in_start;
  uint16_t                start_ht_base_val;
  bool                    is_open;
  bool                    is_started;
  bool                    calibrated;
  uint32_t                open_calls;
  uint32_t                start_calls;
  uint32_t                close_calls;
  uint32_t                invalidate_calls;
  uint32_t                invalidate_total_samples;
  uint32_t                shutdown_calls;
  mock_invalidate_hook_fn invalidate_hook;
};

static void fill_half(uint16_t *ring, bool second_half, uint16_t base_val)
{
  uint32_t offset = second_half ? MOCK_STREAM_HALF : 0u;
  uint32_t i;

  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      ring[offset + i] = (uint16_t)(base_val + i);
    }
}

static os_result mock_stream_open(os_adc_stream_backend *b,
                                  uint16_t **out_ring_buf,
                                  uint32_t *out_ring_samples)
{
  mock_stream_hw *hw = OS_CONTAINER_OF(b, mock_stream_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->open_calls++;
  if (hw->fail_next_open)
    {
      hw->fail_next_open = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u };
    }

  hw->is_open = true;
  hw->is_started = false;
  if (hw->use_override_ring)
    {
      *out_ring_buf     = hw->override_ring_buf;
      *out_ring_samples = hw->override_ring_samples;
    }
  else
    {
      *out_ring_buf     = hw->ring;
      *out_ring_samples = MOCK_STREAM_SAMPLES;
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_stream_start(os_adc_stream_backend *b)
{
  mock_stream_hw *hw = OS_CONTAINER_OF(b, mock_stream_hw, base);
  bool fire_ht = false;
  uint16_t base_val = 0u;
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->start_calls++;
  if (hw->fail_next_start)
    {
      hw->fail_next_start = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u };
    }

  hw->is_started = true;
  if (hw->fire_ht_in_start)
    {
      hw->fire_ht_in_start = false;
      fire_ht = true;
      base_val = hw->start_ht_base_val;
    }
  spin_unlock_irqrestore(&hw->lock, flags);

  if (fire_ht)
    {
      fill_half(hw->ring, false, base_val);
      os_adc_stream_backend_notify_half(hw->dev, false);
    }

  return OS_RESULT_OK;
}

static os_result mock_stream_close(os_adc_stream_backend *b,
                                   os_deadline deadline)
{
  mock_stream_hw *hw = OS_CONTAINER_OF(b, mock_stream_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  (void)deadline;

  hw->close_calls++;
  hw->is_started = false;
  hw->is_open = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_stream_get_calibrated(os_adc_stream_backend *b,
                                            bool *out_cal)
{
  mock_stream_hw *hw = OS_CONTAINER_OF(b, mock_stream_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  *out_cal = hw->calibrated;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_stream_shutdown(os_adc_stream_backend *b)
{
  mock_stream_hw *hw = OS_CONTAINER_OF(b, mock_stream_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  hw->shutdown_calls++;
  hw->is_open = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_adc_stream_backend_ops g_mock_stream_ops =
{
  .open            = mock_stream_open,
  .start           = mock_stream_start,
  .close           = mock_stream_close,
  .get_calibrated  = mock_stream_get_calibrated,
  .shutdown        = mock_stream_shutdown
};

static const os_adc_stream_backend_ops g_mock_stream_ops_no_start =
{
  .open            = mock_stream_open,
  .start           = NULL,
  .close           = mock_stream_close,
  .get_calibrated  = mock_stream_get_calibrated,
  .shutdown        = mock_stream_shutdown
};

/* =========================================================================
 * Mock platform & DTB setup (both OS_FAMILY_ADC and OS_FAMILY_ADC_STREAM)
 * ========================================================================= */

#define TOTAL_MOCK_DEVS (MOCK_ADC_COUNT + 1u)

static os_adc_dev                    g_adc_devs[MOCK_ADC_COUNT];
static mock_adc_hw                   g_adc_hw[MOCK_ADC_COUNT];
static os_adc_family_config_t        g_adc_fcfg[MOCK_ADC_COUNT];

static os_adc_stream_dev             g_stream_devs[1];
static mock_stream_hw                g_stream_hw;
static os_adc_stream_family_config_t g_stream_fcfg;

static os_device_desc                g_devs[TOTAL_MOCK_DEVS];
static os_alias_entry                g_aliases[8];

static const char *const k_adc_names[MOCK_ADC_COUNT] =
{
  "adc_se12",
  "adc_diff16",
  "adc_group",
  "adc_vref",
  "adc_temp"
};

static int find_adc_idx(const char *name)
{
  uint32_t i;

  for (i = 0u; i < MOCK_ADC_COUNT; i++)
    {
      if (strcmp(name, k_adc_names[i]) == 0)
        {
          return (int)i;
        }
    }
  return -1;
}

static os_result mock_adc_probe(const os_device_desc *d, const uint8_t *c)
{
  int idx = find_adc_idx(d->name);
  (void)c;

  if (idx < 0)
    {
      return (os_result){ OS_NOT_FOUND, OS_DOMAIN_ADC, 0u, 0u };
    }

  ((os_device_desc *)(uintptr_t)d)->family_config = (uint8_t *)&g_adc_fcfg[idx];
  g_adc_hw[idx].dev = os_adc_backend_register(d, &g_adc_hw[idx].base);
  return g_adc_hw[idx].dev != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_ADC, 0u, 0u };
}

static os_result mock_stream_probe(const os_device_desc *d, const uint8_t *c)
{
  (void)c;
  ((os_device_desc *)(uintptr_t)d)->family_config = (uint8_t *)&g_stream_fcfg;
  g_stream_hw.dev = os_adc_stream_backend_register(d, &g_stream_hw.base);
  return g_stream_hw.dev != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_ADC, 0u, 0u };
}

static const os_driver g_mock_adc_drv =
{
  "mock_adc", mock_adc_probe, 0u, 1u, 0u, 0u
};

static const os_driver g_mock_stream_drv =
{
  "mock_adc_stream", mock_stream_probe, 0u, 1u, 0u, 0u
};

static const os_driver_entry g_drv_entries[2] =
{
  { "test,adc",        &g_mock_adc_drv,    NULL, 0u, NULL, 0u, 0u },
  { "test,adc-stream", &g_mock_stream_drv, NULL, 0u, NULL, 0u, 0u }
};

static const os_family_entry g_fam_entries[2] =
{
  {
    .name = "adc",
    .family = OS_FAMILY_ADC,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = 0u,
    .dev_pool = (uint8_t *)g_adc_devs,
    .dev_stride = sizeof(os_adc_dev),
    .dev_capacity = MOCK_ADC_COUNT,
    .reset = os_adc_family_reset
  },
  {
    .name = "adc_stream",
    .family = OS_FAMILY_ADC_STREAM,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = 0u,
    .dev_pool = (uint8_t *)g_stream_devs,
    .dev_stride = sizeof(os_adc_stream_dev),
    .dev_capacity = 1u,
    .reset = os_adc_stream_family_reset
  }
};

static void destroy_mock_adc_sems(void)
{
  uint32_t i;

  for (i = 0u; i < MOCK_ADC_COUNT; i++)
    {
      if (g_adc_hw[i].sems_init)
        {
          (void)nxsem_destroy(&g_adc_hw[i].block_sem);
          (void)nxsem_destroy(&g_adc_hw[i].entered_sem);
          g_adc_hw[i].sems_init = false;
        }
    }
}

static void mock_adc_cache_inv(uintptr_t addr, size_t len)
{
  uintptr_t ring_base = (uintptr_t)g_stream_hw.ring;
  uintptr_t ring_end  = ring_base + sizeof(g_stream_hw.ring);
  mock_invalidate_hook_fn hook = NULL;
  uint32_t start_sample = 0u;
  uint32_t sample_count = (uint32_t)(len / sizeof(uint16_t));
  irqstate_t flags;

  if (addr >= ring_base && addr < ring_end)
    {
      start_sample = (uint32_t)((addr - ring_base) / sizeof(uint16_t));
      flags = spin_lock_irqsave(&g_stream_hw.lock);
      g_stream_hw.invalidate_calls++;
      g_stream_hw.invalidate_total_samples += sample_count;
      hook = g_stream_hw.invalidate_hook;
      spin_unlock_irqrestore(&g_stream_hw.lock, flags);
      if (hook != NULL)
        {
          hook(&g_stream_hw, start_sample, sample_count);
        }
    }
}

static void mock_adc_cache_clean_inv(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static int setup_mock_adc_platform(void)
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
    "se12\0"                 /* 12 */
    "diff16\0"               /* 17 */
    "grp3\0"                 /* 24 */
    "vrefint\0"              /* 29 */
    "chip_temp\0"            /* 37 */
    "wave_in\0"              /* 47 */
    "phandle\0"              /* 55 */
    "compatible\0"           /* 63 */
    "family\0"               /* 74 */
    "init-level\0"           /* 81 */
    "format-version\0"       /* 92 */
    "crc32\0"                /* 107 */
    "firmware-fingerprint\0"; /* 113 */
  size_t str_len = sizeof(strs) - 1u;

  os_platform_reset();
  destroy_mock_adc_sems();

  for (i = 0u; i < MOCK_ADC_COUNT; i++)
    {
      memset(&g_adc_hw[i], 0, sizeof(g_adc_hw[i]));
      spin_lock_init(&g_adc_hw[i].lock);
      TEST_CHECK(nxsem_init(&g_adc_hw[i].block_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&g_adc_hw[i].entered_sem, 0, 0) == 0);
      g_adc_hw[i].sems_init = true;
      g_adc_hw[i].base.ops = &g_mock_adc_ops_full;
      memset(&g_adc_fcfg[i], 0, sizeof(g_adc_fcfg[i]));
    }

  /* 0: 12-bit single-ended */
  g_adc_fcfg[0].resolution_bits     = 12u;
  g_adc_fcfg[0].group_channel_count = 1u;
  g_adc_fcfg[0].input_mode          = OS_ADC_INPUT_SINGLE_ENDED;
  g_adc_fcfg[0].internal_kind       = OS_ADC_INTERNAL_NONE;
  g_adc_fcfg[0].full_scale_code     = 4095u;
  g_adc_fcfg[0].vref_uv             = UINT32_C(3300000);

  /* 1: 16-bit differential */
  g_adc_fcfg[1].resolution_bits     = 16u;
  g_adc_fcfg[1].group_channel_count = 1u;
  g_adc_fcfg[1].input_mode          = OS_ADC_INPUT_DIFFERENTIAL;
  g_adc_fcfg[1].internal_kind       = OS_ADC_INTERNAL_NONE;
  g_adc_fcfg[1].full_scale_code     = 65535u;
  g_adc_fcfg[1].vref_uv             = UINT32_C(3300000);

  /* 2: 16-bit 3-channel regular group */
  g_adc_fcfg[2].resolution_bits     = 16u;
  g_adc_fcfg[2].group_channel_count = 3u;
  g_adc_fcfg[2].input_mode          = OS_ADC_INPUT_SINGLE_ENDED;
  g_adc_fcfg[2].internal_kind       = OS_ADC_INTERNAL_NONE;
  g_adc_fcfg[2].full_scale_code     = 65535u;
  g_adc_fcfg[2].vref_uv             = UINT32_C(3300000);

  /* 3: 12-bit VREFINT */
  g_adc_fcfg[3].resolution_bits     = 12u;
  g_adc_fcfg[3].group_channel_count = 1u;
  g_adc_fcfg[3].input_mode          = OS_ADC_INPUT_SINGLE_ENDED;
  g_adc_fcfg[3].internal_kind       = OS_ADC_INTERNAL_VREFINT;
  g_adc_fcfg[3].full_scale_code     = 4095u;
  g_adc_fcfg[3].vref_uv             = UINT32_C(3300000);

  /* 4: 12-bit Temp sensor */
  g_adc_fcfg[4].resolution_bits     = 12u;
  g_adc_fcfg[4].group_channel_count = 1u;
  g_adc_fcfg[4].input_mode          = OS_ADC_INPUT_SINGLE_ENDED;
  g_adc_fcfg[4].internal_kind       = OS_ADC_INTERNAL_TEMP_SENSOR;
  g_adc_fcfg[4].full_scale_code     = 4095u;
  g_adc_fcfg[4].vref_uv             = UINT32_C(3300000);

  /* Stream device: 16-bit, 2 ch, 32 frames (64 samples = 128B, half = 64B = 2*32B) */
  memset(&g_stream_hw, 0, sizeof(g_stream_hw));
  spin_lock_init(&g_stream_hw.lock);
  g_stream_hw.base.ops   = &g_mock_stream_ops;
  g_stream_hw.calibrated = true;

  memset(&g_stream_fcfg, 0, sizeof(g_stream_fcfg));
  g_stream_fcfg.resolution_bits  = 16u;
  g_stream_fcfg.channel_count    = MOCK_STREAM_CHANNELS;
  g_stream_fcfg.input_mode       = OS_ADC_INPUT_SINGLE_ENDED;
  g_stream_fcfg.full_scale_code  = 65535u;
  g_stream_fcfg.vref_uv          = UINT32_C(3300000);
  g_stream_fcfg.actual_sample_hz = UINT32_C(20000);
  g_stream_fcfg.ring_frames      = MOCK_STREAM_FRAMES;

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
  PU32(92u, OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(slen + 12u);
  PU32(107u, 0u);
  PZERO(113u, OS_DTB_FINGERPRINT_BYTES);
  PSTR(0u, "mock-adc");
  NODE("chosen"); ENDN();
  NODE("aliases");
    PSTR(12u, "adc_se12");
    PSTR(17u, "adc_diff16");
    PSTR(24u, "adc_group");
    PSTR(29u, "adc_vref");
    PSTR(37u, "adc_temp");
    PSTR(47u, "adc1_wave");
  ENDN();
  NODE("providers"); PU32(6u, 0u); ENDN();
  NODE("devices"); PU32(6u, TOTAL_MOCK_DEVS);
  for (i = 0u; i < MOCK_ADC_COUNT; i++)
    {
      NODE(k_adc_names[i]);
        PU32(55u, i + 1u);
        PSTR(63u, "test,adc");
        PSTR(74u, "adc");
        PU32(81u, OS_INIT_LEVEL_EXTERNAL);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
    }
  NODE("adc1_wave");
    PU32(55u, MOCK_ADC_COUNT + 1u);
    PSTR(63u, "test,adc-stream");
    PSTR(74u, "adc_stream");
    PU32(81u, OS_INIT_LEVEL_BUS);
    NODE("resources"); PU32(6u, 0u); ENDN();
  ENDN();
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

    g_aliases[0] = (os_alias_entry){ "se12",        OS_FAMILY_ADC,        false, NULL };
    g_aliases[1] = (os_alias_entry){ "diff16",      OS_FAMILY_ADC,        false, NULL };
    g_aliases[2] = (os_alias_entry){ "grp3",        OS_FAMILY_ADC,        false, NULL };
    g_aliases[3] = (os_alias_entry){ "vrefint",     OS_FAMILY_ADC,        false, NULL };
    g_aliases[4] = (os_alias_entry){ "chip_temp",   OS_FAMILY_ADC,        false, NULL };
    g_aliases[5] = (os_alias_entry){ "wave_in",     OS_FAMILY_ADC_STREAM, false, NULL };
    g_aliases[6] = (os_alias_entry){ "opt_adc",     OS_FAMILY_ADC,        true,  NULL };
    g_aliases[7] = (os_alias_entry){ "opt_stream",  OS_FAMILY_ADC_STREAM, true,  NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers            = g_drv_entries;
    bd.driver_count       = 2u;
    bd.families           = g_fam_entries;
    bd.family_count       = 2u;
    bd.devices            = g_devs;
    bd.device_capacity    = TOTAL_MOCK_DEVS;
    bd.config_arena       = arena;
    bd.config_arena_bytes = sizeof(arena);
    bd.aliases            = g_aliases;
    bd.alias_count        = 8u;
    bd.system_clock_hz    = UINT64_C(550000000);

    boot_res = os_platform_boot(blob, tot, &bd);
    TEST_CHECK(boot_res.code == OS_OK);
  }

  /* Install a 32B D-Cache topology covering g_stream_hw.ring so
   * os_dma_invalidate_circular_range() exercises framework cache invalidation.
   */
  {
    static os_memory_window s_stream_win;
    static os_cache_ops s_stream_cache_ops;
    static os_memory_topology s_stream_topo;

    os_dma_reset();
    memset(&s_stream_win, 0, sizeof(s_stream_win));
    memset(&s_stream_cache_ops, 0, sizeof(s_stream_cache_ops));
    memset(&s_stream_topo, 0, sizeof(s_stream_topo));
    s_stream_win.name             = "ADC_STREAM_RING";
    s_stream_win.cpu_base         = (uintptr_t)g_stream_hw.ring;
    s_stream_win.dma_base         = (uintptr_t)g_stream_hw.ring;
    s_stream_win.size             = sizeof(g_stream_hw.ring);
    s_stream_win.master_mask      = UINT64_C(1);
    s_stream_win.access           = OS_MEMORY_ACCESS_RW;
    s_stream_win.cache_policy     = OS_CACHE_POLICY_WRITE_BACK;
    s_stream_win.cache_line_bytes = 32u;
    s_stream_cache_ops.invalidate       = mock_adc_cache_inv;
    s_stream_cache_ops.clean_invalidate = mock_adc_cache_clean_inv;
    s_stream_topo.windows      = &s_stream_win;
    s_stream_topo.window_count = 1u;
    s_stream_topo.cache_ops    = &s_stream_cache_ops;
    TEST_CHECK(os_dma_set_memory_topology(&s_stream_topo).code == OS_OK);
  }

  return 0;
}

/* =========================================================================
 * Test 1: OS_FAMILY_ADC lifecycle, handles, open failure rollback, get_info
 * ========================================================================= */
static int test_adc_lifecycle_and_info(void)
{
  static const os_adc_alias k_se12 = { "se12", false };
  static const os_adc_alias k_opt  = { "opt_adc", true };
  static const os_adc_alias k_bad  = { "no_such_adc", false };
  os_adc h1 = OS_ADC_INVALID;
  os_adc h2 = OS_ADC_INVALID;
  os_adc_info info;
  os_adc_state st;
  int32_t raw = 0;

  TEST_CHECK(setup_mock_adc_platform() == 0);

  /* Invalid arguments & handles */
  TEST_CHECK(os_adc_open(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open(&k_se12, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open_path(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open_path("/dev/typed/se12", NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open(&k_opt, &h1).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_open(&k_bad, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open_path("/dev/typed/wave_in", &h1).code == OS_TYPE_MISMATCH);

  TEST_CHECK(os_adc_close(OS_ADC_INVALID, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_get_info(OS_ADC_INVALID, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_get_state(OS_ADC_INVALID, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_abort(OS_ADC_INVALID).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_read_raw(OS_ADC_INVALID, &raw, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);

  /* Backend open failure rolls back cleanly */
  g_adc_hw[0].fail_next_open = true;
  TEST_CHECK(os_adc_open(&k_se12, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u);
  TEST_CHECK(!g_adc_hw[0].is_open);

  /* Open via alias */
  TEST_CHECK(os_adc_open(&k_se12, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u && g_adc_hw[0].is_open);

  /* Exclusivity */
  TEST_CHECK(os_adc_open(&k_se12, &h2).code == OS_BUSY);
  TEST_CHECK(os_adc_open_path("/dev/typed/se12", &h2).code == OS_BUSY);
  TEST_CHECK(os_adc_open_path("/dev/typed/adc_se12", &h2).code == OS_BUSY);

  /* Static info & initial state */
  TEST_CHECK(os_adc_get_info(h1, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_get_state(h1, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(info.resolution_bits == 12u);
  TEST_CHECK(info.group_channel_count == 1u);
  TEST_CHECK(info.input_mode == OS_ADC_INPUT_SINGLE_ENDED);
  TEST_CHECK(info.internal_kind == OS_ADC_INTERNAL_NONE);
  TEST_CHECK(info.full_scale_code == 4095u);
  TEST_CHECK(info.vref_uv == UINT32_C(3300000));

  TEST_CHECK(os_adc_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.sample_count == 0u && st.error_count == 0u && !st.calibrated);

  /* Close and reject stale handle */
  TEST_CHECK(os_adc_close(h1, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!g_adc_hw[0].is_open);
  TEST_CHECK(os_adc_read_raw(h1, &raw, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_close(h1, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);

  /* Reopen increments generation */
  TEST_CHECK(os_adc_open_path("/dev/typed/adc_se12", &h2).code == OS_OK);
  TEST_CHECK(h2.v != 0u && h2.v != h1.v);
  TEST_CHECK(os_adc_read_raw(h1, &raw, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Public os_adc_open_device checks (valid, wrong family, NULL, busy) */
  TEST_CHECK(os_adc_open_device(NULL, &h2).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open_device(&g_devs[0], NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_open_device(&g_devs[MOCK_ADC_COUNT], &h2).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_adc_open_device(&g_devs[0], &h2).code == OS_OK && h2.v != 0u);
  TEST_CHECK(os_adc_open_device(&g_devs[0], &h1).code == OS_BUSY && h1.v == 0u);
  TEST_CHECK(os_adc_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  return 0;
}

/* =========================================================================
 * Test 2: Single-ended, differential, regular group, VREFINT, Temp, calibrate
 * ========================================================================= */
static int test_adc_sampling_and_conversions(void)
{
  static const os_adc_alias k_se12 = { "se12", false };
  static const os_adc_alias k_diff = { "diff16", false };
  static const os_adc_alias k_grp  = { "grp3", false };
  static const os_adc_alias k_vref = { "vrefint", false };
  static const os_adc_alias k_temp = { "chip_temp", false };
  os_adc se = OS_ADC_INVALID;
  os_adc diff = OS_ADC_INVALID;
  os_adc grp = OS_ADC_INVALID;
  os_adc vref = OS_ADC_INVALID;
  os_adc temp = OS_ADC_INVALID;
  int32_t raw = 0;
  int32_t uv = 0;
  int32_t grp_raw[4];
  uint32_t vref_uv = 0u;
  int32_t temp_mc = 0;
  os_adc_state st;

  TEST_CHECK(setup_mock_adc_platform() == 0);

  /* Open all 5 logical channels concurrently */
  TEST_CHECK(os_adc_open(&k_se12, &se).code == OS_OK);
  TEST_CHECK(os_adc_open(&k_diff, &diff).code == OS_OK);
  TEST_CHECK(os_adc_open(&k_grp,  &grp).code == OS_OK);
  TEST_CHECK(os_adc_open(&k_vref, &vref).code == OS_OK);
  TEST_CHECK(os_adc_open(&k_temp, &temp).code == OS_OK);

  /* Single-ended 12-bit: 0, mid (2048), full (4095) */
  g_adc_hw[0].next_raw[0] = 0;
  TEST_CHECK(os_adc_read_raw(se, &raw, OS_DEADLINE_MS(100)).code == OS_OK && raw == 0);
  TEST_CHECK(os_adc_read_uv(se, &uv, OS_DEADLINE_MS(100)).code == OS_OK && uv == 0);

  g_adc_hw[0].next_raw[0] = 4095;
  TEST_CHECK(os_adc_read_uv(se, &uv, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(uv == INT32_C(3300000));

  g_adc_hw[0].next_raw[0] = 2048;
  TEST_CHECK(os_adc_read_uv(se, &uv, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(uv == (int32_t)((INT64_C(2048) * INT64_C(3300000)) / INT64_C(4095)));

  /* Differential 16-bit: +32767, 0, -32768 */
  g_adc_hw[1].next_raw[0] = 32767;
  TEST_CHECK(os_adc_read_uv(diff, &uv, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(uv == (int32_t)((INT64_C(32767) * INT64_C(3300000) * INT64_C(2)) /
                             INT64_C(65535)));

  g_adc_hw[1].next_raw[0] = 0;
  TEST_CHECK(os_adc_read_uv(diff, &uv, OS_DEADLINE_MS(100)).code == OS_OK && uv == 0);

  g_adc_hw[1].next_raw[0] = -32768;
  TEST_CHECK(os_adc_read_uv(diff, &uv, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(uv == (int32_t)((INT64_C(-32768) * INT64_C(3300000) * INT64_C(2)) /
                             INT64_C(65535)));
  TEST_CHECK(uv < INT32_C(-3299000) && uv > INT32_C(-3301000));

  /* Regular group (3 channels): single-channel reads rejected, exact count required */
  TEST_CHECK(os_adc_read_raw(grp, &raw, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_read_uv(grp, &uv, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_sample_group_raw(grp, NULL, 3u, OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_sample_group_raw(grp, grp_raw, 0u, OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_sample_group_raw(grp, grp_raw, 2u, OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_sample_group_raw(grp, grp_raw, 4u, OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  g_adc_hw[2].next_raw[0] = 1001;
  g_adc_hw[2].next_raw[1] = 2002;
  g_adc_hw[2].next_raw[2] = 3003;
  TEST_CHECK(os_adc_sample_group_raw(grp, grp_raw, 3u, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(grp_raw[0] == 1001 && grp_raw[1] == 2002 && grp_raw[2] == 3003);

  /* VREFINT: valid on vrefint channel, OS_UNSUPPORTED on external/temp channels */
  TEST_CHECK(os_adc_read_vref_uv(se, &vref_uv, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_adc_read_vref_uv(temp, &vref_uv, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_adc_read_vref_uv(vref, NULL, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  g_adc_hw[3].next_raw[0] = 1500;
  TEST_CHECK(os_adc_read_vref_uv(vref, &vref_uv, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(vref_uv == UINT32_C(3300000));

  /* Temp sensor: valid on temp channel with vref_uv > 0 */
  TEST_CHECK(os_adc_read_temp_mc(se, UINT32_C(3300000), &temp_mc,
                                 OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_adc_read_temp_mc(vref, UINT32_C(3300000), &temp_mc,
                                 OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_adc_read_temp_mc(temp, 0u, &temp_mc,
                                 OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_read_temp_mc(temp, UINT32_C(3300000), NULL,
                                 OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  g_adc_hw[4].next_raw[0] = 1050;
  TEST_CHECK(os_adc_read_temp_mc(temp, vref_uv, &temp_mc, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(temp_mc == INT32_C(35000));

  /* Calibration updates state */
  TEST_CHECK(os_adc_get_state(se, &st).code == OS_OK);
  TEST_CHECK(st.sample_count == 4u && st.error_count == 0u && !st.calibrated);
  TEST_CHECK(os_adc_calibrate(se, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_get_state(se, &st).code == OS_OK && st.calibrated);

  /* Minimal ops without calibrate returns OS_UNSUPPORTED */
  g_adc_hw[1].base.ops = &g_mock_adc_ops_minimal;
  TEST_CHECK(os_adc_calibrate(diff, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  g_adc_hw[1].base.ops = &g_mock_adc_ops_full;

  TEST_CHECK(os_adc_close(se,   OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_close(diff, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_close(grp,  OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_close(vref, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_close(temp, OS_DEADLINE_MS(100)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 3: OS_FAMILY_ADC concurrent abort() & close(deadline) waiter safety
 * ========================================================================= */
typedef struct adc_sample_worker_arg
{
  os_adc      h;
  os_deadline deadline;
  int32_t     raw;
  os_result   res;
} adc_sample_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL adc_sample_worker(void *p)
{
  adc_sample_worker_arg *arg = (adc_sample_worker_arg *)p;
  arg->res = os_adc_read_raw(arg->h, &arg->raw, arg->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_adc_concurrent_abort_and_close(void)
{
  static const os_adc_alias k_se12 = { "se12", false };
  os_adc h = OS_ADC_INVALID;
  os_adc h2 = OS_ADC_INVALID;
  adc_sample_worker_arg arg;
  test_thread_t th;
  os_adc_state st;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_open(&k_se12, &h).code == OS_OK);

  /* 3a: External abort() wakes blocked sample -> OS_CANCELLED */
  g_adc_hw[0].block_sample = true;
  g_adc_hw[0].ignore_abort_in_sample = false;
  memset(&arg, 0, sizeof(arg));
  arg.h = h;
  arg.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th, adc_sample_worker, &arg));
  TEST_CHECK(os_typed_sem_wait_deadline(&g_adc_hw[0].entered_sem,
                                        OS_DEADLINE_MS(1000),
                                        OS_DOMAIN_ADC).code == OS_OK);

  TEST_CHECK(os_adc_abort(h).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(arg.res.code == OS_CANCELLED);
  TEST_CHECK(os_adc_get_state(h, &st).code == OS_OK && st.error_count == 1u);

  /* 3b: close(deadline) timeout restores session state without stack UAF */
  g_adc_hw[0].ignore_abort_in_sample = true;
  memset(&arg, 0, sizeof(arg));
  arg.h = h;
  arg.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th, adc_sample_worker, &arg));
  TEST_CHECK(os_typed_sem_wait_deadline(&g_adc_hw[0].entered_sem,
                                        OS_DEADLINE_MS(1000),
                                        OS_DOMAIN_ADC).code == OS_OK);

  TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);
  /* Unblock sample so close can now succeed */
  (void)nxsem_post(&g_adc_hw[0].block_sem);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(arg.res.code == OS_CANCELLED);

  /* 3c: close(deadline) waits for in-flight sample aborted cleanly, then reopen works */
  g_adc_hw[0].ignore_abort_in_sample = false;
  memset(&arg, 0, sizeof(arg));
  arg.h = h;
  arg.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th, adc_sample_worker, &arg));
  TEST_CHECK(os_typed_sem_wait_deadline(&g_adc_hw[0].entered_sem,
                                        OS_DEADLINE_MS(1000),
                                        OS_DOMAIN_ADC).code == OS_OK);

  TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(arg.res.code == OS_CANCELLED);
  TEST_CHECK(!g_adc_hw[0].is_open);

  /* Reopen after close works cleanly */
  g_adc_hw[0].block_sample = false;
  g_adc_hw[0].next_raw[0] = 1234;
  TEST_CHECK(os_adc_open(&k_se12, &h2).code == OS_OK);
  TEST_CHECK(h2.v != h.v);
  TEST_CHECK(os_adc_read_raw(h2, &arg.raw, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(arg.raw == 1234);
  TEST_CHECK(os_adc_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  return 0;
}

/* =========================================================================
 * Test 4: OS_FAMILY_ADC_STREAM 32B cache-line & geometry enforcement
 * ========================================================================= */
static int test_adc_stream_alignment_and_registration(void)
{
  static const os_adc_stream_alias k_wave = { "wave_in", false };
  static _Alignas(32) uint8_t s_dma_win_backing[256];
  os_memory_window win;
  os_memory_topology topo;
  os_cache_ops noop_cache;
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_adc_stream_dev bad_runtime;
  os_adc_stream_family_config_t bad_fcfg;
  os_device_desc bad_desc;

  TEST_CHECK(setup_mock_adc_platform() == 0);

  /* Install a 32B D-Cache topology so runtime cache-line checks enforce 32B */
  os_dma_reset();
  memset(&noop_cache, 0, sizeof(noop_cache));
  memset(&win, 0, sizeof(win));
  win.name = "ADC_TEST_SRAM";
  win.cpu_base = (uintptr_t)s_dma_win_backing;
  win.dma_base = (uintptr_t)s_dma_win_backing;
  win.size = sizeof(s_dma_win_backing);
  win.master_mask = UINT64_C(1);
  win.access = OS_MEMORY_ACCESS_RW;
  win.cache_policy = OS_CACHE_POLICY_WRITE_THROUGH;
  win.cache_line_bytes = 32u;
  noop_cache.invalidate = mock_adc_cache_inv;
  memset(&topo, 0, sizeof(topo));
  topo.windows = &win;
  topo.window_count = 1u;
  topo.cache_ops = &noop_cache;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  TEST_CHECK(os_dma_cache_line_bytes() == 32u);

  /* Registration rejects odd ring_frames and non-32B-aligned half buffer */
  memset(&bad_runtime, 0, sizeof(bad_runtime));
  memset(&bad_fcfg, 0, sizeof(bad_fcfg));
  memset(&bad_desc, 0, sizeof(bad_desc));
  bad_fcfg.resolution_bits  = 16u;
  bad_fcfg.channel_count    = 2u;
  bad_fcfg.input_mode       = OS_ADC_INPUT_SINGLE_ENDED;
  bad_fcfg.full_scale_code  = 65535u;
  bad_fcfg.vref_uv          = UINT32_C(3300000);
  bad_fcfg.actual_sample_hz = UINT32_C(20000);

  bad_desc.family        = OS_FAMILY_ADC_STREAM;
  bad_desc.family_config = (uint8_t *)&bad_fcfg;
  bad_desc.runtime       = (uint8_t *)&bad_runtime;

  /* Registration rejects NULL start op, odd ring_frames, non-32B half buffer */
  {
    os_adc_stream_backend bad_hw = { &g_mock_stream_ops_no_start };
    bad_fcfg.ring_frames = MOCK_STREAM_FRAMES;
    TEST_CHECK(os_adc_stream_backend_register(&bad_desc, &bad_hw) == NULL);
  }

  /* Odd ring_frames = 33 -> reject */
  bad_fcfg.ring_frames = 33u;
  TEST_CHECK(os_adc_stream_backend_register(&bad_desc, &g_stream_hw.base) == NULL);

  /* Half bytes = (10 / 2) * 2 * 2 = 20 bytes (not multiple of 32B) -> reject */
  bad_fcfg.ring_frames = 10u;
  TEST_CHECK(os_adc_stream_backend_register(&bad_desc, &g_stream_hw.base) == NULL);

  /* open() rejects unaligned ring_buf (+1 uint16_t = +2 bytes off 32B) & rolls back */
  g_stream_hw.use_override_ring     = true;
  g_stream_hw.override_ring_buf     = g_stream_hw.ring + 1u;
  g_stream_hw.override_ring_samples = MOCK_STREAM_SAMPLES;
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(h.v == 0u && !g_stream_hw.is_open &&
             g_stream_hw.start_calls == 0u && g_stream_hw.close_calls == 1u);

  /* open() rejects NULL ring_buf & rolls back */
  g_stream_hw.override_ring_buf     = NULL;
  g_stream_hw.override_ring_samples = MOCK_STREAM_SAMPLES;
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(h.v == 0u && !g_stream_hw.is_open &&
             g_stream_hw.start_calls == 0u && g_stream_hw.close_calls == 2u);

  /* open() rejects wrong ring_samples count & rolls back */
  g_stream_hw.override_ring_buf     = g_stream_hw.ring;
  g_stream_hw.override_ring_samples = MOCK_STREAM_SAMPLES - 2u;
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(h.v == 0u && !g_stream_hw.is_open &&
             g_stream_hw.start_calls == 0u && g_stream_hw.close_calls == 3u);

  /* P0-2 regression: start() failure automatically calls close() rollback */
  g_stream_hw.use_override_ring = false;
  g_stream_hw.fail_next_start   = true;
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_IO_ERROR);
  TEST_CHECK(h.v == 0u && !g_stream_hw.is_open && !g_stream_hw.is_started);
  TEST_CHECK(g_stream_hw.start_calls == 1u && g_stream_hw.close_calls == 4u);

  /* P0-2 regression: immediate HT ISR firing inside start() has zero drop */
  {
    uint16_t buf[MOCK_STREAM_HALF];
    os_adc_stream_rx_info rx;
    uint32_t i;

    g_stream_hw.fire_ht_in_start  = true;
    g_stream_hw.start_ht_base_val = 5500u;
    TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_OK);
    TEST_CHECK(h.v != 0u && g_stream_hw.is_open && g_stream_hw.is_started);

    TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                  OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
    TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
    TEST_CHECK(rx.samples_read == MOCK_STREAM_HALF);
    TEST_CHECK(rx.dropped_frames == 0u && rx.flags == OS_ADC_STREAM_ALIGNED);
    for (i = 0u; i < MOCK_STREAM_HALF; i++)
      {
        TEST_CHECK(buf[i] == (uint16_t)(5500u + i));
      }
    TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  }
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Test 5: 2-Half ping-pong read, quiet half_samples overrun, phase mismatch
 * ========================================================================= */
static int test_adc_stream_read_wrap_overrun_and_phase(void)
{
  static const os_adc_stream_alias k_wave = { "wave_in", false };
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_adc_stream_info info;
  os_adc_stream_state st;
  os_adc_stream_rx_info rx;
  uint16_t buf[MOCK_STREAM_SAMPLES];
  uint32_t i;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_OK);

  TEST_CHECK(os_adc_stream_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.resolution_bits == 16u);
  TEST_CHECK(info.channel_count == MOCK_STREAM_CHANNELS);
  TEST_CHECK(info.actual_sample_hz == UINT32_C(20000));
  TEST_CHECK(info.ring_frames == MOCK_STREAM_FRAMES);

  /* Invalid read arguments */
  TEST_CHECK(os_adc_stream_read(h, NULL, 16u, OS_DEADLINE_IMMEDIATE, &rx).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_stream_read(h, buf, 1u, OS_DEADLINE_IMMEDIATE, &rx).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_stream_read(h, buf, 16u, OS_DEADLINE_IMMEDIATE, &rx).code ==
             OS_TIMEOUT);

  /* Normal 2-half ping-pong: HT [0..31] -> partial odd-cap read + rest */
  fill_half(g_stream_hw.ring, false, 1000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);

  /* Read with odd sample_cap = 11 -> must floor to 10 samples (5 whole frames) */
  memset(buf, 0, sizeof(buf));
  TEST_CHECK(os_adc_stream_read(h, buf, 11u, OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == 5u && rx.samples_read == 10u);
  TEST_CHECK(rx.dropped_frames == 0u && rx.flags == OS_ADC_STREAM_ALIGNED);
  for (i = 0u; i < 10u; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(1000u + i));
    }

  /* Drain remaining 22 samples of quiet Half 0 before TC arrives */
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == 11u && rx.samples_read == 22u);
  TEST_CHECK(rx.dropped_frames == 0u && rx.flags == OS_ADC_STREAM_ALIGNED);
  for (i = 0u; i < 22u; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(1010u + i));
    }

  /* TC [32..63] -> read full quiet Half 1 */
  fill_half(g_stream_hw.ring, true, 2000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, true);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.samples_read == MOCK_STREAM_HALF);
  TEST_CHECK(rx.dropped_frames == 0u && rx.flags == OS_ADC_STREAM_ALIGNED);
  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(2000u + i));
    }

  /* Next HT [0..31] (ring wraps back to offset 0) -> read cleanly */
  fill_half(g_stream_hw.ring, false, 3000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.dropped_frames == 0u && rx.flags == OS_ADC_STREAM_ALIGNED);
  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(3000u + i));
    }

  /* Partial read of Half 1 (10 samples), then HT arrives -> remaining 22 samples
   * (11 frames) of Half 1 MUST be overrun-dropped since DMA now overwrites Half 1.
   */
  fill_half(g_stream_hw.ring, true, 4000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, true);
  TEST_CHECK(os_adc_stream_read(h, buf, 10u, OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == 5u && rx.dropped_frames == 0u);

  fill_half(g_stream_hw.ring, false, 5000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.samples_read == MOCK_STREAM_HALF);
  TEST_CHECK(rx.dropped_frames == 11u);
  TEST_CHECK(rx.flags == (OS_ADC_STREAM_OVERRUN | OS_ADC_STREAM_ALIGNED));
  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(5000u + i));
    }

  /* P0-1 regression: fresh open -> back-to-back HT + TC without reading ->
   * Half 0 MUST be dropped as overrun (DMA is now overwriting Half 0), and
   * reader MUST only safely read quiet Half 1!
   */
  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_OK);

  fill_half(g_stream_hw.ring, false, 6000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  /* Corrupt Half 0 right as TC arrives (simulating DMA overwriting Half 0) */
  fill_half(g_stream_hw.ring, false, 0xDEADu);
  fill_half(g_stream_hw.ring, true,  6500u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, true);

  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.samples_read == MOCK_STREAM_HALF);
  TEST_CHECK(rx.dropped_frames == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.flags == (OS_ADC_STREAM_OVERRUN | OS_ADC_STREAM_ALIGNED));
  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(6500u + i));
    }

  /* Phase mismatch: expected next is HT (false), inject TC (true) instead! */
  fill_half(g_stream_hw.ring, true, 7000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, true);

  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.dropped_frames >= (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK((rx.flags & (OS_ADC_STREAM_OVERRUN | OS_ADC_STREAM_ALIGNED)) ==
             (OS_ADC_STREAM_OVERRUN | OS_ADC_STREAM_ALIGNED));
  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(7000u + i));
    }

  /* Next expected after TC is HT (false): pushing HT resumes cleanly with zero overrun */
  fill_half(g_stream_hw.ring, false, 8000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.dropped_frames == 0u && rx.flags == OS_ADC_STREAM_ALIGNED);
  TEST_CHECK(buf[0] == 8000u && buf[MOCK_STREAM_HALF - 1u] == 8031u);

  TEST_CHECK(os_adc_stream_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.overrun_count == 2u);
  TEST_CHECK(st.calibrated);

  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 6: Mid-copy DMA half-switch retry guarantees untorn whole frames
 * ========================================================================= */
static bool g_lap_hook_fired;

static void mid_copy_lap_hook(mock_stream_hw *hw,
                              uint32_t start_sample,
                              uint32_t sample_count)
{
  (void)start_sample;
  (void)sample_count;
  if (!g_lap_hook_fired)
    {
      g_lap_hook_fired = true;
      /* While reader is mid-copy of quiet Half 0 (1000..1031), TC fires:
       * Half 1 (2000..2031) becomes the quiet half and DMA immediately begins
       * overwriting Half 0 (0xBEEF..). Reader must discard Half 0 and retry!
       */
      fill_half(hw->ring, false, 0xBEEFu);
      fill_half(hw->ring, true,  2000u);
      os_adc_stream_backend_notify_half(hw->dev, true);
    }
}

static int test_adc_stream_mid_copy_dma_lap_retry(void)
{
  static const os_adc_stream_alias k_wave = { "wave_in", false };
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_adc_stream_rx_info rx;
  os_adc_stream_state st;
  uint16_t buf[MOCK_STREAM_SAMPLES];
  uint32_t i;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_OK);

  fill_half(g_stream_hw.ring, false, 1000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);

  g_lap_hook_fired = false;
  g_stream_hw.invalidate_hook = mid_copy_lap_hook;

  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);
  g_stream_hw.invalidate_hook = NULL;

  TEST_CHECK(g_lap_hook_fired);
  TEST_CHECK(rx.frames_read == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.samples_read == MOCK_STREAM_HALF);
  TEST_CHECK(rx.dropped_frames == (MOCK_STREAM_HALF / MOCK_STREAM_CHANNELS));
  TEST_CHECK(rx.flags == (OS_ADC_STREAM_OVERRUN | OS_ADC_STREAM_ALIGNED));

  /* Returned buffer MUST be untorn quiet Half 1 [2000..2031] */
  for (i = 0u; i < MOCK_STREAM_HALF; i++)
    {
      TEST_CHECK(buf[i] == (uint16_t)(2000u + i));
    }

  TEST_CHECK(os_adc_stream_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.overrun_count == 1u);

  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 7: Listener (lock-free re-entry check), error notify, concurrent abort/close
 * ========================================================================= */
typedef struct test_stream_listener
{
  os_adc_stream_listener base;
  os_adc_stream          handle;
  uint32_t               calls;
  uint32_t               last_events;
  uint32_t               all_events;
  bool                   state_query_ok;
} test_stream_listener;

static void on_test_stream_event(os_adc_stream_listener *self, uint32_t events)
{
  test_stream_listener *l = OS_CONTAINER_OF(self, test_stream_listener, base);
  os_adc_stream_state st;

  l->calls++;
  l->last_events = events;
  l->all_events |= events;
  /* Calling get_state inside callback proves callback is invoked outside priv->lock */
  if (os_adc_stream_get_state(l->handle, &st).code == OS_OK)
    {
      l->state_query_ok = true;
    }
}

typedef struct stream_reader_arg
{
  os_adc_stream         h;
  os_deadline           deadline;
  uint16_t              buf[MOCK_STREAM_HALF];
  os_adc_stream_rx_info rx;
  os_result             res;
} stream_reader_arg;

static test_thread_ret_t TEST_THREAD_CALL stream_reader_worker(void *p)
{
  stream_reader_arg *arg = (stream_reader_arg *)p;
  arg->res = os_adc_stream_read(arg->h,
                                arg->buf,
                                MOCK_STREAM_HALF,
                                arg->deadline,
                                &arg->rx);
  return TEST_THREAD_RET_ZERO;
}

static sem_t g_inv_entered_sem;
static sem_t g_inv_release_sem;

static void blocking_invalidate_hook(mock_stream_hw *hw,
                                     uint32_t start_sample,
                                     uint32_t sample_count)
{
  (void)hw;
  (void)start_sample;
  (void)sample_count;
  (void)nxsem_post(&g_inv_entered_sem);
  (void)os_typed_sem_wait_deadline(&g_inv_release_sem,
                                   OS_DEADLINE_MS(2000),
                                   OS_DOMAIN_ADC);
}

static int test_adc_stream_listener_error_abort_close(void)
{
  static const os_adc_stream_alias k_wave = { "wave_in", false };
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_adc_stream h2 = OS_ADC_STREAM_INVALID;
  test_stream_listener listener;
  os_adc_stream_rx_info rx;
  os_adc_stream_state st;
  uint16_t buf[MOCK_STREAM_HALF];
  stream_reader_arg rarg;
  test_thread_t th;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_OK);

  /* Listener registration & mask validation */
  memset(&listener, 0, sizeof(listener));
  listener.handle = h;
  TEST_CHECK(os_adc_stream_set_listener(h, &listener.base,
                                        OS_ADC_STREAM_EV_DATA_READY).code ==
             OS_INVALID_ARGUMENT);
  listener.base.on_event = on_test_stream_event;
  TEST_CHECK(os_adc_stream_set_listener(h, &listener.base, 0xFFu).code ==
             OS_INVALID_ARGUMENT);

  TEST_CHECK(os_adc_stream_set_listener(
                 h, &listener.base, OS_ADC_STREAM_EV_ALL).code == OS_OK);

  fill_half(g_stream_hw.ring, false, 100u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  TEST_CHECK(listener.calls == 1u);
  TEST_CHECK(listener.last_events == OS_ADC_STREAM_EV_DATA_READY);
  TEST_CHECK(listener.state_query_ok);

  /* Drain that half */
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);

  /* Hardware error notification wakes/reports OS_IO_ERROR + EV_ERROR */
  os_adc_stream_backend_notify_error(g_stream_hw.dev, OS_ADC_STREAM_HW_ERROR);
  TEST_CHECK(listener.calls == 2u);
  TEST_CHECK(listener.last_events == OS_ADC_STREAM_EV_ERROR);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_IO_ERROR);
  TEST_CHECK((rx.flags & OS_ADC_STREAM_HW_ERROR) != 0u);
  TEST_CHECK(os_adc_stream_get_state(h, &st).code == OS_OK && st.error_count == 1u);

  /* P2-3 regression: close(deadline) timeout restores saved listener & mask */
  TEST_CHECK(nxsem_init(&g_inv_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_inv_release_sem, 0, 0) == 0);
  fill_half(g_stream_hw.ring, true, 150u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, true);
  TEST_CHECK(listener.calls == 3u);

  g_stream_hw.invalidate_hook = blocking_invalidate_hook;
  memset(&rarg, 0, sizeof(rarg));
  rarg.h = h;
  rarg.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th, stream_reader_worker, &rarg));
  TEST_CHECK(os_typed_sem_wait_deadline(&g_inv_entered_sem,
                                        OS_DEADLINE_MS(1000),
                                        OS_DOMAIN_ADC).code == OS_OK);

  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);
  g_stream_hw.invalidate_hook = NULL;
  (void)nxsem_post(&g_inv_release_sem);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(rarg.res.code == OS_CANCELLED);
  (void)nxsem_destroy(&g_inv_entered_sem);
  (void)nxsem_destroy(&g_inv_release_sem);

  /* After close timeout rollback, saved listener MUST still fire on next half */
  fill_half(g_stream_hw.ring, false, 180u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  TEST_CHECK(listener.calls == 4u);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);

  /* Unregister listener -> no further callbacks */
  TEST_CHECK(os_adc_stream_set_listener(h, NULL, 0u).code == OS_OK);
  fill_half(g_stream_hw.ring, true, 200u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, true);
  TEST_CHECK(listener.calls == 4u);
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_OK);

  /* Concurrent blocking read woken by os_adc_stream_abort() -> OS_CANCELLED */
  memset(&rarg, 0, sizeof(rarg));
  rarg.h = h;
  rarg.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th, stream_reader_worker, &rarg));
  test_sleep_ms(20u);
  TEST_CHECK(os_adc_stream_abort(h).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(rarg.res.code == OS_CANCELLED);

  /* Concurrent blocking read woken by os_adc_stream_close(h, deadline) */
  memset(&rarg, 0, sizeof(rarg));
  rarg.h = h;
  rarg.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&th, stream_reader_worker, &rarg));
  test_sleep_ms(20u);
  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(1000)).code == OS_OK);
  TEST_CHECK(test_thread_join(th));
  TEST_CHECK(rarg.res.code == OS_CANCELLED);
  TEST_CHECK(!g_stream_hw.is_open);

  /* Stale handle rejected and reopen increments generation */
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_open(&k_wave, &h2).code == OS_OK);
  TEST_CHECK(h2.v != 0u && h2.v != h.v);
  TEST_CHECK(os_adc_stream_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Public os_adc_stream_open_device checks (valid, wrong family, NULL, busy) */
  TEST_CHECK(os_adc_stream_open_device(NULL, &h2).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_stream_open_device(&g_devs[MOCK_ADC_COUNT], NULL).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_adc_stream_open_device(&g_devs[0], &h2).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_adc_stream_open_device(&g_devs[MOCK_ADC_COUNT], &h2).code == OS_OK &&
             h2.v != 0u);
  TEST_CHECK(os_adc_stream_open_device(&g_devs[MOCK_ADC_COUNT], &h).code == OS_BUSY &&
             h.v == 0u);
  TEST_CHECK(os_adc_stream_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

  return 0;
}

int main(void)
{
  if (test_adc_lifecycle_and_info() != 0)
    {
      return 1;
    }
  if (test_adc_sampling_and_conversions() != 0)
    {
      return 1;
    }
  if (test_adc_concurrent_abort_and_close() != 0)
    {
      return 1;
    }
  if (test_adc_stream_alignment_and_registration() != 0)
    {
      return 1;
    }
  if (test_adc_stream_read_wrap_overrun_and_phase() != 0)
    {
      return 1;
    }
  if (test_adc_stream_mid_copy_dma_lap_retry() != 0)
    {
      return 1;
    }
  if (test_adc_stream_listener_error_abort_close() != 0)
    {
      return 1;
    }

  os_platform_reset();
  destroy_mock_adc_sems();
  printf("test_adc_family: ALL PASSED\n");
  return 0;
}
