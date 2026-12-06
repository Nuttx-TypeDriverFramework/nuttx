#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>

#include <stdbool.h>
#include <stddef.h>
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

#define MASTER_GFX  11u
#define CACHE_LINE  32u

static _Alignas(64) uint8_t g_wb_ram[65536];
static _Alignas(64) uint8_t g_ext_ram[65536];
static _Alignas(64) uint8_t g_flash_ro[16384];
static _Alignas(64) uint8_t g_guard_none[4096];
static _Alignas(64) uint8_t g_unreach_ram[4096];
static _Alignas(64) uint8_t g_cacheless_ram[16384];

typedef struct cache_log
{
  uint32_t  clean_calls;
  size_t    clean_bytes;
  uintptr_t last_clean_addr;
  size_t    last_clean_len;
  uint32_t  inv_calls;
  size_t    inv_bytes;
  uintptr_t last_inv_addr;
  size_t    last_inv_len;
  uint32_t  ci_calls;
  size_t    ci_bytes;
  uintptr_t last_ci_addr;
  size_t    last_ci_len;
} cache_log;

static cache_log g_log;

static void reset_log(void)
{
  memset(&g_log, 0, sizeof(g_log));
}

static void sim_clean(uintptr_t addr, size_t len)
{
  g_log.clean_calls++;
  g_log.clean_bytes += len;
  g_log.last_clean_addr = addr;
  g_log.last_clean_len = len;
}

static void sim_inv(uintptr_t addr, size_t len)
{
  g_log.inv_calls++;
  g_log.inv_bytes += len;
  g_log.last_inv_addr = addr;
  g_log.last_inv_len = len;
}

static void sim_ci(uintptr_t addr, size_t len)
{
  g_log.ci_calls++;
  g_log.ci_bytes += len;
  g_log.last_ci_addr = addr;
  g_log.last_ci_len = len;
}

static const os_cache_ops g_cache_ops_full =
{
  .clean = sim_clean,
  .invalidate = sim_inv,
  .clean_invalidate = sim_ci
};

static int setup_wb_topology(void)
{
  static os_memory_window wins[5];
  static os_dma_heap_desc heaps[1];
  os_memory_topology topo;

  os_dma_reset();
  memset(wins, 0, sizeof(wins));
  memset(heaps, 0, sizeof(heaps));
  memset(&topo, 0, sizeof(topo));

  wins[0].name = "WB_HEAP";
  wins[0].cpu_base = (uintptr_t)g_wb_ram;
  wins[0].dma_base = (uintptr_t)g_wb_ram + (uintptr_t)0x10000000u;
  wins[0].size = sizeof(g_wb_ram);
  wins[0].master_mask = UINT64_C(1) << MASTER_GFX;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = CACHE_LINE;

  wins[1].name = "WB_EXT";
  wins[1].cpu_base = (uintptr_t)g_ext_ram;
  wins[1].dma_base = (uintptr_t)g_ext_ram;
  wins[1].size = sizeof(g_ext_ram);
  wins[1].master_mask = UINT64_C(1) << MASTER_GFX;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[1].cache_line_bytes = CACHE_LINE;

  wins[2].name = "FLASH_RO";
  wins[2].cpu_base = (uintptr_t)g_flash_ro;
  wins[2].dma_base = (uintptr_t)g_flash_ro;
  wins[2].size = sizeof(g_flash_ro);
  wins[2].master_mask = UINT64_C(1) << MASTER_GFX;
  wins[2].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
  wins[2].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[2].cache_line_bytes = CACHE_LINE;

  wins[3].name = "GUARD_NONE";
  wins[3].cpu_base = (uintptr_t)g_guard_none;
  wins[3].dma_base = (uintptr_t)g_guard_none;
  wins[3].size = sizeof(g_guard_none);
  wins[3].master_mask = UINT64_C(1) << MASTER_GFX;
  wins[3].access = OS_MEMORY_ACCESS_NONE;
  wins[3].cache_policy = OS_CACHE_POLICY_NONE;
  wins[3].cache_line_bytes = 0u;

  wins[4].name = "UNREACH_RAM";
  wins[4].cpu_base = (uintptr_t)g_unreach_ram;
  wins[4].dma_base = (uintptr_t)g_unreach_ram;
  wins[4].size = sizeof(g_unreach_ram);
  wins[4].master_mask = 0ULL;
  wins[4].access = OS_MEMORY_ACCESS_RW;
  wins[4].cache_policy = OS_CACHE_POLICY_NONE;
  wins[4].cache_line_bytes = 0u;

  heaps[0].name = "wb_heap";
  heaps[0].cpu_base = (uintptr_t)g_wb_ram;
  heaps[0].dma_base = wins[0].dma_base;
  heaps[0].size = sizeof(g_wb_ram);
  heaps[0].master_mask = wins[0].master_mask;
  heaps[0].preference = (uint8_t)OS_DMA_HEAP_ONCHIP_FAST;

  topo.windows = wins;
  topo.window_count = 5u;
  topo.cache_ops = &g_cache_ops_full;
  topo.heaps = heaps;
  topo.heap_count = 1u;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

static bool assert_bands(const os_surface *s,
                         uint16_t c0, uint16_t c1,
                         uint16_t h0, uint16_t h1,
                         uint8_t map_state,
                         bool croppable)
{
  return s->_cpu_dirty_y0 == c0 && s->_cpu_dirty_y1 == c1 &&
         s->_hw_dirty_y0 == h0 && s->_hw_dirty_y1 == h1 &&
         s->_map_state == map_state &&
         s->_cpu_band_croppable == croppable;
}

/* =========================================================================
 * 1. Pixel format metadata, values, natural alignment & struct layout
 * =========================================================================
 */
static int test_pixel_formats_and_align_math(void)
{
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_RGB565 == 1u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_RGB888 == 2u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_XRGB8888 == 3u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_ARGB8888 == 4u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_ARGB1555 == 5u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_ARGB4444 == 6u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_A8 == 7u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_BGR888 == 8u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_XBGR8888 == 9u);
  TEST_CHECK((uint32_t)OS_PIXEL_FMT_ABGR8888 == 10u);

  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_A8) == 1u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_RGB565) == 2u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_ARGB1555) == 2u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_ARGB4444) == 2u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_RGB888) == 3u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_BGR888) == 3u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_XRGB8888) == 4u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_ARGB8888) == 4u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_XBGR8888) == 4u);
  TEST_CHECK(os_pixel_format_bpp(OS_PIXEL_FMT_ABGR8888) == 4u);
  TEST_CHECK(os_pixel_format_bpp((os_pixel_format)0u) == 0u);
  TEST_CHECK(os_pixel_format_bpp((os_pixel_format)11u) == 0u);

  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_A8) == 1u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_RGB888) == 1u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_BGR888) == 1u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_RGB565) == 2u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_ARGB1555) == 2u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_ARGB4444) == 2u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_XRGB8888) == 4u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_ARGB8888) == 4u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_XBGR8888) == 4u);
  TEST_CHECK(os_pixel_format_natural_align(OS_PIXEL_FMT_ABGR8888) == 4u);
  TEST_CHECK(os_pixel_format_natural_align((os_pixel_format)0u) == 0u);

  TEST_CHECK(os_pixel_format_has_alpha(OS_PIXEL_FMT_ARGB8888));
  TEST_CHECK(os_pixel_format_has_alpha(OS_PIXEL_FMT_ABGR8888));
  TEST_CHECK(os_pixel_format_has_alpha(OS_PIXEL_FMT_ARGB1555));
  TEST_CHECK(os_pixel_format_has_alpha(OS_PIXEL_FMT_ARGB4444));
  TEST_CHECK(os_pixel_format_has_alpha(OS_PIXEL_FMT_A8));
  TEST_CHECK(!os_pixel_format_has_alpha(OS_PIXEL_FMT_RGB565));
  TEST_CHECK(!os_pixel_format_has_alpha(OS_PIXEL_FMT_RGB888));
  TEST_CHECK(!os_pixel_format_has_alpha(OS_PIXEL_FMT_XRGB8888));
  TEST_CHECK(!os_pixel_format_has_alpha(OS_PIXEL_FMT_BGR888));
  TEST_CHECK(!os_pixel_format_has_alpha(OS_PIXEL_FMT_XBGR8888));

  TEST_CHECK(os_pixel_format_is_alpha_only(OS_PIXEL_FMT_A8));
  TEST_CHECK(!os_pixel_format_is_alpha_only(OS_PIXEL_FMT_ARGB8888));

  TEST_CHECK(os_pixel_format_is_bgr(OS_PIXEL_FMT_BGR888));
  TEST_CHECK(os_pixel_format_is_bgr(OS_PIXEL_FMT_XBGR8888));
  TEST_CHECK(os_pixel_format_is_bgr(OS_PIXEL_FMT_ABGR8888));
  TEST_CHECK(!os_pixel_format_is_bgr(OS_PIXEL_FMT_RGB888));
  TEST_CHECK(!os_pixel_format_is_bgr(OS_PIXEL_FMT_ARGB8888));

  TEST_CHECK(OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) == (UINT32_C(1) << 1));
  TEST_CHECK(OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ABGR8888) == (UINT32_C(1) << 10));
  TEST_CHECK(os_surface_domain_get(NULL) == OS_SURFACE_DOMAIN_CLEAN);
  TEST_CHECK(os_surface_cpu_addr_uptr(NULL) == 0u);

  os_dma_reset();
  TEST_CHECK(os_surface_effective_align(0u) == 1u);
  TEST_CHECK(os_surface_effective_align(1u) == 1u);
  TEST_CHECK(os_surface_effective_align(3u) == 4u);
  TEST_CHECK(os_surface_effective_align(48u) == 64u);
  TEST_CHECK(os_surface_effective_align(UINT32_C(0x80000001)) == 0u);
  return 0;
}

/* =========================================================================
 * 2. All 22 State-Machine Transitions + Case A & Case B
 * =========================================================================
 */
static int test_all_22_transitions(void)
{
  const os_surface_spec spec = { 32u, 600u, OS_PIXEL_FMT_A8 };
  const uint32_t stride = 32u;
  os_surface s;
  os_surface s_wrap;
  os_surface s_flash;
  os_surface s_ram_ro;
  uint8_t *rw = NULL;
  const uint8_t *ro = NULL;
  os_rect r;

  TEST_CHECK(setup_wb_topology() == 0);
  TEST_CHECK(os_surface_effective_align(1u) == CACHE_LINE);
  TEST_CHECK(os_surface_effective_align(64u) == 64u);

  /* #1: alloc_for_master reuses os_dma_alloc single clean -> (empty, empty, NONE, F) */
  reset_log();
  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &spec, 0u, OS_DOMAIN_CORE,
                                         &s).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.inv_calls == 0u && g_log.ci_calls == 0u);
  TEST_CHECK(s.stride_bytes == stride && s.size_bytes == stride * 600u);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_CLEAN);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #2: wrap_for_master enforces RW, initializes lazy ([0, h), empty, NONE, F) */
  reset_log();
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_flash_ro,
                                        stride * 64u, stride,
                                        &(os_surface_spec){ 32u, 64u, OS_PIXEL_FMT_A8 },
                                        0u, OS_DOMAIN_CORE,
                                        &s_wrap).code == OS_PERMISSION_DENIED);
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_ext_ram,
                                        stride * 600u, stride, &spec,
                                        0u, OS_DOMAIN_CORE,
                                        &s_wrap).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&s_wrap) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  TEST_CHECK(assert_bands(&s_wrap, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));
  TEST_CHECK(os_surface_free(&s_wrap).code == OS_OK);

  /* #3: wrap_ro(Flash/XIP) -> permanent CLEAN */
  reset_log();
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro, 32u * 64u, 32u,
                                &(os_surface_spec){ 32u, 64u, OS_PIXEL_FMT_A8 },
                                &s_flash).code == OS_OK);
  TEST_CHECK(os_surface_domain_get(&s_flash) == OS_SURFACE_DOMAIN_CLEAN);
  TEST_CHECK(assert_bands(&s_flash, 0u, 0u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));
  TEST_CHECK(os_surface_prepare_hw_read(&s_flash, 0u, 64u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u);
  TEST_CHECK(os_surface_free(&s_flash).code == OS_OK);

  /* #4: wrap_ro(RAM) -> lazy CPU_DIRTY, first HW read cleans once -> CLEAN */
  reset_log();
  TEST_CHECK(os_surface_wrap_ro(g_ext_ram, 32u * 64u, 32u,
                                &(os_surface_spec){ 32u, 64u, OS_PIXEL_FMT_A8 },
                                &s_ram_ro).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&s_ram_ro) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  TEST_CHECK(assert_bands(&s_ram_ro, 0u, 64u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));
  TEST_CHECK(os_surface_prepare_hw_read(&s_ram_ro, 4u, 8u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 32u * 64u);
  TEST_CHECK(os_surface_domain_get(&s_ram_ro) == OS_SURFACE_DOMAIN_CLEAN);
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_read(&s_ram_ro, 0u, 64u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u);
  TEST_CHECK(os_surface_free(&s_ram_ro).code == OS_OK);

  /* #5: CPU -> GFX2D(src) disjoint (0 B) vs overlapping (CLEAN(C)) */
  r = (os_rect){ 0u, 10u, 32u, 10u };
  TEST_CHECK(os_surface_map_cpu_rect(&s, r, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_read(&s, 20u, 30u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u);
  TEST_CHECK(assert_bands(&s, 10u, 20u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));
  TEST_CHECK(os_surface_prepare_hw_read(&s, 15u, 25u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u &&
             g_log.last_clean_addr == (uintptr_t)s._addr.rw + 10u * stride &&
             g_log.last_clean_len == 10u * stride);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_CLEAN);

  /* #6: CPU[10..20) -> HW dst[100..120) -> MIXED with 0 B sync */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 10u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_write(&s, 100u, 120u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u && g_log.inv_calls == 0u && g_log.ci_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_MIXED);
  TEST_CHECK(assert_bands(&s, 10u, 20u, 100u, 120u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #7: Follow-up HW dst[0..5) -> union [0,120) overlaps C=[10,20) -> CLEAN_INVALIDATE([10,20)) */
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_write(&s, 0u, 5u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.ci_calls == 1u &&
             g_log.last_ci_addr == (uintptr_t)s._addr.rw + 10u * stride &&
             g_log.last_ci_len == 10u * stride);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_HW_DIRTY);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 0u, 120u, OS_SURFACE_MAP_STATE_NONE, false));

  /* Reset to CLEAN */
  TEST_CHECK(os_surface_sync_for_cpu_read(&s, 0u, 120u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_CLEAN);

  /* #8: Same-row mixed: CPU[15] -> HW[15] -> CLEAN_INVALIDATE([15,16)) */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 15u, 16u, 1u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_write(&s, 15u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.ci_calls == 1u &&
             g_log.last_ci_addr == (uintptr_t)s._addr.rw + 15u * stride &&
             g_log.last_ci_len == 1u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 15u, 16u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #9: map_cpu_rect([10..20)) disjoint from H=[100..120) -> 0 B invalidate */
  TEST_CHECK(os_surface_sync_for_cpu_read(&s, 0u, 600u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_write(&s, 100u, 120u, OS_DOMAIN_CORE).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 10u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(rw == s._addr.rw);
  TEST_CHECK(g_log.inv_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_MIXED);
  TEST_CHECK(assert_bands(&s, 10u, 20u, 100u, 120u, OS_SURFACE_MAP_STATE_RW, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* #11 (Case A): C=[10,20), H=[100,120) + map_cpu_rect([150,160)) -> full INVALIDATE([100,120)) */
  reset_log();
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 150u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 1u && g_log.ci_calls == 0u &&
             g_log.last_inv_addr == (uintptr_t)s._addr.rw + 100u * stride &&
             g_log.last_inv_len == 20u * stride);
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  TEST_CHECK(assert_bands(&s, 10u, 160u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* #10: map_cpu_rect([110..130)) partially overlapping H=[100..120) -> full INVALIDATE([100,120)) */
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_write(&s, 100u, 120u, OS_DOMAIN_CORE).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 110u, 32u, 20u }, &rw).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 1u &&
             g_log.last_inv_addr == (uintptr_t)s._addr.rw + 100u * stride &&
             g_log.last_inv_len == 20u * stride);
  TEST_CHECK(assert_bands(&s, 110u, 130u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* Case B: H=[10,20), C=[100,120) + prepare_hw_write([150,160)) -> CLEAN_INVALIDATE([100,120)) only */
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_write(&s, 10u, 20u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 100u, 32u, 20u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(assert_bands(&s, 100u, 120u, 10u, 20u, OS_SURFACE_MAP_STATE_NONE, false));
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_write(&s, 150u, 160u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.ci_calls == 1u && g_log.inv_calls == 0u && g_log.clean_calls == 0u &&
             g_log.last_ci_addr == (uintptr_t)s._addr.rw + 100u * stride &&
             g_log.last_ci_len == 20u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 10u, 160u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #12: map_cpu_rect([0,10)) + map_cpu_rect([590,600)) -> full-height C, croppable=false */
  TEST_CHECK(os_surface_sync_for_cpu_read(&s, 0u, 600u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 0u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 590u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(assert_bands(&s, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));
  r = (os_rect){ 0u, 0u, 32u, 10u };
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &r, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 600u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 0u, 0u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #13: map_cpu(RW) from HW_DIRTY -> INVALIDATE(H), ([0,h), empty, RW, T) */
  TEST_CHECK(os_surface_prepare_hw_write(&s, 40u, 60u, OS_DOMAIN_CORE).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 1u &&
             g_log.last_inv_addr == (uintptr_t)s._addr.rw + 40u * stride &&
             g_log.last_inv_len == 20u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, true));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);

  /* #14: map_cpu(RW) with pre-existing croppable=F band inherits crop=F */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 10u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 0u);
  TEST_CHECK(assert_bands(&s, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);

  /* #15: map_cpu(WRITE_DISCARD) skips INVALIDATE(H), clears H, sets crop=T */
  TEST_CHECK(os_surface_prepare_hw_write(&s, 40u, 80u, OS_DOMAIN_CORE).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_WRITE_DISCARD, &rw).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 0u);
  TEST_CHECK(assert_bands(&s, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, true));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);

  /* #16: HW dst -> HW dst -> HW src (0 B sync, union H) */
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_write(&s, 20u, 40u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_write(&s, 50u, 70u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_read(&s, 20u, 70u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u && g_log.inv_calls == 0u && g_log.ci_calls == 0u);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 20u, 70u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #17: HW_DIRTY -> clean_cpu_band -> 0 B sync, preserves H */
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u && g_log.inv_calls == 0u);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 20u, 70u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #18: MIXED -> clean_cpu_band cleans C only, preserves H */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 200u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u &&
             g_log.last_clean_addr == (uintptr_t)s._addr.rw + 200u * stride &&
             g_log.last_clean_len == 10u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 20u, 70u, OS_SURFACE_MAP_STATE_NONE, false));

  /* #19 (R2-P3-2): sync_for_cpu_read checks [y0,y1) overlap & invalidates even when _map_state == RW! */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 200u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(assert_bands(&s, 200u, 210u, 20u, 70u, OS_SURFACE_MAP_STATE_RW, false));
  /* Disjoint query [0, 20) -> 0 B invalidate, H preserved */
  reset_log();
  TEST_CHECK(os_surface_sync_for_cpu_read(&s, 0u, 20u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 0u);
  TEST_CHECK(assert_bands(&s, 200u, 210u, 20u, 70u, OS_SURFACE_MAP_STATE_RW, false));
  /* Overlapping query [65, 80) while _map_state == RW -> full INVALIDATE([20, 70)), C preserved! */
  reset_log();
  TEST_CHECK(os_surface_sync_for_cpu_read(&s, 65u, 80u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.inv_calls == 1u &&
             g_log.last_inv_addr == (uintptr_t)s._addr.rw + 20u * stride &&
             g_log.last_inv_len == 50u * stride);
  TEST_CHECK(assert_bands(&s, 200u, 210u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, false));

  /* #22 (RW part): RW map blocks both prepare_hw_read and prepare_hw_write */
  TEST_CHECK(os_surface_prepare_hw_read(&s, 0u, 10u, OS_DOMAIN_CORE).code == OS_BUSY);
  TEST_CHECK(os_surface_prepare_hw_write(&s, 0u, 10u, OS_DOMAIN_CORE).code == OS_BUSY);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* #20: map_cpu_ro() invalidates H while preserving C and croppable */
  TEST_CHECK(os_surface_prepare_hw_write(&s, 10u, 30u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(assert_bands(&s, 200u, 210u, 10u, 30u, OS_SURFACE_MAP_STATE_NONE, false));
  reset_log();
  TEST_CHECK(os_surface_map_cpu_ro(&s, &ro).code == OS_OK);
  TEST_CHECK(ro == s._addr.rw);
  TEST_CHECK(g_log.inv_calls == 1u &&
             g_log.last_inv_addr == (uintptr_t)s._addr.rw + 10u * stride &&
             g_log.last_inv_len == 20u * stride);
  TEST_CHECK(assert_bands(&s, 200u, 210u, 0u, 0u, OS_SURFACE_MAP_STATE_RO, false));

  /* Nested map_cpu_ro() -> OS_BUSY (OS_DOMAIN_CORE) */
  {
    const uint8_t *ro2 = NULL;
    os_result res = os_surface_map_cpu_ro(&s, &ro2);
    TEST_CHECK(res.code == OS_BUSY && res.domain == OS_DOMAIN_CORE && ro2 == NULL);
  }

  /* #22 (RO part): RO map rejects prepare_hw_write */
  TEST_CHECK(os_surface_prepare_hw_write(&s, 0u, 10u, OS_DOMAIN_CORE).code == OS_BUSY);

  /* #21: RO map ALLOWS prepare_hw_read; disjoint -> 0 B, overlapping C -> CLEAN(C) */
  reset_log();
  TEST_CHECK(os_surface_prepare_hw_read(&s, 0u, 100u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 0u);
  TEST_CHECK(assert_bands(&s, 200u, 210u, 0u, 0u, OS_SURFACE_MAP_STATE_RO, false));

  TEST_CHECK(os_surface_prepare_hw_read(&s, 205u, 220u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u &&
             g_log.last_clean_addr == (uintptr_t)s._addr.rw + 200u * stride &&
             g_log.last_clean_len == 10u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 0u, 0u, 0u, OS_SURFACE_MAP_STATE_RO, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  TEST_CHECK(os_surface_free(&s).code == OS_OK);
  os_dma_reset();
  return 0;
}

/* =========================================================================
 * 3. All 12 _cpu_band_croppable Combinations
 * =========================================================================
 */
static int test_12_croppable_combinations(void)
{
  const os_surface_spec spec = { 32u, 600u, OS_PIXEL_FMT_A8 };
  const uint32_t stride = 32u;
  const os_rect partial = { 0u, 4u, 32u, 6u };
  os_surface s;
  uint8_t *rw = NULL;
  const uint8_t *ro = NULL;

  TEST_CHECK(setup_wb_topology() == 0);

  /* Combo 1: alloc -> crop=F */
  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &spec, 0u, OS_DOMAIN_CORE,
                                         &s).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);

  /* Combo 2: CLEAN -> map_cpu(RW) -> crop=T; partial clean crops to 6 rows */
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw).code == OS_OK);
  TEST_CHECK(s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &partial, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 6u * stride && !s._cpu_band_croppable);

  /* Combo 3: CLEAN -> map_cpu(WRITE_DISCARD) -> crop=T */
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_WRITE_DISCARD, &rw).code == OS_OK);
  TEST_CHECK(s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* Combo 4: CPU_DIRTY(crop=T) -> map_cpu(RW) -> inherits crop=T */
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw).code == OS_OK);
  TEST_CHECK(s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* Combo 5: CPU_DIRTY(crop=T) -> map_cpu_ro() -> preserves crop=T */
  TEST_CHECK(os_surface_map_cpu_ro(&s, &ro).code == OS_OK);
  TEST_CHECK(s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);

  /* Combo 6: CPU_DIRTY(crop=T) -> map_cpu_rect() -> drops crop to F! */
  TEST_CHECK(os_surface_map_cpu_rect(&s, partial, &rw).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &partial, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 600u * stride);

  /* Combo 7: map_cpu_rect -> map_cpu(WRITE_DISCARD) -> inherits crop=F */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 100u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_WRITE_DISCARD, &rw).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);

  /* Combo 8: map_cpu_rect([0,10)) + map_cpu_rect([590,600)) full-height swallow -> crop=F */
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 0u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 590u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);
  /* Combo 9: persistent RW with crop=F cleans full C (not partial) and keeps RW + crop=F */
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &partial, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 600u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);

  /* Combo 10: persistent RW with crop=T cleans only partial rect and keeps crop=T */
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &partial, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 6u * stride);
  TEST_CHECK(assert_bands(&s, 0u, 600u, 0u, 0u, OS_SURFACE_MAP_STATE_RW, true));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);

  /* Combo 11: MIXED + RW (via map_cpu_rect) cleans only C band [10,20), keeps H=[200,220) */
  TEST_CHECK(os_surface_prepare_hw_write(&s, 200u, 220u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 10u, 32u, 10u }, &rw).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &partial, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u &&
             g_log.last_clean_addr == (uintptr_t)s._addr.rw + 10u * stride &&
             g_log.last_clean_len == 10u * stride);
  TEST_CHECK(assert_bands(&s, 10u, 20u, 200u, 220u, OS_SURFACE_MAP_STATE_RW, false));
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  /* Combo 12: wrap_rw -> map_cpu(RW) inherits crop=F -> partial clean forces full frame */
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_ext_ram,
                                        stride * 600u, stride, &spec,
                                        0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);
  TEST_CHECK(os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw).code == OS_OK);
  TEST_CHECK(!s._cpu_band_croppable);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  reset_log();
  TEST_CHECK(os_surface_clean_cpu_band(&s, &partial, 1u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u && g_log.clean_bytes == 600u * stride);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  os_dma_reset();
  return 0;
}

/* =========================================================================
 * 4. wrap_ro() Hardening, Tight A8 stride=13, Ownership & Error Domains
 * =========================================================================
 */
static int test_wrap_ro_and_ownership_guards(void)
{
  const os_surface_spec spec = { 32u, 16u, OS_PIXEL_FMT_A8 };
  const os_surface_spec glyph_spec = { 13u, 17u, OS_PIXEL_FMT_A8 };
  os_surface s;
  os_dma_heap_info hinfo;
  uint8_t *rw = NULL;
  const uint8_t *ro = NULL;
  os_result res;

  TEST_CHECK(setup_wb_topology() == 0);

  /* Unmapped wild pointer rejected */
  res = os_surface_wrap_ro((const uint8_t *)(uintptr_t)0xDEAD0000u,
                           32u * 16u, 32u, &spec, &s);
  TEST_CHECK(res.code == OS_DMA_UNREACHABLE);

  /* OS_MEMORY_ACCESS_NONE guard window rejected */
  res = os_surface_wrap_ro(g_guard_none, 32u * 16u, 32u, &spec, &s);
  TEST_CHECK(res.code == OS_PERMISSION_DENIED);

  /* Overflows & invalid arguments -> OS_DOMAIN_CORE */
  res = os_surface_wrap_ro(g_flash_ro, 32u * 16u, 0x20000000u,
                           &(os_surface_spec){ 16u, 16u, OS_PIXEL_FMT_A8 }, &s);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.domain == OS_DOMAIN_CORE);

  res = os_surface_wrap_ro(g_flash_ro, 32u * 16u - 1u, 32u, &spec, &s);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.domain == OS_DOMAIN_CORE);

  res = os_surface_wrap_ro(g_flash_ro, 32u * 16u, 31u, &spec, &s);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.domain == OS_DOMAIN_CORE);

  res = os_surface_wrap_ro((const uint8_t *)(uintptr_t)(UINTPTR_MAX - 8u),
                           64u, 32u, &(os_surface_spec){ 32u, 2u, OS_PIXEL_FMT_A8 }, &s);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.domain == OS_DOMAIN_CORE);

  res = os_surface_wrap_ro(g_flash_ro, 32u * 16u, 32u,
                           &(os_surface_spec){ 16u, 16u, (os_pixel_format)99u }, &s);
  TEST_CHECK(res.code == OS_UNSUPPORTED && res.domain == OS_DOMAIN_CORE);

  /* Tight unaligned FreeType A8 glyph (width=13, stride=13, offset +3 in RAM) */
  reset_log();
  TEST_CHECK(os_surface_wrap_ro(g_ext_ram + 3u, 13u * 17u, 13u,
                                &glyph_spec, &s).code == OS_OK);
  TEST_CHECK((s.flags & (OS_SURFACE_EXTERNAL | OS_SURFACE_READ_ONLY)) ==
             (OS_SURFACE_EXTERNAL | OS_SURFACE_READ_ONLY));
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  /* map_cpu / map_cpu_rect rejected on READ_ONLY with OS_PERMISSION_DENIED (OS_DOMAIN_CORE) */
  res = os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw);
  TEST_CHECK(res.code == OS_PERMISSION_DENIED && res.domain == OS_DOMAIN_CORE && rw == NULL);
  res = os_surface_map_cpu_rect(&s, (os_rect){ 0u, 0u, 4u, 4u }, &rw);
  TEST_CHECK(res.code == OS_PERMISSION_DENIED && res.domain == OS_DOMAIN_CORE && rw == NULL);
  /* map_cpu_ro succeeds */
  TEST_CHECK(os_surface_map_cpu_ro(&s, &ro).code == OS_OK && ro == g_ext_ram + 3u);
  /* prepare_hw_read rounds CLEAN outward safely even for stride=13 */
  TEST_CHECK(os_surface_prepare_hw_read(&s, 0u, 17u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(g_log.clean_calls == 1u);
  TEST_CHECK((g_log.last_clean_addr % CACHE_LINE) == 0u);
  TEST_CHECK((g_log.last_clean_len % CACHE_LINE) == 0u);
  TEST_CHECK(g_log.last_clean_addr <= (uintptr_t)(g_ext_ram + 3u));
  TEST_CHECK(g_log.last_clean_addr + g_log.last_clean_len >=
             (uintptr_t)(g_ext_ram + 3u + 13u * 17u));
  TEST_CHECK(os_surface_domain_get(&s) == OS_SURFACE_DOMAIN_CLEAN);
  /* Cannot free while mapped RO */
  res = os_surface_free(&s);
  TEST_CHECK(res.code == OS_BUSY && res.domain == OS_DOMAIN_CORE);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  /* Unmap when already unmapped -> OS_INVALID_ARGUMENT (OS_DOMAIN_CORE) */
  res = os_surface_unmap_cpu(&s);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.domain == OS_DOMAIN_CORE);
  /* External free zeroes descriptor without calling os_dma_free() */
  TEST_CHECK(os_surface_free(&s).code == OS_OK);
  TEST_CHECK(os_surface_cpu_addr_uptr(&s) == 0u && s.size_bytes == 0u);

  /* OS_SURFACE_DEVICE_MANAGED rejected by os_surface_free(), freed by internal helper */
  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &spec,
                                         (uint8_t)OS_SURFACE_DEVICE_MANAGED,
                                         OS_DOMAIN_DISPLAY, &s).code == OS_OK);
  res = os_surface_free(&s);
  TEST_CHECK(res.code == OS_BUSY && res.domain == OS_DOMAIN_CORE);
  TEST_CHECK(os_surface_cpu_addr_uptr(&s) != 0u);
  TEST_CHECK(os_surface_free_internal(&s, OS_DOMAIN_DISPLAY).code == OS_OK);
  TEST_CHECK(os_surface_cpu_addr_uptr(&s) == 0u);

  /* Verify heap leak-free */
  memset(&hinfo, 0, sizeof(hinfo));
  TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK);
  TEST_CHECK(hinfo.alloc_count == 0u);

  /* Double free on zeroed surface -> OS_INVALID_ARGUMENT (OS_DOMAIN_CORE) */
  res = os_surface_free(&s);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.domain == OS_DOMAIN_CORE);

  /* Unreachable RAM rejected by wrap_for_master */
  res = os_surface_wrap_for_master(MASTER_GFX, 1u, g_unreach_ram,
                                   32u * 16u, 32u, &spec, 0u, OS_DOMAIN_CORE, &s);
  TEST_CHECK(res.code == OS_DMA_UNREACHABLE);

  os_dma_reset();
  return 0;
}

/* =========================================================================
 * 5. Sync Failure Zero-Side-Effect Rollback
 * =========================================================================
 */
static int test_sync_error_preserves_bands(void)
{
  const os_surface_spec spec = { 32u, 16u, OS_PIXEL_FMT_A8 };
  os_surface s;
  uint8_t *rw = NULL;
  const uint8_t *ro = NULL;
  os_result res;

  TEST_CHECK(setup_wb_topology() == 0);
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_ext_ram,
                                        32u * 16u, 32u, &spec, 0u,
                                        OS_DOMAIN_CORE, &s).code == OS_OK);
  /* Prepare clean state, then set MIXED: C=[2,4), H=[8,10) */
  TEST_CHECK(os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu_rect(&s, (os_rect){ 0u, 2u, 32u, 2u }, &rw).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&s).code == OS_OK);
  TEST_CHECK(os_surface_prepare_hw_write(&s, 8u, 10u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  /* Raise live cache_line_bytes to 128 so 2*32=64B INVALIDATE fails OS_ALIGNMENT_ERROR */
  TEST_CHECK(os_dma_update_window_policy((uintptr_t)g_ext_ram, sizeof(g_ext_ram),
                                         OS_MEMORY_ACCESS_RW,
                                         OS_CACHE_POLICY_WRITE_BACK,
                                         128u).code == OS_OK);

  res = os_surface_sync_for_cpu_read(&s, 8u, 10u, OS_DOMAIN_CORE);
  TEST_CHECK(res.code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  res = os_surface_map_cpu(&s, OS_SURFACE_MAP_READ_WRITE, &rw);
  TEST_CHECK(res.code == OS_ALIGNMENT_ERROR && rw == NULL);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  res = os_surface_map_cpu_rect(&s, (os_rect){ 0u, 12u, 32u, 2u }, &rw);
  TEST_CHECK(res.code == OS_ALIGNMENT_ERROR && rw == NULL);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  res = os_surface_map_cpu_ro(&s, &ro);
  TEST_CHECK(res.code == OS_ALIGNMENT_ERROR && ro == NULL);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  /* Reset topology so CLEAN / CLEAN_INVALIDATE fail with OS_UNAVAILABLE */
  os_dma_reset();

  res = os_surface_prepare_hw_write(&s, 0u, 12u, OS_DOMAIN_CORE);
  TEST_CHECK(res.code == OS_UNAVAILABLE);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  res = os_surface_prepare_hw_read(&s, 2u, 4u, OS_DOMAIN_CORE);
  TEST_CHECK(res.code == OS_UNAVAILABLE);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  res = os_surface_clean_cpu_band(&s, NULL, 0u, 16u, OS_DOMAIN_CORE);
  TEST_CHECK(res.code == OS_UNAVAILABLE);
  TEST_CHECK(assert_bands(&s, 2u, 4u, 8u, 10u, OS_SURFACE_MAP_STATE_NONE, false));

  TEST_CHECK(os_surface_free(&s).code == OS_OK);
  return 0;
}

/* =========================================================================
 * 6. Cacheless Window Natural Alignment Enforcement (A2-R2-P2-1)
 * =========================================================================
 */
static int test_cacheless_natural_alignment(void)
{
  static os_memory_window wins[1];
  static os_dma_heap_desc heaps[1];
  os_memory_topology topo;
  os_surface s;

  os_dma_reset();
  memset(wins, 0, sizeof(wins));
  memset(heaps, 0, sizeof(heaps));
  memset(&topo, 0, sizeof(topo));

  wins[0].name = "CACHELESS_RAM";
  wins[0].cpu_base = (uintptr_t)g_cacheless_ram;
  wins[0].dma_base = (uintptr_t)g_cacheless_ram;
  wins[0].size = sizeof(g_cacheless_ram);
  wins[0].master_mask = UINT64_C(1) << MASTER_GFX;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_NONE;
  wins[0].cache_line_bytes = 0u;

  heaps[0].name = "cl_heap";
  heaps[0].cpu_base = (uintptr_t)g_cacheless_ram;
  heaps[0].dma_base = (uintptr_t)g_cacheless_ram;
  heaps[0].size = sizeof(g_cacheless_ram);
  heaps[0].master_mask = wins[0].master_mask;
  heaps[0].preference = (uint8_t)OS_DMA_HEAP_ONCHIP_FAST;

  topo.windows = wins;
  topo.window_count = 1u;
  topo.heaps = heaps;
  topo.heap_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  TEST_CHECK(os_dma_cache_line_bytes() == 1u);
  TEST_CHECK(os_surface_effective_align(1u) == 1u);

  /* alloc_for_master keeps 1B stride for A8/RGB888/BGR888, 2B for 16-bpp, 4B for 32-bpp */
  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_A8 },
                                         0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(s.stride_bytes == 5u);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_RGB888 },
                                         0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(s.stride_bytes == 15u);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_BGR888 },
                                         0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(s.stride_bytes == 15u);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_RGB565 },
                                         0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(s.stride_bytes == 10u && (s.stride_bytes % 2u) == 0u &&
             ((uintptr_t)s._addr.rw % 2u) == 0u);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  TEST_CHECK(os_surface_alloc_for_master(MASTER_GFX, OS_DMA_ALLOC_FAST, 1u,
                                         &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_ARGB8888 },
                                         0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(s.stride_bytes == 20u && (s.stride_bytes % 4u) == 0u &&
             ((uintptr_t)s._addr.rw % 4u) == 0u);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  /* wrap_for_master enforces natural align on BOTH base address AND stride_bytes */
  /* 1 B formats allow odd addr + odd stride */
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 1u,
                                        13u * 4u, 13u,
                                        &(os_surface_spec){ 13u, 4u, OS_PIXEL_FMT_A8 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 1u,
                                        15u * 4u, 15u,
                                        &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_RGB888 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  /* 16-bpp (RGB565): odd addr or odd stride -> OS_ALIGNMENT_ERROR; 2B aligned -> OS_OK */
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 1u,
                                        10u * 4u, 10u,
                                        &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_RGB565 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 2u,
                                        11u * 4u, 11u,
                                        &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_RGB565 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 2u,
                                        10u * 4u, 10u,
                                        &(os_surface_spec){ 5u, 4u, OS_PIXEL_FMT_RGB565 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  /* 32-bpp (ARGB8888): +2 addr or +2 stride -> OS_ALIGNMENT_ERROR; 4B aligned -> OS_OK */
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 2u,
                                        16u * 4u, 16u,
                                        &(os_surface_spec){ 4u, 4u, OS_PIXEL_FMT_ARGB8888 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 4u,
                                        18u * 4u, 18u,
                                        &(os_surface_spec){ 4u, 4u, OS_PIXEL_FMT_ARGB8888 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_surface_wrap_for_master(MASTER_GFX, 1u, g_cacheless_ram + 4u,
                                        16u * 4u, 16u,
                                        &(os_surface_spec){ 4u, 4u, OS_PIXEL_FMT_ARGB8888 },
                                        0u, OS_DOMAIN_CORE, &s).code == OS_OK);
  TEST_CHECK(os_surface_free(&s).code == OS_OK);

  os_dma_reset();
  return 0;
}

int main(void)
{
  if (test_pixel_formats_and_align_math() != 0)
    {
      return 1;
    }

  if (test_all_22_transitions() != 0)
    {
      return 1;
    }

  if (test_12_croppable_combinations() != 0)
    {
      return 1;
    }

  if (test_wrap_ro_and_ownership_guards() != 0)
    {
      return 1;
    }

  if (test_sync_error_preserves_bands() != 0)
    {
      return 1;
    }

  if (test_cacheless_natural_alignment() != 0)
    {
      return 1;
    }

  printf("typed_surface: PASS\n");
  return 0;
}
