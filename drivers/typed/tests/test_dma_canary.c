#include <nuttx/irq.h>
#include <nuttx/typed/dma.h>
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

#define MASTER_DMA1    2u
#define MASTER_DMA2    3u
#define MASTER_BDMA    4u
#define MASTER_ETH_DMA 8u

#define CACHE_LINE     32u
#define AXI_SIZE       8192u
/* Carve the last 2048B [6144..8192) of WB AXI_SRAM as simulated KRN_HEAP! */
#define AXI_HEAP_OFFSET 6144u
#define AXI_HEAP_SIZE   2048u
#define D2_HEAP_SIZE    4096u
#define D3_HEAP_SIZE    2048u

/* Simulated STM32H7 All-Cacheable memory domains on Host (ADR-005):
 * - DTCM:      CPU-only (master_mask = 0), RW, NONE
 * - AXI_SRAM:  DMA1|DMA2 reachable, RW, WRITE_BACK (32B cache line)
 *              Includes true split CPU-cache vs bus-backing-RAM simulation AND
 *              hosts the simulated KRN_HEAP slice at [AXI_HEAP_OFFSET..AXI_SIZE).
 * - D2_WT:     DMA1|DMA2 reachable, RW, WRITE_THROUGH (32B cache line)
 * - D2_SRAM:   DMA1|DMA2|ETH_DMA reachable, RW, WRITE_BACK (32B line)
 *              Includes split CPU-cache vs bus-backing-RAM simulation!
 * - D3_SRAM4:  BDMA-only reachable, RW, NONE (independent BDMA heap)
 * - FLASH_RO:  DMA1|DMA2 reachable (BDMA NOT reachable!), READ-ONLY, NONE
 * - SDRAM:     Simulated 16 KB external SDRAM (front 6 KB reserved for NativeAOT,
 *              back 10 KB dynamically registered as independent sdram_heap)
 */
#define SDRAM_TOTAL_SIZE   16384u
#define SDRAM_AOT_RESERVE   6144u
#define SDRAM_HEAP_SIZE    (SDRAM_TOTAL_SIZE - SDRAM_AOT_RESERVE)
static _Alignas(64) uint8_t g_dtcm_cpu[2048];
static _Alignas(64) uint8_t g_axi_cpu_cache[AXI_SIZE];
static _Alignas(64) uint8_t g_axi_bus_ram[AXI_SIZE];
static _Alignas(64) uint8_t g_d2_wt_ram[1024];
static _Alignas(64) uint8_t g_d2_sram_cpu_cache[D2_HEAP_SIZE];
static _Alignas(64) uint8_t g_d2_sram_bus_ram[D2_HEAP_SIZE];
static _Alignas(64) uint8_t g_d3_sram4_ram[D3_HEAP_SIZE];
static _Alignas(64) uint8_t g_flash_ro[1024];
static _Alignas(64) uint8_t g_sdram_cpu_cache[SDRAM_TOTAL_SIZE];
static _Alignas(64) uint8_t g_sdram_bus_ram[SDRAM_TOTAL_SIZE];

static uint32_t g_clean_calls;
static uint32_t g_invalidate_calls;
static uint32_t g_clean_invalidate_calls;

/* Simulates ARMv7-M SCB_CleanDCache_by_Addr: flushes full 32B cache lines
 * from CPU cache view to physical bus RAM without clobbering CPU state.
 */
static void sim_cache_clean(uintptr_t addr, size_t len)
{
  uintptr_t axi_base = (uintptr_t)g_axi_cpu_cache;
  uintptr_t d2_base = (uintptr_t)g_d2_sram_cpu_cache;
  uintptr_t sdram_base = (uintptr_t)g_sdram_cpu_cache;
  g_clean_calls++;

  if (addr >= axi_base && addr + len <= axi_base + AXI_SIZE)
    {
      uintptr_t start = (addr - axi_base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - axi_base) + len + (CACHE_LINE - 1u)) &
                      ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_axi_bus_ram + start, g_axi_cpu_cache + start, (size_t)(end - start));
    }
  else if (addr >= d2_base && addr + len <= d2_base + D2_HEAP_SIZE)
    {
      uintptr_t start = (addr - d2_base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - d2_base) + len + (CACHE_LINE - 1u)) &
                      ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_d2_sram_bus_ram + start, g_d2_sram_cpu_cache + start,
             (size_t)(end - start));
    }
  else if (addr >= sdram_base && addr + len <= sdram_base + SDRAM_TOTAL_SIZE)
    {
      uintptr_t start = (addr - sdram_base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - sdram_base) + len + (CACHE_LINE - 1u)) &
                      ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_sdram_bus_ram + start, g_sdram_cpu_cache + start,
             (size_t)(end - start));
    }
}

/* Simulates ARMv7-M SCB_InvalidateDCache_by_Addr: discards ALL dirty CPU bytes
 * in every touched 32B cache line and reloads from physical bus RAM!
 * If dma.c ever invalidates an unaligned cache line, dirty CPU canary bytes in
 * CPU cache get overwritten by stale bus RAM bytes and fail!
 */
static void sim_cache_invalidate(uintptr_t addr, size_t len)
{
  uintptr_t axi_base = (uintptr_t)g_axi_cpu_cache;
  uintptr_t d2_base = (uintptr_t)g_d2_sram_cpu_cache;
  uintptr_t sdram_base = (uintptr_t)g_sdram_cpu_cache;
  g_invalidate_calls++;

  if (addr >= axi_base && addr + len <= axi_base + AXI_SIZE)
    {
      uintptr_t start = (addr - axi_base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - axi_base) + len + (CACHE_LINE - 1u)) &
                      ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_axi_cpu_cache + start, g_axi_bus_ram + start, (size_t)(end - start));
    }
  else if (addr >= d2_base && addr + len <= d2_base + D2_HEAP_SIZE)
    {
      uintptr_t start = (addr - d2_base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - d2_base) + len + (CACHE_LINE - 1u)) &
                      ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_d2_sram_cpu_cache + start, g_d2_sram_bus_ram + start,
             (size_t)(end - start));
    }
  else if (addr >= sdram_base && addr + len <= sdram_base + SDRAM_TOTAL_SIZE)
    {
      uintptr_t start = (addr - sdram_base) & ~(uintptr_t)(CACHE_LINE - 1u);
      uintptr_t end = ((addr - sdram_base) + len + (CACHE_LINE - 1u)) &
                      ~(uintptr_t)(CACHE_LINE - 1u);
      memcpy(g_sdram_cpu_cache + start, g_sdram_bus_ram + start,
             (size_t)(end - start));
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
  uintptr_t d2_cpu = (uintptr_t)g_d2_sram_cpu_cache;
  uintptr_t d2_dma = d2_cpu + (uintptr_t)0x20000000u;

  if (bus_addr >= axi_dma && bus_addr < axi_dma + AXI_SIZE)
    {
      return g_axi_bus_ram + (bus_addr - axi_dma);
    }
  if (bus_addr >= d2_dma && bus_addr < d2_dma + D2_HEAP_SIZE)
    {
      return g_d2_sram_bus_ram + (bus_addr - d2_dma);
    }

  return (uint8_t *)bus_addr;
}

static const os_cache_ops g_sim_cache_ops =
{
  .clean = sim_cache_clean,
  .invalidate = sim_cache_invalidate,
  .clean_invalidate = sim_cache_clean_invalidate
};

static int find_heap_by_name(const char *name, os_dma_heap_info *out)
{
  static char s_matched_name[128];
  uint32_t count = os_dma_heap_count();
  uint32_t i;

  for (i = 0u; i < count; i++)
    {
      os_dma_heap_info hi;
      char hname[128];
      if (os_dma_get_heap_info(i, &hi, hname, sizeof(hname)).code == OS_OK &&
          hi.window_name != NULL &&
          strcmp(hi.window_name, name) == 0)
        {
          if (out != NULL)
            {
              memcpy(s_matched_name, hname, sizeof(s_matched_name));
              *out = hi;
              out->window_name = s_matched_name;
            }
          return (int)i;
        }
    }

  return -1;
}

int main(void)
{
  os_memory_window windows[6];
  os_dma_heap_desc heaps[3];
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
  windows[1].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                           (UINT64_C(1) << MASTER_DMA2);
  windows[1].access = OS_MEMORY_ACCESS_RW;
  windows[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  windows[1].cache_line_bytes = CACHE_LINE;

  /* 2: D2_WT (WT cached, 32B line) */
  windows[2].name = "D2_WT";
  windows[2].cpu_base = (uintptr_t)g_d2_wt_ram;
  windows[2].dma_base = (uintptr_t)g_d2_wt_ram;
  windows[2].size = sizeof(g_d2_wt_ram);
  windows[2].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                           (UINT64_C(1) << MASTER_DMA2);
  windows[2].access = OS_MEMORY_ACCESS_RW;
  windows[2].cache_policy = OS_CACHE_POLICY_WRITE_THROUGH;
  windows[2].cache_line_bytes = CACHE_LINE;

  /* 3: D2_SRAM (WB physical window; heap declared explicitly in heaps[]) */
  windows[3].name = "D2_SRAM";
  windows[3].cpu_base = (uintptr_t)g_d2_sram_cpu_cache;
  windows[3].dma_base = (uintptr_t)g_d2_sram_cpu_cache + (uintptr_t)0x20000000u;
  windows[3].size = D2_HEAP_SIZE;
  windows[3].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                           (UINT64_C(1) << MASTER_DMA2) |
                           (UINT64_C(1) << MASTER_ETH_DMA);
  windows[3].access = OS_MEMORY_ACCESS_RW;
  windows[3].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  windows[3].cache_line_bytes = CACHE_LINE;

  /* 4: D3_SRAM4 (BDMA-only physical window; heap declared explicitly in heaps[]) */
  windows[4].name = "D3_SRAM4";
  windows[4].cpu_base = (uintptr_t)g_d3_sram4_ram;
  windows[4].dma_base = (uintptr_t)g_d3_sram4_ram;
  windows[4].size = D3_HEAP_SIZE;
  windows[4].master_mask = (UINT64_C(1) << MASTER_BDMA);
  windows[4].access = OS_MEMORY_ACCESS_RW;
  windows[4].cache_policy = OS_CACHE_POLICY_NONE;
  windows[4].cache_line_bytes = 0u;

  /* 5: FLASH (Read-only, reachable by DMA1/2, NOT reachable by BDMA) */
  windows[5].name = "FLASH";
  windows[5].cpu_base = (uintptr_t)g_flash_ro;
  windows[5].dma_base = (uintptr_t)g_flash_ro;
  windows[5].size = sizeof(g_flash_ro);
  windows[5].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                           (UINT64_C(1) << MASTER_DMA2);
  windows[5].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
  windows[5].cache_policy = OS_CACHE_POLICY_NONE;
  windows[5].cache_line_bytes = 0u;

  /* Table 2: Explicit independent heaps[] (100% orthogonal to windows[]) */
  memset(heaps, 0, sizeof(heaps));
  /* 0: Primary fast on-chip KRN_HEAP (preference = 0) carved inside WB AXI_SRAM */
  heaps[0].name = "KRN_HEAP";
  heaps[0].cpu_base = (uintptr_t)(g_axi_cpu_cache + AXI_HEAP_OFFSET);
  heaps[0].dma_base = 0u; /* dynamically resolved from AXI_SRAM window! */
  heaps[0].size = AXI_HEAP_SIZE;
  heaps[0].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                         (UINT64_C(1) << MASTER_DMA2);
  heaps[0].preference = 0u;
  heaps[0].use_krn_heap = true;

  /* 1: Dedicated on-chip D2_SRAM heap (preference = 2) */
  heaps[1].name = "D2_SRAM";
  heaps[1].cpu_base = (uintptr_t)g_d2_sram_cpu_cache;
  heaps[1].dma_base = (uintptr_t)g_d2_sram_cpu_cache + (uintptr_t)0x20000000u;
  heaps[1].size = D2_HEAP_SIZE;
  heaps[1].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                         (UINT64_C(1) << MASTER_DMA2) |
                         (UINT64_C(1) << MASTER_ETH_DMA);
  heaps[1].preference = 2u;
  heaps[1].use_krn_heap = false;

  /* 2: Dedicated on-chip D3_SRAM4 BDMA heap (preference = 2) */
  heaps[2].name = "D3_SRAM4";
  heaps[2].cpu_base = (uintptr_t)g_d3_sram4_ram;
  heaps[2].dma_base = (uintptr_t)g_d3_sram4_ram;
  heaps[2].size = D3_HEAP_SIZE;
  heaps[2].master_mask = (UINT64_C(1) << MASTER_BDMA);
  heaps[2].preference = 2u;
  heaps[2].use_krn_heap = false;

  memset(&topo, 0, sizeof(topo));
  topo.windows = windows;
  topo.window_count = 6u;
  topo.cache_ops = &g_sim_cache_ops;
  topo.heaps = heaps;
  topo.heap_count = 3u;

  /* Negative topology validation:
   * - legacy 0x8 bit (deleted OS_MEMORY_ACCESS_DMA_ALLOC) MUST fail
   * - heap placed in read-only FLASH window MUST fail
   * - heap exceeding parent window master_mask MUST fail
   */
  os_dma_reset();
  {
    os_memory_window bad_wins[6];
    os_dma_heap_desc bad_heaps[3];
    os_memory_topology bad_topo = topo;

    memcpy(bad_wins, windows, sizeof(windows));
    bad_wins[4].access = (uint8_t)(OS_MEMORY_ACCESS_RW | 0x8u);
    bad_topo.windows = bad_wins;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);

    bad_topo = topo;
    memcpy(bad_heaps, heaps, sizeof(heaps));
    bad_heaps[2].cpu_base = (uintptr_t)g_flash_ro;
    bad_heaps[2].dma_base = (uintptr_t)g_flash_ro;
    bad_heaps[2].size = 256u;
    bad_heaps[2].master_mask = (UINT64_C(1) << MASTER_DMA1);
    bad_topo.heaps = bad_heaps;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);

    memcpy(bad_heaps, heaps, sizeof(heaps));
    bad_heaps[2].master_mask = (UINT64_C(1) << MASTER_BDMA) | (UINT64_C(1) << MASTER_DMA1);
    bad_topo.heaps = bad_heaps;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);

    /* Empty / NULL window or heap names MUST be rejected cleanly */
    memcpy(bad_wins, windows, sizeof(windows));
    bad_wins[0].name = NULL;
    bad_topo.windows = bad_wins;
    bad_topo.heaps = heaps;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_INVALID_ARGUMENT);

    memcpy(bad_wins, windows, sizeof(windows));
    bad_wins[0].name = "";
    bad_topo.windows = bad_wins;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_INVALID_ARGUMENT);

    bad_topo = topo;
    memcpy(bad_heaps, heaps, sizeof(heaps));
    bad_heaps[2].name = NULL;
    bad_topo.heaps = bad_heaps;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);

    memcpy(bad_heaps, heaps, sizeof(heaps));
    bad_heaps[2].name = "";
    bad_topo.heaps = bad_heaps;
    TEST_CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);
  }

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* =========================================================================
   * Row 0: Independent Multi-Heap Registration, Stats, Priority & Coalescing
   * =========================================================================
   */
  {
    os_dma_heap_info krn_info;
    os_dma_heap_info d2_info;
    os_dma_heap_info d3_info;
    os_dma_heap_info tmp_info;
    uint8_t *p_dma1 = NULL;
    uint8_t *p_eth = NULL;
    uint8_t *p_bdma = NULL;
    uint8_t *p_bdma2 = NULL;
    uintptr_t dma_addr = 0u;
    size_t d3_init_free;
    size_t d2_init_free;
    size_t krn_init_free;

    TEST_CHECK(os_dma_heap_count() == 3u);
    TEST_CHECK(find_heap_by_name("KRN_HEAP", &krn_info) >= 0);
    TEST_CHECK(find_heap_by_name("D2_SRAM", &d2_info) >= 0);
    TEST_CHECK(find_heap_by_name("D3_SRAM4", &d3_info) >= 0);
    TEST_CHECK(os_dma_get_heap_info(3u, &tmp_info, NULL, 0u).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_get_heap_info(0u, NULL, NULL, 0u).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_get_heap_info(0u, &tmp_info, NULL, 16u).code == OS_INVALID_ARGUMENT);

    TEST_CHECK(krn_info.total_bytes == AXI_HEAP_SIZE && krn_info.alloc_count == 0u);
    TEST_CHECK(d2_info.total_bytes == D2_HEAP_SIZE && d2_info.alloc_count == 0u);
    TEST_CHECK(d3_info.total_bytes == D3_HEAP_SIZE && d3_info.alloc_count == 0u);
    TEST_CHECK(krn_info.used_bytes + krn_info.free_bytes == krn_info.total_bytes);
    TEST_CHECK(d2_info.used_bytes + d2_info.free_bytes == d2_info.total_bytes);
    TEST_CHECK(d3_info.used_bytes + d3_info.free_bytes == d3_info.total_bytes);

    krn_init_free = krn_info.free_bytes;
    d2_init_free = d2_info.free_bytes;
    d3_init_free = d3_info.free_bytes;

    /* Invalid argument & overflow checks */
    TEST_CHECK(os_dma_alloc(64u, OS_DMA_ALLOC_FAST, 64u, 32u, &p_dma1, &dma_addr).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, (os_dma_alloc_policy)99u, 64u, 32u, &p_dma1, &dma_addr).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 0u, 32u, &p_dma1, &dma_addr).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 64u, 32u, NULL, &dma_addr).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 64u, 24u, &p_dma1, &dma_addr).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, SIZE_MAX, 32u, &p_dma1, &dma_addr).code == OS_NO_MEMORY);
    TEST_CHECK(os_dma_alloc(30u, OS_DMA_ALLOC_FAST, 64u, 32u, &p_dma1, &dma_addr).code == OS_DMA_UNREACHABLE);
    TEST_CHECK(os_dma_free(NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_free(g_dtcm_cpu).code == OS_NOT_FOUND);

    /* Priority routing: DMA1 prefers KRN_HEAP (pref=0) over D2_SRAM (pref=1)! */
    g_clean_calls = 0u;
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 50u, 0u, &p_dma1, &dma_addr).code == OS_OK);
    TEST_CHECK(p_dma1 >= g_axi_cpu_cache + AXI_HEAP_OFFSET &&
               p_dma1 < g_axi_cpu_cache + AXI_SIZE);
    TEST_CHECK(((uintptr_t)p_dma1 % CACHE_LINE) == 0u);
    TEST_CHECK(dma_addr == (uintptr_t)p_dma1 + (uintptr_t)0x10000000u);
    TEST_CHECK(g_clean_calls >= 1u);

    /* Dedicated routing: ETH_DMA -> D2_SRAM (WB 32B aligned + +0x20000000 offset) */
    g_clean_calls = 0u;
    TEST_CHECK(os_dma_alloc(MASTER_ETH_DMA, OS_DMA_ALLOC_FAST, 100u, 0u, &p_eth, &dma_addr).code == OS_OK);
    TEST_CHECK(p_eth >= g_d2_sram_cpu_cache &&
               p_eth < g_d2_sram_cpu_cache + D2_HEAP_SIZE);
    TEST_CHECK(((uintptr_t)p_eth % CACHE_LINE) == 0u);
    TEST_CHECK(dma_addr == (uintptr_t)p_eth + (uintptr_t)0x20000000u);
    TEST_CHECK(g_clean_calls >= 1u);

    /* Dedicated routing: BDMA -> D3_SRAM4 (with optional out_dma_addr == NULL) */
    TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, 200u, 32u, &p_bdma, NULL).code == OS_OK);
    TEST_CHECK(p_bdma >= g_d3_sram4_ram && p_bdma < g_d3_sram4_ram + D3_HEAP_SIZE);
    TEST_CHECK(((uintptr_t)p_bdma % 32u) == 0u);

    /* Adjacent allocation + OOM + double-free detection + full coalescing reuse */
    TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, 512u, 64u, &p_bdma2, &dma_addr).code == OS_OK);
    TEST_CHECK(((uintptr_t)p_bdma2 % 64u) == 0u);
    TEST_CHECK(dma_addr == (uintptr_t)p_bdma2);
    {
      uint8_t *oom_ptr = NULL;
      TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, D3_HEAP_SIZE, 32u, &oom_ptr, NULL).code == OS_NO_MEMORY);
      TEST_CHECK(oom_ptr == NULL);
    }

    TEST_CHECK(os_dma_free(p_bdma).code == OS_OK);
    TEST_CHECK(os_dma_free(p_bdma).code == OS_INVALID_ARGUMENT); /* Double-free caught */
    TEST_CHECK(os_dma_free(p_bdma2).code == OS_OK);
    TEST_CHECK(find_heap_by_name("D3_SRAM4", &d3_info) >= 0);
    TEST_CHECK(d3_info.alloc_count == 0u);
    TEST_CHECK(d3_info.free_bytes == d3_init_free);
    TEST_CHECK(d3_info.largest_free_bytes == d3_init_free);

    /* Allocate a single large block spanning almost the entire coalesced D3_SRAM4 */
    TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, d3_init_free, 32u, &p_bdma, NULL).code == OS_OK);
    TEST_CHECK(os_dma_free(p_bdma).code == OS_OK);

    /* Spillover test: exhaust KRN_HEAP -> DMA1 automatically falls back to D2_SRAM! */
    {
      uint8_t *p_fill = NULL;
      uint8_t *p_spill = NULL;
      TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 1600u, 32u, &p_fill, NULL).code == OS_OK);
      TEST_CHECK(p_fill >= g_axi_cpu_cache + AXI_HEAP_OFFSET &&
                 p_fill < g_axi_cpu_cache + AXI_SIZE);
      TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 512u, 32u, &p_spill, &dma_addr).code == OS_OK);
      TEST_CHECK(p_spill >= g_d2_sram_cpu_cache &&
                 p_spill < g_d2_sram_cpu_cache + D2_HEAP_SIZE);
      TEST_CHECK(dma_addr == (uintptr_t)p_spill + (uintptr_t)0x20000000u);
      TEST_CHECK(os_dma_free(p_spill).code == OS_OK);
      TEST_CHECK(os_dma_free(p_fill).code == OS_OK);
    }

    TEST_CHECK(os_dma_free(p_dma1).code == OS_OK);
    TEST_CHECK(os_dma_free(p_eth).code == OS_OK);

    TEST_CHECK(find_heap_by_name("KRN_HEAP", &krn_info) >= 0);
    TEST_CHECK(find_heap_by_name("D2_SRAM", &d2_info) >= 0);
    TEST_CHECK(krn_info.alloc_count == 0u && krn_info.free_bytes == krn_init_free);
    TEST_CHECK(d2_info.alloc_count == 0u && d2_info.free_bytes == d2_init_free);

    /* ISR context guard:
     * - os_dma_alloc, os_dma_free, bouncing prepare, and releasing a bounced
     *   mapping MUST return OS_INVALID_CONTEXT in ISR;
     * - zero-copy mapping release MUST remain ISR-safe (OS_OK)!
     */
    {
      uint8_t *isr_alloc_ptr = NULL;
      os_dma_mapping isr_bounced_map = OS_DMA_MAPPING_NONE;
      os_dma_mapping isr_zc_map = OS_DMA_MAPPING_NONE;

      TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 64u, 32u, &isr_alloc_ptr, NULL).code == OS_OK);
      TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_dtcm_cpu, 64u, 1u, true, &isr_bounced_map).code == OS_OK);
      TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro, 32u, 4u, false, &isr_zc_map).code == OS_OK);

      g_host_in_isr = true;
      TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 64u, 32u, &p_dma1, NULL).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_dma_free(isr_alloc_ptr).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_dtcm_cpu, 64u, 1u, true, &map).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_dma_mapping_release(&isr_bounced_map).code == OS_INVALID_CONTEXT);
      TEST_CHECK(os_dma_mapping_release(&isr_zc_map).code == OS_OK);
      TEST_CHECK(os_dma_max_bounce_block(MASTER_DMA1) == 0u);
      g_host_in_isr = false;

      /* Objects blocked in ISR remain intact and release cleanly in thread context */
      TEST_CHECK(os_dma_mapping_release(&isr_bounced_map).code == OS_OK);
      TEST_CHECK(os_dma_free(isr_alloc_ptr).code == OS_OK);

      /* os_dma_stream_complete_step() on bounced step in ISR MUST return
       * OS_INVALID_CONTEXT and NOT advance stream.offset!
       */
      {
        os_dma_stream isr_stream;
        os_dma_mapping_info isr_seg;
        TEST_CHECK(os_dma_stream_init_tx(&isr_stream, MASTER_DMA1, g_dtcm_cpu,
                                         64u, 1u, 0u, true).code == OS_OK);
        TEST_CHECK(os_dma_stream_next(&isr_stream, &isr_seg).code == OS_OK);
        TEST_CHECK(isr_seg.bounced);
        g_host_in_isr = true;
        TEST_CHECK(os_dma_stream_complete_step(&isr_stream, 64u, true).code ==
                   OS_INVALID_CONTEXT);
        TEST_CHECK(isr_stream.offset == 0u);
        g_host_in_isr = false;
        TEST_CHECK(os_dma_stream_complete_step(&isr_stream, 64u, true).code == OS_OK);
        TEST_CHECK(isr_stream.offset == 64u);
        os_dma_stream_close(&isr_stream);
      }

      TEST_CHECK(find_heap_by_name("KRN_HEAP", &krn_info) >= 0);
      TEST_CHECK(krn_info.alloc_count == 0u && krn_info.free_bytes == krn_init_free);
    }
  }

  /* Row 1: TX on Flash & WT -> zero-copy, 0 cache ops, 0 heap allocs */
  g_clean_calls = 0u;
  g_invalidate_calls = 0u;
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro + 4u, 48u, 4u, false, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && info.coherent && g_clean_calls == 0u && g_invalidate_calls == 0u);
  TEST_CHECK(os_dma_mapping_complete(&map, 48u, true).code == OS_OK);
  TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);

  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_d2_wt_ram + 3u, 25u, 1u, false, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && g_clean_calls == 0u && g_invalidate_calls == 0u);
  TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);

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
  TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && g_clean_calls == 1u);
  TEST_CHECK(info.bus_addr == (uintptr_t)(g_axi_cpu_cache + 7u) + (uintptr_t)0x10000000u);
  TEST_CHECK(memcmp(resolve_bus_backing_ptr(info.bus_addr), g_axi_cpu_cache + 7u, 20u) == 0);
  TEST_CHECK(g_axi_cpu_cache[0] == 0x5Au && g_axi_cpu_cache[6] == 0x5Au);
  TEST_CHECK(g_axi_cpu_cache[27] == 0x5Au && g_axi_cpu_cache[31] == 0x5Au);
  TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);

  /* Row 3: TX unreachable (DTCM for DMA1; FLASH for BDMA) & unaligned word TX */
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_dtcm_cpu, 32u, 1u, false, &map).code == OS_DMA_UNREACHABLE);
  TEST_CHECK(os_dma_prepare_tx(MASTER_BDMA, g_flash_ro, 32u, 1u, false, &map).code == OS_DMA_UNREACHABLE);
  TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_d2_wt_ram + 1u, 16u, 4u, false, &map).code == OS_ALIGNMENT_ERROR);

  /* Row 3B: BDMA reading FLASH / AXI & writing DTCM with dynamic bounce ->
   * routes automatically to D3_SRAM4 independent heap, zero leak on release!
   */
  {
    os_dma_heap_info d3_before;
    os_dma_heap_info d3_during;
    os_dma_heap_info d3_after;

    TEST_CHECK(find_heap_by_name("D3_SRAM4", &d3_before) >= 0);

    /* BDMA TX from unreachable FLASH -> D3_SRAM4 heap */
    TEST_CHECK(os_dma_prepare_tx(MASTER_BDMA, g_flash_ro + 8u, 40u, 4u, true, &map).code == OS_OK);
    TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
    TEST_CHECK(info.bounced);
    TEST_CHECK(info.cpu_addr >= g_d3_sram4_ram &&
               info.cpu_addr < g_d3_sram4_ram + D3_HEAP_SIZE);
    TEST_CHECK(memcmp(info.cpu_addr, g_flash_ro + 8u, 40u) == 0);
    TEST_CHECK(find_heap_by_name("D3_SRAM4", &d3_during) >= 0);
    TEST_CHECK(d3_during.alloc_count == 1u && d3_during.free_bytes < d3_before.free_bytes);
    TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);
    TEST_CHECK(find_heap_by_name("D3_SRAM4", &d3_after) >= 0);
    TEST_CHECK(d3_after.alloc_count == 0u && d3_after.free_bytes == d3_before.free_bytes);

    /* BDMA RX into unreachable DTCM -> D3_SRAM4 heap, 1024B single unfragmented block! */
    memset(g_dtcm_cpu, 0xCC, 1100u);
    TEST_CHECK(os_dma_prepare_rx(MASTER_BDMA, g_dtcm_cpu + 5u, 1024u, 1u, true, &map).code == OS_OK);
    TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
    TEST_CHECK(info.bounced && info.length == 1024u);
    TEST_CHECK(info.cpu_addr >= g_d3_sram4_ram &&
               info.cpu_addr < g_d3_sram4_ram + D3_HEAP_SIZE);
    for (i = 0u; i < 1024u; i++)
      {
        resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)(0x21u + (i & 0x7Fu));
      }
    TEST_CHECK(os_dma_mapping_complete(&map, 1024u, true).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);
    TEST_CHECK(g_dtcm_cpu[0] == 0xCCu && g_dtcm_cpu[4] == 0xCCu && g_dtcm_cpu[1029] == 0xCCu);
    for (i = 0u; i < 1024u; i++)
      {
        TEST_CHECK(g_dtcm_cpu[5u + i] == (uint8_t)(0x21u + (i & 0x7Fu)));
      }
    TEST_CHECK(find_heap_by_name("D3_SRAM4", &d3_after) >= 0);
    TEST_CHECK(d3_after.alloc_count == 0u && d3_after.free_bytes == d3_before.free_bytes);
  }

  /* Row 4: Large packet (> 512B) streaming TX from DTCM via WB KRN_HEAP
   * bounces in a SINGLE unfragmented transfer (no 512B chopping!) and restores 100% free_bytes!
   */
  {
    os_dma_heap_info krn_before;
    os_dma_heap_info krn_after;
    uint8_t wire_out[1024];
    uint32_t out_pos = 0u;
    uint32_t steps = 0u;

    TEST_CHECK(find_heap_by_name("KRN_HEAP", &krn_before) >= 0);
    for (i = 0u; i < 1024u; i++)
      {
        g_dtcm_cpu[i] = (uint8_t)(0x33u + (i & 0x7Fu));
      }
    TEST_CHECK(os_dma_stream_init_tx(&stream, MASTER_DMA1, g_dtcm_cpu, 1024u, 1u, 0u, true).code == OS_OK);
    while (stream.offset < stream.total_len)
      {
        TEST_CHECK(os_dma_stream_next(&stream, &info).code == OS_OK);
        TEST_CHECK(info.bounced &&
                   info.cpu_addr >= g_axi_cpu_cache + AXI_HEAP_OFFSET &&
                   info.cpu_addr < g_axi_cpu_cache + AXI_SIZE);
        memcpy(wire_out + out_pos, resolve_bus_backing_ptr(info.bus_addr), info.length);
        out_pos += info.length;
        TEST_CHECK(os_dma_stream_complete_step(&stream, info.length, true).code == OS_OK);
        steps++;
      }
    os_dma_stream_close(&stream);
    TEST_CHECK(steps == 1u && out_pos == 1024u && memcmp(wire_out, g_dtcm_cpu, 1024u) == 0);
    TEST_CHECK(find_heap_by_name("KRN_HEAP", &krn_after) >= 0);
    TEST_CHECK(krn_after.alloc_count == 0u && krn_after.free_bytes == krn_before.free_bytes);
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
  TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
  TEST_CHECK(!info.bounced && g_invalidate_calls == 1u);
  for (i = 0u; i < 64u; i++)
    {
      resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)(0x80u + i);
    }
  g_axi_cpu_cache[260u] = 0x99u;
  TEST_CHECK(os_dma_mapping_complete(&map, 64u, true).code == OS_OK);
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
  TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);

  /* Row 6A: RX on WB AXI_SRAM with UNALIGNED small buffer [512+7 .. 512+26)
   * Sharing the EXACT SAME 32B cache line [512..544) with dirty CPU canary bytes,
   * using the dynamic WB heap bounce (Invalidate on isolated block + CPU memcpy)!
   */
  memset(g_axi_bus_ram + 512u, 0x00, 64u);
  memset(g_axi_cpu_cache + 512u, 0xC5, 64u);

  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_axi_cpu_cache + 512u + 7u, 19u, 1u, false, &map).code == OS_ALIGNMENT_ERROR);

  TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_axi_cpu_cache + 512u + 7u, 19u, 1u, true, &map).code == OS_OK);
  TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK);
  TEST_CHECK(info.bounced);
  for (i = 0u; i < 19u; i++)
    {
      resolve_bus_backing_ptr(info.bus_addr)[i] = (uint8_t)(0x40u + i);
    }
  TEST_CHECK(os_dma_mapping_complete(&map, 19u, true).code == OS_OK);
  TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);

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
   *   bounces cleanly with zero byte shift!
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

  /* Row 8: RX into unreachable DTCM -> dynamic WB heap bounce */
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

  /* Row 9: Single-ring circular RX helper + os_dma_update_window_policy() hot update
   * (Verifies P0-2 fix: in-place policy update while another peripheral actively
   * holds a bounced mapping AND an independent heap allocation NEVER returns OS_BUSY,
   * leaves existing allocations intact, and takes effect immediately!)
   */
  {
    static _Alignas(64) uint8_t s_ext_sdram[512];
    os_memory_window ext_wins[7];
    os_memory_topology ext_topo = topo;
    os_dma_mapping held_map = OS_DMA_MAPPING_NONE;
    os_dma_mapping_info held_info;
    uint8_t *held_eth_buf = NULL;
    uintptr_t circ_bus = 0u;
    const os_memory_topology *live_topo;

    /* Direct 32B-aligned WB circular RX */
    g_clean_invalidate_calls = 0u;
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_axi_cpu_cache + 2048u, 128u, 1u, 65535u,
        &circ_bus).code == OS_OK);
    TEST_CHECK(circ_bus == (uintptr_t)(g_axi_cpu_cache + 2048u) + (uintptr_t)0x10000000u);
    TEST_CHECK(g_clean_invalidate_calls == 1u);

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

    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_axi_cpu_cache + 2048u + 4u, 128u, 1u, 65535u,
        &circ_bus).code == OS_ALIGNMENT_ERROR);
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_axi_cpu_cache + 2048u, 100u, 1u, 65535u,
        &circ_bus).code == OS_ALIGNMENT_ERROR);
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_dtcm_cpu, 128u, 1u, 65535u,
        &circ_bus).code == OS_DMA_UNREACHABLE);
    TEST_CHECK(os_dma_prepare_circular_rx(
        MASTER_DMA1, g_flash_ro, 64u, 1u, 65535u,
        &circ_bus).code == OS_PERMISSION_DENIED);

    /* Register FMC_SDRAM initially as READ-ONLY / NONE (before SDRAM controller init) */
    memcpy(ext_wins, windows, sizeof(windows));
    ext_wins[6] = (os_memory_window)
    {
      .name = "FMC_SDRAM",
      .cpu_base = (uintptr_t)s_ext_sdram,
      .dma_base = (uintptr_t)s_ext_sdram,
      .size = sizeof(s_ext_sdram),
      .master_mask = (UINT64_C(1) << MASTER_DMA1),
      .access = OS_MEMORY_ACCESS_READ,
      .cache_policy = OS_CACHE_POLICY_NONE,
      .cache_line_bytes = 0u
    };
    ext_topo.windows = ext_wins;
    ext_topo.window_count = 7u;
    TEST_CHECK(os_dma_set_memory_topology(&ext_topo).code == OS_OK);

    /* Hold BOTH an active bounced DMA mapping AND an active D2_SRAM heap block */
    TEST_CHECK(os_dma_alloc(MASTER_ETH_DMA, OS_DMA_ALLOC_FAST, 128u, 32u, &held_eth_buf, NULL).code == OS_OK);
    memset(held_eth_buf, 0x5Eu, 128u);
    TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, g_dtcm_cpu, 64u, 1u, true, &held_map).code == OS_OK);
    TEST_CHECK(os_dma_mapping_get_info(&held_map, &held_info).code == OS_OK && held_info.bounced);

    /* Before hot update: RX into FMC_SDRAM is denied (READ-only) */
    TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, s_ext_sdram, 64u, 1u, true, &map).code == OS_PERMISSION_DENIED);

    /* Invalid hot update checks (legacy 0x8 bit rejected, unknown base rejected) */
    TEST_CHECK(os_dma_update_window_policy(
        (uintptr_t)s_ext_sdram, sizeof(s_ext_sdram),
        (uint8_t)(OS_MEMORY_ACCESS_RW | 0x8u),
        OS_CACHE_POLICY_NONE, 0u).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_update_window_policy(
        (uintptr_t)s_ext_sdram + 4u, sizeof(s_ext_sdram),
        OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 0u).code == OS_NOT_FOUND);

    /* P2-3: Full topology replacement MUST return OS_BUSY while any mapping is in use */
    TEST_CHECK(os_dma_set_memory_topology(&ext_topo).code == OS_BUSY);

    /* Hot update FMC_SDRAM to RW | WRITE_THROUGH(32B) WHILE held_map is active!
     * MUST succeed with OS_OK (NEVER OS_BUSY!), NEVER implicitly create a heap!
     */
    TEST_CHECK(os_dma_heap_count() == 3u);
    TEST_CHECK(os_dma_update_window_policy(
        (uintptr_t)s_ext_sdram, sizeof(s_ext_sdram),
        OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_WRITE_THROUGH, CACHE_LINE).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 3u);

    live_topo = os_dma_get_memory_topology();
    TEST_CHECK(live_topo != NULL && live_topo->window_count == 7u);
    TEST_CHECK(live_topo->windows[6].access == OS_MEMORY_ACCESS_RW);
    TEST_CHECK(live_topo->windows[6].cache_policy == OS_CACHE_POLICY_WRITE_THROUGH);
    TEST_CHECK(live_topo->windows[6].cache_line_bytes == CACHE_LINE);

    /* Now RX into 32B-aligned FMC_SDRAM succeeds immediately! */
    TEST_CHECK(os_dma_prepare_rx(MASTER_DMA1, s_ext_sdram, 64u, 1u, false, &map).code == OS_OK);
    TEST_CHECK(os_dma_mapping_get_info(&map, &info).code == OS_OK && !info.bounced);
    TEST_CHECK(os_dma_mapping_complete(&map, 64u, true).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(&map).code == OS_OK);

    /* Verify held_map and held_eth_buf remained 100% intact across hot policy update! */
    for (i = 0u; i < 64u; i++)
      {
        resolve_bus_backing_ptr(held_info.bus_addr)[i] = (uint8_t)(0x90u + i);
      }
    TEST_CHECK(os_dma_mapping_complete(&held_map, 64u, true).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(&held_map).code == OS_OK);
    for (i = 0u; i < 64u; i++)
      {
        TEST_CHECK(g_dtcm_cpu[i] == (uint8_t)(0x90u + i));
      }
    for (i = 0u; i < 128u; i++)
      {
        TEST_CHECK(held_eth_buf[i] == 0x5Eu);
      }
    TEST_CHECK(os_dma_free(held_eth_buf).code == OS_OK);

    /* Switch back to base topology while verifying existing heaps preserve cleanly */
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    /* P1-3 third tie-breaker: equal preference & equal popcount(master_mask) -> larger size wins! */
    {
      static _Alignas(64) uint8_t s_tie_small[256];
      static _Alignas(64) uint8_t s_tie_large[1024];
      os_memory_window tie_wins[2];
      os_dma_heap_desc tie_heaps[2];
      os_memory_topology tie_topo;
      uint8_t *p_tie = NULL;

      memset(tie_wins, 0, sizeof(tie_wins));
      memset(tie_heaps, 0, sizeof(tie_heaps));
      /* Put SMALL heap at lower slot index 0, LARGE heap at slot index 1 */
      tie_wins[0].name = "TIE_SMALL";
      tie_wins[0].cpu_base = (uintptr_t)s_tie_small;
      tie_wins[0].dma_base = (uintptr_t)s_tie_small;
      tie_wins[0].size = sizeof(s_tie_small);
      tie_wins[0].master_mask = UINT64_C(1) << MASTER_BDMA;
      tie_wins[0].access = OS_MEMORY_ACCESS_RW;
      tie_wins[0].cache_policy = OS_CACHE_POLICY_NONE;

      tie_wins[1].name = "TIE_LARGE";
      tie_wins[1].cpu_base = (uintptr_t)s_tie_large;
      tie_wins[1].dma_base = (uintptr_t)s_tie_large;
      tie_wins[1].size = sizeof(s_tie_large);
      tie_wins[1].master_mask = UINT64_C(1) << MASTER_BDMA;
      tie_wins[1].access = OS_MEMORY_ACCESS_RW;
      tie_wins[1].cache_policy = OS_CACHE_POLICY_NONE;

      tie_heaps[0].name = "TIE_SMALL";
      tie_heaps[0].cpu_base = (uintptr_t)s_tie_small;
      tie_heaps[0].dma_base = (uintptr_t)s_tie_small;
      tie_heaps[0].size = sizeof(s_tie_small);
      tie_heaps[0].master_mask = UINT64_C(1) << MASTER_BDMA;
      tie_heaps[0].preference = 2u;

      tie_heaps[1].name = "TIE_LARGE";
      tie_heaps[1].cpu_base = (uintptr_t)s_tie_large;
      tie_heaps[1].dma_base = (uintptr_t)s_tie_large;
      tie_heaps[1].size = sizeof(s_tie_large);
      tie_heaps[1].master_mask = UINT64_C(1) << MASTER_BDMA;
      tie_heaps[1].preference = 2u;

      memset(&tie_topo, 0, sizeof(tie_topo));
      tie_topo.windows = tie_wins;
      tie_topo.window_count = 2u;
      tie_topo.heaps = tie_heaps;
      tie_topo.heap_count = 2u;
      TEST_CHECK(os_dma_set_memory_topology(&tie_topo).code == OS_OK);
      TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, 64u, 32u, &p_tie, NULL).code == OS_OK);
      TEST_CHECK(p_tie >= s_tie_large && p_tie < s_tie_large + sizeof(s_tie_large));
      TEST_CHECK(os_dma_free(p_tie).code == OS_OK);

      TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
    }
  }

  /* Row 10: Double-free / uninitialized protection + dynamic max_bounce_block */
  TEST_CHECK(os_dma_max_bounce_block(MASTER_DMA1) >= 1536u);
  TEST_CHECK(os_dma_max_bounce_block(MASTER_BDMA) >= 1536u);
  TEST_CHECK(os_dma_max_bounce_block(0u) == 0u);
  {
    os_dma_mapping map_a = OS_DMA_MAPPING_NONE;
    os_dma_mapping map_b = OS_DMA_MAPPING_NONE;

    /* Uninitialized / NONE mapping rejected cleanly */
    TEST_CHECK(!os_dma_mapping_is_active(&map_a));
    TEST_CHECK(os_dma_mapping_get_info(&map_a, &info).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_complete(&map_a, 16u, true).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_release(&map_a).code == OS_NOT_FOUND);

    TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro, 16u, 4u, false, &map_a).code == OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&map_a));
    TEST_CHECK(os_dma_mapping_release(&map_a).code == OS_OK);
    TEST_CHECK(!os_dma_mapping_is_active(&map_a));
    /* Double-free / post-release rejected */
    TEST_CHECK(os_dma_mapping_get_info(&map_a, &info).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_complete(&map_a, 16u, true).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_release(&map_a).code == OS_NOT_FOUND);

    TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro + 32u, 16u, 4u, false, &map_b).code == OS_OK);
    TEST_CHECK(os_dma_mapping_is_active(&map_b) && !os_dma_mapping_is_active(&map_a));
    TEST_CHECK(os_dma_mapping_get_info(&map_a, &info).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_complete(&map_a, 16u, true).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_release(&map_a).code == OS_NOT_FOUND);
    TEST_CHECK(os_dma_mapping_get_info(&map_b, &info).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(&map_b).code == OS_OK);
  }

  /* =========================================================================
   * Test 13: Post-link v3 adaptive-capacity os_onchip_heap_table_header ABI
   *          (40 B nameless entries + /memory-windows Resource Tree derivation)
   * ========================================================================= */
  {
    typedef struct test_onchip_table_8
    {
      os_onchip_heap_table_header hdr;
      os_onchip_heap_entry entries[8];
    } test_onchip_table_8;

    typedef struct test_onchip_table_16
    {
      os_onchip_heap_table_header hdr;
      os_onchip_heap_entry entries[16];
    } test_onchip_table_16;

    typedef struct test_onchip_table_300
    {
      os_onchip_heap_table_header hdr;
      os_onchip_heap_entry entries[300];
    } test_onchip_table_300;

    test_onchip_table_8 tbl;
    test_onchip_table_8 bad;
    test_onchip_table_16 big;
    test_onchip_table_300 *huge_tbl;
    const uint8_t *raw;
    uint32_t crc;
    size_t k;

    _Static_assert(sizeof(os_onchip_heap_entry) == 40u,
                   "v3 os_onchip_heap_entry must be 40 bytes");

    /* Helper inline CRC-32 over bytes [12 .. total_bytes - 1] */
    memset(&tbl, 0, sizeof(tbl));
    tbl.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    tbl.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    tbl.hdr.capacity = 8u;
    tbl.hdr.count = 2u;
    tbl.hdr.reserved = 0u;

    tbl.entries[0].cpu_base = (uint64_t)(uintptr_t)g_d2_sram_cpu_cache;
    tbl.entries[0].dma_base = (uint64_t)(uintptr_t)g_d2_sram_cpu_cache + UINT64_C(0x20000000);
    tbl.entries[0].size = (uint64_t)D2_HEAP_SIZE;
    tbl.entries[0].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                                 (UINT64_C(1) << MASTER_ETH_DMA);
    tbl.entries[0].preference = 2u;

    tbl.entries[1].cpu_base = (uint64_t)(uintptr_t)g_d3_sram4_ram;
    tbl.entries[1].dma_base = (uint64_t)(uintptr_t)g_d3_sram4_ram;
    tbl.entries[1].size = (uint64_t)D3_HEAP_SIZE;
    tbl.entries[1].master_mask = (UINT64_C(1) << MASTER_BDMA);
    tbl.entries[1].preference = 2u;

    raw = (const uint8_t *)&tbl;
    crc = UINT32_C(0xFFFFFFFF);
    for (k = 12u; k < sizeof(tbl); k++)
      {
        int bit;
        crc ^= (uint32_t)raw[k];
        for (bit = 0; bit < 8; bit++)
          {
            crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
          }
      }
    tbl.hdr.crc32 = crc ^ UINT32_C(0xFFFFFFFF);

    /* Valid v3 table (capacity=8, count=2) and os_onchip_heap_table_entries() helper */
    TEST_CHECK(os_dma_validate_onchip_heap_table(&tbl.hdr).code == OS_OK);
    TEST_CHECK(os_onchip_heap_table_entries(&tbl.hdr) == &tbl.entries[0]);

    /* Valid empty v3 table (capacity=8, count=0) */
    memset(&bad, 0, sizeof(bad));
    bad.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    bad.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    bad.hdr.capacity = 8u;
    bad.hdr.count = 0u;
    {
      const uint8_t *zraw = (const uint8_t *)&bad;
      uint32_t zcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          zcrc ^= (uint32_t)zraw[k];
          for (bit = 0; bit < 8; bit++)
            {
              zcrc = (zcrc & 1u) != 0u ? ((zcrc >> 1) ^ UINT32_C(0xEDB88320)) : (zcrc >> 1);
            }
        }
      bad.hdr.crc32 = zcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_OK);

    /* Large chip adaptive capacity=16 with 16 active entries */
    memset(&big, 0, sizeof(big));
    big.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    big.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    big.hdr.capacity = 16u;
    big.hdr.count = 16u;
    for (i = 0u; i < 16u; i++)
      {
        big.entries[i].cpu_base = UINT64_C(0x40000000) + (uint64_t)i * UINT64_C(0x10000);
        big.entries[i].dma_base = UINT64_C(0x50000000) + (uint64_t)i * UINT64_C(0x10000);
        big.entries[i].size = UINT64_C(0x4000);
        big.entries[i].master_mask = UINT64_C(1) << (i + 1u);
        big.entries[i].preference = 2u;
      }
    {
      const uint8_t *braw = (const uint8_t *)&big;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(big); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      big.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&big.hdr).code == OS_OK);
    TEST_CHECK(os_onchip_heap_table_entries(&big.hdr)[15].cpu_base ==
               UINT64_C(0x40000000) + UINT64_C(15) * UINT64_C(0x10000));

    /* Capacity > 256 (300) MUST succeed now that arbitrary 256 cap is deleted! */
    huge_tbl = (test_onchip_table_300 *)calloc(1u, sizeof(*huge_tbl));
    TEST_CHECK(huge_tbl != NULL);
    huge_tbl->hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    huge_tbl->hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    huge_tbl->hdr.capacity = 300u;
    huge_tbl->hdr.count = 1u;
    huge_tbl->entries[0].cpu_base = UINT64_C(0x40000000);
    huge_tbl->entries[0].dma_base = UINT64_C(0x40000000);
    huge_tbl->entries[0].size = UINT64_C(0x1000);
    huge_tbl->entries[0].master_mask = UINT64_C(1);
    huge_tbl->entries[0].preference = 2u;
    {
      const uint8_t *hraw = (const uint8_t *)huge_tbl;
      uint32_t hcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(*huge_tbl); k++)
        {
          int bit;
          hcrc ^= (uint32_t)hraw[k];
          for (bit = 0; bit < 8; bit++)
            {
              hcrc = (hcrc & 1u) != 0u ? ((hcrc >> 1) ^ UINT32_C(0xEDB88320)) : (hcrc >> 1);
            }
        }
      huge_tbl->hdr.crc32 = hcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&huge_tbl->hdr).code == OS_OK);
    free(huge_tbl);

    /* Negative checks: NULL, bad magic, old version=1/2, capacity=0,
     * reserved!=0, bad CRC32, count > capacity, bad entry fields, overlap */
    TEST_CHECK(os_dma_validate_onchip_heap_table(NULL).code == OS_INVALID_ARGUMENT);

    bad = tbl;
    bad.hdr.magic ^= 1u;
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    bad = tbl;
    bad.hdr.version = 1u;
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    bad = tbl;
    bad.hdr.version = 2u;
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    bad = tbl;
    bad.hdr.capacity = 0u;
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    bad = tbl;
    bad.hdr.reserved = 1u;
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    bad = tbl;
    bad.hdr.crc32 ^= UINT32_C(0x80000000);
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Mutating payload byte without updating CRC32 fails */
    bad = tbl;
    bad.entries[0].size -= 32u;
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Count out of bounds (> capacity) even with matching CRC32 fails */
    bad = tbl;
    bad.hdr.count = bad.hdr.capacity + 1u;
    {
      const uint8_t *braw = (const uint8_t *)&bad;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      bad.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Overlapping entries with matching CRC32 fails */
    bad = tbl;
    bad.entries[1].cpu_base = bad.entries[0].cpu_base + 64u;
    bad.entries[1].size = 256u;
    {
      const uint8_t *braw = (const uint8_t *)&bad;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      bad.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Zero size or zero master_mask with matching CRC32 fails */
    bad = tbl;
    bad.entries[1].master_mask = 0ULL;
    {
      const uint8_t *braw = (const uint8_t *)&bad;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      bad.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Entry cpu_base == 0 with matching CRC32 fails */
    bad = tbl;
    bad.entries[0].cpu_base = 0ULL;
    {
      const uint8_t *braw = (const uint8_t *)&bad;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      bad.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Entry size < 64 with matching CRC32 fails */
    bad = tbl;
    bad.entries[0].size = 32ULL;
    {
      const uint8_t *braw = (const uint8_t *)&bad;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      bad.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);

    /* Non-zero entry reserved[] byte with matching CRC32 fails */
    bad = tbl;
    bad.entries[0].reserved[6] = 0x5Au;
    {
      const uint8_t *braw = (const uint8_t *)&bad;
      uint32_t bcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(bad); k++)
        {
          int bit;
          bcrc ^= (uint32_t)braw[k];
          for (bit = 0; bit < 8; bit++)
            {
              bcrc = (bcrc & 1u) != 0u ? ((bcrc >> 1) ^ UINT32_C(0xEDB88320)) : (bcrc >> 1);
            }
        }
      bad.hdr.crc32 = bcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_validate_onchip_heap_table(&bad.hdr).code == OS_CONFIG_CONFLICT);
  }

  /* =========================================================================
   * Test 14: Path B SDRAM runtime sub-range mount / canary / unmount +
   *          runtime D3_SRAM4 unregister + custom register takeover
   * ========================================================================= */
  {
    os_memory_window sdram_wins[7];
    os_memory_topology sdram_topo;
    os_dma_heap_desc sdram_desc;
    os_dma_heap_desc bad_desc;
    os_dma_heap_info hinfo;
    uint8_t *p_sdram_a = NULL;
    uint8_t *p_sdram_b = NULL;
    uint8_t *p_krn = NULL;
    uint8_t *p_tier0 = NULL;
    uint8_t *p_tier1_a = NULL;
    uint8_t *p_tier1_b = NULL;
    uint8_t *p_tier2 = NULL;
    uint8_t *p_eth = NULL;
    uint8_t *p_bdma = NULL;
    uintptr_t dma_addr = 0u;
    size_t sdram_init_free;

    /* Fill front 6 KB (Path B dynamic payload reserved region) with 0xA5 canary */
    memset(g_sdram_cpu_cache, 0xA5u, SDRAM_AOT_RESERVE);
    memset(g_sdram_bus_ram, 0xA5u, SDRAM_AOT_RESERVE);
    memset(g_sdram_cpu_cache + SDRAM_AOT_RESERVE, 0x00u, SDRAM_HEAP_SIZE);
    memset(g_sdram_bus_ram + SDRAM_AOT_RESERVE, 0x00u, SDRAM_HEAP_SIZE);

    memcpy(sdram_wins, windows, sizeof(windows));
    /* Window 6: FMC_SDRAM initially guarded NONE before Stage 10 init */
    sdram_wins[6] = (os_memory_window)
    {
      .name = "FMC_SDRAM",
      .cpu_base = (uintptr_t)g_sdram_cpu_cache,
      .dma_base = (uintptr_t)g_sdram_cpu_cache + (uintptr_t)0x30000000u,
      .size = SDRAM_TOTAL_SIZE,
      .master_mask = (UINT64_C(1) << MASTER_DMA1) |
                     (UINT64_C(1) << MASTER_DMA2),
      .access = OS_MEMORY_ACCESS_NONE,
      .cache_policy = OS_CACHE_POLICY_NONE,
      .cache_line_bytes = 0u
    };

    /* Path B runtime descriptor for sub-range sdram_heap [base + 6KB, +10KB) */
    memset(&sdram_desc, 0, sizeof(sdram_desc));
    sdram_desc.name = "sdram_heap";
    sdram_desc.cpu_base = (uintptr_t)(g_sdram_cpu_cache + SDRAM_AOT_RESERVE);
    sdram_desc.dma_base = (uintptr_t)(g_sdram_cpu_cache + SDRAM_AOT_RESERVE) +
                          (uintptr_t)0x30000000u;
    sdram_desc.size = SDRAM_HEAP_SIZE;
    sdram_desc.master_mask = (UINT64_C(1) << MASTER_DMA1) |
                             (UINT64_C(1) << MASTER_DMA2);
    sdram_desc.preference = 1u;
    sdram_desc.use_krn_heap = false;

    memset(&sdram_topo, 0, sizeof(sdram_topo));
    sdram_topo.windows = sdram_wins;
    sdram_topo.window_count = 7u;
    sdram_topo.cache_ops = &g_sim_cache_ops;
    sdram_topo.heaps = heaps;
    sdram_topo.heap_count = 3u;

    /* Initial boot mounts only the 3 on-chip heaps; SDRAM awaits Stage 10 + Path B handoff */
    TEST_CHECK(os_dma_set_memory_topology(&sdram_topo).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 3u);
    TEST_CHECK(find_heap_by_name("sdram_heap", NULL) < 0);

    /* Registering sdram_heap BEFORE MPU/policy upgrade to RW MUST fail! */
    TEST_CHECK(os_dma_register_heap(&sdram_desc).code == OS_PERMISSION_DENIED);
    TEST_CHECK(os_dma_heap_count() == 3u);

    /* Stage 10 FMC SDRAM ready -> hot-update window to RW + WBWA(32B).
     * Must NOT implicitly create any heap!
     */
    TEST_CHECK(os_dma_update_window_policy(
        (uintptr_t)g_sdram_cpu_cache, SDRAM_TOTAL_SIZE,
        OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_WRITE_BACK, CACHE_LINE).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 3u);

    /* Negative os_dma_register_heap() checks */
    TEST_CHECK(os_dma_register_heap(NULL).code == OS_INVALID_ARGUMENT);
    g_host_in_isr = true;
    TEST_CHECK(os_dma_register_heap(&sdram_desc).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    bad_desc = sdram_desc;
    bad_desc.name = "d2_sram"; /* case-insensitive duplicate */
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_CONFIG_CONFLICT);

    bad_desc = sdram_desc;
    bad_desc.name = NULL;
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_INVALID_ARGUMENT);

    bad_desc = sdram_desc;
    bad_desc.name = "";
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_INVALID_ARGUMENT);

    bad_desc = sdram_desc;
    bad_desc.size = SDRAM_HEAP_SIZE + 64u; /* extends past SDRAM window */
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_CONFIG_CONFLICT);

    bad_desc = sdram_desc;
    bad_desc.master_mask |= (UINT64_C(1) << MASTER_BDMA); /* exceeds parent master_mask */
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_CONFIG_CONFLICT);

    bad_desc = sdram_desc;
    bad_desc.dma_base += 0x100u; /* dma_base offset mismatch */
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_CONFIG_CONFLICT);

    /* Register sub-range sdram_heap cleanly after dynamic loader settles its footprint */
    TEST_CHECK(os_dma_register_heap(&sdram_desc).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 4u);
    TEST_CHECK(find_heap_by_name("sdram_heap", &hinfo) >= 0);
    TEST_CHECK(hinfo.cpu_base == (uintptr_t)(g_sdram_cpu_cache + SDRAM_AOT_RESERVE));
    TEST_CHECK(hinfo.total_bytes == SDRAM_HEAP_SIZE);
    TEST_CHECK(hinfo.preference == 1u);
    TEST_CHECK(hinfo.alloc_count == 0u);
    sdram_init_free = hinfo.free_bytes;

    /* Overlapping sub-range inside the same SDRAM window MUST be rejected */
    bad_desc = sdram_desc;
    bad_desc.name = "sdram_overlap";
    bad_desc.cpu_base = (uintptr_t)(g_sdram_cpu_cache + SDRAM_AOT_RESERVE - 128u);
    bad_desc.dma_base = 0u;
    bad_desc.size = 512u;
    TEST_CHECK(os_dma_register_heap(&bad_desc).code == OS_CONFIG_CONFLICT);

    /* Named allocation: os_dma_alloc_from_heap("sdram_heap", ...) + negative checks */
    TEST_CHECK(os_dma_alloc_from_heap(NULL, 64u, 32u, &p_sdram_a, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc_from_heap("", 64u, 32u, &p_sdram_a, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc_from_heap("sdram_heap", 0u, 32u, &p_sdram_a, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc_from_heap("sdram_heap", 64u, 24u, &p_sdram_a, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_alloc_from_heap("no_such_heap", 64u, 32u, &p_sdram_a, NULL).code == OS_NOT_FOUND);
    g_host_in_isr = true;
    TEST_CHECK(os_dma_alloc_from_heap("sdram_heap", 64u, 32u, &p_sdram_a, NULL).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    g_clean_calls = 0u;
    TEST_CHECK(os_dma_alloc_from_heap("sdram_heap", 3000u, 0u, &p_sdram_a, &dma_addr).code == OS_OK);
    TEST_CHECK(p_sdram_a >= g_sdram_cpu_cache + SDRAM_AOT_RESERVE &&
               p_sdram_a + 3000u <= g_sdram_cpu_cache + SDRAM_TOTAL_SIZE);
    TEST_CHECK(((uintptr_t)p_sdram_a % CACHE_LINE) == 0u);
    TEST_CHECK(dma_addr == (uintptr_t)p_sdram_a + (uintptr_t)0x30000000u);
    TEST_CHECK(g_clean_calls >= 1u);
    memset(p_sdram_a, 0x3Cu, 3000u);

    /* Case-insensitive named allocation from SDRAM_HEAP and KRN_HEAP */
    TEST_CHECK(os_dma_alloc_from_heap("SDRAM_HEAP", 4096u, 64u, &p_sdram_b, &dma_addr).code == OS_OK);
    TEST_CHECK(p_sdram_b >= g_sdram_cpu_cache + SDRAM_AOT_RESERVE &&
               p_sdram_b + 4096u <= g_sdram_cpu_cache + SDRAM_TOTAL_SIZE);
    TEST_CHECK(((uintptr_t)p_sdram_b % 64u) == 0u);
    memset(p_sdram_b, 0x71u, 4096u);

    TEST_CHECK(os_dma_alloc_from_heap("KRN_HEAP", 128u, 32u, &p_krn, &dma_addr).code == OS_OK);
    TEST_CHECK(p_krn >= g_axi_cpu_cache + AXI_HEAP_OFFSET &&
               p_krn < g_axi_cpu_cache + AXI_SIZE);
    TEST_CHECK(dma_addr == (uintptr_t)p_krn + (uintptr_t)0x10000000u);
    TEST_CHECK(os_dma_free(p_krn).code == OS_OK);

    /* Unregister while allocations are live MUST return OS_BUSY */
    TEST_CHECK(os_dma_unregister_heap("sdram_heap").code == OS_BUSY);

    /* Free named SDRAM allocations via unified os_dma_free() */
    TEST_CHECK(os_dma_free(p_sdram_a).code == OS_OK);
    TEST_CHECK(os_dma_free(p_sdram_b).code == OS_OK);
    TEST_CHECK(find_heap_by_name("sdram_heap", &hinfo) >= 0);
    TEST_CHECK(hinfo.alloc_count == 0u && hinfo.free_bytes == sdram_init_free);

    /* Front 6 KB Path B dynamic payload canary MUST be 100% untouched! */
    for (i = 0u; i < SDRAM_AOT_RESERVE; i++)
      {
        TEST_CHECK(g_sdram_cpu_cache[i] == 0xA5u);
        TEST_CHECK(g_sdram_bus_ram[i] == 0xA5u);
      }

    /* 3-tier routing & spillover:
     *   Tier 0: KRN_HEAP  (pref=0, 2048B)
     *   Tier 1: sdram_heap (pref=1, 10240B)
     *   Tier 2: D2_SRAM   (pref=2, 4096B) / D3_SRAM4 (pref=2, 2048B)
     */
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 1600u, 32u, &p_tier0, NULL).code == OS_OK);
    TEST_CHECK(p_tier0 >= g_axi_cpu_cache + AXI_HEAP_OFFSET &&
               p_tier0 < g_axi_cpu_cache + AXI_SIZE);

    /* Exhaust Tier 0 -> spills to Tier 1 (sdram_heap, NOT D2_SRAM)! */
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 4096u, 32u, &p_tier1_a, NULL).code == OS_OK);
    TEST_CHECK(p_tier1_a >= g_sdram_cpu_cache + SDRAM_AOT_RESERVE &&
               p_tier1_a < g_sdram_cpu_cache + SDRAM_TOTAL_SIZE);
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 4096u, 32u, &p_tier1_b, NULL).code == OS_OK);
    TEST_CHECK(p_tier1_b >= g_sdram_cpu_cache + SDRAM_AOT_RESERVE &&
               p_tier1_b < g_sdram_cpu_cache + SDRAM_TOTAL_SIZE);

    /* Exhaust Tier 1 too -> spills to Tier 2 (D2_SRAM)! */
    TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 2048u, 32u, &p_tier2, NULL).code == OS_OK);
    TEST_CHECK(p_tier2 >= g_d2_sram_cpu_cache &&
               p_tier2 < g_d2_sram_cpu_cache + D2_HEAP_SIZE);

    /* ETH_DMA and BDMA still route deterministically to D2_SRAM and D3_SRAM4 */
    TEST_CHECK(os_dma_alloc(MASTER_ETH_DMA, OS_DMA_ALLOC_FAST, 256u, 32u, &p_eth, NULL).code == OS_OK);
    TEST_CHECK(p_eth >= g_d2_sram_cpu_cache &&
               p_eth < g_d2_sram_cpu_cache + D2_HEAP_SIZE);
    TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, 256u, 32u, &p_bdma, NULL).code == OS_OK);
    TEST_CHECK(p_bdma >= g_d3_sram4_ram && p_bdma < g_d3_sram4_ram + D3_HEAP_SIZE);

    TEST_CHECK(os_dma_free(p_bdma).code == OS_OK);
    TEST_CHECK(os_dma_free(p_eth).code == OS_OK);
    TEST_CHECK(os_dma_free(p_tier2).code == OS_OK);
    TEST_CHECK(os_dma_free(p_tier1_b).code == OS_OK);
    TEST_CHECK(os_dma_free(p_tier1_a).code == OS_OK);
    TEST_CHECK(os_dma_free(p_tier0).code == OS_OK);

    /* Unregister negative checks & clean teardown + re-register slot reuse */
    TEST_CHECK(os_dma_unregister_heap(NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_unregister_heap("").code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_unregister_heap("KRN_HEAP").code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_unregister_heap("no_such_heap").code == OS_NOT_FOUND);
    g_host_in_isr = true;
    TEST_CHECK(os_dma_unregister_heap("sdram_heap").code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    TEST_CHECK(os_dma_unregister_heap("sdram_heap").code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 3u);
    TEST_CHECK(os_dma_alloc_from_heap("sdram_heap", 64u, 32u, &p_sdram_a, NULL).code == OS_NOT_FOUND);

    /* Re-register sdram_heap to verify clean slot reuse */
    TEST_CHECK(os_dma_register_heap(&sdram_desc).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 4u);
    TEST_CHECK(os_dma_unregister_heap("sdram_heap").code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 3u);

    /* Runtime D3_SRAM4 escape-hatch takeover:
     * unregister auto-derived D3_SRAM4 -> carve front 512B for custom mailbox ->
     * register remaining [base + 512, +1536) as custom D3_SRAM4 sub-heap!
     */
    {
      const size_t d3_mailbox_bytes = 512u;
      os_dma_heap_desc d3_custom;
      uint8_t *p_d3_custom = NULL;

      TEST_CHECK(os_dma_unregister_heap("D3_SRAM4").code == OS_OK);
      TEST_CHECK(os_dma_heap_count() == 2u);
      TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, 128u, 32u, &p_d3_custom, NULL).code == OS_DMA_UNREACHABLE);

      memset(g_d3_sram4_ram, 0x5Au, d3_mailbox_bytes);
      memset(&d3_custom, 0, sizeof(d3_custom));
      d3_custom.name = "D3_SRAM4_SUB";
      d3_custom.cpu_base = (uintptr_t)(g_d3_sram4_ram + d3_mailbox_bytes);
      d3_custom.dma_base = (uintptr_t)(g_d3_sram4_ram + d3_mailbox_bytes);
      d3_custom.size = D3_HEAP_SIZE - d3_mailbox_bytes;
      d3_custom.master_mask = (UINT64_C(1) << MASTER_BDMA);
      d3_custom.preference = 2u;
      d3_custom.use_krn_heap = false;

      TEST_CHECK(os_dma_register_heap(&d3_custom).code == OS_OK);
      TEST_CHECK(os_dma_heap_count() == 3u);

      TEST_CHECK(os_dma_alloc(MASTER_BDMA, OS_DMA_ALLOC_FAST, 256u, 32u, &p_d3_custom, &dma_addr).code == OS_OK);
      TEST_CHECK(p_d3_custom >= g_d3_sram4_ram + d3_mailbox_bytes &&
                 p_d3_custom + 256u <= g_d3_sram4_ram + D3_HEAP_SIZE);
      TEST_CHECK(dma_addr == (uintptr_t)p_d3_custom);
      memset(p_d3_custom, 0xC3u, 256u);

      TEST_CHECK(os_dma_free(p_d3_custom).code == OS_OK);
      TEST_CHECK(os_dma_unregister_heap("D3_SRAM4_SUB").code == OS_OK);

      /* Verify front 512B mailbox canary remained 100% untouched */
      for (i = 0u; i < d3_mailbox_bytes; i++)
        {
          TEST_CHECK(g_d3_sram4_ram[i] == 0x5Au);
        }
    }

    /* Verify front 6 KB Path B reserved canary remained 100% untouched throughout! */
    for (i = 0u; i < SDRAM_AOT_RESERVE; i++)
      {
        TEST_CHECK(g_sdram_cpu_cache[i] == 0xA5u);
        TEST_CHECK(g_sdram_bus_ram[i] == 0xA5u);
      }
  }

  /* =========================================================================
   * Test 15: 64 Concurrent Active os_dma_mapping Stress Test (> old cap 32!)
   * ========================================================================= */
  {
    os_dma_mapping maps[64];

    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
    for (i = 0u; i < 64u; i++)
      {
        maps[i] = OS_DMA_MAPPING_NONE;
        if (i < 48u)
          {
            /* 48 concurrent zero-copy TX mappings */
            TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_flash_ro + (i * 8u), 8u, 4u,
                                         false, &maps[i]).code == OS_OK);
          }
        else
          {
            /* 16 concurrent bounced TX mappings from DTCM */
            TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, g_dtcm_cpu + (i - 48u) * 32u, 32u, 4u,
                                         true, &maps[i]).code == OS_OK);
          }
        TEST_CHECK(os_dma_mapping_is_active(&maps[i]));
        TEST_CHECK(os_dma_mapping_get_info(&maps[i], &info).code == OS_OK);
        TEST_CHECK(info.bounced == (i >= 48u));
      }

    /* Topology replacement MUST return OS_BUSY while 64 mappings are active */
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_BUSY);

    /* Release all 64 and verify double-free rejection on every slot */
    for (i = 0u; i < 64u; i++)
      {
        TEST_CHECK(os_dma_mapping_complete(&maps[i], i < 48u ? 8u : 32u, true).code == OS_OK);
        TEST_CHECK(os_dma_mapping_release(&maps[i]).code == OS_OK);
        TEST_CHECK(!os_dma_mapping_is_active(&maps[i]));
        TEST_CHECK(os_dma_mapping_release(&maps[i]).code == OS_NOT_FOUND);
      }

    /* Once all 64 are released, topology replacement succeeds immediately */
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  }

  /* =========================================================================
   * Test 16: 72 Dynamic Windows + 20(+1) Dynamic Heaps Stress Test
   *          (exceeds old 64 windows & 12 heaps + exercises >16 cand slowpath!)
   * ========================================================================= */
  {
    enum { STRESS_WINS = 72, STRESS_HEAPS = 20, WIN_BYTES = 512 };
    static _Alignas(64) uint8_t s_stress_arena[STRESS_WINS][WIN_BYTES];
    static char s_win_names[STRESS_WINS][24];
    static char s_heap_names[STRESS_HEAPS + 1][24];
    os_memory_window s_wins[STRESS_WINS];
    os_dma_heap_desc s_heaps[STRESS_HEAPS];
    os_dma_heap_desc extra_heap;
    os_memory_topology stress_topo;
    uint8_t *ptrs[STRESS_HEAPS + 1];
    uint8_t *spill_ptrs[STRESS_HEAPS + 1];
    const os_memory_topology *live;

    memset(s_wins, 0, sizeof(s_wins));
    memset(s_heaps, 0, sizeof(s_heaps));
    memset(ptrs, 0, sizeof(ptrs));
    memset(spill_ptrs, 0, sizeof(spill_ptrs));

    for (i = 0u; i < STRESS_WINS; i++)
      {
        snprintf(s_win_names[i], sizeof(s_win_names[i]), "STRESS_WIN_%02u", (unsigned)i);
        s_wins[i].name = s_win_names[i];
        s_wins[i].cpu_base = (uintptr_t)s_stress_arena[i];
        s_wins[i].dma_base = (uintptr_t)s_stress_arena[i];
        s_wins[i].size = WIN_BYTES;
        s_wins[i].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                                (UINT64_C(1) << MASTER_DMA2);
        s_wins[i].access = OS_MEMORY_ACCESS_RW;
        s_wins[i].cache_policy = OS_CACHE_POLICY_NONE;
        s_wins[i].cache_line_bytes = 0u;
      }

    for (i = 0u; i < STRESS_HEAPS; i++)
      {
        snprintf(s_heap_names[i], sizeof(s_heap_names[i]), "STRESS_HEAP_%02u", (unsigned)i);
        s_heaps[i].name = s_heap_names[i];
        s_heaps[i].cpu_base = (uintptr_t)s_stress_arena[i];
        s_heaps[i].dma_base = (uintptr_t)s_stress_arena[i];
        s_heaps[i].size = WIN_BYTES;
        s_heaps[i].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                                 (UINT64_C(1) << MASTER_DMA2);
        s_heaps[i].preference = (uint8_t)(i % 3u);
        s_heaps[i].use_krn_heap = false;
      }

    memset(&stress_topo, 0, sizeof(stress_topo));
    stress_topo.windows = s_wins;
    stress_topo.window_count = STRESS_WINS;
    stress_topo.cache_ops = NULL;
    stress_topo.heaps = s_heaps;
    stress_topo.heap_count = STRESS_HEAPS;

    /* ISR context guard on os_dma_set_memory_topology() */
    g_host_in_isr = true;
    TEST_CHECK(os_dma_set_memory_topology(&stress_topo).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    TEST_CHECK(os_dma_set_memory_topology(&stress_topo).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == STRESS_HEAPS);

    live = os_dma_get_memory_topology();
    TEST_CHECK(live != NULL && live->window_count == STRESS_WINS &&
               live->heaps == NULL && live->heap_count == 0u);
    TEST_CHECK(strcmp(live->windows[71].name, "STRESS_WIN_71") == 0);

    /* Dynamically register 21st heap at runtime */
    snprintf(s_heap_names[STRESS_HEAPS], sizeof(s_heap_names[STRESS_HEAPS]), "STRESS_HEAP_20");
    memset(&extra_heap, 0, sizeof(extra_heap));
    extra_heap.name = s_heap_names[STRESS_HEAPS];
    extra_heap.cpu_base = (uintptr_t)s_stress_arena[STRESS_HEAPS];
    extra_heap.dma_base = (uintptr_t)s_stress_arena[STRESS_HEAPS];
    extra_heap.size = WIN_BYTES;
    extra_heap.master_mask = (UINT64_C(1) << MASTER_DMA1);
    extra_heap.preference = 2u;
    extra_heap.use_krn_heap = false;
    TEST_CHECK(os_dma_register_heap(&extra_heap).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == STRESS_HEAPS + 1u);
    TEST_CHECK(os_dma_get_memory_topology()->heaps == NULL &&
               os_dma_get_memory_topology()->heap_count == 0u);

    /* Exercise > 16 candidate slowpath in os_dma_max_bounce_block() and os_dma_alloc() */
    TEST_CHECK(os_dma_max_bounce_block(MASTER_DMA1) >= 256u);
    for (i = 0u; i < STRESS_HEAPS + 1u; i++)
      {
        TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 320u, 32u, &spill_ptrs[i], NULL).code == OS_OK);
        TEST_CHECK(spill_ptrs[i] != NULL);
      }
    /* All 21 heaps now have < 320B free -> next 320B alloc MUST return OS_NO_MEMORY */
    {
      uint8_t *oom = NULL;
      TEST_CHECK(os_dma_alloc(MASTER_DMA1, OS_DMA_ALLOC_FAST, 320u, 32u, &oom, NULL).code == OS_NO_MEMORY);
    }
    for (i = 0u; i < STRESS_HEAPS + 1u; i++)
      {
        TEST_CHECK(os_dma_free(spill_ptrs[i]).code == OS_OK);
      }

    /* Named allocation from all 21 heaps */
    for (i = 0u; i < STRESS_HEAPS + 1u; i++)
      {
        TEST_CHECK(os_dma_alloc_from_heap(s_heap_names[i], 128u, 32u,
                                          &ptrs[i], NULL).code == OS_OK);
      }
    for (i = 0u; i < STRESS_HEAPS + 1u; i++)
      {
        TEST_CHECK(os_dma_free(ptrs[i]).code == OS_OK);
      }

    /* Hot-update policy on window #71 (> 64!) */
    TEST_CHECK(os_dma_update_window_policy(
        (uintptr_t)s_stress_arena[71], WIN_BYTES,
        OS_MEMORY_ACCESS_READ, OS_CACHE_POLICY_NONE, 0u).code == OS_OK);
    TEST_CHECK(os_dma_get_memory_topology()->windows[71].access == OS_MEMORY_ACCESS_READ);

    /* Unregister 21st heap cleanly */
    TEST_CHECK(os_dma_unregister_heap("STRESS_HEAP_20").code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == STRESS_HEAPS);
  }

  /* =========================================================================
   * Test 17: Zero-Name-Cap & Resource-Tree-Derived On-Chip Heaps (ASan)
   *   1) 80-char window name + split v3 on-chip heaps -> "<80-char>" & "<80-char>_1"
   *   2) 96-char runtime-registered heap name -> alloc_from_heap / free / unregister
   *   3) Entry outside any /memory-windows -> OS_CONFIG_CONFLICT + atomic rollback
   *   4) Empty "" / NULL names rejected cleanly
   * ========================================================================= */
  {
    typedef struct test_onchip_table_4
    {
      os_onchip_heap_table_header hdr;
      os_onchip_heap_entry entries[4];
    } test_onchip_table_4;

    static _Alignas(64) uint8_t s_long_win_ram[4096];
    static _Alignas(64) uint8_t s_long_rt_ram[2048];
    static _Alignas(64) uint8_t s_unmapped_ram[1024];

    const char *long_win_name =
      "VENDOR_ONCHIP_DOMAIN_MEMORY_WINDOW_NAME_EXACTLY_80_CHARACTERS_LONG_NO_TRUNC_0123";
    const char *long_win_frag1_name =
      "VENDOR_ONCHIP_DOMAIN_MEMORY_WINDOW_NAME_EXACTLY_80_CHARACTERS_LONG_NO_TRUNC_0123_1";
    const char *long_rt_heap_name =
      "RUNTIME_REGISTERED_HEAP_NAME_EXACTLY_96_CHARACTERS_LONG_ZERO_NAME_CAP_FLEXIBLE_ARRAY_MEMBER_0123";

    os_memory_window long_wins[2];
    os_memory_topology long_topo;
    test_onchip_table_4 onchip_tbl;
    os_dma_heap_desc rt_desc;
    os_dma_heap_info hinfo;
    uint8_t *p0 = NULL;
    uint8_t *p1 = NULL;
    uint8_t *p_rt = NULL;
    uintptr_t dma_addr = 0u;
    size_t k;

    TEST_CHECK(strlen(long_win_name) == 80u);
    TEST_CHECK(strlen(long_rt_heap_name) == 96u);

    memset(long_wins, 0, sizeof(long_wins));
    long_wins[0].name = long_win_name;
    long_wins[0].cpu_base = (uintptr_t)s_long_win_ram;
    long_wins[0].dma_base = (uintptr_t)s_long_win_ram + (uintptr_t)0x10000000u;
    long_wins[0].size = sizeof(s_long_win_ram);
    long_wins[0].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                               (UINT64_C(1) << MASTER_ETH_DMA);
    long_wins[0].access = OS_MEMORY_ACCESS_RW;
    long_wins[0].cache_policy = OS_CACHE_POLICY_NONE;
    long_wins[0].cache_line_bytes = 0u;

    long_wins[1].name = "AUX_RT_WINDOW";
    long_wins[1].cpu_base = (uintptr_t)s_long_rt_ram;
    long_wins[1].dma_base = (uintptr_t)s_long_rt_ram;
    long_wins[1].size = sizeof(s_long_rt_ram);
    long_wins[1].master_mask = (UINT64_C(1) << MASTER_DMA2);
    long_wins[1].access = OS_MEMORY_ACCESS_RW;
    long_wins[1].cache_policy = OS_CACHE_POLICY_NONE;
    long_wins[1].cache_line_bytes = 0u;

    memset(&long_topo, 0, sizeof(long_topo));
    long_topo.windows = long_wins;
    long_topo.window_count = 2u;
    long_topo.cache_ops = NULL;
    long_topo.heaps = NULL;
    long_topo.heap_count = 0u;

    os_dma_reset();
    /* Applying on-chip heaps before topology exists MUST return OS_UNAVAILABLE */
    memset(&onchip_tbl, 0, sizeof(onchip_tbl));
    onchip_tbl.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    onchip_tbl.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    onchip_tbl.hdr.capacity = 4u;
    onchip_tbl.hdr.count = 0u;
    {
      const uint8_t *traw = (const uint8_t *)&onchip_tbl;
      uint32_t tcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(onchip_tbl); k++)
        {
          int bit;
          tcrc ^= (uint32_t)traw[k];
          for (bit = 0; bit < 8; bit++)
            {
              tcrc = (tcrc & 1u) != 0u ? ((tcrc >> 1) ^ UINT32_C(0xEDB88320)) : (tcrc >> 1);
            }
        }
      onchip_tbl.hdr.crc32 = tcrc ^ UINT32_C(0xFFFFFFFF);
    }
    TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_UNAVAILABLE);

    TEST_CHECK(os_dma_set_memory_topology(&long_topo).code == OS_OK);
    TEST_CHECK(strcmp(os_dma_get_memory_topology()->windows[0].name, long_win_name) == 0);
    TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 0u);

    /* 1) Split on-chip heaps inside the 80-char window -> "<80-char>" and "<80-char>_1" */
    memset(&onchip_tbl, 0, sizeof(onchip_tbl));
    onchip_tbl.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    onchip_tbl.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    onchip_tbl.hdr.capacity = 4u;
    onchip_tbl.hdr.count = 2u;

    onchip_tbl.entries[0].cpu_base = (uint64_t)(uintptr_t)s_long_win_ram;
    onchip_tbl.entries[0].dma_base = (uint64_t)(uintptr_t)s_long_win_ram + UINT64_C(0x10000000);
    onchip_tbl.entries[0].size = 1024u;
    onchip_tbl.entries[0].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                                        (UINT64_C(1) << MASTER_ETH_DMA);
    onchip_tbl.entries[0].preference = 2u;

    onchip_tbl.entries[1].cpu_base = (uint64_t)(uintptr_t)(s_long_win_ram + 2048u);
    onchip_tbl.entries[1].dma_base = (uint64_t)(uintptr_t)(s_long_win_ram + 2048u) + UINT64_C(0x10000000);
    onchip_tbl.entries[1].size = 2048u;
    onchip_tbl.entries[1].master_mask = (UINT64_C(1) << MASTER_DMA1) |
                                        (UINT64_C(1) << MASTER_ETH_DMA);
    onchip_tbl.entries[1].preference = 2u;

    {
      const uint8_t *traw = (const uint8_t *)&onchip_tbl;
      uint32_t tcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(onchip_tbl); k++)
        {
          int bit;
          tcrc ^= (uint32_t)traw[k];
          for (bit = 0; bit < 8; bit++)
            {
              tcrc = (tcrc & 1u) != 0u ? ((tcrc >> 1) ^ UINT32_C(0xEDB88320)) : (tcrc >> 1);
            }
        }
      onchip_tbl.hdr.crc32 = tcrc ^ UINT32_C(0xFFFFFFFF);
    }

    g_host_in_isr = true;
    TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;

    TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 2u);
    TEST_CHECK(find_heap_by_name(long_win_name, &hinfo) >= 0);
    TEST_CHECK(strcmp(hinfo.window_name, long_win_name) == 0);
    TEST_CHECK(hinfo.cpu_base == (uintptr_t)s_long_win_ram && hinfo.total_bytes == 1024u);
    TEST_CHECK(find_heap_by_name(long_win_frag1_name, &hinfo) >= 0);
    TEST_CHECK(strcmp(hinfo.window_name, long_win_frag1_name) == 0);
    TEST_CHECK(hinfo.cpu_base == (uintptr_t)(s_long_win_ram + 2048u) && hinfo.total_bytes == 2048u);

    TEST_CHECK(os_dma_alloc_from_heap(long_win_name, 128u, 32u, &p0, &dma_addr).code == OS_OK);
    TEST_CHECK(p0 >= s_long_win_ram && p0 + 128u <= s_long_win_ram + 1024u);
    TEST_CHECK(dma_addr == (uintptr_t)p0 + (uintptr_t)0x10000000u);

    TEST_CHECK(os_dma_alloc_from_heap(long_win_frag1_name, 256u, 32u, &p1, &dma_addr).code == OS_OK);
    TEST_CHECK(p1 >= s_long_win_ram + 2048u && p1 + 256u <= s_long_win_ram + 4096u);
    TEST_CHECK(dma_addr == (uintptr_t)p1 + (uintptr_t)0x10000000u);

    TEST_CHECK(os_dma_free(p0).code == OS_OK);
    TEST_CHECK(os_dma_free(p1).code == OS_OK);

    /* 2) Long runtime-registered heap name (96 chars) */
    memset(&rt_desc, 0, sizeof(rt_desc));
    rt_desc.name = long_rt_heap_name;
    rt_desc.cpu_base = (uintptr_t)s_long_rt_ram;
    rt_desc.dma_base = (uintptr_t)s_long_rt_ram;
    rt_desc.size = sizeof(s_long_rt_ram);
    rt_desc.master_mask = (UINT64_C(1) << MASTER_DMA2);
    rt_desc.preference = 1u;
    rt_desc.use_krn_heap = false;

    TEST_CHECK(os_dma_register_heap(&rt_desc).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 3u);
    TEST_CHECK(find_heap_by_name(long_rt_heap_name, &hinfo) >= 0);
    TEST_CHECK(strcmp(hinfo.window_name, long_rt_heap_name) == 0);
    TEST_CHECK(os_dma_alloc_from_heap(long_rt_heap_name, 512u, 32u, &p_rt, &dma_addr).code == OS_OK);
    TEST_CHECK(p_rt >= s_long_rt_ram && p_rt + 512u <= s_long_rt_ram + sizeof(s_long_rt_ram));
    TEST_CHECK(dma_addr == (uintptr_t)p_rt);
    TEST_CHECK(os_dma_free(p_rt).code == OS_OK);
    TEST_CHECK(os_dma_unregister_heap(long_rt_heap_name).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 2u);

    /* 3) Entry outside any /memory-windows MUST return OS_CONFIG_CONFLICT and roll back atomically */
    TEST_CHECK(os_dma_unregister_heap(long_win_name).code == OS_OK);
    TEST_CHECK(os_dma_unregister_heap(long_win_frag1_name).code == OS_OK);
    TEST_CHECK(os_dma_heap_count() == 0u);

    memset(&onchip_tbl, 0, sizeof(onchip_tbl));
    onchip_tbl.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
    onchip_tbl.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
    onchip_tbl.hdr.capacity = 4u;
    onchip_tbl.hdr.count = 2u;

    /* Entry 0 is valid inside AUX_RT_WINDOW, Entry 1 is outside all windows */
    onchip_tbl.entries[0].cpu_base = (uint64_t)(uintptr_t)s_long_rt_ram;
    onchip_tbl.entries[0].dma_base = (uint64_t)(uintptr_t)s_long_rt_ram;
    onchip_tbl.entries[0].size = 1024u;
    onchip_tbl.entries[0].master_mask = (UINT64_C(1) << MASTER_DMA2);
    onchip_tbl.entries[0].preference = 2u;

    onchip_tbl.entries[1].cpu_base = (uint64_t)(uintptr_t)s_unmapped_ram;
    onchip_tbl.entries[1].dma_base = (uint64_t)(uintptr_t)s_unmapped_ram;
    onchip_tbl.entries[1].size = sizeof(s_unmapped_ram);
    onchip_tbl.entries[1].master_mask = (UINT64_C(1) << MASTER_DMA1);
    onchip_tbl.entries[1].preference = 2u;

    {
      const uint8_t *traw = (const uint8_t *)&onchip_tbl;
      uint32_t tcrc = UINT32_C(0xFFFFFFFF);
      for (k = 12u; k < sizeof(onchip_tbl); k++)
        {
          int bit;
          tcrc ^= (uint32_t)traw[k];
          for (bit = 0; bit < 8; bit++)
            {
              tcrc = (tcrc & 1u) != 0u ? ((tcrc >> 1) ^ UINT32_C(0xEDB88320)) : (tcrc >> 1);
            }
        }
      onchip_tbl.hdr.crc32 = tcrc ^ UINT32_C(0xFFFFFFFF);
    }

    TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_CONFIG_CONFLICT);
    /* Entry 0 must have been cleanly rolled back! */
    TEST_CHECK(os_dma_heap_count() == 0u);

    /* 4) Collision with pre-existing heap (by derived name AND by address overlap):
     *    Pre-register a slice inside AUX_RT_WINDOW named "AUX_RT_WINDOW" (and allocate
     *    a live block from it). Applying a 2-entry table where entry 0 is valid inside
     *    long_win_name and entry 1 collides with the pre-existing heap MUST fail with
     *    OS_CONFIG_CONFLICT, leave 0 newly published entries, and keep the pre-existing
     *    heap and its live allocation 100% intact and usable!
     */
    {
      uint8_t *live_pre = NULL;

      memset(&rt_desc, 0, sizeof(rt_desc));
      rt_desc.name = "AUX_RT_WINDOW";
      rt_desc.cpu_base = (uintptr_t)s_long_rt_ram;
      rt_desc.dma_base = (uintptr_t)s_long_rt_ram;
      rt_desc.size = 1024u;
      rt_desc.master_mask = (UINT64_C(1) << MASTER_DMA2);
      rt_desc.preference = 1u;
      rt_desc.use_krn_heap = false;

      TEST_CHECK(os_dma_register_heap(&rt_desc).code == OS_OK);
      TEST_CHECK(os_dma_heap_count() == 1u);
      TEST_CHECK(os_dma_alloc_from_heap("AUX_RT_WINDOW", 128u, 32u, &live_pre, NULL).code == OS_OK);
      memset(live_pre, 0x5Cu, 128u);

      /* Case 4a: Entry 1 collides by derived name ("AUX_RT_WINDOW") on non-overlapping second half */
      memset(&onchip_tbl, 0, sizeof(onchip_tbl));
      onchip_tbl.hdr.magic = OS_ONCHIP_HEAP_TABLE_MAGIC;
      onchip_tbl.hdr.version = OS_ONCHIP_HEAP_TABLE_VERSION;
      onchip_tbl.hdr.capacity = 4u;
      onchip_tbl.hdr.count = 2u;

      onchip_tbl.entries[0].cpu_base = (uint64_t)(uintptr_t)s_long_win_ram;
      onchip_tbl.entries[0].dma_base = (uint64_t)(uintptr_t)s_long_win_ram + UINT64_C(0x10000000);
      onchip_tbl.entries[0].size = 1024u;
      onchip_tbl.entries[0].master_mask = (UINT64_C(1) << MASTER_DMA1);
      onchip_tbl.entries[0].preference = 2u;

      onchip_tbl.entries[1].cpu_base = (uint64_t)(uintptr_t)(s_long_rt_ram + 1024u);
      onchip_tbl.entries[1].dma_base = (uint64_t)(uintptr_t)(s_long_rt_ram + 1024u);
      onchip_tbl.entries[1].size = 1024u;
      onchip_tbl.entries[1].master_mask = (UINT64_C(1) << MASTER_DMA2);
      onchip_tbl.entries[1].preference = 2u;
      {
        const uint8_t *traw = (const uint8_t *)&onchip_tbl;
        uint32_t tcrc = UINT32_C(0xFFFFFFFF);
        for (k = 12u; k < sizeof(onchip_tbl); k++)
          {
            int bit;
            tcrc ^= (uint32_t)traw[k];
            for (bit = 0; bit < 8; bit++)
              {
                tcrc = (tcrc & 1u) != 0u ? ((tcrc >> 1) ^ UINT32_C(0xEDB88320)) : (tcrc >> 1);
              }
          }
        onchip_tbl.hdr.crc32 = tcrc ^ UINT32_C(0xFFFFFFFF);
      }

      TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_CONFIG_CONFLICT);
      TEST_CHECK(os_dma_heap_count() == 1u);
      TEST_CHECK(find_heap_by_name(long_win_name, NULL) < 0);
      TEST_CHECK(find_heap_by_name("AUX_RT_WINDOW", &hinfo) >= 0);
      TEST_CHECK(hinfo.alloc_count == 1u);

      /* Case 4b: Entry 1 collides by address overlap (different name on pre-existing heap) */
      TEST_CHECK(os_dma_free(live_pre).code == OS_OK);
      TEST_CHECK(os_dma_unregister_heap("AUX_RT_WINDOW").code == OS_OK);

      rt_desc.name = "PRE_EXISTING_CUSTOM_SLICE";
      TEST_CHECK(os_dma_register_heap(&rt_desc).code == OS_OK);
      TEST_CHECK(os_dma_alloc_from_heap("PRE_EXISTING_CUSTOM_SLICE", 128u, 32u, &live_pre, NULL).code == OS_OK);
      memset(live_pre, 0x6Du, 128u);

      /* Overlap with [s_long_rt_ram, +1024) */
      onchip_tbl.entries[1].cpu_base = (uint64_t)(uintptr_t)(s_long_rt_ram + 512u);
      onchip_tbl.entries[1].dma_base = (uint64_t)(uintptr_t)(s_long_rt_ram + 512u);
      onchip_tbl.entries[1].size = 1024u;
      {
        const uint8_t *traw = (const uint8_t *)&onchip_tbl;
        uint32_t tcrc = UINT32_C(0xFFFFFFFF);
        for (k = 12u; k < sizeof(onchip_tbl); k++)
          {
            int bit;
            tcrc ^= (uint32_t)traw[k];
            for (bit = 0; bit < 8; bit++)
              {
                tcrc = (tcrc & 1u) != 0u ? ((tcrc >> 1) ^ UINT32_C(0xEDB88320)) : (tcrc >> 1);
              }
          }
        onchip_tbl.hdr.crc32 = tcrc ^ UINT32_C(0xFFFFFFFF);
      }

      TEST_CHECK(os_dma_apply_onchip_heaps(&onchip_tbl.hdr).code == OS_CONFIG_CONFLICT);
      TEST_CHECK(os_dma_heap_count() == 1u);
      TEST_CHECK(find_heap_by_name(long_win_name, NULL) < 0);
      TEST_CHECK(find_heap_by_name("PRE_EXISTING_CUSTOM_SLICE", &hinfo) >= 0);
      TEST_CHECK(hinfo.alloc_count == 1u);
      for (k = 0u; k < 128u; k++)
        {
          TEST_CHECK(live_pre[k] == 0x6Du);
        }

      /* Pre-existing heap remains fully usable after failed apply */
      {
        uint8_t *live_pre2 = NULL;
        TEST_CHECK(os_dma_alloc_from_heap("PRE_EXISTING_CUSTOM_SLICE", 64u, 32u, &live_pre2, NULL).code == OS_OK);
        TEST_CHECK(os_dma_free(live_pre2).code == OS_OK);
      }
      TEST_CHECK(os_dma_free(live_pre).code == OS_OK);
      TEST_CHECK(os_dma_unregister_heap("PRE_EXISTING_CUSTOM_SLICE").code == OS_OK);
      TEST_CHECK(os_dma_heap_count() == 0u);
    }
  }

  /* =========================================================================
   * Row 16: Wave A1 Regressions:
   *   (a) os_dma_cache_line_bytes() returns 1 / 32 / 64 across topologies
   *   (b) UAF-free os_dma_get_heap_info() copies name into caller buffer
   *       and remains valid even after os_dma_unregister_heap() frees node
   *   (c) Zero-copy TX clean_invalidate fallback when clean == NULL
   * =========================================================================
   */
  {
    static _Alignas(64) uint8_t s_a1_buf[2048];
    os_memory_window w_a1[2];
    os_memory_topology t_a1;
    os_cache_ops ci_only_ops;
    os_dma_heap_desc hd_a1;
    os_dma_heap_info hi_a1;
    char caller_name[64];
    char short_name[8];
    os_dma_mapping zc_map = OS_DMA_MAPPING_NONE;
    os_dma_mapping_info zc_info;

    /* (a) No topology -> 1u */
    os_dma_reset();
    TEST_CHECK(os_dma_cache_line_bytes() == 1u);

    /* Uncached topology -> 1u */
    memset(w_a1, 0, sizeof(w_a1));
    w_a1[0].name = "UNCACHED_RAM";
    w_a1[0].cpu_base = (uintptr_t)s_a1_buf;
    w_a1[0].dma_base = (uintptr_t)s_a1_buf;
    w_a1[0].size = sizeof(s_a1_buf);
    w_a1[0].master_mask = (UINT64_C(1) << MASTER_DMA1);
    w_a1[0].access = OS_MEMORY_ACCESS_RW;
    w_a1[0].cache_policy = OS_CACHE_POLICY_NONE;
    w_a1[0].cache_line_bytes = 0u;

    memset(&t_a1, 0, sizeof(t_a1));
    t_a1.windows = w_a1;
    t_a1.window_count = 1u;
    TEST_CHECK(os_dma_set_memory_topology(&t_a1).code == OS_OK);
    TEST_CHECK(os_dma_cache_line_bytes() == 1u);

    /* 32B WB window -> 32u */
    w_a1[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    w_a1[0].cache_line_bytes = 32u;
    t_a1.cache_ops = &g_sim_cache_ops;
    TEST_CHECK(os_dma_set_memory_topology(&t_a1).code == OS_OK);
    TEST_CHECK(os_dma_cache_line_bytes() == 32u);

    /* Mixed 32B + 64B windows -> maximum 64u */
    w_a1[0].size = 1024u;
    w_a1[1] = w_a1[0];
    w_a1[1].name = "CACHE64_RAM";
    w_a1[1].cpu_base = (uintptr_t)(s_a1_buf + 1024u);
    w_a1[1].dma_base = (uintptr_t)(s_a1_buf + 1024u);
    w_a1[1].size = 1024u;
    w_a1[1].cache_line_bytes = 64u;
    t_a1.window_count = 2u;
    TEST_CHECK(os_dma_set_memory_topology(&t_a1).code == OS_OK);
    TEST_CHECK(os_dma_cache_line_bytes() == 64u);

    /* (b) UAF-free os_dma_get_heap_info() survives immediate unregister */
    memset(&hd_a1, 0, sizeof(hd_a1));
    hd_a1.name = "EPHEMERAL_UAF_TEST_HEAP";
    hd_a1.cpu_base = (uintptr_t)s_a1_buf;
    hd_a1.dma_base = (uintptr_t)s_a1_buf;
    hd_a1.size = 1024u;
    hd_a1.master_mask = (UINT64_C(1) << MASTER_DMA1);
    hd_a1.preference = 1u;
    TEST_CHECK(os_dma_register_heap(&hd_a1).code == OS_OK);

    TEST_CHECK(os_dma_get_heap_info(0u, &hi_a1, caller_name,
                                    sizeof(caller_name)).code == OS_OK);
    TEST_CHECK(hi_a1.window_name == caller_name);
    TEST_CHECK(hi_a1.name_len == strlen("EPHEMERAL_UAF_TEST_HEAP"));
    TEST_CHECK(strcmp(hi_a1.window_name, "EPHEMERAL_UAF_TEST_HEAP") == 0);

    /* Truncation check: NUL-terminated prefix + exact full name_len */
    TEST_CHECK(os_dma_get_heap_info(0u, &hi_a1, short_name,
                                    sizeof(short_name)).code == OS_OK);
    TEST_CHECK(hi_a1.window_name == short_name);
    TEST_CHECK(hi_a1.name_len == strlen("EPHEMERAL_UAF_TEST_HEAP"));
    TEST_CHECK(strcmp(short_name, "EPHEMER") == 0);

    /* Re-query into caller_name, unregister heap (frees dma_heap_slot under ASan),
     * and verify caller_name / hi_a1.window_name remains 100% readable (zero UAF)!
     */
    TEST_CHECK(os_dma_get_heap_info(0u, &hi_a1, caller_name,
                                    sizeof(caller_name)).code == OS_OK);
    TEST_CHECK(os_dma_unregister_heap("EPHEMERAL_UAF_TEST_HEAP").code == OS_OK);
    TEST_CHECK(strcmp(hi_a1.window_name, "EPHEMERAL_UAF_TEST_HEAP") == 0);

    /* (c) Zero-copy TX clean_invalidate fallback when clean == NULL */
    memset(&ci_only_ops, 0, sizeof(ci_only_ops));
    ci_only_ops.clean = NULL;
    ci_only_ops.invalidate = sim_cache_invalidate;
    ci_only_ops.clean_invalidate = sim_cache_clean_invalidate;
    t_a1.cache_ops = &ci_only_ops;
    t_a1.window_count = 1u;
    w_a1[0].size = sizeof(s_a1_buf);
    w_a1[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    w_a1[0].cache_line_bytes = 32u;
    TEST_CHECK(os_dma_set_memory_topology(&t_a1).code == OS_OK);

    memset(s_a1_buf, 0x5Au, 64u);
    g_clean_calls = 0u;
    g_clean_invalidate_calls = 0u;
    TEST_CHECK(os_dma_prepare_tx(MASTER_DMA1, s_a1_buf, 64u, 4u, false,
                                 &zc_map).code == OS_OK);
    TEST_CHECK(os_dma_mapping_get_info(&zc_map, &zc_info).code == OS_OK);
    TEST_CHECK(!zc_info.bounced);
    TEST_CHECK(g_clean_invalidate_calls == 1u);
    TEST_CHECK(os_dma_mapping_complete(&zc_map, 64u, true).code == OS_OK);
    TEST_CHECK(os_dma_mapping_release(&zc_map).code == OS_OK);
  }

  /* =========================================================================
   * Row 17: Pure Domain-Agnostic dma.h Primitives (Elevation 2 + Reminder #1):
   *   - OS_DMA_ALLOC_LARGE (1 -> 0 -> 2) vs OS_DMA_ALLOC_FAST (0 -> 1 -> 2)
   *   - OS_DMA_MASTER_CPU (0u) skips master_mask filter while obeying policy
   *   - os_dma_resolve_range() window + access + master_id validation
   *   - os_dma_sync_range(): raw INVALIDATE rejects unaligned addr/len with
   *     OS_ALIGNMENT_ERROR; CLEAN / CLEAN_INVALIDATE round outward safely;
   *     NON_CACHEABLE / WRITE_THROUGH clean / RO clean are instant no-ops!
   * =========================================================================
   */
  {
    static _Alignas(64) uint8_t s_fast_ram[2048];
    static _Alignas(64) uint8_t s_bulk_ram[4096];
    static _Alignas(64) uint8_t s_ded_ram[1024];
    static _Alignas(64) uint8_t s_wt_ram[1024];
    static _Alignas(64) uint8_t s_nc_ram[1024];
    static _Alignas(64) uint8_t s_ro_flash[1024];
    os_memory_window p_wins[6];
    os_dma_heap_desc p_heaps[3];
    os_memory_topology p_topo;
    uint8_t *p1 = NULL;
    uint8_t *p2 = NULL;
    uint8_t *p3 = NULL;
    uintptr_t bus = 0u;
    const uint8_t MASTER_LTDC = 10u;

    memset(p_wins, 0, sizeof(p_wins));
    memset(p_heaps, 0, sizeof(p_heaps));
    memset(&p_topo, 0, sizeof(p_topo));

    p_wins[0].name = "AXI_FAST";
    p_wins[0].cpu_base = (uintptr_t)s_fast_ram;
    p_wins[0].dma_base = (uintptr_t)s_fast_ram;
    p_wins[0].size = sizeof(s_fast_ram);
    p_wins[0].master_mask = (UINT64_C(1) << MASTER_DMA1) | (UINT64_C(1) << MASTER_LTDC);
    p_wins[0].access = OS_MEMORY_ACCESS_RW;
    p_wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    p_wins[0].cache_line_bytes = CACHE_LINE;

    p_wins[1].name = "SDRAM_BULK";
    p_wins[1].cpu_base = (uintptr_t)s_bulk_ram;
    p_wins[1].dma_base = (uintptr_t)s_bulk_ram + (uintptr_t)0x30000000u;
    p_wins[1].size = sizeof(s_bulk_ram);
    p_wins[1].master_mask = (UINT64_C(1) << MASTER_DMA1) | (UINT64_C(1) << MASTER_LTDC);
    p_wins[1].access = OS_MEMORY_ACCESS_RW;
    p_wins[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    p_wins[1].cache_line_bytes = CACHE_LINE;

    p_wins[2].name = "DED_SRAM";
    p_wins[2].cpu_base = (uintptr_t)s_ded_ram;
    p_wins[2].dma_base = (uintptr_t)s_ded_ram;
    p_wins[2].size = sizeof(s_ded_ram);
    p_wins[2].master_mask = (UINT64_C(1) << MASTER_BDMA);
    p_wins[2].access = OS_MEMORY_ACCESS_RW;
    p_wins[2].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    p_wins[2].cache_line_bytes = CACHE_LINE;

    p_wins[3].name = "WT_RAM";
    p_wins[3].cpu_base = (uintptr_t)s_wt_ram;
    p_wins[3].dma_base = (uintptr_t)s_wt_ram;
    p_wins[3].size = sizeof(s_wt_ram);
    p_wins[3].master_mask = (UINT64_C(1) << MASTER_LTDC);
    p_wins[3].access = OS_MEMORY_ACCESS_RW;
    p_wins[3].cache_policy = OS_CACHE_POLICY_WRITE_THROUGH;
    p_wins[3].cache_line_bytes = CACHE_LINE;

    p_wins[4].name = "NC_RAM";
    p_wins[4].cpu_base = (uintptr_t)s_nc_ram;
    p_wins[4].dma_base = (uintptr_t)s_nc_ram;
    p_wins[4].size = sizeof(s_nc_ram);
    p_wins[4].master_mask = (UINT64_C(1) << MASTER_LTDC);
    p_wins[4].access = OS_MEMORY_ACCESS_RW;
    p_wins[4].cache_policy = OS_CACHE_POLICY_NONE;
    p_wins[4].cache_line_bytes = 0u;

    p_wins[5].name = "RO_FLASH";
    p_wins[5].cpu_base = (uintptr_t)s_ro_flash;
    p_wins[5].dma_base = (uintptr_t)s_ro_flash;
    p_wins[5].size = sizeof(s_ro_flash);
    p_wins[5].master_mask = (UINT64_C(1) << MASTER_LTDC);
    p_wins[5].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
    p_wins[5].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    p_wins[5].cache_line_bytes = CACHE_LINE;

    p_heaps[0].name = "AXI_FAST";
    p_heaps[0].cpu_base = (uintptr_t)s_fast_ram;
    p_heaps[0].dma_base = (uintptr_t)s_fast_ram;
    p_heaps[0].size = sizeof(s_fast_ram);
    p_heaps[0].master_mask = p_wins[0].master_mask;
    p_heaps[0].preference = (uint8_t)OS_DMA_HEAP_ONCHIP_FAST;

    p_heaps[1].name = "SDRAM_BULK";
    p_heaps[1].cpu_base = (uintptr_t)s_bulk_ram;
    p_heaps[1].dma_base = p_wins[1].dma_base;
    p_heaps[1].size = sizeof(s_bulk_ram);
    p_heaps[1].master_mask = p_wins[1].master_mask;
    p_heaps[1].preference = (uint8_t)OS_DMA_HEAP_EXTERNAL_BULK;

    p_heaps[2].name = "DED_SRAM";
    p_heaps[2].cpu_base = (uintptr_t)s_ded_ram;
    p_heaps[2].dma_base = (uintptr_t)s_ded_ram;
    p_heaps[2].size = sizeof(s_ded_ram);
    p_heaps[2].master_mask = p_wins[2].master_mask;
    p_heaps[2].preference = (uint8_t)OS_DMA_HEAP_ONCHIP_DEDICATED;

    p_topo.windows = p_wins;
    p_topo.window_count = 6u;
    p_topo.cache_ops = &g_sim_cache_ops;
    p_topo.heaps = p_heaps;
    p_topo.heap_count = 3u;
    TEST_CHECK(os_dma_set_memory_topology(&p_topo).code == OS_OK);

    /* FAST prefers tier 0 (AXI_FAST); LARGE prefers tier 1 (SDRAM_BULK)! */
    TEST_CHECK(os_dma_alloc(MASTER_LTDC, OS_DMA_ALLOC_FAST, 256u, 64u, &p1, &bus).code == OS_OK);
    TEST_CHECK(p1 >= s_fast_ram && p1 < s_fast_ram + sizeof(s_fast_ram));
    TEST_CHECK(((uintptr_t)p1 % 64u) == 0u);
    TEST_CHECK(bus == (uintptr_t)p1);

    TEST_CHECK(os_dma_alloc(MASTER_LTDC, OS_DMA_ALLOC_LARGE, 256u, 64u, &p2, &bus).code == OS_OK);
    TEST_CHECK(p2 >= s_bulk_ram && p2 < s_bulk_ram + sizeof(s_bulk_ram));
    TEST_CHECK(((uintptr_t)p2 % 64u) == 0u);
    TEST_CHECK(bus == (uintptr_t)p2 + (uintptr_t)0x30000000u);

    /* OS_DMA_MASTER_CPU (0u): skips master_mask filter, still obeys LARGE -> EXTERNAL_BULK */
    TEST_CHECK(os_dma_alloc(OS_DMA_MASTER_CPU, OS_DMA_ALLOC_LARGE, 256u, 32u, &p3, &bus).code == OS_OK);
    TEST_CHECK(p3 >= s_bulk_ram && p3 < s_bulk_ram + sizeof(s_bulk_ram));
    TEST_CHECK(os_dma_free(p3).code == OS_OK);
    TEST_CHECK(os_dma_free(p2).code == OS_OK);
    TEST_CHECK(os_dma_free(p1).code == OS_OK);

    /* LARGE falls back seamlessly to ONCHIP_FAST when EXTERNAL_BULK is unregistered */
    TEST_CHECK(os_dma_unregister_heap("SDRAM_BULK").code == OS_OK);
    TEST_CHECK(os_dma_alloc(MASTER_LTDC, OS_DMA_ALLOC_LARGE, 256u, 64u, &p1, &bus).code == OS_OK);
    TEST_CHECK(p1 >= s_fast_ram && p1 < s_fast_ram + sizeof(s_fast_ram));
    TEST_CHECK(os_dma_free(p1).code == OS_OK);

    /* os_dma_resolve_range checks */
    TEST_CHECK(os_dma_resolve_range(MASTER_LTDC, (uintptr_t)s_bulk_ram + 64u, 128u,
                                    OS_MEMORY_ACCESS_READ, &bus).code == OS_OK);
    TEST_CHECK(bus == (uintptr_t)s_bulk_ram + 64u + (uintptr_t)0x30000000u);
    TEST_CHECK(os_dma_resolve_range(MASTER_LTDC, (uintptr_t)s_ded_ram, 64u,
                                    OS_MEMORY_ACCESS_READ, &bus).code == OS_DMA_UNREACHABLE);
    TEST_CHECK(os_dma_resolve_range(OS_DMA_MASTER_CPU, (uintptr_t)s_ded_ram, 64u,
                                    OS_MEMORY_ACCESS_RW, &bus).code == OS_OK);
    TEST_CHECK(os_dma_resolve_range(MASTER_LTDC, (uintptr_t)s_ro_flash, 64u,
                                    OS_MEMORY_ACCESS_READ, &bus).code == OS_OK);
    TEST_CHECK(os_dma_resolve_range(MASTER_LTDC, (uintptr_t)s_ro_flash, 64u,
                                    OS_MEMORY_ACCESS_WRITE, &bus).code == OS_PERMISSION_DENIED);
    TEST_CHECK(os_dma_resolve_range(64u, (uintptr_t)s_fast_ram, 64u,
                                    OS_MEMORY_ACCESS_READ, &bus).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_resolve_range(MASTER_LTDC, (uintptr_t)s_fast_ram, 0u,
                                    OS_MEMORY_ACCESS_READ, &bus).code == OS_INVALID_ARGUMENT);

    /* os_dma_sync_range checks (including Reviewer Reminder #1!) */
    g_clean_calls = 0u;
    g_invalidate_calls = 0u;
    g_clean_invalidate_calls = 0u;

    /* Invalid args */
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram, 0u, OS_DMA_SYNC_CLEAN).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram, 32u, (os_dma_sync_op)99u).code == OS_INVALID_ARGUMENT);

    /* Instant no-ops: NON_CACHEABLE, WRITE_THROUGH clean, RO Flash clean */
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_nc_ram + 3u, 17u, OS_DMA_SYNC_CLEAN).code == OS_OK);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_nc_ram + 3u, 17u, OS_DMA_SYNC_INVALIDATE).code == OS_OK);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_wt_ram + 5u, 11u, OS_DMA_SYNC_CLEAN).code == OS_OK);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_ro_flash + 5u, 11u, OS_DMA_SYNC_CLEAN).code == OS_OK);
    TEST_CHECK(g_clean_calls == 0u && g_invalidate_calls == 0u && g_clean_invalidate_calls == 0u);

    /* Reminder #1: raw OS_DMA_SYNC_INVALIDATE MUST reject unaligned addr or len! */
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram + 4u, 32u, OS_DMA_SYNC_INVALIDATE).code == OS_ALIGNMENT_ERROR);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram, 48u, OS_DMA_SYNC_INVALIDATE).code == OS_ALIGNMENT_ERROR);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_wt_ram + 4u, 32u, OS_DMA_SYNC_INVALIDATE).code == OS_ALIGNMENT_ERROR);
    TEST_CHECK(g_invalidate_calls == 0u);

    /* Aligned INVALIDATE succeeds */
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram + 32u, 64u, OS_DMA_SYNC_INVALIDATE).code == OS_OK);
    TEST_CHECK(g_invalidate_calls == 1u);

    /* Unaligned CLEAN and CLEAN_INVALIDATE round outward safely */
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram + 5u, 20u, OS_DMA_SYNC_CLEAN).code == OS_OK);
    TEST_CHECK(g_clean_calls == 1u);
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_fast_ram + 5u, 20u, OS_DMA_SYNC_CLEAN_INVALIDATE).code == OS_OK);
    TEST_CHECK(g_clean_invalidate_calls == 1u);

    /* CLEAN_INVALIDATE on WRITE_THROUGH invokes invalidate (rounded outward) */
    g_invalidate_calls = 0u;
    TEST_CHECK(os_dma_sync_range((uintptr_t)s_wt_ram + 5u, 20u, OS_DMA_SYNC_CLEAN_INVALIDATE).code == OS_OK);
    TEST_CHECK(g_invalidate_calls == 1u);
  }

  os_dma_reset();
  TEST_CHECK(os_dma_heap_count() == 0u);
  TEST_CHECK(os_dma_get_memory_topology() == NULL);
  TEST_CHECK(os_dma_cache_line_bytes() == 1u);
  printf("typed_dma_canary: PASS\n");
  return 0;
}
