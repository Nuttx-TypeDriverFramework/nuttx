#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/sdmmc/sdmmc_internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/fs/fs.h>
#include <nuttx/fs/ioctl.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/backend/sdmmc.h>
#include <nuttx/typed/backend/sync.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Standard SD/MMC R1 response status bits for host mock card model */
#define MOCK_R1_APP_CMD            UINT32_C(0x00000020)
#define MOCK_R1_SWITCH_ERROR       UINT32_C(0x00000080)
#define MOCK_R1_READY_FOR_DATA     UINT32_C(0x00000100)
#define MOCK_R1_ERASE_RESET        UINT32_C(0x00002000)
#define MOCK_R1_ERASE_SEQ_ERROR    UINT32_C(0x10000000)
#define MOCK_R1_WP_VIOLATION       UINT32_C(0x04000000)
#define MOCK_R1_BLOCK_LEN_ERR      UINT32_C(0x20000000)
#define MOCK_R1_ADDRESS_MISALIGN   UINT32_C(0x40000000)
#define MOCK_R1_ADDR_OUT_OF_RANGE  UINT32_C(0x80000000)

static inline os_result mock_typed_res(uint16_t code,
                                       uint8_t domain,
                                       uint8_t flags,
                                       uint32_t detail)
{
  os_result r;
  r.code = code;
  r.domain = domain;
  r.flags = flags;
  r.detail = detail;
  return r;
}

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d) [boot_err=%s]\n", \
                  #cond, __FILE__, __LINE__, os_platform_last_boot_error()); \
          return 1; \
        } \
    } \
  while (0)

#define FDT_MAGIC         UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE    UINT32_C(1)
#define FDT_END_NODE      UINT32_C(2)
#define FDT_PROP          UINT32_C(3)
#define FDT_END           UINT32_C(9)

#define MASTER_SDMMC2     7u
#define CACHE_LINE_BYTES  32u
#define CANARY_BYTES      64u
#define CANARY_VAL        0xA5u
#define BUS_POISON_VAL    0x3Cu

#define DISK_BACKING_SECTORS 128u
#define DISK_HIGH_LBA_BASE   UINT64_C(100000000)

#define AXI_ARENA_BYTES      32768u
#define AXI_SHARED_POOL_OFF  (AXI_ARENA_BYTES - 4096u)

#define DTCM_ARENA_BYTES     8192u
#define FLASH_RO_BYTES       4096u

typedef enum mock_card_profile
{
  CARD_NONE         = 0,
  CARD_SDSC_V1      = 1, /* 1 GB SDSC, SD v1.x (no CMD8), byte addr, no CMD23 */
  CARD_SDSC_V2      = 2, /* 1 GB SDSC, SD v2.0 (CCS=0), byte addr, no CMD23 */
  CARD_SDHC_16G     = 3, /* 16 GB SDHC, sector addr, CMD23, 4-bit, 50 MHz HS */
  CARD_SDXC_64G     = 4, /* 64 GB SDXC, sector addr, CMD23, 4-bit, 50 MHz HS */
  CARD_EMMC_32G     = 5, /* 32 GB eMMC, CMD1 OD->PP, EXT_CSD, 8-bit, 52 MHz HS, TRIM */
  CARD_SDSC_4G_BYTE = 6, /* >4 GB capacity with CCS=0 (byte-addressed wire span cap!) */
  CARD_SDXC_2TB     = 7  /* 2 TB SDXC (0x100000000 sectors, max LBA = UINT32_MAX) */
} mock_card_profile;

typedef enum mock_fault_kind
{
  FAULT_NONE          = 0,
  FAULT_DCRCFAIL      = 1,
  FAULT_DTIMEOUT      = 2,
  FAULT_IDMATE        = 3,
  FAULT_WP_VIOLATION  = 4,
  FAULT_OUT_OF_RANGE  = 5,
  FAULT_ADDR_MISALIGN = 6
} mock_fault_kind;

struct mock_clk_cfg
{
  uint32_t id;
};

struct mock_irq_cfg
{
  uint32_t irqn;
};

struct mock_sdmmc_drv_cfg
{
  uint32_t slot_id;
};

/* All large buffers and arenas live in static .bss (zero >=128B stack frames) */
static _Alignas(64) uint8_t g_disk_low[DISK_BACKING_SECTORS * OS_SDMMC_SECTOR_BYTES];
static _Alignas(64) uint8_t g_disk_high[16u * OS_SDMMC_SECTOR_BYTES];
static _Alignas(64) uint8_t g_disk_sdsc_eof[2u * OS_SDMMC_SECTOR_BYTES];
static _Alignas(64) uint8_t g_disk_extreme[2u * OS_SDMMC_SECTOR_BYTES];

static _Alignas(64) uint8_t g_axi_cpu_cache[AXI_ARENA_BYTES];
static _Alignas(64) uint8_t g_axi_bus_ram[AXI_ARENA_BYTES];
static _Alignas(64) uint8_t g_dtcm_arena[DTCM_ARENA_BYTES];
static _Alignas(64) uint8_t g_flash_ro[FLASH_RO_BYTES];
static _Alignas(64) uint8_t g_unmapped_buf[2u * OS_SDMMC_SECTOR_BYTES];
static _Alignas(64) uint8_t g_adj_sram[4u * OS_SDMMC_SECTOR_BYTES];
static _Alignas(64) uint8_t g_expected_pat[16u * OS_SDMMC_SECTOR_BYTES];

static _Alignas(64) os_sdmmc_slot g_sdmmc_slot;
static uint8_t                    g_dtb_blob[8192];
static os_platform_boot_desc      g_boot_desc;

static os_memory_window           g_mem_windows[3];
static os_dma_heap_desc           g_shared_heaps[1];
static os_memory_topology         g_mem_topo;

static int32_t  g_clk_active_count;
static int32_t  g_irq_active_count;
static uint32_t g_cache_clean_calls;
static uint32_t g_cache_inv_calls;

static void sim_cache_clean(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_axi_cpu_cache;
  g_cache_clean_calls++;

  if (addr >= base && len <= AXI_ARENA_BYTES &&
      (addr - base) <= AXI_ARENA_BYTES - len)
    {
      uintptr_t start = (addr - base) & ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      uintptr_t end = ((addr - base) + len + (CACHE_LINE_BYTES - 1u)) &
                      ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      memcpy(g_axi_bus_ram + start,
             g_axi_cpu_cache + start,
             (size_t)(end - start));
    }
}

static void sim_cache_invalidate(uintptr_t addr, size_t len)
{
  uintptr_t base = (uintptr_t)g_axi_cpu_cache;
  g_cache_inv_calls++;

  if (addr >= base && len <= AXI_ARENA_BYTES &&
      (addr - base) <= AXI_ARENA_BYTES - len)
    {
      uintptr_t start = (addr - base) & ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      uintptr_t end = ((addr - base) + len + (CACHE_LINE_BYTES - 1u)) &
                      ~(uintptr_t)(CACHE_LINE_BYTES - 1u);
      memcpy(g_axi_cpu_cache + start,
             g_axi_bus_ram + start,
             (size_t)(end - start));
    }
}

static void sim_cache_clean_invalidate(uintptr_t addr, size_t len)
{
  sim_cache_clean(addr, len);
  sim_cache_invalidate(addr, len);
}

static const os_cache_ops k_sim_cache_ops =
{
  .clean            = sim_cache_clean,
  .invalidate       = sim_cache_invalidate,
  .clean_invalidate = sim_cache_clean_invalidate
};

static uint8_t *resolve_bus_ptr(uintptr_t bus_addr)
{
  uintptr_t axi_cpu = (uintptr_t)g_axi_cpu_cache;
  uintptr_t axi_dma = axi_cpu + (uintptr_t)0x10000000u;

  if (bus_addr >= axi_dma && bus_addr < axi_dma + AXI_ARENA_BYTES)
    {
      return g_axi_bus_ram + (bus_addr - axi_dma);
    }

  return (uint8_t *)bus_addr;
}

static bool is_in_shared_bounce_pool(uintptr_t bus_addr)
{
  uintptr_t axi_dma = (uintptr_t)g_axi_cpu_cache + (uintptr_t)0x10000000u;
  uintptr_t pool_start = axi_dma + AXI_SHARED_POOL_OFF;
  uintptr_t pool_end = pool_start + 4096u;
  return bus_addr >= pool_start && bus_addr < pool_end;
}

static bool is_in_dedic_bounce_pool(uintptr_t bus_addr)
{
  const os_block_family_config_t *fcfg;
  uintptr_t axi_cpu = (uintptr_t)g_axi_cpu_cache;
  uintptr_t buf_cpu;
  uintptr_t buf_dma;

  if (g_sdmmc_slot.dev == NULL || g_sdmmc_slot.dev->family_config == NULL)
    {
      return false;
    }
  fcfg = (const os_block_family_config_t *)(uintptr_t)g_sdmmc_slot.dev->family_config;
  if (fcfg->bounce_buf == NULL || fcfg->bounce_bytes == 0u)
    {
      return false;
    }
  buf_cpu = (uintptr_t)fcfg->bounce_buf;
  if (buf_cpu < axi_cpu || buf_cpu >= axi_cpu + AXI_ARENA_BYTES)
    {
      return false;
    }
  buf_dma = buf_cpu + (uintptr_t)0x10000000u;
  return bus_addr >= buf_dma && bus_addr < buf_dma + fcfg->bounce_bytes;
}

static os_result mock_clk_enable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_clk_disable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_active_count--;
  return OS_RESULT_OK;
}

static os_result mock_clk_rate(const struct mock_clk_cfg *cfg, uint64_t *out)
{
  (void)cfg;
  *out = UINT64_C(200000000);
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_mock_clk_prov,
                  struct mock_clk_cfg,
                  mock_clk_enable,
                  mock_clk_disable,
                  mock_clk_rate);

static os_result mock_irq_attach(const struct mock_irq_cfg *cfg,
                                 os_irq_listener *listener)
{
  (void)cfg;
  (void)listener;
  return OS_RESULT_OK;
}

static os_result mock_irq_enable(const struct mock_irq_cfg *cfg)
{
  (void)cfg;
  g_irq_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_irq_disable(const struct mock_irq_cfg *cfg)
{
  (void)cfg;
  if (g_irq_active_count > 0)
    {
      g_irq_active_count--;
    }
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER(g_mock_irq_prov,
                struct mock_irq_cfg,
                mock_irq_enable,
                mock_irq_disable,
                mock_irq_attach);

typedef struct mock_sdmmc_hc
{
  os_sdmmc_hc_backend base;
  const os_device_desc *dev;
  os_sdmmc_slot *slot;
  os_sdmmc_slot_caps caps;

  mock_card_profile profile;
  bool card_present;
  bool write_protected;
  bool bus_acquired;
  bool powered_on;
  os_sdmmc_bus_config cur_bus;

  /* Simulated card protocol state */
  uint32_t card_state; /* 0=IDLE,1=READY,2=IDENT,3=STBY,4=TRAN,5=DATA,6=RCV,7=PRG */
  uint32_t card_rca;
  uint32_t acmd41_polls_until_ready;
  uint32_t cmd1_polls_until_ready;
  uint32_t pending_cmd23_blocks;
  uint32_t prg_cmd13_polls_remaining;
  uint32_t inject_prg_polls_on_write;
  bool app_cmd_next;
  bool inject_r3_pseudo_ccrc;
  bool inject_emmc_switch_err;

  /* Fault & async stall injection */
  mock_fault_kind next_data_fault;
  bool check_dma_order_on_fault;
  bool fault_triggered;
  bool abort_halt_before_cmd12;
  bool saw_abort_halt_since_fault;
  bool bounce_still_held_at_abort_halt;
  bool bounce_released_before_cmd12;
  bool fail_abort_halt;

  volatile bool stall_async_xfer;
  volatile bool async_halted;
  uintptr_t stalled_dma_addr;
  uint32_t stalled_byte_len;
  uint64_t stalled_start_lba;
  bool inject_launch_race_hotplug_vs_done;
  bool inject_cmd12_oor;
  bool in_post_cmd12;
  bool saw_wait_busy_after_cmd12;
  bool disable_emmc_trim_cap;
  bool emmc_hs26_only;
  bool ever_saw_power_save_true;
  bool preserve_card_state_on_cmd13;
  bool fail_next_wait_busy_timeout;
  bool honor_cmd_deadline;
  uint32_t inject_cmd13_errors_remaining;
  spinlock_t busy_lock;
  sem_t busy_sem;
  bool busy_sem_inited;
  volatile bool stall_wait_busy;
  bool waiting_busy;
  bool busy_done;
  uint32_t wake_waiters_calls;
  HANDLE xfer_started_ev;
  HANDLE xfer_abort_ev;
  HANDLE busy_started_ev;

  /* Telemetry & protocol assertions */
  bool saw_acmd41;
  bool acmd41_had_s18r;
  bool acmd41_had_hcs;
  bool open_drain_during_cmd1_to_3;
  bool push_pull_at_cmd9;
  bool saw_cmd16;
  bool saw_cmd23;
  bool saw_cmd12;
  bool saw_warm_reset_cmd12;
  bool saw_warm_reset_cmd12_acked;
  bool warm_data_spi_trap_armed;
  bool card_locked_in_spi_mode;
  bool saw_acmd42;
  bool saw_acmd6;
  bool saw_sd_cmd6_check;
  bool saw_sd_cmd6_switch;
  bool saw_emmc_hs_switch;
  bool saw_emmc_bw_switch;
  bool latched_illegal_cmd;
  uint32_t cmd0_calls;

  uint32_t cmd13_calls;
  uint32_t cmd38_calls;
  uint32_t wait_busy_calls;
  uint32_t abort_halt_calls;
  uint32_t xfer_poll_calls;
  uint32_t xfer_irq_calls;
  uint32_t xfer_dma_calls;
  uint32_t ctrl_poll_calls;
  uint32_t ctrl_dma_calls;
  uint32_t data_xfer_calls;
  uint32_t bad_sector_len_calls;
  uint32_t bad_wire_addr_calls;
  uint32_t tier1_zerocopy_hits;
  uint32_t tier2a_dedic_hits;
  uint32_t tier2b_shared_hits;
  uint32_t last_data_wire_addr;
  uint32_t last_cmd38_arg;
  uint64_t last_cmd38_deadline_ns;
  uint32_t last_erase_start_wire;
  uint32_t last_erase_end_wire;
  bool erase_seq_open;
  bool saw_erase_reset_r1;
  bool saw_erase_seq_error_r1;
  uint32_t fail_trim_cmd_index;
  uint32_t fail_trim_r1_bits;
  uint16_t fail_trim_wire_code;
} mock_sdmmc_hc;

static mock_sdmmc_hc g_hc;
static struct geometry g_sdmmc_geo;
static uint32_t g_hc_deinit_calls;
static bool g_hc_in_use;

static void set_r2_bit(uint32_t resp[4], uint32_t bit, uint32_t val)
{
  uint32_t word_idx = 3u - (bit / 32u);
  uint32_t shift = bit % 32u;

  if (val != 0u)
    {
      resp[word_idx] |= (UINT32_C(1) << shift);
    }
  else
    {
      resp[word_idx] &= ~(UINT32_C(1) << shift);
    }
}

static void set_r2_bits(uint32_t resp[4],
                        uint32_t msb,
                        uint32_t lsb,
                        uint32_t val)
{
  uint32_t b;
  for (b = lsb; b <= msb; b++)
    {
      set_r2_bit(resp, b, (val >> (b - lsb)) & 1u);
    }
}

static void encode_r2_ascii(uint32_t resp[4],
                            uint32_t msb,
                            const char *str,
                            uint32_t nchars)
{
  uint32_t i;
  for (i = 0u; i < nchars; i++)
    {
      uint8_t ch = (str[i] != '\0') ? (uint8_t)str[i] : (uint8_t)' ';
      uint32_t hi = msb - i * 8u;
      set_r2_bits(resp, hi, hi - 7u, ch);
    }
}

static uint32_t make_r1(uint32_t state, uint32_t extra_flags)
{
  return ((state & 0x0Fu) << 9u) | MOCK_R1_READY_FOR_DATA | extra_flags;
}

static uint8_t *disk_sector_ptr(uint64_t lba)
{
  if (lba < DISK_BACKING_SECTORS)
    {
      return &g_disk_low[(size_t)lba * OS_SDMMC_SECTOR_BYTES];
    }
  if (lba >= DISK_HIGH_LBA_BASE && lba < DISK_HIGH_LBA_BASE + 16u)
    {
      return &g_disk_high[(size_t)(lba - DISK_HIGH_LBA_BASE) * OS_SDMMC_SECTOR_BYTES];
    }
  if (lba >= UINT64_C(2097150) && lba <= UINT64_C(2097151))
    {
      return &g_disk_sdsc_eof[(size_t)(lba - UINT64_C(2097150)) * OS_SDMMC_SECTOR_BYTES];
    }
  if (lba == UINT64_C(0x7FFFFF))
    {
      return &g_disk_extreme[0];
    }
  if (lba == (uint64_t)UINT32_MAX)
    {
      return &g_disk_extreme[OS_SDMMC_SECTOR_BYTES];
    }
  return NULL;
}

static bool mock_is_byte_addressed(mock_card_profile p)
{
  return p == CARD_SDSC_V1 || p == CARD_SDSC_V2 || p == CARD_SDSC_4G_BYTE;
}

static os_result mock_hc_acquire_bus_hw(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  const os_block_family_config_t *fcfg =
    (const os_block_family_config_t *)(uintptr_t)hc->dev->family_config;
  os_result res;

  res = os_device_clock_enable(hc->dev);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (fcfg->dma.tx_mode != OS_TRANSPORT_POLL)
    {
      res = os_device_irq_enable(hc->dev);
      if (res.code != OS_OK)
        {
          os_device_clock_disable(hc->dev);
          return res;
        }
    }

  hc->bus_acquired = true;
  return OS_RESULT_OK;
}

static bool mock_hc_abort_halt(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);

  hc->abort_halt_calls++;
  hc->async_halted = true;
  if (hc->fault_triggered)
    {
      hc->saw_abort_halt_since_fault = true;
      if (hc->check_dma_order_on_fault)
        {
          os_dma_mapping probe = OS_DMA_MAPPING_NONE;
          os_result pres = os_dma_prepare_rx(MASTER_SDMMC2,
                                             g_dtcm_arena,
                                             512u,
                                             4u,
                                             true,
                                             &probe);
          if (pres.code == OS_BUSY || pres.code == OS_NO_MEMORY)
            {
              hc->bounce_still_held_at_abort_halt = true;
            }
          else if (pres.code == OS_OK)
            {
              (void)os_dma_mapping_release(&probe);
            }
        }
    }
  if (hc->xfer_abort_ev != NULL)
    {
      SetEvent(hc->xfer_abort_ev);
    }

  {
    irqstate_t flags = spin_lock_irqsave(&hc->busy_lock);
    bool wake = hc->waiting_busy && hc->busy_sem_inited;
    hc->waiting_busy = false;
    hc->busy_done = false;
    spin_unlock_irqrestore(&hc->busy_lock, flags);
    if (wake)
      {
        (void)nxsem_post(&hc->busy_sem);
      }
  }

  return !hc->fail_abort_halt;
}

static void mock_hc_wake_waiters(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  irqstate_t flags = spin_lock_irqsave(&hc->busy_lock);
  bool wake = hc->waiting_busy && hc->busy_sem_inited;

  hc->wake_waiters_calls++;
  spin_unlock_irqrestore(&hc->busy_lock, flags);

  if (wake)
    {
      (void)nxsem_post(&hc->busy_sem);
    }
}

static void mock_hc_power_off(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  hc->powered_on = false;
  hc->card_state = 0u;
  hc->app_cmd_next = false;
  hc->pending_cmd23_blocks = 0u;
}

static void mock_hc_release_bus_hw(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  const os_block_family_config_t *fcfg =
    (const os_block_family_config_t *)(uintptr_t)hc->dev->family_config;

  (void)mock_hc_abort_halt(b);
  mock_hc_power_off(b);

  if (hc->bus_acquired)
    {
      if (fcfg->dma.tx_mode != OS_TRANSPORT_POLL)
        {
          os_device_irq_disable(hc->dev);
        }
      os_device_clock_disable(hc->dev);
      hc->bus_acquired = false;
    }
}

static os_result mock_hc_set_bus(os_sdmmc_hc_backend *b,
                                 const os_sdmmc_bus_config *cfg,
                                 uint32_t *out_actual_hz)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);

  if (!hc->bus_acquired || cfg == NULL)
    {
      return mock_typed_res(OS_INVALID_CONTEXT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  if (cfg->power_save)
    {
      hc->ever_saw_power_save_true = true;
    }
  hc->cur_bus = *cfg;
  if (out_actual_hz != NULL)
    {
      *out_actual_hz = cfg->target_hz;
    }
  return OS_RESULT_OK;
}

static os_result mock_hc_power_up_clocks(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);

  if (!hc->bus_acquired || hc->cur_bus.power_save ||
      hc->cur_bus.target_hz > 400000u)
    {
      return mock_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  hc->powered_on = true;
  if (!hc->warm_data_spi_trap_armed)
    {
      hc->card_state = 0u;
    }
  hc->app_cmd_next = false;
  return OS_RESULT_OK;
}

static os_result mock_hc_get_slot_signals(os_sdmmc_hc_backend *b,
                                          bool *out_card_present,
                                          bool *out_write_protected)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);

  if (out_card_present != NULL)
    {
      *out_card_present = hc->card_present;
    }
  if (out_write_protected != NULL)
    {
      *out_write_protected = hc->write_protected;
    }
  return OS_RESULT_OK;
}

static os_result mock_hc_wait_busy(os_sdmmc_hc_backend *b,
                                   os_deadline deadline,
                                   const volatile bool *abort_flag)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);

  hc->wait_busy_calls++;
  if (hc->in_post_cmd12)
    {
      hc->saw_wait_busy_after_cmd12 = true;
      hc->in_post_cmd12 = false;
    }

  if (abort_flag != NULL && *abort_flag)
    {
      return mock_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (hc->honor_cmd_deadline &&
      (deadline.monotonic_ns == 0u ||
       (deadline.monotonic_ns != UINT64_MAX &&
        os_typed_now_ns() >= deadline.monotonic_ns)))
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (hc->fail_next_wait_busy_timeout)
    {
      hc->fail_next_wait_busy_timeout = false;
      hc->card_state = 7u; /* Card remains in PRG state after timeout! */
      hc->prg_cmd13_polls_remaining = 2u;
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (deadline.monotonic_ns == 0u ||
      (deadline.monotonic_ns != UINT64_MAX &&
       os_typed_now_ns() >= deadline.monotonic_ns))
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  if (hc->stall_wait_busy && hc->busy_sem_inited)
    {
      irqstate_t flags;
      os_result wres;

      os_typed_sem_drain(&hc->busy_sem);
      flags = spin_lock_irqsave(&hc->busy_lock);
      if (abort_flag != NULL && *abort_flag)
        {
          spin_unlock_irqrestore(&hc->busy_lock, flags);
          return mock_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
        }
      hc->waiting_busy = true;
      hc->busy_done = false;
      spin_unlock_irqrestore(&hc->busy_lock, flags);

      if (hc->busy_started_ev != NULL)
        {
          SetEvent(hc->busy_started_ev);
        }

      for (;;)
        {
          wres = os_typed_sem_wait_deadline(&hc->busy_sem,
                                            deadline,
                                            OS_DOMAIN_STORAGE);
          flags = spin_lock_irqsave(&hc->busy_lock);
          if ((abort_flag != NULL && *abort_flag) ||
              (!hc->waiting_busy && !hc->busy_done))
            {
              hc->waiting_busy = false;
              hc->busy_done = false;
              spin_unlock_irqrestore(&hc->busy_lock, flags);
              os_typed_sem_drain(&hc->busy_sem);
              return mock_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
            }
          if (hc->busy_done)
            {
              hc->waiting_busy = false;
              hc->busy_done = false;
              spin_unlock_irqrestore(&hc->busy_lock, flags);
              os_typed_sem_drain(&hc->busy_sem);
              return OS_RESULT_OK;
            }
          if (wres.code != OS_OK)
            {
              hc->waiting_busy = false;
              hc->busy_done = false;
              spin_unlock_irqrestore(&hc->busy_lock, flags);
              os_typed_sem_drain(&hc->busy_sem);
              return wres;
            }
          spin_unlock_irqrestore(&hc->busy_lock, flags);
        }
    }

  return OS_RESULT_OK;
}

static os_result mock_hc_exec_cmd(os_sdmmc_hc_backend *b,
                                  os_sdmmc_cmd *cmd,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  bool is_emmc = (hc->profile == CARD_EMMC_32G);
  bool is_sd = (hc->profile >= CARD_SDSC_V1 && hc->profile <= CARD_SDXC_64G) ||
               hc->profile == CARD_SDSC_4G_BYTE ||
               hc->profile == CARD_SDXC_2TB;

  (void)deadline;
  if (!hc->bus_acquired || !hc->powered_on)
    {
      return mock_typed_res(OS_INVALID_CONTEXT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (abort_flag != NULL && *abort_flag)
    {
      return mock_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (hc->honor_cmd_deadline &&
      (deadline.monotonic_ns == 0u ||
       (deadline.monotonic_ns != UINT64_MAX &&
        os_typed_now_ns() >= deadline.monotonic_ns)))
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  memset(cmd->resp, 0, sizeof(cmd->resp));

  /* CMD0 always succeeds (broadcast, no response) and clears latched errors,
   * EXCEPT if a warm card was still driving D3 low in DATA state (no prior
   * CMD12), which latches it into SPI mode until power cycle (SD Spec §7.2.1).
   */
  if (cmd->cmd_index == 0u)
    {
      hc->cmd0_calls++;
      if (hc->warm_data_spi_trap_armed && hc->card_state == 5u)
        {
          hc->card_locked_in_spi_mode = true;
          return OS_RESULT_OK;
        }
      hc->card_state = 0u;
      hc->app_cmd_next = false;
      hc->latched_illegal_cmd = false;
      hc->open_drain_during_cmd1_to_3 = true;
      return OS_RESULT_OK;
    }

  if (hc->card_locked_in_spi_mode)
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  if (cmd->cmd_index == 13u)
    {
      hc->cmd13_calls++;
    }

  if ((hc->caps.has_card_detect && !hc->card_present) ||
      hc->profile == CARD_NONE)
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  /* Handle ACMD following CMD55 */
  if (hc->app_cmd_next)
    {
      hc->app_cmd_next = false;
      if (!is_sd)
        {
          return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
        }

      if (cmd->cmd_index == 41u)
        {
          uint32_t ocr = UINT32_C(0x00FF8000);
          hc->saw_acmd41 = true;
          if ((cmd->arg & UINT32_C(0x01000000)) != 0u)
            {
              hc->acmd41_had_s18r = true;
            }
          if ((cmd->arg & UINT32_C(0x40000000)) != 0u)
            {
              hc->acmd41_had_hcs = true;
            }

          /* Verify R3 ignores pseudo CCRCFAIL in controller */
          if (hc->inject_r3_pseudo_ccrc && cmd->resp_kind != OS_SDMMC_RESP_R3)
            {
              return mock_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
            }

          if (hc->acmd41_polls_until_ready > 0u)
            {
              hc->acmd41_polls_until_ready--;
              cmd->resp[0] = ocr; /* BUSY bit 31 = 0 */
              return OS_RESULT_OK;
            }

          ocr |= UINT32_C(0x80000000); /* Power-up complete */
          if (hc->profile == CARD_SDHC_16G ||
              hc->profile == CARD_SDXC_64G ||
              hc->profile == CARD_SDXC_2TB)
            {
              ocr |= UINT32_C(0x40000000); /* CCS = 1 */
            }
          cmd->resp[0] = ocr;
          hc->card_state = 1u; /* READY */
          return OS_RESULT_OK;
        }

      if (cmd->cmd_index == 42u)
        {
          hc->saw_acmd42 = true;
          cmd->resp[0] = make_r1(hc->card_state, MOCK_R1_APP_CMD);
          return OS_RESULT_OK;
        }

      if (cmd->cmd_index == 6u)
        {
          hc->saw_acmd6 = (cmd->arg == 2u);
          cmd->resp[0] = make_r1(hc->card_state, MOCK_R1_APP_CMD);
          return OS_RESULT_OK;
        }

      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  switch (cmd->cmd_index)
    {
      case 1u: /* eMMC SEND_OP_COND */
        if (!is_emmc)
          {
            return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
          }
        if (!hc->cur_bus.open_drain_cmd)
          {
            hc->open_drain_during_cmd1_to_3 = false;
          }
        if (hc->cmd1_polls_until_ready > 0u)
          {
            hc->cmd1_polls_until_ready--;
            cmd->resp[0] = UINT32_C(0x40FF8080);
            return OS_RESULT_OK;
          }
        cmd->resp[0] = UINT32_C(0xC0FF8080); /* BUSY=1 + Sector Mode (0b10) */
        hc->card_state = 1u;
        return OS_RESULT_OK;

      case 2u: /* ALL_SEND_CID */
        if (is_emmc && !hc->cur_bus.open_drain_cmd)
          {
            hc->open_drain_during_cmd1_to_3 = false;
          }
        if (is_emmc)
          {
            set_r2_bits(cmd->resp, 127u, 120u, 0x15u);
            encode_r2_ascii(cmd->resp, 103u, "EMMC32", 6u);
          }
        else
          {
            set_r2_bits(cmd->resp, 127u, 120u, 0x03u);
            encode_r2_ascii(cmd->resp, 103u,
                            hc->profile == CARD_SDXC_2TB ? "SD2TB" :
                            (hc->profile == CARD_SDXC_64G ? "SD64G" :
                            (hc->profile == CARD_SDHC_16G ? "SD16G" : "SD01G")),
                            5u);
          }
        hc->card_state = 2u; /* IDENT */
        return OS_RESULT_OK;

      case 3u: /* SD publish RCA (R6) / eMMC assign RCA (R1) */
        if (is_emmc)
          {
            if (!hc->cur_bus.open_drain_cmd)
              {
                hc->open_drain_during_cmd1_to_3 = false;
              }
            hc->card_rca = (cmd->arg >> 16u) & 0xFFFFu;
            hc->card_state = 3u; /* STBY */
            cmd->resp[0] = make_r1(3u, 0u);
          }
        else
          {
            hc->card_rca = 0x1234u;
            hc->card_state = 3u; /* STBY */
            cmd->resp[0] = (hc->card_rca << 16u) | (3u << 9u);
          }
        return OS_RESULT_OK;

      case 6u: /* eMMC R1b SWITCH (SD CMD6 is data xfer handled in xfer_*) */
        if (!is_emmc)
          {
            return mock_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
          }
        {
          uint8_t idx = (uint8_t)((cmd->arg >> 16u) & 0xFFu);
          uint8_t val = (uint8_t)((cmd->arg >> 8u) & 0xFFu);
          if (idx == 185u && val == 1u)
            {
              hc->saw_emmc_hs_switch = true;
            }
          else if (idx == 183u && (val == 1u || val == 2u))
            {
              hc->saw_emmc_bw_switch = true;
            }
          cmd->resp[0] = make_r1(7u /* PRG */, 0u);
          hc->card_state = 4u; /* transitions back to TRAN */
          return OS_RESULT_OK;
        }

      case 7u: /* SELECT_CARD */
        hc->card_state = 4u; /* TRAN */
        cmd->resp[0] = make_r1(3u, 0u);
        return OS_RESULT_OK;

      case 8u: /* SD SEND_IF_COND (0x1AA, R7) */
        if (!is_sd)
          {
            return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
          }
        if (hc->profile == CARD_SDSC_V1)
          {
            /* [EXP-10] Real SD v1.x silicon latches ILLEGAL_COMMAND on CMD8 */
            hc->latched_illegal_cmd = true;
            return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
          }
        cmd->resp[0] = cmd->arg;
        return OS_RESULT_OK;

      case 9u: /* SEND_CSD (R2) */
        hc->push_pull_at_cmd9 = !hc->cur_bus.open_drain_cmd;
        if (is_emmc)
          {
            set_r2_bits(cmd->resp, 127u, 126u, 3u); /* EXT_CSD capacity */
            set_r2_bits(cmd->resp, 125u, 122u, 4u); /* SPEC_VERS = 4 */
            set_r2_bits(cmd->resp, 83u, 80u, 9u);
            set_r2_bits(cmd->resp, 73u, 62u, 4095u);
            set_r2_bits(cmd->resp, 49u, 47u, 7u);
          }
        else if (hc->profile == CARD_SDSC_V1 || hc->profile == CARD_SDSC_V2)
          {
            /* CSD v1.0: 1 GB = (4095 + 1) * 512 * 512B = 2,097,152 sectors */
            set_r2_bits(cmd->resp, 127u, 126u, 0u);
            set_r2_bits(cmd->resp, 83u, 80u, 9u);
            set_r2_bits(cmd->resp, 73u, 62u, 4095u);
            set_r2_bits(cmd->resp, 49u, 47u, 7u);
            set_r2_bits(cmd->resp, 46u, 46u, 1u); /* ERASE_BLK_EN = 1 */
            set_r2_bits(cmd->resp, 45u, 39u, 31u);
          }
        else if (hc->profile == CARD_SDSC_4G_BYTE)
          {
            /* CSD v1.0 max: 4 GiB = (4095 + 1) * 512 * 2048B = 0x800000 sectors (CCS=0) */
            set_r2_bits(cmd->resp, 127u, 126u, 0u);
            set_r2_bits(cmd->resp, 83u, 80u, 11u);
            set_r2_bits(cmd->resp, 73u, 62u, 4095u);
            set_r2_bits(cmd->resp, 49u, 47u, 7u);
            set_r2_bits(cmd->resp, 46u, 46u, 1u); /* ERASE_BLK_EN = 1 */
            set_r2_bits(cmd->resp, 45u, 39u, 31u);
          }
        else if (hc->profile == CARD_SDHC_16G)
          {
            /* CSD v2.0: 16 GB = (32767 + 1) * 1024 = 33,554,432 sectors */
            set_r2_bits(cmd->resp, 127u, 126u, 1u);
            set_r2_bits(cmd->resp, 69u, 48u, 32767u);
          }
        else if (hc->profile == CARD_SDXC_64G)
          {
            /* CSD v2.0: 64 GB = (131071 + 1) * 1024 = 134,217,728 sectors */
            set_r2_bits(cmd->resp, 127u, 126u, 1u);
            set_r2_bits(cmd->resp, 69u, 48u, 131071u);
          }
        else if (hc->profile == CARD_SDXC_2TB)
          {
            /* CSD v2.0 max: 2 TB = (0x3FFFFF + 1) * 1024 = 0x100000000 sectors */
            set_r2_bits(cmd->resp, 127u, 126u, 1u);
            set_r2_bits(cmd->resp, 69u, 48u, 0x3FFFFFu);
          }
        return OS_RESULT_OK;

      case 12u: /* STOP_TRANSMISSION (warm-reset quiesce OR transfer ABORT_XFER) */
        if ((cmd->flags & OS_SDMMC_CMD_FLAG_ABORT_XFER) == 0u)
          {
            hc->saw_warm_reset_cmd12 = true;
            if (hc->card_state == 0u)
              {
                /* Cold card in IDLE ignores CMD12 (SD Spec Table 4-2) */
                return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
              }
            hc->saw_warm_reset_cmd12_acked = true;
            hc->card_state = 4u; /* DATA/RCV -> TRAN, releasing D0..D3 HIGH */
            cmd->resp[0] = make_r1(4u, 0u);
            return OS_RESULT_OK;
          }
        hc->saw_cmd12 = true;
        hc->saw_wait_busy_after_cmd12 = false;
        hc->in_post_cmd12 = true;
        if (hc->fault_triggered)
          {
            hc->abort_halt_before_cmd12 = hc->saw_abort_halt_since_fault;
            if (hc->check_dma_order_on_fault)
              {
                os_dma_mapping probe = OS_DMA_MAPPING_NONE;
                os_result pres = os_dma_prepare_rx(MASTER_SDMMC2,
                                                   g_dtcm_arena,
                                                   512u,
                                                   4u,
                                                   true,
                                                   &probe);
                if (pres.code == OS_OK)
                  {
                    hc->bounce_released_before_cmd12 = true;
                    (void)os_dma_mapping_release(&probe);
                  }
              }
            hc->fault_triggered = false;
          }
        hc->pending_cmd23_blocks = 0u;
        hc->card_state = 4u; /* Recovered to TRAN! */
        if (hc->inject_cmd12_oor)
          {
            hc->inject_cmd12_oor = false;
            hc->erase_seq_open = false;
            cmd->resp[0] = make_r1(4u, MOCK_R1_ADDR_OUT_OF_RANGE);
          }
        else if (hc->erase_seq_open)
          {
            hc->erase_seq_open = false;
            hc->saw_erase_reset_r1 = true;
            cmd->resp[0] = make_r1(4u, MOCK_R1_ERASE_RESET);
          }
        else
          {
            cmd->resp[0] = make_r1(4u, 0u);
          }
        return OS_RESULT_OK;

      case 13u: /* SEND_STATUS */
        if (hc->inject_cmd13_errors_remaining > 0u)
          {
            hc->inject_cmd13_errors_remaining--;
            return mock_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0xCC2CFA11u);
          }
        if (hc->inject_emmc_switch_err)
          {
            hc->inject_emmc_switch_err = false;
            cmd->resp[0] = make_r1(4u, MOCK_R1_SWITCH_ERROR);
            return OS_RESULT_OK;
          }
        if (hc->next_data_fault == FAULT_WP_VIOLATION)
          {
            hc->next_data_fault = FAULT_NONE;
            cmd->resp[0] = make_r1(4u, MOCK_R1_WP_VIOLATION);
            return OS_RESULT_OK;
          }
        if (hc->prg_cmd13_polls_remaining > 0u)
          {
            hc->prg_cmd13_polls_remaining--;
            cmd->resp[0] = (7u /* PRG */ << 9u); /* READY_FOR_DATA = 0 */
            return OS_RESULT_OK;
          }
        if (hc->preserve_card_state_on_cmd13)
          {
            cmd->resp[0] = (hc->card_state << 9u);
            return OS_RESULT_OK;
          }
        hc->card_state = 4u;
        cmd->resp[0] = make_r1(4u, 0u);
        return OS_RESULT_OK;

      case 16u: /* SET_BLOCKLEN */
        if (cmd->arg != 512u)
          {
            cmd->resp[0] = make_r1(4u, MOCK_R1_BLOCK_LEN_ERR);
            return OS_RESULT_OK;
          }
        hc->saw_cmd16 = true;
        cmd->resp[0] = make_r1(4u, 0u);
        return OS_RESULT_OK;

      case 23u: /* SET_BLOCK_COUNT */
        hc->saw_cmd23 = true;
        hc->pending_cmd23_blocks = cmd->arg;
        if (hc->erase_seq_open)
          {
            hc->erase_seq_open = false;
            hc->saw_erase_reset_r1 = true;
            cmd->resp[0] = make_r1(4u, MOCK_R1_ERASE_RESET);
          }
        else
          {
            cmd->resp[0] = make_r1(4u, 0u);
          }
        return OS_RESULT_OK;

      case 32u:
      case 35u:
        if (hc->fail_trim_cmd_index == cmd->cmd_index)
          {
            uint16_t wcode = hc->fail_trim_wire_code;
            uint32_t r1b = hc->fail_trim_r1_bits;
            hc->fail_trim_cmd_index = 0u;
            hc->fail_trim_wire_code = 0u;
            hc->fail_trim_r1_bits = 0u;
            if (wcode != 0u)
              {
                return mock_typed_res(wcode, OS_DOMAIN_STORAGE, 0u, 0x7320u);
              }
            cmd->resp[0] = make_r1(4u, r1b);
            return OS_RESULT_OK;
          }
        if (hc->erase_seq_open)
          {
            hc->erase_seq_open = false;
            hc->saw_erase_seq_error_r1 = true;
            cmd->resp[0] = make_r1(4u, MOCK_R1_ERASE_SEQ_ERROR);
            return OS_RESULT_OK;
          }
        hc->last_erase_start_wire = cmd->arg;
        hc->erase_seq_open = true;
        cmd->resp[0] = make_r1(4u, 0u);
        return OS_RESULT_OK;

      case 33u:
      case 36u:
        if (hc->fail_trim_cmd_index == cmd->cmd_index)
          {
            uint16_t wcode = hc->fail_trim_wire_code;
            uint32_t r1b = hc->fail_trim_r1_bits;
            hc->fail_trim_cmd_index = 0u;
            hc->fail_trim_wire_code = 0u;
            hc->fail_trim_r1_bits = 0u;
            if (wcode != 0u)
              {
                return mock_typed_res(wcode, OS_DOMAIN_STORAGE, 0u, 0x7330u);
              }
            if ((r1b & (MOCK_R1_ERASE_RESET | MOCK_R1_ERASE_SEQ_ERROR)) != 0u)
              {
                hc->erase_seq_open = false;
              }
            cmd->resp[0] = make_r1(4u, r1b);
            return OS_RESULT_OK;
          }
        hc->last_erase_end_wire = cmd->arg;
        cmd->resp[0] = make_r1(4u, 0u);
        return OS_RESULT_OK;

      case 38u:
        if (hc->fail_trim_cmd_index == cmd->cmd_index)
          {
            uint16_t wcode = hc->fail_trim_wire_code;
            uint32_t r1b = hc->fail_trim_r1_bits;
            hc->fail_trim_cmd_index = 0u;
            hc->fail_trim_wire_code = 0u;
            hc->fail_trim_r1_bits = 0u;
            if (wcode != 0u)
              {
                return mock_typed_res(wcode, OS_DOMAIN_STORAGE, 0u, 0x7380u);
              }
            hc->erase_seq_open = false;
            cmd->resp[0] = make_r1(4u, r1b);
            return OS_RESULT_OK;
          }
        hc->erase_seq_open = false;
        hc->cmd38_calls++;
        hc->last_cmd38_arg = cmd->arg;
        hc->last_cmd38_deadline_ns = deadline.monotonic_ns;
        {
          uint64_t s_lba = mock_is_byte_addressed(hc->profile)
                             ? (hc->last_erase_start_wire / 512ULL)
                             : (uint64_t)hc->last_erase_start_wire;
          uint64_t e_lba = mock_is_byte_addressed(hc->profile)
                             ? (hc->last_erase_end_wire / 512ULL)
                             : (uint64_t)hc->last_erase_end_wire;
          uint64_t cur;
          uint64_t lo_end = e_lba < (DISK_BACKING_SECTORS - 1u)
                              ? e_lba
                              : (DISK_BACKING_SECTORS - 1u);

          if (s_lba < DISK_BACKING_SECTORS)
            {
              for (cur = s_lba; cur <= lo_end; cur++)
                {
                  memset(disk_sector_ptr(cur), 0x00, OS_SDMMC_SECTOR_BYTES);
                }
            }
          for (cur = DISK_HIGH_LBA_BASE; cur < DISK_HIGH_LBA_BASE + 16u; cur++)
            {
              if (cur >= s_lba && cur <= e_lba)
                {
                  memset(disk_sector_ptr(cur), 0x00, OS_SDMMC_SECTOR_BYTES);
                }
            }
          if (UINT64_C(2097150) >= s_lba && UINT64_C(2097150) <= e_lba)
            {
              memset(disk_sector_ptr(UINT64_C(2097150)), 0x00, OS_SDMMC_SECTOR_BYTES);
            }
          if (UINT64_C(2097151) >= s_lba && UINT64_C(2097151) <= e_lba)
            {
              memset(disk_sector_ptr(UINT64_C(2097151)), 0x00, OS_SDMMC_SECTOR_BYTES);
            }
          if (UINT64_C(0x7FFFFF) >= s_lba && UINT64_C(0x7FFFFF) <= e_lba)
            {
              memset(disk_sector_ptr(UINT64_C(0x7FFFFF)), 0x00, OS_SDMMC_SECTOR_BYTES);
            }
          if ((uint64_t)UINT32_MAX >= s_lba && (uint64_t)UINT32_MAX <= e_lba)
            {
              memset(disk_sector_ptr((uint64_t)UINT32_MAX), 0x00, OS_SDMMC_SECTOR_BYTES);
            }
        }
        cmd->resp[0] = make_r1(4u, 0u);
        return OS_RESULT_OK;

      case 55u: /* APP_CMD */
        if (!is_sd)
          {
            return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
          }
        hc->app_cmd_next = true;
        cmd->resp[0] = make_r1(hc->card_state,
                               MOCK_R1_APP_CMD |
                                 (hc->latched_illegal_cmd
                                    ? UINT32_C(0x00400000)
                                    : 0u));
        hc->latched_illegal_cmd = false;
        return OS_RESULT_OK;

      default:
        return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
}

static os_result mock_process_data_cmd(mock_sdmmc_hc *hc,
                                       os_sdmmc_cmd *cmd,
                                       const uint8_t *src_tx,
                                       uint8_t *dst_rx,
                                       uint32_t byte_len,
                                       uint8_t block_size_log2,
                                       bool via_poll,
                                       bool via_dma,
                                       uintptr_t raw_dma_addr)
{
  if ((hc->caps.has_card_detect && !hc->card_present) ||
      hc->profile == CARD_NONE)
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  /* 1. Control-plane data commands: ACMD51(8B SCR), SD CMD6(64B), eMMC CMD8(512B) */
  if (cmd->cmd_index == 51u)
    {
      hc->app_cmd_next = false;
      if (byte_len != 8u || block_size_log2 != 3u || dst_rx == NULL)
        {
          return mock_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u, 0u);
        }
      if (via_poll)
        {
          hc->ctrl_poll_calls++;
        }
      if (via_dma)
        {
          hc->ctrl_dma_calls++;
        }
      memset(dst_rx, 0, 8u);
      dst_rx[0] = (hc->profile == CARD_SDSC_V1) ? 0x00u : 0x02u; /* SD_SPEC */
      dst_rx[1] = 0x05u; /* 1-bit + 4-bit supported */
      /* SDSC: disable CMD23 to test open-ended CMD18/25 + CMD12; SDHC/SDXC: enable CMD23 */
      dst_rx[2] = (hc->profile == CARD_SDXC_64G || hc->profile == CARD_SDXC_2TB)
                    ? 0x80u
                    : 0x00u;
      dst_rx[3] = (hc->profile == CARD_SDHC_16G ||
                   hc->profile == CARD_SDXC_64G ||
                   hc->profile == CARD_SDXC_2TB)
                    ? 0x02u
                    : 0x00u;
      cmd->resp[0] = make_r1(4u, MOCK_R1_APP_CMD);
      return OS_RESULT_OK;
    }

  if (cmd->cmd_index == 6u)
    {
      if (byte_len != 64u || block_size_log2 != 6u || dst_rx == NULL)
        {
          return mock_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u, 0u);
        }
      if (via_poll)
        {
          hc->ctrl_poll_calls++;
        }
      if (via_dma)
        {
          hc->ctrl_dma_calls++;
        }
      if ((cmd->arg & UINT32_C(0x80000000)) == 0u)
        {
          hc->saw_sd_cmd6_check = true;
        }
      else
        {
          hc->saw_sd_cmd6_switch = true;
        }
      memset(dst_rx, 0, 64u);
      dst_rx[0] = 0x00u;
      dst_rx[1] = 0x64u; /* 100 mA max current */
      dst_rx[13] = 0x03u; /* Function 0 (DS) & Function 1 (HS) supported */
      dst_rx[16] = 0x01u; /* Function 1 selected */
      cmd->resp[0] = make_r1(4u, 0u);
      return OS_RESULT_OK;
    }

  if (cmd->cmd_index == 8u && hc->profile == CARD_EMMC_32G)
    {
      uint32_t sec_cnt = 67108864u; /* 32 GB = 67,108,864 * 512B sectors */
      if (byte_len != 512u || block_size_log2 != 9u || dst_rx == NULL)
        {
          return mock_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u, 0u);
        }
      if (via_poll)
        {
          hc->ctrl_poll_calls++;
        }
      if (via_dma)
        {
          hc->ctrl_dma_calls++;
        }
      memset(dst_rx, 0, 512u);
      dst_rx[196] = hc->emmc_hs26_only ? 0x01u : 0x03u; /* HS 26 MHz (+ HS 52 MHz) */
      dst_rx[212] = (uint8_t)(sec_cnt & 0xFFu);
      dst_rx[213] = (uint8_t)((sec_cnt >> 8u) & 0xFFu);
      dst_rx[214] = (uint8_t)((sec_cnt >> 16u) & 0xFFu);
      dst_rx[215] = (uint8_t)((sec_cnt >> 24u) & 0xFFu);
      dst_rx[231] = hc->disable_emmc_trim_cap ? 0x00u : 0x10u; /* SEC_GB_CL_EN */
      cmd->resp[0] = make_r1(4u, 0u);
      return OS_RESULT_OK;
    }

  /* 2. Sector data-plane commands: CMD17, CMD18, CMD24, CMD25 */
  hc->data_xfer_calls++;
  hc->last_data_wire_addr = cmd->arg;
  if (byte_len == 0u || (byte_len % OS_SDMMC_SECTOR_BYTES) != 0u ||
      block_size_log2 != 9u)
    {
      hc->bad_sector_len_calls++;
      return mock_typed_res(OS_ALIGNMENT_ERROR, OS_DOMAIN_STORAGE, 0u, byte_len);
    }

  if (via_dma)
    {
      if (is_in_dedic_bounce_pool(raw_dma_addr))
        {
          hc->tier2a_dedic_hits++;
        }
      else if (is_in_shared_bounce_pool(raw_dma_addr))
        {
          hc->tier2b_shared_hits++;
        }
      else
        {
          hc->tier1_zerocopy_hits++;
        }
    }

  /* If card was left stuck in DATA/RCV without CMD12 recovery, fail! */
  if (hc->card_state != 4u)
    {
      return mock_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0xBAD57A7Eu);
    }

  if (hc->next_data_fault == FAULT_OUT_OF_RANGE)
    {
      hc->next_data_fault = FAULT_NONE;
      hc->erase_seq_open = false;
      cmd->resp[0] = make_r1(4u, MOCK_R1_ADDR_OUT_OF_RANGE);
      return OS_RESULT_OK;
    }

  if (hc->next_data_fault == FAULT_ADDR_MISALIGN)
    {
      hc->next_data_fault = FAULT_NONE;
      hc->erase_seq_open = false;
      cmd->resp[0] = make_r1(4u, MOCK_R1_ADDRESS_MISALIGN);
      return OS_RESULT_OK;
    }

  if (hc->next_data_fault == FAULT_DCRCFAIL ||
      hc->next_data_fault == FAULT_DTIMEOUT ||
      hc->next_data_fault == FAULT_IDMATE)
    {
      mock_fault_kind fk = hc->next_data_fault;
      hc->next_data_fault = FAULT_NONE;
      hc->fault_triggered = true;
      hc->saw_abort_halt_since_fault = false;
      hc->abort_halt_before_cmd12 = false;
      if (fk != FAULT_IDMATE)
        {
          if (hc->erase_seq_open)
            {
              hc->erase_seq_open = false;
              hc->saw_erase_reset_r1 = true;
              cmd->resp[0] = make_r1(4u, MOCK_R1_ERASE_RESET);
            }
          else
            {
              cmd->resp[0] = make_r1(4u, 0u);
            }
        }
      hc->card_state = (cmd->cmd_index == 17u || cmd->cmd_index == 18u)
                         ? 5u /* DATA */
                         : 6u /* RCV */;
      return mock_typed_res(fk == FAULT_DTIMEOUT ? OS_TIMEOUT : OS_IO_ERROR,
                          OS_DOMAIN_STORAGE,
                          0u,
                          (uint32_t)fk);
    }

  {
    uint32_t nblocks = byte_len / OS_SDMMC_SECTOR_BYTES;
    uint64_t start_lba;
    uint32_t s;

    if (mock_is_byte_addressed(hc->profile))
      {
        if ((cmd->arg % OS_SDMMC_SECTOR_BYTES) != 0u)
          {
            hc->bad_wire_addr_calls++;
            cmd->resp[0] = make_r1(4u, MOCK_R1_ADDRESS_MISALIGN);
            return OS_RESULT_OK;
          }
        start_lba = (uint64_t)(cmd->arg / OS_SDMMC_SECTOR_BYTES);
      }
    else
      {
        start_lba = (uint64_t)cmd->arg;
      }

    for (s = 0u; s < nblocks; s++)
      {
        uint8_t *dptr = disk_sector_ptr(start_lba + s);
        size_t off = (size_t)s * OS_SDMMC_SECTOR_BYTES;

        if (cmd->cmd_index == 17u || cmd->cmd_index == 18u)
          {
            if (dptr != NULL)
              {
                memcpy(dst_rx + off, dptr, OS_SDMMC_SECTOR_BYTES);
              }
            else
              {
                memset(dst_rx + off, 0xEE, OS_SDMMC_SECTOR_BYTES);
              }
          }
        else if (cmd->cmd_index == 24u || cmd->cmd_index == 25u)
          {
            if (dptr != NULL && hc->next_data_fault != FAULT_WP_VIOLATION)
              {
                memcpy(dptr, src_tx + off, OS_SDMMC_SECTOR_BYTES);
              }
          }
      }

    if (cmd->cmd_index == 24u || cmd->cmd_index == 25u)
      {
        hc->prg_cmd13_polls_remaining = hc->inject_prg_polls_on_write;
      }

    if (hc->pending_cmd23_blocks > 0u)
      {
        hc->pending_cmd23_blocks = 0u;
        hc->card_state = 4u;
      }
    else if (cmd->cmd_index == 18u)
      {
        hc->card_state = 5u; /* Open-ended read stays in DATA until CMD12! */
      }
    else if (cmd->cmd_index == 25u)
      {
        hc->card_state = 6u; /* Open-ended write stays in RCV until CMD12! */
      }
    else
      {
        hc->card_state = 4u;
      }

    if (hc->erase_seq_open)
      {
        hc->erase_seq_open = false;
        hc->saw_erase_reset_r1 = true;
        cmd->resp[0] = make_r1(4u, MOCK_R1_ERASE_RESET);
      }
    else
      {
        cmd->resp[0] = make_r1(4u, 0u);
      }
    return OS_RESULT_OK;
  }
}

static os_result mock_hc_xfer_poll(os_sdmmc_hc_backend *b,
                                   os_sdmmc_cmd *cmd,
                                   const uint8_t *tx_buf,
                                   uint8_t *rx_buf,
                                   uint32_t byte_len,
                                   uint8_t block_size_log2,
                                   uint32_t data_timeout_ms,
                                   os_deadline deadline,
                                   const volatile bool *abort_flag)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  (void)data_timeout_ms;
  (void)deadline;

  if (abort_flag != NULL && *abort_flag)
    {
      return mock_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (hc->honor_cmd_deadline &&
      (deadline.monotonic_ns == 0u ||
       (deadline.monotonic_ns != UINT64_MAX &&
        os_typed_now_ns() >= deadline.monotonic_ns)))
    {
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  hc->xfer_poll_calls++;
  return mock_process_data_cmd(hc,
                               cmd,
                               tx_buf,
                               rx_buf,
                               byte_len,
                               block_size_log2,
                               true,
                               false,
                               0u);
}

static os_result mock_hc_xfer_irq(os_sdmmc_hc_backend *b,
                                  os_sdmmc_cmd *cmd,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t byte_len,
                                  uint8_t block_size_log2,
                                  uint32_t data_timeout_ms,
                                  os_deadline deadline)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  os_result res;
  bool prev_isr;
  (void)data_timeout_ms;
  (void)deadline;

  hc->xfer_irq_calls++;
  res = mock_process_data_cmd(hc,
                              cmd,
                              tx_buf,
                              rx_buf,
                              byte_len,
                              block_size_log2,
                              false,
                              false,
                              0u);

  prev_isr = g_host_in_isr;
  g_host_in_isr = true;
  os_sdmmc_hc_notify_xfer_done(hc->slot, res);
  g_host_in_isr = prev_isr;
  return OS_RESULT_OK;
}

static os_result mock_hc_xfer_dma(os_sdmmc_hc_backend *b,
                                  os_sdmmc_cmd *cmd,
                                  uintptr_t safe_dma_addr,
                                  bool is_rx,
                                  uint32_t byte_len,
                                  uint8_t block_size_log2,
                                  uint32_t data_timeout_ms,
                                  os_deadline deadline)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);
  uint8_t *bus_ptr = resolve_bus_ptr(safe_dma_addr);
  os_result res;
  bool prev_isr;
  (void)data_timeout_ms;
  (void)deadline;

  hc->xfer_dma_calls++;
  hc->async_halted = false;

  if (hc->inject_launch_race_hotplug_vs_done &&
      (cmd->cmd_index == 17u || cmd->cmd_index == 18u))
    {
      hc->inject_launch_race_hotplug_vs_done = false;
      hc->card_present = false;
      cmd->resp[0] = make_r1(4u, 0u);

      /* Fire card_detect(false) FIRST during xfer_launching, then immediately
       * fire notify_xfer_done(OS_RESULT_OK) to verify [B2-1] preserves the
       * first terminal status (OS_MEDIA_CHANGED)!
       */
      prev_isr = g_host_in_isr;
      g_host_in_isr = true;
      os_sdmmc_hc_notify_card_detect(hc->slot, false);
      os_sdmmc_hc_notify_xfer_done(hc->slot, OS_RESULT_OK);
      g_host_in_isr = prev_isr;
      return OS_RESULT_OK;
    }

  if (hc->stall_async_xfer && (cmd->cmd_index == 17u || cmd->cmd_index == 18u))
    {
      hc->fault_triggered = true;
      hc->saw_abort_halt_since_fault = false;
      hc->abort_halt_before_cmd12 = false;
      hc->stalled_dma_addr = safe_dma_addr;
      hc->stalled_byte_len = byte_len;
      hc->stalled_start_lba = mock_is_byte_addressed(hc->profile)
                                ? (uint64_t)(cmd->arg / OS_SDMMC_SECTOR_BYTES)
                                : (uint64_t)cmd->arg;
      hc->card_state = 5u; /* Card enters DATA state */
      cmd->resp[0] = make_r1(4u, 0u);
      if (hc->xfer_started_ev != NULL)
        {
          SetEvent(hc->xfer_started_ev);
        }
      /* Leave transfer pending until notify_xfer_done, abort, or timeout! */
      return OS_RESULT_OK;
    }

  res = mock_process_data_cmd(hc,
                              cmd,
                              is_rx ? NULL : bus_ptr,
                              is_rx ? bus_ptr : NULL,
                              byte_len,
                              block_size_log2,
                              false,
                              true,
                              safe_dma_addr);

  prev_isr = g_host_in_isr;
  g_host_in_isr = true;
  os_sdmmc_hc_notify_xfer_done(hc->slot, res);
  g_host_in_isr = prev_isr;
  return OS_RESULT_OK;
}

static void mock_hc_deinit_hw(os_sdmmc_hc_backend *b)
{
  mock_sdmmc_hc *hc = OS_CONTAINER_OF(b, mock_sdmmc_hc, base);

  /* [ARCH-B4-1] Bus must already be released before deinit_hw tears down port */
  if (!hc->bus_acquired)
    {
      g_hc_deinit_calls++;
    }

  if (hc->busy_sem_inited)
    {
      (void)nxsem_destroy(&hc->busy_sem);
      hc->busy_sem_inited = false;
    }

  hc->dev = NULL;
  hc->slot = NULL;
  g_hc_in_use = false;
}

static const os_sdmmc_hc_backend_ops k_hc_ops_full =
{
  .acquire_bus_hw   = mock_hc_acquire_bus_hw,
  .release_bus_hw   = mock_hc_release_bus_hw,
  .set_bus          = mock_hc_set_bus,
  .power_up_clocks  = mock_hc_power_up_clocks,
  .power_off        = mock_hc_power_off,
  .get_slot_signals = mock_hc_get_slot_signals,
  .exec_cmd         = mock_hc_exec_cmd,
  .wait_busy        = mock_hc_wait_busy,
  .xfer_poll        = mock_hc_xfer_poll,
  .xfer_irq         = mock_hc_xfer_irq,
  .xfer_dma         = mock_hc_xfer_dma,
  .abort_halt       = mock_hc_abort_halt,
  .wake_waiters     = mock_hc_wake_waiters,
  .deinit_hw        = mock_hc_deinit_hw
};

/* Pure-DMA backend ops (xfer_poll == NULL && xfer_irq == NULL) for [D-6] */
static const os_sdmmc_hc_backend_ops k_hc_ops_pure_dma =
{
  .acquire_bus_hw   = mock_hc_acquire_bus_hw,
  .release_bus_hw   = mock_hc_release_bus_hw,
  .set_bus          = mock_hc_set_bus,
  .power_up_clocks  = mock_hc_power_up_clocks,
  .power_off        = mock_hc_power_off,
  .get_slot_signals = mock_hc_get_slot_signals,
  .exec_cmd         = mock_hc_exec_cmd,
  .wait_busy        = mock_hc_wait_busy,
  .xfer_poll        = NULL,
  .xfer_irq         = NULL,
  .xfer_dma         = mock_hc_xfer_dma,
  .abort_halt       = mock_hc_abort_halt
};

typedef struct mock_probe_setup
{
  mock_card_profile profile;
  bool card_present;
  bool write_protected;
  bool wipe_disk;
  os_sdmmc_slot_caps caps;
  const os_sdmmc_hc_backend_ops *ops;
} mock_probe_setup;

static mock_probe_setup g_pending_probe;

static os_result mock_sdmmc_drv_probe(const os_device_desc *dev,
                                      const struct mock_sdmmc_drv_cfg *cfg)
{
  HANDLE start_ev = g_hc.xfer_started_ev;
  HANDLE abort_ev = g_hc.xfer_abort_ev;
  HANDLE busy_ev = g_hc.busy_started_ev;

  (void)cfg;
  if (g_hc.busy_sem_inited)
    {
      (void)nxsem_destroy(&g_hc.busy_sem);
      g_hc.busy_sem_inited = false;
    }
  memset(&g_hc, 0, sizeof(g_hc));
  if (g_pending_probe.wipe_disk)
    {
      memset(g_disk_low, 0xFF, sizeof(g_disk_low));
      memset(g_disk_high, 0xFF, sizeof(g_disk_high));
      memset(g_disk_sdsc_eof, 0xFF, sizeof(g_disk_sdsc_eof));
      memset(g_disk_extreme, 0xFF, sizeof(g_disk_extreme));
    }

  spin_lock_init(&g_hc.busy_lock);
  (void)nxsem_init(&g_hc.busy_sem, 0, 0);
  g_hc.busy_sem_inited = true;
  g_hc.base.ops = g_pending_probe.ops != NULL
                    ? g_pending_probe.ops
                    : &k_hc_ops_full;
  g_hc.dev = dev;
  g_hc.slot = &g_sdmmc_slot;
  g_hc_in_use = (g_hc.base.ops->deinit_hw != NULL);
  g_hc.caps = g_pending_probe.caps;
  g_hc.profile = g_pending_probe.profile;
  g_hc.card_present = g_pending_probe.card_present;
  g_hc.write_protected = g_pending_probe.write_protected;
  g_hc.acmd41_polls_until_ready = 2u;
  g_hc.cmd1_polls_until_ready = 2u;
  g_hc.inject_r3_pseudo_ccrc = true;
  g_hc.xfer_started_ev = start_ev;
  g_hc.xfer_abort_ev = abort_ev;
  g_hc.busy_started_ev = busy_ev;
  if (start_ev != NULL)
    {
      ResetEvent(start_ev);
    }
  if (abort_ev != NULL)
    {
      ResetEvent(abort_ev);
    }
  if (busy_ev != NULL)
    {
      ResetEvent(busy_ev);
    }

  return os_sdmmc_slot_init(&g_sdmmc_slot, dev, &g_hc.base, &g_hc.caps);
}

OS_DRIVER_NO_MMIO_EX(g_mock_sdmmc_driver, struct mock_sdmmc_drv_cfg, mock_sdmmc_drv_probe, 0u, 1u);

/* Minimal standard FDT builder in .bss */
typedef struct fdt_buf
{
  uint8_t sblk[4096];
  size_t slen;
  uint8_t str[1024];
  size_t str_len;
} fdt_buf;

static fdt_buf g_fb;

static void write_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static void fb_w32(fdt_buf *fb, uint32_t v)
{
  write_be32(fb->sblk + fb->slen, v);
  fb->slen += 4u;
}

static uint32_t fb_str_off(fdt_buf *fb, const char *s)
{
  size_t off = 0u;
  size_t nlen = strlen(s) + 1u;
  while (off < fb->str_len)
    {
      if (strcmp((const char *)(fb->str + off), s) == 0)
        {
          return (uint32_t)off;
        }
      off += strlen((const char *)(fb->str + off)) + 1u;
    }
  memcpy(fb->str + fb->str_len, s, nlen);
  off = fb->str_len;
  fb->str_len += nlen;
  return (uint32_t)off;
}

static void fb_begin(fdt_buf *fb, const char *name)
{
  size_t nlen = strlen(name) + 1u;
  fb_w32(fb, FDT_BEGIN_NODE);
  memcpy(fb->sblk + fb->slen, name, nlen);
  fb->slen += nlen;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void fb_end(fdt_buf *fb)
{
  fb_w32(fb, FDT_END_NODE);
}

static void fb_prop_u32(fdt_buf *fb, const char *name, uint32_t v)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, 4u);
  fb_w32(fb, noff);
  fb_w32(fb, v);
}

static void fb_prop_str(fdt_buf *fb, const char *name, const char *s)
{
  uint32_t noff = fb_str_off(fb, name);
  size_t sl = strlen(s) + 1u;
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, (uint32_t)sl);
  fb_w32(fb, noff);
  memcpy(fb->sblk + fb->slen, s, sl);
  fb->slen += sl;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void fb_prop_bytes(fdt_buf *fb,
                           const char *name,
                           const uint8_t *data,
                           size_t len)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, (uint32_t)len);
  fb_w32(fb, noff);
  if (len > 0u && data != NULL)
    {
      memcpy(fb->sblk + fb->slen, data, len);
      fb->slen += len;
      while ((fb->slen & 3u) != 0u)
        {
          fb->sblk[fb->slen++] = 0u;
        }
    }
}

static uint32_t crc32_ieee_slot(const uint8_t *blob,
                                uint32_t total_size,
                                uint32_t crc_off)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;
  for (i = 0u; i < total_size; i++)
    {
      uint8_t b = (i >= crc_off && i < crc_off + 4u) ? 0u : blob[i];
      int bit;
      crc ^= (uint32_t)b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u
                  ? ((crc >> 1) ^ UINT32_C(0xEDB88320))
                  : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static uint32_t finalize_fdt(const fdt_buf *fb,
                             uint32_t crc_sblk_off,
                             uint8_t *out,
                             size_t out_cap)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + (uint32_t)fb->slen;
  uint32_t fdt_size = strings_off + (uint32_t)fb->str_len;
  uint32_t crc_off = struct_off + crc_sblk_off;

  if (fdt_size > out_cap)
    {
      return 0u;
    }

  memset(out, 0, fdt_size);
  write_be32(out + 0x00u, FDT_MAGIC);
  write_be32(out + 0x04u, fdt_size);
  write_be32(out + 0x08u, struct_off);
  write_be32(out + 0x0Cu, strings_off);
  write_be32(out + 0x10u, rsv_off);
  write_be32(out + 0x14u, 17u);
  write_be32(out + 0x18u, 16u);
  write_be32(out + 0x1Cu, 0u);
  write_be32(out + 0x20u, (uint32_t)fb->str_len);
  write_be32(out + 0x24u, (uint32_t)fb->slen);
  memcpy(out + struct_off, fb->sblk, fb->slen);
  memcpy(out + strings_off, fb->str, fb->str_len);
  write_be32(out + crc_off, crc32_ieee_slot(out, fdt_size, crc_off));
  return fdt_size;
}

static const os_dtb_field_desc g_clk_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_clk_cfg, id), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_irq_fields[] =
{
  { "irqn", OS_DTB_FIELD_U32, offsetof(struct mock_irq_cfg, irqn), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_sdmmc_hw_fields[] =
{
  { "slot_id", OS_DTB_FIELD_U32, offsetof(struct mock_sdmmc_drv_cfg, slot_id), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_dma_caps_fields[] =
{
  { "tx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_mode), 1u, NULL, 0u, 0u, 0u, 0u },
  { "tx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_master_id), 1u, NULL, 0u, 0u, 0u, 0u },
  { "tx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, tx_align_bytes), 2u, NULL, 0u, 0u, 0u, 0u },
  { "tx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, tx_max_step_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_mode), 1u, NULL, 0u, 0u, 0u, 0u },
  { "rx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_master_id), 1u, NULL, 0u, 0u, 0u, 0u },
  { "rx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, rx_align_bytes), 2u, NULL, 0u, 0u, 0u, 0u },
  { "rx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, rx_max_step_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "allow_bounce", OS_DTB_FIELD_BOOL, offsetof(os_family_dma_caps, allow_bounce), 1u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_block_fam_fields[] =
{
  { "vfs_path", OS_DTB_FIELD_STR, offsetof(os_block_family_config_t, vfs_path), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_buf", OS_DTB_FIELD_REF_STORAGE, offsetof(os_block_family_config_t, bounce_buf), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_bytes", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, bounce_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "max_hz", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, max_hz), 4u, NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_block_family_config_t, dma), sizeof(os_family_dma_caps),
    g_dma_caps_fields, 9u, sizeof(os_family_dma_caps), 0u, 0u }
};

static const uint8_t k_sdmmc_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0x51u, 0x52u, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u,
  0x59u, 0x5Au, 0x5Bu, 0x5Cu, 0x5Du, 0x5Eu, 0x5Fu, 0x60u,
  0x61u, 0x62u, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u,
  0x69u, 0x6Au, 0x6Bu, 0x6Cu, 0x6Du, 0x6Eu, 0x6Fu, 0x70u
};

static const os_provider_entry g_providers[] =
{
  { "g_mock_clk_prov", &g_mock_clk_prov.base, g_clk_fields, 1u },
  { "g_mock_irq_prov", &g_mock_irq_prov.base, g_irq_fields, 1u }
};

static const os_driver_entry g_drivers[] =
{
  {
    .compatible = "test,mock-sdmmc",
    .driver = &g_mock_sdmmc_driver,
    .hw_fields = g_sdmmc_hw_fields,
    .hw_field_count = 1u,
    .family = OS_FAMILY_BLOCK
  }
};

static const os_family_entry g_families[] =
{
  {
    .name                = "block",
    .family              = OS_FAMILY_BLOCK,
    .family_config_size  = sizeof(os_block_family_config_t),
    .family_config_align = _Alignof(os_block_family_config_t),
    .family_fields       = g_block_fam_fields,
    .family_field_count  = 5u,
    .flags               = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_stride          = sizeof(os_block_dev),
    .dev_align           = _Alignof(os_block_dev),
    .reset               = os_block_family_reset
  }
};

static os_alias_entry g_aliases[] =
{
  { .alias = "sdcard", .family = OS_FAMILY_BLOCK, .optional = false, .target = NULL, .compatible = NULL }
};

static const os_block_alias k_alias_sdcard = { "sdcard", false };

static void setup_memory_topology(void)
{
  uint32_t i;

  for (i = 0u; i < sizeof(g_flash_ro); i++)
    {
      g_flash_ro[i] = (uint8_t)(0x93u ^ ((i * 29u) & 0xFFu));
    }

  memset(g_mem_windows, 0, sizeof(g_mem_windows));

  /* 0: DTCM (CPU-only, unreachable by SDMMC2 IDMA) */
  g_mem_windows[0].name = "DTCM";
  g_mem_windows[0].cpu_base = (uintptr_t)g_dtcm_arena;
  g_mem_windows[0].dma_base = (uintptr_t)g_dtcm_arena;
  g_mem_windows[0].size = sizeof(g_dtcm_arena);
  g_mem_windows[0].master_mask = 0ULL;
  g_mem_windows[0].access = OS_MEMORY_ACCESS_RW;
  g_mem_windows[0].cache_policy = OS_CACHE_POLICY_NONE;
  g_mem_windows[0].cache_line_bytes = 0u;

  /* 1: AXI_SRAM (Write-Back 32B cache line, reachable by SDMMC2 IDMA) */
  g_mem_windows[1].name = "AXI_SRAM";
  g_mem_windows[1].cpu_base = (uintptr_t)g_axi_cpu_cache;
  g_mem_windows[1].dma_base = (uintptr_t)g_axi_cpu_cache + (uintptr_t)0x10000000u;
  g_mem_windows[1].size = AXI_ARENA_BYTES;
  g_mem_windows[1].master_mask = UINT64_C(1) << MASTER_SDMMC2;
  g_mem_windows[1].access = OS_MEMORY_ACCESS_RW;
  g_mem_windows[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  g_mem_windows[1].cache_line_bytes = CACHE_LINE_BYTES;

  /* 2: FLASH (Read-only, reachable by SDMMC2 IDMA via D2-to-D1 bridge) */
  g_mem_windows[2].name = "FLASH";
  g_mem_windows[2].cpu_base = (uintptr_t)g_flash_ro;
  g_mem_windows[2].dma_base = (uintptr_t)g_flash_ro;
  g_mem_windows[2].size = sizeof(g_flash_ro);
  g_mem_windows[2].master_mask = UINT64_C(1) << MASTER_SDMMC2;
  g_mem_windows[2].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
  g_mem_windows[2].cache_policy = OS_CACHE_POLICY_NONE;
  g_mem_windows[2].cache_line_bytes = 0u;

  /* Chip-shared 4096B WB Cacheable dynamic DMA heap for Tier-2A/2B */
  memset(&g_shared_heaps[0], 0, sizeof(g_shared_heaps[0]));
  g_shared_heaps[0].name = "axi_sdmmc_heap";
  g_shared_heaps[0].cpu_base = (uintptr_t)(g_axi_cpu_cache + AXI_SHARED_POOL_OFF);
  g_shared_heaps[0].size = 4096u;
  g_shared_heaps[0].master_mask = UINT64_C(1) << MASTER_SDMMC2;
  g_shared_heaps[0].preference = 0u;
  g_shared_heaps[0].use_krn_heap = false;

  memset(&g_mem_topo, 0, sizeof(g_mem_topo));
  g_mem_topo.windows = g_mem_windows;
  g_mem_topo.window_count = 3u;
  g_mem_topo.cache_ops = &k_sim_cache_ops;
  g_mem_topo.heaps = g_shared_heaps;
  g_mem_topo.heap_count = 1u;

  /* Also map g_sdmmc_slot into a fourth coherent window when pure-DMA maps ctrl_scratch */
}

static os_memory_window g_mem_windows_with_slot[6];
static uint32_t g_override_max_step_bytes;

static os_result install_full_memory_topology(void)
{
  setup_memory_topology();
  memset(g_mem_windows_with_slot, 0, sizeof(g_mem_windows_with_slot));
  memcpy(g_mem_windows_with_slot, g_mem_windows, sizeof(g_mem_windows));

  /* 3: Kernel .bss window hosting g_sdmmc_slot (WB 32B cache line, SDMMC2 reachable) */
  g_mem_windows_with_slot[3].name = "KERNEL_SRAM";
  g_mem_windows_with_slot[3].cpu_base = (uintptr_t)&g_sdmmc_slot;
  g_mem_windows_with_slot[3].dma_base = (uintptr_t)&g_sdmmc_slot;
  g_mem_windows_with_slot[3].size = sizeof(g_sdmmc_slot);
  g_mem_windows_with_slot[3].master_mask = UINT64_C(1) << MASTER_SDMMC2;
  g_mem_windows_with_slot[3].access = OS_MEMORY_ACCESS_RW;
  g_mem_windows_with_slot[3].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  g_mem_windows_with_slot[3].cache_line_bytes = CACHE_LINE_BYTES;

  /* 4 & 5: Two strictly adjacent RW SRAM windows (unreachable by IDMA -> bounce)
   * over g_adj_sram[0..1024) and g_adj_sram[1024..2048) for [B2-3] cross-seam test!
   */
  g_mem_windows_with_slot[4].name = "SRAM_ADJ_A";
  g_mem_windows_with_slot[4].cpu_base = (uintptr_t)g_adj_sram;
  g_mem_windows_with_slot[4].dma_base = (uintptr_t)g_adj_sram;
  g_mem_windows_with_slot[4].size = 2u * OS_SDMMC_SECTOR_BYTES;
  g_mem_windows_with_slot[4].master_mask = 0ULL;
  g_mem_windows_with_slot[4].access = OS_MEMORY_ACCESS_RW;
  g_mem_windows_with_slot[4].cache_policy = OS_CACHE_POLICY_NONE;
  g_mem_windows_with_slot[4].cache_line_bytes = 0u;

  g_mem_windows_with_slot[5].name = "SRAM_ADJ_B";
  g_mem_windows_with_slot[5].cpu_base =
    (uintptr_t)(g_adj_sram + 2u * OS_SDMMC_SECTOR_BYTES);
  g_mem_windows_with_slot[5].dma_base =
    (uintptr_t)(g_adj_sram + 2u * OS_SDMMC_SECTOR_BYTES);
  g_mem_windows_with_slot[5].size = 2u * OS_SDMMC_SECTOR_BYTES;
  g_mem_windows_with_slot[5].master_mask = 0ULL;
  g_mem_windows_with_slot[5].access = OS_MEMORY_ACCESS_RW;
  g_mem_windows_with_slot[5].cache_policy = OS_CACHE_POLICY_NONE;
  g_mem_windows_with_slot[5].cache_line_bytes = 0u;

  g_mem_topo.windows = g_mem_windows_with_slot;
  g_mem_topo.window_count = 6u;

  return os_dma_set_memory_topology(&g_mem_topo);
}

static os_result sdmmc_mem_sync_hook(const os_memory_window *windows,
                                     uint32_t count)
{
  (void)windows;
  (void)count;
  return install_full_memory_topology();
}

static uint32_t build_sdmmc_dtb(const char *vfs_path,
                                uint32_t bounce_bytes,
                                uint32_t max_hz,
                                uint8_t transport_mode,
                                uint8_t *out,
                                size_t out_cap)
{
  uint32_t crc_sblk_off;
  memset(&g_fb, 0, sizeof(g_fb));

  fb_begin(&g_fb, "");
  fb_prop_u32(&g_fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(g_fb.slen + 12u);
  fb_prop_u32(&g_fb, "crc32", 0u);
  fb_prop_bytes(&g_fb, "firmware-fingerprint", k_sdmmc_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&g_fb, "board", "ics-stm32h723zg-sdmmc-test");

  fb_begin(&g_fb, "chosen");
  fb_end(&g_fb);

  fb_begin(&g_fb, "aliases");
  fb_prop_str(&g_fb, "sdcard", "sd0");
  fb_end(&g_fb);

  fb_begin(&g_fb, "providers");
  fb_prop_u32(&g_fb, "count", 2u);
  fb_begin(&g_fb, "g_mock_clk_prov");
  fb_prop_u32(&g_fb, "phandle", 1u);
  fb_prop_str(&g_fb, "symbol", "g_mock_clk_prov");
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&g_fb);
  fb_begin(&g_fb, "g_mock_irq_prov");
  fb_prop_u32(&g_fb, "phandle", 2u);
  fb_prop_str(&g_fb, "symbol", "g_mock_irq_prov");
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_IRQ);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "devices");
  fb_prop_u32(&g_fb, "count", 1u);

  fb_begin(&g_fb, "sd0");
  fb_prop_u32(&g_fb, "phandle", 10u);
  fb_prop_str(&g_fb, "compatible", "test,mock-sdmmc");
  fb_prop_str(&g_fb, "family", "block");
  fb_prop_u32(&g_fb, "init-level", OS_INIT_LEVEL_BUS);

  fb_begin(&g_fb, "resources");
  fb_prop_u32(&g_fb, "count", 2u);
  fb_begin(&g_fb, "item-0");
  fb_prop_u32(&g_fb, "provider", 1u);
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_CLOCK);
  fb_begin(&g_fb, "config");
  fb_prop_u32(&g_fb, "id", 2u);
  fb_end(&g_fb);
  fb_end(&g_fb);
  fb_begin(&g_fb, "item-1");
  fb_prop_u32(&g_fb, "provider", 2u);
  fb_prop_u32(&g_fb, "kind", OS_RESOURCE_IRQ);
  fb_begin(&g_fb, "config");
  fb_prop_u32(&g_fb, "irqn", 124u);
  fb_end(&g_fb);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "family-config");
  fb_prop_str(&g_fb, "vfs_path", vfs_path);
  if (bounce_bytes > 0u)
    {
      fb_begin(&g_fb, "bounce_buf");
      fb_prop_str(&g_fb, "storage-name", "g_os_block_bounce_pool");
      fb_prop_u32(&g_fb, "bytes", bounce_bytes);
      fb_prop_u32(&g_fb, "align", 64u);
      fb_prop_str(&g_fb, "memory-domain", "AXI_SRAM");
      fb_end(&g_fb);
    }
  else
    {
      fb_prop_bytes(&g_fb, "bounce_buf", NULL, 0u);
    }
  fb_prop_u32(&g_fb, "bounce_bytes", bounce_bytes);
  fb_prop_u32(&g_fb, "max_hz", max_hz);
  fb_begin(&g_fb, "dma");
  fb_prop_u32(&g_fb, "tx_mode", transport_mode);
  fb_prop_u32(&g_fb, "tx_master_id", MASTER_SDMMC2);
  fb_prop_u32(&g_fb, "tx_align_bytes", 4u);
  fb_prop_u32(&g_fb,
              "tx_max_step_bytes",
              g_override_max_step_bytes != 0u
                ? g_override_max_step_bytes
                : (65535u * OS_SDMMC_SECTOR_BYTES));
  fb_prop_u32(&g_fb, "rx_mode", transport_mode);
  fb_prop_u32(&g_fb, "rx_master_id", MASTER_SDMMC2);
  fb_prop_u32(&g_fb, "rx_align_bytes", 4u);
  fb_prop_u32(&g_fb,
              "rx_max_step_bytes",
              g_override_max_step_bytes != 0u
                ? g_override_max_step_bytes
                : (65535u * OS_SDMMC_SECTOR_BYTES));
  fb_prop_u32(&g_fb, "allow_bounce", 1u);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "hw-config");
  fb_prop_u32(&g_fb, "slot_id", 2u);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_end(&g_fb);
  fb_end(&g_fb);
  fb_w32(&g_fb, FDT_END);

  return finalize_fdt(&g_fb, crc_sblk_off, out, out_cap);
}

static uint32_t build_empty_dtb(uint8_t *out, size_t out_cap)
{
  uint32_t crc_sblk_off;
  memset(&g_fb, 0, sizeof(g_fb));

  fb_begin(&g_fb, "");
  fb_prop_u32(&g_fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(g_fb.slen + 12u);
  fb_prop_u32(&g_fb, "crc32", 0u);
  fb_prop_bytes(&g_fb, "firmware-fingerprint", k_sdmmc_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&g_fb, "board", "ics-stm32h723zg-sdmmc-empty");

  fb_begin(&g_fb, "chosen");
  fb_end(&g_fb);

  fb_begin(&g_fb, "aliases");
  fb_end(&g_fb);

  fb_begin(&g_fb, "providers");
  fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);

  fb_begin(&g_fb, "devices");
  fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);

  fb_end(&g_fb);
  fb_w32(&g_fb, FDT_END);

  return finalize_fdt(&g_fb, crc_sblk_off, out, out_cap);
}

static bool g_force_has_cd_irq;

static os_result boot_sdmmc_env_ex(const char *vfs_path,
                                   mock_card_profile profile,
                                   bool card_present,
                                   bool write_protected,
                                   bool has_card_detect,
                                   bool has_write_protect,
                                   bool removable,
                                   bool wipe_disk,
                                   os_sdmmc_bus_width max_width,
                                   os_sdmmc_media_policy policy,
                                   uint8_t transport_mode,
                                   uint32_t max_hz,
                                   uint32_t bounce_bytes,
                                   const os_sdmmc_hc_backend_ops *ops_override)
{
  uint32_t dtb_len;

  /* [ARCH-B2-1] Zero manual reset calls here: os_platform_boot() below must
   * automatically invoke os_sdmmc_reset_all() -> os_block_family_reset(),
   * free prior bundle DMA slices, and invoke sdmmc_mem_sync_hook() before
   * /devices Pass 2 allocates CRefStorage!
   */
  os_platform_set_memory_sync_hook(sdmmc_mem_sync_hook);

  memset(&g_pending_probe, 0, sizeof(g_pending_probe));
  g_pending_probe.profile = profile;
  g_pending_probe.card_present = card_present;
  g_pending_probe.write_protected = write_protected;
  g_pending_probe.wipe_disk = wipe_disk;
  g_pending_probe.ops = ops_override;
  g_pending_probe.caps.max_bus_width = max_width;
  g_pending_probe.caps.media_policy = policy;
  g_pending_probe.caps.max_data_bytes = 65535u * OS_SDMMC_SECTOR_BYTES; /* 0x01FFFE00u */
  g_pending_probe.caps.removable = removable;
  g_pending_probe.caps.has_card_detect = has_card_detect;
  g_pending_probe.caps.has_card_detect_irq = has_card_detect && g_force_has_cd_irq;
  g_pending_probe.caps.has_write_protect = has_write_protect;
  g_pending_probe.caps.supports_1v8_signaling = false;

  dtb_len = build_sdmmc_dtb(vfs_path,
                            bounce_bytes,
                            max_hz,
                            transport_mode,
                            g_dtb_blob,
                            sizeof(g_dtb_blob));
  if (dtb_len == 0u)
    {
      return mock_typed_res(OS_NO_MEMORY, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  memset(&g_boot_desc, 0, sizeof(g_boot_desc));
  g_boot_desc.drivers = g_drivers;
  g_boot_desc.driver_count = 1u;
  g_boot_desc.providers = g_providers;
  g_boot_desc.provider_count = 2u;
  g_boot_desc.families = g_families;
  g_boot_desc.family_count = 1u;
  g_boot_desc.aliases = g_aliases;
  g_boot_desc.alias_count = 1u;
  g_boot_desc.system_clock_hz = UINT64_C(550000000);
  g_boot_desc.default_dtb = g_dtb_blob;
  g_boot_desc.default_dtb_size = dtb_len;
  memcpy(g_boot_desc.expected_fingerprint, k_sdmmc_fp, OS_DTB_FINGERPRINT_BYTES);

  return os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc);
}

static os_result boot_sdmmc_env(mock_card_profile profile,
                                bool card_present,
                                os_sdmmc_bus_width max_width,
                                os_sdmmc_media_policy policy,
                                uint8_t transport_mode,
                                uint32_t max_hz,
                                uint32_t bounce_bytes,
                                const os_sdmmc_hc_backend_ops *ops_override)
{
  bool prev_irq = g_force_has_cd_irq;
  os_result res;

  g_force_has_cd_irq = true;
  res = boot_sdmmc_env_ex("/dev/sd0",
                          profile,
                          card_present,
                          false,
                          true,
                          true,
                          profile != CARD_EMMC_32G,
                          true,
                          max_width,
                          policy,
                          transport_mode,
                          max_hz,
                          bounce_bytes,
                          ops_override);
  g_force_has_cd_irq = prev_irq;
  return res;
}

static void fill_pattern(uint8_t *dst, size_t bytes, uint8_t seed)
{
  size_t i;
  for (i = 0u; i < bytes; i++)
    {
      dst[i] = (uint8_t)(((i * 37u) + seed) & 0xFFu);
    }
}

static void sync_axi_arena_clean(void)
{
  memcpy(g_axi_bus_ram, g_axi_cpu_cache, AXI_ARENA_BYTES);
}

static void prepare_canary_slice(uint8_t *arena_cpu,
                                 uint8_t *arena_bus_opt,
                                 size_t slice_off,
                                 size_t slice_len,
                                 uint8_t init_payload)
{
  memset(arena_cpu + slice_off - CANARY_BYTES, CANARY_VAL, CANARY_BYTES);
  memset(arena_cpu + slice_off, init_payload, slice_len);
  memset(arena_cpu + slice_off + slice_len, CANARY_VAL, CANARY_BYTES);

  if (arena_bus_opt != NULL)
    {
      /* Poison backing physical RAM in the canary cache lines so any illegal
       * D-Cache Invalidate on unaligned edges immediately corrupts g_axi_cpu_cache!
       */
      memset(arena_bus_opt + slice_off - CANARY_BYTES,
             BUS_POISON_VAL,
             CANARY_BYTES + slice_len + CANARY_BYTES);
    }
}

static bool verify_canaries_intact(const uint8_t *arena_cpu,
                                   size_t slice_off,
                                   size_t slice_len)
{
  size_t i;
  for (i = 0u; i < CANARY_BYTES; i++)
    {
      if (arena_cpu[slice_off - CANARY_BYTES + i] != CANARY_VAL)
        {
          return false;
        }
      if (arena_cpu[slice_off + slice_len + i] != CANARY_VAL)
        {
          return false;
        }
    }
  return true;
}

/* =========================================================================
 * 1) Card Protocol Matrix: SDSC (v1/v2), SDHC, SDXC, eMMC + S18R==0 & AUTO
 * ========================================================================= */
static int test_card_profiles_and_s18r_guard(void)
{
  os_block blk = { 0u };
  os_block_info info;
  uint8_t *tx = g_axi_cpu_cache + 256u;
  uint8_t *rx = g_axi_cpu_cache + 4096u;

  /* 1A. Empty slot boot -> READY, clock/IRQ parked, open -> OS_NO_MEDIA */
  TEST_CHECK(boot_sdmmc_env(CARD_NONE,
                            false,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_NO_MEDIA);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);

  /* Card slot reports present via CD, but dead/missing card doesn't answer CMD55 */
  g_hc.card_present = true;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_NO_MEDIA);
  TEST_CHECK(!g_hc.powered_on && g_clk_active_count == 0 && g_irq_active_count == 0);

  /* 1B. SDSC 1 GB (SD v1.x: CMD8 timeout degradation + byte addressing + CMD16 + CMD12) */
  TEST_CHECK(boot_sdmmc_env(CARD_SDSC_V1,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 1 && g_irq_active_count == 1);
  TEST_CHECK(g_hc.saw_acmd41 && !g_hc.acmd41_had_s18r && !g_hc.acmd41_had_hcs);
  TEST_CHECK(g_hc.saw_cmd16 && g_hc.saw_acmd42 && g_hc.saw_acmd6);
  TEST_CHECK(!g_hc.saw_sd_cmd6_switch); /* SD_SPEC == 0 stays at 25 MHz DS */

  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.media_kind == OS_BLOCK_MEDIA_SDSC);
  TEST_CHECK(info.sector_count == UINT64_C(2097152)); /* 1 GB */
  TEST_CHECK(info.sector_bytes == 512u);
  TEST_CHECK(info.bus_width == 4u && info.bus_hz == 25000000u);
  TEST_CHECK(strcmp(info.product_name, "SD01G") == 0);

  fill_pattern(tx, 3u * 512u, 0x11u);
  sync_axi_arena_clean();
  memset(rx, 0, 3u * 512u);
  sync_axi_arena_clean();

  TEST_CHECK(os_block_write(blk, 5u, tx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(!g_hc.saw_cmd23 && g_hc.saw_cmd12 && g_hc.bad_wire_addr_calls == 0u);
  TEST_CHECK(os_block_read(blk, 5u, rx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 3u * 512u) == 0);

  TEST_CHECK(os_block_trim(blk, 5u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.last_erase_start_wire == 5u * 512u);
  TEST_CHECK(g_hc.last_erase_end_wire == 6u * 512u);
  TEST_CHECK(g_hc.last_cmd38_arg == 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);

  /* 1C. SDSC 1 GB (SD v2.0: CMD8 0x1AA OK, HCS=1, S18R=0, CCS=0 -> byte addressing) */
  TEST_CHECK(boot_sdmmc_env(CARD_SDSC_V2,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.saw_acmd41 && g_hc.acmd41_had_hcs && !g_hc.acmd41_had_s18r);
  TEST_CHECK(g_hc.saw_sd_cmd6_check && g_hc.saw_sd_cmd6_switch);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.media_kind == OS_BLOCK_MEDIA_SDSC && info.bus_hz == 50000000u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 1D. SDHC 16 GB (sector addressing + CMD23 fastpath without CMD12 + 4-bit 50MHz HS) */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.saw_acmd41 && g_hc.acmd41_had_hcs && !g_hc.acmd41_had_s18r);
  TEST_CHECK(g_hc.saw_acmd42 && g_hc.saw_acmd6);
  TEST_CHECK(g_hc.saw_sd_cmd6_check && g_hc.saw_sd_cmd6_switch);

  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.media_kind == OS_BLOCK_MEDIA_SDHC);
  TEST_CHECK(info.sector_count == UINT64_C(33554432)); /* 16 GB */
  TEST_CHECK(info.bus_width == 4u && info.bus_hz == 50000000u);
  TEST_CHECK(strcmp(info.product_name, "SD16G") == 0);

  fill_pattern(tx, 4u * 512u, 0x37u);
  sync_axi_arena_clean();
  memset(rx, 0, 4u * 512u);
  sync_axi_arena_clean();

  g_hc.saw_cmd12 = false;
  g_hc.saw_cmd23 = false;
  TEST_CHECK(os_block_write(blk, 12u, tx, 4u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.saw_cmd23 && !g_hc.saw_cmd12); /* CMD23 skips CMD12! */
  TEST_CHECK(os_block_read(blk, 12u, rx, 4u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 4u * 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 1E. SDXC 64 GB (large LBA > 32 GB sector addressing) */
  TEST_CHECK(boot_sdmmc_env(CARD_SDXC_64G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.saw_acmd41 && !g_hc.acmd41_had_s18r);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.media_kind == OS_BLOCK_MEDIA_SDXC);
  TEST_CHECK(info.sector_count == UINT64_C(134217728)); /* 64 GB */
  TEST_CHECK(strcmp(info.product_name, "SD64G") == 0);

  fill_pattern(tx, 4u * 512u, 0x7Au);
  sync_axi_arena_clean();
  memset(rx, 0, 4u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, DISK_HIGH_LBA_BASE + 2u, tx, 4u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_read(blk, DISK_HIGH_LBA_BASE + 2u, rx, 4u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 4u * 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 1F. eMMC 32 GB via AUTO fallback (SD timeout -> CMD0 + OD CMD1..3 -> PP CMD9 -> EXT_CSD -> 8-bit 52MHz + TRIM) */
  TEST_CHECK(boot_sdmmc_env(CARD_EMMC_32G,
                            true,
                            OS_SDMMC_BUS_WIDTH_8B,
                            OS_SDMMC_MEDIA_AUTO,
                            OS_TRANSPORT_DMA,
                            52000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.open_drain_during_cmd1_to_3 && g_hc.push_pull_at_cmd9);
  TEST_CHECK(g_hc.card_rca == 2u);
  TEST_CHECK(g_hc.saw_emmc_hs_switch && g_hc.saw_emmc_bw_switch);

  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.media_kind == OS_BLOCK_MEDIA_EMMC);
  TEST_CHECK(info.sector_count == UINT64_C(67108864)); /* 32 GB */
  TEST_CHECK(info.bus_width == 8u && info.bus_hz == 52000000u);
  TEST_CHECK(info.manufacturer_id == 0x15u);
  TEST_CHECK(strcmp(info.product_name, "EMMC32") == 0);
  TEST_CHECK((info.flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) != 0u);

  fill_pattern(tx, 3u * 512u, 0xC3u);
  sync_axi_arena_clean();
  memset(rx, 0, 3u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 10u, tx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_read(blk, 10u, rx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 3u * 512u) == 0);

  TEST_CHECK(os_block_trim(blk, 10u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.last_erase_start_wire == 10u && g_hc.last_erase_end_wire == 12u);
  TEST_CHECK(g_hc.last_cmd38_arg == 1u); /* TRIM bit enabled via EXT_CSD[231] bit 4! */
  TEST_CHECK(os_block_read(blk, 10u, rx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(rx[0] == 0u && rx[1024] == 0u);

  /* [R3-01] eMMC CMD35/CMD36/CMD38 (removable=false, no pre-trim CMD13 liveness):
   * Trim #1 aborts at CMD36 -> Trim #2a expired deadline hits sdmmc_exec_cmd(CMD35)
   * directly -> Trim #2b CMD35 wire timeout -> Trim #3 retries ERASE_SEQ_ERROR!
   */
  TEST_CHECK(os_block_write(blk, 10u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  g_hc.saw_erase_seq_error_r1 = false;
  g_hc.fail_trim_cmd_index = 36u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  TEST_CHECK(os_block_trim(blk, 10u, 2u, OS_DEADLINE_MS(500)).code == OS_CANCELLED);
  TEST_CHECK(g_hc.erase_seq_open);
  TEST_CHECK(os_block_trim(blk, 10u, 2u, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(g_hc.erase_seq_open);
  g_hc.fail_trim_cmd_index = 35u;
  g_hc.fail_trim_wire_code = OS_TIMEOUT;
  TEST_CHECK(os_block_trim(blk, 10u, 2u, OS_DEADLINE_MS(500)).code == OS_TIMEOUT);
  TEST_CHECK(g_hc.erase_seq_open && !g_hc.saw_erase_seq_error_r1);
  TEST_CHECK(os_block_trim(blk, 10u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.saw_erase_seq_error_r1 && !g_hc.erase_seq_open);

  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 1G. eMMC CMD6 SWITCH_ERROR (bit 7 = 0x80u) -> open fails + clean clock/IRQ rollback */
  {
    os_result sres;
    g_hc.inject_emmc_switch_err = true;
    sres = os_block_open(&k_alias_sdcard, &blk);
    TEST_CHECK(sres.code == OS_IO_ERROR && sres.detail == MOCK_R1_SWITCH_ERROR);
    TEST_CHECK(!g_hc.powered_on && g_clk_active_count == 0 && g_irq_active_count == 0);
  }

  return 0;
}

/* =========================================================================
 * 2) Poll / Irq / Dma Transport Coverage + Short-Packet Poll Fastpath & [D-6]
 * ========================================================================= */
static int test_transport_modes_and_ctrl_fastpath(void)
{
  os_block blk = { 0u };
  uint8_t *tx = g_axi_cpu_cache + 512u;
  uint8_t *rx = g_axi_cpu_cache + 4096u;
  uint8_t modes[3] = { OS_TRANSPORT_POLL, OS_TRANSPORT_IRQ, OS_TRANSPORT_DMA };
  uint32_t m;

  for (m = 0u; m < 3u; m++)
    {
      uint8_t mode = modes[m];
      TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                                true,
                                OS_SDMMC_BUS_WIDTH_4B,
                                OS_SDMMC_MEDIA_SD_ONLY,
                                mode,
                                50000000u,
                                mode == OS_TRANSPORT_DMA ? 2048u : 0u,
                                NULL).code == OS_OK);
      TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

      if (mode == OS_TRANSPORT_POLL)
        {
          TEST_CHECK(g_clk_active_count == 1 && g_irq_active_count == 0);
        }
      else
        {
          TEST_CHECK(g_clk_active_count == 1 && g_irq_active_count == 1);
        }

      /* In ALL modes when xfer_poll != NULL, 8B SCR + 2x 64B CMD6 use xfer_poll! */
      TEST_CHECK(g_hc.ctrl_poll_calls == 3u && g_hc.ctrl_dma_calls == 0u);

      fill_pattern(tx, 3u * 512u, (uint8_t)(0x40u + m));
      sync_axi_arena_clean();
      memset(rx, 0, 3u * 512u);
      sync_axi_arena_clean();

      TEST_CHECK(os_block_write(blk, 2u, tx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
      TEST_CHECK(os_block_read(blk, 2u, rx, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
      TEST_CHECK(memcmp(tx, rx, 3u * 512u) == 0);

      if (mode == OS_TRANSPORT_POLL)
        {
          TEST_CHECK(g_hc.xfer_irq_calls == 0u && g_hc.xfer_dma_calls == 0u);
        }
      else if (mode == OS_TRANSPORT_IRQ)
        {
          TEST_CHECK(g_hc.xfer_irq_calls == 2u && g_hc.xfer_dma_calls == 0u);
        }
      else
        {
          TEST_CHECK(g_hc.xfer_dma_calls == 2u && g_hc.xfer_irq_calls == 0u);
        }

      TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
      TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);
    }

  /* [D-6] Pure-DMA controller (xfer_poll == NULL):
   * Shrink shared bounce pool to 0 blocks to PROVE 8B SCR & 64B CMD6 map
   * 64B-aligned ctrl_scratch directly with ZERO bounce slot consumption!
   */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            0u,
                            &k_hc_ops_pure_dma).code == OS_OK);
  g_mem_topo.heaps = NULL;
  g_mem_topo.heap_count = 0u;
  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&g_mem_topo).code == OS_OK);

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.ctrl_poll_calls == 0u && g_hc.ctrl_dma_calls == 3u);

  fill_pattern(tx, 2u * 512u, 0x99u);
  sync_axi_arena_clean();
  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 0u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_read(blk, 0u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  return 0;
}

/* =========================================================================
 * 3) Fault Recovery, [D-12] Backoff, R1 Decoding, Cross-Thread Abort, Hotplug
 * ========================================================================= */
typedef struct ev_counter_sink
{
  os_block_listener base;
  volatile LONG events;
  volatile LONG calls;
} ev_counter_sink;

static void on_sdmmc_ev(os_block_listener *self, uint32_t events)
{
  ev_counter_sink *s = OS_CONTAINER_OF(self, ev_counter_sink, base);
  InterlockedOr(&s->events, (LONG)events);
  InterlockedIncrement(&s->calls);
}

typedef struct abort_worker_ctx
{
  os_block blk;
  os_result res;
  uint64_t done_ns;
} abort_worker_ctx;

static DWORD WINAPI abort_read_worker(LPVOID arg)
{
  abort_worker_ctx *ctx = (abort_worker_ctx *)arg;
  ctx->res = os_block_read(ctx->blk,
                           0u,
                           g_axi_cpu_cache + 512u,
                           2u,
                           OS_DEADLINE_MS(5000));
  ctx->done_ns = os_typed_now_ns();
  return 0u;
}

static DWORD WINAPI abort_trim_worker(LPVOID arg)
{
  abort_worker_ctx *ctx = (abort_worker_ctx *)arg;
  ctx->res = os_block_trim(ctx->blk,
                           4u,
                           2u,
                           OS_DEADLINE_MS(5000));
  ctx->done_ns = os_typed_now_ns();
  return 0u;
}

static int test_fault_recovery_d12_abort_and_hotplug(void)
{
  os_block blk = { 0u };
  os_block blk2 = { 0u };
  ev_counter_sink sink;
  uint8_t *tx = g_axi_cpu_cache + 512u;
  uint8_t *rx = g_axi_cpu_cache + 4096u;
  mock_fault_kind faults[3] = { FAULT_DCRCFAIL, FAULT_DTIMEOUT, FAULT_IDMATE };
  uint32_t f;
  os_result res;

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;

  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            0u /* Use shared bounce pool to verify exact DMA release order! */,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_INSERTED |
                                   OS_BLOCK_EV_MEDIA_REMOVED |
                                   OS_BLOCK_EV_IO_ERROR).code == OS_OK);

  fill_pattern(tx, 2u * 512u, 0x55u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 4u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 3A. DCRCFAIL / DTIMEOUT / IDMATE -> abort_halt -> release DMA -> CMD12 recovery */
  g_shared_heaps[0].size = 544u; /* 1 x 512B + 32B hdr: second 512B probe returns OS_NO_MEMORY while held */
  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&g_mem_topo).code == OS_OK);
  for (f = 0u; f < 3u; f++)
    {
      uint32_t halts_before = g_hc.abort_halt_calls;
      g_hc.saw_cmd12 = false;
      g_hc.bounce_still_held_at_abort_halt = false;
      g_hc.bounce_released_before_cmd12 = false;
      g_hc.check_dma_order_on_fault = true;
      g_hc.next_data_fault = faults[f];

      res = os_block_read(blk, 4u, g_dtcm_arena + 256u, 2u, OS_DEADLINE_MS(500));
      g_hc.check_dma_order_on_fault = false;
      TEST_CHECK(res.code == (faults[f] == FAULT_DTIMEOUT ? OS_TIMEOUT : OS_IO_ERROR));
      TEST_CHECK(g_hc.abort_halt_calls > halts_before);
      TEST_CHECK(g_hc.saw_cmd12 && g_hc.abort_halt_before_cmd12);
      TEST_CHECK(g_hc.bounce_still_held_at_abort_halt &&
                 g_hc.bounce_released_before_cmd12);
      TEST_CHECK(g_hc.card_state == 4u); /* Back in TRAN! */

      /* Next normal read immediately succeeds without re-opening */
      memset(rx, 0, 2u * 512u);
      sync_axi_arena_clean();
      TEST_CHECK(os_block_read(blk, 4u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
      TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);
    }
  g_shared_heaps[0].size = 4096u;
  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&g_mem_topo).code == OS_OK);
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  /* 3B. [D-12] Post-write PRG busy for 6 rounds of CMD13 -> 4 fast + backoff sleep */
  g_hc.inject_prg_polls_on_write = 6u;
  g_hc.cmd13_calls = 0u;
  TEST_CHECK(os_block_write(blk, 8u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 7u);
  g_hc.inject_prg_polls_on_write = 0u;

  /* 3C. R1 WP_VIOLATION -> OS_PERMISSION_DENIED + detail;
   *     OUT_OF_RANGE & ADDRESS_MISALIGN -> OS_INVALID_ARGUMENT + detail ([ARCH-B2-3])
   */
  g_hc.next_data_fault = FAULT_WP_VIOLATION;
  res = os_block_write(blk, 8u, tx, 1u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_PERMISSION_DENIED);
  TEST_CHECK(res.detail == MOCK_R1_WP_VIOLATION);

  g_hc.next_data_fault = FAULT_OUT_OF_RANGE;
  res = os_block_read(blk, 8u, rx, 1u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(res.detail == MOCK_R1_ADDR_OUT_OF_RANGE);

  g_hc.next_data_fault = FAULT_ADDR_MISALIGN;
  res = os_block_read(blk, 8u, rx, 1u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(res.detail == MOCK_R1_ADDRESS_MISALIGN);

  /* 3D. Cross-thread os_block_abort wakes stalled DMA transfer quickly -> OS_CANCELLED */
  {
    abort_worker_ctx wctx;
    HANDLE th;
    uint64_t abort_call_ns;

    memset(&wctx, 0, sizeof(wctx));
    wctx.blk = blk;
    ResetEvent(g_hc.xfer_started_ev);
    ResetEvent(g_hc.xfer_abort_ev);
    g_hc.stall_async_xfer = true;

    th = CreateThread(NULL, 0u, abort_read_worker, &wctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(WaitForSingleObject(g_hc.xfer_started_ev, 1000u) == WAIT_OBJECT_0);

    abort_call_ns = os_typed_now_ns();
    TEST_CHECK(os_block_abort(blk).code == OS_OK);
    TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_hc.stall_async_xfer = false;

    TEST_CHECK(wctx.res.code == OS_CANCELLED);
    TEST_CHECK(wctx.done_ns >= abort_call_ns);
    /* Verify abort woke the blocked transfer promptly (well within 20ms on Windows scheduler, <1ms typical) */
    TEST_CHECK((wctx.done_ns - abort_call_ns) < UINT64_C(20000000));
    TEST_CHECK(g_hc.abort_halt_before_cmd12 && g_hc.card_state == 4u);

    /* Session stays valid after os_block_abort! */
    memset(rx, 0, 2u * 512u);
    sync_axi_arena_clean();
    TEST_CHECK(os_block_read(blk, 4u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
    TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);
  }

  /* 3E. ISR-safe os_sdmmc_hc_notify_card_detect -> OS_MEDIA_CHANGED protection */
  {
    os_block_info pre_info;
    os_block_info post_info;
    bool prev_isr;

    TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);

    g_hc.card_present = false;
    prev_isr = g_host_in_isr;
    g_host_in_isr = true;
    os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
    g_host_in_isr = prev_isr;

    TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_REMOVED) != 0);
    memset(&post_info, 0xFF, sizeof(post_info));
    TEST_CHECK(os_block_get_info(blk, &post_info).code == OS_OK);
    TEST_CHECK((post_info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u);
    TEST_CHECK((post_info.flags & OS_BLOCK_FLAG_REMOVABLE) != 0u);
    TEST_CHECK((post_info.flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) == 0u);
    TEST_CHECK(post_info.sector_bytes == OS_SDMMC_SECTOR_BYTES);
    TEST_CHECK(post_info.sector_count == 0u);
    TEST_CHECK(post_info.product_name[0] == '\0');
    TEST_CHECK(post_info.media_kind == OS_BLOCK_MEDIA_UNKNOWN);
    TEST_CHECK(post_info.bus_hz == 0u);
    TEST_CHECK(post_info.bus_width == 0u);
    TEST_CHECK(post_info.media_generation == pre_info.media_generation + 1u);
    TEST_CHECK(os_block_read(blk, 4u, rx, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
    TEST_CHECK(os_block_write(blk, 4u, tx, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);

    /* Re-insert card while old handle is still open -> old handle STILL rejected! */
    g_hc.card_present = true;
    prev_isr = g_host_in_isr;
    g_host_in_isr = true;
    os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, true);
    g_host_in_isr = prev_isr;

    TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_INSERTED) != 0);
    TEST_CHECK(os_block_write(blk, 4u, tx, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);

    /* Close old handle and open fresh handle -> new media_generation bound */
    TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk2).code == OS_OK);
    TEST_CHECK(os_block_get_info(blk2, &post_info).code == OS_OK);
    TEST_CHECK(post_info.media_generation > pre_info.media_generation);
    TEST_CHECK(os_block_read(blk2, 4u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

    /* 3F. [B4-3] wake_waiters immediately wakes wait_busy on both os_block_abort
     * (-> OS_CANCELLED) and ISR os_sdmmc_hc_notify_card_detect (-> OS_MEDIA_CHANGED)!
     */
    {
      abort_worker_ctx wctx;
      HANDLE th;
      uint64_t wake_call_ns;
      uint32_t wakes_before;

      /* 3F-1: User os_block_abort during blocked wait_busy -> OS_CANCELLED */
      memset(&wctx, 0, sizeof(wctx));
      wctx.blk = blk2;
      ResetEvent(g_hc.busy_started_ev);
      wakes_before = g_hc.wake_waiters_calls;
      g_hc.stall_wait_busy = true;

      th = CreateThread(NULL, 0u, abort_trim_worker, &wctx, 0u, NULL);
      TEST_CHECK(th != NULL);
      TEST_CHECK(WaitForSingleObject(g_hc.busy_started_ev, 1000u) == WAIT_OBJECT_0);

      wake_call_ns = os_typed_now_ns();
      TEST_CHECK(os_block_abort(blk2).code == OS_OK);
      TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      g_hc.stall_wait_busy = false;

      TEST_CHECK(g_hc.wake_waiters_calls == wakes_before + 1u);
      TEST_CHECK(wctx.res.code == OS_CANCELLED);
      TEST_CHECK(wctx.done_ns >= wake_call_ns);
      TEST_CHECK((wctx.done_ns - wake_call_ns) < UINT64_C(50000000));
      TEST_CHECK(os_block_read(blk2, 4u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

      /* 3F-2: ISR notify_card_detect(false) during blocked wait_busy -> OS_MEDIA_CHANGED */
      memset(&wctx, 0, sizeof(wctx));
      wctx.blk = blk2;
      ResetEvent(g_hc.busy_started_ev);
      wakes_before = g_hc.wake_waiters_calls;
      g_hc.stall_wait_busy = true;

      th = CreateThread(NULL, 0u, abort_trim_worker, &wctx, 0u, NULL);
      TEST_CHECK(th != NULL);
      TEST_CHECK(WaitForSingleObject(g_hc.busy_started_ev, 1000u) == WAIT_OBJECT_0);

      wake_call_ns = os_typed_now_ns();
      g_hc.card_present = false;
      prev_isr = g_host_in_isr;
      g_host_in_isr = true;
      os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
      g_host_in_isr = prev_isr;

      TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      g_hc.stall_wait_busy = false;
      g_hc.card_present = true;

      TEST_CHECK(g_hc.wake_waiters_calls == wakes_before + 1u);
      TEST_CHECK(wctx.res.code == OS_MEDIA_CHANGED);
      TEST_CHECK(wctx.done_ns >= wake_call_ns);
      TEST_CHECK((wctx.done_ns - wake_call_ns) < UINT64_C(50000000));
    }

    TEST_CHECK(os_block_close(blk2, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  return 0;
}

/* =========================================================================
 * 4) ADR-005 Sector Atomicity & Cache-Line Canary Suite (Tier-1 / 2A / 2B)
 * ========================================================================= */
static int test_adr005_sector_atomicity_and_canaries(void)
{
  os_block blk = { 0u };
  const size_t base_off = 512u;

  /* ---- Part A: Tier-1 Zero-Copy + Tier-2A Dedicated Multi-Sector bounce_buf (1024B = 2 sectors) ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u /* K = 2 sectors dedicated bounce_buf */,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* A1. 32B-aligned WB AXI_SRAM TX & RX (4 sectors) -> Tier-1 Zero-Copy */
  fill_pattern(g_expected_pat, 4u * 512u, 0x21u);
  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off, 4u * 512u, 0u);
  memcpy(g_axi_cpu_cache + base_off, g_expected_pat, 4u * 512u);

  g_hc.tier1_zerocopy_hits = 0u;
  g_hc.tier2a_dedic_hits = 0u;
  g_hc.tier2b_shared_hits = 0u;
  TEST_CHECK(os_block_write(blk, 20u, g_axi_cpu_cache + base_off, 4u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier1_zerocopy_hits == 1u && g_hc.tier2a_dedic_hits == 0u);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off, 4u * 512u));

  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 4096u, 4u * 512u, 0xCCu);
  TEST_CHECK(os_block_read(blk, 20u, g_axi_cpu_cache + base_off + 4096u, 4u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier1_zerocopy_hits == 2u && g_hc.tier2a_dedic_hits == 0u);
  TEST_CHECK(memcmp(g_axi_cpu_cache + base_off + 4096u, g_expected_pat, 4u * 512u) == 0);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 4096u, 4u * 512u));

  /* A2. +4B word-aligned WB AXI_SRAM:
   * - TX hits Tier-1 Zero-Copy (Clean preserves dirty canaries in shared 32B line!)
   * - RX hits Tier-2A multi-sector bounce (2 + 1 sectors, zero Invalidate on caller slice!)
   */
  fill_pattern(g_expected_pat, 3u * 512u, 0x63u);
  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 4u, 3u * 512u, 0u);
  memcpy(g_axi_cpu_cache + base_off + 4u, g_expected_pat, 3u * 512u);

  g_hc.tier1_zerocopy_hits = 0u;
  g_hc.tier2a_dedic_hits = 0u;
  TEST_CHECK(os_block_write(blk, 30u, g_axi_cpu_cache + base_off + 4u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier1_zerocopy_hits == 1u && g_hc.tier2a_dedic_hits == 0u);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 4u, 3u * 512u));

  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 4096u + 4u, 3u * 512u, 0x77u);
  TEST_CHECK(os_block_read(blk, 30u, g_axi_cpu_cache + base_off + 4096u + 4u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2a_dedic_hits == 2u); /* 2-sector CMD18 + 1-sector CMD17 */
  TEST_CHECK(memcmp(g_axi_cpu_cache + base_off + 4096u + 4u, g_expected_pat, 3u * 512u) == 0);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 4096u + 4u, 3u * 512u));

  /* A3. +3B byte-misaligned WB AXI_SRAM TX & RX (5 sectors -> 2 + 2 + 1 via Tier-2A) */
  fill_pattern(g_expected_pat, 5u * 512u, 0x8Bu);
  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 3u, 5u * 512u, 0u);
  memcpy(g_axi_cpu_cache + base_off + 3u, g_expected_pat, 5u * 512u);

  g_hc.tier2a_dedic_hits = 0u;
  TEST_CHECK(os_block_write(blk, 40u, g_axi_cpu_cache + base_off + 3u, 5u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2a_dedic_hits == 3u);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 3u, 5u * 512u));

  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 4096u + 3u, 5u * 512u, 0x11u);
  TEST_CHECK(os_block_read(blk, 40u, g_axi_cpu_cache + base_off + 4096u + 3u, 5u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2a_dedic_hits == 6u);
  TEST_CHECK(memcmp(g_axi_cpu_cache + base_off + 4096u + 3u, g_expected_pat, 5u * 512u) == 0);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 4096u + 3u, 5u * 512u));

  /* A4. Unreachable DTCM (+3B) TX & RX + Read-Only FLASH zero-copy TX & RX permission check */
  fill_pattern(g_expected_pat, 3u * 512u, 0xD4u);
  prepare_canary_slice(g_dtcm_arena, NULL, 256u + 3u, 3u * 512u, 0u);
  memcpy(g_dtcm_arena + 256u + 3u, g_expected_pat, 3u * 512u);

  g_hc.tier2a_dedic_hits = 0u;
  TEST_CHECK(os_block_write(blk, 50u, g_dtcm_arena + 256u + 3u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2a_dedic_hits == 2u);
  TEST_CHECK(verify_canaries_intact(g_dtcm_arena, 256u + 3u, 3u * 512u));

  prepare_canary_slice(g_dtcm_arena, NULL, 2560u + 3u, 3u * 512u, 0xEEu);
  TEST_CHECK(os_block_read(blk, 50u, g_dtcm_arena + 2560u + 3u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2a_dedic_hits == 4u);
  TEST_CHECK(memcmp(g_dtcm_arena + 2560u + 3u, g_expected_pat, 3u * 512u) == 0);
  TEST_CHECK(verify_canaries_intact(g_dtcm_arena, 2560u + 3u, 3u * 512u));

  /* FLASH TX -> Tier-1 zero-copy; FLASH RX -> OS_PERMISSION_DENIED! */
  g_hc.tier1_zerocopy_hits = 0u;
  TEST_CHECK(os_block_write(blk, 60u, g_flash_ro, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier1_zerocopy_hits == 1u);
  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off, 2u * 512u, 0u);
  TEST_CHECK(os_block_read(blk, 60u, g_axi_cpu_cache + base_off, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(g_axi_cpu_cache + base_off, g_flash_ro, 2u * 512u) == 0);
  TEST_CHECK(os_block_read(blk, 60u, g_flash_ro, 1u, OS_DEADLINE_MS(500)).code == OS_PERMISSION_DENIED);

  TEST_CHECK(g_hc.bad_sector_len_calls == 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- Part B: Tier-2B Shared 512B Bounce Pool (bounce_bytes = 0, no dedicated bounce_buf) ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            0u /* No dedicated bounce_buf -> forces Tier-2B! */,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* B1. +3B WB AXI_SRAM TX & +4B WB AXI_SRAM RX (3 sectors -> 1 x 1536B unfragmented heap bounce!) */
  fill_pattern(g_expected_pat, 3u * 512u, 0xE7u);
  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 3u, 3u * 512u, 0u);
  memcpy(g_axi_cpu_cache + base_off + 3u, g_expected_pat, 3u * 512u);

  g_hc.tier2a_dedic_hits = 0u;
  g_hc.tier2b_shared_hits = 0u;
  TEST_CHECK(os_block_write(blk, 70u, g_axi_cpu_cache + base_off + 3u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2b_shared_hits == 1u && g_hc.tier2a_dedic_hits == 0u);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 3u, 3u * 512u));

  prepare_canary_slice(g_axi_cpu_cache, g_axi_bus_ram, base_off + 4096u + 4u, 3u * 512u, 0x44u);
  TEST_CHECK(os_block_read(blk, 70u, g_axi_cpu_cache + base_off + 4096u + 4u, 3u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.tier2b_shared_hits == 2u && g_hc.tier2a_dedic_hits == 0u);
  TEST_CHECK(memcmp(g_axi_cpu_cache + base_off + 4096u + 4u, g_expected_pat, 3u * 512u) == 0);
  TEST_CHECK(verify_canaries_intact(g_axi_cpu_cache, base_off + 4096u + 4u, 3u * 512u));

  /* B2. DTCM TX & RX via Tier-2B shared 512B bounce pool */
  fill_pattern(g_expected_pat, 2u * 512u, 0x1Fu);
  prepare_canary_slice(g_dtcm_arena, NULL, 256u + 4u, 2u * 512u, 0u);
  memcpy(g_dtcm_arena + 256u + 4u, g_expected_pat, 2u * 512u);
  TEST_CHECK(os_block_write(blk, 75u, g_dtcm_arena + 256u + 4u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(verify_canaries_intact(g_dtcm_arena, 256u + 4u, 2u * 512u));

  prepare_canary_slice(g_dtcm_arena, NULL, 2048u + 3u, 2u * 512u, 0x99u);
  TEST_CHECK(os_block_read(blk, 75u, g_dtcm_arena + 2048u + 3u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(g_dtcm_arena + 2048u + 3u, g_expected_pat, 2u * 512u) == 0);
  TEST_CHECK(verify_canaries_intact(g_dtcm_arena, 2048u + 3u, 2u * 512u));

  /* Global invariant: 100% of data transfers had (byte_len % 512 == 0) */
  TEST_CHECK(g_hc.bad_sector_len_calls == 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  return 0;
}

/* =========================================================================
 * 5) os_sdmmc_slot_init Parameter & Backend Ops Validation Negative Tests
 * ========================================================================= */
static int test_slot_init_validation(void)
{
  const os_device_desc *dev;
  os_sdmmc_slot_caps bad_caps;

  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  dev = os_platform_find_by_name("sd0");
  TEST_CHECK(dev != NULL);

  TEST_CHECK(os_sdmmc_slot_init(NULL, dev, &g_hc.base, &g_hc.caps).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, NULL, &g_hc.base, &g_hc.caps).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, dev, NULL, &g_hc.caps).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, dev, &g_hc.base, NULL).code == OS_INVALID_ARGUMENT);

  bad_caps = g_hc.caps;
  bad_caps.max_data_bytes = 0x01FFFFFFu; /* Not a multiple of 512B ([D-8])! */
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, dev, &g_hc.base, &bad_caps).code == OS_INVALID_ARGUMENT);

  bad_caps = g_hc.caps;
  bad_caps.media_policy = OS_SDMMC_MEDIA_SD_ONLY;
  bad_caps.max_bus_width = OS_SDMMC_BUS_WIDTH_8B; /* 8-bit illegal for SD_ONLY */
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, dev, &g_hc.base, &bad_caps).code == OS_CONFIG_CONFLICT);

  /* [EXP-01] has_card_detect_irq without has_card_detect is invalid */
  bad_caps = g_hc.caps;
  bad_caps.has_card_detect = false;
  bad_caps.has_card_detect_irq = true;
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, dev, &g_hc.base, &bad_caps).code == OS_CONFIG_CONFLICT);

  return 0;
}

/* =========================================================================
 * 6) [ARCH-B2-1] Automatic Cross-DTB Reboot & [ARCH-B2-2] CD-less Slot Probe
 * ========================================================================= */
static int test_arch_b2_reboot_and_cd_less_slot(void)
{
  os_block blk = { 0u };
  os_block blk2 = { 0u };
  os_block_info pre_info;
  os_block_info post_info;
  ev_counter_sink sink;
  uint8_t *tx = g_axi_cpu_cache + 512u;
  uint8_t *rx = g_axi_cpu_cache + 4096u;
  struct inode *vfs_node;
  uint32_t empty_len;
  uint32_t base_deinits;
  bool prev_isr;

  /* ---- 6A. [ARCH-B2-1] & [ARCH-B4-1] Cross-DTB Reboot WITHOUT manual reset calls ----
   * Boot #1 (/dev/sd0, SDHC) -> open session (clock+IRQ active) -> directly
   * boot DTB #2 (/dev/mmc0, eMMC) without closing or calling any reset helper!
   * boot_from_blob() must run os_sdmmc_reset_all() BEFORE os_block_family_reset()
   * and BEFORE os_dtb_decode_boot(), halting/releasing the active SDMMC bus,
   * invoking deinit_hw() once on the old backend, unregistering /dev/sd0, and
   * probing /dev/mmc0 cleanly.
   */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0",
                               CARD_SDHC_16G,
                               true,
                               false,
                               true,
                               true,
                               true,
                               true,
                               OS_SDMMC_BUS_WIDTH_4B,
                               OS_SDMMC_MEDIA_SD_ONLY,
                               OS_TRANSPORT_DMA,
                               50000000u,
                               1024u,
                               NULL).code == OS_OK);
  base_deinits = g_hc_deinit_calls;
  TEST_CHECK(g_hc_in_use);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd0") != NULL);
  TEST_CHECK(host_fs_find_blockdriver("/dev/mmc0") == NULL);
  TEST_CHECK(host_fs_blockdriver_count() == 1u);

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.bus_acquired && g_clk_active_count == 1 && g_irq_active_count == 1);
  TEST_CHECK(g_sdmmc_slot.block_port != NULL);

  fill_pattern(tx, 2u * 512u, 0xA2u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 3u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Directly reboot into DTB #2 (/dev/mmc0) while blk is STILL open! */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/mmc0",
                               CARD_EMMC_32G,
                               true,
                               false,
                               false,
                               false,
                               false,
                               false /* preserve backing sectors across reboot */,
                               OS_SDMMC_BUS_WIDTH_8B,
                               OS_SDMMC_MEDIA_EMMC_ONLY,
                               OS_TRANSPORT_DMA,
                               52000000u,
                               1024u,
                               NULL).code == OS_OK);

  /* Old controller bus was cleanly released & deinit_hw() fired once before re-probe */
  TEST_CHECK(g_hc_deinit_calls == base_deinits + 1u);
  TEST_CHECK(g_hc_in_use);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);
  TEST_CHECK(host_fs_find_blockdriver("/dev/sd0") == NULL);
  vfs_node = host_fs_find_blockdriver("/dev/mmc0");
  TEST_CHECK(vfs_node != NULL && host_fs_blockdriver_count() == 1u);

  /* Old handle from Boot #1 is rejected; fresh Boot #2 session works */
  TEST_CHECK(os_block_read(blk, 3u, rx, 2u, OS_DEADLINE_MS(200)).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk2).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 1 && g_irq_active_count == 1);
  TEST_CHECK(os_block_get_info(blk2, &post_info).code == OS_OK);
  TEST_CHECK(post_info.media_kind == OS_BLOCK_MEDIA_EMMC);
  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk2, 3u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);

  /* Reboot into an empty DTB (0 devices) while blk2 is open -> verify
   * os_sdmmc_reset_all() invokes deinit_hw() to tear down the controller port,
   * zeroes g_sdmmc_slot.block_port == NULL, and unregisters /dev/mmc0!
   */
  empty_len = build_empty_dtb(g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(empty_len > 0u);
  g_boot_desc.alias_count = 0u;
  g_boot_desc.default_dtb = g_dtb_blob;
  g_boot_desc.default_dtb_size = empty_len;
  TEST_CHECK(os_platform_boot(g_dtb_blob, empty_len, &g_boot_desc).code == OS_OK);
  TEST_CHECK(g_hc_deinit_calls == base_deinits + 2u);
  TEST_CHECK(!g_hc_in_use && g_hc.dev == NULL && g_hc.slot == NULL);
  TEST_CHECK(g_sdmmc_slot.block_port == NULL);
  TEST_CHECK(!g_sdmmc_slot.card_initialized);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);
  TEST_CHECK(host_fs_blockdriver_count() == 0u);

  /* ---- 6B. [ARCH-B2-2] Soldered/non-CD slot (!has_card_detect, !has_write_protect) ----
   * Raw GPIO signals report card_present=false & write_protected=true, yet caps
   * disable both pins -> driver must ignore raw pins and spurious CD IRQs!
   */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/mmc0",
                               CARD_EMMC_32G,
                               false /* raw card_present floating LOW */,
                               true  /* raw write_protected floating HIGH */,
                               false /* has_card_detect = false */,
                               false /* has_write_protect = false */,
                               false /* removable = false */,
                               true,
                               OS_SDMMC_BUS_WIDTH_8B,
                               OS_SDMMC_MEDIA_EMMC_ONLY,
                               OS_TRANSPORT_DMA,
                               52000000u,
                               1024u,
                               NULL).code == OS_OK);

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED |
                                   OS_BLOCK_EV_MEDIA_INSERTED).code == OS_OK);

  fill_pattern(tx, 2u * 512u, 0x5Cu);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 6u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Spurious ISR notify_card_detect on a !has_card_detect slot must be ignored */
  prev_isr = g_host_in_isr;
  g_host_in_isr = true;
  os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
  g_host_in_isr = prev_isr;
  TEST_CHECK(sink.events == 0);

  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 6u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 6C. [ARCH-B2-2] Removable CD-less TF card slot (removable && !has_card_detect) ----
   * Hardware has NO CD pin (raw card_present=false), so presence when initialized
   * is verified via bounded CMD13 liveness probe in sdmmc_block_probe_media()!
   */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0",
                               CARD_SDHC_16G,
                               false /* raw card_present unwired/false */,
                               false,
                               false /* has_card_detect = false */,
                               false /* has_write_protect = false */,
                               true  /* removable = true (TF socket without CD pin!) */,
                               true,
                               OS_SDMMC_BUS_WIDTH_4B,
                               OS_SDMMC_MEDIA_SD_ONLY,
                               OS_TRANSPORT_DMA,
                               50000000u,
                               1024u,
                               NULL).code == OS_OK);

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);
  TEST_CHECK((pre_info.flags & OS_BLOCK_FLAG_REMOVABLE) != 0u);
  TEST_CHECK((pre_info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u);

  fill_pattern(tx, 2u * 512u, 0xB7u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 9u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Confirm CMD13 online probe runs during session get_info/read while card present */
  g_hc.cmd13_calls = 0u;
  TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls >= 1u);

  /* Physically pull TF card from CD-less socket -> CMD13 times out on bus! */
  g_hc.profile = CARD_NONE;
  g_hc.cmd13_calls = 0u;
  TEST_CHECK(os_block_read(blk, 9u, rx, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(g_hc.cmd13_calls >= 1u);
  TEST_CHECK(!g_sdmmc_slot.card_initialized);
  TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_REMOVED) != 0);
  TEST_CHECK(os_block_write(blk, 9u, tx, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);

  /* Re-insert TF card: stale handle MUST still fail with OS_MEDIA_CHANGED */
  g_hc.profile = CARD_SDHC_16G;
  g_hc.acmd41_polls_until_ready = 1u;
  TEST_CHECK(os_block_read(blk, 9u, rx, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);

  /* Close stale handle -> open fresh handle -> re-enumerates with incremented generation */
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk2).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk2, &post_info).code == OS_OK);
  TEST_CHECK(post_info.media_generation > pre_info.media_generation);
  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk2, 9u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);
  TEST_CHECK(os_block_close(blk2, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);

  return 0;
}

/* =========================================================================
 * 7) [B2-1] ~ [B2-5] Concurrency, Window Bounds, EOF CMD12 & 2TB/TRIM Probes
 * ========================================================================= */
static int test_b2_red_probes(void)
{
  os_block blk = { 0u };
  os_block blk2 = { 0u };
  os_block_info info;
  ev_counter_sink sink;
  uint8_t *tx = g_axi_cpu_cache + 512u;
  uint8_t *rx = g_axi_cpu_cache + 4096u;
  os_result res;
  bool prev_isr;

  /* ---- 7A. [B2-1] Spurious/residual semaphore wakeups + launch race ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  fill_pattern(tx, 2u * 512u, 0x3Eu);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 14u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Inject 2 early/spurious tokens onto xfer_done_sem while xfer_dma is in flight:
   * worker must NOT falsely fail with OS_TIMEOUT or halt DMA; must wait for real
   * os_sdmmc_hc_notify_xfer_done and complete with OS_OK + exact payload!
   */
  {
    abort_worker_ctx wctx;
    HANDLE th;
    sem_t *slot_sem = &sdmmc_slot_priv(&g_sdmmc_slot)->xfer_done_sem;
    uint32_t halts_before = g_hc.abort_halt_calls;
    uint8_t *stalled_bus;

    /* Copy LBA 14..15 to LBA 0..1 because abort_read_worker reads LBA 0..1 */
    TEST_CHECK(os_block_write(blk, 0u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
    memset(g_axi_cpu_cache + 512u, 0, 2u * 512u);
    sync_axi_arena_clean();

    memset(&wctx, 0, sizeof(wctx));
    wctx.blk = blk;
    ResetEvent(g_hc.xfer_started_ev);
    g_hc.stall_async_xfer = true;

    th = CreateThread(NULL, 0u, abort_read_worker, &wctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(WaitForSingleObject(g_hc.xfer_started_ev, 1000u) == WAIT_OBJECT_0);

    /* Spurious post #1 & #2 while DMA is still active! */
    (void)nxsem_post(slot_sem);
    Sleep(5u);
    (void)nxsem_post(slot_sem);
    Sleep(5u);

    /* Worker must STILL be waiting, with zero abort_halt calls! */
    TEST_CHECK(WaitForSingleObject(th, 0u) == WAIT_TIMEOUT);
    TEST_CHECK(g_hc.abort_halt_calls == halts_before);

    /* Now finish the simulated DMA transfer into bus RAM and post real done ISR */
    stalled_bus = resolve_bus_ptr(g_hc.stalled_dma_addr);
    memcpy(stalled_bus, disk_sector_ptr(0u), 2u * 512u);
    g_hc.fault_triggered = false;
    g_hc.card_state = 4u;
    g_hc.stall_async_xfer = false;

    prev_isr = g_host_in_isr;
    g_host_in_isr = true;
    os_sdmmc_hc_notify_xfer_done(&g_sdmmc_slot, OS_RESULT_OK);
    g_host_in_isr = prev_isr;

    TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
    CloseHandle(th);

    TEST_CHECK(wctx.res.code == OS_OK);
    TEST_CHECK(g_hc.abort_halt_calls == halts_before);
    fill_pattern(g_expected_pat, 2u * 512u, 0x3Eu);
    TEST_CHECK(memcmp(g_axi_cpu_cache + 512u, g_expected_pat, 2u * 512u) == 0);
  }

  /* [B2-1] Part 2: Synchronous xfer_launching race — notify_card_detect(false)
   * followed immediately by notify_xfer_done(OS_OK) MUST preserve first terminal
   * status OS_MEDIA_CHANGED!
   */
  g_hc.inject_launch_race_hotplug_vs_done = true;
  res = os_block_read(blk, 0u, rx, 1u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 7B. [B2-2] Blocked os_block_read + ISR notify_card_detect(false)+(true) bounce ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED |
                                   OS_BLOCK_EV_MEDIA_INSERTED).code == OS_OK);

  {
    abort_worker_ctx wctx;
    HANDLE th;

    memset(&wctx, 0, sizeof(wctx));
    wctx.blk = blk;
    ResetEvent(g_hc.xfer_started_ev);
    g_hc.stall_async_xfer = true;

    th = CreateThread(NULL, 0u, abort_read_worker, &wctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(WaitForSingleObject(g_hc.xfer_started_ev, 1000u) == WAIT_OBJECT_0);

    /* ISR contact bounce: card removed then immediately re-inserted while read blocked! */
    prev_isr = g_host_in_isr;
    g_host_in_isr = true;
    g_hc.card_present = false;
    os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
    g_hc.card_present = true;
    os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, true);
    g_host_in_isr = prev_isr;

    TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_hc.stall_async_xfer = false;

    /* MUST report OS_MEDIA_CHANGED, NEVER overwritten with OS_CANCELLED! */
    TEST_CHECK(wctx.res.code == OS_MEDIA_CHANGED);
    TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_REMOVED) != 0);
    TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_INSERTED) != 0);
    TEST_CHECK(os_block_read(blk, 0u, rx, 1u, OS_DEADLINE_MS(200)).code == OS_MEDIA_CHANGED);
  }
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 7C. [B2-3] Tier-2A/2B caller window bounds, FLASH tail & adjacent RW seam ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u /* Tier-2A 2-sector dedicated bounce_buf */,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* 7C-1: Unmapped .bss buffer under Tier-2A -> OS_DMA_UNREACHABLE (zero HW xfer!) */
  {
    uint32_t xfers_before = g_hc.data_xfer_calls;
    res = os_block_read(blk, 0u, g_unmapped_buf, 1u, OS_DEADLINE_MS(300));
    TEST_CHECK(res.code == OS_DMA_UNREACHABLE && res.domain == OS_DOMAIN_MEMORY);
    res = os_block_write(blk, 0u, g_unmapped_buf, 1u, OS_DEADLINE_MS(300));
    TEST_CHECK(res.code == OS_DMA_UNREACHABLE && res.domain == OS_DOMAIN_MEMORY);
    TEST_CHECK(g_hc.data_xfer_calls == xfers_before);
  }

  /* 7C-2: Read/write straddling read-only FLASH tail boundary -> zero ASan OOB! */
  {
    uint8_t *flash_tail = g_flash_ro + (FLASH_RO_BYTES - 256u);
    uint32_t xfers_before = g_hc.data_xfer_calls;

    res = os_block_read(blk, 0u, flash_tail, 1u, OS_DEADLINE_MS(300));
    TEST_CHECK((res.code == OS_PERMISSION_DENIED || res.code == OS_DMA_UNREACHABLE) &&
               res.domain == OS_DOMAIN_MEMORY);

    res = os_block_write(blk, 0u, flash_tail, 1u, OS_DEADLINE_MS(300));
    TEST_CHECK(res.code == OS_DMA_UNREACHABLE && res.domain == OS_DOMAIN_MEMORY);
    TEST_CHECK(g_hc.data_xfer_calls == xfers_before);
  }

  /* 7C-3: 2-sector RW straddling seam between adjacent SRAM_ADJ_A & SRAM_ADJ_B (Tier-2A) */
  fill_pattern(g_expected_pat, 2u * 512u, 0x6Du);
  memcpy(g_adj_sram + 512u, g_expected_pat, 2u * 512u);
  TEST_CHECK(os_block_write(blk, 18u, g_adj_sram + 512u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  memset(g_adj_sram + 512u, 0, 2u * 512u);
  TEST_CHECK(os_block_read(blk, 18u, g_adj_sram + 512u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(g_adj_sram + 512u, g_expected_pat, 2u * 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 7C-4: Same 2-sector cross-seam RW under Tier-2B with 2048B shared DMA heap
   * (max_bounce_block >= 1024 -> step_sectors=2 -> OS_DMA_UNREACHABLE -> fallback step_sectors=1!)
   */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            0u /* Tier-2B */,
                            NULL).code == OS_OK);
  os_dma_reset();
  TEST_CHECK(os_dma_set_memory_topology(&g_mem_topo).code == OS_OK);

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  fill_pattern(g_expected_pat, 2u * 512u, 0x94u);
  memcpy(g_adj_sram + 512u, g_expected_pat, 2u * 512u);
  TEST_CHECK(os_block_write(blk, 22u, g_adj_sram + 512u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  memset(g_adj_sram + 512u, 0, 2u * 512u);
  TEST_CHECK(os_block_read(blk, 22u, g_adj_sram + 512u, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(g_adj_sram + 512u, g_expected_pat, 2u * 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 7C-5: Non-zero DMA max_step_bytes < 512B rejected by os_sdmmc_slot_init */
  g_override_max_step_bytes = 256u;
  res = boot_sdmmc_env(CARD_SDHC_16G,
                       true,
                       OS_SDMMC_BUS_WIDTH_4B,
                       OS_SDMMC_MEDIA_SD_ONLY,
                       OS_TRANSPORT_DMA,
                       50000000u,
                       1024u,
                       NULL);
  g_override_max_step_bytes = 0u;
  TEST_CHECK(res.code != OS_OK);

  /* ---- 7D. [B2-4] Open-ended CMD18 at end-of-card masks CMD12 ADDR_OUT_OF_RANGE ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDSC_V1,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.sector_count == UINT64_C(2097152));

  fill_pattern(tx, 2u * 512u, 0xC8u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk,
                            info.sector_count - 2u,
                            tx,
                            2u,
                            OS_DEADLINE_MS(500)).code == OS_OK);

  /* Open-ended CMD18 reading last 2 sectors -> CMD12 returns ADDR_OUT_OF_RANGE -> OS_OK! */
  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  g_hc.inject_cmd12_oor = true;
  g_hc.saw_cmd12 = false;
  TEST_CHECK(os_block_read(blk,
                           info.sector_count - 2u,
                           rx,
                           2u,
                           OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.saw_cmd12 && g_hc.saw_wait_busy_after_cmd12);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);

  /* Non-EOF CMD18 with CMD12 ADDR_OUT_OF_RANGE -> STILL drains wait_busy, then returns error! */
  g_hc.inject_cmd12_oor = true;
  g_hc.saw_cmd12 = false;
  res = os_block_read(blk, 10u, rx, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.detail == MOCK_R1_ADDR_OUT_OF_RANGE);
  TEST_CHECK(g_hc.saw_cmd12 && g_hc.saw_wait_busy_after_cmd12);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 7E. [B2-5] 4GB Byte-Addr Cap, 2TB SDXC UINT32_MAX + Infinite TRIM, eMMC No-TRIM ---- */
  /* 7E-1: Byte-addressed card: LBA 0x7FFFFF (wire 0xFFFFFE00) OK; LBA 0x800000 rejected! */
  TEST_CHECK(boot_sdmmc_env(CARD_SDSC_4G_BYTE,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  fill_pattern(tx, 512u, 0x7Fu);
  sync_axi_arena_clean();
  memset(rx, 0, 512u);
  sync_axi_arena_clean();

  TEST_CHECK(os_block_write(blk, UINT64_C(0x7FFFFF), tx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.last_data_wire_addr == UINT32_C(0xFFFFFE00));
  TEST_CHECK(os_block_read(blk, UINT64_C(0x7FFFFF), rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);

  /* LBA 0x800000 would overflow 32-bit byte wire address -> MUST reject! */
  TEST_CHECK(os_block_read(blk, UINT64_C(0x800000), rx, 1u, OS_DEADLINE_MS(500)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_write(blk, UINT64_C(0x800000), tx, 1u, OS_DEADLINE_MS(500)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_read(blk, UINT64_C(0x7FFFFF), rx, 2u, OS_DEADLINE_MS(500)).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 7E-2: 2TB SDXC (0x100000000 sectors): LBA UINT32_MAX RW + full-card infinite TRIM! */
  TEST_CHECK(boot_sdmmc_env(CARD_SDXC_2TB,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk2).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk2, &info).code == OS_OK);
  TEST_CHECK(info.media_kind == OS_BLOCK_MEDIA_SDXC);
  TEST_CHECK(info.sector_count == UINT64_C(0x100000000));

  fill_pattern(tx, 512u, 0xE2u);
  sync_axi_arena_clean();
  memset(rx, 0, 512u);
  sync_axi_arena_clean();

  TEST_CHECK(os_block_write(blk2, (uint64_t)UINT32_MAX, tx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.last_data_wire_addr == UINT32_MAX);
  TEST_CHECK(os_block_read(blk2, (uint64_t)UINT32_MAX, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);

  TEST_CHECK(os_block_trim(blk2,
                           0u,
                           UINT64_C(0x100000000),
                           OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_hc.last_erase_start_wire == 0u);
  TEST_CHECK(g_hc.last_erase_end_wire == UINT32_MAX);
  TEST_CHECK(g_hc.last_cmd38_deadline_ns == UINT64_MAX);
  TEST_CHECK(os_block_read(blk2, (uint64_t)UINT32_MAX, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(rx[0] == 0u && rx[511] == 0u);
  TEST_CHECK(os_block_close(blk2, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 7E-3: eMMC with EXT_CSD[231] = 0 (no SEC_GB_CL_EN) -> trim returns OS_UNSUPPORTED! */
  TEST_CHECK(boot_sdmmc_env(CARD_EMMC_32G,
                            true,
                            OS_SDMMC_BUS_WIDTH_8B,
                            OS_SDMMC_MEDIA_EMMC_ONLY,
                            OS_TRANSPORT_DMA,
                            52000000u,
                            1024u,
                            NULL).code == OS_OK);
  g_hc.disable_emmc_trim_cap = true;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK((info.flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) == 0u);

  fill_pattern(tx, 512u, 0xA9u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 10u, tx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);

  g_hc.cmd38_calls = 0u;
  TEST_CHECK(os_block_trim(blk, 10u, 1u, OS_DEADLINE_MS(500)).code == OS_UNSUPPORTED);
  TEST_CHECK(g_hc.cmd38_calls == 0u);

  memset(rx, 0, 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 10u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  return 0;
}

/* =========================================================================
 * 8) [EXP-01..04, EXP-09..12] Round-1 Expert Audit Regression Suite
 * ========================================================================= */
static int test_exp_audit_regressions(void)
{
  os_block blk = { 0u };
  os_block blk2 = { 0u };
  os_block_info pre_info;
  os_block_info post_info;
  ev_counter_sink sink;
  uint8_t *tx = g_axi_cpu_cache + 512u;
  uint8_t *rx = g_axi_cpu_cache + 4096u;
  os_result res;
  bool present_out = false;
  bool ro_out = false;
  uint32_t gen_out = 0u;

  /* ---- 8A. [EXP-01] Polled CD (has_card_detect=true, has_card_detect_irq=false) vs EXTI ---- */
  /* 1) EXTI-IRQ slot (has_card_detect_irq=true) skips CMD13 bus probe on get_info */
  g_force_has_cd_irq = true;
  TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0",
                               CARD_SDHC_16G,
                               true,
                               false,
                               true  /* has_card_detect = true */,
                               true,
                               true  /* removable = true */,
                               true,
                               OS_SDMMC_BUS_WIDTH_4B,
                               OS_SDMMC_MEDIA_SD_ONLY,
                               OS_TRANSPORT_DMA,
                               50000000u,
                               1024u,
                               NULL).code == OS_OK);
  g_force_has_cd_irq = false;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  g_hc.cmd13_calls = 0u;
  TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 2) Polled-CD slot (ICS V1.3 PD12: removable=true, has_card_detect=true,
   *    has_card_detect_irq=false):
   *    - Clean read/write do NOT issue redundant proactive CMD13;
   *    - 1x CMD13 CRC noise is tolerated via retry without false removal;
   *    - OS_DEADLINE_IMMEDIATE returns OS_TIMEOUT without false removal;
   *    - Idle Card A (16G SDHC) -> cold Idle Card B (64G SDXC) swap while
   *      card_present stays true clears stale geometry, fires MEDIA_REMOVED,
   *      and returns OS_MEDIA_CHANGED until re-opened!
   */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0",
                               CARD_SDHC_16G,
                               true  /* card_present stays true across idle swap */,
                               false,
                               true  /* has_card_detect = true */,
                               true,
                               true  /* removable = true */,
                               true,
                               OS_SDMMC_BUS_WIDTH_4B,
                               OS_SDMMC_MEDIA_SD_ONLY,
                               OS_TRANSPORT_DMA,
                               50000000u,
                               1024u,
                               NULL).code == OS_OK);
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(!g_hc.ever_saw_power_save_true); /* [EXP-02] */
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);
  TEST_CHECK(pre_info.sector_count == UINT64_C(33554432));

  /* Clean read/write do NOT issue redundant proactive CMD13 */
  fill_pattern(tx, 512u, 0x73u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 4u, tx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  g_hc.cmd13_calls = 0u;
  memset(rx, 0, 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 4u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 0u);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);

  /* Single-packet CMD13 CRC noise -> 1x retry succeeds, card NOT marked removed */
  g_hc.cmd13_calls = 0u;
  g_hc.inject_cmd13_errors_remaining = 1u;
  TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 2u);
  TEST_CHECK(g_sdmmc_slot.card_initialized);
  TEST_CHECK((pre_info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u);
  TEST_CHECK(sink.events == 0u);

  /* Caller OS_DEADLINE_IMMEDIATE during probe_media -> OS_TIMEOUT without false removal */
  g_hc.honor_cmd_deadline = true;
  res = g_sdmmc_slot.block_hw.ops->probe_media(&g_sdmmc_slot.block_hw,
                                               true,
                                               OS_DEADLINE_IMMEDIATE,
                                               &present_out,
                                               &ro_out,
                                               &gen_out);
  g_hc.honor_cmd_deadline = false;
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(g_sdmmc_slot.card_initialized);
  TEST_CHECK(sink.events == 0u);

  /* Idle card swap: Card A (16G SDHC) pulled and Card B (64G SDXC) inserted
   * in cold IDLE state (0) while polled PD12 sees card_present == true!
   */
  g_hc.profile = CARD_SDXC_64G;
  g_hc.card_state = 0u; /* Cold IDLE state < TRAN */
  g_hc.preserve_card_state_on_cmd13 = true;
  g_hc.cmd13_calls = 0u;
  memset(&post_info, 0xFF, sizeof(post_info));
  TEST_CHECK(os_block_get_info(blk, &post_info).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 2u); /* Initial CMD13 + 1x retry before mark_removed */
  TEST_CHECK(!g_sdmmc_slot.card_initialized);
  TEST_CHECK(post_info.sector_count == 0u);
  TEST_CHECK((post_info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u);
  TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_REMOVED) != 0u);
  g_hc.preserve_card_state_on_cmd13 = false;

  /* Subsequent session I/O returns OS_MEDIA_CHANGED until closed & re-opened */
  TEST_CHECK(os_block_read(blk, 4u, rx, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_write(blk, 4u, tx, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_trim(blk, 4u, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  g_hc.acmd41_polls_until_ready = 1u;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk2).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk2, &post_info).code == OS_OK);
  TEST_CHECK(post_info.media_kind == OS_BLOCK_MEDIA_SDXC);
  TEST_CHECK(post_info.sector_count == UINT64_C(134217728));
  TEST_CHECK(post_info.media_generation > pre_info.media_generation);
  TEST_CHECK(os_block_close(blk2, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 8B. [EXP-03] & [EXP-04] card_busy_pending Across Timed-Out Write/Trim & clear_abort ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* [EXP-04] Verify backend clear_abort clears slot->abort_requested */
  TEST_CHECK(g_sdmmc_slot.block_hw.ops->clear_abort != NULL);
  g_sdmmc_slot.abort_requested = true;
  g_sdmmc_slot.block_hw.ops->clear_abort(&g_sdmmc_slot.block_hw);
  TEST_CHECK(!g_sdmmc_slot.abort_requested);

  /* [EXP-03] 1) Write post-data wait_busy times out leaving card in PRG (7u):
   * Next os_block_read MUST await sdmmc_wait_card_tran before CMD17 and succeed!
   */
  fill_pattern(tx, 512u, 0x9Bu);
  sync_axi_arena_clean();
  g_hc.fail_next_wait_busy_timeout = true;
  TEST_CHECK(os_block_write(blk, 12u, tx, 1u, OS_DEADLINE_MS(500)).code == OS_TIMEOUT);
  TEST_CHECK(g_hc.card_state == 7u);

  g_hc.cmd13_calls = 0u;
  memset(rx, 0, 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 12u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls >= 3u);
  TEST_CHECK(g_hc.card_state == 4u);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);

  /* [EXP-03] 2) CMD38 trim wait_busy times out leaving card in PRG (7u):
   * Next os_block_write MUST await sdmmc_wait_card_tran before CMD24 and succeed!
   */
  g_hc.fail_next_wait_busy_timeout = true;
  TEST_CHECK(os_block_trim(blk, 12u, 1u, OS_DEADLINE_MS(500)).code == OS_TIMEOUT);
  TEST_CHECK(g_hc.card_state == 7u);

  fill_pattern(tx, 512u, 0x4Du);
  sync_axi_arena_clean();
  g_hc.cmd13_calls = 0u;
  TEST_CHECK(os_block_write(blk, 12u, tx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls >= 3u);
  TEST_CHECK(g_hc.card_state == 4u);
  memset(rx, 0, 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 12u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 8C. [EXP-09], [EXP-10], [EXP-11], [EXP-02] Handshake, CMD0 Re-Issue & 48 MHz HS Thresholds ---- */
  /* [EXP-10]: SDSC v1.x latches ILLEGAL_COMMAND on CMD8 -> driver re-issues CMD0 (cmd0_calls >= 2) */
  TEST_CHECK(boot_sdmmc_env(CARD_SDSC_V1,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.cmd0_calls >= 2u);
  TEST_CHECK(!g_hc.ever_saw_power_save_true);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* [EXP-11] SD at 48 MHz (> 25 MHz) MUST issue CMD6 HS switch and run at 48 MHz */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            48000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.saw_sd_cmd6_check && g_hc.saw_sd_cmd6_switch);
  TEST_CHECK(g_hc.cur_bus.target_hz == 48000000u);
  TEST_CHECK(!g_hc.ever_saw_power_save_true);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* [EXP-11] SD at 25 MHz (<= 25 MHz) MUST NOT issue CMD6 HS switch */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            25000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(!g_hc.saw_sd_cmd6_check && !g_hc.saw_sd_cmd6_switch);
  TEST_CHECK(g_hc.cur_bus.target_hz == 25000000u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* [EXP-09] & [EXP-11] eMMC at 48 MHz (> 26 MHz, HS_52):
   *   - 512B CMD8 EXT_CSD uses xfer_poll (ctrl_poll_calls == 1, ctrl_dma_calls == 0);
   *   - CMD6 HS_TIMING switch runs and bus is configured to 48 MHz;
   *   - power_save stays false throughout!
   */
  TEST_CHECK(boot_sdmmc_env(CARD_EMMC_32G,
                            true,
                            OS_SDMMC_BUS_WIDTH_8B,
                            OS_SDMMC_MEDIA_EMMC_ONLY,
                            OS_TRANSPORT_DMA,
                            48000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.ctrl_poll_calls == 1u && g_hc.ctrl_dma_calls == 0u);
  TEST_CHECK(g_hc.saw_emmc_hs_switch);
  TEST_CHECK(g_hc.cur_bus.target_hz == 48000000u);
  TEST_CHECK(!g_hc.ever_saw_power_save_true);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* [EXP-11] eMMC at 26 MHz (<= 26 MHz) OR HS_26-only eMMC at 48 MHz MUST NOT issue HS switch */
  TEST_CHECK(boot_sdmmc_env(CARD_EMMC_32G,
                            true,
                            OS_SDMMC_BUS_WIDTH_8B,
                            OS_SDMMC_MEDIA_EMMC_ONLY,
                            OS_TRANSPORT_DMA,
                            26000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(!g_hc.saw_emmc_hs_switch);
  TEST_CHECK(g_hc.cur_bus.target_hz == 26000000u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  TEST_CHECK(boot_sdmmc_env(CARD_EMMC_32G,
                            true,
                            OS_SDMMC_BUS_WIDTH_8B,
                            OS_SDMMC_MEDIA_EMMC_ONLY,
                            OS_TRANSPORT_DMA,
                            48000000u,
                            1024u,
                            NULL).code == OS_OK);
  g_hc.emmc_hs26_only = true;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(!g_hc.saw_emmc_hs_switch);
  TEST_CHECK(g_hc.cur_bus.target_hz == 26000000u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 8D. [EXP-12] Open-ended CMD25 at end-of-card masks CMD12 ADDR_OUT_OF_RANGE ---- */
  TEST_CHECK(boot_sdmmc_env(CARD_SDSC_V2,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk, &pre_info).code == OS_OK);
  TEST_CHECK(pre_info.sector_count == UINT64_C(2097152));

  fill_pattern(tx, 2u * 512u, 0xD6u);
  sync_axi_arena_clean();
  g_hc.inject_cmd12_oor = true;
  g_hc.saw_cmd12 = false;
  TEST_CHECK(os_block_write(blk,
                            pre_info.sector_count - 2u,
                            tx,
                            2u,
                            OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.saw_cmd12 && g_hc.saw_wait_busy_after_cmd12);

  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk,
                           pre_info.sector_count - 2u,
                           rx,
                           2u,
                           OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);

  /* Non-EOF open-ended CMD25 with CMD12 ADDR_OUT_OF_RANGE still surfaces error! */
  g_hc.inject_cmd12_oor = true;
  g_hc.saw_cmd12 = false;
  res = os_block_write(blk, 10u, tx, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT && res.detail == MOCK_R1_ADDR_OUT_OF_RANGE);
  TEST_CHECK(g_hc.saw_cmd12 && g_hc.saw_wait_busy_after_cmd12);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 8E. Review Round 2 Regressions: R1 state > PRG liveness & sticky-error TRAN clear ---- */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0",
                               CARD_SDHC_16G,
                               true  /* polled PD12 sees card_present=true */,
                               false,
                               true  /* has_card_detect = true */,
                               false /* has_write_protect = false */,
                               true  /* removable = true */,
                               true,
                               OS_SDMMC_BUS_WIDTH_4B,
                               OS_SDMMC_MEDIA_SD_ONLY,
                               OS_TRANSPORT_DMA,
                               50000000u,
                               1024u,
                               NULL).code == OS_OK);
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED).code == OS_OK);

  /* 1) Sticky R1 error bit (WP_VIOLATION) observed when card has ALREADY reached
   *    TRAN + READY_FOR_DATA must clear card_busy_pending so the next read does
   *    not issue a redundant wait_busy + CMD13 barrier!
   */
  fill_pattern(tx, 512u, 0xA3u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 6u, tx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  g_hc.next_data_fault = FAULT_WP_VIOLATION;
  TEST_CHECK(os_block_write(blk, 6u, tx, 1u, OS_DEADLINE_MS(500)).code == OS_PERMISSION_DENIED);
  g_hc.cmd13_calls = 0u;
  memset(rx, 0, 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 6u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 0u);

  /* 2) CMD13 R1 CURRENT_STATE > PRG (e.g. 8=DIS or 15=corrupt pull-up) on a
   *    polled-CD slot must NOT be treated as a live selected card!
   */
  g_hc.card_state = 15u;
  g_hc.preserve_card_state_on_cmd13 = true;
  g_hc.cmd13_calls = 0u;
  memset(&post_info, 0xFF, sizeof(post_info));
  TEST_CHECK(os_block_get_info(blk, &post_info).code == OS_OK);
  TEST_CHECK(g_hc.cmd13_calls == 2u);
  TEST_CHECK(!g_sdmmc_slot.card_initialized);
  TEST_CHECK((post_info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) == 0u);
  TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_REMOVED) != 0u);
  g_hc.preserve_card_state_on_cmd13 = false;
  TEST_CHECK(os_block_read(blk, 6u, rx, 1u, OS_DEADLINE_MS(300)).code == OS_MEDIA_CHANGED);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* ---- 8F. [R2-01] & [R2-02] Trim Non-CMD12 Error Recovery, ERASE_RESET,
   *          has_card_detect_irq Guard, VFS Geo Scrub & wait_card_tran > PRG ---- */
  TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0",
                               CARD_SDHC_16G,
                               true  /* polled PD12 sees card_present=true */,
                               false,
                               true  /* has_card_detect = true */,
                               false /* has_write_protect = false */,
                               true  /* removable = true, has_card_detect_irq = false */,
                               true,
                               OS_SDMMC_BUS_WIDTH_4B,
                               OS_SDMMC_MEDIA_SD_ONLY,
                               OS_TRANSPORT_DMA,
                               50000000u,
                               1024u,
                               NULL).code == OS_OK);
  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_set_listener(blk,
                                   &sink.base,
                                   OS_BLOCK_EV_MEDIA_REMOVED |
                                   OS_BLOCK_EV_MEDIA_INSERTED |
                                   OS_BLOCK_EV_IO_ERROR).code == OS_OK);

  fill_pattern(tx, 2u * 512u, 0x67u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 16u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);

  /* [R2-02] 1) Spurious notify_card_detect on polled-CD (!has_card_detect_irq) ignored */
  {
    bool prev_isr = g_host_in_isr;
    g_host_in_isr = true;
    os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
    g_host_in_isr = prev_isr;
  }
  TEST_CHECK(sink.events == 0);
  TEST_CHECK(g_sdmmc_slot.card_initialized);

  /* [R2-01] 2) CMD32, CMD33, and CMD38 errors NEVER issue illegal CMD12,
   *            probe CMD13 liveness, keep ERASE_RESET as error on CMD33/CMD38,
   *            and notify OS_BLOCK_EV_IO_ERROR on OS_IO_ERROR!
   */
  g_hc.saw_cmd12 = false;
  g_hc.cmd13_calls = 0u;
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_wire_code = OS_IO_ERROR;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(!g_hc.saw_cmd12);
  TEST_CHECK(g_hc.cmd13_calls >= 2u); /* Pre-trim CMD13 + post-error liveness CMD13 */
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  InterlockedExchange(&sink.events, 0);
  g_hc.saw_cmd12 = false;
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_RESET;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_RESET);
  TEST_CHECK(!g_hc.saw_cmd12);
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  InterlockedExchange(&sink.events, 0);
  g_hc.saw_cmd12 = false;
  g_hc.fail_trim_cmd_index = 38u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_RESET;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_RESET);
  TEST_CHECK(!g_hc.saw_cmd12);
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  /* [R2-01] 3) Trim aborted/timed out after CMD32 leaves erase_seq_open=true:
   *   - Single-sector read (CMD17) returning ERASE_RESET succeeds cleanly!
   *   - Multi-sector read (CMD23 + CMD18) returning ERASE_RESET on CMD23 succeeds cleanly!
   */
  g_hc.saw_cmd12 = false;
  g_hc.saw_erase_reset_r1 = false;
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_wire_code = OS_TIMEOUT;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open);

  memset(rx, 0, 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 16u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.saw_erase_reset_r1 && !g_hc.erase_seq_open);
  TEST_CHECK(memcmp(tx, rx, 512u) == 0);

  g_hc.saw_erase_reset_r1 = false;
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open);

  memset(rx, 0, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 16u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_hc.saw_erase_reset_r1 && !g_hc.erase_seq_open);
  TEST_CHECK(memcmp(tx, rx, 2u * 512u) == 0);

  /* [R2-01] 3b) Back-to-back os_block_trim after aborted CMD32 (with NO
   *             intervening sector read/write) absorbs the sequence-clearing
   *             ERASE_SEQ_ERROR on CMD32 and succeeds on the first retry!
   *             Meanwhile a genuine ERASE_SEQ_ERROR when no sequence was open
   *             still fails with OS_IO_ERROR!
   */
  InterlockedExchange(&sink.events, 0);
  g_hc.saw_cmd12 = false;
  g_hc.saw_erase_seq_error_r1 = false;
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open);

  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_hc.saw_erase_seq_error_r1 && !g_hc.erase_seq_open);
  TEST_CHECK(!g_hc.saw_cmd12 && sink.events == 0);

  memset(rx, 0xFF, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 16u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(rx[0] == 0u && rx[511] == 0u && rx[512] == 0u && rx[1023] == 0u);

  InterlockedExchange(&sink.events, 0);
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_SEQ_ERROR;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_SEQ_ERROR);
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  /* [R3-01] 3c) Defer clearing erase_seq_pending until CMD32/CMD35 executes on
   *             the wire: Trim #1 aborts after CMD32, Trim #2 fails CMD32 on
   *             expired deadline / wire timeout / wire abort (card erase seq
   *             remains open), and Trim #3 STILL retries ERASE_SEQ_ERROR and
   *             returns OS_OK! Also verify CMD33 ERASE_RESET clears pending.
   */
  TEST_CHECK(os_block_write(blk, 16u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  InterlockedExchange(&sink.events, 0);
  g_hc.saw_cmd12 = false;
  g_hc.saw_erase_seq_error_r1 = false;

  /* Trim #1: CMD32 opens sequence, CMD33 aborts -> erase_seq_open stays true */
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open);

  /* Trim #2a: Expired deadline fails before CMD32 reaches card */
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(g_hc.erase_seq_open);

  /* Trim #2b: CMD32 fails on wire timeout (CTIMEOUT) before card processes it */
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_wire_code = OS_TIMEOUT;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open && !g_hc.saw_erase_seq_error_r1);

  /* Trim #2c: CMD32 fails on wire abort before card processes it */
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open && !g_hc.saw_erase_seq_error_r1);

  /* Trim #2d: CMD32 fails on wire CCRCFAIL (OS_IO_ERROR) */
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_wire_code = OS_IO_ERROR;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(!g_hc.saw_cmd12 && g_hc.erase_seq_open && !g_hc.saw_erase_seq_error_r1);
  InterlockedExchange(&sink.events, 0);

  /* Trim #3: Absorbs ERASE_SEQ_ERROR on CMD32, retries CMD32, and succeeds! */
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_hc.saw_erase_seq_error_r1 && !g_hc.erase_seq_open);
  TEST_CHECK(!g_hc.saw_cmd12 && sink.events == 0);

  memset(rx, 0xFF, 2u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_read(blk, 16u, rx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(rx[0] == 0u && rx[511] == 0u && rx[512] == 0u && rx[1023] == 0u);

  /* Trim #1b: CMD38 fails on wire (abort before card receives CMD38) ->
   * card_busy_pending + erase_seq_open both stay true -> Trim #2 fails CMD32 ->
   * Trim #3 drains TRAN, absorbs ERASE_SEQ_ERROR on CMD32, and succeeds!
   */
  TEST_CHECK(os_block_write(blk, 16u, tx, 2u, OS_DEADLINE_MS(500)).code == OS_OK);
  g_hc.saw_erase_seq_error_r1 = false;
  g_hc.fail_trim_cmd_index = 38u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(g_hc.erase_seq_open);

  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_wire_code = OS_TIMEOUT;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(g_hc.erase_seq_open && !g_hc.saw_erase_seq_error_r1);

  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_hc.saw_erase_seq_error_r1 && !g_hc.erase_seq_open);

  /* Failed single-sector read (CMD17 + CMD12 recovery) after aborted CMD32
   * clears erase_seq_pending so subsequent genuine ERASE_SEQ_ERROR fails!
   */
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  TEST_CHECK(os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500)).code == OS_CANCELLED);
  TEST_CHECK(g_hc.erase_seq_open);

  g_hc.saw_cmd12 = false;
  g_hc.next_data_fault = FAULT_IDMATE;
  TEST_CHECK(os_block_read(blk, 16u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
  TEST_CHECK(g_hc.saw_cmd12 && !g_hc.erase_seq_open);

  InterlockedExchange(&sink.events, 0);
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_SEQ_ERROR;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_SEQ_ERROR);
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  /* Converse: CMD33 R1 ERASE_RESET resets card sequence -> subsequent genuine
   * ERASE_SEQ_ERROR on CMD32 must NOT retry and must fail with OS_IO_ERROR!
   */
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_RESET;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_RESET);
  TEST_CHECK(!g_hc.erase_seq_open);

  InterlockedExchange(&sink.events, 0);
  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_SEQ_ERROR;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_SEQ_ERROR);
  TEST_CHECK((sink.events & OS_BLOCK_EV_IO_ERROR) != 0);

  /* [R2-02] 4) sdmmc_wait_card_tran treats state > PRG (e.g. 8=DIS) symmetrically
   *            with 1x liveness retry + sdmmc_mark_card_removed -> OS_MEDIA_CHANGED!
   */
  InterlockedExchange(&sink.events, 0);
  g_hc.card_state = 8u; /* DIS > PRG */
  g_hc.preserve_card_state_on_cmd13 = true;
  g_hc.cmd13_calls = 0u;
  res = os_block_sync(blk, OS_DEADLINE_MS(500));
  g_hc.preserve_card_state_on_cmd13 = false;
  TEST_CHECK(res.code == OS_MEDIA_CHANGED);
  TEST_CHECK(g_hc.cmd13_calls == 2u);
  TEST_CHECK(!g_sdmmc_slot.card_initialized);
  TEST_CHECK((sink.events & OS_BLOCK_EV_MEDIA_REMOVED) != 0);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* [R2-02] 5) VFS block_vfs_geometry leaves geo_model empty when !geo_available */
  {
    struct inode *vfs_node = host_fs_find_blockdriver("/dev/sd0");
    TEST_CHECK(vfs_node != NULL && vfs_node->u.i_bops != NULL);
    g_hc.card_present = false;
    memset(&g_sdmmc_geo, 0x7F, sizeof(g_sdmmc_geo));
    TEST_CHECK(vfs_node->u.i_bops->geometry(vfs_node, &g_sdmmc_geo) == OK);
    TEST_CHECK(!g_sdmmc_geo.geo_available);
    TEST_CHECK(g_sdmmc_geo.geo_model[0] == '\0');
  }

  /* [R3-01] 6) Poll-mode xfer_poll data-phase failure after CMD17 R1 clears
   *            erase_seq_pending even before/without relying solely on CMD12
   */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_POLL,
                            50000000u,
                            0u,
                            NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  g_hc.fail_trim_cmd_index = 33u;
  g_hc.fail_trim_wire_code = OS_CANCELLED;
  TEST_CHECK(os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500)).code == OS_CANCELLED);
  TEST_CHECK(g_hc.erase_seq_open);

  g_hc.saw_erase_reset_r1 = false;
  g_hc.next_data_fault = FAULT_DCRCFAIL;
  TEST_CHECK(os_block_read(blk, 16u, rx, 1u, OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
  TEST_CHECK(g_hc.saw_erase_reset_r1 && !g_hc.erase_seq_open);

  g_hc.fail_trim_cmd_index = 32u;
  g_hc.fail_trim_r1_bits = MOCK_R1_ERASE_SEQ_ERROR;
  res = os_block_trim(blk, 16u, 2u, OS_DEADLINE_MS(500));
  TEST_CHECK(res.code == OS_IO_ERROR && res.detail == MOCK_R1_ERASE_SEQ_ERROR);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  return 0;
}

static int test_sdmmc_query_presence_and_media_watch(void)
{
  os_block_media_state state;
  ev_counter_sink sink;
  os_result res;

  /* Boot SDMMC slot with hardware CD + CD IRQ, starting with NO card inserted.
   * Verify query_presence works cleanly BEFORE open() (unpowered bus, clk=0)!
   */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            false,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            2048u,
                            NULL).code == OS_OK);
  TEST_CHECK(!g_hc.bus_acquired);
  TEST_CHECK(g_clk_active_count == 0);

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  memset(&state, 0xFF, sizeof(state));
  res = os_block_watch_media(&k_alias_sdcard,
                             &sink.base,
                             OS_BLOCK_EV_MEDIA_INSERTED |
                             OS_BLOCK_EV_MEDIA_REMOVED,
                             &state);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(!state.present);
  TEST_CHECK(state.removable);
  TEST_CHECK(!state.vfs_mounted);
  TEST_CHECK(state.vfs_path != NULL && strcmp(state.vfs_path, "/dev/sd0") == 0);
  /* Bus MUST remain unpowered & clock parked! */
  TEST_CHECK(!g_hc.bus_acquired);
  TEST_CHECK(g_clk_active_count == 0);

  /* Card inserted while closed -> query_presence sees true without powering bus,
   * and CD IRQ notifies device-level media watcher!
   */
  g_hc.card_present = true;
  TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard, &sink.base).code == OS_OK);
  memset(&state, 0, sizeof(state));
  res = os_block_watch_media(&k_alias_sdcard,
                             &sink.base,
                             OS_BLOCK_EV_MEDIA_INSERTED |
                             OS_BLOCK_EV_MEDIA_REMOVED,
                             &state);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(state.present);
  TEST_CHECK(!g_hc.bus_acquired && g_clk_active_count == 0);

  os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, true);
  TEST_CHECK(sink.events == (LONG)OS_BLOCK_EV_MEDIA_INSERTED);

  InterlockedExchange(&sink.events, 0);
  g_hc.card_present = false;
  os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
  TEST_CHECK(sink.events == (LONG)OS_BLOCK_EV_MEDIA_REMOVED);

  TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard, &sink.base).code == OS_OK);

  InterlockedExchange(&sink.events, 0);
  os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, true);
  TEST_CHECK(sink.events == 0);

  return 0;
}

/* =========================================================================
 * 9) Wave 4D Regression Suite ([T-W4-SD-1]..[T-W4-SD-4])
 * ========================================================================= */

typedef struct w4_sd_hc
{
  os_sdmmc_hc_backend base;
  os_sdmmc_slot      *slot;
  HANDLE              async_done_th;
  HANDLE              sig_entered_ev;
  HANDLE              sig_release_ev;
  HANDLE              wake_entered_ev;
  HANDLE              wake_release_ev;
  HANDLE              exec_entered_ev;
  HANDLE              exec_wake_ev;
  bool                present;
  bool                hold_signals;
  bool                hold_wake;
  bool                hold_exec_cmd;
  bool                async_read_thread;
  uint32_t            in_cb;
  uint32_t            overlap_in_deinit;
  uint32_t            wake_calls;
  uint32_t            deinit_calls;
  uint32_t            xfer_done_sent;
  uint32_t            signals_after_deinit;
} w4_sd_hc;

static _Alignas(64) os_sdmmc_slot g_w4_slot;
static os_block_dev               g_w4_bdev_a;
static os_block_dev               g_w4_bdev_b;
static os_block_family_config_t   g_w4_fcfg_irq;
static os_device_desc             g_w4_dev_a;
static os_device_desc             g_w4_dev_b;
static w4_sd_hc                   g_w4_hc;

static DWORD WINAPI w4_async_xfer_done_worker(LPVOID arg)
{
  w4_sd_hc *hc = (w4_sd_hc *)arg;

  Sleep(1u);
  __atomic_fetch_add(&hc->xfer_done_sent, 1u, __ATOMIC_RELEASE);
  os_sdmmc_hc_notify_xfer_done(hc->slot, OS_RESULT_OK);
  return 0u;
}

static os_result w4_hc_acquire_bus_hw(os_sdmmc_hc_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void w4_hc_release_bus_hw(os_sdmmc_hc_backend *b)
{
  (void)b;
}

static os_result w4_hc_set_bus(os_sdmmc_hc_backend *b,
                               const os_sdmmc_bus_config *cfg,
                               uint32_t *out_actual_hz)
{
  (void)b;
  if (out_actual_hz != NULL && cfg != NULL)
    {
      *out_actual_hz = cfg->target_hz;
    }
  return OS_RESULT_OK;
}

static os_result w4_hc_power_up_clocks(os_sdmmc_hc_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static void w4_hc_power_off(os_sdmmc_hc_backend *b)
{
  (void)b;
}

static os_result w4_hc_get_slot_signals(os_sdmmc_hc_backend *b,
                                        bool *out_present,
                                        bool *out_wp)
{
  w4_sd_hc *hc = OS_CONTAINER_OF(b, w4_sd_hc, base);

  __atomic_fetch_add(&hc->in_cb, 1u, __ATOMIC_ACQ_REL);
  if (__atomic_load_n(&hc->hold_signals, __ATOMIC_ACQUIRE))
    {
      if (hc->sig_entered_ev != NULL)
        {
          SetEvent(hc->sig_entered_ev);
        }
      if (hc->sig_release_ev != NULL)
        {
          (void)WaitForSingleObject(hc->sig_release_ev, 2000u);
        }
      if (__atomic_load_n(&hc->deinit_calls, __ATOMIC_ACQUIRE) > 0u)
        {
          __atomic_fetch_add(&hc->signals_after_deinit, 1u, __ATOMIC_RELAXED);
        }
    }
  if (out_present != NULL)
    {
      *out_present = __atomic_load_n(&hc->present, __ATOMIC_ACQUIRE);
    }
  if (out_wp != NULL)
    {
      *out_wp = false;
    }
  __atomic_fetch_sub(&hc->in_cb, 1u, __ATOMIC_ACQ_REL);
  return OS_RESULT_OK;
}

static os_result w4_hc_exec_cmd(os_sdmmc_hc_backend *b,
                                os_sdmmc_cmd *cmd,
                                os_deadline deadline,
                                const volatile bool *abort_flag)
{
  w4_sd_hc *hc = OS_CONTAINER_OF(b, w4_sd_hc, base);
  (void)deadline;
  (void)abort_flag;

  if (__atomic_load_n(&hc->hold_exec_cmd, __ATOMIC_ACQUIRE))
    {
      __atomic_store_n(&hc->hold_exec_cmd, false, __ATOMIC_RELEASE);
      if (hc->exec_entered_ev != NULL)
        {
          SetEvent(hc->exec_entered_ev);
        }
      if (hc->exec_wake_ev != NULL)
        {
          if (WaitForSingleObject(hc->exec_wake_ev, 2000u) != WAIT_OBJECT_0)
            {
              return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
            }
        }
      return mock_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  switch (cmd->cmd_index)
    {
      case SDMMC_CMD_SEND_IF_EXT:
        cmd->resp[0] = UINT32_C(0x000001AA);
        break;
      case SDMMC_CMD_APP_CMD:
        cmd->resp[0] = SDMMC_R1_APP_CMD | (SDMMC_R1_STATE_TRAN << 9u);
        break;
      case SDMMC_ACMD_SD_SEND_OP_COND:
        cmd->resp[0] = SDMMC_OCR_BUSY | UINT32_C(0x40000000);
        break;
      case SDMMC_CMD_SEND_RELATIVE_ADDR:
        cmd->resp[0] = UINT32_C(0x00010000);
        break;
      case SDMMC_CMD_SEND_CSD:
        cmd->resp[0] = UINT32_C(1) << 30u; /* CSD v2.0 */
        cmd->resp[2] = UINT32_C(15) << 16u; /* (15 + 1) * 1024 = 16384 sectors */
        break;
      case SDMMC_CMD_SELECT_CARD:
      case SDMMC_CMD_SET_BLOCKLEN:
      case SDMMC_CMD_SEND_STATUS:
      case SDMMC_CMD_STOP_TRANSMISSION:
        cmd->resp[0] = (SDMMC_R1_STATE_TRAN << 9u) | SDMMC_R1_READY_FOR_DATA;
        break;
      default:
        cmd->resp[0] = 0u;
        break;
    }
  return OS_RESULT_OK;
}

static os_result w4_hc_wait_busy(os_sdmmc_hc_backend *b,
                                 os_deadline deadline,
                                 const volatile bool *abort_flag)
{
  (void)b;
  (void)deadline;
  (void)abort_flag;
  return OS_RESULT_OK;
}

static os_result w4_hc_xfer_irq(os_sdmmc_hc_backend *b,
                                os_sdmmc_cmd *cmd,
                                const uint8_t *tx_buf,
                                uint8_t *rx_buf,
                                uint32_t byte_len,
                                uint8_t block_size_log2,
                                uint32_t data_timeout_ms,
                                os_deadline deadline)
{
  w4_sd_hc *hc = OS_CONTAINER_OF(b, w4_sd_hc, base);
  (void)tx_buf;
  (void)block_size_log2;
  (void)data_timeout_ms;
  (void)deadline;

  cmd->resp[0] = (SDMMC_R1_STATE_TRAN << 9u) | SDMMC_R1_READY_FOR_DATA;
  if (rx_buf != NULL)
    {
      memset(rx_buf,
             cmd->cmd_index == SDMMC_CMD_READ_SINGLE_BLOCK ? 0x5Au : 0x00u,
             byte_len);
    }

  if (cmd->cmd_index == SDMMC_CMD_READ_SINGLE_BLOCK && hc->async_read_thread)
    {
      hc->async_done_th = CreateThread(NULL, 0u, w4_async_xfer_done_worker,
                                       hc, 0u, NULL);
      if (hc->async_done_th == NULL)
        {
          return mock_typed_res(OS_NO_MEMORY, OS_DOMAIN_STORAGE, 0u, 0u);
        }
      return OS_RESULT_OK;
    }

  os_sdmmc_hc_notify_xfer_done(hc->slot, OS_RESULT_OK);
  return OS_RESULT_OK;
}

static bool w4_hc_abort_halt(os_sdmmc_hc_backend *b)
{
  (void)b;
  return true;
}

static void w4_hc_wake_waiters(os_sdmmc_hc_backend *b)
{
  w4_sd_hc *hc = OS_CONTAINER_OF(b, w4_sd_hc, base);

  __atomic_fetch_add(&hc->in_cb, 1u, __ATOMIC_ACQ_REL);
  __atomic_fetch_add(&hc->wake_calls, 1u, __ATOMIC_RELAXED);
  if (hc->exec_wake_ev != NULL)
    {
      SetEvent(hc->exec_wake_ev);
    }
  if (__atomic_load_n(&hc->hold_wake, __ATOMIC_ACQUIRE))
    {
      if (hc->wake_entered_ev != NULL)
        {
          SetEvent(hc->wake_entered_ev);
        }
      if (hc->wake_release_ev != NULL)
        {
          (void)WaitForSingleObject(hc->wake_release_ev, 2000u);
        }
    }
  __atomic_fetch_sub(&hc->in_cb, 1u, __ATOMIC_ACQ_REL);
}

static void w4_hc_deinit_hw(os_sdmmc_hc_backend *b)
{
  w4_sd_hc *hc = OS_CONTAINER_OF(b, w4_sd_hc, base);

  if (__atomic_load_n(&hc->in_cb, __ATOMIC_ACQUIRE) != 0u)
    {
      __atomic_fetch_add(&hc->overlap_in_deinit, 1u, __ATOMIC_RELAXED);
    }
  __atomic_fetch_add(&hc->deinit_calls, 1u, __ATOMIC_ACQ_REL);
}

static const os_sdmmc_hc_backend_ops k_w4_hc_ops =
{
  .acquire_bus_hw   = w4_hc_acquire_bus_hw,
  .release_bus_hw   = w4_hc_release_bus_hw,
  .set_bus          = w4_hc_set_bus,
  .power_up_clocks  = w4_hc_power_up_clocks,
  .power_off        = w4_hc_power_off,
  .get_slot_signals = w4_hc_get_slot_signals,
  .exec_cmd         = w4_hc_exec_cmd,
  .wait_busy        = w4_hc_wait_busy,
  .xfer_irq         = w4_hc_xfer_irq,
  .abort_halt       = w4_hc_abort_halt,
  .wake_waiters     = w4_hc_wake_waiters,
  .deinit_hw        = w4_hc_deinit_hw
};

static void w4_init_standalone_descs(void)
{
  memset(&g_w4_fcfg_irq, 0, sizeof(g_w4_fcfg_irq));
  g_w4_fcfg_irq.vfs_path = "";
  g_w4_fcfg_irq.max_hz = 25000000u;
  g_w4_fcfg_irq.dma.tx_mode = OS_TRANSPORT_IRQ;
  g_w4_fcfg_irq.dma.rx_mode = OS_TRANSPORT_IRQ;

  memset(&g_w4_dev_a, 0, sizeof(g_w4_dev_a));
  g_w4_dev_a.name = "w4sd_a";
  g_w4_dev_a.family = OS_FAMILY_BLOCK;
  g_w4_dev_a.state = OS_DEVICE_STATE_READY;
  g_w4_dev_a.runtime = (uint8_t *)&g_w4_bdev_a;
  g_w4_dev_a.family_config = (uint8_t *)&g_w4_fcfg_irq;

  memset(&g_w4_dev_b, 0, sizeof(g_w4_dev_b));
  g_w4_dev_b.name = "w4sd_b";
  g_w4_dev_b.family = OS_FAMILY_BLOCK;
  g_w4_dev_b.state = OS_DEVICE_STATE_READY;
  g_w4_dev_b.runtime = (uint8_t *)&g_w4_bdev_b;
  g_w4_dev_b.family_config = (uint8_t *)&g_w4_fcfg_irq;
}

typedef struct w4_reg_hook_state
{
  ev_counter_sink *watcher;
  HANDLE           reset_th;
  os_block         live_blk;
  uint32_t         mode; /* 0 = hit IRQs + succeed; 1 = hit CD + fail; 2 = reset */
  bool             saw_linked;
  bool             read_ok;
  bool             cd_hit;
  bool             cd_delivered_immediate;
} w4_reg_hook_state;

typedef os_result (*test_sdmmc_block_reg_fn)(
  const os_device_desc *dev, os_block_backend *hw, os_sdmmc_slot *slot);

static test_sdmmc_block_reg_fn g_test_sdmmc_block_reg_hook;

static void test_sdmmc_set_block_reg_hook(test_sdmmc_block_reg_fn fn)
{
  __atomic_store_n(&g_test_sdmmc_block_reg_hook, fn, __ATOMIC_RELEASE);
}

os_result test_sdmmc_intercept_block_register(const os_device_desc *dev,
                                              os_block_backend *hw)
{
  test_sdmmc_block_reg_fn hook =
    __atomic_load_n(&g_test_sdmmc_block_reg_hook, __ATOMIC_ACQUIRE);

  if (hook != NULL && hw != NULL)
    {
      os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
      return hook(dev, hw, slot);
    }

  return os_block_register_device(dev, hw);
}

static w4_reg_hook_state g_w4_reg_state;

static DWORD WINAPI w4_concurrent_reset_proc(LPVOID arg)
{
  HANDLE started = (HANDLE)arg;
  SetEvent(started);
  os_sdmmc_reset_all();
  return 0u;
}

static os_result w4_block_reg_hook(const os_device_desc *dev,
                                   os_block_backend *hw,
                                   os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  uint32_t st = __atomic_load_n(&priv->state, __ATOMIC_ACQUIRE);

  g_w4_reg_state.saw_linked = (priv->reg_node.slot != 0u &&
                               st == (uint32_t)SDMMC_SLOT_PARKED);

  if (g_w4_reg_state.mode == 1u)
    {
      uint32_t before = __atomic_load_n(&g_w4_hc.wake_calls, __ATOMIC_ACQUIRE);
      bool prev_isr = g_host_in_isr;

      g_host_in_isr = true;
      os_sdmmc_hc_notify_card_detect(slot, false);
      g_host_in_isr = prev_isr;
      g_w4_reg_state.cd_hit =
        (__atomic_load_n(&g_w4_hc.wake_calls, __ATOMIC_ACQUIRE) == before + 1u);
      return mock_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  {
    os_result reg_res = os_block_register_device(dev, hw);

    if (reg_res.code != OS_OK)
      {
        return reg_res;
      }

    if (g_w4_reg_state.mode == 0u)
      {
        os_block blk = { 0u };
        uint8_t *rx = g_axi_cpu_cache + 4096u;
        uint32_t gen_before;
        uint32_t wake_before;
        bool prev_isr;

        memset(rx, 0, OS_SDMMC_SECTOR_BYTES);
        g_w4_hc.async_read_thread = true;
        if (os_block_open(&k_alias_sdcard, &blk).code == OS_OK)
          {
            os_result rres = os_block_read(blk, 0u, rx, 1u,
                                           OS_DEADLINE_MS(1000));
            if (g_w4_hc.async_done_th != NULL)
              {
                (void)WaitForSingleObject(g_w4_hc.async_done_th, 1000u);
                CloseHandle(g_w4_hc.async_done_th);
                g_w4_hc.async_done_th = NULL;
              }
            g_w4_reg_state.read_ok =
              (rres.code == OS_OK &&
               __atomic_load_n(&g_w4_hc.xfer_done_sent, __ATOMIC_ACQUIRE) == 1u &&
               rx[0] == 0x5Au && rx[511] == 0x5Au);
            (void)os_block_close(blk, OS_DEADLINE_MS(500));
          }
        g_w4_hc.async_read_thread = false;

        if (g_w4_reg_state.watcher != NULL)
          {
            (void)os_block_watch_media(&k_alias_sdcard,
                                       &g_w4_reg_state.watcher->base,
                                       OS_BLOCK_EV_MEDIA_REMOVED |
                                       OS_BLOCK_EV_MEDIA_INSERTED,
                                       NULL);
          }

        gen_before = slot->info.media_generation;
        wake_before = __atomic_load_n(&g_w4_hc.wake_calls, __ATOMIC_ACQUIRE);
        prev_isr = g_host_in_isr;
        g_host_in_isr = true;
        os_sdmmc_hc_notify_card_detect(slot, false);
        os_sdmmc_hc_notify_card_detect(slot, true);
        g_host_in_isr = prev_isr;
        g_w4_reg_state.cd_hit =
          (__atomic_load_n(&g_w4_hc.wake_calls, __ATOMIC_ACQUIRE) ==
             wake_before + 2u &&
           slot->info.media_generation != gen_before);
        g_w4_reg_state.cd_delivered_immediate =
          (slot->block_port == NULL &&
           g_w4_reg_state.watcher != NULL &&
           g_w4_reg_state.watcher->events ==
             (LONG)(OS_BLOCK_EV_MEDIA_REMOVED | OS_BLOCK_EV_MEDIA_INSERTED) &&
           g_w4_reg_state.watcher->calls == 2);
        /* Open a fresh session after the window CD events while
         * slot->block_port is still NULL; slot_init finishing must NOT replay
         * any stale pending CD event that would poison this session.
         */
        (void)os_block_open(&k_alias_sdcard, &g_w4_reg_state.live_blk);
      }
    else if (g_w4_reg_state.mode == 2u)
      {
        HANDLE started = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (started != NULL)
          {
            g_w4_reg_state.reset_th = CreateThread(NULL, 0u,
                                                   w4_concurrent_reset_proc,
                                                   started, 0u, NULL);
            if (g_w4_reg_state.reset_th != NULL)
              {
                (void)WaitForSingleObject(started, 2000u);
                Sleep(20u);
              }
            CloseHandle(started);
          }
      }

    return reg_res;
  }
}

/* [T-W4-SD-1] Slot is linked BEFORE os_block_backend_register():
 * - IRQ (notify_xfer_done & notify_card_detect) inside register window hits slot;
 * - CD event resolves port via block_hw.owner immediately (zero deferred replay,
 *   no stale-session poisoning or event inversion after slot->block_port is set);
 * - Registration failure unlinks cleanly without calling deinit_hw;
 * - Concurrent reset inside register window returns OS_UNAVAILABLE without double-free.
 */
static int test_w4_slot_init_reg_window_and_rollback(void)
{
  const os_device_desc *dev;
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * OS_SDMMC_SECTOR_BYTES,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  ev_counter_sink sink;
  uint32_t wakes_after_fail;
  os_result res;

  /* Boot IRQ environment so k_alias_sdcard & memory topology are active. */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_1B,
                            OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_IRQ,
                            25000000u, 0u, NULL).code == OS_OK);
  dev = os_platform_find_by_name("sd0");
  TEST_CHECK(dev != NULL);

  /* 9.1A: Success path — async xfer_done & CD ISR inside register window */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&g_w4_slot, 0, sizeof(g_w4_slot));
  memset(&g_w4_hc, 0, sizeof(g_w4_hc));
  g_w4_hc.base.ops = &k_w4_hc_ops;
  g_w4_hc.slot = &g_w4_slot;
  g_w4_hc.present = true;

  memset(&sink, 0, sizeof(sink));
  sink.base.on_event = on_sdmmc_ev;
  memset(&g_w4_reg_state, 0, sizeof(g_w4_reg_state));
  g_w4_reg_state.mode = 0u;
  g_w4_reg_state.watcher = &sink;

  test_sdmmc_set_block_reg_hook(w4_block_reg_hook);
  res = os_sdmmc_slot_init(&g_w4_slot, dev, &g_w4_hc.base, &caps);
  test_sdmmc_set_block_reg_hook(NULL);

  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(g_w4_reg_state.saw_linked);
  TEST_CHECK(g_w4_reg_state.read_ok);
  TEST_CHECK(g_w4_reg_state.cd_hit);
  TEST_CHECK(g_w4_reg_state.cd_delivered_immediate);
  TEST_CHECK(sink.events ==
             (LONG)(OS_BLOCK_EV_MEDIA_REMOVED | OS_BLOCK_EV_MEDIA_INSERTED));
  TEST_CHECK(sink.calls == 2);
  {
    uint8_t *rx_after = g_axi_cpu_cache + 4096u;
    memset(rx_after, 0, OS_SDMMC_SECTOR_BYTES);
    TEST_CHECK(g_w4_reg_state.live_blk.v != 0u);
    TEST_CHECK(os_block_read(g_w4_reg_state.live_blk, 0u, rx_after, 1u,
                             OS_DEADLINE_MS(1000)).code == OS_OK);
    TEST_CHECK(rx_after[0] == 0x5Au && rx_after[511] == 0x5Au);
    TEST_CHECK(os_block_close(g_w4_reg_state.live_blk,
                              OS_DEADLINE_MS(500)).code == OS_OK);
  }
  TEST_CHECK(os_block_unwatch_media(&k_alias_sdcard, &sink.base).code == OS_OK);

  /* 9.1B: Failure rollback — hook hits CD then returns NULL */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  g_w4_hc.deinit_calls = 0u;
  g_w4_hc.wake_calls = 0u;
  memset(&g_w4_reg_state, 0, sizeof(g_w4_reg_state));
  g_w4_reg_state.mode = 1u;

  test_sdmmc_set_block_reg_hook(w4_block_reg_hook);
  res = os_sdmmc_slot_init(&g_w4_slot, dev, &g_w4_hc.base, &caps);
  test_sdmmc_set_block_reg_hook(NULL);

  TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
  TEST_CHECK(g_w4_reg_state.saw_linked);
  TEST_CHECK(g_w4_reg_state.cd_hit);
  TEST_CHECK(g_w4_hc.deinit_calls == 0u);
  TEST_CHECK(g_w4_slot.block_port == NULL && g_w4_slot.hc == NULL);
  TEST_CHECK(sdmmc_slot_priv(&g_w4_slot)->reg_node.slot == 0u);
  TEST_CHECK(__atomic_load_n(&sdmmc_slot_priv(&g_w4_slot)->state,
                             __ATOMIC_ACQUIRE) ==
             (uint32_t)SDMMC_SLOT_RESETTING);

  wakes_after_fail = g_w4_hc.wake_calls;
  os_sdmmc_hc_notify_card_detect(&g_w4_slot, true);
  os_sdmmc_hc_notify_xfer_done(&g_w4_slot, OS_RESULT_OK);
  TEST_CHECK(g_w4_hc.wake_calls == wakes_after_fail);
  os_sdmmc_reset_all();
  TEST_CHECK(g_w4_hc.deinit_calls == 0u);

  /* Real os_block_backend_register failure (max_hz == 0) also rolls back */
  {
    os_block_family_config_t bad_fcfg;
    os_device_desc bad_dev;

    w4_init_standalone_descs();
    bad_fcfg = g_w4_fcfg_irq;
    bad_fcfg.max_hz = 0u;
    bad_dev = g_w4_dev_a;
    bad_dev.family_config = (uint8_t *)&bad_fcfg;
    TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &bad_dev, &g_w4_hc.base,
                                  &caps).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(sdmmc_slot_priv(&g_w4_slot)->reg_node.slot == 0u);
    TEST_CHECK(g_w4_hc.deinit_calls == 0u);
  }

  /* 9.1C: Concurrent os_sdmmc_reset_all() inside register window */
  g_w4_hc.deinit_calls = 0u;
  memset(&g_w4_reg_state, 0, sizeof(g_w4_reg_state));
  g_w4_reg_state.mode = 2u;

  test_sdmmc_set_block_reg_hook(w4_block_reg_hook);
  res = os_sdmmc_slot_init(&g_w4_slot, dev, &g_w4_hc.base, &caps);
  test_sdmmc_set_block_reg_hook(NULL);
  if (g_w4_reg_state.reset_th != NULL)
    {
      TEST_CHECK(WaitForSingleObject(g_w4_reg_state.reset_th, 5000u) ==
                 WAIT_OBJECT_0);
      CloseHandle(g_w4_reg_state.reset_th);
      g_w4_reg_state.reset_th = NULL;
    }

  TEST_CHECK(res.code == OS_UNAVAILABLE);
  TEST_CHECK(g_w4_hc.deinit_calls == 1u);
  os_block_family_reset();
  TEST_CHECK(g_w4_hc.deinit_calls == 1u);
  host_fs_reset_blockdrivers();
  return 0;
}

typedef struct w4_query_worker_ctx
{
  os_sdmmc_slot             *slot;
  const os_block_backend_ops *ops;
  os_result                  res;
  bool                       present;
  bool                       stop;
  uint32_t                   iters;
} w4_query_worker_ctx;

static DWORD WINAPI w4_query_once_worker(LPVOID arg)
{
  w4_query_worker_ctx *ctx = (w4_query_worker_ctx *)arg;

  ctx->res = ctx->ops->query_presence(&ctx->slot->block_hw, &ctx->present);
  return 0u;
}

static DWORD WINAPI w4_reset_all_worker(LPVOID arg)
{
  (void)arg;
  os_sdmmc_reset_all();
  return 0u;
}

static DWORD WINAPI w4_isr_spam_worker(LPVOID arg)
{
  w4_query_worker_ctx *ctx = (w4_query_worker_ctx *)arg;
  uint32_t n = 0u;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_sdmmc_hc_notify_xfer_done(ctx->slot, OS_RESULT_OK);
      if ((n & 3u) == 0u)
        {
          os_sdmmc_hc_notify_card_detect(ctx->slot, (n & 4u) != 0u);
        }
      n++;
      __atomic_store_n(&ctx->iters, n, __ATOMIC_RELEASE);
    }
  return 0u;
}

static DWORD WINAPI w4_query_spam_worker(LPVOID arg)
{
  w4_query_worker_ctx *ctx = (w4_query_worker_ctx *)arg;
  uint32_t n = 0u;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      bool present = false;
      os_result r = ctx->ops->query_presence(&ctx->slot->block_hw, &present);

      if (r.code != OS_OK && r.code != OS_UNAVAILABLE)
        {
          ctx->res = r;
          return 1u;
        }
      n++;
      __atomic_store_n(&ctx->iters, n, __ATOMIC_RELEASE);
    }
  ctx->res = OS_RESULT_OK;
  return 0u;
}

/* [T-W4-SD-2] Concurrent notify_* & query_presence vs re-init/reset (no memset
 * of sync_storage; query_presence pins notify_ref before get_slot_signals).
 */
static int test_w4_concurrent_notify_query_vs_reinit_reset(void)
{
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * OS_SDMMC_SECTOR_BYTES,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  const os_block_backend_ops *saved_ops;
  HANDLE sig_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  HANDLE sig_release = CreateEventW(NULL, TRUE, FALSE, NULL);
  uint32_t iter;
  int rc = 0;

  TEST_CHECK(sig_entered != NULL && sig_release != NULL);
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  w4_init_standalone_descs();
  memset(&g_w4_slot, 0, sizeof(g_w4_slot));
  memset(&g_w4_bdev_a, 0, sizeof(g_w4_bdev_a));
  memset(&g_w4_bdev_b, 0, sizeof(g_w4_bdev_b));
  memset(&g_w4_hc, 0, sizeof(g_w4_hc));
  g_w4_hc.base.ops = &k_w4_hc_ops;
  g_w4_hc.slot = &g_w4_slot;
  g_w4_hc.present = true;
  g_w4_hc.sig_entered_ev = sig_entered;
  g_w4_hc.sig_release_ev = sig_release;

  /* Part A: Deterministic query_presence blocks reset until leave */
  if (os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                         &caps).code != OS_OK)
    {
      rc = 1;
      goto done;
    }
  saved_ops = g_w4_slot.block_hw.ops;
  {
    w4_query_worker_ctx qctx;
    HANDLE qth;
    HANDLE rth;
    bool after_present = true;

    memset(&qctx, 0, sizeof(qctx));
    qctx.slot = &g_w4_slot;
    qctx.ops = saved_ops;
    __atomic_store_n(&g_w4_hc.hold_signals, true, __ATOMIC_RELEASE);

    qth = CreateThread(NULL, 0u, w4_query_once_worker, &qctx, 0u, NULL);
    if (qth == NULL ||
        WaitForSingleObject(sig_entered, 1000u) != WAIT_OBJECT_0)
      {
        SetEvent(sig_release);
        if (qth != NULL)
          {
            WaitForSingleObject(qth, 1000u);
            CloseHandle(qth);
          }
        rc = 1;
        goto done;
      }

    rth = CreateThread(NULL, 0u, w4_reset_all_worker, NULL, 0u, NULL);
    Sleep(10u);
    if (rth == NULL ||
        WaitForSingleObject(rth, 0u) != WAIT_TIMEOUT ||
        __atomic_load_n(&g_w4_hc.deinit_calls, __ATOMIC_ACQUIRE) != 0u)
      {
        rc = 1;
      }

    SetEvent(sig_release);
    WaitForSingleObject(qth, 2000u);
    CloseHandle(qth);
    if (rth != NULL)
      {
        WaitForSingleObject(rth, 2000u);
        CloseHandle(rth);
      }

    if (qctx.res.code != OS_OK || !qctx.present ||
        __atomic_load_n(&g_w4_hc.deinit_calls, __ATOMIC_ACQUIRE) != 1u ||
        __atomic_load_n(&g_w4_hc.signals_after_deinit, __ATOMIC_ACQUIRE) != 0u ||
        saved_ops->query_presence(&g_w4_slot.block_hw, &after_present).code !=
          OS_UNAVAILABLE ||
        after_present)
      {
        rc = 1;
        goto done;
      }
  }

  /* Part B: Tight concurrent spam vs reset + direct re-init (no slot memset) */
  __atomic_store_n(&g_w4_hc.hold_signals, false, __ATOMIC_RELEASE);
  g_w4_hc.overlap_in_deinit = 0u;
  os_block_family_reset();
  if (os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                         &caps).code != OS_OK)
    {
      rc = 1;
      goto done;
    }

  {
    w4_query_worker_ctx isr_ctx;
    w4_query_worker_ctx q_ctx;
    HANDLE isr_th;
    HANDLE q_th;

    memset(&isr_ctx, 0, sizeof(isr_ctx));
    memset(&q_ctx, 0, sizeof(q_ctx));
    isr_ctx.slot = &g_w4_slot;
    q_ctx.slot = &g_w4_slot;
    q_ctx.ops = saved_ops;

    isr_th = CreateThread(NULL, 0u, w4_isr_spam_worker, &isr_ctx, 0u, NULL);
    q_th = CreateThread(NULL, 0u, w4_query_spam_worker, &q_ctx, 0u, NULL);
    if (isr_th == NULL || q_th == NULL)
      {
        __atomic_store_n(&isr_ctx.stop, true, __ATOMIC_RELEASE);
        __atomic_store_n(&q_ctx.stop, true, __ATOMIC_RELEASE);
        if (isr_th != NULL)
          {
            WaitForSingleObject(isr_th, 1000u);
            CloseHandle(isr_th);
          }
        if (q_th != NULL)
          {
            WaitForSingleObject(q_th, 1000u);
            CloseHandle(q_th);
          }
        rc = 1;
        goto done;
      }

    for (iter = 0u; iter < 1000u; iter++)
      {
        if (__atomic_load_n(&isr_ctx.iters, __ATOMIC_ACQUIRE) > 0u &&
            __atomic_load_n(&q_ctx.iters, __ATOMIC_ACQUIRE) > 0u)
          {
            break;
          }
        Sleep(1u);
      }

    for (iter = 0u; iter < 30u; iter++)
      {
        /* Active slot direct re-init MUST fail with OS_BUSY (no forced teardown) */
        if (os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_b, &g_w4_hc.base,
                               &caps).code != OS_BUSY)
          {
            rc = 1;
            break;
          }
        /* Post-reset re-init onto dev_b & dev_a (no memset of slot!) */
        os_block_family_reset();
        if (os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_b, &g_w4_hc.base,
                               &caps).code != OS_OK)
          {
            rc = 1;
            break;
          }
        os_block_family_reset();
        if (os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                               &caps).code != OS_OK)
          {
            rc = 1;
            break;
          }
      }

    __atomic_store_n(&isr_ctx.stop, true, __ATOMIC_RELEASE);
    __atomic_store_n(&q_ctx.stop, true, __ATOMIC_RELEASE);
    WaitForSingleObject(isr_th, 2000u);
    WaitForSingleObject(q_th, 2000u);
    CloseHandle(isr_th);
    CloseHandle(q_th);

    if (q_ctx.res.code != OS_OK ||
        __atomic_load_n(&g_w4_hc.overlap_in_deinit, __ATOMIC_ACQUIRE) != 0u ||
        isr_ctx.iters == 0u || q_ctx.iters == 0u)
      {
        rc = 1;
      }
  }

done:
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  CloseHandle(sig_entered);
  CloseHandle(sig_release);
  TEST_CHECK(rc == 0);
  return 0;
}

static bool g_w4_inject_cd_in_signals;

static os_result w4_wrap_get_slot_signals(os_sdmmc_hc_backend *b,
                                          bool *out_present,
                                          bool *out_wp)
{
  os_result res = mock_hc_get_slot_signals(b, out_present, out_wp);

  if (res.code == OS_OK && g_w4_inject_cd_in_signals)
    {
      bool prev_isr = g_host_in_isr;

      g_w4_inject_cd_in_signals = false;
      /* Return present=true so sdmmc_begin_media_op hits snapshot failure. */
      if (out_present != NULL)
        {
          *out_present = true;
        }
      g_host_in_isr = true;
      os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
      g_host_in_isr = prev_isr;
    }
  return res;
}

/* [T-W4-SD-3] 1.8V honest OS_UNSUPPORTED, snapshot failure abort cleanup
 * ([W4-SD-P3-3]), probe_media abort preservation ([W4-SD-P3-2]), and unified
 * DMA Tier-1 / Tier-2A / Tier-2B sector read/write regression.
 */
static int test_w4_1v8_reject_snapshot_abort_and_dma_tiers(void)
{
  os_sdmmc_hc_backend_ops snap_ops = k_hc_ops_full;
  os_sdmmc_slot_caps bad_caps;
  const os_device_desc *dev;
  os_block blk = { 0u };
  uint8_t *axi_tx = g_axi_cpu_cache + 256u;
  uint8_t *axi_rx = g_axi_cpu_cache + 4096u;
  uint8_t *dtcm_tx = g_dtcm_arena + CANARY_BYTES;
  uint8_t *dtcm_rx = g_dtcm_arena + 4096u + CANARY_BYTES;
  uint32_t op_idx;
  uint32_t h1;
  uint32_t h2a;
  uint32_t h2b;
  os_result res;

  /* 9.3A: Rule 5 — caps.supports_1v8_signaling == true -> OS_UNSUPPORTED */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_DMA,
                            50000000u, 1024u, NULL).code == OS_OK);
  dev = os_platform_find_by_name("sd0");
  TEST_CHECK(dev != NULL);
  bad_caps = g_hc.caps;
  bad_caps.supports_1v8_signaling = true;
  TEST_CHECK(os_sdmmc_slot_init(&g_sdmmc_slot, dev, &g_hc.base,
                                &bad_caps).code == OS_UNSUPPORTED);
  /* Existing slot remained live after rejected init */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* 9.3B: [W4-SD-P3-3] snapshot failure clears abort flags on read/write/trim */
  snap_ops.get_slot_signals = w4_wrap_get_slot_signals;
  for (op_idx = 0u; op_idx < 3u; op_idx++)
    {
      sdmmc_sync_priv *priv;

      TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_4B,
                                OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_DMA,
                                50000000u, 1024u, &snap_ops).code == OS_OK);
      TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
      g_w4_inject_cd_in_signals = true;
      if (op_idx == 0u)
        {
          res = g_sdmmc_slot.block_hw.ops->read(&g_sdmmc_slot.block_hw, 0u,
                                                axi_rx, 1u,
                                                OS_DEADLINE_MS(500));
        }
      else if (op_idx == 1u)
        {
          res = g_sdmmc_slot.block_hw.ops->write(&g_sdmmc_slot.block_hw, 0u,
                                                 axi_tx, 1u,
                                                 OS_DEADLINE_MS(500));
        }
      else
        {
          res = g_sdmmc_slot.block_hw.ops->trim(&g_sdmmc_slot.block_hw, 0u, 1u,
                                                OS_DEADLINE_MS(500));
        }
      priv = sdmmc_slot_priv(&g_sdmmc_slot);
      TEST_CHECK(res.code == OS_MEDIA_CHANGED);
      TEST_CHECK(!__atomic_load_n(&g_sdmmc_slot.abort_requested,
                                  __ATOMIC_ACQUIRE));
      TEST_CHECK(__atomic_load_n(&priv->abort_kind, __ATOMIC_ACQUIRE) ==
                 (uint8_t)SDMMC_ABORT_NONE);
      TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
    }

  /* 9.3C: [W4-SD-P3-2] probe_media does not prematurely clear abort_requested */
  {
    bool present = false;
    bool ro = false;
    uint32_t gen = 0u;

    TEST_CHECK(boot_sdmmc_env_ex("/dev/sd0", CARD_SDHC_16G, true, false,
                                 true, false, true, true,
                                 OS_SDMMC_BUS_WIDTH_4B, OS_SDMMC_MEDIA_SD_ONLY,
                                 OS_TRANSPORT_DMA, 50000000u, 1024u,
                                 NULL).code == OS_OK);
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
    g_sdmmc_slot.block_hw.ops->abort(&g_sdmmc_slot.block_hw);
    res = g_sdmmc_slot.block_hw.ops->probe_media(&g_sdmmc_slot.block_hw, true,
                                                 OS_DEADLINE_MS(200),
                                                 &present, &ro, &gen);
    TEST_CHECK(res.code == OS_CANCELLED);
    TEST_CHECK(__atomic_load_n(&g_sdmmc_slot.abort_requested,
                               __ATOMIC_ACQUIRE));
    g_sdmmc_slot.block_hw.ops->clear_abort(&g_sdmmc_slot.block_hw);
    TEST_CHECK(!__atomic_load_n(&g_sdmmc_slot.abort_requested,
                                __ATOMIC_ACQUIRE));
    TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  /* 9.3D: Unified DMA Tier-1, Tier-2A, and Tier-2B sector round-trip */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_DMA,
                            50000000u, 1024u, NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);

  /* Tier-1: aligned AXI zero-copy */
  h1 = g_hc.tier1_zerocopy_hits;
  fill_pattern(axi_tx, 3u * 512u, 0x21u);
  memset(axi_rx, 0, 3u * 512u);
  sync_axi_arena_clean();
  TEST_CHECK(os_block_write(blk, 2u, axi_tx, 3u, OS_DEADLINE_MS(500)).code ==
             OS_OK);
  TEST_CHECK(os_block_read(blk, 2u, axi_rx, 3u, OS_DEADLINE_MS(500)).code ==
             OS_OK);
  TEST_CHECK(memcmp(axi_tx, axi_rx, 3u * 512u) == 0);
  TEST_CHECK(g_hc.tier1_zerocopy_hits >= h1 + 2u);

  /* Tier-2A: DTCM > 2-sector dedicated bounce_buf (multi-step batch + canary) */
  h2a = g_hc.tier2a_dedic_hits;
  memset(g_dtcm_arena, CANARY_VAL, sizeof(g_dtcm_arena));
  fill_pattern(dtcm_tx, 3u * 512u, 0x5Du);
  memset(dtcm_rx, 0, 3u * 512u);
  TEST_CHECK(os_block_write(blk, 10u, dtcm_tx, 3u, OS_DEADLINE_MS(500)).code ==
             OS_OK);
  TEST_CHECK(os_block_read(blk, 10u, dtcm_rx, 3u, OS_DEADLINE_MS(500)).code ==
             OS_OK);
  TEST_CHECK(memcmp(dtcm_tx, dtcm_rx, 3u * 512u) == 0);
  TEST_CHECK(g_hc.tier2a_dedic_hits >= h2a + 4u);
  for (op_idx = 0u; op_idx < CANARY_BYTES; op_idx++)
    {
      TEST_CHECK(dtcm_rx[-(int)CANARY_BYTES + (int)op_idx] == CANARY_VAL);
      TEST_CHECK(dtcm_rx[3u * 512u + op_idx] == CANARY_VAL);
    }
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Tier-2B: DTCM via chip-shared bounce pool (bounce_bytes == 0) */
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_DMA,
                            50000000u, 0u, NULL).code == OS_OK);
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  h2b = g_hc.tier2b_shared_hits;
  memset(g_dtcm_arena, CANARY_VAL, sizeof(g_dtcm_arena));
  fill_pattern(dtcm_tx, 2u * 512u, 0x8Eu);
  memset(dtcm_rx, 0, 2u * 512u);
  TEST_CHECK(os_block_write(blk, 20u, dtcm_tx, 2u, OS_DEADLINE_MS(500)).code ==
             OS_OK);
  TEST_CHECK(os_block_read(blk, 20u, dtcm_rx, 2u, OS_DEADLINE_MS(500)).code ==
             OS_OK);
  TEST_CHECK(memcmp(dtcm_tx, dtcm_rx, 2u * 512u) == 0);
  TEST_CHECK(g_hc.tier2b_shared_hits >= h2b + 2u);
  for (op_idx = 0u; op_idx < CANARY_BYTES; op_idx++)
    {
      TEST_CHECK(dtcm_rx[-(int)CANARY_BYTES + (int)op_idx] == CANARY_VAL);
      TEST_CHECK(dtcm_rx[2u * 512u + op_idx] == CANARY_VAL);
    }
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

typedef struct w4_fault_worker_ctx
{
  const os_device_desc     *dev;
  const os_sdmmc_slot_caps *caps;
  os_block                  blk;
  uint32_t                  op_kind; /* 0=init_oom 1=reset_oom 2=reset_can 3=read_can */
  bool                      started;
  uint32_t                  worker_hits;
  os_result                 res;
} w4_fault_worker_ctx;

static DWORD WINAPI w4_cd_hold_worker(LPVOID arg)
{
  os_sdmmc_hc_notify_card_detect((os_sdmmc_slot *)arg, false);
  return 0u;
}

static DWORD WINAPI w4_fault_inject_worker(LPVOID arg)
{
  w4_fault_worker_ctx *ctx = (w4_fault_worker_ctx *)arg;

  host_fault_inject_reset();
  if (ctx->op_kind == 0u)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
      ctx->res = os_sdmmc_slot_init(&g_w4_slot, ctx->dev, &g_w4_hc.base,
                                    ctx->caps);
      ctx->worker_hits = host_fault_inject_sem_init_hits();
    }
  else if (ctx->op_kind == 1u)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 3u);
      __atomic_store_n(&ctx->started, true, __ATOMIC_RELEASE);
      os_sdmmc_reset_all();
      ctx->res = OS_RESULT_OK;
      ctx->worker_hits = host_fault_inject_sem_init_hits();
    }
  else if (ctx->op_kind == 2u)
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
      __atomic_store_n(&ctx->started, true, __ATOMIC_RELEASE);
      os_sdmmc_reset_all();
      ctx->res = OS_RESULT_OK;
      ctx->worker_hits = host_fault_inject_sem_wait_hits();
    }
  else
    {
      host_fault_inject_sem_wait_err(-ECANCELED, 1u);
      ctx->res = os_block_read(ctx->blk, 0u, g_axi_cpu_cache + 4096u, 1u,
                               OS_DEADLINE_MS(2000));
      ctx->worker_hits = host_fault_inject_sem_wait_hits();
    }
  host_fault_inject_reset();
  return 0u;
}

/* [T-W4-SD-4] Worker-thread TLS -ENOMEM / -ECANCELED fault injection asserting
 * worker_hits > 0 across slot_init, drain-on-reset, and async DMA wait paths.
 */
static int test_w4_tls_fault_injection_oom_and_canceled(void)
{
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * OS_SDMMC_SECTOR_BYTES,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  HANDLE wake_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  HANDLE wake_release = CreateEventW(NULL, TRUE, FALSE, NULL);
  w4_fault_worker_ctx fctx;
  HANDLE th;
  uint32_t kind;

  TEST_CHECK(wake_entered != NULL && wake_release != NULL);
  w4_init_standalone_descs();

  /* Worker 1: -ENOMEM inside os_sdmmc_slot_init nxsem_init */
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&g_w4_slot, 0, sizeof(g_w4_slot));
  memset(&g_w4_bdev_a, 0, sizeof(g_w4_bdev_a));
  memset(&g_w4_hc, 0, sizeof(g_w4_hc));
  g_w4_hc.base.ops = &k_w4_hc_ops;
  g_w4_hc.slot = &g_w4_slot;
  g_w4_hc.present = true;
  g_w4_hc.wake_entered_ev = wake_entered;
  g_w4_hc.wake_release_ev = wake_release;

  memset(&fctx, 0, sizeof(fctx));
  fctx.dev = &g_w4_dev_a;
  fctx.caps = &caps;
  fctx.op_kind = 0u;
  th = CreateThread(NULL, 0u, w4_fault_inject_worker, &fctx, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(fctx.res.code == OS_NO_MEMORY);
  TEST_CHECK(fctx.worker_hits > 0u);
  TEST_CHECK(sdmmc_slot_priv(&g_w4_slot)->reg_node.slot == 0u);
  TEST_CHECK(g_w4_hc.deinit_calls == 0u);

  /* Workers 2 & 3: -ENOMEM (waiter init) & -ECANCELED (guaranteed-post drain)
   * on os_sdmmc_reset_all() while CD ISR holds notify_ref inside wake_waiters.
   */
  for (kind = 1u; kind <= 2u; kind++)
    {
      HANDLE cd_th;

      os_block_family_reset();
      ResetEvent(wake_entered);
      ResetEvent(wake_release);
      g_w4_hc.deinit_calls = 0u;
      g_w4_hc.overlap_in_deinit = 0u;
      __atomic_store_n(&g_w4_hc.hold_wake, true, __ATOMIC_RELEASE);

      TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                                    &caps).code == OS_OK);

      cd_th = CreateThread(NULL, 0u, w4_cd_hold_worker, &g_w4_slot, 0u, NULL);
      TEST_CHECK(cd_th != NULL);
      TEST_CHECK(WaitForSingleObject(wake_entered, 1000u) == WAIT_OBJECT_0);
      __atomic_store_n(&g_w4_hc.hold_wake, false, __ATOMIC_RELEASE);

      memset(&fctx, 0, sizeof(fctx));
      fctx.op_kind = kind;
      th = CreateThread(NULL, 0u, w4_fault_inject_worker, &fctx, 0u, NULL);
      TEST_CHECK(th != NULL);

      while (!__atomic_load_n(&fctx.started, __ATOMIC_ACQUIRE))
        {
          Sleep(1u);
        }
      Sleep(15u);
      TEST_CHECK(__atomic_load_n(&g_w4_hc.deinit_calls, __ATOMIC_ACQUIRE) == 0u);
      SetEvent(wake_release);

      TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(cd_th, 2000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      CloseHandle(cd_th);

      TEST_CHECK(fctx.worker_hits > 0u);
      TEST_CHECK(g_w4_hc.deinit_calls == 1u);
      TEST_CHECK(g_w4_hc.overlap_in_deinit == 0u);
    }

  CloseHandle(wake_entered);
  CloseHandle(wake_release);
  os_block_family_reset();
  host_fs_reset_blockdrivers();

  /* Worker 4: -ECANCELED during stalled async DMA os_block_read */
  {
    os_block blk = { 0u };
    uint8_t *tx = g_axi_cpu_cache + 256u;
    uint8_t *rx = g_axi_cpu_cache + 4096u;

    TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_4B,
                              OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_DMA,
                              50000000u, 2048u, NULL).code == OS_OK);
    TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
    fill_pattern(tx, OS_SDMMC_SECTOR_BYTES, 0xB4u);
    sync_axi_arena_clean();
    TEST_CHECK(os_block_write(blk, 0u, tx, 1u, OS_DEADLINE_MS(500)).code ==
               OS_OK);

    memset(&fctx, 0, sizeof(fctx));
    fctx.blk = blk;
    fctx.op_kind = 3u;
    g_hc.stall_async_xfer = true;
    th = CreateThread(NULL, 0u, w4_fault_inject_worker, &fctx, 0u, NULL);
    TEST_CHECK(th != NULL);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    g_hc.stall_async_xfer = false;

    TEST_CHECK(fctx.res.code == OS_IO_ERROR);
    TEST_CHECK(fctx.worker_hits > 0u);
    TEST_CHECK(g_hc.abort_halt_before_cmd12 && g_hc.card_state == 4u);

    /* Session recovers cleanly and serves next read */
    memset(rx, 0, OS_SDMMC_SECTOR_BYTES);
    sync_axi_arena_clean();
    TEST_CHECK(os_block_read(blk, 0u, rx, 1u, OS_DEADLINE_MS(500)).code ==
               OS_OK);
    TEST_CHECK(memcmp(tx, rx, OS_SDMMC_SECTOR_BYTES) == 0);
    TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  }

  return 0;
}

typedef struct gb_sd_init_ctx
{
  os_sdmmc_slot            *slot;
  const os_device_desc     *dev;
  os_sdmmc_hc_backend      *hc;
  const os_sdmmc_slot_caps *caps;
  HANDLE                    go;
  os_result                 res;
} gb_sd_init_ctx;

static DWORD WINAPI gb_sd_init_worker(LPVOID arg)
{
  gb_sd_init_ctx *ctx = (gb_sd_init_ctx *)arg;
  WaitForSingleObject(ctx->go, 5000u);
  ctx->res = os_sdmmc_slot_init(ctx->slot, ctx->dev, ctx->hc, ctx->caps);
  return 0u;
}

typedef struct gb_sd_ops_spam_ctx
{
  os_sdmmc_slot              *slot;
  const os_block_backend_ops *ops;
  volatile bool               stop;
  uint32_t                    iters;
  bool                        bad_status;
} gb_sd_ops_spam_ctx;

static DWORD WINAPI gb_sd_ops_spam_worker(LPVOID arg)
{
  gb_sd_ops_spam_ctx *ctx = (gb_sd_ops_spam_ctx *)arg;
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      os_block_info info;
      os_result r = ctx->ops->get_info(&ctx->slot->block_hw, &info);
      if (r.code != OS_OK && r.code != OS_UNAVAILABLE)
        {
          ctx->bad_status = true;
          break;
        }
      if (r.code == OS_OK && info.sector_bytes != OS_SDMMC_SECTOR_BYTES)
        {
          ctx->bad_status = true;
          break;
        }
      ctx->ops->clear_abort(&ctx->slot->block_hw);
      ctx->ops->close(&ctx->slot->block_hw);
      __atomic_fetch_add(&ctx->iters, 1u, __ATOMIC_RELEASE);
    }
  return 0u;
}

/* Gate B regressions: [SD-P2-1], [SD-P2-2], [SD-P3-1], [SD-P3-2] */
static int test_gate_b_sdmmc_slot_init_and_resetting_safety(void)
{
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * OS_SDMMC_SECTOR_BYTES,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  const os_block_backend_ops *saved_ops;
  HANDLE go;
  uint32_t iter;

  w4_init_standalone_descs();
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&g_w4_slot, 0, sizeof(g_w4_slot));
  memset(&g_w4_bdev_a, 0, sizeof(g_w4_bdev_a));
  memset(&g_w4_bdev_b, 0, sizeof(g_w4_bdev_b));
  memset(&g_w4_hc, 0, sizeof(g_w4_hc));
  g_w4_hc.base.ops = &k_w4_hc_ops;
  g_w4_hc.slot = &g_w4_slot;
  g_w4_hc.present = true;

  /* 1) [SD-P2-2] Duplicate os_sdmmc_slot_init returns OS_BUSY without teardown */
  TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                                &caps).code == OS_OK);
  saved_ops = g_w4_slot.block_hw.ops;
  TEST_CHECK(saved_ops != NULL);
  TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_b, &g_w4_hc.base,
                                &caps).code == OS_BUSY);
  TEST_CHECK(g_w4_hc.deinit_calls == 0u);
  TEST_CHECK(g_w4_slot.dev == &g_w4_dev_a && g_w4_slot.hc == &g_w4_hc.base);

  /* 2) [SD-P3-1] clear_abort preserves async MEDIA_CHANGED abort_requested */
  {
    sdmmc_sync_priv *priv = sdmmc_slot_priv(&g_w4_slot);
    __atomic_store_n(&priv->abort_kind, (uint8_t)SDMMC_ABORT_MEDIA_CHANGED,
                     __ATOMIC_RELEASE);
    __atomic_store_n(&g_w4_slot.abort_requested, true, __ATOMIC_RELEASE);
    saved_ops->clear_abort(&g_w4_slot.block_hw);
    TEST_CHECK(__atomic_load_n(&priv->abort_kind, __ATOMIC_ACQUIRE) ==
               (uint8_t)SDMMC_ABORT_MEDIA_CHANGED);
    TEST_CHECK(__atomic_load_n(&g_w4_slot.abort_requested, __ATOMIC_ACQUIRE));

    __atomic_store_n(&priv->abort_kind, (uint8_t)SDMMC_ABORT_USER,
                     __ATOMIC_RELEASE);
    saved_ops->clear_abort(&g_w4_slot.block_hw);
    TEST_CHECK(__atomic_load_n(&priv->abort_kind, __ATOMIC_ACQUIRE) ==
               (uint8_t)SDMMC_ABORT_NONE);
    TEST_CHECK(!__atomic_load_n(&g_w4_slot.abort_requested, __ATOMIC_ACQUIRE));
  }

  /* 3) [SD-P2-1] RESETTING-phase close/clear_abort/get_info exit safely */
  os_block_family_reset();
  {
    os_block_info info;
    memset(&info, 0xA5, sizeof(info));
    TEST_CHECK(saved_ops->get_info(&g_w4_slot.block_hw, &info).code ==
               OS_UNAVAILABLE);
    TEST_CHECK(info.sector_bytes == 0u && info.sector_count == 0u);
    saved_ops->clear_abort(&g_w4_slot.block_hw);
    saved_ops->close(&g_w4_slot.block_hw);
  }

  /* 4) [SD-P2-2] Dual-thread concurrent os_sdmmc_slot_init: strictly 1 OS_OK */
  go = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(go != NULL);
  for (iter = 0u; iter < 30u; iter++)
    {
      gb_sd_init_ctx c1;
      gb_sd_init_ctx c2;
      HANDLE t1;
      HANDLE t2;
      uint32_t ok_n;
      uint32_t busy_n;

      if (iter == 0u)
        {
          memset(&g_w4_slot, 0, sizeof(g_w4_slot)); /* first-time cold race */
        }
      ResetEvent(go);
      c1.slot = &g_w4_slot;
      c1.dev = &g_w4_dev_a;
      c1.hc = &g_w4_hc.base;
      c1.caps = &caps;
      c1.go = go;
      c1.res = OS_RESULT_OK;
      c2 = c1;
      c2.dev = &g_w4_dev_b;

      t1 = CreateThread(NULL, 0u, gb_sd_init_worker, &c1, 0u, NULL);
      t2 = CreateThread(NULL, 0u, gb_sd_init_worker, &c2, 0u, NULL);
      TEST_CHECK(t1 != NULL && t2 != NULL);
      SetEvent(go);
      TEST_CHECK(WaitForSingleObject(t1, 2000u) == WAIT_OBJECT_0);
      TEST_CHECK(WaitForSingleObject(t2, 2000u) == WAIT_OBJECT_0);
      CloseHandle(t1);
      CloseHandle(t2);

      ok_n = (c1.res.code == OS_OK ? 1u : 0u) + (c2.res.code == OS_OK ? 1u : 0u);
      busy_n = (c1.res.code == OS_BUSY ? 1u : 0u) +
               (c2.res.code == OS_BUSY ? 1u : 0u);
      TEST_CHECK(ok_n == 1u && busy_n == 1u);
      os_block_family_reset();
    }
  CloseHandle(go);

  /* 5) [SD-P2-1] Concurrent close/clear_abort/get_info vs init/reset */
  {
    gb_sd_ops_spam_ctx sctx;
    HANDLE th;

    memset(&sctx, 0, sizeof(sctx));
    sctx.slot = &g_w4_slot;
    sctx.ops = saved_ops;
    th = CreateThread(NULL, 0u, gb_sd_ops_spam_worker, &sctx, 0u, NULL);
    TEST_CHECK(th != NULL);

    for (iter = 0u; iter < 40u; iter++)
      {
        TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                                      &caps).code == OS_OK);
        os_sdmmc_hc_notify_xfer_done(&g_w4_slot, OS_RESULT_OK);
        os_block_family_reset();
      }

    __atomic_store_n(&sctx.stop, true, __ATOMIC_RELEASE);
    TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th);
    TEST_CHECK(!sctx.bad_status && sctx.iters > 0u);
  }

  host_fs_reset_blockdrivers();
  return 0;
}

typedef struct gb1_sd_open_ctx
{
  const os_device_desc *dev;
  os_block              blk;
  os_result             res;
} gb1_sd_open_ctx;

static DWORD WINAPI gb1_sd_open_worker(LPVOID arg)
{
  gb1_sd_open_ctx *c = (gb1_sd_open_ctx *)arg;
  c->res = os_block_open_device(c->dev, &c->blk);
  return 0u;
}

static int test_gb1_sdmmc_reset_unconditional_wake_waiters(void)
{
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * OS_SDMMC_SECTOR_BYTES,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  gb1_sd_open_ctx octx;
  HANDLE exec_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  HANDLE exec_wake = CreateEventW(NULL, TRUE, FALSE, NULL);
  HANDLE th;
  uint32_t wake_before;

  TEST_CHECK(exec_entered != NULL && exec_wake != NULL);
  w4_init_standalone_descs();
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&g_w4_slot, 0, sizeof(g_w4_slot));
  memset(&g_w4_bdev_a, 0, sizeof(g_w4_bdev_a));
  memset(&g_w4_hc, 0, sizeof(g_w4_hc));
  g_w4_hc.base.ops = &k_w4_hc_ops;
  g_w4_hc.slot = &g_w4_slot;
  g_w4_hc.present = true;
  g_w4_hc.exec_entered_ev = exec_entered;
  g_w4_hc.exec_wake_ev = exec_wake;

  TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                                &caps).code == OS_OK);

  /* Block worker inside hc->ops->exec_cmd() (no xfer_state active -> wake == false) */
  __atomic_store_n(&g_w4_hc.hold_exec_cmd, true, __ATOMIC_RELEASE);
  memset(&octx, 0, sizeof(octx));
  octx.dev = &g_w4_dev_a;
  th = CreateThread(NULL, 0u, gb1_sd_open_worker, &octx, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(exec_entered, 2000u) == WAIT_OBJECT_0);

  /* Direct os_sdmmc_reset_all() MUST call wake_waiters() unconditionally to unblock exec_cmd() */
  wake_before = __atomic_load_n(&g_w4_hc.wake_calls, __ATOMIC_ACQUIRE);
  os_sdmmc_reset_all();
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(__atomic_load_n(&g_w4_hc.wake_calls, __ATOMIC_ACQUIRE) > wake_before);
  TEST_CHECK(octx.res.code != OS_OK && octx.res.code != OS_TIMEOUT);

  CloseHandle(exec_entered);
  CloseHandle(exec_wake);
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  return 0;
}

static os_result c8_acquire_bump_gen(os_sdmmc_hc_backend *hc)
{
  (void)hc;
  /* Simulate concurrent hot-remove generation bump between sdmmc_block_open's
   * initial unlock and sdmmc_reset_card_fields() inside enumeration.
   */
  os_sdmmc_hc_notify_card_detect(&g_w4_slot, false);
  g_w4_hc.present = true;
  return OS_RESULT_OK;
}

static int test_c8_reset_card_fields_preserves_live_generation(void)
{
  const os_sdmmc_slot_caps caps =
  {
    .max_bus_width = OS_SDMMC_BUS_WIDTH_1B,
    .media_policy = OS_SDMMC_MEDIA_SD_ONLY,
    .max_data_bytes = 64u * OS_SDMMC_SECTOR_BYTES,
    .removable = true,
    .has_card_detect = true,
    .has_card_detect_irq = true,
    .has_write_protect = false,
    .supports_1v8_signaling = false
  };
  os_sdmmc_hc_backend_ops c8_ops = k_w4_hc_ops;
  os_block blk = OS_BLOCK_INVALID;
  os_result res;

  c8_ops.acquire_bus_hw = c8_acquire_bump_gen;
  w4_init_standalone_descs();
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  memset(&g_w4_slot, 0, sizeof(g_w4_slot));
  memset(&g_w4_bdev_a, 0, sizeof(g_w4_bdev_a));
  memset(&g_w4_hc, 0, sizeof(g_w4_hc));
  g_w4_hc.base.ops = &c8_ops;
  g_w4_hc.slot = &g_w4_slot;
  g_w4_hc.present = true;

  TEST_CHECK(os_sdmmc_slot_init(&g_w4_slot, &g_w4_dev_a, &g_w4_hc.base,
                                &caps).code == OS_OK);
  TEST_CHECK(g_w4_slot.info.media_generation == 0u);

  res = os_block_open_device(&g_w4_dev_a, &blk);
  TEST_CHECK(res.code != OS_OK);
  /* Live media_generation bumped during acquire_bus_hw MUST NOT be clobbered
   * back to stale prev_gen (0u) by sdmmc_reset_card_fields().
   */
  TEST_CHECK(g_w4_slot.info.media_generation >= 1u);

  os_block_family_reset();
  host_fs_reset_blockdrivers();
  return 0;
}

static uint8_t g_f4_scr_fault_mode; /* 0=pass, 1=fail IO_ERROR, 2=CD remove */
static bool    g_f4_saw_clean_mid_enum;

static bool f4_slot_info_is_clean(const os_block_info *info)
{
  return info->sector_count == 0u &&
         info->sector_bytes == OS_SDMMC_SECTOR_BYTES &&
         info->optimal_io_sectors == 0u &&
         info->bus_hz == 0u &&
         info->bus_width == 0u &&
         info->manufacturer_id == 0u &&
         info->product_name[0] == '\0' &&
         info->media_kind == OS_BLOCK_MEDIA_UNKNOWN &&
         (info->flags & ~(uint32_t)OS_BLOCK_FLAG_REMOVABLE) == 0u &&
         (info->flags & OS_BLOCK_FLAG_REMOVABLE) != 0u;
}

static os_result f4_xfer_poll_hook(os_sdmmc_hc_backend *hc,
                                   os_sdmmc_cmd *cmd,
                                   const uint8_t *tx_buf,
                                   uint8_t *rx_buf,
                                   uint32_t byte_len,
                                   uint8_t blk_log2,
                                   uint32_t timeout_ms,
                                   os_deadline deadline,
                                   const volatile bool *abort_flag)
{
  if (cmd != NULL && cmd->cmd_index == 51u && g_f4_scr_fault_mode != 0u)
    {
      /* Post-CMD2/CMD3/CMD9/CMD7/DS-bus: live slot->info MUST still be clean */
      g_f4_saw_clean_mid_enum = f4_slot_info_is_clean(&g_sdmmc_slot.info);
      if (g_f4_scr_fault_mode == 1u)
        {
          return (os_result){ OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u };
        }
      g_hc.card_present = false;
      os_sdmmc_hc_notify_card_detect(&g_sdmmc_slot, false);
    }
  return k_hc_ops_full.xfer_poll(hc, cmd, tx_buf, rx_buf, byte_len,
                                 blk_log2, timeout_ms, deadline, abort_flag);
}

static int test_f4_staged_info_no_partial_leak_on_enum_fail(void)
{
  static os_sdmmc_hc_backend_ops s_f4_ops;
  os_block blk = OS_BLOCK_INVALID;
  os_block_info info;

  s_f4_ops = k_hc_ops_full;
  s_f4_ops.xfer_poll = f4_xfer_poll_hook;
  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G, true, OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY, OS_TRANSPORT_DMA,
                            50000000u, 2048u, &s_f4_ops).code == OS_OK);

  /* Case 1: Mid-enum failure after CMD9 (at ACMD51) leaves zero partial info */
  g_f4_scr_fault_mode = 1u;
  g_f4_saw_clean_mid_enum = false;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_IO_ERROR);
  TEST_CHECK(g_f4_saw_clean_mid_enum);
  TEST_CHECK(f4_slot_info_is_clean(&g_sdmmc_slot.info));

  /* Case 2: CD removal ISR after CMD9 leaves zero partial info */
  g_f4_scr_fault_mode = 2u;
  g_f4_saw_clean_mid_enum = false;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_NO_MEDIA);
  TEST_CHECK(g_f4_saw_clean_mid_enum);
  TEST_CHECK(f4_slot_info_is_clean(&g_sdmmc_slot.info));

  /* Case 3: Re-inserted card opens cleanly and publishes complete metadata */
  g_hc.card_present = true;
  g_f4_scr_fault_mode = 0u;
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.sector_count > 0u && info.bus_hz == 50000000u &&
             info.bus_width == 4u && info.product_name[0] != '\0' &&
             (info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u &&
             (info.flags & OS_BLOCK_FLAG_REMOVABLE) != 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

static uint8_t  g_f5_dma_ctrl_mode; /* 0=pass, 1=ACMD51 DTIMEOUT, 2=CMD6 ILLEGAL_CMD */
static bool     g_f5_in_release;
static uint32_t g_f5_enum_power_off_calls;
static uint32_t g_f5_cmd1_calls;
static bool     g_f5_cmd6_seen;

static void f5_release_bus_hw_hook(os_sdmmc_hc_backend *hc)
{
  g_f5_in_release = true;
  mock_hc_release_bus_hw(hc);
  g_f5_in_release = false;
}

static void f5_power_off_hook(os_sdmmc_hc_backend *hc)
{
  if (!g_f5_in_release)
    {
      g_f5_enum_power_off_calls++;
    }
  mock_hc_power_off(hc);
}

static os_result f5_exec_cmd_hook(os_sdmmc_hc_backend *hc,
                                  os_sdmmc_cmd *cmd,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  if (cmd != NULL && cmd->cmd_index == 1u)
    {
      g_f5_cmd1_calls++;
    }
  return mock_hc_exec_cmd(hc, cmd, deadline, abort_flag);
}

static os_result f5_xfer_dma_hook(os_sdmmc_hc_backend *hc,
                                  os_sdmmc_cmd *cmd,
                                  uintptr_t safe_dma_addr,
                                  bool is_rx,
                                  uint32_t byte_len,
                                  uint8_t blk_log2,
                                  uint32_t timeout_ms,
                                  os_deadline deadline)
{
  if (cmd != NULL && g_f5_dma_ctrl_mode == 1u && cmd->cmd_index == 51u)
    {
      g_hc.fail_abort_halt = true;
      return mock_typed_res(OS_TIMEOUT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  if (cmd != NULL && g_f5_dma_ctrl_mode == 2u && cmd->cmd_index == 6u)
    {
      g_f5_cmd6_seen = true;
      cmd->resp[0] = make_r1(4u, UINT32_C(0x00400000)); /* SDMMC_R1_ILLEGAL_COMMAND */
      g_hc.fail_abort_halt = true;
      return mock_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  return mock_hc_xfer_dma(hc, cmd, safe_dma_addr, is_rx, byte_len,
                          blk_log2, timeout_ms, deadline);
}

/* F-1 / F-5 defense-in-depth (runs last because pinned DMA mappings
 * intentionally block subsequent os_dma_set_memory_topology() retirement).
 */
static int test_f1_abort_halt_false_pins_dma_mapping(void)
{
  static os_sdmmc_hc_backend_ops s_f5_ops;
  os_block blk = OS_BLOCK_INVALID;
  uint32_t halts_before;
  uint32_t dma_before;
  os_result res;

  /* Pure-DMA (xfer_poll == NULL) MEDIA_AUTO slot with 1024B dedicated bounce_buf */
  s_f5_ops = k_hc_ops_pure_dma;
  s_f5_ops.release_bus_hw = f5_release_bus_hw_hook;
  s_f5_ops.power_off      = f5_power_off_hook;
  s_f5_ops.exec_cmd       = f5_exec_cmd_hook;
  s_f5_ops.xfer_dma       = f5_xfer_dma_hook;
  s_f5_ops.wake_waiters   = mock_hc_wake_waiters;
  s_f5_ops.deinit_hw      = mock_hc_deinit_hw;

  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_AUTO,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            1024u,
                            &s_f5_ops).code == OS_OK);

  /* Case A (F-1 / F-5): DMA-only ACMD51 DTIMEOUT + abort_halt()==false in
   * MEDIA_AUTO MUST NOT fall through to eMMC power_off() / CMD1!
   */
  g_f5_dma_ctrl_mode        = 1u;
  g_f5_enum_power_off_calls = 0u;
  g_f5_cmd1_calls           = 0u;
  res = os_block_open(&k_alias_sdcard, &blk);
  g_hc.fail_abort_halt = false;
  g_f5_dma_ctrl_mode   = 0u;
  TEST_CHECK(res.code == OS_TIMEOUT);
  TEST_CHECK(g_f5_enum_power_off_calls == 0u);
  TEST_CHECK(g_f5_cmd1_calls == 0u);

  /* Case B (F-2 / F-5): DMA-only CMD6 CHECK_HS returning ILLEGAL_COMMAND while
   * abort_halt()==false (DMA_UNQUIESCED) MUST fail closed, never OS_OK!
   */
  g_f5_dma_ctrl_mode        = 2u;
  g_f5_cmd6_seen            = false;
  g_f5_enum_power_off_calls = 0u;
  g_f5_cmd1_calls           = 0u;
  res = os_block_open(&k_alias_sdcard, &blk);
  g_hc.fail_abort_halt = false;
  g_f5_dma_ctrl_mode   = 0u;
  TEST_CHECK(g_f5_cmd6_seen);
  TEST_CHECK(res.code == OS_IO_ERROR);
  TEST_CHECK(g_f5_enum_power_off_calls == 0u);
  TEST_CHECK(g_f5_cmd1_calls == 0u);

  /* Case C (F-1 / F-2 / F-4 / F-5): Clean open, then Tier-2A write with
   * abort_halt()==false pins mapping & latches DMA_UNQUIESCED -> write, read,
   * sync, AND probe_media(allow_bus_xfer=true) all fail closed immediately
   * with ZERO bounce_buf mutation and ZERO bus/DMA commands!
   */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  {
    const os_block_family_config_t *fcfg =
      (const os_block_family_config_t *)(uintptr_t)g_sdmmc_slot.dev->family_config;
    static uint8_t snap[512];
    uint32_t busy_before;
    uint32_t cmd13_before;
    bool pm_present = false;
    bool pm_ro = false;
    uint32_t pm_gen = 0u;

    TEST_CHECK(fcfg != NULL && fcfg->bounce_buf != NULL);
    memset(g_dtcm_arena + 256u, 0xAA, 512u);
    halts_before = g_hc.abort_halt_calls;
    g_hc.saw_cmd12 = false;
    g_hc.fail_abort_halt = true;
    g_hc.next_data_fault = FAULT_IDMATE;
    res = os_block_write(blk, 4u, g_dtcm_arena + 256u, 1u, OS_DEADLINE_MS(500));
    g_hc.fail_abort_halt = false;
    TEST_CHECK(res.code == OS_IO_ERROR);
    TEST_CHECK(g_hc.abort_halt_calls > halts_before);
    TEST_CHECK(!g_hc.saw_cmd12);
    memcpy(snap, fcfg->bounce_buf, sizeof(snap));
    TEST_CHECK(snap[0] == 0xAAu && snap[511] == 0xAAu);

    /* Unquiesced DMA mapping stays pinned (NOT released!) & blocks topology swap */
    TEST_CHECK(os_dma_set_memory_topology(&g_mem_topo).code == OS_BUSY);

    /* Retries on still-open handle (write, read, sync, probe_media) fail
     * immediately with ZERO bounce_buf mutation and ZERO bus/DMA commands!
     */
    memset(g_dtcm_arena + 1024u, 0x55, 512u);
    dma_before   = g_hc.xfer_dma_calls;
    halts_before = g_hc.abort_halt_calls;
    busy_before  = g_hc.wait_busy_calls;
    cmd13_before = g_hc.cmd13_calls;
    TEST_CHECK(os_block_write(blk, 4u, g_dtcm_arena + 1024u, 1u,
                              OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
    TEST_CHECK(os_block_read(blk, 4u, g_dtcm_arena + 1024u, 1u,
                             OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
    TEST_CHECK(os_block_sync(blk, OS_DEADLINE_MS(500)).code == OS_IO_ERROR);
    TEST_CHECK(g_sdmmc_slot.block_hw.ops->probe_media(
                   &g_sdmmc_slot.block_hw, true, OS_DEADLINE_MS(200),
                   &pm_present, &pm_ro, &pm_gen).code == OS_IO_ERROR);
    TEST_CHECK(g_hc.xfer_dma_calls == dma_before);
    TEST_CHECK(g_hc.abort_halt_calls == halts_before);
    TEST_CHECK(g_hc.wait_busy_calls == busy_before);
    TEST_CHECK(g_hc.cmd13_calls == cmd13_before);
    TEST_CHECK(memcmp(fcfg->bounce_buf, snap, sizeof(snap)) == 0);
  }
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);

  /* Subsequent clean open (acquire_bus_hw == OS_OK) clears DMA_UNQUIESCED */
  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(os_block_read(blk, 4u, g_dtcm_arena + 1024u, 1u,
                           OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(200)).code == OS_OK);
  return 0;
}

static int test_warm_reset_cmd12_prevents_spi_lockout(void)
{
  os_block blk = OS_BLOCK_INVALID;
  os_block_info info;

  TEST_CHECK(boot_sdmmc_env(CARD_SDHC_16G,
                            true,
                            OS_SDMMC_BUS_WIDTH_4B,
                            OS_SDMMC_MEDIA_SD_ONLY,
                            OS_TRANSPORT_DMA,
                            50000000u,
                            0u,
                            NULL).code == OS_OK);

  /* Simulate an SD card left powered in DATA state (card_state=5) after an
   * MCU warm reset interrupted an active CMD18 multi-block read. Without a
   * pre-CMD0 CMD12 stop, CMD0 would latch the card into permanent SPI mode.
   */
  g_hc.card_state = 5u;
  g_hc.warm_data_spi_trap_armed = true;
  g_hc.card_locked_in_spi_mode = false;
  g_hc.saw_warm_reset_cmd12 = false;
  g_hc.saw_warm_reset_cmd12_acked = false;
  g_hc.saw_cmd12 = false;
  g_hc.wait_busy_calls = 0u;

  TEST_CHECK(os_block_open(&k_alias_sdcard, &blk).code == OS_OK);
  TEST_CHECK(g_hc.saw_warm_reset_cmd12);
  TEST_CHECK(g_hc.saw_warm_reset_cmd12_acked);
  TEST_CHECK(g_hc.wait_busy_calls > 0u);
  TEST_CHECK(!g_hc.card_locked_in_spi_mode);
  TEST_CHECK(!g_hc.saw_cmd12);
  TEST_CHECK(os_block_get_info(blk, &info).code == OS_OK);
  TEST_CHECK(info.sector_count > 0u);
  TEST_CHECK(os_block_close(blk, OS_DEADLINE_MS(500)).code == OS_OK);
  return 0;
}

int main(void)
{
  int rc = 0;

  g_hc.xfer_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_hc.xfer_abort_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_hc.busy_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_hc.xfer_started_ev != NULL &&
             g_hc.xfer_abort_ev != NULL &&
             g_hc.busy_started_ev != NULL);

  rc = test_card_profiles_and_s18r_guard();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_transport_modes_and_ctrl_fastpath();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_fault_recovery_d12_abort_and_hotplug();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_adr005_sector_atomicity_and_canaries();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_slot_init_validation();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_arch_b2_reboot_and_cd_less_slot();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_b2_red_probes();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_exp_audit_regressions();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_sdmmc_query_presence_and_media_watch();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_w4_slot_init_reg_window_and_rollback();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_w4_concurrent_notify_query_vs_reinit_reset();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_w4_1v8_reject_snapshot_abort_and_dma_tiers();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_w4_tls_fault_injection_oom_and_canceled();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_gate_b_sdmmc_slot_init_and_resetting_safety();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_gb1_sdmmc_reset_unconditional_wake_waiters();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_c8_reset_card_fields_preserves_live_generation();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_f4_staged_info_no_partial_leak_on_enum_fail();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_warm_reset_cmd12_prevents_spi_lockout();
  if (rc != 0)
    {
      goto cleanup;
    }

  rc = test_f1_abort_halt_false_pins_dma_mapping();
  if (rc != 0)
    {
      goto cleanup;
    }

  printf("typed_sdmmc_family: PASS\n");

cleanup:
  os_platform_set_memory_sync_hook(NULL);
  os_platform_reset();
  os_sdmmc_reset_all();
  os_block_family_reset();
  host_fs_reset_blockdrivers();
  os_dma_reset();
  if (g_hc.busy_sem_inited)
    {
      (void)nxsem_destroy(&g_hc.busy_sem);
      g_hc.busy_sem_inited = false;
    }
  if (g_hc.xfer_started_ev != NULL)
    {
      CloseHandle(g_hc.xfer_started_ev);
    }
  if (g_hc.xfer_abort_ev != NULL)
    {
      CloseHandle(g_hc.xfer_abort_ev);
    }
  if (g_hc.busy_started_ev != NULL)
    {
      CloseHandle(g_hc.busy_started_ev);
    }
  return rc;
}
