/* Hosted verification SoC + Board providers, flat DMA windows & drivers */
#include "tests/typed/core_uart/host_compat.h"
#include "tests/typed/core_uart/soft_uart_backend.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <nuttx/typed/device.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/init.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/uart.h>

#define N1_MAX_WINDOWS      24u
#define N1_CACHE_LINE_BYTES 32u
#define N1_CPU_MASK         (UINT32_C(1) << 1)
#define N1_DMA_MASK         (UINT32_C(1) << 2)
#define N1_RESULT(code)     ((os_result){ (code), OS_DOMAIN_PLATFORM, 0, 0 })

os_dma_bounce_pool g_n1_board_bounce_pool;

static uint8_t *g_mock_cached_sram;
static uint8_t *g_mock_dtcm_ram;
static uint8_t *g_mock_ro_flash;
static os_memory_window g_windows[N1_MAX_WINDOWS];
static os_memory_topology g_topology;

static uint32_t g_cache_clean_count;
static uint32_t g_cache_inv_count;
static struct n1_soft_uart g_soft_uart[2];

static struct
{
  bool reserved;
  bool idle;
  uint32_t reserve_count;
  uint32_t release_count;
} g_dma_ch;

static struct
{
  uint32_t enable_count;
  uint32_t disable_count;
  uint32_t active_mask;
} g_clk_prov;

static struct
{
  uint32_t apply_count;
  uint32_t release_count;
  uint32_t active_mask;
} g_pin_prov;

static struct
{
  uint32_t enable_count;
  uint32_t disable_count;
  bool spi_bad_irq_enabled;
} g_irq_prov;

static uint32_t g_irq_premature_during_probe;
static uint32_t g_preprobe_missing_count;
static const char *g_boot_log[32];
static uint32_t g_boot_log_count;
static uint32_t g_flash_probe_count;

static void record_boot_step(const char *step)
{
  if (g_boot_log_count < 32u)
    {
      g_boot_log[g_boot_log_count++] = step;
    }
}

struct n1_soft_uart *n1_fixture_uart(void)
{
  return &g_soft_uart[0];
}

struct n1_soft_uart *n1_fixture_uart_aux(void)
{
  return &g_soft_uart[1];
}

void n1_fixture_dma_set_idle(bool idle)
{
  g_dma_ch.idle = idle;
}

void *n1_fixture_dma_token(void)
{
  return &g_dma_ch;
}

uint32_t n1_fixture_dma_reserve_count(void)
{
  return g_dma_ch.reserve_count;
}

uint32_t n1_fixture_dma_release_count(void)
{
  return g_dma_ch.release_count;
}

uint32_t n1_fixture_clock_enable_count(void)
{
  return g_clk_prov.enable_count;
}

uint32_t n1_fixture_clock_disable_count(void)
{
  return g_clk_prov.disable_count;
}

uint32_t n1_fixture_pin_apply_count(void)
{
  return g_pin_prov.apply_count;
}

uint32_t n1_fixture_pin_release_count(void)
{
  return g_pin_prov.release_count;
}

uint32_t n1_fixture_irq_enable_count(void)
{
  return g_irq_prov.enable_count;
}

uint32_t n1_fixture_irq_disable_count(void)
{
  return g_irq_prov.disable_count;
}

bool n1_fixture_spi_bad_irq_enabled(void)
{
  return g_irq_prov.spi_bad_irq_enabled;
}

uint32_t n1_fixture_irq_premature_count(void)
{
  return g_irq_premature_during_probe;
}

uint32_t n1_fixture_preprobe_missing_count(void)
{
  return g_preprobe_missing_count;
}

uint32_t n1_fixture_flash_probe_count(void)
{
  return g_flash_probe_count;
}

uint32_t n1_fixture_boot_log_count(void)
{
  return g_boot_log_count;
}

const char *n1_fixture_boot_log_entry(uint32_t idx)
{
  return idx < g_boot_log_count ? g_boot_log[idx] : NULL;
}

uint8_t *n1_fixture_cached_sram(void)
{
  return g_mock_cached_sram;
}

uint8_t *n1_fixture_dtcm_ram(void)
{
  return g_mock_dtcm_ram;
}

const uint8_t *n1_fixture_ro_flash(void)
{
  return g_mock_ro_flash;
}

uint32_t n1_fixture_cache_clean_count(void)
{
  return g_cache_clean_count;
}

uint32_t n1_fixture_cache_inv_count(void)
{
  return g_cache_inv_count;
}

const os_memory_topology *n1_fixture_memory_topology(void)
{
  return &g_topology;
}

/* Mock D-Cache maintenance callbacks enforcing 32B cache-line alignment */

static void mock_cache_clean(uintptr_t addr, size_t len)
{
  if ((addr % N1_CACHE_LINE_BYTES) != 0u || len == 0u ||
      (len % N1_CACHE_LINE_BYTES) != 0u)
    {
      abort();
    }

  g_cache_clean_count++;
}

static void mock_cache_invalidate(uintptr_t addr, size_t len)
{
  if ((addr % N1_CACHE_LINE_BYTES) != 0u || len == 0u ||
      (len % N1_CACHE_LINE_BYTES) != 0u)
    {
      abort();
    }

  g_cache_inv_count++;
}

static const os_cache_ops k_mock_cache_ops =
{
  .clean = mock_cache_clean,
  .invalidate = mock_cache_invalidate
};

static bool page_writable(DWORD protect)
{
  DWORD base = protect & 0xffu;
  return (protect & PAGE_GUARD) == 0u &&
         (base == PAGE_READWRITE || base == PAGE_WRITECOPY ||
          base == PAGE_EXECUTE_READWRITE || base == PAGE_EXECUTE_WRITECOPY);
}

static os_result add_window(uintptr_t base, size_t size, uint32_t master_mask,
                            uint8_t cache_policy, uint16_t line_bytes,
                            uint32_t *io_count)
{
  uint32_t idx = *io_count;

  if (idx > 0u &&
      g_windows[idx - 1u].cpu_base + g_windows[idx - 1u].size == base &&
      g_windows[idx - 1u].master_mask == master_mask &&
      g_windows[idx - 1u].cache_policy == cache_policy)
    {
      g_windows[idx - 1u].size += size;
      return OS_RESULT_OK;
    }

  if (idx >= N1_MAX_WINDOWS)
    {
      return N1_RESULT(OS_NO_MEMORY);
    }

  g_windows[idx] = (os_memory_window)
  {
    .cpu_base = base,
    .dma_base = base,
    .size = size,
    .master_mask = master_mask,
    .access = OS_MEMORY_ACCESS_RW,
    .cache_policy = cache_policy,
    .cache_line_bytes = line_bytes
  };
  *io_count = idx + 1u;
  return OS_RESULT_OK;
}

static os_result build_flat_memory_topology(void)
{
  HMODULE mod = GetModuleHandleW(NULL);
  IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)mod;
  IMAGE_NT_HEADERS *nt;
  uintptr_t cursor;
  uintptr_t end;
  ULONG_PTR stack_low;
  ULONG_PTR stack_high;
  uint32_t count = 0u;

  if (mod == NULL || dos->e_magic != IMAGE_DOS_SIGNATURE)
    {
      return N1_RESULT(OS_UNAVAILABLE);
    }

  nt = (IMAGE_NT_HEADERS *)((uint8_t *)mod + dos->e_lfanew);
  cursor = (uintptr_t)mod;
  end = cursor + nt->OptionalHeader.SizeOfImage;
  while (cursor < end)
    {
      MEMORY_BASIC_INFORMATION mbi;
      if (VirtualQuery((const void *)cursor, &mbi, sizeof(mbi)) == 0 ||
          mbi.RegionSize == 0u)
        {
          return N1_RESULT(OS_UNAVAILABLE);
        }

      if (mbi.State == MEM_COMMIT && page_writable(mbi.Protect))
        {
          OS_TRY(add_window((uintptr_t)mbi.BaseAddress, mbi.RegionSize,
                            N1_CPU_MASK | N1_DMA_MASK, OS_CACHE_POLICY_NONE,
                            0u, &count));
        }

      cursor = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }

  GetCurrentThreadStackLimits(&stack_low, &stack_high);
  for (cursor = (uintptr_t)stack_low; cursor < (uintptr_t)stack_high; )
    {
      MEMORY_BASIC_INFORMATION mbi;
      if (VirtualQuery((const void *)cursor, &mbi, sizeof(mbi)) == 0 ||
          mbi.RegionSize == 0u)
        {
          return N1_RESULT(OS_UNAVAILABLE);
        }

      if (mbi.State == MEM_COMMIT && page_writable(mbi.Protect))
        {
          OS_TRY(add_window((uintptr_t)mbi.BaseAddress, mbi.RegionSize,
                            N1_CPU_MASK | N1_DMA_MASK, OS_CACHE_POLICY_NONE,
                            0u, &count));
        }

      cursor = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }

  if (g_mock_cached_sram == NULL)
    {
      g_mock_cached_sram = VirtualAlloc(NULL, 4096u, MEM_COMMIT | MEM_RESERVE,
                                        PAGE_READWRITE);
    }

  if (g_mock_dtcm_ram == NULL)
    {
      g_mock_dtcm_ram = VirtualAlloc(NULL, 4096u, MEM_COMMIT | MEM_RESERVE,
                                     PAGE_READWRITE);
    }

  if (g_mock_ro_flash == NULL)
    {
      DWORD old_prot = 0u;
      g_mock_ro_flash = VirtualAlloc(NULL, 4096u, MEM_COMMIT | MEM_RESERVE,
                                     PAGE_READWRITE);
      if (g_mock_ro_flash != NULL)
        {
          memcpy(g_mock_ro_flash, "FLASH-RODATA-CONST-BANNER-28", 28u);
          (void)VirtualProtect(g_mock_ro_flash, 4096u, PAGE_READONLY,
                               &old_prot);
        }
    }

  if (g_mock_cached_sram == NULL || g_mock_dtcm_ram == NULL ||
      g_mock_ro_flash == NULL)
    {
      return N1_RESULT(OS_NO_MEMORY);
    }

  /* 512 B Write-Back Cached AXI SRAM (CPU + DMA master 2 reachable, 32B line) */
  OS_TRY(add_window((uintptr_t)g_mock_cached_sram, 512u,
                    N1_CPU_MASK | N1_DMA_MASK, OS_CACHE_POLICY_WRITE_BACK,
                    N1_CACHE_LINE_BYTES, &count));

  /* 128 B CPU-only DTCM RAM (master_mask == N1_CPU_MASK, DMA unreachable!) */
  OS_TRY(add_window((uintptr_t)g_mock_dtcm_ram, 128u,
                    N1_CPU_MASK, OS_CACHE_POLICY_NONE, 0u, &count));

  /* 256 B Read-Only AXI Flash (CPU + DMA master 2 reachable, READ-ONLY!) */
  if (count >= N1_MAX_WINDOWS)
    {
      return N1_RESULT(OS_NO_MEMORY);
    }

  g_windows[count++] = (os_memory_window)
  {
    .cpu_base = (uintptr_t)g_mock_ro_flash,
    .dma_base = (uintptr_t)g_mock_ro_flash,
    .size = 256u,
    .master_mask = N1_CPU_MASK | N1_DMA_MASK,
    .access = OS_MEMORY_ACCESS_READ,
    .cache_policy = OS_CACHE_POLICY_NONE,
    .cache_line_bytes = 0u
  };

  /* Configure board bounce pool inside first 128 B (2 x 64 B) of cached SRAM */
  g_n1_board_bounce_pool.buffer = g_mock_cached_sram;
  g_n1_board_bounce_pool.block_bytes = 64u;
  g_n1_board_bounce_pool.block_count = 2u;
  g_n1_board_bounce_pool.master_mask = N1_DMA_MASK;

  g_topology.windows = g_windows;
  g_topology.window_count = count;
  g_topology.cache_ops = &k_mock_cache_ops;
  g_topology.bounce_pool = NULL; /* Provided by board g_os_platform_boot_desc! */

  return os_dma_set_memory_topology(&g_topology);
}

/* 4 Lean Shared SoC Providers (<nuttx/typed/provider.h>) */

static os_result clk_enable(void *ctx, const void *cfg)
{
  const uint32_t *id = cfg;
  if (ctx != &g_clk_prov || id == NULL || *id == 0u || *id > 31u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  g_clk_prov.enable_count++;
  g_clk_prov.active_mask |= (UINT32_C(1) << *id);
  return OS_RESULT_OK;
}

static os_result clk_disable(void *ctx, const void *cfg)
{
  const uint32_t *id = cfg;
  if (ctx != &g_clk_prov || id == NULL || *id == 0u || *id > 31u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  g_clk_prov.disable_count++;
  g_clk_prov.active_mask &= ~(UINT32_C(1) << *id);
  return OS_RESULT_OK;
}

static os_result clk_get_rate(void *ctx, const void *cfg, uint32_t *out_hz)
{
  const uint32_t *id = cfg;
  if (ctx != &g_clk_prov || id == NULL || out_hz == NULL)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  *out_hz = *id <= 2u ? 64000000u : 48000000u;
  return OS_RESULT_OK;
}

static const os_clock_provider_ops k_clk_ops =
{
  .enable = clk_enable,
  .disable = clk_disable,
  .get_rate_hz = clk_get_rate
};

static os_result pin_apply(void *ctx, const void *cfg)
{
  const uint32_t *id = cfg;
  if (ctx != &g_pin_prov || id == NULL || *id == 0u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  g_pin_prov.apply_count++;
  g_pin_prov.active_mask |= (UINT32_C(1) << (*id / 10u));
  return OS_RESULT_OK;
}

static os_result pin_release(void *ctx, const void *cfg)
{
  const uint32_t *id = cfg;
  if (ctx != &g_pin_prov || id == NULL || *id == 0u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  g_pin_prov.release_count++;
  g_pin_prov.active_mask &= ~(UINT32_C(1) << (*id / 10u));
  return OS_RESULT_OK;
}

static const os_pin_provider_ops k_pin_ops =
{
  .apply = pin_apply,
  .release = pin_release
};

static os_result irq_enable_cb(void *ctx, const void *cfg)
{
  const uint32_t *irqn = cfg;
  if (ctx != &g_irq_prov || irqn == NULL)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  if (*irqn == 36u)
    {
      g_irq_prov.spi_bad_irq_enabled = true;
    }

  g_irq_prov.enable_count++;
  return OS_RESULT_OK;
}

static os_result irq_disable_cb(void *ctx, const void *cfg)
{
  const uint32_t *irqn = cfg;
  if (ctx != &g_irq_prov || irqn == NULL)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  g_irq_prov.disable_count++;
  return OS_RESULT_OK;
}

static const os_irq_provider_ops k_irq_ops =
{
  .enable = irq_enable_cb,
  .disable = irq_disable_cb
};

static os_result dma_reserve_cb(void *ctx,
                                const struct os_dma_link_desc *link,
                                void **out_token)
{
  if (ctx != &g_dma_ch || link == NULL || out_token == NULL ||
      link->channel_id != 0u || link->master_id != 2u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  if (g_dma_ch.reserved)
    {
      return N1_RESULT(OS_BUSY);
    }

  g_dma_ch.reserved = true;
  g_dma_ch.idle = false;
  g_dma_ch.reserve_count++;
  *out_token = &g_dma_ch;
  return OS_RESULT_OK;
}

static os_result dma_observe_idle_cb(void *ctx, void *token, bool *out_idle)
{
  if (ctx != &g_dma_ch || token != &g_dma_ch || out_idle == NULL)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  *out_idle = g_dma_ch.idle;
  return OS_RESULT_OK;
}

static os_result dma_release_cb(void *ctx, void *token)
{
  if (ctx != &g_dma_ch || token != &g_dma_ch || !g_dma_ch.reserved)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  g_dma_ch.reserved = false;
  g_dma_ch.release_count++;
  return OS_RESULT_OK;
}

static const os_dma_provider_ops k_dma_ops =
{
  .reserve = dma_reserve_cb,
  .observe_idle = dma_observe_idle_cb,
  .release = dma_release_cb
};

/* Staged OS_SYS_INIT hooks (including prio `08` to verify `#prio` non-octal!) */

static os_result init_soc_memory(const os_platform_boot_desc *boot)
{
  (void)boot;
  memset(&g_clk_prov, 0, sizeof(g_clk_prov));
  memset(&g_pin_prov, 0, sizeof(g_pin_prov));
  memset(&g_irq_prov, 0, sizeof(g_irq_prov));
  memset(&g_dma_ch, 0, sizeof(g_dma_ch));
  g_boot_log_count = 0u;
  g_flash_probe_count = 0u;
  g_irq_premature_during_probe = 0u;
  g_preprobe_missing_count = 0u;
  g_cache_clean_count = 0u;
  g_cache_inv_count = 0u;

  record_boot_step("SOC_CORE:05");
  return build_flat_memory_topology();
}
OS_SYS_INIT(n1_soc_memory, init_soc_memory, OS_INIT_LEVEL_SOC_CORE, 05);

static os_result init_soc_clocks(const os_platform_boot_desc *boot)
{
  (void)boot;
  record_boot_step("SOC_CORE:08");
  return OS_RESULT_OK;
}
OS_SYS_INIT(n1_soc_clocks, init_soc_clocks, OS_INIT_LEVEL_SOC_CORE, 08);

static os_result init_soc_infra(const os_platform_boot_desc *boot)
{
  (void)boot;
  record_boot_step("SOC_INFRA:10");
  OS_TRY(os_clock_provider_register(100u, &k_clk_ops, &g_clk_prov));
  OS_TRY(os_pin_provider_register(101u, &k_pin_ops, &g_pin_prov));
  OS_TRY(os_irq_provider_register(102u, &k_irq_ops, &g_irq_prov));
  OS_TRY(os_dma_provider_register(103u, &k_dma_ops, &g_dma_ch));
  return OS_RESULT_OK;
}
OS_SYS_INIT(n1_soc_infra, init_soc_infra, OS_INIT_LEVEL_SOC_INFRA, 10);

static uint32_t g_fs_stage_clk_disable_count;
static uint32_t g_fs_stage_clk_active_mask;
static bool g_claim_console_in_service;
static os_uart_session *g_service_console_uart;

uint32_t n1_fixture_fs_stage_clock_disable_count(void)
{
  return g_fs_stage_clk_disable_count;
}

uint32_t n1_fixture_fs_stage_clock_active_mask(void)
{
  return g_fs_stage_clk_active_mask;
}

void n1_fixture_set_claim_console_in_service(bool enable)
{
  g_claim_console_in_service = enable;
}

os_uart_session *n1_fixture_take_service_console_uart(void)
{
  os_uart_session *u = g_service_console_uart;
  g_service_console_uart = NULL;
  return u;
}

static os_result init_fs_hook(const os_platform_boot_desc *boot)
{
  (void)boot;
  g_fs_stage_clk_disable_count = g_clk_prov.disable_count;
  g_fs_stage_clk_active_mask = g_clk_prov.active_mask;
  record_boot_step("FS:20");
  return OS_RESULT_OK;
}
OS_SYS_INIT(n1_fs_hook, init_fs_hook, OS_INIT_LEVEL_FILESYSTEM, 20);

static os_result init_service_hook(const os_platform_boot_desc *boot)
{
  record_boot_step("SERVICE:30");
  if (g_claim_console_in_service && boot != NULL &&
      boot->console_device_id != 0u)
    {
      const os_device_boot_desc *cdev =
          os_platform_find_device(boot->console_device_id);
      if (cdev == NULL || cdev->path == NULL)
        {
          return N1_RESULT(OS_CONFIG_CONFLICT);
        }

      OS_TRY(os_uart_open(cdev->path, NULL, &g_service_console_uart));
    }

  return OS_RESULT_OK;
}
OS_SYS_INIT(n1_service_hook, init_service_hook, OS_INIT_LEVEL_SERVICE, 30);

/* Drivers registered via 3-arg OS_DRIVER_DEFINE(var, compat, probe) */

static void verify_probe_resource_ordering(uint32_t slot_bit,
                                           uint32_t expected_prior_irqs)
{
  if ((g_clk_prov.active_mask & (UINT32_C(1) << slot_bit)) == 0u ||
      (g_pin_prov.active_mask & (UINT32_C(1) << slot_bit)) == 0u)
    {
      g_preprobe_missing_count++;
    }

  if (g_irq_prov.enable_count != expected_prior_irqs)
    {
      g_irq_premature_during_probe++;
    }
}

static os_result soft_uart_probe(const os_device_boot_desc *dev)
{
  struct n1_soft_uart *u;
  if (dev->device_id == 1u)
    {
      verify_probe_resource_ordering(1u, 0u);
      record_boot_step("BUS:uart0");
      u = &g_soft_uart[0];
    }
  else if (dev->device_id == 2u)
    {
      verify_probe_resource_ordering(2u, 0u);
      record_boot_step("BUS:uart1");
      u = &g_soft_uart[1];
    }
  else
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  n1_soft_uart_init(u, dev->device_id);
  return os_uart_backend_register(dev->device_id, &n1_soft_uart_ops, u);
}
OS_DRIVER_DEFINE(n1_soft_uart_drv, "n1,soft-uart", soft_uart_probe);

static os_result mock_spi_probe(const os_device_boot_desc *dev)
{
  (void)dev;
  verify_probe_resource_ordering(3u, 0u);
  record_boot_step("BUS:spi0");
  return OS_RESULT_OK;
}
OS_DRIVER_DEFINE(n1_mock_spi_drv, "n1,mock-spi", mock_spi_probe);

static os_result mock_spi_fail_probe(const os_device_boot_desc *dev)
{
  (void)dev;
  verify_probe_resource_ordering(4u, 1u);
  record_boot_step("BUS:spi1-bad");
  return N1_RESULT(OS_IO_ERROR);
}
OS_DRIVER_DEFINE(n1_mock_spi_fail_drv, "n1,mock-spi-fail", mock_spi_fail_probe);

static os_result mock_flash_probe(const os_device_boot_desc *dev)
{
  if (dev->device_id != 11u)
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  g_flash_probe_count++;
  record_boot_step("EXT:w25q0");
  return OS_RESULT_OK;
}
OS_DRIVER_DEFINE(n1_mock_flash_drv, "n1,mock-flash", mock_flash_probe);
