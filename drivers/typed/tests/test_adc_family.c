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

#include <drivers/typed/platform/platform_internal.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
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

#include <errno.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef ECANCELED
#  define ECANCELED 105
#endif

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
  bool           fail_next_close;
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
  if (hw->fail_next_close)
    {
      hw->fail_next_close = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_ADC, 0u, 0u };
    }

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

static void mock_adc_signal_abort(os_adc_backend *b)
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
  .signal_abort   = mock_adc_signal_abort,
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
  .signal_abort   = NULL,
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
  bool                    fail_next_close;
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
  if (hw->fail_next_close)
    {
      hw->fail_next_close = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x66u };
    }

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
  if (os_adc_register_device(d, &g_adc_hw[idx].base).code != OS_OK)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_ADC, 0u, 0u };
    }
  g_adc_hw[idx].dev = g_adc_hw[idx].base.owner;
  return OS_RESULT_OK;
}

static os_result mock_stream_probe(const os_device_desc *d, const uint8_t *c)
{
  (void)c;
  ((os_device_desc *)(uintptr_t)d)->family_config = (uint8_t *)&g_stream_fcfg;
  if (os_adc_stream_register_device(d, &g_stream_hw.base).code != OS_OK)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_ADC, 0u, 0u };
    }
  g_stream_hw.dev = g_stream_hw.base.owner;
  return OS_RESULT_OK;
}

static const os_driver g_mock_adc_drv =
{
  .name = "mock_adc",
  .probe = mock_adc_probe,
  .hw_config_size = 0u,
  .hw_config_align = 1u,
  .priv_size = 0u,
  .priv_align = 0u,
  .exclusive_mmio_base = NULL,
  .flags = 0u
};

static const os_driver g_mock_stream_drv =
{
  .name = "mock_adc_stream",
  .probe = mock_stream_probe,
  .hw_config_size = 0u,
  .hw_config_align = 1u,
  .priv_size = 0u,
  .priv_align = 0u,
  .exclusive_mmio_base = NULL,
  .flags = 0u
};

static const os_driver_entry g_drv_entries[2] =
{
  { .compatible = "test,adc",        .driver = &g_mock_adc_drv,    .family = OS_FAMILY_ADC },
  { .compatible = "test,adc-stream", .driver = &g_mock_stream_drv, .family = OS_FAMILY_ADC_STREAM }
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
    .dev_align = _Alignof(os_adc_dev),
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
    .dev_align = _Alignof(os_adc_stream_dev),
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
  g_stream_fcfg.dma_master_id    = 1u;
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

    g_aliases[0] = (os_alias_entry){ .alias = "se12",       .family = OS_FAMILY_ADC,        .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[1] = (os_alias_entry){ .alias = "diff16",     .family = OS_FAMILY_ADC,        .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[2] = (os_alias_entry){ .alias = "grp3",       .family = OS_FAMILY_ADC,        .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[3] = (os_alias_entry){ .alias = "vrefint",    .family = OS_FAMILY_ADC,        .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[4] = (os_alias_entry){ .alias = "chip_temp",  .family = OS_FAMILY_ADC,        .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[5] = (os_alias_entry){ .alias = "wave_in",    .family = OS_FAMILY_ADC_STREAM, .optional = false, .target = NULL, .compatible = NULL };
    g_aliases[6] = (os_alias_entry){ .alias = "opt_adc",    .family = OS_FAMILY_ADC,        .optional = true,  .target = NULL, .compatible = NULL };
    g_aliases[7] = (os_alias_entry){ .alias = "opt_stream", .family = OS_FAMILY_ADC_STREAM, .optional = true,  .target = NULL, .compatible = NULL };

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
    s_stream_win.master_mask      = UINT64_C(1) << 1;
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
  os_memory_topology topo;
  os_cache_ops noop_cache;
  os_adc_stream h = OS_ADC_STREAM_INVALID;
  os_adc_stream_dev bad_runtime;
  os_adc_stream_family_config_t bad_fcfg;
  os_device_desc bad_desc;

  TEST_CHECK(setup_mock_adc_platform() == 0);

  /* Install a 32B D-Cache topology so runtime cache-line checks enforce 32B */
  {
    static os_memory_window s_wins[2];
    os_dma_reset();
    memset(&noop_cache, 0, sizeof(noop_cache));
    memset(s_wins, 0, sizeof(s_wins));
    s_wins[0].name = "ADC_TEST_SRAM";
    s_wins[0].cpu_base = (uintptr_t)s_dma_win_backing;
    s_wins[0].dma_base = (uintptr_t)s_dma_win_backing;
    s_wins[0].size = sizeof(s_dma_win_backing);
    s_wins[0].master_mask = UINT64_C(1) << 1;
    s_wins[0].access = OS_MEMORY_ACCESS_RW;
    s_wins[0].cache_policy = OS_CACHE_POLICY_WRITE_THROUGH;
    s_wins[0].cache_line_bytes = 32u;
    s_wins[1].name = "ADC_TEST_RING";
    s_wins[1].cpu_base = (uintptr_t)g_stream_hw.ring;
    s_wins[1].dma_base = (uintptr_t)g_stream_hw.ring;
    s_wins[1].size = sizeof(g_stream_hw.ring);
    s_wins[1].master_mask = UINT64_C(1) << 1;
    s_wins[1].access = OS_MEMORY_ACCESS_RW;
    s_wins[1].cache_policy = OS_CACHE_POLICY_WRITE_THROUGH;
    s_wins[1].cache_line_bytes = 32u;
    noop_cache.invalidate = mock_adc_cache_inv;
    memset(&topo, 0, sizeof(topo));
    topo.windows = s_wins;
    topo.window_count = 2u;
    topo.cache_ops = &noop_cache;
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
    TEST_CHECK(os_dma_cache_line_bytes() == 32u);
  }

  /* Registration rejects odd ring_frames and non-32B-aligned half buffer */
  memset(&bad_runtime, 0, sizeof(bad_runtime));
  memset(&bad_fcfg, 0, sizeof(bad_fcfg));
  memset(&bad_desc, 0, sizeof(bad_desc));
  bad_fcfg.resolution_bits  = 16u;
  bad_fcfg.channel_count    = 2u;
  bad_fcfg.dma_master_id    = 1u;
  bad_fcfg.input_mode       = OS_ADC_INPUT_SINGLE_ENDED;
  bad_fcfg.full_scale_code  = 65535u;
  bad_fcfg.vref_uv          = UINT32_C(3300000);
  bad_fcfg.actual_sample_hz = UINT32_C(20000);

  bad_desc.family        = OS_FAMILY_ADC_STREAM;
  bad_desc.family_config = (uint8_t *)&bad_fcfg;
  bad_desc.runtime       = (uint8_t *)&bad_runtime;

  /* Registration rejects NULL start op, odd ring_frames, non-32B half buffer */
  {
    os_adc_stream_backend bad_hw = { &g_mock_stream_ops_no_start, NULL };
    bad_fcfg.ring_frames = MOCK_STREAM_FRAMES;
    TEST_CHECK(os_adc_stream_register_device(&bad_desc, &bad_hw).code != OS_OK);
  }

  /* Odd ring_frames = 33 -> reject */
  bad_fcfg.ring_frames = 33u;
  TEST_CHECK(os_adc_stream_register_device(&bad_desc, &g_stream_hw.base).code != OS_OK);

  /* Half bytes = (10 / 2) * 2 * 2 = 20 bytes (not multiple of 32B) -> reject */
  bad_fcfg.ring_frames = 10u;
  TEST_CHECK(os_adc_stream_register_device(&bad_desc, &g_stream_hw.base).code != OS_OK);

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

  /* Immediate deadline stops mid-copy DMA lap retry immediately (C3-P3-3) */
  g_lap_hook_fired = false;
  g_stream_hw.invalidate_hook = mid_copy_lap_hook;
  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_IMMEDIATE, &rx).code == OS_TIMEOUT);
  TEST_CHECK(g_lap_hook_fired);
  g_stream_hw.invalidate_hook = NULL;
  TEST_CHECK(os_adc_stream_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  TEST_CHECK(os_adc_stream_open(&k_wave, &h).code == OS_OK);
  fill_half(g_stream_hw.ring, false, 1000u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);

  g_lap_hook_fired = false;
  g_stream_hw.invalidate_hook = mid_copy_lap_hook;

  TEST_CHECK(os_adc_stream_read(h, buf, MOCK_STREAM_SAMPLES,
                                OS_DEADLINE_MS(100), &rx).code == OS_OK);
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

/* =========================================================================
 * Wave 3A Regression Tests (OS_FAMILY_ADC only; adc_stream untouched)
 * ========================================================================= */

typedef struct w3_adc_mock
{
  os_adc_backend base;
  atomic_bool    block_open;
  atomic_bool    in_open;
  atomic_bool    release_open;
  atomic_bool    fail_open;
  atomic_bool    inject_err;
  atomic_bool    inject_calc_only;
  os_result      err_to_return;
  atomic_int     next_raw;
  atomic_uint    open_ok;
  atomic_uint    close_calls;
  atomic_uint    abort_calls;
  atomic_uint    abort_during_open;
  atomic_uint    shutdown_calls;
} w3_adc_mock;

static bool w3_adc_wait_flag(const atomic_bool *flag, uint32_t timeout_ms)
{
  uint32_t elapsed = 0u;

  while (!atomic_load(flag))
    {
      if (elapsed >= timeout_ms)
        {
          return false;
        }
      test_sleep_ms(1u);
      elapsed++;
    }
  return true;
}

static os_result w3_adc_open(os_adc_backend *b)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);

  if (atomic_load(&m->inject_err) && !atomic_load(&m->inject_calc_only))
    {
      return m->err_to_return;
    }

  if (atomic_load(&m->block_open))
    {
      atomic_store(&m->in_open, true);
      while (!atomic_load(&m->release_open))
        {
          os_typed_sleep_us(500u);
        }
    }

  if (atomic_load(&m->fail_open))
    {
      atomic_store(&m->in_open, false);
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x21u };
    }

  atomic_fetch_add(&m->open_ok, 1u);
  atomic_store(&m->in_open, false);
  return OS_RESULT_OK;
}

static os_result w3_adc_close(os_adc_backend *b, os_deadline deadline)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);
  (void)deadline;

  atomic_fetch_add(&m->close_calls, 1u);
  if (atomic_load(&m->inject_err) && !atomic_load(&m->inject_calc_only))
    {
      return m->err_to_return;
    }
  return OS_RESULT_OK;
}

static os_result w3_adc_sample(os_adc_backend *b,
                               int32_t *out_raw,
                               uint32_t count,
                               os_deadline deadline)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);
  uint32_t i;
  (void)deadline;

  if (atomic_load(&m->inject_err) && !atomic_load(&m->inject_calc_only))
    {
      return m->err_to_return;
    }
  for (i = 0u; i < count; i++)
    {
      out_raw[i] = (int32_t)atomic_load(&m->next_raw);
    }
  return OS_RESULT_OK;
}

static void w3_adc_signal_abort(os_adc_backend *b)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);

  if (atomic_load(&m->in_open))
    {
      atomic_fetch_add(&m->abort_during_open, 1u);
    }
  atomic_fetch_add(&m->abort_calls, 1u);
}

static os_result w3_adc_calc_vref(os_adc_backend *b,
                                  int32_t raw_code,
                                  uint32_t *out_vref_uv)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);
  (void)raw_code;

  if (atomic_load(&m->inject_err))
    {
      return m->err_to_return;
    }
  *out_vref_uv = UINT32_C(3300000);
  return OS_RESULT_OK;
}

static os_result w3_adc_calc_temp(os_adc_backend *b,
                                  int32_t raw_code,
                                  uint32_t vref_uv,
                                  int32_t *out_mc)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);
  (void)raw_code;
  (void)vref_uv;

  if (atomic_load(&m->inject_err))
    {
      return m->err_to_return;
    }
  *out_mc = INT32_C(25000);
  return OS_RESULT_OK;
}

static os_result w3_adc_calibrate(os_adc_backend *b, os_deadline deadline)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);
  (void)deadline;

  if (atomic_load(&m->inject_err) && !atomic_load(&m->inject_calc_only))
    {
      return m->err_to_return;
    }
  return OS_RESULT_OK;
}

static os_result w3_adc_get_cal(os_adc_backend *b, bool *out_cal)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);

  if (atomic_load(&m->inject_err) && !atomic_load(&m->inject_calc_only))
    {
      return m->err_to_return;
    }
  *out_cal = false;
  return OS_RESULT_OK;
}

static os_result w3_adc_shutdown(os_adc_backend *b)
{
  w3_adc_mock *m = OS_CONTAINER_OF(b, w3_adc_mock, base);

  atomic_fetch_add(&m->shutdown_calls, 1u);
  return OS_RESULT_OK;
}

static const os_adc_backend_ops g_w3_adc_ops =
{
  .open           = w3_adc_open,
  .close          = w3_adc_close,
  .sample         = w3_adc_sample,
  .signal_abort   = w3_adc_signal_abort,
  .calc_vref_uv   = w3_adc_calc_vref,
  .calc_temp_mc   = w3_adc_calc_temp,
  .calibrate      = w3_adc_calibrate,
  .get_calibrated = w3_adc_get_cal,
  .shutdown       = w3_adc_shutdown
};

typedef struct w3_adc_worker_ctx
{
  const os_device_desc *desc;
  os_adc                h;
  os_deadline           deadline;
  int                   kind; /* 0=open, 1=reset, 2=read_raw, 3=calibrate, 4=close */
  uint32_t              inject_count;
  uint32_t              worker_hits;
  int32_t               raw;
  atomic_bool           started;
  os_result             res;
} w3_adc_worker_ctx;

static test_thread_ret_t TEST_THREAD_CALL w3_adc_worker_fn(void *arg)
{
  w3_adc_worker_ctx *ctx = (w3_adc_worker_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->inject_count > 0u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, ctx->inject_count);
    }
  atomic_store(&ctx->started, true);

  if (ctx->kind == 0)
    {
      ctx->res = os_adc_open_device(ctx->desc, &ctx->h);
    }
  else if (ctx->kind == 1)
    {
      os_adc_family_reset();
      ctx->res = OS_RESULT_OK;
    }
  else if (ctx->kind == 2)
    {
      ctx->res = os_adc_read_raw(ctx->h, &ctx->raw, ctx->deadline);
    }
  else if (ctx->kind == 3)
    {
      ctx->res = os_adc_calibrate(ctx->h, ctx->deadline);
    }
  else
    {
      ctx->res = os_adc_close(ctx->h, ctx->deadline);
    }

  ctx->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

/* [T-W3-ADC-1] Blocking hw->ops->open() + os_adc_family_reset() MUST NEVER
 * call hw->ops->abort() concurrently with open(), and must roll back cleanly.
 */
static int test_w3_adc_reset_during_open_never_aborts(void)
{
  os_adc_dev dev_store;
  os_adc_family_config_t fcfg;
  os_device_desc desc;
  w3_adc_mock mock;
  w3_adc_mock alt_mock;
  uint32_t total_hits = 0u;
  uint32_t i;

  os_adc_family_reset();
  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.resolution_bits = 12u;
  fcfg.group_channel_count = 1u;
  fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
  fcfg.internal_kind = OS_ADC_INTERNAL_NONE;
  fcfg.full_scale_code = 4095u;
  fcfg.vref_uv = UINT32_C(3300000);

  memset(&alt_mock, 0, sizeof(alt_mock));
  alt_mock.base.ops = &g_w3_adc_ops;

  memset(&desc, 0, sizeof(desc));
  desc.name = "adc_w3_open";
  desc.family = OS_FAMILY_ADC;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&dev_store;
  desc.family_config = (uint8_t *)&fcfg;

  for (i = 0u; i < 12u; i++)
    {
      w3_adc_worker_ctx w_open;
      w3_adc_worker_ctx w_rst;
      test_thread_t t_open;
      test_thread_t t_rst;
      bool fail_open = ((i & 1u) != 0u);

      memset(&dev_store, 0, sizeof(dev_store));
      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_w3_adc_ops;
      atomic_store(&mock.block_open, true);
      atomic_store(&mock.fail_open, fail_open);
      TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK && mock.base.owner == &dev_store);

      memset(&w_open, 0, sizeof(w_open));
      w_open.desc = &desc;
      w_open.kind = 0;
      TEST_CHECK(test_thread_start(&t_open, w3_adc_worker_fn, &w_open));
      TEST_CHECK(w3_adc_wait_flag(&mock.in_open, 1000u));

      /* Re-registration during OPENING must be rejected without mutation */
      TEST_CHECK(os_adc_register_device(&desc, &alt_mock.base).code == OS_BUSY);
      TEST_CHECK(dev_store.hw == &mock.base);

      memset(&w_rst, 0, sizeof(w_rst));
      w_rst.kind = 1;
      w_rst.inject_count = 2u;
      TEST_CHECK(test_thread_start(&t_rst, w3_adc_worker_fn, &w_rst));
      TEST_CHECK(w3_adc_wait_flag(&w_rst.started, 1000u));
      test_sleep_ms(3u);

      /* CRITICAL [W3-ADC-P2-1]: ops->abort MUST NOT run during open() */
      TEST_CHECK(atomic_load(&mock.abort_calls) == 0u);
      TEST_CHECK(atomic_load(&mock.abort_during_open) == 0u);
      TEST_CHECK(atomic_load(&mock.close_calls) == 0u);
      TEST_CHECK(atomic_load(&mock.shutdown_calls) == 0u);

      atomic_store(&mock.release_open, true);
      TEST_CHECK(test_thread_join(t_open));
      TEST_CHECK(test_thread_join(t_rst));

      TEST_CHECK(atomic_load(&mock.abort_calls) == 0u);
      TEST_CHECK(atomic_load(&mock.abort_during_open) == 0u);
      TEST_CHECK(w_open.h.v == 0u);
      TEST_CHECK(w_open.res.domain == OS_DOMAIN_ADC);
      TEST_CHECK(w_open.res.code == (fail_open ? OS_IO_ERROR : OS_UNAVAILABLE));
      TEST_CHECK(atomic_load(&mock.close_calls) == atomic_load(&mock.open_ok));
      TEST_CHECK(atomic_load(&mock.shutdown_calls) == 1u);
      TEST_CHECK(dev_store.hw == NULL && mock.base.owner == NULL);
      total_hits += w_rst.worker_hits;
    }

  TEST_CHECK(total_hits > 0u);
  return 0;
}

/* [T-W3-ADC-2] Busy re-register, uniform OS_CANCELLED error_count accounting
 * (incl. post-op_lock abort for sample & calibrate), bad thread context, and
 * OS_DOMAIN_ADC normalization.
 */
static int test_w3_adc_reregister_cancel_errcount_and_context(void)
{
  static const os_adc_alias k_se12 = { "se12", false };
  os_adc h = OS_ADC_INVALID;
  os_adc h_bad = OS_ADC_INVALID;
  os_adc_info info;
  os_adc_state st;
  int32_t raw = 0;
  int32_t uv = 0;
  int32_t temp_mc = 0;
  uint32_t vref_uv = 0u;
  os_result res;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_open(&k_se12, &h).code == OS_OK);

  /* Part A: Active-session re-registration returns NULL without mutation */
  {
    os_adc_family_config_t alt_fcfg = g_adc_fcfg[0];
    w3_adc_mock alt_mock;
    uint8_t *orig_fcfg = g_devs[0].family_config;

    memset(&alt_mock, 0, sizeof(alt_mock));
    alt_mock.base.ops = &g_w3_adc_ops;
    alt_fcfg.vref_uv = UINT32_C(2500000);
    g_devs[0].family_config = (uint8_t *)&alt_fcfg;

    TEST_CHECK(os_adc_register_device(&g_devs[0], &alt_mock.base).code == OS_BUSY);
    TEST_CHECK(os_adc_get_info(h, &info).code == OS_OK);
    TEST_CHECK(info.vref_uv == UINT32_C(3300000));

    TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(os_adc_register_device(&g_devs[0], &g_adc_hw[0].base).code ==
               OS_OK && g_adc_hw[0].base.owner == &g_adc_devs[0]);
    TEST_CHECK(os_adc_open(&k_se12, &h).code == OS_OK);
    TEST_CHECK(os_adc_get_info(h, &info).code == OS_OK);
    TEST_CHECK(info.vref_uv == UINT32_C(2500000));

    g_devs[0].family_config = orig_fcfg;
    TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(os_adc_register_device(&g_devs[0], &g_adc_hw[0].base).code ==
               OS_OK && g_adc_hw[0].base.owner == &g_adc_devs[0]);
    TEST_CHECK(os_adc_open(&k_se12, &h).code == OS_OK);
  }

  /* Part B: Uniform OS_CANCELLED error_count across in-flight & post-op_lock */
  g_adc_hw[0].block_sample = true;
  g_adc_hw[0].ignore_abort_in_sample = false;
  g_adc_hw[0].sample_calls = 0u;
  g_adc_hw[0].calibrate_calls = 0u;

  /* B1: Post-op_lock abort on read_raw increments error_count */
  {
    w3_adc_worker_ctx w1;
    w3_adc_worker_ctx w2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&w1, 0, sizeof(w1));
    memset(&w2, 0, sizeof(w2));
    w1.h = h;
    w1.kind = 2;
    w1.deadline = OS_DEADLINE_MS(2000);
    w2.h = h;
    w2.kind = 2;
    w2.deadline = OS_DEADLINE_MS(2000);

    TEST_CHECK(test_thread_start(&t1, w3_adc_worker_fn, &w1));
    TEST_CHECK(os_typed_sem_wait_deadline(&g_adc_hw[0].entered_sem,
                                          OS_DEADLINE_MS(1000),
                                          OS_DOMAIN_ADC).code == OS_OK);
    TEST_CHECK(test_thread_start(&t2, w3_adc_worker_fn, &w2));
    TEST_CHECK(w3_adc_wait_flag(&w2.started, 1000u));
    test_sleep_ms(10u);

    TEST_CHECK(os_adc_abort(h).code == OS_OK);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(w1.res.code == OS_CANCELLED);
    TEST_CHECK(w2.res.code == OS_CANCELLED);
    TEST_CHECK(g_adc_hw[0].sample_calls == 1u);
    TEST_CHECK(os_adc_get_state(h, &st).code == OS_OK && st.error_count == 2u);
  }

  /* B2: Post-op_lock abort on calibrate increments error_count */
  {
    w3_adc_worker_ctx w1;
    w3_adc_worker_ctx w2;
    test_thread_t t1;
    test_thread_t t2;

    memset(&w1, 0, sizeof(w1));
    memset(&w2, 0, sizeof(w2));
    w1.h = h;
    w1.kind = 2;
    w1.deadline = OS_DEADLINE_MS(2000);
    w2.h = h;
    w2.kind = 3;
    w2.deadline = OS_DEADLINE_MS(2000);

    TEST_CHECK(test_thread_start(&t1, w3_adc_worker_fn, &w1));
    TEST_CHECK(os_typed_sem_wait_deadline(&g_adc_hw[0].entered_sem,
                                          OS_DEADLINE_MS(1000),
                                          OS_DOMAIN_ADC).code == OS_OK);
    TEST_CHECK(test_thread_start(&t2, w3_adc_worker_fn, &w2));
    TEST_CHECK(w3_adc_wait_flag(&w2.started, 1000u));
    test_sleep_ms(10u);

    TEST_CHECK(os_adc_abort(h).code == OS_OK);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(w1.res.code == OS_CANCELLED);
    TEST_CHECK(w2.res.code == OS_CANCELLED);
    TEST_CHECK(g_adc_hw[0].calibrate_calls == 0u);
    TEST_CHECK(os_adc_get_state(h, &st).code == OS_OK && st.error_count == 4u);
  }

  /* B3: Pre-op_lock timeout after abort + TLS -ECANCELED close worker */
  {
    w3_adc_worker_ctx w1;
    w3_adc_worker_ctx w2;
    w3_adc_worker_ctx w_cl;
    test_thread_t t1;
    test_thread_t t2;
    test_thread_t t_cl;

    g_adc_hw[0].ignore_abort_in_sample = true;
    memset(&w1, 0, sizeof(w1));
    memset(&w2, 0, sizeof(w2));
    w1.h = h;
    w1.kind = 2;
    w1.deadline = OS_DEADLINE_MS(2000);
    w2.h = h;
    w2.kind = 3;
    w2.deadline = OS_DEADLINE_MS(80);

    TEST_CHECK(test_thread_start(&t1, w3_adc_worker_fn, &w1));
    TEST_CHECK(os_typed_sem_wait_deadline(&g_adc_hw[0].entered_sem,
                                          OS_DEADLINE_MS(1000),
                                          OS_DOMAIN_ADC).code == OS_OK);
    TEST_CHECK(test_thread_start(&t2, w3_adc_worker_fn, &w2));
    TEST_CHECK(w3_adc_wait_flag(&w2.started, 1000u));
    test_sleep_ms(5u);
    TEST_CHECK(os_adc_abort(h).code == OS_OK);
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(w2.res.code == OS_CANCELLED);

    memset(&w_cl, 0, sizeof(w_cl));
    w_cl.h = h;
    w_cl.kind = 4;
    w_cl.deadline = OS_DEADLINE_MS(500);
    w_cl.inject_count = 1u;
    TEST_CHECK(test_thread_start(&t_cl, w3_adc_worker_fn, &w_cl));
    TEST_CHECK(test_thread_join(t_cl));
    TEST_CHECK(w_cl.worker_hits > 0u);
    TEST_CHECK(w_cl.res.code != OS_OK);

    (void)nxsem_post(&g_adc_hw[0].block_sem);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(w1.res.code == OS_CANCELLED);
    TEST_CHECK(os_adc_get_state(h, &st).code == OS_OK && st.error_count == 6u);
    g_adc_hw[0].ignore_abort_in_sample = false;
    g_adc_hw[0].block_sample = false;
  }

  /* Part C: Bad thread context rejection across ALL thread-only entry points */
  g_host_in_isr = true;
  res = os_adc_open(&k_se12, &h_bad);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_open_path("/dev/typed/se12", &h_bad);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_open_device(&g_devs[0], &h_bad);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_close(h, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_read_raw(h, &raw, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_read_uv(h, &uv, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_sample_group_raw(h, &raw, 1u, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_read_vref_uv(h, &vref_uv, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_read_temp_mc(h, UINT32_C(3300000), &temp_mc,
                            OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);
  res = os_adc_calibrate(h, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_INVALID_CONTEXT && res.domain == OS_DOMAIN_ADC);

  /* ISR-safe APIs still allowed */
  TEST_CHECK(os_adc_get_info(h, &info).code == OS_OK);
  TEST_CHECK(os_adc_get_state(h, &st).code == OS_OK);
  TEST_CHECK(os_adc_abort(h).code == OS_OK);
  g_host_in_isr = false;

  TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Part D: Domain normalization for un-namespaced (domain == 0) backend errors */
  {
    os_adc_dev dev_store;
    os_adc_family_config_t fcfg;
    os_device_desc desc;
    w3_adc_mock mock;

    os_adc_family_reset();
    memset(&dev_store, 0, sizeof(dev_store));
    memset(&mock, 0, sizeof(mock));
    mock.base.ops = &g_w3_adc_ops;
    mock.err_to_return = (os_result){ OS_IO_ERROR, 0u, 0u, 0x6Bu };

    memset(&fcfg, 0, sizeof(fcfg));
    fcfg.resolution_bits = 12u;
    fcfg.group_channel_count = 1u;
    fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
    fcfg.internal_kind = OS_ADC_INTERNAL_VREFINT;
    fcfg.full_scale_code = 4095u;
    fcfg.vref_uv = UINT32_C(3300000);

    memset(&desc, 0, sizeof(desc));
    desc.name = "adc_norm";
    desc.family = OS_FAMILY_ADC;
    desc.state = OS_DEVICE_STATE_READY;
    desc.runtime = (uint8_t *)&dev_store;
    desc.family_config = (uint8_t *)&fcfg;
    TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK && mock.base.owner == &dev_store);

    atomic_store(&mock.inject_err, true);
    res = os_adc_open_device(&desc, &h);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC &&
               res.detail == 0x6Bu);

    atomic_store(&mock.inject_err, false);
    TEST_CHECK(os_adc_open_device(&desc, &h).code == OS_OK);

    atomic_store(&mock.inject_err, true);
    res = os_adc_read_raw(h, &raw, OS_DEADLINE_MS(100));
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
    res = os_adc_calibrate(h, OS_DEADLINE_MS(100));
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
    res = os_adc_get_state(h, &st);
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
    res = os_adc_abort(h);
    TEST_CHECK(res.code == OS_OK);

    atomic_store(&mock.inject_calc_only, true);
    res = os_adc_read_vref_uv(h, &vref_uv, OS_DEADLINE_MS(100));
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
    atomic_store(&mock.inject_calc_only, false);

    res = os_adc_close(h, OS_DEADLINE_MS(100));
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);

    /* Failed close cancels close -> reopen blocked until retry close succeeds */
    {
      os_adc h_busy = OS_ADC_INVALID;
      atomic_store(&mock.inject_err, false);
      TEST_CHECK(os_adc_open_device(&desc, &h_busy).code == OS_BUSY);
      TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
    }

    /* Re-register idle device as TEMP_SENSOR to verify calc_temp_mc norm */
    fcfg.internal_kind = OS_ADC_INTERNAL_TEMP_SENSOR;
    TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK && mock.base.owner == &dev_store);
    TEST_CHECK(os_adc_open_device(&desc, &h).code == OS_OK);
    atomic_store(&mock.inject_calc_only, true);
    atomic_store(&mock.inject_err, true);
    res = os_adc_read_temp_mc(h, UINT32_C(3300000), &temp_mc,
                              OS_DEADLINE_MS(100));
    TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
    atomic_store(&mock.inject_err, false);
    TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
    os_adc_family_reset();
  }

  return 0;
}

/* [T-W3-ADC-3] Extreme raw * vref_uv * (diff ? 2 : 1) / full_scale without
 * signed int64_t overflow (UBSan clean) and exact remainder carry.
 */
static int test_w3_adc_read_uv_extreme_overflow(void)
{
  static const struct
  {
    int32_t           raw;
    uint32_t          vref_uv;
    uint32_t          full_scale;
    os_adc_input_mode mode;
    int32_t           expected_uv;
  } k_cases[] =
  {
    { INT32_MAX,        UINT32_MAX, UINT32_C(1), OS_ADC_INPUT_SINGLE_ENDED, INT32_MAX },
    { INT32_MAX,        UINT32_MAX, UINT32_C(1), OS_ADC_INPUT_DIFFERENTIAL, INT32_MAX },
    { INT32_MIN,        UINT32_MAX, UINT32_C(1), OS_ADC_INPUT_SINGLE_ENDED, INT32_MIN },
    { INT32_MIN,        UINT32_MAX, UINT32_C(1), OS_ADC_INPUT_DIFFERENTIAL, INT32_MIN },
    { INT32_MIN,        UINT32_C(1), UINT32_C(1), OS_ADC_INPUT_SINGLE_ENDED, INT32_MIN },
    { INT32_MIN + 1,    UINT32_C(1), UINT32_C(1), OS_ADC_INPUT_SINGLE_ENDED, INT32_MIN + 1 },
    { INT32_MAX,        UINT32_MAX, UINT32_MAX,  OS_ADC_INPUT_SINGLE_ENDED, INT32_MAX },
    { INT32_MAX,        UINT32_MAX, UINT32_MAX,  OS_ADC_INPUT_DIFFERENTIAL, INT32_MAX },
    { INT32_C(1000000000), UINT32_MAX, UINT32_MAX, OS_ADC_INPUT_DIFFERENTIAL, INT32_C(2000000000) },
    { INT32_C(-1000000000), UINT32_MAX, UINT32_MAX, OS_ADC_INPUT_DIFFERENTIAL, INT32_C(-2000000000) },
    { INT32_C(3),       UINT32_C(5), UINT32_C(4), OS_ADC_INPUT_DIFFERENTIAL, INT32_C(7) },
    { INT32_C(-3),      UINT32_C(5), UINT32_C(4), OS_ADC_INPUT_DIFFERENTIAL, INT32_C(-7) }
  };

  os_adc_dev dev_store;
  os_adc_family_config_t fcfg;
  os_device_desc desc;
  w3_adc_mock mock;
  size_t i;

  os_adc_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&mock, 0, sizeof(mock));
  mock.base.ops = &g_w3_adc_ops;

  memset(&desc, 0, sizeof(desc));
  desc.name = "adc_ovf";
  desc.family = OS_FAMILY_ADC;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&dev_store;
  desc.family_config = (uint8_t *)&fcfg;

  for (i = 0u; i < sizeof(k_cases) / sizeof(k_cases[0]); i++)
    {
      os_adc h = OS_ADC_INVALID;
      int32_t uv = 0;

      memset(&fcfg, 0, sizeof(fcfg));
      fcfg.resolution_bits = 32u;
      fcfg.group_channel_count = 1u;
      fcfg.input_mode = k_cases[i].mode;
      fcfg.internal_kind = OS_ADC_INTERNAL_NONE;
      fcfg.full_scale_code = k_cases[i].full_scale;
      fcfg.vref_uv = k_cases[i].vref_uv;

      atomic_store(&mock.next_raw, k_cases[i].raw);
      TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK && mock.base.owner == &dev_store);
      TEST_CHECK(os_adc_open_device(&desc, &h).code == OS_OK);
      TEST_CHECK(os_adc_read_uv(h, &uv, OS_DEADLINE_MS(100)).code == OS_OK);
      TEST_CHECK(uv == k_cases[i].expected_uv);
      TEST_CHECK(os_adc_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
    }

  os_adc_family_reset();
  return 0;
}

typedef struct gb_adc_closing_mock
{
  os_adc_backend base;
  atomic_bool    in_sample;
  atomic_bool    release_sample;
  atomic_bool    in_close;
  atomic_bool    abort_seen;
  atomic_uint    abort_calls;
  atomic_uint    close_calls;
  atomic_uint    abort_during_or_after_close;
} gb_adc_closing_mock;

static os_result gb_adc_sample_hold(os_adc_backend *b,
                                    int32_t *out_raw,
                                    uint32_t count,
                                    os_deadline deadline)
{
  gb_adc_closing_mock *m = OS_CONTAINER_OF(b, gb_adc_closing_mock, base);
  (void)out_raw;
  (void)count;
  (void)deadline;

  atomic_store(&m->in_sample, true);
  while (!atomic_load(&m->release_sample))
    {
      os_typed_sleep_us(500u);
    }
  return (os_result){ OS_CANCELLED, OS_DOMAIN_ADC, 0u, 0u };
}

static void gb_adc_signal_abort_track(os_adc_backend *b)
{
  gb_adc_closing_mock *m = OS_CONTAINER_OF(b, gb_adc_closing_mock, base);

  if (atomic_load(&m->in_close) || atomic_load(&m->close_calls) > 0u)
    {
      atomic_fetch_add(&m->abort_during_or_after_close, 1u);
    }
  atomic_fetch_add(&m->abort_calls, 1u);
  atomic_store(&m->abort_seen, true);
}

static os_result gb_adc_close_track(os_adc_backend *b, os_deadline deadline)
{
  gb_adc_closing_mock *m = OS_CONTAINER_OF(b, gb_adc_closing_mock, base);
  (void)deadline;

  atomic_store(&m->in_close, true);
  test_sleep_ms(8u);
  atomic_fetch_add(&m->close_calls, 1u);
  atomic_store(&m->in_close, false);
  return OS_RESULT_OK;
}

static const os_adc_backend_ops g_gb_adc_closing_ops =
{
  .sample = gb_adc_sample_hold,
  .signal_abort = gb_adc_signal_abort_track,
  .close  = gb_adc_close_track
};

typedef struct gb_adc_op_arg
{
  os_adc      handle;
  os_result   res;
  atomic_bool started;
  atomic_bool done;
} gb_adc_op_arg;

static test_thread_ret_t TEST_THREAD_CALL gb_adc_read_worker(void *arg)
{
  gb_adc_op_arg *a = (gb_adc_op_arg *)arg;
  int32_t raw = 0;

  atomic_store(&a->started, true);
  a->res = os_adc_read_raw(a->handle, &raw, OS_DEADLINE_MS(2000));
  atomic_store(&a->done, true);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL gb_adc_close_worker(void *arg)
{
  gb_adc_op_arg *a = (gb_adc_op_arg *)arg;

  atomic_store(&a->started, true);
  a->res = os_adc_close(a->handle, OS_DEADLINE_MS(2000));
  atomic_store(&a->done, true);
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL gb_adc_reset_worker(void *arg)
{
  gb_adc_op_arg *a = (gb_adc_op_arg *)arg;

  atomic_store(&a->started, true);
  os_adc_family_reset();
  atomic_store(&a->done, true);
  return TEST_THREAD_RET_ZERO;
}

/* [GB-P3-ADC-P2-1]: family_reset() observing OS_TYPED_SESS_CLOSING with
 * active_ops > 0 MUST NOT invoke ops->abort() (no unpinned race against
 * ops->close()).
 */
static int test_gb_adc_reset_during_closing_never_aborts(void)
{
  os_adc_dev dev_store;
  os_adc_family_config_t fcfg;
  os_device_desc desc;
  gb_adc_closing_mock mock;
  uint32_t round;

  os_adc_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&fcfg, 0, sizeof(fcfg));
  fcfg.resolution_bits = 12u;
  fcfg.group_channel_count = 1u;
  fcfg.input_mode = OS_ADC_INPUT_SINGLE_ENDED;
  fcfg.internal_kind = OS_ADC_INTERNAL_NONE;
  fcfg.full_scale_code = 4095u;
  fcfg.vref_uv = UINT32_C(3300000);

  memset(&desc, 0, sizeof(desc));
  desc.name = "adc_gb_closing";
  desc.family = OS_FAMILY_ADC;
  desc.state = OS_DEVICE_STATE_READY;
  desc.runtime = (uint8_t *)&dev_store;
  desc.family_config = (uint8_t *)&fcfg;

  /* Round 0: cold init; Round 1: post-reset reinit without memset(dev_store) */
  for (round = 0u; round < 2u; round++)
    {
      os_adc h = OS_ADC_INVALID;
      gb_adc_op_arg r_arg;
      gb_adc_op_arg c_arg;
      gb_adc_op_arg x_arg;
      test_thread_t t_read;
      test_thread_t t_close;
      test_thread_t t_reset;

      memset(&mock, 0, sizeof(mock));
      mock.base.ops = &g_gb_adc_closing_ops;

      TEST_CHECK(os_adc_register_device(&desc, &mock.base).code == OS_OK && mock.base.owner == &dev_store);
      TEST_CHECK(os_adc_open_device(&desc, &h).code == OS_OK);

      memset(&r_arg, 0, sizeof(r_arg));
      memset(&c_arg, 0, sizeof(c_arg));
      memset(&x_arg, 0, sizeof(x_arg));
      r_arg.handle = h;
      c_arg.handle = h;

      TEST_CHECK(test_thread_start(&t_read, gb_adc_read_worker, &r_arg));
      TEST_CHECK(w3_adc_wait_flag(&mock.in_sample, 1000u));

      TEST_CHECK(test_thread_start(&t_close, gb_adc_close_worker, &c_arg));
      TEST_CHECK(w3_adc_wait_flag(&mock.abort_seen, 1000u));
      TEST_CHECK(atomic_load(&mock.abort_calls) == 1u);

      /* Session is now CLOSING with active_ops == 1; launch family_reset() */
      TEST_CHECK(test_thread_start(&t_reset, gb_adc_reset_worker, &x_arg));
      TEST_CHECK(w3_adc_wait_flag(&x_arg.started, 1000u));
      test_sleep_ms(12u);

      /* adc_reset_pass2() must NOT issue a second unpinned abort() */
      TEST_CHECK(atomic_load(&mock.abort_calls) == 1u);
      TEST_CHECK(!atomic_load(&x_arg.done));

      atomic_store(&mock.release_sample, true);
      TEST_CHECK(test_thread_join(t_read));
      TEST_CHECK(test_thread_join(t_close));
      TEST_CHECK(test_thread_join(t_reset));

      TEST_CHECK(r_arg.res.code == OS_CANCELLED);
      TEST_CHECK(c_arg.res.code == OS_OK);
      TEST_CHECK(atomic_load(&mock.abort_calls) == 1u);
      TEST_CHECK(atomic_load(&mock.close_calls) == 1u);
      TEST_CHECK(atomic_load(&mock.abort_during_or_after_close) == 0u);
    }

  return 0;
}

static int test_v3_adc_and_stream_regressions(void)
{
  static const os_adc_alias k_se12 = { "se12", false };
  static const os_adc_stream_alias k_wave = { "wave_in", false };
  os_adc_dev extra_adc_rt;
  os_adc_stream_dev extra_st_rt;
  os_device_desc extra_desc;
  os_adc_family_config_t bad_adc_cfg;
  os_adc_stream_family_config_t bad_st_cfg;
  os_adc_backend fresh_adc_hw;
  os_adc_stream_backend fresh_st_hw;
  os_adc_stream sh = OS_ADC_STREAM_INVALID;
  os_adc ah = OS_ADC_INVALID;
  uint16_t buf[MOCK_STREAM_HALF];
  int32_t raw = 0;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(!os_adc_backend_is_cancelled(NULL));
  TEST_CHECK(!os_adc_backend_is_cancelled(&g_adc_hw[0].base));

  /* Duplicate hw->owner rejected with OS_BUSY (adc & adc_stream) */
  memset(&extra_adc_rt, 0, sizeof(extra_adc_rt));
  memset(&extra_desc, 0, sizeof(extra_desc));
  extra_desc.name = "dup_adc";
  extra_desc.family = OS_FAMILY_ADC;
  extra_desc.state = OS_DEVICE_STATE_READY;
  extra_desc.runtime = (uint8_t *)&extra_adc_rt;
  extra_desc.family_config = (uint8_t *)&g_adc_fcfg[0];
  TEST_CHECK(os_adc_register_device(&extra_desc, &g_adc_hw[0].base).code ==
             OS_BUSY);

  /* full_scale_code > (1ULL << resolution_bits) - 1 rejected (C3-P3-2) */
  bad_adc_cfg = g_adc_fcfg[0];
  bad_adc_cfg.resolution_bits = 12u;
  bad_adc_cfg.full_scale_code = 4096u;
  extra_desc.family_config = (uint8_t *)&bad_adc_cfg;
  memset(&fresh_adc_hw, 0, sizeof(fresh_adc_hw));
  fresh_adc_hw.ops = &g_mock_adc_ops_full;
  TEST_CHECK(os_adc_register_device(&extra_desc, &fresh_adc_hw).code ==
             OS_INVALID_ARGUMENT);

  /* adc_stream duplicate owner, resolution_bits > 16, dma_master_id 0/64, full_scale_code */
  memset(&extra_st_rt, 0, sizeof(extra_st_rt));
  extra_desc.name = "dup_st";
  extra_desc.family = OS_FAMILY_ADC_STREAM;
  extra_desc.runtime = (uint8_t *)&extra_st_rt;
  extra_desc.family_config = (uint8_t *)&g_stream_fcfg;
  TEST_CHECK(os_adc_stream_register_device(&extra_desc, &g_stream_hw.base).code ==
             OS_BUSY);

  memset(&fresh_st_hw, 0, sizeof(fresh_st_hw));
  fresh_st_hw.ops = &g_mock_stream_ops;
  bad_st_cfg = g_stream_fcfg;
  bad_st_cfg.resolution_bits = 20u;
  bad_st_cfg.full_scale_code = (UINT32_C(1) << 20) - 1u;
  extra_desc.family_config = (uint8_t *)&bad_st_cfg;
  TEST_CHECK(os_adc_stream_register_device(&extra_desc, &fresh_st_hw).code ==
             OS_INVALID_ARGUMENT);
  bad_st_cfg = g_stream_fcfg;
  bad_st_cfg.dma_master_id = 0u;
  TEST_CHECK(os_adc_stream_register_device(&extra_desc, &fresh_st_hw).code ==
             OS_INVALID_ARGUMENT);
  bad_st_cfg.dma_master_id = 64u;
  TEST_CHECK(os_adc_stream_register_device(&extra_desc, &fresh_st_hw).code ==
             OS_INVALID_ARGUMENT);
  bad_st_cfg.dma_master_id = 1u;
  bad_st_cfg.resolution_bits = 12u;
  bad_st_cfg.full_scale_code = 4096u;
  TEST_CHECK(os_adc_stream_register_device(&extra_desc, &fresh_st_hw).code ==
             OS_INVALID_ARGUMENT);

  /* C3-P2-1: HW_ERROR stays latched when buffered frames are returned with out_info == NULL */
  TEST_CHECK(os_adc_stream_open(&k_wave, &sh).code == OS_OK);
  fill_half(g_stream_hw.ring, false, 700u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  os_adc_stream_backend_notify_error(g_stream_hw.dev, OS_ADC_STREAM_HW_ERROR);
  TEST_CHECK(os_adc_stream_read(sh, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, NULL).code == OS_OK);
  TEST_CHECK(os_adc_stream_read(sh, buf, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, NULL).code == OS_IO_ERROR);
  TEST_CHECK(os_adc_stream_close(sh, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Idle abort does not poison subsequent read or os_adc_backend_is_cancelled */
  TEST_CHECK(os_adc_open(&k_se12, &ah).code == OS_OK);
  TEST_CHECK(os_adc_abort(ah).code == OS_OK);
  TEST_CHECK(!os_adc_backend_is_cancelled(&g_adc_hw[0].base));
  g_adc_hw[0].next_raw[0] = 1234;
  TEST_CHECK(os_adc_read_raw(ah, &raw, OS_DEADLINE_MS(100)).code == OS_OK &&
             raw == 1234);
  TEST_CHECK(os_adc_close(ah, OS_DEADLINE_MS(100)).code == OS_OK);
  return 0;
}

typedef struct d5_stream_listener_spy
{
  os_adc_stream_listener base;
  uint32_t               events;
} d5_stream_listener_spy;

static void d5_stream_on_event(os_adc_stream_listener *self, uint32_t events)
{
  d5_stream_listener_spy *spy =
    OS_CONTAINER_OF(self, d5_stream_listener_spy, base);
  spy->events |= events;
}

static int test_d5_adc_stream_fail_closed_close(void)
{
  static const os_adc_stream_alias k_wave = { "wave_in", false };
  os_adc_stream sh = OS_ADC_STREAM_INVALID;
  os_adc_stream sh2 = OS_ADC_STREAM_INVALID;
  d5_stream_listener_spy spy;
  uint16_t out[MOCK_STREAM_HALF];
  os_adc_stream_rx_info info;
  os_result res;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_stream_open(&k_wave, &sh).code == OS_OK);

  memset(&spy, 0, sizeof(spy));
  spy.base.on_event = d5_stream_on_event;
  TEST_CHECK(os_adc_stream_set_listener(sh, &spy.base,
                                        OS_ADC_STREAM_EV_ALL).code == OS_OK);

  /* Failed hw->ops->close cancels close, blocks reopen, preserves state */
  g_stream_hw.fail_next_close = true;
  res = os_adc_stream_close(sh, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
  TEST_CHECK(os_adc_stream_open(&k_wave, &sh2).code == OS_BUSY);

  /* Preserved stream_active, listener, and ring_buf still deliver data */
  fill_half(g_stream_hw.ring, false, 700u);
  os_adc_stream_backend_notify_half(g_stream_hw.dev, false);
  TEST_CHECK((spy.events & OS_ADC_STREAM_EV_DATA_READY) != 0u);
  TEST_CHECK(os_adc_stream_read(sh, out, MOCK_STREAM_HALF,
                                OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.samples_read == MOCK_STREAM_HALF && out[0] == 700u);

  /* Retry close succeeds; old handle invalid; reopen succeeds */
  TEST_CHECK(os_adc_stream_close(sh, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_adc_stream_close(sh, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_stream_open(&k_wave, &sh2).code == OS_OK);

  /* [C-Q1] adc_stream_reset_pass2(): close() failure retains hw->owner and
   * latches sticky quarantine rejecting re-registration.
   */
  g_stream_hw.fail_next_close = true;
  os_adc_stream_family_reset();
  TEST_CHECK(g_stream_hw.base.owner == &g_stream_devs[0]);
  TEST_CHECK(os_adc_stream_register_device(&g_devs[MOCK_ADC_COUNT],
                                           &g_stream_hw.base).code == OS_BUSY);
  return 0;
}

static int test_d1_adc_fail_closed_close(void)
{
  static const os_adc_alias k_se12 = { "se12", false };
  os_adc ah = OS_ADC_INVALID;
  os_adc ah2 = OS_ADC_INVALID;
  int32_t raw = 0;
  os_result res;

  TEST_CHECK(setup_mock_adc_platform() == 0);
  TEST_CHECK(os_adc_open(&k_se12, &ah).code == OS_OK);

  /* Failed hw->ops->close cancels close, blocks reopen, keeps session usable */
  g_adc_hw[0].fail_next_close = true;
  res = os_adc_close(ah, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_ADC);
  TEST_CHECK(g_adc_hw[0].is_open);
  TEST_CHECK(os_adc_open(&k_se12, &ah2).code == OS_BUSY);

  g_adc_hw[0].next_raw[0] = 2048;
  TEST_CHECK(os_adc_read_raw(ah, &raw, OS_DEADLINE_MS(100)).code == OS_OK &&
             raw == 2048);

  /* Subsequent retry close succeeds; stale handle rejected; reopen succeeds */
  TEST_CHECK(os_adc_close(ah, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!g_adc_hw[0].is_open);
  TEST_CHECK(os_adc_close(ah, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_adc_open(&k_se12, &ah2).code == OS_OK);

  /* [C-Q1] adc_reset_pass2(): close() failure retains hw->owner and latches
   * sticky quarantine rejecting re-registration.
   */
  g_adc_hw[0].fail_next_close = true;
  os_adc_family_reset();
  TEST_CHECK(g_adc_hw[0].base.owner == &g_adc_devs[0]);
  TEST_CHECK(os_adc_register_device(&g_devs[0], &g_adc_hw[0].base).code ==
             OS_BUSY);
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
  if (test_w3_adc_reset_during_open_never_aborts() != 0)
    {
      return 1;
    }
  if (test_w3_adc_reregister_cancel_errcount_and_context() != 0)
    {
      return 1;
    }
  if (test_w3_adc_read_uv_extreme_overflow() != 0)
    {
      return 1;
    }
  if (test_gb_adc_reset_during_closing_never_aborts() != 0)
    {
      return 1;
    }
  if (test_v3_adc_and_stream_regressions() != 0)
    {
      return 1;
    }
  if (test_d5_adc_stream_fail_closed_close() != 0)
    {
      return 1;
    }
  if (test_d1_adc_fail_closed_close() != 0)
    {
      return 1;
    }

  os_platform_reset();
  destroy_mock_adc_sems();
  printf("test_adc_family: ALL PASSED\n");
  return 0;
}
