#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#include <stdbool.h>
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
  os_dtb_bytes blob;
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
  { "id", OS_DTB_FIELD_U32, offsetof(struct fuzz_clk_cfg, id), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_pin_item_f[] =
{
  { "port", OS_DTB_FIELD_UINTPTR, offsetof(struct fuzz_pin_entry, port), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "mask", OS_DTB_FIELD_U32, offsetof(struct fuzz_pin_entry, mask), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_pin_f[] =
{
  { "entries", OS_DTB_FIELD_ARRAY, offsetof(struct fuzz_pin_cfg, entries), sizeof(const struct fuzz_pin_entry *),
    g_fz_pin_item_f, 2u, sizeof(struct fuzz_pin_entry), 8u, 2u },
  { "entry_count", OS_DTB_FIELD_U32, offsetof(struct fuzz_pin_cfg, entry_count), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_dma_f[] =
{
  { "stream", OS_DTB_FIELD_U32, offsetof(struct fuzz_dma_cfg, stream), 4u, NULL, 0u, 0u, 0u, 0u },
  { "master_id", OS_DTB_FIELD_U32, offsetof(struct fuzz_dma_cfg, master_id), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_drv_f[] =
{
  { "base", OS_DTB_FIELD_UINTPTR, offsetof(struct fuzz_drv_cfg, base), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "label", OS_DTB_FIELD_STR, offsetof(struct fuzz_drv_cfg, label), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_PTR_OR_NULL, offsetof(struct fuzz_drv_cfg, dma), sizeof(const struct fuzz_dma_cfg *),
    g_fz_dma_f, 2u, sizeof(struct fuzz_dma_cfg), 0u, 0u },
  { "flag", OS_DTB_FIELD_BOOL, offsetof(struct fuzz_drv_cfg, flag), sizeof(bool), NULL, 0u, 0u, 0u, 0u },
  { "blob", OS_DTB_FIELD_BYTES, offsetof(struct fuzz_drv_cfg, blob), sizeof(os_dtb_bytes), NULL, 0u, 0u, 256u, 0u }
};

static const os_dtb_field_desc g_fz_line_f[] =
{
  { "baudrate", OS_DTB_FIELD_U32, offsetof(os_uart_line, baudrate), 4u, NULL, 0u, 0u, 0u, 0u },
  { "data_bits", OS_DTB_FIELD_U8, offsetof(os_uart_line, data_bits), 1u, NULL, 0u, 0u, 0u, 0u },
  { "parity", OS_DTB_FIELD_U32, offsetof(os_uart_line, parity), sizeof(os_uart_parity), NULL, 0u, 0u, 0u, 0u },
  { "stop_half_bits", OS_DTB_FIELD_U8, offsetof(os_uart_line, stop_half_bits), 1u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_dma_caps_f[] =
{
  { "tx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_mode), 1u, NULL, 0u, 0u, 0u, 0u },
  { "tx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_master_id), 1u, NULL, 0u, 0u, 0u, 0u },
  { "tx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, tx_align_bytes), 2u, NULL, 0u, 0u, 0u, 0u },
  { "tx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, tx_max_step_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_mode), 1u, NULL, 0u, 0u, 0u, 0u },
  { "rx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_master_id), 1u, NULL, 0u, 0u, 0u, 0u },
  { "rx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, rx_align_bytes), 2u, NULL, 0u, 0u, 0u, 0u },
  { "rx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, rx_max_step_bytes), 4u, NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_fz_ufam_f[] =
{
  { "initial_line", OS_DTB_FIELD_STRUCT, offsetof(os_uart_family_config_t, initial_line), sizeof(os_uart_line),
    g_fz_line_f, 4u, sizeof(os_uart_line), 0u, 0u },
  { "rx_ring", OS_DTB_FIELD_REF_STORAGE, offsetof(os_uart_family_config_t, rx_ring), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "rx_ring_bytes", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, rx_ring_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, rx_mode), sizeof(os_uart_rx_mode), NULL, 0u, 0u, 0u, 0u },
  { "delimiter", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, delimiter), sizeof(os_uart_delimiter), NULL, 0u, 0u, 0u, 0u },
  { "max_packet_bytes", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, max_packet_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_uart_family_config_t, dma), sizeof(os_family_dma_caps),
    g_fz_dma_caps_f, 8u, sizeof(os_family_dma_caps), 0u, 0u }
};

static const os_dtb_field_desc g_fz_bfam_f[] =
{
  { "vfs_path", OS_DTB_FIELD_STR, offsetof(os_block_family_config_t, vfs_path), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_buf", OS_DTB_FIELD_REF_STORAGE, offsetof(os_block_family_config_t, bounce_buf), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_bytes", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, bounce_bytes), 4u, NULL, 0u, 0u, 0u, 0u },
  { "max_hz", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, max_hz), 4u, NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_block_family_config_t, dma), sizeof(os_family_dma_caps),
    g_fz_dma_caps_f, 8u, sizeof(os_family_dma_caps), 0u, 0u }
};

static _Alignas(32) uint8_t g_fz_pool[1024];
static _Alignas(64) uint8_t g_fz_bpool[4096];
static os_uart_dev g_fz_udevs[4];
static os_block_dev g_fz_bdevs[2];
static os_device_desc g_fz_devs[8];
static os_resource g_fz_res[32];
static _Alignas(8) uint8_t g_fz_arena[8192];

static const os_memory_window g_fz_wins[] =
{
  { "D2_SRAM1", 0x30000000u, 0x30000000u, 16384u, 0x0Cu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u }
};

static const os_storage_pool_desc g_fz_spools[] =
{
  { "g_fz_pool", "D2_SRAM1", g_fz_pool, sizeof(g_fz_pool), 32u, 0x0Cu, OS_FAMILY_NONE },
  { "g_fz_bpool", "D2_SRAM1", g_fz_bpool, sizeof(g_fz_bpool), 64u, 0x0Cu, OS_FAMILY_BLOCK }
};

static const os_family_entry g_fz_fams[] =
{
  {
    .name = "uart",
    .family = OS_FAMILY_UART,
    .family_config_size = sizeof(os_uart_family_config_t),
    .family_config_align = _Alignof(os_uart_family_config_t),
    .family_fields = g_fz_ufam_f,
    .family_field_count = 7u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
    .dev_align = _Alignof(os_uart_dev),
    .dev_pool = (uint8_t *)g_fz_udevs,
    .dev_stride = sizeof(os_uart_dev),
    .dev_capacity = 4u,
    .reset = os_uart_family_reset,
    .console_ops = &g_os_uart_console_ops
  },
  {
    .name = "block",
    .family = OS_FAMILY_BLOCK,
    .family_config_size = sizeof(os_block_family_config_t),
    .family_config_align = _Alignof(os_block_family_config_t),
    .family_fields = g_fz_bfam_f,
    .family_field_count = 5u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_align = _Alignof(os_block_dev),
    .dev_pool = (uint8_t *)g_fz_bdevs,
    .dev_stride = sizeof(os_block_dev),
    .dev_capacity = 2u,
    .reset = os_block_family_reset
  },
  {
    .name = "spi",
    .family = OS_FAMILY_SPI,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_align = 0u,
    .dev_pool = NULL,
    .dev_stride = 0u,
    .dev_capacity = 0u,
    .reset = NULL
  }
};

static const os_driver_entry g_fz_drvs[] =
{
  { .compatible = "st,stm32h7-uart",  .driver = &g_fz_drv, .hw_fields = g_fz_drv_f, .hw_field_count = 5u, .family = OS_FAMILY_UART },
  { .compatible = "st,stm32h7-sdmmc", .driver = &g_fz_drv, .hw_fields = g_fz_drv_f, .hw_field_count = 5u, .family = OS_FAMILY_BLOCK },
  { .compatible = "test,uart",        .driver = &g_fz_drv, .hw_fields = g_fz_drv_f, .hw_field_count = 5u, .family = OS_FAMILY_UART },
  { .compatible = "test,block",       .driver = &g_fz_drv, .hw_fields = g_fz_drv_f, .hw_field_count = 5u, .family = OS_FAMILY_BLOCK },
  { .compatible = "test,bus",         .driver = &g_fz_drv, .hw_fields = g_fz_drv_f, .hw_field_count = 5u, .family = OS_FAMILY_SPI }
};

static const os_provider_entry g_fz_provs[] =
{
  { "stm32h7_rcc", &g_fz_clk.base, g_fz_clk_f, 1u },
  { "stm32h7_gpio", &g_fz_pin.base, g_fz_pin_f, 2u },
  { "stm32h7_dma", &g_fz_dma.base, g_fz_dma_f, 2u }
};

static os_alias_entry g_fz_aliases[] =
{
  { .alias = "debug",  .family = OS_FAMILY_UART,  .optional = true, .target = NULL, .compatible = NULL },
  { .alias = "modbus", .family = OS_FAMILY_UART,  .optional = true, .target = NULL, .compatible = NULL },
  { .alias = "sdcard", .family = OS_FAMILY_BLOCK, .optional = true, .target = NULL, .compatible = NULL }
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
  .driver_count = 5u,
  .providers = g_fz_provs,
  .provider_count = 3u,
  .families = g_fz_fams,
  .family_count = 3u,
  .storage_pools = g_fz_spools,
  .storage_pool_count = 2u,
  .memory_windows = g_fz_wins,
  .memory_window_count = 1u,
  .devices = g_fz_devs,
  .device_capacity = 8u,
  .resource_pool = g_fz_res,
  .resource_capacity = 32u,
  .config_arena = g_fz_arena,
  .config_arena_bytes = sizeof(g_fz_arena),
  .aliases = g_fz_aliases,
  .alias_count = 3u,
  .system_clock_hz = UINT64_C(550000000),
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

static void write_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t crc32_ieee_slot(const uint8_t *blob,
                                uint32_t total_size,
                                uint32_t crc_offset)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;
  for (i = 0u; i < total_size; i++)
    {
      uint8_t b = (i >= crc_offset && i < crc_offset + 4u) ? 0u : blob[i];
      int bit;
      crc ^= (uint32_t)b;
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

/* Build a valid minimal standard FDT with root integrity + fuzzed body tokens */
static uint32_t build_framed_fdt(const uint8_t *body_tokens,
                                 size_t body_len,
                                 const uint8_t *extra_strs,
                                 size_t extra_str_len,
                                 uint8_t *out,
                                 size_t out_cap)
{
  static const char k_base_strs[] =
      "format-version\0"       /* 0 */
      "crc32\0"                /* 15 */
      "firmware-fingerprint\0" /* 21 */
      "board\0"                /* 42 */
      "count\0"                /* 48 */
      "phandle\0"              /* 54 */
      "symbol\0"               /* 62 */
      "kind\0"                 /* 69 */
      "compatible\0"           /* 74 */
      "family\0"               /* 85 */
      "init-level\0";          /* 92 (total 103) */
  size_t padded_body = (body_len + 3u) & ~3u;
  uint32_t prefix_words = 21u; /* FDT_BEGIN_NODE "" (2w) + format-version (4w) + crc32 (4w) + fingerprint (11w) */
  uint32_t suffix_words = 2u;  /* FDT_END_NODE + FDT_END */
  uint32_t struct_size = (prefix_words + suffix_words) * 4u + (uint32_t)padded_body;
  uint32_t strings_size = (uint32_t)(sizeof(k_base_strs) - 1u + extra_str_len + 1u);
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + struct_size;
  uint32_t total = strings_off + strings_size;
  uint32_t pos;
  uint32_t crc_off;

  if (total > out_cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  write_be32(out + 0x00u, OS_DTB_FDT_MAGIC);
  write_be32(out + 0x04u, total);
  write_be32(out + 0x08u, struct_off);
  write_be32(out + 0x0Cu, strings_off);
  write_be32(out + 0x10u, rsv_off);
  write_be32(out + 0x14u, 17u);
  write_be32(out + 0x18u, 16u);
  write_be32(out + 0x1Cu, 0u);
  write_be32(out + 0x20u, strings_size);
  write_be32(out + 0x24u, struct_size);

  pos = struct_off;
  /* FDT_BEGIN_NODE "" (padded to 4 bytes) */
  write_be32(out + pos, 1u);
  pos += 8u;

  /* format-version = OS_DTB_FORMAT_VERSION */
  write_be32(out + pos + 0u, 3u);
  write_be32(out + pos + 4u, 4u);
  write_be32(out + pos + 8u, 0u);
  write_be32(out + pos + 12u, OS_DTB_FORMAT_VERSION);
  pos += 16u;

  /* crc32 = 0 (stamped below) */
  write_be32(out + pos + 0u, 3u);
  write_be32(out + pos + 4u, 4u);
  write_be32(out + pos + 8u, 15u);
  crc_off = pos + 12u;
  write_be32(out + crc_off, 0u);
  pos += 16u;

  /* firmware-fingerprint = k_fz_fp */
  write_be32(out + pos + 0u, 3u);
  write_be32(out + pos + 4u, OS_DTB_FINGERPRINT_BYTES);
  write_be32(out + pos + 8u, 21u);
  memcpy(out + pos + 12u, k_fz_fp, OS_DTB_FINGERPRINT_BYTES);
  pos += 12u + OS_DTB_FINGERPRINT_BYTES;

  if (body_len > 0u)
    {
      memcpy(out + pos, body_tokens, body_len);
    }
  pos += (uint32_t)padded_body;

  /* FDT_END_NODE + FDT_END */
  write_be32(out + pos + 0u, 2u);
  write_be32(out + pos + 4u, 9u);

  memcpy(out + strings_off, k_base_strs, sizeof(k_base_strs) - 1u);
  if (extra_str_len > 0u)
    {
      memcpy(out + strings_off + sizeof(k_base_strs) - 1u, extra_strs, extra_str_len);
    }
  out[total - 1u] = 0u;

  write_be32(out + crc_off, crc32_ieee_slot(out, total, crc_off));
  return total;
}

/* Build a valid minimal overlay FDT with root integrity + fuzzed body tokens */
static uint32_t build_framed_overlay_fdt(const uint8_t *body_tokens,
                                         size_t body_len,
                                         const uint8_t *extra_strs,
                                         size_t extra_str_len,
                                         uint8_t *out,
                                         size_t out_cap)
{
  static const char k_ov_strs[] =
      "format-version\0" /* 0 */
      "crc32\0"          /* 15 */
      "is-overlay\0"     /* 21 */
      "count\0"          /* 32 */
      "phandle\0"        /* 38 */
      "symbol\0"         /* 46 */
      "kind\0"           /* 53 */
      "compatible\0"     /* 58 */
      "family\0"         /* 69 */
      "init-level\0";    /* 76 */
  size_t padded_body = (body_len + 3u) & ~3u;
  uint32_t prefix_words = 14u; /* BEGIN "" (2w) + format-version (4w) + crc32 (4w) + is-overlay (4w) */
  uint32_t suffix_words = 2u;  /* END_NODE + END */
  uint32_t struct_size = (prefix_words + suffix_words) * 4u + (uint32_t)padded_body;
  uint32_t strings_size = (uint32_t)(sizeof(k_ov_strs) - 1u + extra_str_len + 1u);
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + struct_size;
  uint32_t total = strings_off + strings_size;
  uint32_t pos;
  uint32_t crc_off;

  if (total > out_cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  write_be32(out + 0x00u, OS_DTB_FDT_MAGIC);
  write_be32(out + 0x04u, total);
  write_be32(out + 0x08u, struct_off);
  write_be32(out + 0x0Cu, strings_off);
  write_be32(out + 0x10u, rsv_off);
  write_be32(out + 0x14u, 17u);
  write_be32(out + 0x18u, 16u);
  write_be32(out + 0x1Cu, 0u);
  write_be32(out + 0x20u, strings_size);
  write_be32(out + 0x24u, struct_size);

  pos = struct_off;
  write_be32(out + pos, 1u);
  pos += 8u;

  write_be32(out + pos + 0u, 3u);
  write_be32(out + pos + 4u, 4u);
  write_be32(out + pos + 8u, 0u);
  write_be32(out + pos + 12u, OS_DTB_FORMAT_VERSION);
  pos += 16u;

  write_be32(out + pos + 0u, 3u);
  write_be32(out + pos + 4u, 4u);
  write_be32(out + pos + 8u, 15u);
  crc_off = pos + 12u;
  write_be32(out + crc_off, 0u);
  pos += 16u;

  write_be32(out + pos + 0u, 3u);
  write_be32(out + pos + 4u, 4u);
  write_be32(out + pos + 8u, 21u);
  write_be32(out + pos + 12u, 1u);
  pos += 16u;

  if (body_len > 0u)
    {
      memcpy(out + pos, body_tokens, body_len);
    }
  pos += (uint32_t)padded_body;

  write_be32(out + pos + 0u, 2u);
  write_be32(out + pos + 4u, 9u);

  memcpy(out + strings_off, k_ov_strs, sizeof(k_ov_strs) - 1u);
  if (extra_str_len > 0u)
    {
      memcpy(out + strings_off + sizeof(k_ov_strs) - 1u, extra_strs, extra_str_len);
    }
  out[total - 1u] = 0u;

  write_be32(out + crc_off, crc32_ieee_slot(out, total, crc_off));
  return total;
}

static uint32_t build_valid_default_dtb(uint8_t *out, size_t out_cap)
{
  /* Minimal valid platform FDT: chosen{}, aliases{}, providers{count=0}, devices{count=0} */
  uint8_t body[128] = { 0u };
  size_t p = 0u;

  /* chosen {} */
  write_be32(body + p, 1u); p += 4u;
  memcpy(body + p, "chosen", 7u); p += 8u;
  write_be32(body + p, 2u); p += 4u;

  /* aliases {} */
  write_be32(body + p, 1u); p += 4u;
  memcpy(body + p, "aliases", 8u); p += 8u;
  write_be32(body + p, 2u); p += 4u;

  /* providers { count = 0 } */
  write_be32(body + p, 1u); p += 4u;
  memcpy(body + p, "providers\0\0\0", 12u); p += 12u;
  write_be32(body + p, 3u); p += 4u;
  write_be32(body + p, 4u); p += 4u;
  write_be32(body + p, 48u); p += 4u;
  write_be32(body + p, 0u); p += 4u;
  write_be32(body + p, 2u); p += 4u;

  /* devices { count = 0 } */
  write_be32(body + p, 1u); p += 4u;
  memcpy(body + p, "devices", 8u); p += 8u;
  write_be32(body + p, 3u); p += 4u;
  write_be32(body + p, 4u); p += 4u;
  write_be32(body + p, 48u); p += 4u;
  write_be32(body + p, 0u); p += 4u;
  write_be32(body + p, 2u); p += 4u;

  return build_framed_fdt(body, p, NULL, 0u, out, out_cap);
}

static os_result fz_mem_sync(const os_memory_window *wins, uint32_t count)
{
  if (wins == NULL || count == 0u || count > 64u)
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  return OS_RESULT_OK;
}

static os_result fz_mem_init(const os_platform_boot_desc *bd)
{
  if (bd == NULL || bd->memory_windows == NULL || bd->memory_window_count == 0u)
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  os_platform_set_memory_sync_hook(fz_mem_sync);
  return OS_RESULT_OK;
}

static void fz_early_retire(void)
{
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  static uint8_t framed[65536];
  static uint8_t default_dtb[512];
  static uint32_t default_dtb_len;
  uint32_t bflags = 0u;
  os_platform_boot_desc part_desc;

  if (size > 60000u)
    {
      return 0;
    }

  if (default_dtb_len == 0u)
    {
      default_dtb_len = build_valid_default_dtb(default_dtb, sizeof(default_dtb));
      if (default_dtb_len == 0u ||
          !os_dtb_valid(default_dtb, default_dtb_len, k_fz_fp))
        {
          __builtin_trap();
        }
      os_platform_set_memory_init_hook(fz_mem_init);
      os_platform_set_early_retire_hook(fz_early_retire);
    }

  /* Pass 1: Raw unframed fuzzer bytes (exercises standard FDT header/bounds/CRC checks & partition fallback) */
  os_uart_family_reset();
  os_block_family_reset();
  (void)os_dtb_valid(data, (uint32_t)size, k_fz_fp);
  (void)os_dtb_check(data, (uint32_t)size, k_fz_fp, &bflags);
  (void)os_platform_boot(data, (uint32_t)size, &g_fz_boot_desc);

  os_uart_family_reset();
  os_block_family_reset();
  part_desc = g_fz_boot_desc;
  part_desc.default_dtb = default_dtb;
  part_desc.default_dtb_size = default_dtb_len;
  (void)os_platform_boot_late(data, (uint32_t)size, &part_desc);

  /* Pass 2: Frame fuzzed FDT child/property tokens inside a valid standard FDT
   * with valid root format-version, firmware-fingerprint, and stamped crc32 so
   * libFuzzer deeply exercises FDT structure validation, string table, phandles,
   * and schema-driven struct decoding!
   */
  if (size >= 4u)
    {
      size_t split = (size * 3u) / 4u;
      uint32_t total = build_framed_fdt(
          data, split,
          data + split, size - split,
          framed, sizeof(framed));
      if (total > 0u)
        {
          os_uart_family_reset();
          os_block_family_reset();
          (void)os_platform_boot(framed, total, &g_fz_boot_desc);
          os_uart_family_reset();
          os_block_family_reset();
          (void)os_platform_boot_late(framed, total, &part_desc);
        }

      /* Pass 3: Boot valid base DTB, then fuzz os_platform_apply_dtb() with
       * both raw fuzzer bytes and overlay-framed FDT blobs (zero leak under ASan).
       */
      if (os_platform_boot(default_dtb, default_dtb_len, &g_fz_boot_desc).code == OS_OK)
        {
          uint32_t ov_total;
          (void)os_platform_apply_dtb(data, (uint32_t)size);
          ov_total = build_framed_overlay_fdt(
              data, split,
              data + split, size - split,
              framed, sizeof(framed));
          if (ov_total > 0u &&
              os_platform_boot(default_dtb, default_dtb_len, &g_fz_boot_desc).code == OS_OK)
            {
              (void)os_platform_apply_dtb(framed, ov_total);
            }
        }
    }

  return 0;
}
