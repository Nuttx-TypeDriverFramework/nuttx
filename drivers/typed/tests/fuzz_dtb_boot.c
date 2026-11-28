#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct fuzz_clk_cfg
{
  uint32_t id;
};

struct fuzz_pin_entry
{
  uintptr_t port;
  uint32_t mask;
};

struct fuzz_pin_cfg
{
  const struct fuzz_pin_entry *entries;
  uint32_t entry_count;
};

struct fuzz_dma_cfg
{
  uint32_t stream;
  uint32_t master_id;
};

struct fuzz_drv_cfg
{
  uintptr_t base;
  const char *label;
  const struct fuzz_dma_cfg *dma;
  bool flag;
};

static os_result fz_clk_en(const struct fuzz_clk_cfg *c)
{
  (void)c;
  return OS_RESULT_OK;
}
static os_result fz_clk_dis(const struct fuzz_clk_cfg *c)
{
  (void)c;
  return OS_RESULT_OK;
}
static os_result fz_clk_rate(const struct fuzz_clk_cfg *c, uint64_t *o)
{
  (void)c;
  *o = 1000000u;
  return OS_RESULT_OK;
}
OS_CLOCK_PROVIDER(g_fz_clk, struct fuzz_clk_cfg, fz_clk_en, fz_clk_dis, fz_clk_rate);

static os_result fz_pin_ap(const struct fuzz_pin_cfg *c)
{
  (void)c;
  return OS_RESULT_OK;
}
static os_result fz_pin_rl(const struct fuzz_pin_cfg *c)
{
  (void)c;
  return OS_RESULT_OK;
}
OS_PIN_PROVIDER(g_fz_pin, struct fuzz_pin_cfg, fz_pin_ap, fz_pin_rl);

OS_DMA_PROVIDER_DECLARE(g_fz_dma, struct fuzz_dma_cfg);

static os_result fz_dma_rs(const struct fuzz_dma_cfg *c, os_dma_token *t)
{
  t->provider = &g_fz_dma.base;
  t->slot = c->stream;
  return OS_RESULT_OK;
}
static os_result fz_dma_rl(const os_dma_token *t)
{
  (void)t;
  return OS_RESULT_OK;
}
OS_DMA_PROVIDER(g_fz_dma, struct fuzz_dma_cfg, fz_dma_rs, fz_dma_rl);

static os_result fz_probe(const os_device_desc *d, const struct fuzz_drv_cfg *c)
{
  (void)d;
  (void)c;
  return OS_RESULT_OK;
}
OS_DRIVER(g_fz_drv, struct fuzz_drv_cfg, fz_probe);

static const os_dtb_field_desc g_fz_clk_f[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct fuzz_clk_cfg, id), 4u, NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_pin_item_f[] =
{
  { "port", OS_DTB_FIELD_UINTPTR, offsetof(struct fuzz_pin_entry, port), sizeof(uintptr_t), NULL, 0u, 0u, 0u },
  { "mask", OS_DTB_FIELD_U32, offsetof(struct fuzz_pin_entry, mask), 4u, NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_pin_f[] =
{
  { "entries", OS_DTB_FIELD_ARRAY, offsetof(struct fuzz_pin_cfg, entries), sizeof(const struct fuzz_pin_entry *),
    g_fz_pin_item_f, 2u, sizeof(struct fuzz_pin_entry), 8u },
  { "entry_count", OS_DTB_FIELD_U32, offsetof(struct fuzz_pin_cfg, entry_count), 4u, NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_dma_f[] =
{
  { "stream", OS_DTB_FIELD_U32, offsetof(struct fuzz_dma_cfg, stream), 4u, NULL, 0u, 0u, 0u },
  { "master_id", OS_DTB_FIELD_U32, offsetof(struct fuzz_dma_cfg, master_id), 4u, NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_drv_f[] =
{
  { "base", OS_DTB_FIELD_UINTPTR, offsetof(struct fuzz_drv_cfg, base), sizeof(uintptr_t), NULL, 0u, 0u, 0u },
  { "label", OS_DTB_FIELD_STR, offsetof(struct fuzz_drv_cfg, label), sizeof(const char *), NULL, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_PTR_OR_NULL, offsetof(struct fuzz_drv_cfg, dma), sizeof(const struct fuzz_dma_cfg *),
    g_fz_dma_f, 2u, sizeof(struct fuzz_dma_cfg), 0u },
  { "flag", OS_DTB_FIELD_BOOL, offsetof(struct fuzz_drv_cfg, flag), sizeof(bool), NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_line_f[] =
{
  { "baudrate", OS_DTB_FIELD_U32, offsetof(os_uart_line, baudrate), 4u, NULL, 0u, 0u, 0u },
  { "data_bits", OS_DTB_FIELD_U8, offsetof(os_uart_line, data_bits), 1u, NULL, 0u, 0u, 0u },
  { "parity", OS_DTB_FIELD_U32, offsetof(os_uart_line, parity), sizeof(os_uart_parity), NULL, 0u, 0u, 0u },
  { "stop_half_bits", OS_DTB_FIELD_U8, offsetof(os_uart_line, stop_half_bits), 1u, NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_dma_caps_f[] =
{
  { "use_tx_dma", OS_DTB_FIELD_BOOL, offsetof(os_family_dma_caps, use_tx_dma), sizeof(bool), NULL, 0u, 0u, 0u },
  { "tx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_master_id), 1u, NULL, 0u, 0u, 0u },
  { "tx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, tx_align_bytes), 2u, NULL, 0u, 0u, 0u },
  { "tx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, tx_max_step_bytes), 4u, NULL, 0u, 0u, 0u },
  { "use_rx_dma", OS_DTB_FIELD_BOOL, offsetof(os_family_dma_caps, use_rx_dma), sizeof(bool), NULL, 0u, 0u, 0u },
  { "rx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_master_id), 1u, NULL, 0u, 0u, 0u },
  { "rx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, rx_align_bytes), 2u, NULL, 0u, 0u, 0u },
  { "rx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, rx_max_step_bytes), 4u, NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_ufam_f[] =
{
  { "initial_line", OS_DTB_FIELD_STRUCT, offsetof(os_uart_family_config_t, initial_line), sizeof(os_uart_line),
    g_fz_line_f, 4u, sizeof(os_uart_line), 0u },
  { "rx_ring", OS_DTB_FIELD_REF_STORAGE, offsetof(os_uart_family_config_t, rx_ring), sizeof(uint8_t *), NULL, 0u, 0u, 0u },
  { "rx_ring_bytes", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, rx_ring_bytes), 4u, NULL, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, rx_mode), sizeof(os_uart_rx_mode), NULL, 0u, 0u, 0u },
  { "delimiter", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, delimiter), sizeof(os_uart_delimiter), NULL, 0u, 0u, 0u },
  { "max_packet_bytes", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, max_packet_bytes), 4u, NULL, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_uart_family_config_t, dma), sizeof(os_family_dma_caps),
    g_fz_dma_caps_f, 8u, sizeof(os_family_dma_caps), 0u }
};

static _Alignas(32) uint8_t g_fz_pool[1024];
static os_uart_dev g_fz_udevs[4];
static os_device_desc g_fz_devs[8];
static os_resource g_fz_res[32];
static _Alignas(8) uint8_t g_fz_arena[8192];

static const os_memory_window g_fz_wins[] =
{
  { "D2_SRAM1", 0x30000000u, 0x30000000u, 16384u, 0x0Cu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u }
};

static const os_storage_pool_desc g_fz_spools[] =
{
  { "g_fz_pool", "D2_SRAM1", g_fz_pool, sizeof(g_fz_pool), 32u, 0x0Cu }
};

static const os_family_entry g_fz_fams[] =
{
  { OS_FAMILY_UART, sizeof(os_uart_family_config_t), _Alignof(os_uart_family_config_t),
    g_fz_ufam_f, 7u, (uint8_t *)g_fz_udevs, sizeof(os_uart_dev), 4u },
  { OS_FAMILY_SPI, 0u, 1u, NULL, 0u, NULL, 0u, 0u }
};

static const os_driver_entry g_fz_drvs[] =
{
  { "st,stm32h7-uart", &g_fz_drv, g_fz_drv_f, 4u },
  { "test,uart", &g_fz_drv, g_fz_drv_f, 4u },
  { "test,bus", &g_fz_drv, g_fz_drv_f, 4u }
};

static const os_provider_entry g_fz_provs[] =
{
  { "stm32h7_rcc", &g_fz_clk.base, g_fz_clk_f, 1u },
  { "stm32h7_gpio", &g_fz_pin.base, g_fz_pin_f, 2u },
  { "stm32h7_dma", &g_fz_dma.base, g_fz_dma_f, 2u }
};

static os_alias_entry g_fz_aliases[] =
{
  { "debug", OS_FAMILY_UART, true, NULL },
  { "modbus", OS_FAMILY_UART, true, NULL }
};

static const uint8_t k_fz_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au,
  0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au,
  0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au,
  0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au
};

static const os_platform_boot_desc g_fz_boot_desc =
{
  .drivers = g_fz_drvs,
  .driver_count = 3u,
  .providers = g_fz_provs,
  .provider_count = 3u,
  .families = g_fz_fams,
  .family_count = 2u,
  .storage_pools = g_fz_spools,
  .storage_pool_count = 1u,
  .memory_windows = g_fz_wins,
  .memory_window_count = 1u,
  .devices = g_fz_devs,
  .device_capacity = 8u,
  .resource_pool = g_fz_res,
  .resource_capacity = 32u,
  .config_arena = g_fz_arena,
  .config_arena_bytes = sizeof(g_fz_arena),
  .aliases = g_fz_aliases,
  .alias_count = 2u,
  .default_dtb = NULL,
  .default_dtb_size = 0u,
  .expected_fingerprint =
  {
    0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au,
    0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au,
    0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au,
    0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au, 0x5Au
  }
};

static void write_le32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
  p[2] = (uint8_t)((v >> 16) & 0xFFu);
  p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void write_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t crc32_ieee(const uint8_t *blob, uint32_t total_size)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;
  for (i = 0u; i < total_size; i++)
    {
      uint8_t b = (i >= 16u && i < 20u) ? 0u : blob[i];
      int bit;
      crc ^= (uint32_t)b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  static uint8_t framed[65536];

  if (size > 65000u)
    {
      return 0;
    }

  /* Pass 1: Raw unframed fuzzer bytes (exercises Stage-0 early header checks) */
  (void)os_dtb_early_header_valid(data, (uint32_t)size, k_fz_fp);
  (void)os_platform_boot(data, (uint32_t)size, &g_fz_boot_desc);

  /* Pass 2: Repair early header + CRC32 around fuzzed FDT payload so libFuzzer
   * deeply exercises FDT structure validation, string table, phandles, and
   * schema-driven struct decoding!
   */
  if (size >= 40u)
    {
      const uint8_t *fdt_src = data;
      size_t fdt_len = size;
      uint32_t total;

      if (size > OS_DTB_EARLY_HEADER_SIZE + 40u &&
          data[0] == 0x4Fu && data[1] == 0x53u && data[2] == 0x44u && data[3] == 0x54u)
        {
          fdt_src = data + OS_DTB_EARLY_HEADER_SIZE;
          fdt_len = size - OS_DTB_EARLY_HEADER_SIZE;
        }

      total = OS_DTB_EARLY_HEADER_SIZE + (uint32_t)fdt_len;
      memset(framed, 0, OS_DTB_EARLY_HEADER_SIZE);
      write_le32(framed + 0x00u, OS_DTB_EARLY_MAGIC);
      write_le32(framed + 0x04u, OS_DTB_FORMAT_VERSION);
      write_le32(framed + 0x08u, OS_DTB_EARLY_HEADER_SIZE);
      write_le32(framed + 0x0Cu, total);
      write_le32(framed + 0x10u, 0u);
      write_le32(framed + 0x14u, OS_DTB_EARLY_HEADER_SIZE);
      write_le32(framed + 0x18u, (uint32_t)fdt_len);
      write_le32(framed + 0x1Cu, 0u);
      memcpy(framed + 0x20u, k_fz_fp, OS_DTB_FINGERPRINT_BYTES);
      memcpy(framed + OS_DTB_EARLY_HEADER_SIZE, fdt_src, fdt_len);

      /* Also pin inner FDT magic + totalsize half the time to reach deep token paths */
      if ((fdt_src[0] & 1u) != 0u)
        {
          write_be32(framed + OS_DTB_EARLY_HEADER_SIZE + 0x00u, UINT32_C(0xd00dfeed));
          write_be32(framed + OS_DTB_EARLY_HEADER_SIZE + 0x04u, (uint32_t)fdt_len);
        }

      write_le32(framed + 0x10u, crc32_ieee(framed, total));
      (void)os_platform_boot(framed, total, &g_fz_boot_desc);
    }

  return 0;
}
