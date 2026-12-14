#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <nuttx/config.h>
#include <drivers/typed/core/internal.h>
#include <host_fault_inject.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/display.h>
#include <nuttx/typed/backend/display_storage.h>
#include <nuttx/typed/backend/gpio.h>
#include <nuttx/typed/backend/gpio_storage.h>
#include <nuttx/typed/backend/pwm.h>
#include <nuttx/typed/backend/pwm_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/display.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>

#include <errno.h>
#include <stdatomic.h>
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

#define MASTER_LTDC 10u
#define CACHE_LINE  32u

/* Simulated memory arenas */
static _Alignas(64) uint8_t g_axi_ram[32768];
static _Alignas(64) uint8_t g_sdram_ram[131072];
static _Alignas(64) uint8_t g_dtcm_ram[4096];
static _Alignas(64) uint8_t g_flash_ro[16384];

/* Cache op telemetry */
static uint32_t g_clean_calls;
static size_t   g_clean_bytes;
static uintptr_t g_last_clean_addr;
static size_t   g_last_clean_len;
static uint32_t g_inv_calls;
static size_t   g_inv_bytes;
static uint32_t g_ci_calls;
static size_t   g_ci_bytes;

static void reset_cache_stats(void)
{
  g_clean_calls = 0u;
  g_clean_bytes = 0u;
  g_last_clean_addr = 0u;
  g_last_clean_len = 0u;
  g_inv_calls = 0u;
  g_inv_bytes = 0u;
  g_ci_calls = 0u;
  g_ci_bytes = 0u;
}

static void sim_clean(uintptr_t addr, size_t len)
{
  g_clean_calls++;
  g_clean_bytes += len;
  g_last_clean_addr = addr;
  g_last_clean_len = len;
}

static void sim_inv(uintptr_t addr, size_t len)
{
  (void)addr;
  g_inv_calls++;
  g_inv_bytes += len;
}

static void sim_ci(uintptr_t addr, size_t len)
{
  (void)addr;
  g_ci_calls++;
  g_ci_bytes += len;
}

static const os_cache_ops g_cache_ops =
{
  .clean = sim_clean,
  .invalidate = sim_inv,
  .clean_invalidate = sim_ci
};

static int setup_dma_topology(bool with_sdram)
{
  static os_memory_window wins[4];
  static os_dma_heap_desc heaps[2];
  os_memory_topology topo;

  os_dma_reset();
  memset(wins, 0, sizeof(wins));
  memset(heaps, 0, sizeof(heaps));
  memset(&topo, 0, sizeof(topo));

  wins[0].name = "AXI_SRAM";
  wins[0].cpu_base = (uintptr_t)g_axi_ram;
  wins[0].dma_base = (uintptr_t)g_axi_ram;
  wins[0].size = sizeof(g_axi_ram);
  wins[0].master_mask = UINT64_C(1) << MASTER_LTDC;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = CACHE_LINE;

  wins[1].name = "FMC_SDRAM2";
  wins[1].cpu_base = (uintptr_t)g_sdram_ram;
  wins[1].dma_base = (uintptr_t)g_sdram_ram + (uintptr_t)0x10000000u;
  wins[1].size = sizeof(g_sdram_ram);
  wins[1].master_mask = UINT64_C(1) << MASTER_LTDC;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[1].cache_line_bytes = CACHE_LINE;

  wins[2].name = "DTCM";
  wins[2].cpu_base = (uintptr_t)g_dtcm_ram;
  wins[2].dma_base = (uintptr_t)g_dtcm_ram;
  wins[2].size = sizeof(g_dtcm_ram);
  wins[2].master_mask = 0ULL; /* LTDC unreachable */
  wins[2].access = OS_MEMORY_ACCESS_RW;
  wins[2].cache_policy = OS_CACHE_POLICY_NONE;
  wins[2].cache_line_bytes = 0u;

  wins[3].name = "FLASH_RO";
  wins[3].cpu_base = (uintptr_t)g_flash_ro;
  wins[3].dma_base = (uintptr_t)g_flash_ro;
  wins[3].size = sizeof(g_flash_ro);
  wins[3].master_mask = UINT64_C(1) << MASTER_LTDC;
  wins[3].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
  wins[3].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[3].cache_line_bytes = CACHE_LINE;

  heaps[0].name = "axi_heap";
  heaps[0].cpu_base = (uintptr_t)g_axi_ram;
  heaps[0].dma_base = (uintptr_t)g_axi_ram;
  heaps[0].size = sizeof(g_axi_ram);
  heaps[0].master_mask = wins[0].master_mask;
  heaps[0].preference = (uint8_t)OS_DMA_HEAP_ONCHIP_FAST;

  heaps[1].name = "sdram_heap";
  heaps[1].cpu_base = (uintptr_t)g_sdram_ram;
  heaps[1].dma_base = wins[1].dma_base;
  heaps[1].size = sizeof(g_sdram_ram);
  heaps[1].master_mask = wins[1].master_mask;
  heaps[1].preference = (uint8_t)OS_DMA_HEAP_EXTERNAL_BULK;

  topo.windows = wins;
  topo.window_count = 4u;
  topo.cache_ops = &g_cache_ops;
  topo.heaps = heaps;
  topo.heap_count = with_sdram ? 2u : 1u;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Mock PWM Backlight & GPIO Reset/Backlight Backends
 * =========================================================================
 */

typedef struct mock_pwm_hw
{
  os_pwm_backend base;
  bool           is_open;
  bool           is_running;
  uint32_t       duty_ppm;
  uint32_t       open_calls;
  uint32_t       close_calls;
  uint32_t       start_calls;
  uint32_t       stop_calls;
} mock_pwm_hw;

static os_result mpwm_open(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  hw->open_calls++;
  hw->is_open = true;
  return OS_RESULT_OK;
}

static os_result mpwm_close(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  hw->close_calls++;
  hw->is_open = false;
  hw->is_running = false;
  return OS_RESULT_OK;
}

static os_result mpwm_start(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  hw->start_calls++;
  hw->is_running = true;
  return OS_RESULT_OK;
}

static os_result mpwm_stop(os_pwm_backend *b)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  hw->stop_calls++;
  hw->is_running = false;
  return OS_RESULT_OK;
}

static os_result mpwm_set_duty(os_pwm_backend *b, uint32_t duty_ppm)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  hw->duty_ppm = duty_ppm;
  return OS_RESULT_OK;
}

static os_result mpwm_set_pulse(os_pwm_backend *b, uint64_t pulse_ns)
{
  (void)b;
  (void)pulse_ns;
  return OS_RESULT_OK;
}

static os_result mpwm_get_info(os_pwm_backend *b, os_pwm_info *out)
{
  (void)b;
  memset(out, 0, sizeof(*out));
  out->timer_clk_hz = 100000000u;
  return OS_RESULT_OK;
}

static os_result mpwm_get_state(os_pwm_backend *b, os_pwm_state *out)
{
  mock_pwm_hw *hw = OS_CONTAINER_OF(b, mock_pwm_hw, base);
  memset(out, 0, sizeof(*out));
  out->actual_duty_ppm = hw->duty_ppm;
  out->running = hw->is_running;
  return OS_RESULT_OK;
}

static const os_pwm_backend_ops g_mock_pwm_ops =
{
  .open = mpwm_open,
  .close = mpwm_close,
  .start = mpwm_start,
  .stop = mpwm_stop,
  .set_duty_ppm = mpwm_set_duty,
  .set_pulse_ns = mpwm_set_pulse,
  .get_info = mpwm_get_info,
  .get_state = mpwm_get_state
};

typedef struct mock_gpio_hw
{
  os_gpio_backend base;
  bool            phys_high;
  uint32_t        write_calls;
  uint32_t        active_pulses;
} mock_gpio_hw;

static os_result mgpio_read(os_gpio_backend *b, bool *out_high)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  *out_high = hw->phys_high;
  return OS_RESULT_OK;
}

static os_result mgpio_write(os_gpio_backend *b, bool high)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  hw->write_calls++;
  hw->phys_high = high;
  if (!high)
    {
      hw->active_pulses++;
    }
  return OS_RESULT_OK;
}

static os_result mgpio_toggle(os_gpio_backend *b)
{
  mock_gpio_hw *hw = OS_CONTAINER_OF(b, mock_gpio_hw, base);
  hw->phys_high = !hw->phys_high;
  return OS_RESULT_OK;
}

static const os_gpio_backend_ops g_mock_gpio_ops =
{
  .read_phys = mgpio_read,
  .write_phys = mgpio_write,
  .toggle_phys = mgpio_toggle
};

/* =========================================================================
 * Mock Display Backend (supports both HW_SCANOUT multi-layer and command LCD)
 * =========================================================================
 */

#define MOCK_MAX_RECORDED_LAYERS 8u

typedef struct mock_recorded_layer
{
  bool                  enabled;
  uint8_t               layer_index;
  uintptr_t             dma_addr;
  os_rect               dst;
  os_pixel_format       format;
  uint16_t              surf_w;
  uint16_t              surf_h;
  os_display_blend_mode blend;
  uint8_t               opacity;
  bool                  color_key_enable;
  uint32_t              color_key_rgb888;
} mock_recorded_layer;

typedef struct mock_display_hw
{
  os_display_backend  base;
  uint32_t            open_calls;
  uint32_t            close_calls;
  uint32_t            start_calls;
  uint32_t            stop_calls;
  uint32_t            validate_calls;
  uint32_t            submit_calls;
  uint32_t            push_calls;
  bool                scanning;
  bool                had_initial_fb;
  uint32_t            last_start_count;
  mock_recorded_layer last_start_layers[MOCK_MAX_RECORDED_LAYERS];
  uint32_t            last_submit_count;
  mock_recorded_layer last_submit_layers[MOCK_MAX_RECORDED_LAYERS];
  uintptr_t           last_submitted_dma;
  uint32_t            last_dirty_count;
  bool                reject_subwindow_xrgb;
  bool                fail_next_submit;
  bool                fault_on_start;
  uint16_t            fail_submit_code;
  os_result           fail_stop_res;
  HANDLE              push_entered_ev;
  HANDLE              push_release_ev;
} mock_display_hw;

static void record_hw_layers(const os_display_layer_hw *layers,
                             uint32_t count,
                             mock_recorded_layer *dst_arr,
                             uint32_t *out_count,
                             uintptr_t *out_primary_dma)
{
  uint32_t i;
  uint32_t n = count < MOCK_MAX_RECORDED_LAYERS ? count : MOCK_MAX_RECORDED_LAYERS;

  memset(dst_arr, 0, sizeof(*dst_arr) * MOCK_MAX_RECORDED_LAYERS);
  *out_count = count;
  for (i = 0u; i < n; i++)
    {
      const os_display_layer_hw *l = &layers[i];
      mock_recorded_layer *r = &dst_arr[i];

      r->enabled = (l->surface != NULL);
      r->layer_index = l->layer_index;
      r->dma_addr = l->dma_addr;
      r->dst = l->dst;
      r->blend = l->blend;
      r->opacity = l->opacity;
      r->color_key_enable = l->color_key_enable;
      r->color_key_rgb888 = l->color_key_rgb888;
      if (l->surface != NULL)
        {
          r->format = l->surface->format;
          r->surf_w = l->surface->width;
          r->surf_h = l->surface->height;
        }
    }
  if (count > 0u)
    {
      *out_primary_dma = layers[0].dma_addr;
      for (i = 0u; i < count; i++)
        {
          if (layers[i].layer_index == 0u && layers[i].surface != NULL)
            {
              *out_primary_dma = layers[i].dma_addr;
              break;
            }
        }
    }
}

static os_result mdisp_open(os_display_backend *b)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  hw->open_calls++;
  return OS_RESULT_OK;
}

static void mdisp_close(os_display_backend *b)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  hw->close_calls++;
}

static os_result mdisp_start(os_display_backend *b,
                             const os_display_layer_hw *initial_layers,
                             uint32_t layer_count,
                             uint32_t default_bg_rgb888)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  (void)default_bg_rgb888;
  __atomic_fetch_add(&hw->start_calls, 1u, __ATOMIC_RELEASE);
  hw->scanning = true;
  hw->had_initial_fb = (initial_layers != NULL && layer_count > 0u);
  record_hw_layers(initial_layers, layer_count, hw->last_start_layers,
                   &hw->last_start_count, &hw->last_submitted_dma);
  if (hw->fault_on_start)
    {
      hw->fault_on_start = false;
      os_display_backend_on_error(b, false, true);
    }
  return OS_RESULT_OK;
}

static os_result mdisp_stop(os_display_backend *b, os_deadline deadline)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  (void)deadline;
  hw->stop_calls++;
  if (hw->fail_stop_res.code != OS_OK)
    {
      return hw->fail_stop_res;
    }
  hw->scanning = false;
  return OS_RESULT_OK;
}

static os_result mdisp_validate_layer(os_display_backend *b,
                                      const os_display_layer_hw *layer)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  hw->validate_calls++;
  if (hw->reject_subwindow_xrgb && layer != NULL && layer->layer_index >= 1u &&
      layer->surface != NULL &&
      layer->surface->format == OS_PIXEL_FMT_XRGB8888 &&
      (layer->dst.width < b->info.width || layer->dst.height < b->info.height))
    {
      return os_typed_res(OS_UNSUPPORTED, OS_DOMAIN_DISPLAY, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static os_result mdisp_submit_layers(os_display_backend *b,
                                     const os_display_layer_hw *layers,
                                     uint32_t layer_count)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  __atomic_fetch_add(&hw->submit_calls, 1u, __ATOMIC_RELEASE);
  if (hw->fail_next_submit)
    {
      uint16_t code = hw->fail_submit_code != 0u
                        ? hw->fail_submit_code
                        : (uint16_t)OS_UNAVAILABLE;
      hw->fail_next_submit = false;
      hw->fail_submit_code = 0u;
      return os_typed_res(code, OS_DOMAIN_DISPLAY, 0u, 0u);
    }
  record_hw_layers(layers, layer_count, hw->last_submit_layers,
                   &hw->last_submit_count, &hw->last_submitted_dma);
  return OS_RESULT_OK;
}

static os_result mdisp_push_frame(os_display_backend *b,
                                  const os_surface *fb,
                                  const os_rect *dirty_rects,
                                  uint32_t dirty_count,
                                  os_deadline deadline)
{
  mock_display_hw *hw = OS_CONTAINER_OF(b, mock_display_hw, base);
  (void)dirty_rects;
  (void)deadline;
  hw->push_calls++;
  hw->last_submitted_dma = os_surface_cpu_addr_uptr(fb);
  hw->last_dirty_count = dirty_count;
  if (hw->push_entered_ev != NULL)
    {
      SetEvent(hw->push_entered_ev);
    }
  if (hw->push_release_ev != NULL)
    {
      WaitForSingleObject(hw->push_release_ev, 2000u);
    }
  return OS_RESULT_OK;
}

static const os_display_backend_ops g_mock_disp_ops =
{
  .session_open = mdisp_open,
  .session_close = mdisp_close,
  .start_scanout = mdisp_start,
  .stop_scanout = mdisp_stop,
  .validate_layer = mdisp_validate_layer,
  .submit_layers = mdisp_submit_layers
};

static const os_display_backend_ops g_mock_push_ops =
{
  .session_open = mdisp_open,
  .session_close = mdisp_close,
  .start_scanout = mdisp_start,
  .stop_scanout = mdisp_stop,
  .push_frame = mdisp_push_frame
};

/* Listener helper */
typedef struct test_listener_ctx
{
  os_display_listener listener;
  uint32_t            vsync_ev;
  uint32_t            reload_ev;
  uint32_t            underrun_ev;
  uint32_t            error_ev;
} test_listener_ctx;

static void on_disp_event(os_display_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, listener);
  if ((events & OS_DISPLAY_EV_VSYNC) != 0u)
    {
      ctx->vsync_ev++;
    }
  if ((events & OS_DISPLAY_EV_RELOAD_DONE) != 0u)
    {
      ctx->reload_ev++;
    }
  if ((events & OS_DISPLAY_EV_UNDERRUN) != 0u)
    {
      ctx->underrun_ev++;
    }
  if ((events & OS_DISPLAY_EV_ERROR) != 0u)
    {
      ctx->error_ev++;
    }
}

/* Async thread helper to deliver delayed VSYNC / RRIF / abort */
typedef struct async_isr_args
{
  os_display_backend *backend;
  os_display          disp;
  DWORD               delay_ms;
  uint32_t            vsync_pulses;
  bool                fire_reload;
  bool                fire_abort;
  bool                fire_power_off;
} async_isr_args;

static DWORD WINAPI async_isr_thread(LPVOID param)
{
  async_isr_args *a = (async_isr_args *)param;
  uint32_t i;

  if (a->delay_ms > 0u)
    {
      Sleep(a->delay_ms);
    }
  for (i = 0u; i < a->vsync_pulses; i++)
    {
      os_display_backend_on_vsync(a->backend);
      Sleep(5u);
    }
  if (a->fire_reload)
    {
      os_display_backend_on_reload_done(a->backend);
    }
  if (a->fire_abort)
    {
      (void)os_display_abort(a->disp);
    }
  if (a->fire_power_off)
    {
      (void)os_display_set_power(a->disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(200));
    }
  return 0u;
}

/* =========================================================================
 * Test 1: All 8 Write-Domain Ownership Scenarios + Dirty-Rect Coalescing
 * =========================================================================
 */

static int test_write_domains_and_dirty_coalescing(void)
{
  os_display_dev disp_storage;
  os_display_family_config_t fcfg;
  os_device_desc disp_desc;
  mock_display_hw hw;
  os_display disp = OS_DISPLAY_INVALID;
  os_surface fb0;
  os_surface fb_wrap;
  os_surface fb_flash;
  os_surface fb_gfx_owned;
  os_surface_spec spec;
  uint8_t *px = NULL;
  os_rect rects[17];
  uint32_t i;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&hw, 0, sizeof(hw));

  fcfg.default_brightness_ppm = 800000u;
  fcfg.power_on_blank_frames = 0u;

  disp_desc.name = "lcd0";
  disp_desc.compatible = "test,ltdc";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.init_level = OS_INIT_LEVEL_BUS;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  hw.base.ops = &g_mock_disp_ops;
  hw.base.dma_master_id = MASTER_LTDC;
  hw.base.info.width = 128u;
  hw.base.info.height = 64u;
  hw.base.info.refresh_mhz = 60000u;
  hw.base.info.pixel_clock_hz = 51200000u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats =
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888);
  hw.base.info.caps =
      OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC | OS_DISPLAY_CAP_DIRTY_RECT;
  hw.base.info.fb_align_bytes = 64u;
  hw.base.info.max_layers = 2u;

  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);

  /* Scenario 1: fb_alloc(NULL) -> native spec, EXTERNAL_BULK sdram_heap, CLEAN domain, DEVICE_MANAGED */
  reset_cache_stats();
  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb0).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u); /* Reuses os_dma_alloc() single clean (no double-clean) */
  TEST_CHECK(fb0.width == 128u && fb0.height == 64u &&
             fb0.format == OS_PIXEL_FMT_RGB565);
  TEST_CHECK(fb0.stride_bytes == 256u && fb0.size_bytes == 256u * 64u);
  TEST_CHECK(fb0._addr.rw >= g_sdram_ram &&
             fb0._addr.rw < g_sdram_ram + sizeof(g_sdram_ram));
  TEST_CHECK(((uintptr_t)fb0._addr.rw % 64u) == 0u);
  TEST_CHECK((fb0.flags & OS_SURFACE_DEVICE_MANAGED) != 0u);
  TEST_CHECK(os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_CLEAN &&
             fb0._map_state == OS_SURFACE_MAP_STATE_NONE);

  /* Standalone os_surface_free() MUST reject OS_SURFACE_DEVICE_MANAGED with OS_BUSY */
  {
    os_result fres = os_surface_free(&fb0);
    TEST_CHECK(fres.code == OS_BUSY && fres.domain == OS_DOMAIN_CORE);
  }

  /* Power ON without preload (background only), then verify Scenario 1 CLEAN skip */
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.start_calls == 1u && !hw.had_initial_fb);

  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb0, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u); /* Already CLEAN! */
  TEST_CHECK(hw.last_submitted_dma ==
             (uintptr_t)fb0._addr.rw + (uintptr_t)0x10000000u);
  os_display_backend_on_reload_done(&hw.base);

  /* Non-DEVICE_MANAGED OWNED surface (e.g. os_gfx2d_surface_alloc()) MUST be rejected */
  spec.width = 128u;
  spec.height = 64u;
  spec.format = OS_PIXEL_FMT_RGB565;
  TEST_CHECK(os_surface_alloc_for_master(MASTER_LTDC, OS_DMA_ALLOC_LARGE, 64u,
                                         &spec, 0u, OS_DOMAIN_CORE,
                                         &fb_gfx_owned).code == OS_OK);
  TEST_CHECK(fb_gfx_owned.flags == OS_SURFACE_OWNED);
  TEST_CHECK(os_display_present(disp, &fb_gfx_owned, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_display_fb_free(disp, &fb_gfx_owned).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_surface_free(&fb_gfx_owned).code == OS_OK);

  /* Scenario 2: fb_wrap rejects DTCM / unaligned / RO Flash, accepts SDRAM (lazy CPU_DIRTY) */
  spec.width = 64u;
  spec.height = 32u;
  spec.format = OS_PIXEL_FMT_RGB565;
  TEST_CHECK(os_display_fb_wrap(disp, g_dtcm_ram, 128u * 32u, 128u, &spec,
                                &fb_wrap).code == OS_DMA_UNREACHABLE);
  TEST_CHECK(os_display_fb_wrap(disp, g_axi_ram + 32u, 128u * 32u, 128u, &spec,
                                &fb_wrap).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_display_fb_wrap(disp, g_axi_ram, 160u * 32u, 160u, &spec,
                                &fb_wrap).code == OS_ALIGNMENT_ERROR);

  /* Wrap full-size external buffer in AXI_SRAM: lazy CPU_DIRTY (0 clean at wrap, full clean on first present) */
  spec.width = 128u;
  spec.height = 64u;
  spec.format = OS_PIXEL_FMT_RGB565;
  reset_cache_stats();
  TEST_CHECK(os_display_fb_wrap(disp, g_axi_ram, 256u * 64u, 256u, &spec,
                                &fb_wrap).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&fb_wrap) == OS_SURFACE_DOMAIN_CPU_DIRTY &&
             fb_wrap._map_state == OS_SURFACE_MAP_STATE_NONE &&
             !fb_wrap._cpu_band_croppable);

  /* Even with a partial dirty rect, wrap_rw (croppable == false) MUST clean full frame! */
  rects[0] = (os_rect){ .x = 0u, .y = 0u, .width = 16u, .height = 2u };
  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb_wrap, rects, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u && g_clean_bytes == 256u * 64u);
  TEST_CHECK(os_surface_domain_get(&fb_wrap) == OS_SURFACE_DOMAIN_CLEAN);
  os_display_backend_on_reload_done(&hw.base);

  /* Second present while CLEAN executes 0 cache ops */
  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb_wrap, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u);
  os_display_backend_on_reload_done(&hw.base);

  /* os_display_fb_wrap() strictly enforces RW and rejects Flash RO; use os_surface_wrap_ro()! */
  TEST_CHECK(os_display_fb_wrap(disp, g_flash_ro, 256u * 64u, 256u, &spec,
                                &fb_flash).code == OS_PERMISSION_DENIED);
  reset_cache_stats();
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro, 256u * 64u, 256u, &spec,
                                &fb_flash).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&fb_flash) == OS_SURFACE_DOMAIN_CLEAN);
  TEST_CHECK(os_display_present(disp, &fb_flash, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u);
  os_display_backend_on_reload_done(&hw.base);

  /* Scenario 3: Scoped CPU render (map_cpu(WRITE_DISCARD) -> unmap_cpu -> present(dirty)) */
  reset_cache_stats();
  TEST_CHECK(os_surface_map_cpu(&fb0, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(px == fb0._addr.rw &&
             fb0._map_state == OS_SURFACE_MAP_STATE_RW &&
             os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_CPU_DIRTY &&
             fb0._cpu_band_croppable);
  {
    uint8_t *px_dup = NULL;
    TEST_CHECK(os_surface_map_cpu(&fb0, OS_SURFACE_MAP_READ_WRITE, &px_dup).code == OS_BUSY);
    TEST_CHECK(px_dup == NULL);
  }
  memset(px, 0x55, 256u * 4u);
  TEST_CHECK(os_surface_unmap_cpu(&fb0).code == OS_OK);
  TEST_CHECK(fb0._map_state == OS_SURFACE_MAP_STATE_NONE &&
             os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  TEST_CHECK(g_clean_calls == 0u && g_inv_calls == 0u); /* Deferred clean! */

  rects[0] = (os_rect){ .x = 10u, .y = 4u, .width = 20u, .height = 6u };
  TEST_CHECK(os_display_present(disp, &fb0, rects, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u);
  TEST_CHECK(g_last_clean_addr == (uintptr_t)fb0._addr.rw + 4u * 256u);
  TEST_CHECK(g_last_clean_len == 6u * 256u);
  TEST_CHECK(os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_CLEAN);
  os_display_backend_on_reload_done(&hw.base);

  /* Scenario 4: LVGL persistent map (stays mapped across repeated present(dirty)) */
  TEST_CHECK(os_surface_map_cpu(&fb0, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb0, rects, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u && g_last_clean_len == 6u * 256u);
  TEST_CHECK(fb0._map_state == OS_SURFACE_MAP_STATE_RW &&
             os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  os_display_backend_on_reload_done(&hw.base);

  /* Second LVGL flush while still mapped MUST clean again! */
  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb0, rects, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u && fb0._map_state == OS_SURFACE_MAP_STATE_RW);
  os_display_backend_on_reload_done(&hw.base);

  /* Scenario 6: CPU -> HW while _map_state == RW MUST return OS_BUSY! */
  TEST_CHECK(os_surface_prepare_hw_write(&fb0, 0u, fb0.height, OS_DOMAIN_CORE).code == OS_BUSY);
  /* Also cannot free while CPU mapped */
  TEST_CHECK(os_display_fb_free(disp, &fb_wrap).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb0).code == OS_BUSY);

  /* Scenario 7: CPU -> HW after unmap_cpu auto-runs CLEAN_INVALIDATE and marks HW_DIRTY */
  TEST_CHECK(os_surface_unmap_cpu(&fb0).code == OS_OK);
  reset_cache_stats();
  TEST_CHECK(os_surface_prepare_hw_write(&fb0, 0u, fb0.height, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_ci_calls == 1u && g_ci_bytes == fb0.size_bytes);
  TEST_CHECK(os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_HW_DIRTY);

  /* Scenario 8: Pure HW -> LTDC present() asserts ZERO CPU D-Cache Clean! */
  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb0, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u && g_inv_calls == 0u && g_ci_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_HW_DIRTY &&
             fb0._map_state == OS_SURFACE_MAP_STATE_NONE);
  os_display_backend_on_reload_done(&hw.base);

  /* Scenario 5: Mixed HW -> CPU: map_cpu(READ_WRITE) auto-runs INVALIDATE! */
  reset_cache_stats();
  TEST_CHECK(os_surface_map_cpu(&fb0, OS_SURFACE_MAP_READ_WRITE, &px).code == OS_OK);
  TEST_CHECK(g_inv_calls == 1u && g_inv_bytes == fb0.size_bytes);
  TEST_CHECK(os_surface_domain_get(&fb0) == OS_SURFACE_DOMAIN_CPU_DIRTY &&
             fb0._map_state == OS_SURFACE_MAP_STATE_RW);

  /* Dirty-rect coalescing above CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS:
   * - threshold rects -> threshold individual band cleans
   * - threshold + 1 rects -> coalesced into 1 single full-frame clean (NEVER rejected!)
   * - out-of-bounds rect -> OS_INVALID_ARGUMENT
   */
  {
    const uint32_t max_dirty = (uint32_t)CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS;

    for (i = 0u; i <= max_dirty; i++)
      {
        rects[i] = (os_rect){ .x = 0u, .y = (uint16_t)(i * 2u), .width = 16u, .height = 2u };
      }

    reset_cache_stats();
    TEST_CHECK(os_display_present(disp, &fb0, rects, max_dirty,
                                  OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(g_clean_calls == max_dirty && g_clean_bytes == max_dirty * 2u * 256u);
    os_display_backend_on_reload_done(&hw.base);

    reset_cache_stats();
    TEST_CHECK(os_display_present(disp, &fb0, rects, max_dirty + 1u,
                                  OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(g_clean_calls == 1u && g_clean_bytes == fb0.size_bytes);
    os_display_backend_on_reload_done(&hw.base);
  }

  rects[0] = (os_rect){ .x = 120u, .y = 0u, .width = 16u, .height = 4u };
  TEST_CHECK(os_display_present(disp, &fb0, rects, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_surface_unmap_cpu(&fb0).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb_flash).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.stop_calls == 1u);

  /* Re-open to free fb0 cleanly */
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb0).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  return 0;
}

/* =========================================================================
 * Test 2: 3-Slot Mailbox + fb_preloaded Guard (Reminder #2) + Format Latch +
 *         SYNC Timeout/Abort + PWM/GPIO Backlight Deferred Open/Close
 * =========================================================================
 */

static int test_mailbox_preloaded_backlight_and_lifecycle(void)
{
  os_pwm_dev pwm_storage;
  os_pwm_family_config_t pwm_fcfg;
  os_device_desc pwm_desc;
  mock_pwm_hw pwm_hw;

  os_gpio_dev rst_storage;
  os_gpio_family_config_t rst_fcfg;
  os_device_desc rst_desc;
  mock_gpio_hw rst_hw;

  os_gpio_dev bl_gpio_storage;
  os_gpio_family_config_t bl_gpio_fcfg;
  os_device_desc bl_gpio_desc;
  mock_gpio_hw bl_gpio_hw;

  os_display_dev disp_storage;
  os_display_family_config_t disp_fcfg;
  os_device_desc disp_desc;
  mock_display_hw disp_hw;

  os_display disp = OS_DISPLAY_INVALID;
  os_display_info info;
  os_display_state st;
  os_surface fb[4];
  os_surface fb_rgb888;
  os_surface_spec rgb888_spec = { 128u, 64u, OS_PIXEL_FMT_RGB888 };
  test_listener_ctx lctx;
  async_isr_args isr_args;
  HANDLE th;
  uint64_t vsync_seq = 0u;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_pwm_family_reset();
  os_gpio_family_reset();
  os_display_family_reset();

  /* Register PWM backlight (bl0) */
  memset(&pwm_storage, 0, sizeof(pwm_storage));
  memset(&pwm_fcfg, 0, sizeof(pwm_fcfg));
  memset(&pwm_desc, 0, sizeof(pwm_desc));
  memset(&pwm_hw, 0, sizeof(pwm_hw));
  pwm_fcfg.initial_period_ns = 50000u;
  pwm_fcfg.initial_duty_ppm = 0u;
  pwm_fcfg.polarity = OS_PWM_POLARITY_ACTIVE_HIGH;
  pwm_fcfg.idle_level = OS_PWM_IDLE_LOW;
  pwm_desc.name = "bl0";
  pwm_desc.family = OS_FAMILY_PWM;
  pwm_desc.state = OS_DEVICE_STATE_READY;
  pwm_desc.family_config = (uint8_t *)&pwm_fcfg;
  pwm_desc.runtime = (uint8_t *)&pwm_storage;
  pwm_hw.base.ops = &g_mock_pwm_ops;
  TEST_CHECK(os_pwm_register_device(&pwm_desc, &pwm_hw.base).code == OS_OK);

  /* Register GPIO reset pin (lcd_rst) */
  memset(&rst_storage, 0, sizeof(rst_storage));
  memset(&rst_fcfg, 0, sizeof(rst_fcfg));
  memset(&rst_desc, 0, sizeof(rst_desc));
  memset(&rst_hw, 0, sizeof(rst_hw));
  rst_fcfg.caps = OS_GPIO_CAP_OUTPUT;
  rst_fcfg.initial_direction = OS_GPIO_DIR_OUTPUT;
  rst_fcfg.active_low = true;
  rst_desc.name = "lcd_rst";
  rst_desc.family = OS_FAMILY_GPIO;
  rst_desc.state = OS_DEVICE_STATE_READY;
  rst_desc.family_config = (uint8_t *)&rst_fcfg;
  rst_desc.runtime = (uint8_t *)&rst_storage;
  rst_hw.base.ops = &g_mock_gpio_ops;
  TEST_CHECK(os_gpio_register_device(&rst_desc, &rst_hw.base).code == OS_OK);

  /* Register Display with PWM backlight + Reset GPIO */
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&disp_fcfg, 0, sizeof(disp_fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&disp_hw, 0, sizeof(disp_hw));

  disp_fcfg.reset_gpio_dev = &rst_desc;
  disp_fcfg.backlight_dev = &pwm_desc;
  disp_fcfg.default_brightness_ppm = 750000u;
  disp_fcfg.default_bg_rgb888 = 0x000000u;
  disp_fcfg.reset_pulse_ms = 1u;
  disp_fcfg.reset_settle_ms = 1u;
  disp_fcfg.power_on_blank_frames = 2u;

  disp_desc.name = "lcd0";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&disp_fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  disp_hw.base.ops = &g_mock_disp_ops;
  disp_hw.base.dma_master_id = MASTER_LTDC;
  disp_hw.base.info.width = 128u;
  disp_hw.base.info.height = 64u;
  disp_hw.base.info.refresh_mhz = 60200u;
  disp_hw.base.info.pixel_clock_hz = 51428571u;
  disp_hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  disp_hw.base.info.supported_formats =
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888);
  disp_hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  disp_hw.base.info.fb_align_bytes = 64u;
  disp_hw.base.info.max_layers = 2u;

  TEST_CHECK(os_display_register_device(&disp_desc, &disp_hw.base).code == OS_OK);

  /* Deferred open check: PWM backlight MUST NOT be open after register_device()! */
  TEST_CHECK(pwm_hw.open_calls == 0u && !pwm_hw.is_open);

  /* Open display -> PWM backlight & reset GPIO are opened, backlight starts OFF! */
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(pwm_hw.open_calls == 1u && pwm_hw.is_open && !pwm_hw.is_running);
  {
    os_display disp_dup = OS_DISPLAY_INVALID;
    TEST_CHECK(os_display_open_device(&disp_desc, &disp_dup).code == OS_BUSY); /* Exclusive */
    TEST_CHECK(disp_dup.v == 0u);
  }

  TEST_CHECK(os_display_get_info(disp, &info).code == OS_OK);
  TEST_CHECK((info.caps & OS_DISPLAY_CAP_BACKLIGHT) != 0u &&
             (info.caps & OS_DISPLAY_CAP_BL_DIMMING) != 0u);

  /* Allocate 4 framebuffers */
  for (uint32_t i = 0u; i < 4u; i++)
    {
      TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb[i]).code == OS_OK);
    }

  /* Reviewer Reminder #2: fb_preloaded guard while powered OFF! */
  TEST_CHECK(os_display_present(disp, &fb[0], NULL, 0u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(disp, &fb[0]));
  TEST_CHECK(os_display_fb_free(disp, &fb[0]).code == OS_BUSY);
  TEST_CHECK(!os_display_fb_in_use(disp, &fb[1]));

  /* Power ON with 2 blank frames: spawn async VSync ticker */
  memset(&isr_args, 0, sizeof(isr_args));
  isr_args.backend = &disp_hw.base;
  isr_args.delay_ms = 10u;
  isr_args.vsync_pulses = 16u;
  th = CreateThread(NULL, 0u, async_isr_thread, &isr_args, 0u, NULL);
  TEST_CHECK(th != NULL);

  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(500)).code == OS_OK);
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);

  TEST_CHECK(disp_hw.start_calls == 1u && disp_hw.had_initial_fb);
  TEST_CHECK(disp_hw.last_submitted_dma ==
             (uintptr_t)fb[0]._addr.rw + (uintptr_t)0x10000000u);
  TEST_CHECK(rst_hw.active_pulses >= 1u);
  TEST_CHECK(pwm_hw.is_running && pwm_hw.duty_ppm == 750000u);
  TEST_CHECK(os_display_fb_in_use(disp, &fb[0])); /* Promoted to fb_front */

  /* Brightness adjustment while ON */
  TEST_CHECK(os_display_set_brightness(disp, 500000u).code == OS_OK);
  TEST_CHECK(pwm_hw.duty_ppm == 500000u);
  TEST_CHECK(os_display_set_brightness(disp, OS_DISPLAY_BRIGHTNESS_MAX_PPM + 1u).code == OS_INVALID_ARGUMENT);

  /* Format latch enforcement while ON -> OS_CONFIG_CONFLICT */
  TEST_CHECK(os_display_fb_alloc(disp, &rgb888_spec, &fb_rgb888).code == OS_OK);
  TEST_CHECK(os_display_present(disp, &fb_rgb888, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_CONFIG_CONFLICT);
  TEST_CHECK(os_display_fb_free(disp, &fb_rgb888).code == OS_OK);

  /* Register intrusive listener */
  memset(&lctx, 0, sizeof(lctx));
  lctx.listener.on_event = on_disp_event;
  TEST_CHECK(os_display_set_listener(disp, &lctx.listener, OS_DISPLAY_EV_ALL).code == OS_OK);

  /* 3-slot software mailbox test (ASYNC):
   * - fb[0] = fb_front
   * - present(fb[1]) -> arms hardware (submit_calls == 1), fb_pending = fb[1]
   * - present(fb[2]) -> queues software slot fb_queued = fb[2] (submit_calls STILL 1!)
   * - present(fb[3]) -> overwrites fb_queued = fb[3] (present_drops == 1, submit_calls STILL 1!)
   */
  TEST_CHECK(disp_hw.submit_calls == 0u);
  TEST_CHECK(os_display_present(disp, &fb[1], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(disp_hw.submit_calls == 1u &&
             disp_hw.last_submitted_dma ==
               (uintptr_t)fb[1]._addr.rw + (uintptr_t)0x10000000u);

  TEST_CHECK(os_display_present(disp, &fb[2], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(disp_hw.submit_calls == 1u); /* NEVER overwrote hardware CFBAR! */

  TEST_CHECK(os_display_present(disp, &fb[3], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(disp_hw.submit_calls == 1u);

  /* Verify exact in-use & free protection across all 3 slots! */
  TEST_CHECK(os_display_fb_in_use(disp, &fb[0]));  /* fb_front */
  TEST_CHECK(os_display_fb_in_use(disp, &fb[1]));  /* fb_pending */
  TEST_CHECK(!os_display_fb_in_use(disp, &fb[2])); /* dropped from fb_queued! */
  TEST_CHECK(os_display_fb_in_use(disp, &fb[3]));  /* fb_queued */
  TEST_CHECK(os_display_fb_free(disp, &fb[0]).code == OS_BUSY);
  TEST_CHECK(os_display_fb_free(disp, &fb[1]).code == OS_BUSY);
  TEST_CHECK(os_display_fb_free(disp, &fb[3]).code == OS_BUSY);

  TEST_CHECK(os_display_get_state(disp, &st).code == OS_OK);
  TEST_CHECK(st.flip_pending && st.present_drops == 1u);

  /* SYNC present while ASYNC pending/queued MUST return OS_BUSY */
  TEST_CHECK(os_display_present(disp, &fb[2], NULL, 0u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_BUSY);

  /* First RRIF: fb[1] -> fb_front, fb[3] auto-promoted -> fb_pending (submit_calls == 2), fb[0] freed! */
  os_display_backend_on_reload_done(&disp_hw.base);
  TEST_CHECK(disp_hw.submit_calls == 2u &&
             disp_hw.last_submitted_dma ==
               (uintptr_t)fb[3]._addr.rw + (uintptr_t)0x10000000u);
  TEST_CHECK(!os_display_fb_in_use(disp, &fb[0]));
  TEST_CHECK(os_display_fb_in_use(disp, &fb[1]));
  TEST_CHECK(os_display_fb_in_use(disp, &fb[3]));
  TEST_CHECK(lctx.reload_ev == 1u);

  /* Second RRIF: fb[3] -> fb_front, flip_pending == false, fb[1] freed! */
  os_display_backend_on_reload_done(&disp_hw.base);
  TEST_CHECK(!os_display_fb_in_use(disp, &fb[1]));
  TEST_CHECK(os_display_fb_in_use(disp, &fb[3]));
  TEST_CHECK(os_display_get_state(disp, &st).code == OS_OK);
  TEST_CHECK(!st.flip_pending && st.frame_count == 2u);

  /* SYNC timeout + late RRIF safety + abort() */
  TEST_CHECK(os_display_present(disp, &fb[1], NULL, 0u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);
  TEST_CHECK(os_display_fb_in_use(disp, &fb[1])); /* Still pending in HW! */
  TEST_CHECK(os_display_fb_free(disp, &fb[1]).code == OS_BUSY);
  os_display_backend_on_reload_done(&disp_hw.base); /* Late RRIF retires fb[1] -> fb_front */
  TEST_CHECK(!os_display_fb_in_use(disp, &fb[3]));

  /* SYNC wait_vsync + abort() */
  memset(&isr_args, 0, sizeof(isr_args));
  isr_args.backend = &disp_hw.base;
  isr_args.disp = disp;
  isr_args.delay_ms = 15u;
  isr_args.fire_abort = true;
  th = CreateThread(NULL, 0u, async_isr_thread, &isr_args, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(os_display_wait_vsync(disp, &vsync_seq, OS_DEADLINE_MS(500)).code == OS_CANCELLED);
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);

  /* Subsequent wait_vsync after abort works cleanly! */
  memset(&isr_args, 0, sizeof(isr_args));
  isr_args.backend = &disp_hw.base;
  isr_args.delay_ms = 10u;
  isr_args.vsync_pulses = 1u;
  th = CreateThread(NULL, 0u, async_isr_thread, &isr_args, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(os_display_wait_vsync(disp, &vsync_seq, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(vsync_seq > 0u);
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);

  /* STANDBY extinguishes backlight; FAULT + close(deadline) safely stops scanout & closes PWM/GPIO */
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_STANDBY, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!pwm_hw.is_running);

  os_display_backend_on_error(&disp_hw.base, true, false);
  os_display_backend_on_error(&disp_hw.base, false, true);
  TEST_CHECK(os_display_get_state(disp, &st).code == OS_OK);
  TEST_CHECK(st.underrun_count == 1u && st.tx_error_count == 1u);
  TEST_CHECK(lctx.underrun_ev == 1u && lctx.error_ev == 1u);

  /* Close from FAULT state MUST stop scanout and close PWM + reset GPIO! */
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(disp_hw.stop_calls == 1u);
  TEST_CHECK(pwm_hw.close_calls == 1u && !pwm_hw.is_open);

  /* Re-open to verify clean release & free all 4 buffers */
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(pwm_hw.open_calls == 2u && pwm_hw.is_open);
  for (uint32_t i = 0u; i < 4u; i++)
    {
      TEST_CHECK(os_display_fb_free(disp, &fb[i]).code == OS_OK);
    }
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  /* GPIO Backlight + Non-HW_SCANOUT SPI LCD (OS_DMA_MASTER_CPU) test! */
  memset(&bl_gpio_storage, 0, sizeof(bl_gpio_storage));
  memset(&bl_gpio_fcfg, 0, sizeof(bl_gpio_fcfg));
  memset(&bl_gpio_desc, 0, sizeof(bl_gpio_desc));
  memset(&bl_gpio_hw, 0, sizeof(bl_gpio_hw));
  bl_gpio_fcfg.caps = OS_GPIO_CAP_OUTPUT;
  bl_gpio_fcfg.initial_direction = OS_GPIO_DIR_OUTPUT;
  bl_gpio_fcfg.active_low = false;
  bl_gpio_desc.name = "bl_gpio";
  bl_gpio_desc.family = OS_FAMILY_GPIO;
  bl_gpio_desc.state = OS_DEVICE_STATE_READY;
  bl_gpio_desc.family_config = (uint8_t *)&bl_gpio_fcfg;
  bl_gpio_desc.runtime = (uint8_t *)&bl_gpio_storage;
  bl_gpio_hw.base.ops = &g_mock_gpio_ops;
  TEST_CHECK(os_gpio_register_device(&bl_gpio_desc, &bl_gpio_hw.base).code == OS_OK);

  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&disp_fcfg, 0, sizeof(disp_fcfg));
  memset(&disp_hw, 0, sizeof(disp_hw));
  disp_fcfg.backlight_dev = &bl_gpio_desc;
  disp_fcfg.default_brightness_ppm = 1000000u;
  disp_fcfg.power_on_blank_frames = 0u;

  disp_hw.base.ops = &g_mock_push_ops;
  disp_hw.base.dma_master_id = OS_DMA_MASTER_CPU; /* SPI LCD! */
  disp_hw.base.info.width = 64u;
  disp_hw.base.info.height = 32u;
  disp_hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  disp_hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  disp_hw.base.info.caps = OS_DISPLAY_CAP_DIRTY_RECT; /* No HW_SCANOUT, no VSYNC */
  disp_hw.base.info.fb_align_bytes = 32u;
  disp_hw.base.info.max_layers = 1u;

  TEST_CHECK(os_display_register_device(&disp_desc, &disp_hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_get_info(disp, &info).code == OS_OK);
  TEST_CHECK((info.caps & OS_DISPLAY_CAP_BACKLIGHT) != 0u &&
             (info.caps & OS_DISPLAY_CAP_BL_DIMMING) == 0u);
  TEST_CHECK(!bl_gpio_hw.phys_high);

  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb[0]).code == OS_OK);
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(bl_gpio_hw.phys_high); /* GPIO backlight ON! */

  {
    os_rect r = { 0u, 0u, 32u, 16u };
    TEST_CHECK(os_display_present(disp, &fb[0], &r, 1u,
                                  OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(disp_hw.push_calls == 1u && disp_hw.last_dirty_count == 1u);
  }
  TEST_CHECK(os_display_wait_vsync(disp, &vsync_seq, OS_DEADLINE_MS(10)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_display_set_brightness(disp, 0u).code == OS_OK);
  TEST_CHECK(!bl_gpio_hw.phys_high);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb[0]).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  os_display_family_reset();
  os_pwm_family_reset();
  os_gpio_family_reset();
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Test 3: P1-1 & P1-3 Regressions:
 *  (a) fb_wrap with non-cacheline-multiple size_bytes (frame_bytes + 3) +
 *      partial dirty_rects + prepare_hw_write + map_cpu(READ_WRITE)
 *  (b) set_power(OFF) wakes all blocked wait_vsync / present(SYNC) waiters
 *      and blocks subsequent submit_fb calls cleanly
 * =========================================================================
 */

typedef struct waiter_thread_args
{
  os_display  disp;
  os_surface *fb;
  bool        do_present_sync;
  os_result   res;
} waiter_thread_args;

static DWORD WINAPI waiter_thread_entry(LPVOID param)
{
  waiter_thread_args *a = (waiter_thread_args *)param;

  if (a->do_present_sync)
    {
      a->res = os_display_present(a->disp, a->fb, NULL, 0u,
                                  OS_DISPLAY_PRESENT_SYNC,
                                  OS_DEADLINE_MS(1000));
    }
  else
    {
      uint64_t seq = 0u;
      a->res = os_display_wait_vsync(a->disp, &seq, OS_DEADLINE_MS(1000));
    }
  return 0u;
}

static int test_wrap_nonmultiple_size_and_poweroff_wakeup(void)
{
  os_display_dev disp_storage;
  os_display_family_config_t fcfg;
  os_device_desc disp_desc;
  mock_display_hw hw;
  os_display disp = OS_DISPLAY_INVALID;
  os_surface fb_wrap;
  os_surface fb_sync;
  os_surface_spec spec = { 128u, 64u, OS_PIXEL_FMT_RGB565 };
  uint32_t frame_bytes = 256u * 64u;
  uint8_t *px = NULL;
  os_rect dirty = { .x = 0u, .y = 8u, .width = 64u, .height = 4u };
  waiter_thread_args w_vsync1;
  waiter_thread_args w_vsync2;
  waiter_thread_args w_present;
  HANDLE th_v1;
  HANDLE th_v2;
  HANDLE th_p;
  uint32_t submits_before_off;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&hw, 0, sizeof(hw));

  fcfg.default_brightness_ppm = 800000u;
  fcfg.power_on_blank_frames = 0u;

  disp_desc.name = "lcd0";
  disp_desc.compatible = "test,ltdc";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.init_level = OS_INIT_LEVEL_BUS;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  hw.base.ops = &g_mock_disp_ops;
  hw.base.dma_master_id = MASTER_LTDC;
  hw.base.info.width = 128u;
  hw.base.info.height = 64u;
  hw.base.info.refresh_mhz = 60000u;
  hw.base.info.pixel_clock_hz = 51200000u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.caps =
      OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC | OS_DISPLAY_CAP_DIRTY_RECT;
  hw.base.info.fb_align_bytes = 64u;
  hw.base.info.max_layers = 2u;

  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* (a) P1-3: Wrap external buffer with non-cacheline-multiple size_bytes (frame_bytes + 3) */
  reset_cache_stats();
  TEST_CHECK(os_display_fb_wrap(disp, g_axi_ram, frame_bytes + 3u, 256u, &spec,
                                &fb_wrap).code == OS_OK);
  /* Lazy CPU_DIRTY at wrap time; first present cleans exact frame_bytes (16384), NOT frame_bytes + 3! */
  TEST_CHECK(g_clean_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&fb_wrap) == OS_SURFACE_DOMAIN_CPU_DIRTY &&
             fb_wrap._map_state == OS_SURFACE_MAP_STATE_NONE &&
             !fb_wrap._cpu_band_croppable);

  TEST_CHECK(os_display_present(disp, &fb_wrap, &dirty, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u && g_clean_bytes == frame_bytes);
  TEST_CHECK(os_surface_domain_get(&fb_wrap) == OS_SURFACE_DOMAIN_CLEAN);
  os_display_backend_on_reload_done(&hw.base);

  /* From CLEAN: CPU whole-surface map + present(partial dirty rect) cleans only dirty band */
  TEST_CHECK(os_surface_map_cpu(&fb_wrap, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  memset(px + (size_t)dirty.y * 256u, 0xAA, (size_t)dirty.height * 256u);
  TEST_CHECK(os_surface_unmap_cpu(&fb_wrap).code == OS_OK);

  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb_wrap, &dirty, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u && g_clean_bytes == 4u * 256u);
  TEST_CHECK(os_surface_domain_get(&fb_wrap) == OS_SURFACE_DOMAIN_CLEAN);
  os_display_backend_on_reload_done(&hw.base);

  /* CPU dirty -> prepare_hw_write must CLEAN_INVALIDATE exact frame_bytes (not +3!) */
  TEST_CHECK(os_surface_map_cpu(&fb_wrap, OS_SURFACE_MAP_READ_WRITE, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&fb_wrap).code == OS_OK);
  reset_cache_stats();
  TEST_CHECK(os_surface_prepare_hw_write(&fb_wrap, 0u, fb_wrap.height, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_ci_calls == 1u && g_ci_bytes == frame_bytes);
  TEST_CHECK(os_surface_domain_get(&fb_wrap) == OS_SURFACE_DOMAIN_HW_DIRTY);

  /* HW dirty -> map_cpu(READ_WRITE) must INVALIDATE exact frame_bytes (never OS_ALIGNMENT_ERROR!) */
  reset_cache_stats();
  TEST_CHECK(os_surface_map_cpu(&fb_wrap, OS_SURFACE_MAP_READ_WRITE, &px).code == OS_OK);
  TEST_CHECK(g_inv_calls == 1u && g_inv_bytes == frame_bytes);
  TEST_CHECK(os_surface_unmap_cpu(&fb_wrap).code == OS_OK);

  /* (b) P1-1 & P2-1: set_power(OFF) wakes ALL blocked wait_vsync & present(SYNC) waiters
   * and prevents any further submit_fb() calls!
   */
  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb_sync).code == OS_OK);

  memset(&w_vsync1, 0, sizeof(w_vsync1));
  memset(&w_vsync2, 0, sizeof(w_vsync2));
  memset(&w_present, 0, sizeof(w_present));
  w_vsync1.disp = disp;
  w_vsync2.disp = disp;
  w_present.disp = disp;
  w_present.fb = &fb_sync;
  w_present.do_present_sync = true;

  th_v1 = CreateThread(NULL, 0u, waiter_thread_entry, &w_vsync1, 0u, NULL);
  th_v2 = CreateThread(NULL, 0u, waiter_thread_entry, &w_vsync2, 0u, NULL);
  th_p  = CreateThread(NULL, 0u, waiter_thread_entry, &w_present, 0u, NULL);
  TEST_CHECK(th_v1 != NULL && th_v2 != NULL && th_p != NULL);

  Sleep(25u); /* Let all 3 threads enter their blocked waits */
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(200)).code == OS_OK);

  WaitForSingleObject(th_v1, INFINITE);
  WaitForSingleObject(th_v2, INFINITE);
  WaitForSingleObject(th_p, INFINITE);
  CloseHandle(th_v1);
  CloseHandle(th_v2);
  CloseHandle(th_p);

  TEST_CHECK(w_vsync1.res.code == OS_CANCELLED);
  TEST_CHECK(w_vsync2.res.code == OS_CANCELLED);
  TEST_CHECK(w_present.res.code == OS_CANCELLED);

  /* Subsequent present() while powered OFF preloads only and MUST NOT call submit_fb() */
  submits_before_off = hw.submit_calls;
  TEST_CHECK(os_display_present(disp, &fb_sync, NULL, 0u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.submit_calls == submits_before_off);
  /* Clear preloaded slot by setting OFF again before freeing */
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb_sync).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb_wrap).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Test 4: R1A Regressions:
 *  (a) Registration op-contract validation (HW_SCANOUT vs !HW_SCANOUT)
 *  (b) !hw_scanout HW_DIRTY auto-invalidate before push_frame, ASYNC ->
 *      OS_UNSUPPORTED, and zero-TOCTOU rejection after set_power(OFF) / rollback
 *  (c) set_power(ON) blank-frame timeout rollback waking concurrent
 *      wait_vsync & present(SYNC) waiters (P0-2)
 *  (d) Unified validate_fb_geometry enforcing display_surface_align()
 *  (e) P2 shared primitives: os_pixel_format_bpp, os_typed_deadline_expired,
 *      os_device_irq_attach + os_device_irq_detach
 * =========================================================================
 */

typedef struct power_on_thread_args
{
  os_display disp;
  uint32_t   timeout_ms;
  os_result  res;
} power_on_thread_args;

static DWORD WINAPI power_on_thread_entry(LPVOID param)
{
  power_on_thread_args *a = (power_on_thread_args *)param;
  a->res = os_display_set_power(a->disp, OS_DISPLAY_POWER_ON,
                                OS_DEADLINE_MS(a->timeout_ms));
  return 0u;
}

typedef struct mock_irq_cfg
{
  uint32_t irqn;
} mock_irq_cfg;

static uint32_t g_mock_irq_attach_calls;
static uint32_t g_mock_irq_detach_calls;
static uint32_t g_mock_irq_disable_calls;
static os_irq_listener *g_mock_irq_last_listener;

static os_result mock_irq_en(const mock_irq_cfg *cfg)
{
  (void)cfg;
  return OS_RESULT_OK;
}

static os_result mock_irq_dis(const mock_irq_cfg *cfg)
{
  (void)cfg;
  g_mock_irq_disable_calls++;
  return OS_RESULT_OK;
}

static os_result mock_irq_att(const mock_irq_cfg *cfg, os_irq_listener *l)
{
  (void)cfg;
  g_mock_irq_last_listener = l;
  if (l == NULL)
    {
      g_mock_irq_detach_calls++;
    }
  else
    {
      g_mock_irq_attach_calls++;
    }
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER(g_r1a_mock_irq, mock_irq_cfg,
                mock_irq_en, mock_irq_dis, mock_irq_att);

static void dummy_on_irq(os_irq_listener *self)
{
  (void)self;
}

static int test_r1a_regressions_and_shared_primitives(void)
{
  os_display_dev disp_storage;
  os_display_family_config_t fcfg;
  os_device_desc disp_desc;
  mock_display_hw hw;
  os_display disp = OS_DISPLAY_INVALID;
  os_surface fb;
  os_rect r = { 0u, 0u, 32u, 16u };
  power_on_thread_args pon;
  waiter_thread_args w_vsync;
  waiter_thread_args w_present;
  HANDLE th_pon;
  HANDLE th_v;
  HANDLE th_p;

  /* (e1) os_pixel_format_bpp & os_typed_deadline_expired */
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_RGB565) == 2u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_RGB888) == 3u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_XRGB8888) == 4u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_ARGB8888) == 4u);
  TEST_CHECK(os_pixel_format_bpp((os_pixel_format)99u) == 0u);
  TEST_CHECK(os_typed_deadline_expired(OS_DEADLINE_IMMEDIATE));
  TEST_CHECK(!os_typed_deadline_expired(OS_DEADLINE_INFINITE));
  TEST_CHECK(!os_typed_deadline_expired(os_typed_deadline_after_ms(500u)));

  /* (e2) os_device_irq_attach + os_device_irq_detach */
  {
    mock_irq_cfg icfg = { .irqn = 42u };
    os_resource ires =
    {
      .kind = OS_RESOURCE_IRQ,
      .provider = &g_r1a_mock_irq.base,
      .config = (const uint8_t *)&icfg,
      .config_size = sizeof(icfg)
    };
    os_device_desc idev;
    os_irq_listener ilist = { .on_irq = dummy_on_irq };

    memset(&idev, 0, sizeof(idev));
    idev.resources = &ires;
    idev.resource_count = 1u;

    g_mock_irq_attach_calls = 0u;
    g_mock_irq_detach_calls = 0u;
    g_mock_irq_disable_calls = 0u;
    g_mock_irq_last_listener = NULL;

    TEST_CHECK(os_device_irq_attach(&idev, 0u, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_device_irq_attach(&idev, 0u, &ilist).code == OS_OK);
    TEST_CHECK(g_mock_irq_attach_calls == 1u && g_mock_irq_last_listener == &ilist);
    TEST_CHECK(os_device_irq_detach(&idev, 1u).code == OS_NOT_FOUND);
    TEST_CHECK(os_device_irq_detach(&idev, 0u).code == OS_OK);
    TEST_CHECK(g_mock_irq_disable_calls == 1u &&
               g_mock_irq_detach_calls == 1u &&
               g_mock_irq_last_listener == NULL);
  }

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&hw, 0, sizeof(hw));

  fcfg.default_brightness_ppm = 800000u;
  fcfg.power_on_blank_frames = 0u;

  disp_desc.name = "spi_lcd0";
  disp_desc.compatible = "test,spilcd";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.init_level = OS_INIT_LEVEL_BUS;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  /* (a) Registration rejects mismatched ops (HW_SCANOUT with push_ops, !HW_SCANOUT with scanout_ops) */
  hw.base.dma_master_id = OS_DMA_MASTER_CPU;
  hw.base.info.width = 64u;
  hw.base.info.height = 32u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.fb_align_bytes = 1u;
  hw.base.info.max_layers = 1u;

  hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT;
  hw.base.ops = &g_mock_push_ops;
  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_INVALID_ARGUMENT);

  hw.base.info.caps = OS_DISPLAY_CAP_DIRTY_RECT;
  hw.base.ops = &g_mock_disp_ops;
  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_INVALID_ARGUMENT);

  /* (b) !hw_scanout: HW_DIRTY auto-invalidate before push_frame + ASYNC -> OS_UNSUPPORTED */
  hw.base.ops = &g_mock_push_ops;
  hw.base.info.caps = OS_DISPLAY_CAP_DIRTY_RECT | OS_DISPLAY_CAP_VSYNC;
  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb).code == OS_OK);
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* ASYNC on !hw_scanout MUST return OS_UNSUPPORTED (never silently block!) */
  TEST_CHECK(os_display_present(disp, &fb, &r, 1u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  TEST_CHECK(hw.push_calls == 0u);

  /* HW_DIRTY on !hw_scanout MUST invalidate D-Cache BEFORE push_frame() */
  TEST_CHECK(os_surface_prepare_hw_write(&fb, 0u, fb.height, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_domain_get(&fb) == OS_SURFACE_DOMAIN_HW_DIRTY);

  reset_cache_stats();
  TEST_CHECK(os_display_present(disp, &fb, &r, 1u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_inv_calls == 1u && g_inv_bytes == (size_t)fb.stride_bytes * (size_t)fb.height);
  TEST_CHECK(os_surface_domain_get(&fb) == OS_SURFACE_DOMAIN_CLEAN);
  TEST_CHECK(hw.push_calls == 1u);

  /* (d) Unified validate_fb_geometry enforces display_surface_align (32B cache line even when fb_align_bytes==1) */
  {
    os_surface bad_fb = fb;
    bad_fb._addr.rw = g_axi_ram + 16u; /* Misaligned vs 32B cache line! */
    TEST_CHECK(os_display_present(disp, &bad_fb, NULL, 0u,
                                  OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_ALIGNMENT_ERROR);
  }

  /* (b2) !hw_scanout rejecting push_frame after set_power(OFF) / rollback (zero TOCTOU!)
   * First: direct set_power(OFF) -> subsequent present() preloads without calling push_frame.
   * Second: deterministic TOCTOU test where present() enters while power==ON, waits on
   * op_mutex held by set_power(ON) waiting for blank frames, set_power(ON) times out and
   * rolls back power->OFF, then present() acquires op_mutex, re-checks power==OFF, and
   * returns OS_CANCELLED WITHOUT calling push_frame()!
   */
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_write(&fb, 0u, fb.height, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_domain_get(&fb) == OS_SURFACE_DOMAIN_HW_DIRTY);
  TEST_CHECK(os_display_present(disp, &fb, &r, 1u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.push_calls == 1u); /* Did NOT call push_frame while OFF */

  /* !hw_scanout with start_scanout != NULL MUST also invalidate preloaded HW_DIRTY initial_fb */
  reset_cache_stats();
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_inv_calls == 1u && g_inv_bytes == (size_t)fb.stride_bytes * (size_t)fb.height);
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Re-register !hw_scanout with power_on_blank_frames=1 to trigger deterministic op_mutex TOCTOU */
  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&hw, 0, sizeof(hw));
  fcfg.power_on_blank_frames = 1u;
  hw.base.ops = &g_mock_push_ops;
  hw.base.dma_master_id = OS_DMA_MASTER_CPU;
  hw.base.info.width = 64u;
  hw.base.info.height = 32u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.caps = OS_DISPLAY_CAP_DIRTY_RECT | OS_DISPLAY_CAP_VSYNC;
  hw.base.info.fb_align_bytes = 32u;
  hw.base.info.max_layers = 1u;
  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb).code == OS_OK);

  memset(&pon, 0, sizeof(pon));
  pon.disp = disp;
  pon.timeout_ms = 60u;
  th_pon = CreateThread(NULL, 0u, power_on_thread_entry, &pon, 0u, NULL);
  TEST_CHECK(th_pon != NULL);

  /* Wait until start_scanout has been entered while power remains OFF until blank-frame wait succeeds */
  for (uint32_t tries = 0u;
       tries < 50u && __atomic_load_n(&hw.start_calls, __ATOMIC_ACQUIRE) == 0u;
       tries++)
    {
      Sleep(2u);
    }
  Sleep(4u);
  {
    os_typed_dev_sync *sync =
      (os_typed_dev_sync *)(uintptr_t)disp_storage.sync_storage;
    irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
    os_display_power_state pwr = disp_storage.power;
    spin_unlock_irqrestore(&sync->session.lock, flags);
    TEST_CHECK(__atomic_load_n(&hw.start_calls, __ATOMIC_ACQUIRE) == 1u &&
               pwr == OS_DISPLAY_POWER_OFF);
  }

  memset(&w_present, 0, sizeof(w_present));
  w_present.disp = disp;
  w_present.fb = &fb;
  w_present.do_present_sync = true;
  th_p = CreateThread(NULL, 0u, waiter_thread_entry, &w_present, 0u, NULL);
  TEST_CHECK(th_p != NULL);

  TEST_CHECK(WaitForSingleObject(th_pon, 500u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_p, 500u) == WAIT_OBJECT_0);
  CloseHandle(th_pon);
  CloseHandle(th_p);

  TEST_CHECK(pon.res.code == OS_TIMEOUT);
  TEST_CHECK(w_present.res.code == OS_CANCELLED);
  TEST_CHECK(hw.push_calls == 0u); /* Rejected AFTER op_mutex re-check! */

  TEST_CHECK(os_display_fb_free(disp, &fb).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  /* (c) P0-2: HW_SCANOUT set_power(ON) blank-frame timeout rollback MUST wake
   * concurrent wait_vsync & present(SYNC) waiters immediately with OS_CANCELLED!
   */
  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&hw, 0, sizeof(hw));
  fcfg.power_on_blank_frames = 2u;
  hw.base.ops = &g_mock_disp_ops;
  hw.base.dma_master_id = MASTER_LTDC;
  hw.base.info.width = 64u;
  hw.base.info.height = 32u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  hw.base.info.fb_align_bytes = 64u;
  hw.base.info.max_layers = 1u;

  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb).code == OS_OK);

  memset(&pon, 0, sizeof(pon));
  pon.disp = disp;
  pon.timeout_ms = 60u;
  th_pon = CreateThread(NULL, 0u, power_on_thread_entry, &pon, 0u, NULL);
  TEST_CHECK(th_pon != NULL);

  for (uint32_t tries = 0u;
       tries < 50u && __atomic_load_n(&hw.start_calls, __ATOMIC_ACQUIRE) == 0u;
       tries++)
    {
      Sleep(2u);
    }
  Sleep(4u);
  {
    os_typed_dev_sync *sync =
      (os_typed_dev_sync *)(uintptr_t)disp_storage.sync_storage;
    irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
    os_display_power_state pwr = disp_storage.power;
    spin_unlock_irqrestore(&sync->session.lock, flags);
    TEST_CHECK(__atomic_load_n(&hw.start_calls, __ATOMIC_ACQUIRE) == 1u &&
               pwr == OS_DISPLAY_POWER_OFF);
  }

  memset(&w_vsync, 0, sizeof(w_vsync));
  memset(&w_present, 0, sizeof(w_present));
  w_vsync.disp = disp;
  w_present.disp = disp;
  w_present.fb = &fb;
  w_present.do_present_sync = true;

  th_v = CreateThread(NULL, 0u, waiter_thread_entry, &w_vsync, 0u, NULL);
  th_p = CreateThread(NULL, 0u, waiter_thread_entry, &w_present, 0u, NULL);
  TEST_CHECK(th_v != NULL && th_p != NULL);

  /* Both waiters have 1000ms deadlines, so waking within 400ms proves rollback woke them! */
  TEST_CHECK(WaitForSingleObject(th_pon, 400u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_v, 400u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_p, 400u) == WAIT_OBJECT_0);
  CloseHandle(th_pon);
  CloseHandle(th_v);
  CloseHandle(th_p);

  TEST_CHECK(pon.res.code == OS_TIMEOUT && hw.stop_calls == 1u);
  TEST_CHECK(w_vsync.res.code == OS_CANCELLED);
  TEST_CHECK(w_present.res.code == OS_CANCELLED);

  TEST_CHECK(os_display_fb_free(disp, &fb).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

typedef struct blocking_disp_listener
{
  os_display_listener base;
  HANDLE              entered_ev;
  HANDLE              release_ev;
  volatile LONG       entered_count;
  volatile LONG       completed_count;
  volatile uint32_t   last_events;
} blocking_disp_listener;

static void on_blocking_disp_event(os_display_listener *self, uint32_t events)
{
  blocking_disp_listener *l = OS_CONTAINER_OF(self, blocking_disp_listener, base);
  l->last_events = events;
  InterlockedIncrement(&l->entered_count);
  if (l->entered_ev != NULL)
    {
      SetEvent(l->entered_ev);
    }
  if (l->release_ev != NULL)
    {
      (void)WaitForSingleObject(l->release_ev, 2000u);
    }
  InterlockedIncrement(&l->completed_count);
}

typedef struct vsync_fire_args
{
  os_display_backend *backend;
} vsync_fire_args;

static DWORD WINAPI vsync_fire_thread_entry(LPVOID arg)
{
  vsync_fire_args *a = (vsync_fire_args *)arg;
  os_display_backend_on_vsync(a->backend);
  return 0u;
}

typedef struct set_listener_thread_args
{
  os_display           disp;
  os_display_listener *listener;
  uint32_t             mask;
  HANDLE               done_ev;
  os_result            res;
} set_listener_thread_args;

static DWORD WINAPI set_listener_thread_entry(LPVOID arg)
{
  set_listener_thread_args *a = (set_listener_thread_args *)arg;
  a->res = os_display_set_listener(a->disp, a->listener, a->mask);
  SetEvent(a->done_ev);
  return 0u;
}

static int test_listener_drain_and_close_timeout_preserves_listener(void)
{
  os_display_dev disp_storage;
  os_display_family_config_t fcfg;
  os_device_desc disp_desc;
  mock_display_hw hw;
  os_display disp = OS_DISPLAY_INVALID;
  blocking_disp_listener listener_a;
  blocking_disp_listener listener_b;
  vsync_fire_args vargs;
  set_listener_thread_args sl_args;
  HANDLE th_vsync;
  HANDLE th_set;

  TEST_CHECK(setup_dma_topology(false) == 0);
  os_display_family_reset();
  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&hw, 0, sizeof(hw));

  disp_desc.name = "ltdc_listener_test";
  disp_desc.compatible = "test,ltdc";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.init_level = OS_INIT_LEVEL_BUS;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  hw.base.ops = &g_mock_disp_ops;
  hw.base.dma_master_id = MASTER_LTDC;
  hw.base.info.width = 64u;
  hw.base.info.height = 32u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  hw.base.info.fb_align_bytes = 64u;
  hw.base.info.max_layers = 1u;

  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);

  memset(&listener_a, 0, sizeof(listener_a));
  listener_a.base.on_event = on_blocking_disp_event;
  listener_a.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  listener_a.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);

  memset(&listener_b, 0, sizeof(listener_b));
  listener_b.base.on_event = on_blocking_disp_event;
  listener_b.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  listener_b.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);

  TEST_CHECK(listener_a.entered_ev != NULL && listener_a.release_ev != NULL);
  TEST_CHECK(listener_b.entered_ev != NULL && listener_b.release_ev != NULL);

  /* 1. Clear (A -> NULL): os_display_set_listener MUST block until in-flight A finishes */
  TEST_CHECK(os_display_set_listener(disp, &listener_a.base, OS_DISPLAY_EV_VSYNC).code == OS_OK);

  vargs.backend = &hw.base;
  th_vsync = CreateThread(NULL, 0u, vsync_fire_thread_entry, &vargs, 0u, NULL);
  TEST_CHECK(th_vsync != NULL);
  TEST_CHECK(WaitForSingleObject(listener_a.entered_ev, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(listener_a.entered_count == 1 && listener_a.completed_count == 0);

  memset(&sl_args, 0, sizeof(sl_args));
  sl_args.disp = disp;
  sl_args.listener = NULL;
  sl_args.mask = 0u;
  sl_args.done_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(sl_args.done_ev != NULL);

  th_set = CreateThread(NULL, 0u, set_listener_thread_entry, &sl_args, 0u, NULL);
  TEST_CHECK(th_set != NULL);
  /* Must remain blocked while listener_a is in-flight */
  TEST_CHECK(WaitForSingleObject(sl_args.done_ev, 30u) == WAIT_TIMEOUT);
  TEST_CHECK(listener_a.completed_count == 0);

  /* Release listener_a -> both callback and set_listener(NULL) complete cleanly */
  SetEvent(listener_a.release_ev);
  TEST_CHECK(WaitForSingleObject(th_vsync, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_set, 1000u) == WAIT_OBJECT_0);
  CloseHandle(th_vsync);
  CloseHandle(th_set);
  TEST_CHECK(sl_args.res.code == OS_OK);
  TEST_CHECK(listener_a.completed_count == 1);

  /* Subsequent VSYNC MUST NOT invoke cleared listener A */
  os_display_backend_on_vsync(&hw.base);
  TEST_CHECK(listener_a.entered_count == 1 && listener_a.completed_count == 1);

  /* 2. Replace (A -> B): os_display_set_listener MUST drain in-flight A before returning */
  ResetEvent(listener_a.entered_ev);
  ResetEvent(listener_a.release_ev);
  ResetEvent(sl_args.done_ev);
  TEST_CHECK(os_display_set_listener(disp, &listener_a.base, OS_DISPLAY_EV_VSYNC).code == OS_OK);

  th_vsync = CreateThread(NULL, 0u, vsync_fire_thread_entry, &vargs, 0u, NULL);
  TEST_CHECK(th_vsync != NULL);
  TEST_CHECK(WaitForSingleObject(listener_a.entered_ev, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(listener_a.entered_count == 2 && listener_a.completed_count == 1);

  sl_args.listener = &listener_b.base;
  sl_args.mask = OS_DISPLAY_EV_VSYNC;
  th_set = CreateThread(NULL, 0u, set_listener_thread_entry, &sl_args, 0u, NULL);
  TEST_CHECK(th_set != NULL);
  /* Replace MUST block draining in-flight A */
  TEST_CHECK(WaitForSingleObject(sl_args.done_ev, 30u) == WAIT_TIMEOUT);
  TEST_CHECK(listener_a.completed_count == 1);

  SetEvent(listener_a.release_ev);
  TEST_CHECK(WaitForSingleObject(th_vsync, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_set, 1000u) == WAIT_OBJECT_0);
  CloseHandle(th_vsync);
  CloseHandle(th_set);
  CloseHandle(sl_args.done_ev);
  TEST_CHECK(sl_args.res.code == OS_OK);
  TEST_CHECK(listener_a.completed_count == 2);

  /* Verify listener B is now installed (and A is NOT called) */
  SetEvent(listener_b.release_ev);
  os_display_backend_on_vsync(&hw.base);
  TEST_CHECK(listener_a.entered_count == 2);
  TEST_CHECK(listener_b.entered_count == 1 && listener_b.completed_count == 1);
  TEST_CHECK(listener_b.last_events == OS_DISPLAY_EV_VSYNC);

  /* 3. os_display_close() timeout MUST roll back and preserve active listener B intact */
  ResetEvent(listener_b.entered_ev);
  ResetEvent(listener_b.release_ev);

  th_vsync = CreateThread(NULL, 0u, vsync_fire_thread_entry, &vargs, 0u, NULL);
  TEST_CHECK(th_vsync != NULL);
  TEST_CHECK(WaitForSingleObject(listener_b.entered_ev, 1000u) == WAIT_OBJECT_0);
  TEST_CHECK(listener_b.entered_count == 2 && listener_b.completed_count == 1);

  /* Close times out while listener B callback is running */
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(25)).code == OS_TIMEOUT);

  /* Release the in-flight callback B */
  SetEvent(listener_b.release_ev);
  TEST_CHECK(WaitForSingleObject(th_vsync, 1000u) == WAIT_OBJECT_0);
  CloseHandle(th_vsync);
  TEST_CHECK(listener_b.completed_count == 2);

  /* Listener B MUST still be active and receive the next VSYNC event! */
  os_display_backend_on_vsync(&hw.base);
  TEST_CHECK(listener_b.entered_count == 3 && listener_b.completed_count == 3);

  /* Now a real close succeeds cleanly and detaches listener B */
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(200)).code == OS_OK);
  os_display_backend_on_vsync(&hw.base);
  TEST_CHECK(listener_b.entered_count == 3 && listener_b.completed_count == 3);

  CloseHandle(listener_a.entered_ev);
  CloseHandle(listener_a.release_ev);
  CloseHandle(listener_b.entered_ev);
  CloseHandle(listener_b.release_ev);

  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* Test 6: Physical-alias slot matching (A2-R2-P3-4) */
static int test_physical_alias_slot_matching(void)
{
  static _Alignas(64) uint8_t alias_a[4096];
  static _Alignas(64) uint8_t alias_b[4096];
  static os_memory_window wins[2];
  os_memory_topology topo;
  os_display_dev disp_storage;
  os_display_family_config_t fcfg;
  os_device_desc disp_desc;
  mock_display_hw hw;
  os_display disp = OS_DISPLAY_INVALID;
  os_surface fb_a;
  os_surface fb_b;
  os_surface_spec spec = { 32u, 32u, OS_PIXEL_FMT_RGB565 };
  const uintptr_t shared_dma = (uintptr_t)0xC0000000u;

  os_dma_reset();
  os_display_family_reset();
  memset(wins, 0, sizeof(wins));
  memset(&topo, 0, sizeof(topo));
  wins[0].name = "ALIAS_A";
  wins[0].cpu_base = (uintptr_t)alias_a;
  wins[0].dma_base = shared_dma;
  wins[0].size = sizeof(alias_a);
  wins[0].master_mask = UINT64_C(1) << MASTER_LTDC;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = CACHE_LINE;

  wins[1].name = "ALIAS_B";
  wins[1].cpu_base = (uintptr_t)alias_b;
  wins[1].dma_base = shared_dma;
  wins[1].size = sizeof(alias_b);
  wins[1].master_mask = UINT64_C(1) << MASTER_LTDC;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[1].cache_line_bytes = CACHE_LINE;

  topo.windows = wins;
  topo.window_count = 2u;
  topo.cache_ops = &g_cache_ops;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&hw, 0, sizeof(hw));

  disp_desc.name = "lcd_alias";
  disp_desc.compatible = "test,ltdc";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.init_level = OS_INIT_LEVEL_BUS;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  hw.base.ops = &g_mock_disp_ops;
  hw.base.dma_master_id = MASTER_LTDC;
  hw.base.info.width = 64u;
  hw.base.info.height = 64u;
  hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  hw.base.info.fb_align_bytes = 64u;
  hw.base.info.max_layers = 1u;

  TEST_CHECK(os_display_register_device(&disp_desc, &hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_wrap(disp, alias_a, 64u * 32u, 64u, &spec, &fb_a).code == OS_OK);
  TEST_CHECK(os_display_fb_wrap(disp, alias_b, 64u * 32u, 64u, &spec, &fb_b).code == OS_OK);

  /* Present fb_a while OFF (preloads {fb_a, shared_dma}); alias fb_b must report in-use & BUSY! */
  TEST_CHECK(os_display_present(disp, &fb_a, NULL, 0u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(disp, &fb_a));
  TEST_CHECK(os_display_fb_in_use(disp, &fb_b));
  TEST_CHECK(os_display_fb_free(disp, &fb_b).code == OS_BUSY);

  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!os_display_fb_in_use(disp, &fb_b));
  TEST_CHECK(os_display_fb_free(disp, &fb_a).code == OS_OK);
  TEST_CHECK(os_display_fb_free(disp, &fb_b).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);

  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Multi-Layer Overlay Test Helper & 12 New Overlay Unit Tests (OVL-WP1)
 * =========================================================================
 */

typedef struct ovl_test_env
{
  os_display_dev             storage;
  os_display_family_config_t fcfg;
  os_device_desc             desc;
  mock_display_hw            hw;
  os_display                 disp;
} ovl_test_env;

static int ovl_env_init(ovl_test_env *env,
                        uint8_t max_layers,
                        bool with_color_key,
                        uint8_t blank_frames)
{
  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();
  memset(env, 0, sizeof(*env));
  env->disp = OS_DISPLAY_INVALID;

  env->fcfg.default_brightness_ppm = 800000u;
  env->fcfg.default_bg_rgb888 = 0x00102030u;
  env->fcfg.power_on_blank_frames = blank_frames;

  env->desc.name = "lcd_ovl";
  env->desc.compatible = "test,display";
  env->desc.family = OS_FAMILY_DISPLAY;
  env->desc.init_level = OS_INIT_LEVEL_BUS;
  env->desc.state = OS_DEVICE_STATE_READY;
  env->desc.family_config = (uint8_t *)&env->fcfg;
  env->desc.runtime = (uint8_t *)&env->storage;

  env->hw.base.ops = &g_mock_disp_ops;
  env->hw.base.dma_master_id = MASTER_LTDC;
  env->hw.base.info.width = 128u;
  env->hw.base.info.height = 64u;
  env->hw.base.info.refresh_mhz = 60000u;
  env->hw.base.info.pixel_clock_hz = 51200000u;
  env->hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  env->hw.base.info.supported_formats =
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB8888) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB1555) |
      OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB4444);
  env->hw.base.info.caps =
      OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC |
      OS_DISPLAY_CAP_DIRTY_RECT | OS_DISPLAY_CAP_OVERLAY |
      (with_color_key ? (uint32_t)OS_DISPLAY_CAP_COLOR_KEY : 0u);
  env->hw.base.info.fb_align_bytes = 64u;
  env->hw.base.info.max_layers = max_layers;

  TEST_CHECK(os_display_register_device(&env->desc, &env->hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&env->desc, &env->disp).code == OS_OK);
  return 0;
}

/* OVL Test 1: Single-layer rejection & ABI layer count bounds (0 / 33 / !hw_scanout) */
static int test_overlay_single_layer_and_abi_bounds(void)
{
  ovl_test_env env;
  os_display_info info;
  os_surface fb0;
  os_display_layer_cfg cfg;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();
  memset(&env, 0, sizeof(env));

  env.fcfg.default_brightness_ppm = 800000u;
  env.desc.name = "lcd_bounds";
  env.desc.family = OS_FAMILY_DISPLAY;
  env.desc.state = OS_DEVICE_STATE_READY;
  env.desc.family_config = (uint8_t *)&env.fcfg;
  env.desc.runtime = (uint8_t *)&env.storage;

  env.hw.base.ops = &g_mock_disp_ops;
  env.hw.base.dma_master_id = MASTER_LTDC;
  env.hw.base.info.width = 64u;
  env.hw.base.info.height = 32u;
  env.hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  env.hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  env.hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC |
                          OS_DISPLAY_CAP_OVERLAY | OS_DISPLAY_CAP_COLOR_KEY;
  env.hw.base.info.fb_align_bytes = 64u;

  /* max_layers == 0 -> OS_CONFIG_CONFLICT */
  env.hw.base.info.max_layers = 0u;
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_CONFIG_CONFLICT);

  /* max_layers == OS_DISPLAY_MAX_LAYERS_ABI + 1 (33) -> OS_CONFIG_CONFLICT */
  env.hw.base.info.max_layers = (uint8_t)(OS_DISPLAY_MAX_LAYERS_ABI + 1u);
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_CONFIG_CONFLICT);

  /* Non-HW_SCANOUT with max_layers > 1 -> OS_CONFIG_CONFLICT */
  env.hw.base.ops = &g_mock_push_ops;
  env.hw.base.info.caps = OS_DISPLAY_CAP_DIRTY_RECT;
  env.hw.base.info.max_layers = 2u;
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_CONFIG_CONFLICT);

  /* Single-layer HW_SCANOUT (max_layers == 1): framework strips OVERLAY & COLOR_KEY */
  env.hw.base.ops = &g_mock_disp_ops;
  env.hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC |
                          OS_DISPLAY_CAP_OVERLAY | OS_DISPLAY_CAP_COLOR_KEY;
  env.hw.base.info.max_layers = 1u;
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&env.desc, &env.disp).code == OS_OK);
  TEST_CHECK(os_display_get_info(env.disp, &info).code == OS_OK);
  TEST_CHECK(info.max_layers == 1u);
  TEST_CHECK((info.caps & (OS_DISPLAY_CAP_OVERLAY | OS_DISPLAY_CAP_COLOR_KEY)) == 0u);

  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &fb0).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 1u;
  cfg.surface = &fb0;
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);

  TEST_CHECK(os_display_fb_free(env.disp, &fb0).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 2: Default zero-overhead start (L0 only -> active_layers_mask == 0x1, L1 untouched) */
static int test_overlay_default_zero_overhead_start(void)
{
  ovl_test_env env;
  os_display_info info;
  os_display_state st;
  os_surface fb0;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_get_info(env.disp, &info).code == OS_OK);
  TEST_CHECK(info.max_layers == 2u &&
             (info.caps & OS_DISPLAY_CAP_OVERLAY) != 0u &&
             (info.caps & OS_DISPLAY_CAP_COLOR_KEY) != 0u);

  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &fb0).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0u);

  TEST_CHECK(os_display_present(env.disp, &fb0, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.submit_calls == 1u && env.hw.last_submit_count == 1u &&
             env.hw.last_submit_layers[0].layer_index == 0u &&
             env.hw.last_submit_layers[0].enabled);
  os_display_backend_on_reload_done(&env.hw.base);

  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x1u && !st.flip_pending && st.frame_count == 1u);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &fb0).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 3: Atomic dual-layer SYNC commit + dual row-band clean (CPU_DIRTY + HW_DIRTY 0-clean) */
static int test_overlay_atomic_dual_layer_sync_commit(void)
{
  ovl_test_env env;
  os_display_state st;
  os_surface bg;
  os_surface ov;
  os_surface_spec ov_spec = { 64u, 32u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg batch[2];
  uint8_t *px = NULL;
  async_isr_args isr_args;
  HANDLE th;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Mark both bg and ov CPU-dirty via map/unmap */
  TEST_CHECK(os_surface_map_cpu(&bg, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&bg).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu(&ov, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&ov).code == OS_OK);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg;
  batch[1].layer_index = 1u;
  batch[1].surface = &ov;
  batch[1].dst = (os_rect){ .x = 16u, .y = 8u, .width = 0u, .height = 0u }; /* Auto-resolved 64x32 */
  batch[1].blend = OS_DISPLAY_BLEND_PIXEL_ALPHA;

  memset(&isr_args, 0, sizeof(isr_args));
  isr_args.backend = &env.hw.base;
  isr_args.delay_ms = 15u;
  isr_args.fire_reload = true;
  th = CreateThread(NULL, 0u, async_isr_thread, &isr_args, 0u, NULL);
  TEST_CHECK(th != NULL);

  reset_cache_stats();
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(500)).code == OS_OK);
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);

  TEST_CHECK(env.hw.submit_calls == 1u && env.hw.last_submit_count == 2u);
  TEST_CHECK(env.hw.last_submit_layers[0].layer_index == 0u &&
             env.hw.last_submit_layers[0].dst.width == 128u &&
             env.hw.last_submit_layers[0].dst.height == 64u);
  TEST_CHECK(env.hw.last_submit_layers[1].layer_index == 1u &&
             env.hw.last_submit_layers[1].dst.x == 16u &&
             env.hw.last_submit_layers[1].dst.y == 8u &&
             env.hw.last_submit_layers[1].dst.width == 64u &&
             env.hw.last_submit_layers[1].dst.height == 32u);
  TEST_CHECK(g_clean_calls == 2u && g_clean_bytes == (size_t)bg.size_bytes + (size_t)ov.size_bytes);
  TEST_CHECK(os_surface_domain_get(&bg) == OS_SURFACE_DOMAIN_CLEAN);
  TEST_CHECK(os_surface_domain_get(&ov) == OS_SURFACE_DOMAIN_CLEAN);

  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x3u && st.frame_count == 1u && !st.flip_pending);

  /* HW_DIRTY overlay surface (e.g. rendered by GFX2D) executes 0-byte CPU Clean! */
  TEST_CHECK(os_surface_prepare_hw_write(&ov, 0u, ov.height, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_domain_get(&ov) == OS_SURFACE_DOMAIN_HW_DIRTY);
  reset_cache_stats();
  TEST_CHECK(os_display_commit(env.disp, &batch[1], 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 0u && g_inv_calls == 0u && g_ci_calls == 0u);
  os_display_backend_on_reload_done(&env.hw.base);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 4: L1-only dynamic updates (move / resize / format switch ARGB8888->ARGB4444->RGB565 / opacity / ckey) */
static int test_overlay_l1_only_dynamic_updates(void)
{
  ovl_test_env env;
  os_display_state st;
  os_surface bg;
  os_surface ov_8888;
  os_surface ov_4444;
  os_surface ov_565;
  os_surface_spec sp_8888 = { 64u, 32u, OS_PIXEL_FMT_ARGB8888 };
  os_surface_spec sp_4444 = { 48u, 24u, OS_PIXEL_FMT_ARGB4444 };
  os_surface_spec sp_565  = { 32u, 16u, OS_PIXEL_FMT_RGB565 };
  os_display_layer_cfg cfg;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &sp_8888, &ov_8888).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &sp_4444, &ov_4444).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &sp_565,  &ov_565).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Latch L0 */
  TEST_CHECK(os_display_present(env.disp, &bg, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Step 1: L1 ARGB8888 + PIXEL_X_CONST_ALPHA */
  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 1u;
  cfg.surface = &ov_8888;
  cfg.dst = (os_rect){ .x = 8u, .y = 4u, .width = 64u, .height = 32u };
  cfg.blend = OS_DISPLAY_BLEND_PIXEL_X_CONST_ALPHA;
  cfg.opacity = 180u;
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.last_submit_count == 1u &&
             env.hw.last_submit_layers[0].layer_index == 1u &&
             env.hw.last_submit_layers[0].format == OS_PIXEL_FMT_ARGB8888 &&
             env.hw.last_submit_layers[0].opacity == 180u);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Step 2: Switch L1 to ARGB4444 with different size/pos (L0 stays untouched!) */
  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 1u;
  cfg.surface = &ov_4444;
  cfg.dst = (os_rect){ .x = 40u, .y = 20u, .width = 0u, .height = 0u };
  cfg.blend = OS_DISPLAY_BLEND_PIXEL_ALPHA;
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.last_submit_layers[0].format == OS_PIXEL_FMT_ARGB4444 &&
             env.hw.last_submit_layers[0].dst.x == 40u &&
             env.hw.last_submit_layers[0].dst.width == 48u);
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &ov_8888));

  /* Step 3: Switch L1 to RGB565 + color key + CONST_ALPHA */
  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 1u;
  cfg.surface = &ov_565;
  cfg.dst = (os_rect){ .x = 96u, .y = 48u, .width = 32u, .height = 16u };
  cfg.blend = OS_DISPLAY_BLEND_CONST_ALPHA;
  cfg.opacity = 128u;
  cfg.color_key_enable = true;
  cfg.color_key_rgb888 = 0x00FF00FFu;
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.last_submit_layers[0].format == OS_PIXEL_FMT_RGB565 &&
             env.hw.last_submit_layers[0].color_key_enable &&
             env.hw.last_submit_layers[0].color_key_rgb888 == 0x00FF00FFu);
  os_display_backend_on_reload_done(&env.hw.base);

  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x3u);
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg));
  TEST_CHECK(os_display_fb_in_use(env.disp, &ov_565));
  TEST_CHECK(!os_display_fb_in_use(env.disp, &ov_4444));

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov_8888).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov_4444).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov_565).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 5: Safe L1 disable with OS_DISPLAY_SLOT_DISABLE & fb_in_use UAF guard */
static int test_overlay_disable_and_fb_in_use_uaf_guard(void)
{
  ovl_test_env env;
  os_display_state st;
  os_surface bg;
  os_surface ov;
  os_surface_spec ov_spec = { 64u, 32u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg batch[2];
  os_display_layer_cfg off_cfg;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg;
  batch[1].layer_index = 1u;
  batch[1].surface = &ov;
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Submit ASYNC disable for L1 */
  memset(&off_cfg, 0, sizeof(off_cfg));
  off_cfg.layer_index = 1u;
  off_cfg.surface = NULL;
  TEST_CHECK(os_display_commit(env.disp, &off_cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.last_submit_count == 1u &&
             env.hw.last_submit_layers[0].layer_index == 1u &&
             !env.hw.last_submit_layers[0].enabled);

  /* BEFORE reload completion: L1 is STILL scanning! fb_in_use==true, mask==0x3, fb_free==OS_BUSY */
  TEST_CHECK(os_display_fb_in_use(env.disp, &ov));
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_BUSY);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x3u && st.flip_pending);

  /* AFTER reload completion: L1 front cleared! fb_in_use==false, mask==0x1, fb_free==OS_OK */
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &ov));
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg));
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x1u && !st.flip_pending);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 6: ASYNC cross-layer mailbox merge & drop counting */
static int test_overlay_async_cross_layer_merge_and_drop(void)
{
  ovl_test_env env;
  os_display_state st;
  os_surface bg[3];
  os_surface ov[3];
  os_surface_spec ov_spec = { 32u, 16u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg cfg;
  uint32_t i;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  for (i = 0u; i < 3u; i++)
    {
      TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg[i]).code == OS_OK);
      TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov[i]).code == OS_OK);
    }
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Initial active L0=bg[0] */
  TEST_CHECK(os_display_present(env.disp, &bg[0], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Arm pending with L0=bg[1] (submit_calls == 2) */
  TEST_CHECK(os_display_present(env.disp, &bg[1], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.submit_calls == 2u);

  /* While pending_active == true: queue L0=bg[2], then queue L1=ov[0], then overwrite L1=ov[1] */
  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 0u;
  cfg.surface = &bg[2];
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);

  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 1u;
  cfg.surface = &ov[0];
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(env.disp, &ov[0]));

  memset(&cfg, 0, sizeof(cfg));
  cfg.layer_index = 1u;
  cfg.surface = &ov[1];
  TEST_CHECK(os_display_commit(env.disp, &cfg, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Hardware untouched during queuing; ov[0] superseded -> present_drops==1 & immediately freeable */
  TEST_CHECK(env.hw.submit_calls == 2u);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &ov[0]));
  TEST_CHECK(os_display_fb_in_use(env.disp, &ov[1]));
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg[2]));
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.present_drops == 1u && st.flip_pending);

  /* Reload ISR promotes merged [L0=bg[2], L1=ov[1]] in ONE submit_layers(count=2) call */
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(env.hw.submit_calls == 3u && env.hw.last_submit_count == 2u);
  TEST_CHECK(env.hw.last_submit_layers[0].layer_index == 0u &&
             env.hw.last_submit_layers[0].dma_addr ==
               (uintptr_t)bg[2]._addr.rw + (uintptr_t)0x10000000u);
  TEST_CHECK(env.hw.last_submit_layers[1].layer_index == 1u &&
             env.hw.last_submit_layers[1].dma_addr ==
               (uintptr_t)ov[1]._addr.rw + (uintptr_t)0x10000000u);

  /* Final reload completes both layers */
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x3u && !st.flip_pending);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  for (i = 0u; i < 3u; i++)
    {
      TEST_CHECK(os_display_fb_free(env.disp, &bg[i]).code == OS_OK);
      TEST_CHECK(os_display_fb_free(env.disp, &ov[i]).code == OS_OK);
    }
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 7: Shared surface across L0+L1 protection & same-batch dedup D-Cache clean */
static int test_overlay_shared_surface_and_dedup_cache_clean(void)
{
  ovl_test_env env;
  os_surface shared;
  os_display_layer_cfg batch[2];
  os_display_layer_cfg off_l1;
  os_rect dirty_top = { .x = 0u, .y = 0u, .width = 128u, .height = 10u };
  os_rect dirty_bot = { .x = 0u, .y = 50u, .width = 128u, .height = 10u };
  uint8_t *px = NULL;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &shared).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Case A: Disjoint dirty rects on shared surface in reversed layer order (L1 at i=0, L0 at i=1) */
  TEST_CHECK(os_surface_map_cpu(&shared, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&shared).code == OS_OK);
  TEST_CHECK(shared._cpu_band_croppable);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 1u;
  batch[0].surface = &shared;
  batch[0].dirty_rects = &dirty_bot;
  batch[0].dirty_count = 1u;
  batch[1].layer_index = 0u;
  batch[1].surface = &shared;
  batch[1].dirty_rects = &dirty_top;
  batch[1].dirty_count = 1u;

  reset_cache_stats();
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  /* Must clean full pending C-band ONCE (NOT cropped to just 10 rows!) */
  TEST_CHECK(g_clean_calls == 1u && g_clean_bytes == shared.size_bytes);
  TEST_CHECK(os_surface_domain_get(&shared) == OS_SURFACE_DOMAIN_CLEAN);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Case B: Partial dirty rect on L0 + full (NULL/0) on L1 referencing same shared surface */
  TEST_CHECK(os_surface_map_cpu(&shared, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&shared).code == OS_OK);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &shared;
  batch[0].dirty_rects = &dirty_top;
  batch[0].dirty_count = 1u;
  batch[1].layer_index = 1u;
  batch[1].surface = &shared;
  batch[1].dirty_rects = NULL;
  batch[1].dirty_count = 0u;

  reset_cache_stats();
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(g_clean_calls == 1u && g_clean_bytes == shared.size_bytes);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Disabling L1 must leave shared surface STILL in use because L0 holds it */
  memset(&off_l1, 0, sizeof(off_l1));
  off_l1.layer_index = 1u;
  off_l1.surface = NULL;
  TEST_CHECK(os_display_commit(env.disp, &off_l1, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(os_display_fb_in_use(env.disp, &shared));
  TEST_CHECK(os_display_fb_free(env.disp, &shared).code == OS_BUSY);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &shared));
  TEST_CHECK(os_display_fb_free(env.disp, &shared).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 8: Power-OFF dual-layer preload + blank-timeout rollback + overlay-only STANDBY->ON */
static int test_overlay_power_off_preload_rollback_and_l1_standby_resume(void)
{
  ovl_test_env env;
  os_display_state st;
  os_surface bg;
  os_surface ov;
  os_surface_spec ov_spec = { 64u, 32u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg batch[2];
  os_display_layer_cfg off_l1;
  async_isr_args isr_args;
  HANDLE th;

  /* Part A & B: Dual-layer OFF preload + blank timeout rollback + retry success */
  TEST_CHECK(ovl_env_init(&env, 2u, true, 2u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg;
  batch[1].layer_index = 1u;
  batch[1].surface = &ov;
  batch[1].dst = (os_rect){ .x = 8u, .y = 8u, .width = 0u, .height = 0u };
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg) && os_display_fb_in_use(env.disp, &ov));

  /* Cancel preloaded L1 while OFF, verify ov becomes freeable, then re-preload L1 */
  memset(&off_l1, 0, sizeof(off_l1));
  off_l1.layer_index = 1u;
  off_l1.surface = NULL;
  TEST_CHECK(os_display_commit(env.disp, &off_l1, 1u,
                               OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &ov) && os_display_fb_in_use(env.disp, &bg));
  TEST_CHECK(os_display_commit(env.disp, &batch[1], 1u,
                               OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(env.disp, &ov));

  /* Blank wait times out -> must stop scanout AND restore both L0 + L1 preloads! */
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(25)).code == OS_TIMEOUT);
  TEST_CHECK(env.hw.start_calls == 1u && env.hw.last_start_count == 2u && env.hw.stop_calls == 1u);
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg) && os_display_fb_in_use(env.disp, &ov));

  /* Retry with VSYNC ticker -> succeeds with both preloaded layers intact! */
  memset(&isr_args, 0, sizeof(isr_args));
  isr_args.backend = &env.hw.base;
  isr_args.delay_ms = 10u;
  isr_args.vsync_pulses = 16u;
  th = CreateThread(NULL, 0u, async_isr_thread, &isr_args, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(500)).code == OS_OK);
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);
  TEST_CHECK(env.hw.start_calls == 2u && env.hw.last_start_count == 2u);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x3u);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Part C: Overlay-only (L1 active, L0 inactive) STANDBY -> ON fast resume */
  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);

  TEST_CHECK(os_display_commit(env.disp, &batch[1], 1u,
                               OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.start_calls == 1u && env.hw.last_start_count == 1u &&
             env.hw.last_start_layers[0].layer_index == 1u);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x2u);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_STANDBY, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  /* Must resume directly from STANDBY without calling start_scanout again! */
  TEST_CHECK(env.hw.start_calls == 1u);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.power == OS_DISPLAY_POWER_ON && st.active_layers_mask == 0x2u);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 9: power(OFF) / close(deadline) / bus fault drains all layers */
static int test_overlay_power_off_close_and_fault_drain_all_layers(void)
{
  ovl_test_env env;
  os_surface bg;
  os_surface ov;
  os_surface_spec ov_spec = { 64u, 32u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg batch[2];

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg;
  batch[1].layer_index = 1u;
  batch[1].surface = &ov;

  /* 1. Bus fault + set_power(OFF) drains all layers and clears fault */
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);
  os_display_backend_on_error(&env.hw.base, false, true);

  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &bg) && !os_display_fb_in_use(env.disp, &ov));

  /* 2. close(deadline) while L0+L1 active drains all layers and stops scanout */
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.stop_calls == 2u);

  TEST_CHECK(os_display_open_device(&env.desc, &env.disp).code == OS_OK);
  TEST_CHECK(!os_display_fb_in_use(env.disp, &bg) && !os_display_fb_in_use(env.disp, &ov));
  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 10: Backend validate_layer() pre-check (zero cache waste) & re-register OS_BUSY guard */
static int test_overlay_validate_layer_and_reregister_busy(void)
{
  ovl_test_env env;
  os_surface bg;
  os_surface xrgb_sub;
  os_surface_spec sub_spec = { 64u, 32u, OS_PIXEL_FMT_XRGB8888 };
  os_display_layer_cfg batch[2];
  uint8_t *px = NULL;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  env.hw.reject_subwindow_xrgb = true;

  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &sub_spec, &xrgb_sub).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Dirty both surfaces; mock validate_layer rejects L1 subwindow XRGB8888 BEFORE cache clean! */
  TEST_CHECK(os_surface_map_cpu(&bg, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&bg).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu(&xrgb_sub, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&xrgb_sub).code == OS_OK);

  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg;
  batch[1].layer_index = 1u;
  batch[1].surface = &xrgb_sub;
  batch[1].dst = (os_rect){ .x = 8u, .y = 8u, .width = 64u, .height = 32u };

  reset_cache_stats();
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  TEST_CHECK(g_clean_calls == 0u);       /* Zero D-Cache clean wasted! */
  TEST_CHECK(env.hw.submit_calls == 0u); /* Nothing submitted! */
  TEST_CHECK(!os_display_fb_in_use(env.disp, &bg));
  TEST_CHECK(!os_display_fb_in_use(env.disp, &xrgb_sub));

  /* Re-register while session is open MUST return OS_BUSY */
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_BUSY);

  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &xrgb_sub).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Re-register after close: same max_layers (memset reuse) and changed max_layers (realloc) */
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  env.hw.base.info.max_layers = 4u;
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  TEST_CHECK(env.storage.layer_count == 4u);
  env.hw.base.info.max_layers = 2u;
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  TEST_CHECK(env.storage.layer_count == 2u);

  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 11: Full negative parameter validation matrix */
static int test_overlay_negative_parameter_matrix(void)
{
  ovl_test_env env;
  os_surface bg;
  os_surface ov;
  os_surface gfx_owned;
  os_surface_spec ov_spec = { 64u, 32u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg batch[2];
  os_rect bad_rect = { .x = 60u, .y = 0u, .width = 16u, .height = 4u };
  os_rect ok_rect = { .x = 0u, .y = 0u, .width = 8u, .height = 4u };

  /* Start with CAP_COLOR_KEY == 0 to verify OS_UNSUPPORTED on color_key_enable */
  TEST_CHECK(ovl_env_init(&env, 2u, false, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Empty batch / NULL layers / invalid mode */
  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg;
  TEST_CHECK(os_display_commit(env.disp, NULL, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_display_commit(env.disp, batch, 0u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               (os_display_present_mode)99u, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Duplicate layer_index */
  batch[1] = batch[0];
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Out-of-range layer_index (>= max_layers) */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 2u;
  batch[0].surface = &ov;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* L0 surface == NULL -> OS_INVALID_ARGUMENT */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 0u;
  batch[0].surface = NULL;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* L0 unsupported dst.x / dst.y / blend / color_key_enable */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 0u;
  batch[0].surface = &ov;
  batch[0].dst.x = 4u;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  batch[0].dst.x = 0u;
  batch[0].blend = OS_DISPLAY_BLEND_CONST_ALPHA;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);
  batch[0].blend = OS_DISPLAY_BLEND_PIXEL_ALPHA;
  batch[0].color_key_enable = true;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);

  /* Half-zero dst -> OS_INVALID_ARGUMENT */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 1u;
  batch[0].surface = &ov;
  batch[0].dst = (os_rect){ .x = 0u, .y = 0u, .width = 0u, .height = 32u };
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  batch[0].dst = (os_rect){ .x = 0u, .y = 0u, .width = 64u, .height = 0u };
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Non-zero dst size mismatch -> OS_UNSUPPORTED */
  batch[0].dst = (os_rect){ .x = 0u, .y = 0u, .width = 32u, .height = 32u };
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);

  /* Out-of-panel dst -> OS_INVALID_ARGUMENT */
  batch[0].dst = (os_rect){ .x = 100u, .y = 0u, .width = 64u, .height = 32u };
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Invalid blend enum -> OS_INVALID_ARGUMENT */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 1u;
  batch[0].surface = &ov;
  batch[0].blend = (os_display_blend_mode)7u;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Color key RGB888 > 0x00FFFFFF -> OS_INVALID_ARGUMENT; valid RGB888 without CAP_COLOR_KEY -> OS_UNSUPPORTED */
  batch[0].blend = OS_DISPLAY_BLEND_PIXEL_ALPHA;
  batch[0].color_key_enable = true;
  batch[0].color_key_rgb888 = 0x01000000u;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  batch[0].color_key_rgb888 = 0x00FF00FFu;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);

  /* Invalid dirty rects (NULL with count>0, OOB rect, disable with dirty_count>0) */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 1u;
  batch[0].surface = &ov;
  batch[0].dirty_rects = NULL;
  batch[0].dirty_count = 1u;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  batch[0].dirty_rects = &bad_rect;
  batch[0].dirty_count = 1u;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);

  /* Disable L1 with dirty_count > 0 -> OS_INVALID_ARGUMENT; with dirty_count == 0 ignores other fields */
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 1u;
  batch[0].surface = NULL;
  batch[0].dirty_rects = &ok_rect;
  batch[0].dirty_count = 1u;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  batch[0].dirty_count = 0u;
  batch[0].dst = (os_rect){ .x = 999u, .y = 999u, .width = 1u, .height = 0u };
  batch[0].blend = (os_display_blend_mode)99u;
  batch[0].color_key_enable = true;
  batch[0].color_key_rgb888 = 0xFFFFFFFFu;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);

  /* Standalone OS_SURFACE_OWNED (e.g. gfx2d_alloc) MUST be rejected by commit() */
  TEST_CHECK(os_surface_alloc_for_master(MASTER_LTDC, OS_DMA_ALLOC_LARGE, 64u,
                                         &ov_spec, 0u, OS_DOMAIN_CORE,
                                         &gfx_owned).code == OS_OK);
  memset(&batch[0], 0, sizeof(batch[0]));
  batch[0].layer_index = 1u;
  batch[0].surface = &gfx_owned;
  TEST_CHECK(os_display_commit(env.disp, batch, 1u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_surface_free(&gfx_owned).code == OS_OK);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* OVL Test 12: ISR queued->pending promotion failure cleanup */
static int test_overlay_isr_promotion_failure_cleanup(void)
{
  ovl_test_env env;
  os_display_state st;
  os_surface bg[2];
  os_surface ov;
  os_surface_spec ov_spec = { 32u, 16u, OS_PIXEL_FMT_ARGB8888 };
  os_display_layer_cfg batch[2];

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg[0]).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg[1]).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(env.disp, &ov_spec, &ov).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Arm pending with L0=bg[0] */
  TEST_CHECK(os_display_present(env.disp, &bg[0], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Queue [L0=bg[1], L1=ov] while pending_active == true */
  memset(batch, 0, sizeof(batch));
  batch[0].layer_index = 0u;
  batch[0].surface = &bg[1];
  batch[1].layer_index = 1u;
  batch[1].surface = &ov;
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg[1]) && os_display_fb_in_use(env.disp, &ov));

  /* Inject transient submit_layers failure (OS_UNAVAILABLE) on ISR promotion */
  env.hw.fail_next_submit = true;
  env.hw.fail_submit_code = OS_UNAVAILABLE;
  os_display_backend_on_reload_done(&env.hw.base);

  /* pending_active cleared, pending slots cleared, tx_error_count == 1, NOT faulted */
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(!st.flip_pending && st.tx_error_count == 1u && st.active_layers_mask == 0x1u);
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg[0]));
  TEST_CHECK(!os_display_fb_in_use(env.disp, &bg[1]));
  TEST_CHECK(!os_display_fb_in_use(env.disp, &ov));

  /* Subsequent commit works cleanly after recoverable failure cleanup */
  TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(st.active_layers_mask == 0x3u && !st.flip_pending);

  /* Unrecoverable submit_layers OS_IO_ERROR latches faulted, increments tx_error_count,
   * dispatches OS_DISPLAY_EV_ERROR, rejects further commits with OS_IO_ERROR, and clears on OFF!
   */
  {
    test_listener_ctx lctx;
    memset(&lctx, 0, sizeof(lctx));
    lctx.listener.on_event = on_disp_event;
    TEST_CHECK(os_display_set_listener(env.disp, &lctx.listener, OS_DISPLAY_EV_ALL).code == OS_OK);

    env.hw.fail_next_submit = true;
    env.hw.fail_submit_code = OS_IO_ERROR;
    TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                                 OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
    TEST_CHECK(lctx.error_ev == 1u);
    TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
    TEST_CHECK(!st.flip_pending && st.tx_error_count == 2u);
    /* Subsequent commit fails immediately with latched OS_IO_ERROR */
    TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                                 OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
    /* set_power(OFF) -> set_power(ON) clears latched fault cleanly */
    TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(os_display_commit(env.disp, batch, 2u,
                                 OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(100)).code == OS_OK);
    os_display_backend_on_reload_done(&env.hw.base);
    TEST_CHECK(os_display_set_listener(env.disp, NULL, 0u).code == OS_OK);
  }

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg[0]).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &bg[1]).code == OS_OK);
  TEST_CHECK(os_display_fb_free(env.disp, &ov).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Test 19 [T-W5-DISP-1]: Concurrent ISR hooks vs os_display_family_reset
 * =========================================================================
 */

typedef struct w5_disp_isr_ctx
{
  os_display_backend *backend;
  atomic_bool         pause_req;
  atomic_bool         paused;
  atomic_bool         stop;
  atomic_uint         ticks;
} w5_disp_isr_ctx;

static DWORD WINAPI w5_disp_isr_worker(LPVOID param)
{
  w5_disp_isr_ctx *ctx = (w5_disp_isr_ctx *)param;

  while (!atomic_load(&ctx->stop))
    {
      if (atomic_load(&ctx->pause_req))
        {
          atomic_store(&ctx->paused, true);
          while (atomic_load(&ctx->pause_req) && !atomic_load(&ctx->stop))
            {
              SwitchToThread();
            }
          atomic_store(&ctx->paused, false);
          continue;
        }
      os_display_backend_on_vsync(ctx->backend);
      os_display_backend_on_reload_done(ctx->backend);
      os_display_backend_on_error(ctx->backend, true, false);
      atomic_fetch_add(&ctx->ticks, 1u);
    }
  return 0u;
}

static int test_w5_display_isr_hooks_vs_family_reset(void)
{
  static ovl_test_env env;
  w5_disp_isr_ctx ictx;
  HANDLE th;
  os_surface fb;
  os_surface_spec spec;
  uint32_t iter;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();
  memset(&env, 0, sizeof(env));
  env.disp = OS_DISPLAY_INVALID;
  env.fcfg.default_brightness_ppm = 500000u;
  env.desc.name = "lcd_w5_isr";
  env.desc.compatible = "test,display";
  env.desc.family = OS_FAMILY_DISPLAY;
  env.desc.init_level = OS_INIT_LEVEL_BUS;
  env.desc.state = OS_DEVICE_STATE_READY;
  env.desc.family_config = (uint8_t *)&env.fcfg;
  env.desc.runtime = (uint8_t *)&env.storage;
  env.hw.base.ops = &g_mock_disp_ops;
  env.hw.base.dma_master_id = MASTER_LTDC;
  env.hw.base.info.width = 64u;
  env.hw.base.info.height = 64u;
  env.hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  env.hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  env.hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  env.hw.base.info.fb_align_bytes = 64u;
  env.hw.base.info.max_layers = 1u;

  memset(&spec, 0, sizeof(spec));
  spec.width = 64u;
  spec.height = 64u;
  spec.format = OS_PIXEL_FMT_RGB565;

  memset(&ictx, 0, sizeof(ictx));
  ictx.backend = &env.hw.base;
  atomic_store(&ictx.pause_req, true);
  atomic_store(&ictx.paused, false);
  atomic_store(&ictx.stop, false);
  th = CreateThread(NULL, 0, w5_disp_isr_worker, &ictx, 0, NULL);
  TEST_CHECK(th != NULL);

  for (iter = 0u; iter < 24u; iter++)
    {
      os_display h = OS_DISPLAY_INVALID;
      uint32_t before_ticks;

      /* Keep worker paused strictly across fresh register() SRWLOCK init,
       * then let it hammer all three ISR hooks across open/present/reset
       * and immediately post-reset (verifying sync_storage preservation).
       */
      while (!atomic_load(&ictx.paused))
        {
          SwitchToThread();
        }
      TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code ==
                 OS_OK);

      before_ticks = atomic_load(&ictx.ticks);
      atomic_store(&ictx.pause_req, false);
      while (atomic_load(&ictx.ticks) == before_ticks)
        {
          SwitchToThread();
        }

      TEST_CHECK(os_display_open_device(&env.desc, &h).code == OS_OK);
      TEST_CHECK(os_display_fb_wrap(h, g_sdram_ram, 64u * 128u, 128u,
                                    &spec, &fb).code == OS_OK);
      TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                      OS_DEADLINE_MS(200)).code == OS_OK);
      (void)os_display_present(h, &fb, NULL, 0u,
                               OS_DISPLAY_PRESENT_ASYNC, OS_DEADLINE_MS(50));
      os_display_family_reset();

      before_ticks = atomic_load(&ictx.ticks);
      while (atomic_load(&ictx.ticks) == before_ticks)
        {
          SwitchToThread();
        }
      atomic_store(&ictx.pause_req, true);
    }

  atomic_store(&ictx.stop, true);
  atomic_store(&ictx.pause_req, false);
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);
  TEST_CHECK(atomic_load(&ictx.ticks) > 0u);

  /* Post-reset ISR calls MUST be ignored without mutating counters */
  os_display_backend_on_vsync(&env.hw.base);
  os_display_backend_on_reload_done(&env.hw.base);
  os_display_backend_on_error(&env.hw.base, true, true);
  TEST_CHECK(env.storage.hw == NULL);
  TEST_CHECK(env.storage.vsync_count == 0u);
  TEST_CHECK(env.storage.frame_count == 0u);
  TEST_CHECK(env.storage.underrun_count == 0u);
  TEST_CHECK(env.storage.tx_error_count == 0u);
  TEST_CHECK(!env.storage.faulted);

  os_dma_reset();
  return 0;
}

/* =========================================================================
 * Test 20 [T-W5-DISP-2]: os_surface_desc_valid Gate A error precedence,
 *                        dirty-band/wrap rejection, open rollback & TLS fault
 * =========================================================================
 */

static atomic_bool g_w5_fail_disp_open;

static os_result w5_disp_session_open(os_display_backend *hw)
{
  (void)hw;
  if (atomic_exchange(&g_w5_fail_disp_open, false))
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_DISPLAY, 0u, 0u);
    }
  return OS_RESULT_OK;
}

typedef struct w5_disp_fault_arg
{
  os_display disp;
  os_surface *fb;
  int        kind; /* 0=wait_vsync ENOMEM, 1=commit SYNC ENOMEM, 2=wait_vsync ECANCELED */
  uint32_t   worker_hits;
  os_result  res;
} w5_disp_fault_arg;

static DWORD WINAPI w5_disp_fault_worker(LPVOID param)
{
  w5_disp_fault_arg *arg = (w5_disp_fault_arg *)param;
  uint64_t seq = 0u;

  host_fault_inject_reset();
  if (arg->kind == 0)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
      arg->res = os_display_wait_vsync(arg->disp, &seq, OS_DEADLINE_MS(200));
      arg->worker_hits = host_fault_inject_sem_init_hits();
    }
  else if (arg->kind == 1)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
      arg->res = os_display_present(arg->disp, arg->fb, NULL, 0u,
                                    OS_DISPLAY_PRESENT_SYNC,
                                    OS_DEADLINE_MS(200));
      arg->worker_hits = host_fault_inject_sem_init_hits();
    }
  else
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 1u);
      arg->res = os_display_wait_vsync(arg->disp, &seq, OS_DEADLINE_MS(200));
      arg->worker_hits = host_fault_inject_sem_wait_hits();
    }
  host_fault_inject_reset();
  return 0u;
}

static int test_w5_display_surface_desc_precedence_and_commit_tls_fault(void)
{
  ovl_test_env env;
  os_surface base_fb;
  os_surface bad;
  os_surface_spec spec;
  os_display_backend_ops open_ops;
  os_display h_retry = OS_DISPLAY_INVALID;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  memset(&spec, 0, sizeof(spec));
  spec.width = 64u;
  spec.height = 64u;
  spec.format = OS_PIXEL_FMT_RGB565;
  TEST_CHECK(os_display_fb_wrap(env.disp, g_sdram_ram, 64u * 128u, 128u,
                                &spec, &base_fb).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(200)).code == OS_OK);

  /* Gate A precedence: cpu_addr==0 / zero geom / _map_state>RO / (RO&&!EXT)
   * MUST return OS_INVALID_ARGUMENT even when format has bpp == 0!
   */
  bad = base_fb;
  bad._addr.rw = NULL;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad.width = 0u;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad.height = 0u;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad.stride_bytes = 0u;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad.size_bytes = 0u;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad._map_state = (uint8_t)(OS_SURFACE_MAP_STATE_RO + 1u);
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad.flags = (uint8_t)(OS_SURFACE_DEVICE_MANAGED | OS_SURFACE_READ_ONLY);
  bad._addr.ro = g_sdram_ram;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  /* Non-zero valid base/geom/_map_state/flags with bpp == 0 -> OS_UNSUPPORTED */
  bad = base_fb;
  bad.format = (os_pixel_format)0;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code == OS_UNSUPPORTED);

  /* [W5-DISP-P3-1] Non-canonical & overlapping dirty bands rejected */
  bad = base_fb;
  bad._cpu_dirty_y0 = 4u;
  bad._cpu_dirty_y1 = 4u;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad._cpu_dirty_y0 = 16u;
  bad._cpu_dirty_y1 = 8u;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad._hw_dirty_y0 = 0u;
  bad._hw_dirty_y1 = 65u; /* > height */
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  bad = base_fb;
  bad._cpu_dirty_y0 = 0u;
  bad._cpu_dirty_y1 = 16u;
  bad._hw_dirty_y0 = 8u;
  bad._hw_dirty_y1 = 24u;
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  /* High-address wrap-around rejected */
  bad = base_fb;
  bad._addr.rw = (uint8_t *)(UINTPTR_MAX & ~(uintptr_t)63u);
  TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  /* Disjoint canonical bands accepted + 3-slot mailbox commit regression */
  {
    os_surface fb2;
    os_surface fb3;
    os_surface fb4;

    bad = base_fb;
    bad._cpu_dirty_y0 = 0u;
    bad._cpu_dirty_y1 = 16u;
    bad._hw_dirty_y0 = 16u;
    bad._hw_dirty_y1 = 32u;
    TEST_CHECK(os_display_present(env.disp, &bad, NULL, 0u,
                                  OS_DISPLAY_PRESENT_ASYNC,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
    os_display_backend_on_reload_done(&env.hw.base);
    TEST_CHECK(env.hw.submit_calls == 1u);

    TEST_CHECK(os_display_fb_wrap(env.disp, g_sdram_ram + 8192u, 64u * 128u,
                                  128u, &spec, &fb2).code == OS_OK);
    TEST_CHECK(os_display_fb_wrap(env.disp, g_sdram_ram + 16384u, 64u * 128u,
                                  128u, &spec, &fb3).code == OS_OK);
    TEST_CHECK(os_display_fb_wrap(env.disp, g_sdram_ram + 24576u, 64u * 128u,
                                  128u, &spec, &fb4).code == OS_OK);

    TEST_CHECK(os_display_present(env.disp, &fb2, NULL, 0u,
                                  OS_DISPLAY_PRESENT_ASYNC,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(os_display_present(env.disp, &fb3, NULL, 0u,
                                  OS_DISPLAY_PRESENT_ASYNC,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(os_display_present(env.disp, &fb4, NULL, 0u,
                                  OS_DISPLAY_PRESENT_ASYNC,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(env.hw.submit_calls == 2u);
    TEST_CHECK(env.storage.pending_active && env.storage.queued_active);
    TEST_CHECK(os_display_fb_in_use(env.disp, &base_fb));
    TEST_CHECK(os_display_fb_in_use(env.disp, &fb2));
    TEST_CHECK(!os_display_fb_in_use(env.disp, &fb3));
    TEST_CHECK(os_display_fb_in_use(env.disp, &fb4));

    os_display_backend_on_reload_done(&env.hw.base);
    TEST_CHECK(env.hw.submit_calls == 3u);
    TEST_CHECK(env.storage.pending_active && !env.storage.queued_active);
    TEST_CHECK(!os_display_fb_in_use(env.disp, &base_fb));
    TEST_CHECK(os_display_fb_in_use(env.disp, &fb2));
    TEST_CHECK(os_display_fb_in_use(env.disp, &fb4));

    os_display_backend_on_reload_done(&env.hw.base);
    TEST_CHECK(!env.storage.pending_active && !env.storage.queued_active);
    TEST_CHECK(!os_display_fb_in_use(env.disp, &fb2));
    TEST_CHECK(os_display_fb_in_use(env.disp, &fb4));
  }

  /* Worker-thread TLS -ENOMEM / -ECANCELED fault injection (worker_hits > 0) */
  {
    int kind;
    uint32_t submits_before = env.hw.submit_calls;

    for (kind = 0; kind < 3; kind++)
      {
        w5_disp_fault_arg fa;
        HANDLE th;

        memset(&fa, 0, sizeof(fa));
        fa.disp = env.disp;
        fa.fb = &base_fb;
        fa.kind = kind;
        th = CreateThread(NULL, 0, w5_disp_fault_worker, &fa, 0, NULL);
        TEST_CHECK(th != NULL);
        WaitForSingleObject(th, INFINITE);
        CloseHandle(th);
        TEST_CHECK(fa.worker_hits > 0u);
        TEST_CHECK(fa.res.code == (kind == 2 ? OS_IO_ERROR : OS_NO_MEMORY));
      }
    TEST_CHECK(env.hw.submit_calls == submits_before);
    TEST_CHECK(!env.storage.pending_active);
  }

  /* Open failure single-path rollback leaves device cleanly reopenable */
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(200)).code == OS_OK);
  open_ops = g_mock_disp_ops;
  open_ops.session_open = w5_disp_session_open;
  env.hw.base.ops = &open_ops;
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  atomic_store(&g_w5_fail_disp_open, true);
  TEST_CHECK(os_display_open_device(&env.desc, &h_retry).code == OS_IO_ERROR);
  TEST_CHECK(h_retry.v == 0u);
  TEST_CHECK(os_display_open_device(&env.desc, &h_retry).code == OS_OK);
  TEST_CHECK(os_display_close(h_retry, OS_DEADLINE_MS(200)).code == OS_OK);

  os_display_family_reset();
  os_dma_reset();
  return 0;
}

typedef struct b4_disp_open_hook_state
{
  sem_t       entered_sem;
  sem_t       release_sem;
  atomic_uint open_calls;
  atomic_uint close_calls;
  atomic_uint stop_calls;
  atomic_bool pause_in_open;
} b4_disp_open_hook_state;

static b4_disp_open_hook_state g_b4_disp_hook;

static os_result b4_disp_session_open(os_display_backend *hw)
{
  (void)hw;
  atomic_fetch_add(&g_b4_disp_hook.open_calls, 1u);
  if (atomic_load(&g_b4_disp_hook.pause_in_open))
    {
      (void)nxsem_post(&g_b4_disp_hook.entered_sem);
      (void)nxsem_wait_uninterruptible(&g_b4_disp_hook.release_sem);
    }
  return OS_RESULT_OK;
}

static void b4_disp_session_close(os_display_backend *hw)
{
  (void)hw;
  atomic_fetch_add(&g_b4_disp_hook.close_calls, 1u);
}

static os_result b4_disp_stop_scanout(os_display_backend *hw,
                                      os_deadline deadline)
{
  (void)hw;
  (void)deadline;
  atomic_fetch_add(&g_b4_disp_hook.stop_calls, 1u);
  return OS_RESULT_OK;
}

typedef struct b4_disp_open_arg
{
  const os_device_desc *desc;
  os_display            h;
  os_result             res;
} b4_disp_open_arg;

static DWORD WINAPI b4_disp_open_worker(LPVOID arg)
{
  b4_disp_open_arg *a = (b4_disp_open_arg *)arg;
  a->h = OS_DISPLAY_INVALID;
  a->res = os_display_open_device(a->desc, &a->h);
  return 0u;
}

static DWORD WINAPI b4_disp_reset_worker(LPVOID arg)
{
  (void)arg;
  os_display_family_reset();
  return 0u;
}

typedef struct b4_disp_err_isr_arg
{
  os_display_backend *backend;
  atomic_bool         stop;
  atomic_uint         fired;
} b4_disp_err_isr_arg;

static DWORD WINAPI b4_disp_err_isr_worker(LPVOID arg)
{
  b4_disp_err_isr_arg *a = (b4_disp_err_isr_arg *)arg;

  while (!atomic_load(&a->stop))
    {
      os_display_backend_on_error(a->backend, false, true);
      atomic_fetch_add(&a->fired, 1u);
      SwitchToThread();
    }
  return 0u;
}

static void b4_disp_dummy_cb(os_display_listener *self, uint32_t events)
{
  (void)self;
  (void)events;
}

typedef struct b4_disp_block_listener
{
  os_display_listener base;
  sem_t               entered_sem;
  sem_t               release_sem;
} b4_disp_block_listener;

static void b4_disp_block_cb(os_display_listener *self, uint32_t events)
{
  b4_disp_block_listener *bl =
    OS_CONTAINER_OF(self, b4_disp_block_listener, base);
  (void)events;
  (void)nxsem_post(&bl->entered_sem);
  (void)nxsem_wait_uninterruptible(&bl->release_sem);
}

static DWORD WINAPI b4_disp_vsync_worker(LPVOID arg)
{
  os_display_backend_on_vsync((os_display_backend *)arg);
  return 0u;
}

typedef struct r2_disp_reg_race_arg
{
  const os_device_desc *desc;
  os_display_backend   *backend;
  atomic_uint          *ready;
  atomic_bool          *go;
  os_result             res;
} r2_disp_reg_race_arg;

static DWORD WINAPI r2_disp_reg_race_worker(LPVOID arg)
{
  r2_disp_reg_race_arg *a = (r2_disp_reg_race_arg *)arg;

  atomic_fetch_add(a->ready, 1u);
  while (!atomic_load(a->go))
    {
      SwitchToThread();
    }
  a->res = os_display_register_device(a->desc, a->backend);
  return 0u;
}

static int test_b4_display_open_commit_order_fault_snapshot_and_isr_reset(void)
{
  static ovl_test_env env;
  os_display_backend_ops ops;
  os_display_info info;
  os_display h = OS_DISPLAY_INVALID;
  uint32_t iter;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_display_family_reset();

  memset(&g_b4_disp_hook, 0, sizeof(g_b4_disp_hook));
  TEST_CHECK(nxsem_init(&g_b4_disp_hook.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_b4_disp_hook.release_sem, 0, 0) == 0);

  ops = g_mock_disp_ops;
  ops.session_open = b4_disp_session_open;
  ops.session_close = b4_disp_session_close;
  ops.stop_scanout = b4_disp_stop_scanout;

  memset(&env, 0, sizeof(env));
  env.fcfg.default_brightness_ppm = 500000u;
  env.desc.name = "lcd_b4_reg";
  env.desc.compatible = "test,display";
  env.desc.family = OS_FAMILY_DISPLAY;
  env.desc.init_level = OS_INIT_LEVEL_BUS;
  env.desc.state = OS_DEVICE_STATE_READY;
  env.desc.family_config = (uint8_t *)&env.fcfg;
  env.desc.runtime = (uint8_t *)&env.storage;
  env.hw.base.ops = &ops;
  env.hw.base.dma_master_id = MASTER_LTDC;
  env.hw.base.info.width = 64u;
  env.hw.base.info.height = 64u;
  env.hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  env.hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  env.hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;
  env.hw.base.info.fb_align_bytes = 64u;
  env.hw.base.info.max_layers = 1u;

  /* 1. [DISP-P2-2] os_display_family_reset() rejected in ISR context */
  atomic_store(&g_b4_disp_hook.pause_in_open, false);
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&env.desc, &h).code == OS_OK);

  g_host_in_isr = true;
  os_display_family_reset();
  g_host_in_isr = false;
  TEST_CHECK(os_display_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.width == 64u && info.height == 64u);

  /* 2. [DISP-P3-1] Authentic blocking listener callback + concurrent
   * os_display_family_reset(): set_listener attach during Pass 1b -> UNAVAILABLE.
   */
  {
    os_typed_dev_sync *sync =
      (os_typed_dev_sync *)(uintptr_t)env.storage.sync_storage;
    b4_disp_block_listener bl;
    os_display_listener attach_l = { .on_event = b4_disp_dummy_cb };
    HANDLE th_vsync;
    HANDLE th_rst;
    os_result lres;

    memset(&bl, 0, sizeof(bl));
    bl.base.on_event = b4_disp_block_cb;
    TEST_CHECK(nxsem_init(&bl.entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&bl.release_sem, 0, 0) == 0);
    TEST_CHECK(os_display_set_listener(h, &bl.base,
                                       OS_DISPLAY_EV_VSYNC).code == OS_OK);

    th_vsync = CreateThread(NULL, 0, b4_disp_vsync_worker, &env.hw.base,
                            0, NULL);
    TEST_CHECK(th_vsync != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&bl.entered_sem) == 0);

    th_rst = CreateThread(NULL, 0, b4_disp_reset_worker, NULL, 0, NULL);
    TEST_CHECK(th_rst != NULL);
    for (;;)
      {
        bool fr;
        irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
        fr = os_typed_session_is_resetting_locked(&sync->session);
        spin_unlock_irqrestore(&sync->session.lock, flags);
        if (fr)
          {
            break;
          }
        SwitchToThread();
      }

    lres = os_display_set_listener(h, &attach_l, OS_DISPLAY_EV_VSYNC);
    TEST_CHECK(lres.code == OS_UNAVAILABLE);

    (void)nxsem_post(&bl.release_sem);
    TEST_CHECK(WaitForSingleObject(th_vsync, 5000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_rst, 5000u) == WAIT_OBJECT_0);
    CloseHandle(th_vsync);
    CloseHandle(th_rst);
    (void)nxsem_destroy(&bl.entered_sem);
    (void)nxsem_destroy(&bl.release_sem);
    TEST_CHECK(os_display_get_info(h, &info).code == OS_NOT_FOUND);
  }

  /* 3. [DISP-P2-1] Deterministic open_device() vs family_reset(): op_lock is
   * released BEFORE commit_open(); failed commit_open() re-acquires op_lock
   * via acquire_force, invokes session_close(), and rolls back cleanly.
   */
  for (iter = 0u; iter < 8u; iter++)
    {
      b4_disp_open_arg oa;
      os_typed_dev_sync *sync;
      HANDLE th_open;
      HANDLE th_rst;

      atomic_store(&g_b4_disp_hook.open_calls, 0u);
      atomic_store(&g_b4_disp_hook.close_calls, 0u);
      atomic_store(&g_b4_disp_hook.pause_in_open, true);
      TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code ==
                 OS_OK);
      sync = (os_typed_dev_sync *)(uintptr_t)env.storage.sync_storage;

      memset(&oa, 0, sizeof(oa));
      oa.desc = &env.desc;
      th_open = CreateThread(NULL, 0, b4_disp_open_worker, &oa, 0, NULL);
      TEST_CHECK(th_open != NULL);
      TEST_CHECK(nxsem_wait_uninterruptible(&g_b4_disp_hook.entered_sem) == 0);

      th_rst = CreateThread(NULL, 0, b4_disp_reset_worker, NULL, 0, NULL);
      TEST_CHECK(th_rst != NULL);
      for (;;)
        {
          bool fr;
          irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
          fr = os_typed_session_is_resetting_locked(&sync->session);
          spin_unlock_irqrestore(&sync->session.lock, flags);
          if (fr)
            {
              break;
            }
          SwitchToThread();
        }

      (void)nxsem_post(&g_b4_disp_hook.release_sem);
      TEST_CHECK(WaitForSingleObject(th_open, 5000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(th_rst, 5000u) == WAIT_OBJECT_0);
      CloseHandle(th_open);
      CloseHandle(th_rst);

      TEST_CHECK(oa.res.code == OS_UNAVAILABLE);
      TEST_CHECK(oa.h.v == 0u);
      TEST_CHECK(atomic_load(&g_b4_disp_hook.open_calls) == 1u);
      TEST_CHECK(atomic_load(&g_b4_disp_hook.close_calls) == 1u);
    }

  /* 4. [DISP-P2-3] Concurrent ISR on_error(transfer_error=true) vs
   * set_power() and close() snapshots faulted/was_active under session.lock.
   */
  atomic_store(&g_b4_disp_hook.pause_in_open, false);
  atomic_store(&g_b4_disp_hook.stop_calls, 0u);
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_OK);
  {
    b4_disp_err_isr_arg ea;
    HANDLE th_err;

    memset(&ea, 0, sizeof(ea));
    ea.backend = &env.hw.base;
    atomic_store(&ea.stop, false);
    th_err = CreateThread(NULL, 0, b4_disp_err_isr_worker, &ea, 0, NULL);
    TEST_CHECK(th_err != NULL);

    for (iter = 0u; iter < 16u; iter++)
      {
        os_result pr;
        TEST_CHECK(os_display_open_device(&env.desc, &h).code == OS_OK);
        if (iter == 0u)
          {
            unsigned int before = atomic_load(&ea.fired);
            while ((unsigned int)(atomic_load(&ea.fired) - before) < 2u)
              {
                SwitchToThread();
              }
          }
        pr = os_display_set_power(h, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100));
        TEST_CHECK(pr.code == OS_OK || pr.code == OS_IO_ERROR);
        pr = os_display_set_power(h, OS_DISPLAY_POWER_STANDBY,
                                  OS_DEADLINE_MS(100));
        TEST_CHECK(pr.code == OS_OK || pr.code == OS_IO_ERROR);
        TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
      }

    atomic_store(&ea.stop, true);
    TEST_CHECK(WaitForSingleObject(th_err, 5000u) == WAIT_OBJECT_0);
    CloseHandle(th_err);
    TEST_CHECK(atomic_load(&ea.fired) > 0u);
    TEST_CHECK(atomic_load(&g_b4_disp_hook.stop_calls) > 0u);
  }

  /* Also deterministically verify close() invokes stop_scanout when faulted */
  atomic_store(&g_b4_disp_hook.stop_calls, 0u);
  TEST_CHECK(os_display_open_device(&env.desc, &h).code == OS_OK);
  os_display_backend_on_error(&env.hw.base, false, true);
  TEST_CHECK(os_display_set_power(h, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(atomic_load(&g_b4_disp_hook.stop_calls) == 1u);

  os_display_family_reset();

  /* 5. [DISP-R2-P2-1] Dual-thread concurrent os_display_register_device() race:
   * round 0 cold-zeroed; rounds 1..15 post-reset WITHOUT memset (reuses
   * session.lock via priv->lock_ready).
   */
  memset(&env.storage, 0, sizeof(env.storage));
  env.hw.base.owner = NULL;
  for (iter = 0u; iter < 16u; iter++)
    {
      r2_disp_reg_race_arg ra[2];
      HANDLE th[2];
      atomic_uint ready = 0u;
      atomic_bool go = false;
      uint32_t ok_cnt = 0u;
      uint32_t busy_cnt = 0u;
      uint32_t t;

      for (t = 0u; t < 2u; t++)
        {
          memset(&ra[t], 0, sizeof(ra[t]));
          ra[t].desc = &env.desc;
          ra[t].backend = &env.hw.base;
          ra[t].ready = &ready;
          ra[t].go = &go;
          th[t] = CreateThread(NULL, 0, r2_disp_reg_race_worker, &ra[t],
                               0, NULL);
          TEST_CHECK(th[t] != NULL);
        }
      while (atomic_load(&ready) < 2u)
        {
          SwitchToThread();
        }
      atomic_store(&go, true);
      for (t = 0u; t < 2u; t++)
        {
          TEST_CHECK(WaitForSingleObject(th[t], 5000u) == WAIT_OBJECT_0);
          CloseHandle(th[t]);
          if (ra[t].res.code == OS_OK)
            {
              ok_cnt++;
            }
          else if (ra[t].res.code == OS_BUSY)
            {
              busy_cnt++;
            }
        }
      TEST_CHECK(ok_cnt >= 1u && (ok_cnt + busy_cnt) == 2u);
      TEST_CHECK(os_display_open_device(&env.desc, &h).code == OS_OK);
      TEST_CHECK(os_display_get_info(h, &info).code == OS_OK);
      TEST_CHECK(info.width == 64u && info.height == 64u);
      TEST_CHECK(os_display_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
      /* Deliberately omit memset(&env.storage, ...) across rounds */
      os_display_family_reset();
    }

  (void)nxsem_destroy(&g_b4_disp_hook.entered_sem);
  (void)nxsem_destroy(&g_b4_disp_hook.release_sem);
  os_dma_reset();
  return 0;
}

typedef struct gb1_disp_listener
{
  os_display_listener base;
  uint32_t            calls;
  uint32_t            last_ev;
} gb1_disp_listener;

static void gb1_disp_on_event(os_display_listener *self, uint32_t events)
{
  gb1_disp_listener *l = OS_CONTAINER_OF(self, gb1_disp_listener, base);
  l->calls++;
  l->last_ev = events;
}

static int test_gb1_stop_scanout_fail_closed(void)
{
  ovl_test_env env;
  os_display_state st;
  gb1_disp_listener l;

  /* 1. os_display_close(): stop_scanout() failure MUST roll back close,
   *    latch faulted, preserve listener, and skip session_close().
   */
  TEST_CHECK(ovl_env_init(&env, 1u, false, 0u) == 0);
  memset(&l, 0, sizeof(l));
  l.base.on_event = gb1_disp_on_event;
  TEST_CHECK(os_display_set_listener(env.disp, &l.base, OS_DISPLAY_EV_VSYNC).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);

  env.hw.fail_stop_res = os_typed_res(OS_IO_ERROR, OS_DOMAIN_DISPLAY, 0u, 0u);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(env.hw.close_calls == 0u);
  TEST_CHECK(env.hw.scanning);

  /* Session stays open with faulted=true and listener intact */
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK);
  TEST_CHECK(env.storage.faulted && st.power == OS_DISPLAY_POWER_OFF);
  os_display_backend_on_vsync(&env.hw.base);
  TEST_CHECK(l.calls == 1u && l.last_ev == OS_DISPLAY_EV_VSYNC);

  /* Retry close succeeds once stop_scanout() succeeds -> calls session_close() */
  env.hw.fail_stop_res = OS_RESULT_OK;
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(env.hw.close_calls == 1u);
  TEST_CHECK(!env.hw.scanning);
  os_display_backend_on_vsync(&env.hw.base);
  TEST_CHECK(l.calls == 1u);

  /* 2. [C-Q1] display_reset_pass2(): stop_scanout() failure MUST skip
   *    session_close(), retain hw->owner, preserve faulted + layers, and
   *    quarantine slot against re-registration.
   */
  TEST_CHECK(os_display_open_device(&env.desc, &env.disp).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON, OS_DEADLINE_MS(100)).code == OS_OK);
  env.hw.fail_stop_res = os_typed_res(OS_IO_ERROR, OS_DOMAIN_DISPLAY, 0u, 0u);
  os_display_family_reset();
  TEST_CHECK(env.hw.close_calls == 1u);
  TEST_CHECK(env.hw.scanning);
  TEST_CHECK(env.storage.faulted);
  TEST_CHECK(env.storage.layers != NULL);
  TEST_CHECK(env.hw.base.owner == &env.storage);
  TEST_CHECK(os_display_register_device(&env.desc, &env.hw.base).code == OS_BUSY);
  os_typed_free(env.storage.layers);
  env.storage.layers = NULL;

  /* 3. [C-Q7] STANDBY -> ON & OFF -> ON reject faulted state cleanly */
  TEST_CHECK(ovl_env_init(&env, 1u, false, 0u) == 0);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_STANDBY,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_error(&env.hw.base, false, true);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_display_get_state(env.disp, &st).code == OS_OK &&
             st.power == OS_DISPLAY_POWER_STANDBY && env.storage.faulted);
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();

  os_dma_reset();
  return 0;
}

typedef struct c16_sync_commit_ctx
{
  os_display disp;
  os_surface *surf;
  os_result res;
} c16_sync_commit_ctx;

static DWORD WINAPI c16_sync_commit_worker(LPVOID param)
{
  c16_sync_commit_ctx *ctx = (c16_sync_commit_ctx *)param;
  ctx->res = os_display_present(ctx->disp, ctx->surf, NULL, 0u,
                                OS_DISPLAY_PRESENT_SYNC, OS_DEADLINE_MS(2000));
  return 0u;
}

static int test_c16_satisfied_sync_waiter_wins_over_queued_frame2_fault(void)
{
  ovl_test_env env;
  os_surface bg[3];
  c16_sync_commit_ctx sctx;
  HANDLE th;
  uint32_t i;

  TEST_CHECK(ovl_env_init(&env, 2u, true, 0u) == 0);
  for (i = 0u; i < 3u; i++)
    {
      TEST_CHECK(os_display_fb_alloc(env.disp, NULL, &bg[i]).code == OS_OK);
    }
  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(100)).code == OS_OK);

  /* Latch initial bg[0] onto front (submit_calls == 1, reload_seq == 1) */
  TEST_CHECK(os_display_present(env.disp, &bg[0], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_backend_on_reload_done(&env.hw.base);
  TEST_CHECK(env.hw.submit_calls == 1u);

  /* Worker submits Frame 1 (bg[1]) SYNC and blocks awaiting reload_seq == 2 */
  memset(&sctx, 0, sizeof(sctx));
  sctx.disp = env.disp;
  sctx.surf = &bg[1];
  th = CreateThread(NULL, 0u, c16_sync_commit_worker, &sctx, 0u, NULL);
  TEST_CHECK(th != NULL);

  while (__atomic_load_n(&env.hw.submit_calls, __ATOMIC_ACQUIRE) < 2u)
    {
      Sleep(1u);
    }
  Sleep(10u);

  /* Queue Frame 2 (bg[2]) ASYNC while Frame 1 is pending */
  TEST_CHECK(os_display_present(env.disp, &bg[2], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code == OS_OK);

  /* Frame 1 reloads cleanly onto front (reload_seq == 2), while promoted
   * Frame 2's submit_layers() fails with OS_IO_ERROR (latching d->faulted).
   * Frame 1's SYNC waiter MUST still observe OS_OK rather than OS_IO_ERROR!
   */
  env.hw.fail_next_submit = true;
  env.hw.fail_submit_code = OS_IO_ERROR;
  os_display_backend_on_reload_done(&env.hw.base);

  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(sctx.res.code == OS_OK);
  TEST_CHECK(os_display_fb_in_use(env.disp, &bg[1]));
  TEST_CHECK(!os_display_fb_in_use(env.disp, &bg[2]));
  /* Subsequent commit observes the latched Frame 2 fault */
  TEST_CHECK(os_display_present(env.disp, &bg[2], NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code == OS_IO_ERROR);

  TEST_CHECK(os_display_set_power(env.disp, OS_DISPLAY_POWER_OFF,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
  for (i = 0u; i < 3u; i++)
    {
      TEST_CHECK(os_display_fb_free(env.disp, &bg[i]).code == OS_OK);
    }
  TEST_CHECK(os_display_close(env.disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_dma_reset();
  return 0;
}

static int test_d2_p1_startup_async_fault_preserved(void)
{
  os_pwm_dev pwm_storage;
  os_pwm_family_config_t pwm_fcfg;
  os_device_desc pwm_desc;
  mock_pwm_hw pwm_hw;

  os_display_dev disp_storage;
  os_display_family_config_t disp_fcfg;
  os_device_desc disp_desc;
  mock_display_hw disp_hw;

  os_display disp = OS_DISPLAY_INVALID;
  os_display_state st;
  os_surface fb0;

  TEST_CHECK(setup_dma_topology(true) == 0);
  os_pwm_family_reset();
  os_display_family_reset();

  memset(&pwm_storage, 0, sizeof(pwm_storage));
  memset(&pwm_fcfg, 0, sizeof(pwm_fcfg));
  memset(&pwm_desc, 0, sizeof(pwm_desc));
  memset(&pwm_hw, 0, sizeof(pwm_hw));
  pwm_fcfg.initial_period_ns = 50000u;
  pwm_fcfg.initial_duty_ppm = 0u;
  pwm_fcfg.polarity = OS_PWM_POLARITY_ACTIVE_HIGH;
  pwm_fcfg.idle_level = OS_PWM_IDLE_LOW;
  pwm_desc.name = "bl_d2p1";
  pwm_desc.family = OS_FAMILY_PWM;
  pwm_desc.state = OS_DEVICE_STATE_READY;
  pwm_desc.family_config = (uint8_t *)&pwm_fcfg;
  pwm_desc.runtime = (uint8_t *)&pwm_storage;
  pwm_hw.base.ops = &g_mock_pwm_ops;
  TEST_CHECK(os_pwm_register_device(&pwm_desc, &pwm_hw.base).code == OS_OK);

  memset(&disp_storage, 0, sizeof(disp_storage));
  memset(&disp_fcfg, 0, sizeof(disp_fcfg));
  memset(&disp_desc, 0, sizeof(disp_desc));
  memset(&disp_hw, 0, sizeof(disp_hw));
  disp_fcfg.backlight_dev = &pwm_desc;
  disp_fcfg.default_brightness_ppm = 750000u;
  disp_fcfg.power_on_blank_frames = 2u;
  disp_desc.name = "lcd_d2p1";
  disp_desc.compatible = "test,display";
  disp_desc.family = OS_FAMILY_DISPLAY;
  disp_desc.init_level = OS_INIT_LEVEL_BUS;
  disp_desc.state = OS_DEVICE_STATE_READY;
  disp_desc.family_config = (uint8_t *)&disp_fcfg;
  disp_desc.runtime = (uint8_t *)&disp_storage;

  disp_hw.base.ops = &g_mock_disp_ops;
  disp_hw.base.dma_master_id = MASTER_LTDC;
  disp_hw.base.info.width = 128u;
  disp_hw.base.info.height = 64u;
  disp_hw.base.info.refresh_mhz = 60000u;
  disp_hw.base.info.pixel_clock_hz = 51200000u;
  disp_hw.base.info.default_format = OS_PIXEL_FMT_RGB565;
  disp_hw.base.info.supported_formats = OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565);
  disp_hw.base.info.max_layers = 1u;
  disp_hw.base.info.fb_align_bytes = 32u;
  disp_hw.base.info.caps = OS_DISPLAY_CAP_HW_SCANOUT | OS_DISPLAY_CAP_VSYNC;

  TEST_CHECK(os_display_register_device(&disp_desc, &disp_hw.base).code == OS_OK);
  TEST_CHECK(os_display_open_device(&disp_desc, &disp).code == OS_OK);
  TEST_CHECK(os_display_fb_alloc(disp, NULL, &fb0).code == OS_OK);
  TEST_CHECK(os_display_present(disp, &fb0, NULL, 0u,
                                OS_DISPLAY_PRESENT_ASYNC,
                                OS_DEADLINE_MS(100)).code == OS_OK);

  /* Fire async transfer error inside start_scanout(); OFF -> ON must return
   * OS_IO_ERROR immediately (skipping blank-frame waits & backlight), preserve
   * d->faulted == true, stop scanout, and never start PWM backlight.
   */
  disp_hw.fault_on_start = true;
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
  TEST_CHECK(disp_storage.faulted);
  TEST_CHECK(disp_hw.start_calls == 1u);
  TEST_CHECK(disp_hw.stop_calls == 1u);
  TEST_CHECK(!disp_hw.scanning);
  TEST_CHECK(pwm_hw.start_calls == 0u && !pwm_hw.is_running);
  TEST_CHECK(os_display_get_state(disp, &st).code == OS_OK);
  TEST_CHECK(st.power == OS_DISPLAY_POWER_OFF && st.tx_error_count == 1u);

  /* Fault remains latched until explicit OFF recovery */
  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_ON,
                                  OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(disp_hw.start_calls == 1u && pwm_hw.start_calls == 0u);

  TEST_CHECK(os_display_set_power(disp, OS_DISPLAY_POWER_OFF,
                                  OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(!disp_storage.faulted);

  TEST_CHECK(os_display_fb_free(disp, &fb0).code == OS_OK);
  TEST_CHECK(os_display_close(disp, OS_DEADLINE_MS(100)).code == OS_OK);
  os_display_family_reset();
  os_pwm_family_reset();
  os_dma_reset();
  return 0;
}

int main(void)
{
  if (test_write_domains_and_dirty_coalescing() != 0)
    {
      return 1;
    }

  if (test_mailbox_preloaded_backlight_and_lifecycle() != 0)
    {
      return 1;
    }

  if (test_wrap_nonmultiple_size_and_poweroff_wakeup() != 0)
    {
      return 1;
    }

  if (test_r1a_regressions_and_shared_primitives() != 0)
    {
      return 1;
    }

  if (test_listener_drain_and_close_timeout_preserves_listener() != 0)
    {
      return 1;
    }

  if (test_physical_alias_slot_matching() != 0)
    {
      return 1;
    }

  if (test_overlay_single_layer_and_abi_bounds() != 0)
    {
      return 1;
    }

  if (test_overlay_default_zero_overhead_start() != 0)
    {
      return 1;
    }

  if (test_overlay_atomic_dual_layer_sync_commit() != 0)
    {
      return 1;
    }

  if (test_overlay_l1_only_dynamic_updates() != 0)
    {
      return 1;
    }

  if (test_overlay_disable_and_fb_in_use_uaf_guard() != 0)
    {
      return 1;
    }

  if (test_overlay_async_cross_layer_merge_and_drop() != 0)
    {
      return 1;
    }

  if (test_overlay_shared_surface_and_dedup_cache_clean() != 0)
    {
      return 1;
    }

  if (test_overlay_power_off_preload_rollback_and_l1_standby_resume() != 0)
    {
      return 1;
    }

  if (test_overlay_power_off_close_and_fault_drain_all_layers() != 0)
    {
      return 1;
    }

  if (test_overlay_validate_layer_and_reregister_busy() != 0)
    {
      return 1;
    }

  if (test_overlay_negative_parameter_matrix() != 0)
    {
      return 1;
    }

  if (test_overlay_isr_promotion_failure_cleanup() != 0)
    {
      return 1;
    }

  if (test_w5_display_isr_hooks_vs_family_reset() != 0)
    {
      return 1;
    }

  if (test_w5_display_surface_desc_precedence_and_commit_tls_fault() != 0)
    {
      return 1;
    }

  if (test_b4_display_open_commit_order_fault_snapshot_and_isr_reset() != 0)
    {
      return 1;
    }

  if (test_gb1_stop_scanout_fail_closed() != 0)
    {
      return 1;
    }

  if (test_c16_satisfied_sync_waiter_wins_over_queued_frame2_fault() != 0)
    {
      return 1;
    }

  if (test_d2_p1_startup_async_fault_preserved() != 0)
    {
      return 1;
    }

  printf("typed_display_family: PASS (24 tests)\n");
  return 0;
}
