#include <nuttx/typed/dma.h>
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

#define MASTER_DMA1 2u
#define MASTER_DMA2 3u
#define MASTER_BDMA 4u

#define CACHE_LINE  32u
#define AXI_SIZE    8192u
/* Carve the last 512B [7680..8192) of WB AXI_SRAM as a 4x128B Cacheable bounce pool! */
#define AXI_BOUNCE_OFFSET 7680u

/* Simulated STM32H7 All-Cacheable memory domains on Host (ADR-005):
 * - DTCM:     CPU-only (master_mask = 0), RW, NONE
 * - AXI_SRAM: DMA1|DMA2 reachable, RW, WRITE_BACK (32B cache line)
 *   Includes true split CPU-cache vs bus-backing-RAM simulation AND hosts
 *   the 4x128B Cacheable bounce pool at [AXI_BOUNCE_OFFSET..AXI_SIZE)!
 * - D2_WT:    DMA1|DMA2 reachable, RW, WRITE_THROUGH (32B cache line)
 * - D3_WB:    BDMA-only reachable, RW, NONE (bounce pool for BDMA)
 * - FLASH_RO: DMA1|DMA2 reachable (BDMA NOT reachable!), READ-ONLY, NONE
 */
static _Alignas(64) uint8_t g_dtcm_cpu[2048];
static _Alignas(64) uint8_t g_axi_cpu_cache[AXI_SIZE];
static _Alignas(64) uint8_t g_axi_bus_ram[AXI_SIZE];
static _Alignas(64) uint8_t g_d2_wt_ram[1024];
static _Alignas(64) uint8_t g_d3_pool_buf[2u * 128u];
static _Alignas(64) uint8_t g_flash_ro[1024];

static uint32_t g_clean_calls;
static uint32_t g_invalidate_calls;
static uint32_t g_clean_invalidate_calls;

/* Simulates ARMv7-M SCB_CleanDCache_by_Addr: flushes full 32B cache lines
 * from CPU cache view to physical bus RAM without clobbering CPU state.
 */
static void sim_cache_clean(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_axi_cpu_cache;
  g_clean_calls++;

  if (addr >= base && addr + len <= base + AXI_SIZE)
    {
      uintptr_t start = (addr - base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - base) + len + (CACHE_LINE - 1u)) & ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_axi_bus_ram + start, g_axi_cpu_cache + start, (size_t)(end - start));
    }
}

/* Simulates ARMv7-M SCB_InvalidateDCache_by_Addr: discards ALL dirty CPU bytes
 * in every touched 32B cache line and reloads from physical bus RAM!
 * If dma.c ever invalidates an unaligned cache line, dirty CPU canary bytes in
 * g_axi_cpu_cache get overwritten by stale g_axi_bus_ram bytes and fail!
 */
static void sim_cache_invalidate(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_axi_cpu_cache;
  g_invalidate_calls++;

  if (addr >= base && addr + len <= base + AXI_SIZE)
    {
      uintptr_t start = (addr - base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - base) + len + (CACHE_LINE - 1u)) & ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_axi_cpu_cache + start, g_axi_bus_ram + start, (size_t)(end - start));
    }
}

static void sim_cache_clean_invalidate(uintptr_t addr, size_t len)
{
  g_clean_invalidate_calls++;
  sim_cache_clean(addr, len);
  sim_cache_invalidate(addr, len);
}

static uint8_t *resolve_bus_backing_ptr(uintptr_t bus_addr)
{
  uintptr_t axi_cpu = (uintptr_t)g_axi_cpu_cache;
  uintptr_t axi_dma = axi_cpu + (uintptr_t)0x10000000u;

  if (bus_addr >= axi_dma && bus_addr < axi_dma + AXI_SIZE)
    {
      return g_axi_bus_ram + (bus_addr - axi_dma);
    }

  return (uint8_t *)bus_addr;
}

static const os_cache_ops g_sim_cache_ops =
{
  .clean = sim_cache_clean,
  .invalidate = sim_cache_invalidate,
  .clean_invalidate = sim_cache_clean_invalidate
};

int main(void)
{
  os_memory_window windows[5];
  os_dma_bounce_pool pools[2];
  os_memory_topology topo;
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  os_dma_mapping_info info;
  os_dma_stream stream;
  uint32_t i;

  for (i = 0u; i < sizeof(g_flash_ro); i++)
    {
      g_flash_ro[i] = (uint8_t)(0xA0u ^ (i & 0xFFu));
    }

  memset(windows, 0, sizeof(windows));
  /* 0: DTCM (unreachable by all peripheral DMAs) */
  windows[0].name = "DTCM";
  windows[0].cpu_base = (uintptr_t)g_dtcm_cpu;
  windows[0].dma_base = (uintptr_t)g_dtcm_cpu;
  windows[0].size = sizeof(g_dtcm_cpu);
  windows[0].master_mask = 0ULL;
  windows[0].access = OS_MEMORY_ACCESS_RW;
  windows[0].cache_policy = OS_CACHE_POLICY_NONE;
  windows[0].cache_line_bytes = 0u;

  /* 1: AXI_SRAM (WB cached, 32B line, dma_base offset +0x10000000) */
  windows[1].name = "AXI_SRAM";
  windows[1].cpu_base = (uintptr_t)g_axi_cpu_cache;
  windows[1].dma_base = (uintptr_t)g_axi_cpu_cache + (uintptr_t)0x10000000u;
  windows[1].size = AXI_SIZE;
  windows[1].master_mask = (UINT64_C(1) << MASTER_DMA1) | (UINT64_C(1) << MASTER_DMA2);
  windows[1].access = OS_MEMORY_ACCESS_RW;
  windows[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  windows[1].cache_line_bytes = CACHE_LINE;

  /* 2: D2_WT (WT cached, 32B line) */
  windows[2].name = "D2_WT";
  windows[2].cpu_base = (uintptr_t)g_d2_wt_ram;
  windows[2].dma_base = (uintptr_t)g_d2_wt_ram;
  windows[2].size = sizeof(g_d2_wt_ram);
  windows[2].master_mask = (UINT64_C(1) << MASTER_DMA1) | (UINT64_C(1) << MASTER_DMA2);
  windows[2].access = OS_MEMORY_ACCESS_RW;
  windows[2].cache_policy = OS_CACHE_POLICY_WRITE_THROUGH;
  windows[2].cache_line_bytes = CACHE_LINE;

  /* 3: D3 (BDMA domain) */
  windows[3].name = "D3_SRAM4";
  windows[3].cpu_base = (uintptr_t)g_d3_pool_buf;
  windows[3].dma_base = (uintptr_t)g_d3_pool_buf;
  windows[3].size = sizeof(g_d3_pool_buf);
  windows[3].master_mask = (UINT64_C(1) << MASTER_BDMA);
  windows[3].access = OS_MEMORY_ACCESS_RW;
  windows[3].cache_policy = OS_CACHE_POLICY_NONE;
  windows[3].cache_line_bytes = 0u;

  /* 4: FLASH (Read-only, reachable by DMA1/2, NOT reachable by BDMA) */
  windows[4].name = "FLASH";
  windows[4].cpu_base = (uintptr_t)g_flash_ro;
  windows[4].dma_base = (uintptr_t)g_flash_ro;
  windows[4].size = sizeof(g_flash_ro);
  windows[4].master_mask = (UINT64_C(1) << MASTER_DMA1) | (UINT64_C(1) << MASTER_DMA2);
  windows[4].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
  windows[4].cache_policy = OS_CACHE_POLICY_NONE;
  windows[4].cache_line_bytes = 0u;

  /* Bounce pool 0 lives inside Write-Back Cacheable AXI_SRAM! */
  pools[0].buffer = g_axi_cpu_cache + AXI_BOUNCE_OFFSET;
  pools[0].block_bytes = 128u;
  pools[0].block_count = 4u;
  pools[0].master_mask = (UINT64_C(1) << MASTER_DMA1) | (UINT64_C(1) << MASTER_DMA2);

  pools[1].buffer = g_d3_pool_buf;
  pools[1].block_bytes = 128u;
  pools[1].block_count = 2u;
  pools[1].master_mask = (UINT64_C(1) << MASTER_BDMA);

  topo.windows = windows;
  topo.window_count = 5u;
  topo.cache_ops = &g_sim_cache_ops;
  topo.bounce_pools = pools;
  topo.bounce_pool_count = 2u;

  /* ADR-005 §3.2: Misaligned WB bounce pool (base or block_bytes % 32 != 0) MUST fail! */
  os_dma_reset();
  {
    os_dma_bounce_pool bad_pool = pools[0];
    os_memory_topology bad_topo = topo;
    bad_topo.bounce_pools = &bad_pool;
    bad_topo.bounce_pool_count = 1u;

    bad_pool.buffer = g_axi_cpu_cache + AXI_BOUNCE_OFFSET + 4u;
    bad_pool.block_bytes = 64u;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);

    bad_pool.buffer = g_axi_cpu_cache + AXI_BOUNCE_OFFSET;
    bad_pool.block_bytes = 48u; /* not a multiple of 32B cache line */
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);
  }

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* Row 1: TX on Flash & WT -> zero-copy, 0 cache ops */
  g_clean_calls = 0u;
  g_invalidate_calls = 0u;
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro + 4u, 48u, 4u, false, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && info.coherent && g_clean_calls == 0u && g_invalidate_calls == 0u);
  TEST_CHECK(os_dma_mapping_complete(map, 48u, true).code == OS_OK);
  TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_d2_wt_ram + 3u, 25u, 1u, false, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && g_clean_calls == 0u && g_invalidate_calls == 0u);
  TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* Row 2: TX on WB AXI_SRAM (unaligned to 32B cache line!) -> Clean + zero-copy,
   * preserving dirty adjacent bytes in the same cache line!
   */
  memset(g_axi_bus_ram, 0x00, 128u);
  memset(g_axi_cpu_cache, 0x5Au, 128u);
  for (i = 0u; i < 20u; i++)
    {
      g_axi_cpu_cache[7u + i] = (uint8_t)(0x10u + i);
    }
  g_clean_calls = 0u;
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_axi_cpu_cache + 7u, 20u, 1u, false, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && g_clean_calls == 1u);
  TEST_CHECK(info.bus_addr == (uintptr_t)(g_axi_cpu_cache + 7u) + (uintptr_t)0x10000000u);
  TEST_CHECK(memcmp(resolve_bus_backing_ptr(info.bus_addr), g_axi_cpu_cache + 7u, 20u) == 0);
  TEST_CHECK(g_axi_cpu_cache[0] == 0x5Au && g_axi_cpu_cache[6] == 0x5Au);
  TEST_CHECK(g_axi_cpu_cache[27] == 0x5Au && g_axi_cpu_cache[31] == 0x5Au);
  TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* Row 3: TX unreachable (DTCM for DMA1; FLASH for BDMA) & unaligned word TX */
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_dtcm_cpu, 32u, 1u, false, &map).code == OS_DMA_UNREACHABLE);
  TEST_CHECK(os_dma_prepare_tx(MASTER_BDMA, g_flash_ro, 32u, 1u, false, &map).code == OS_DMA_UNREACHABLE);
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_d2_wt_ram + 1u, 16u, 4u, false, &map).code == OS_ALIGNMENT_ERROR);

  /* BDMA reading FLASH with bounce -> routes to D3 bounce pool */
  TEST_CHECK(os_dma_prepare_tx(MASTER_BDMA, g_flash_ro + 8u, 40u, 4u, true, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  TEST_CHECK(info.bounced);
  TEST_CHECK(info.cpu_addr >= g_d3_pool_buf &&
             info.cpu_addr < g_d3_pool_buf + sizeof(g_d3_pool_buf));
  TEST_CHECK(memcmp(info.cpu_addr, g_flash_ro + 8u, 40u) == 0);
  TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* Streaming TX of 400B from DTCM over 128B WB Cacheable AXI bounce slots:
   * verifies Clean flushes each bounced chunk from g_axi_cpu_cache to g_axi_bus_ram!
   */
  {
    uint8_t wire_out[400];
    uint32_t out_pos = 0u;
    memset(g_axi_bus_ram + AXI_BOUNCE_OFFSET, 0x00, 512u);
    for (i = 0u; i < 400u; i++)
      {
        g_dtcm_cpu[i] = (uint8_t)(0x33u + (i & 0x7Fu));
      }
    TEST_CHECK(os_dma_stream_init_tx(&stream, MASTER_DMA1, g_dtcm_cpu, 400u, 1u, 0u, true).code == OS_OK);
    while (stream.offset < stream.total_len)
      {
        TEST_CHECK(os_dma_stream_next(&stream, &info).code == OS_OK);
        TEST_CHECK(info.bounced &&
                   info.cpu_addr >= g_axi_cpu_cache + AXI_BOUNCE_OFFSET &&
                   info.cpu_addr < g_axi_cpu_cache + AXI_SIZE);
        memcpy(wire_out + out_pos, resolve_bus_backing_ptr(info.bus_addr), info.length);
        out_pos += info.length;
        TEST_CHECK(os_dma_stream_complete_step(&stream, info.length, true).code == OS_OK);
      }
    os_dma_stream_close(&stream);
    TEST_CHECK(out_pos == 400u && memcmp(wire_out, g_dtcm_cpu, 400u) == 0);
  }

  /* Row 5: RX on WB AXI_SRAM when 32B-aligned at BOTH start and end -> double Invalidate zero-copy */
  memset(g_axi_bus_ram + 256u, 0x11, 64u);
  memset(g_axi_cpu_cache + 256u, 0xEE, 64u);
  memset(g_axi_bus_ram + 224u, 0x00, 32u);
  memset(g_axi_cpu_cache + 224u, 0xCA, 32u);
  memset(g_axi_bus_ram + 320u, 0x00, 32u);
  memset(g_axi_cpu_cache + 320u, 0xFE, 32u);

  g_invalidate_calls = 0u;
  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_axi_cpu_cache + 256u, 64u, 1u, true, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && g_invalidate_calls == 1u);
  for (i = 0u; i < 64u; i++)
    {
      resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)(0x80u + i);
    }
  g_axi_cpu_cache[260u] = 0x99u;
  TEST_CHECK(os_dma_mapping_complete(map, 64u, true).code == OS_OK);
  TEST_CHECK(g_invalidate_calls == 2u);
  for (i = 0u; i < 64u; i++)
    {
      TEST_CHECK(g_axi_cpu_cache[256u + i] == (uint8_t)(0x80u + i));
    }
  for (i = 0u; i < 32u; i++)
    {
      TEST_CHECK(g_axi_cpu_cache[224u + i] == 0xCAu);
      TEST_CHECK(g_axi_cpu_cache[320u + i] == 0xFEu);
    }
  TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* Row 6A: RX on WB AXI_SRAM with UNALIGNED small buffer [512+7 .. 512+26)
   * Sharing the EXACT SAME 32B cache line [512..544) with dirty CPU canary bytes,
   * using the All-Cacheable WB bounce pool (Invalidate on isolated bounce block + CPU memcpy)!
   */
  memset(g_axi_bus_ram + 512u, 0x00, 64u);
  memset(g_axi_cpu_cache + 512u, 0xC5, 64u);
  /* Pollute the WB bounce block in CPU cache before RX to prove pre/post Invalidate works! */
  memset(g_axi_cpu_cache + AXI_BOUNCE_OFFSET, 0xDE, 128u);

  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_axi_cpu_cache + 512u + 7u, 19u, 1u, false, &map).code == OS_ALIGNMENT_ERROR);

  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_axi_cpu_cache + 512u + 7u, 19u, 1u, true, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  TEST_CHECK(info.bounced);
  for (i = 0u; i < 19u; i++)
    {
      resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)(0x40u + i);
    }
  TEST_CHECK(os_dma_mapping_complete(map, 19u, true).code == OS_OK);
  TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

  for (i = 0u; i < 7u; i++)
    {
      TEST_CHECK(g_axi_cpu_cache[512u + i] == 0xC5u);
    }
  for (i = 0u; i < 19u; i++)
    {
      TEST_CHECK(g_axi_cpu_cache[512u + 7u + i] == (uint8_t)(0x40u + i));
    }
  for (i = 26u; i < 64u; i++)
    {
      TEST_CHECK(g_axi_cpu_cache[512u + i] == 0xC5u);
    }

  /* Row 6B: RX on WB AXI_SRAM with UNALIGNED LARGE buffer [1024+5 .. 1024+175) (170B):
   * - Head [1024+5 .. 1056)  (27B) -> WB Bounced (preserves dirty canary at [1024..1028]!)
   * - Body [1056 .. 1184)    (128B = 4 full 32B lines) -> Zero-copy double-Invalidate!
   * - Tail [1184 .. 1199)    (15B) -> WB Bounced (preserves dirty canary at [1199..1215]!)
   */
  memset(g_axi_bus_ram + 1024u, 0x00, 256u);
  memset(g_axi_cpu_cache + 1024u, 0xA7, 256u);

  {
    uint32_t step_idx = 0u;
    uint32_t rx_cursor = 0u;
    bool saw_head_bounce = false;
    bool saw_mid_zerocopy = false;
    bool saw_tail_bounce = false;

    TEST_CHECK(os_dma_stream_init_rx(&stream, MASTER_DMA1,
                                     g_axi_cpu_cache + 1024u + 5u,
                                     170u, 1u, 0u, true).code == OS_OK);
    TEST_CHECK(stream.mid_start == 27u && stream.mid_end == 155u);

    while (stream.offset < stream.total_len)
      {
        TEST_CHECK(os_dma_stream_next(&stream, &info).code == OS_OK);
        if (step_idx == 0u)
          {
            saw_head_bounce = info.bounced && (info.length == 27u);
          }
        else if (step_idx == 1u)
          {
            saw_mid_zerocopy = (!info.bounced) && (info.length == 128u);
          }
        else if (step_idx == 2u)
          {
            saw_tail_bounce = info.bounced && (info.length == 15u);
          }

        for (i = 0u; i < info.length; i++)
          {
            resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)((rx_cursor + i) ^ 0x5Cu);
          }
        rx_cursor += info.length;
        TEST_CHECK(os_dma_stream_complete_step(&stream, info.length, true).code == OS_OK);
        step_idx++;
      }
    os_dma_stream_close(&stream);

    TEST_CHECK(step_idx == 3u && saw_head_bounce && saw_mid_zerocopy && saw_tail_bounce);

    for (i = 0u; i < 5u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1024u + i] == 0xA7u);
      }
    for (i = 0u; i < 170u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1024u + 5u + i] == (uint8_t)(i ^ 0x5Cu));
      }
    for (i = 175u; i < 256u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1024u + i] == 0xA7u);
      }
  }

  /* Row 6C: RX on WB AXI_SRAM with align_bytes=4:
   * - Odd offset (+5, len=172): (aligned_start - addr)=27 % 4 != 0 -> MUST NOT split mid,
   *   bounces 128B + 44B = 172B cleanly with zero byte shift!
   * - Word-aligned offset (+4, len=172): head=28B + mid=128B + tail=16B (all % 4 == 0)!
   */
  {
    uint32_t rx_cursor = 0u;
    memset(g_axi_bus_ram + 1536u, 0x00, 256u);
    memset(g_axi_cpu_cache + 1536u, 0xB6, 256u);
    TEST_CHECK(os_dma_stream_init_rx(&stream, MASTER_DMA1,
                                     g_axi_cpu_cache + 1536u + 5u,
                                     172u, 4u, 0u, true).code == OS_OK);
    TEST_CHECK(stream.mid_start == 0u && stream.mid_end == 0u);
    while (stream.offset < stream.total_len)
      {
        TEST_CHECK(os_dma_stream_next(&stream, &info).code == OS_OK);
        TEST_CHECK(info.bounced && (info.length % 4u) == 0u);
        for (i = 0u; i < info.length; i++)
          {
            resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)((rx_cursor + i) ^ 0x33u);
          }
        rx_cursor += info.length;
        TEST_CHECK(os_dma_stream_complete_step(&stream, info.length, true).code == OS_OK);
      }
    os_dma_stream_close(&stream);
    TEST_CHECK(rx_cursor == 172u);
    for (i = 0u; i < 5u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1536u + i] == 0xB6u);
      }
    for (i = 0u; i < 172u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1536u + 5u + i] == (uint8_t)(i ^ 0x33u));
      }
    for (i = 177u; i < 256u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1536u + i] == 0xB6u);
      }

    rx_cursor = 0u;
    memset(g_axi_bus_ram + 1536u, 0x00, 256u);
    memset(g_axi_cpu_cache + 1536u, 0xB6, 256u);
    TEST_CHECK(os_dma_stream_init_rx(&stream, MASTER_DMA1,
                                     g_axi_cpu_cache + 1536u + 4u,
                                     172u, 4u, 0u, true).code == OS_OK);
    TEST_CHECK(stream.mid_start == 28u && stream.mid_end == 156u);
    while (stream.offset < stream.total_len)
      {
        TEST_CHECK(os_dma_stream_next(&stream, &info).code == OS_OK);
        TEST_CHECK((info.length % 4u) == 0u);
        for (i = 0u; i < info.length; i++)
          {
            resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)((rx_cursor + i) ^ 0x71u);
          }
        rx_cursor += info.length;
        TEST_CHECK(os_dma_stream_complete_step(&stream, info.length, true).code == OS_OK);
      }
    os_dma_stream_close(&stream);
    TEST_CHECK(rx_cursor == 172u);
    for (i = 0u; i < 4u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1536u + i] == 0xB6u);
      }
    for (i = 0u; i < 172u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1536u + 4u + i] == (uint8_t)(i ^ 0x71u));
      }
    for (i = 176u; i < 256u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[1536u + i] == 0xB6u);
      }
  }

  /* Row 7: RX into read-only FLASH -> OS_PERMISSION_DENIED */
  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_flash_ro, 32u, 1u, true, &map).code == OS_PERMISSION_DENIED);
  TEST_CHECK(os_dma_stream_init_rx(&stream, MASTER_DMA1, g_flash_ro, 32u, 1u, 0u, true).code == OS_PERMISSION_DENIED);

  /* Row 8: RX into unreachable DTCM -> multi-chunk WB bounce */
  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_dtcm_cpu, 64u, 1u, false, &map).code == OS_DMA_UNREACHABLE);
  memset(g_dtcm_cpu, 0xEE, 350u);
  {
    uint32_t pos = 0u;
    TEST_CHECK(os_dma_stream_init_rx(&stream, MASTER_DMA1, g_dtcm_cpu + 3u, 300u, 1u, 0u, true).code == OS_OK);
    while (stream.offset < stream.total_len)
      {
        TEST_CHECK(os_dma_stream_next(&stream, &info).code == OS_OK);
        TEST_CHECK(info.bounced);
        for (i = 0u; i < info.length; i++)
          {
            resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)((pos + i) & 0xFFu);
          }
        pos += info.length;
        TEST_CHECK(os_dma_stream_complete_step(&stream, info.length, true).code == OS_OK);
      }
    os_dma_stream_close(&stream);
    TEST_CHECK(g_dtcm_cpu[0] == 0xEEu && g_dtcm_cpu[2] == 0xEEu);
    for (i = 0u; i < 300u; i++)
      {
        TEST_CHECK(g_dtcm_cpu[3u + i] == (uint8_t)(i & 0xFFu));
      }
    TEST_CHECK(g_dtcm_cpu[303] == 0xEEu);
  }

  /* Row 9: Single-ring circular RX helper + board external memory window bounce */
  {
    uintptr_t circ_bus = 0u;

    /* Direct 32B-aligned WB circular RX */
    g_clean_invalidate_calls = 0u;
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_axi_cpu_cache + 2048u, 128u, 1u, 65535u,
        &circ_bus).code == OS_OK);
    TEST_CHECK(circ_bus == (uintptr_t)(g_axi_cpu_cache + 2048u) + (uintptr_t)0x10000000u);
    TEST_CHECK(g_clean_invalidate_calls == 1u);

    /* Simulate circular wrap-around DMA write at [110..128) + [0..12) in physical RAM */
    memset(g_axi_cpu_cache + 2048u, 0xAA, 128u);
    for (i = 0u; i < 30u; i++)
      {
        resolve_bus_backing_ptr(circ_bus)[(110u + i) % 128u] = (uint8_t)(0x70u + i);
      }
    os_dma_invalidate_circular_range(g_axi_cpu_cache + 2048u, 128u, 110u, 30u);
    for (i = 0u; i < 30u; i++)
      {
        TEST_CHECK(g_axi_cpu_cache[2048u + ((110u + i) % 128u)] == (uint8_t)(0x70u + i));
      }

    /* Unaligned or non-cache-line-multiple WB ring -> OS_ALIGNMENT_ERROR */
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_axi_cpu_cache + 2048u + 4u, 128u, 1u, 65535u,
        &circ_bus).code == OS_ALIGNMENT_ERROR);
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_axi_cpu_cache + 2048u, 100u, 1u, 65535u,
        &circ_bus).code == OS_ALIGNMENT_ERROR);

    /* Unreachable DTCM ring -> OS_DMA_UNREACHABLE */
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_dtcm_cpu, 128u, 1u, 65535u,
        &circ_bus).code == OS_DMA_UNREACHABLE);

    /* Read-only FLASH ring -> OS_PERMISSION_DENIED */
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_flash_ro, 64u, 1u, 65535u,
        &circ_bus).code == OS_PERMISSION_DENIED);

    /* Declared external memory window (e.g. FMC_SDRAM, master_mask=0) bounces cleanly */
    {
      static _Alignas(64) uint8_t s_ext_sdram[256];
      os_memory_window ext_wins[6];
      os_memory_topology ext_topo = topo;
      memcpy(ext_wins, windows, sizeof(windows));
      ext_wins[5] = (os_memory_window)
      {
        .name = "FMC_SDRAM",
        .cpu_base = (uintptr_t)s_ext_sdram,
        .dma_base = (uintptr_t)s_ext_sdram,
        .size = sizeof(s_ext_sdram),
        .master_mask = 0ULL,
        .access = OS_MEMORY_ACCESS_RW,
        .cache_policy = OS_CACHE_POLICY_NONE,
        .cache_line_bytes = 0u
      };
      ext_topo.windows = ext_wins;
      ext_topo.window_count = 6u;
      TEST_CHECK(os_dma_set_memory_topology(&ext_topo).code == OS_OK);

      for (i = 0u; i < 64u; i++)
        {
          s_ext_sdram[i] = (uint8_t)(0x40u + i);
        }
      TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, s_ext_sdram, 64u, 1u, true, &map).code == OS_OK);
      TEST_CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
      TEST_CHECK(info.bounced);
      TEST_CHECK(memcmp(resolve_bus_backing_ptr(info.bus_addr), s_ext_sdram, 64u) == 0);
      TEST_CHECK(os_dma_mapping_release(map).code == OS_OK);

      TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
    }
  }

  /* Row 10: Generational ABA stale-handle protection + max_bounce_block */
  TEST_CHECK(os_dma_max_bounce_block(MASTER_DMA1) == 128u);
  TEST_CHECK(os_dma_max_bounce_block(MASTER_BDMA) == 128u);
  TEST_CHECK(os_dma_max_bounce_block(0u) == 0u);
  {
    os_dma_mapping map_a = OS_DMA_MAPPING_NONE;
    os_dma_mapping map_b = OS_DMA_MAPPING_NONE;

    TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro, 16u, 4u, false, &map_a).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(map_a).code == OS_OK);
    TEST_CHECK(os_dma_mapping_get_info(map_a, &info).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_complete(map_a, 16u, true).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_release(map_a).code == OS_NOT_FOUND);

    TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro + 32u, 16u, 4u, false, &map_b).code == OS_OK);
    TEST_CHECK(map_b.v != map_a.v);
    TEST_CHECK(os_dma_mapping_get_info(map_a, &info).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_complete(map_a, 16u, true).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_release(map_a).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_get_info(map_b, &info).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(map_b).code == OS_OK);
  }

  os_dma_reset();
  printf("typed_dma_canary: PASS\n");
  return 0;
}
