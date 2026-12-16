#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/platform/platform_internal.h>
#include <host_fault_inject.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "host_runtime.h"

_Static_assert(sizeof(os_mtd) == 4u, "os_mtd must be 4 bytes");
_Static_assert(OS_FAMILY_MTD == 4u, "OS_FAMILY_MTD must equal 4u");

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

#define FDT_MAGIC        UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE   UINT32_C(1)
#define FDT_END_NODE     UINT32_C(2)
#define FDT_PROP         UINT32_C(3)
#define FDT_END          UINT32_C(9)

#define MOCK_FLASH_BYTES (16u * 1024u)
#define MOCK_SECTOR_SIZE 4096u
#define MOCK_PAGE_SIZE   256u
#define MOCK_XIP_BUS     ((uintptr_t)0x90000000u)
#define MOCK_TRACE_MAX   32u

typedef enum mock_op_event
{
  EV_NONE      = 0u,
  EV_OPEN      = 1u,
  EV_CLOSE     = 2u,
  EV_ABORT     = 3u,
  EV_XIP_ENTER = 4u,
  EV_XIP_EXIT  = 5u
} mock_op_event;

struct mock_mtd_drv_cfg
{
  uint32_t id;
};

typedef struct mock_mtd_hw
{
  os_mtd_backend base;
  os_mtd_port *port;
  spinlock_t lock;
  bool supports_xip;
  bool fail_next_xip_enter;
  bool fail_next_xip_exit;
  bool stall_read;
  bool stall_read_until_abort;
  bool stall_xip_enter;
  bool stall_xip_exit;
  volatile bool aborted;
  HANDLE read_entered_ev;
  HANDLE read_release_ev;
  HANDLE xip_enter_started_ev;
  HANDLE xip_enter_release_ev;
  HANDLE xip_exit_started_ev;
  HANDLE xip_exit_release_ev;

  uint32_t open_calls;
  uint32_t close_calls;
  uint32_t abort_calls;
  uint32_t get_info_calls;
  uint32_t read_calls;
  uint32_t write_calls;
  uint32_t erase_calls;
  uint32_t xip_enter_calls;
  uint32_t xip_exit_calls;

  mock_op_event trace[MOCK_TRACE_MAX];
  uint32_t trace_len;
} mock_mtd_hw;

static uint8_t g_flash_spi[MOCK_FLASH_BYTES];
static uint8_t g_flash_ospi[MOCK_FLASH_BYTES];
static uint8_t g_dtb_blob[4096];
static _Alignas(8) uint8_t g_cfg_arena[2048];
static os_mtd_dev g_mtd_devs[2];
static os_device_desc g_dev_descs[2];
static os_platform_boot_desc g_boot_desc;

static mock_mtd_hw g_spi_mtd_hw;
static mock_mtd_hw g_ospi_mtd_hw;

static void mock_trace_push(mock_mtd_hw *hw, mock_op_event ev)
{
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  if (hw->trace_len < MOCK_TRACE_MAX)
    {
      hw->trace[hw->trace_len++] = ev;
    }
  spin_unlock_irqrestore(&hw->lock, flags);
}

static void mock_trace_clear(mock_mtd_hw *hw)
{
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->trace_len = 0u;
  memset(hw->trace, 0, sizeof(hw->trace));
  spin_unlock_irqrestore(&hw->lock, flags);
}

static uint8_t *hw_storage_buf(const mock_mtd_hw *hw)
{
  return hw->supports_xip ? g_flash_ospi : g_flash_spi;
}

static os_result mock_mtd_open(os_mtd_backend *base)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  hw->open_calls++;
  hw->aborted = false;
  mock_trace_push(hw, EV_OPEN);
  return OS_RESULT_OK;
}

static void mock_mtd_close(os_mtd_backend *base)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  hw->close_calls++;
  mock_trace_push(hw, EV_CLOSE);
}

static void mock_mtd_abort(os_mtd_backend *base)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  hw->abort_calls++;
  hw->aborted = true;
  mock_trace_push(hw, EV_ABORT);
  if (hw->read_release_ev != NULL)
    {
      SetEvent(hw->read_release_ev);
    }
}

static os_result mock_mtd_get_info(os_mtd_backend *base, os_mtd_info *out)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  hw->get_info_calls++;
  out->total_bytes = MOCK_FLASH_BYTES;
  out->erase_size = MOCK_SECTOR_SIZE;
  out->page_size = MOCK_PAGE_SIZE;
  out->jedec_id = hw->supports_xip ? UINT32_C(0x00EF4020)
                                   : UINT32_C(0x00EF4017);
  out->xip_base = hw->supports_xip ? MOCK_XIP_BUS : 0u;
  out->caps = hw->supports_xip ? (uint32_t)OS_MTD_CAP_XIP
                               : (uint32_t)OS_MTD_CAP_NONE;
  return OS_RESULT_OK;
}

static os_result mock_mtd_read(os_mtd_backend *base,
                               uint64_t offset,
                               uint8_t *buf,
                               uint32_t len,
                               os_deadline deadline)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  (void)deadline;

  hw->read_calls++;
  if (hw->stall_read || hw->stall_read_until_abort)
    {
      if (hw->read_entered_ev != NULL)
        {
          SetEvent(hw->read_entered_ev);
        }
      if (hw->read_release_ev != NULL)
        {
          (void)WaitForSingleObject(hw->read_release_ev, 5000u);
        }
      if (hw->aborted)
        {
          return os_typed_res(OS_CANCELLED, OS_DOMAIN_STORAGE, 0u, 0u);
        }
    }

  memcpy(buf, hw_storage_buf(hw) + offset, len);
  return OS_RESULT_OK;
}

static os_result mock_mtd_write(os_mtd_backend *base,
                                uint64_t offset,
                                const uint8_t *buf,
                                uint32_t len,
                                os_deadline deadline)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  uint8_t *mem = hw_storage_buf(hw);
  uint32_t i;
  (void)deadline;

  hw->write_calls++;
  for (i = 0u; i < len; i++)
    {
      mem[offset + i] &= buf[i];
    }
  return OS_RESULT_OK;
}

static os_result mock_mtd_erase(os_mtd_backend *base,
                                uint64_t offset,
                                uint64_t len,
                                os_deadline deadline)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  (void)deadline;

  hw->erase_calls++;
  memset(hw_storage_buf(hw) + offset, 0xFF, (size_t)len);
  return OS_RESULT_OK;
}

static os_result mock_mtd_xip_enter(os_mtd_backend *base,
                                    os_mtd_xip_view *out,
                                    os_deadline deadline)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);
  (void)deadline;

  hw->xip_enter_calls++;
  mock_trace_push(hw, EV_XIP_ENTER);

  if (hw->stall_xip_enter)
    {
      if (hw->xip_enter_started_ev != NULL)
        {
          SetEvent(hw->xip_enter_started_ev);
        }
      if (hw->xip_enter_release_ev != NULL)
        {
          (void)WaitForSingleObject(hw->xip_enter_release_ev, 5000u);
        }
    }

  if (hw->fail_next_xip_enter)
    {
      hw->fail_next_xip_enter = false;
      /* Deliberately dirty *out before failing to verify family clears it */
      out->base = g_flash_ospi;
      out->bus_addr = MOCK_XIP_BUS;
      out->size_bytes = MOCK_FLASH_BYTES;
      out->executable = true;
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  out->base = g_flash_ospi;
  out->bus_addr = MOCK_XIP_BUS;
  out->size_bytes = MOCK_FLASH_BYTES;
  out->executable = true;
  return OS_RESULT_OK;
}

static os_result mock_mtd_xip_exit(os_mtd_backend *base)
{
  mock_mtd_hw *hw = OS_CONTAINER_OF(base, mock_mtd_hw, base);

  hw->xip_exit_calls++;
  mock_trace_push(hw, EV_XIP_EXIT);

  if (hw->stall_xip_exit)
    {
      if (hw->xip_exit_started_ev != NULL)
        {
          SetEvent(hw->xip_exit_started_ev);
        }
      if (hw->xip_exit_release_ev != NULL)
        {
          (void)WaitForSingleObject(hw->xip_exit_release_ev, 5000u);
        }
    }

  if (hw->fail_next_xip_exit)
    {
      hw->fail_next_xip_exit = false;
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  return OS_RESULT_OK;
}

/* SPI-like backend: xip_enter and xip_exit left NULL */
static const os_mtd_backend_ops g_non_xip_ops =
{
  .open     = mock_mtd_open,
  .close    = mock_mtd_close,
  .abort    = mock_mtd_abort,
  .get_info = mock_mtd_get_info,
  .read     = mock_mtd_read,
  .write    = mock_mtd_write,
  .erase    = mock_mtd_erase
};

/* OCTOSPI-like backend: full XIP support */
static const os_mtd_backend_ops g_xip_ops =
{
  .open      = mock_mtd_open,
  .close     = mock_mtd_close,
  .abort     = mock_mtd_abort,
  .get_info  = mock_mtd_get_info,
  .read      = mock_mtd_read,
  .write     = mock_mtd_write,
  .erase     = mock_mtd_erase,
  .xip_enter = mock_mtd_xip_enter,
  .xip_exit  = mock_mtd_xip_exit
};

static os_result mock_non_xip_probe(const os_device_desc *dev,
                                    const struct mock_mtd_drv_cfg *cfg)
{
  (void)cfg;
  g_spi_mtd_hw.base.ops = &g_non_xip_ops;
  g_spi_mtd_hw.supports_xip = false;
  if (os_mtd_register_device(dev, &g_spi_mtd_hw.base).code != OS_OK)
    {
      return os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  g_spi_mtd_hw.port = g_spi_mtd_hw.base.owner;
  return OS_RESULT_OK;
}

static os_result mock_xip_probe(const os_device_desc *dev,
                                const struct mock_mtd_drv_cfg *cfg)
{
  (void)cfg;
  g_ospi_mtd_hw.base.ops = &g_xip_ops;
  g_ospi_mtd_hw.supports_xip = true;
  if (os_mtd_register_device(dev, &g_ospi_mtd_hw.base).code != OS_OK)
    {
      return os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  g_ospi_mtd_hw.port = g_ospi_mtd_hw.base.owner;
  return OS_RESULT_OK;
}

OS_DRIVER(g_mock_spi_mtd_driver, struct mock_mtd_drv_cfg, mock_non_xip_probe);
OS_DRIVER(g_mock_ospi_mtd_driver, struct mock_mtd_drv_cfg, mock_xip_probe);

/* Minimal standard FDT builder (pure big-endian 0xd00dfeed) */
typedef struct fdt_builder
{
  uint8_t sblk[2048];
  size_t slen;
  char strs[512];
  size_t str_len;
} fdt_builder;

static fdt_builder g_fb;

static void wr_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static void fb_u32(fdt_builder *fb, uint32_t v)
{
  wr_be32(fb->sblk + fb->slen, v);
  fb->slen += 4u;
}

static void fb_bytes(fdt_builder *fb, const void *data, size_t n)
{
  size_t pad = (4u - (n & 3u)) & 3u;
  if (n > 0u)
    {
      memcpy(fb->sblk + fb->slen, data, n);
      fb->slen += n;
    }
  if (pad > 0u)
    {
      memset(fb->sblk + fb->slen, 0, pad);
      fb->slen += pad;
    }
}

static uint32_t fb_intern(fdt_builder *fb, const char *s)
{
  size_t off = 0u;
  size_t n = strlen(s) + 1u;

  while (off < fb->str_len)
    {
      const char *cur = fb->strs + off;
      size_t clen = strlen(cur) + 1u;
      if (strcmp(cur, s) == 0)
        {
          return (uint32_t)off;
        }
      off += clen;
    }

  memcpy(fb->strs + fb->str_len, s, n);
  off = fb->str_len;
  fb->str_len += n;
  return (uint32_t)off;
}

static void fb_begin(fdt_builder *fb, const char *name)
{
  fb_u32(fb, FDT_BEGIN_NODE);
  fb_bytes(fb, name, strlen(name) + 1u);
}

static void fb_end(fdt_builder *fb)
{
  fb_u32(fb, FDT_END_NODE);
}

static void fb_prop_u32(fdt_builder *fb, const char *name, uint32_t val)
{
  uint8_t be[4];
  wr_be32(be, val);
  fb_u32(fb, FDT_PROP);
  fb_u32(fb, 4u);
  fb_u32(fb, fb_intern(fb, name));
  fb_bytes(fb, be, 4u);
}

static void fb_prop_str(fdt_builder *fb, const char *name, const char *val)
{
  size_t n = strlen(val) + 1u;
  fb_u32(fb, FDT_PROP);
  fb_u32(fb, (uint32_t)n);
  fb_u32(fb, fb_intern(fb, name));
  fb_bytes(fb, val, n);
}

static void fb_prop_bytes(fdt_builder *fb,
                          const char *name,
                          const uint8_t *val,
                          size_t n)
{
  fb_u32(fb, FDT_PROP);
  fb_u32(fb, (uint32_t)n);
  fb_u32(fb, fb_intern(fb, name));
  fb_bytes(fb, val, n);
}

static uint32_t crc32_ieee_zero_slot(const uint8_t *data,
                                     size_t len,
                                     size_t zero_off)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  size_t i;

  for (i = 0u; i < len; i++)
    {
      uint8_t b = (i >= zero_off && i < zero_off + 4u) ? 0u : data[i];
      uint32_t bit;
      crc ^= (uint32_t)b;
      for (bit = 0u; bit < 8u; bit++)
        {
          crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static const uint8_t k_mtd_test_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0xA1u, 0xA2u, 0xA3u, 0xA4u, 0xA5u, 0xA6u, 0xA7u, 0xA8u,
  0xA9u, 0xAAu, 0xABu, 0xACu, 0xADu, 0xAEu, 0xAFu, 0xB0u,
  0xB1u, 0xB2u, 0xB3u, 0xB4u, 0xB5u, 0xB6u, 0xB7u, 0xB8u,
  0xB9u, 0xBAu, 0xBBu, 0xBCu, 0xBDu, 0xBEu, 0xBFu, 0xC0u
};

static uint32_t build_mtd_test_dtb(uint8_t *out, size_t cap)
{
  uint32_t crc_sblk_off;
  uint32_t off_mem = 40u;
  uint32_t off_struct = 56u;
  uint32_t off_strings;
  uint32_t fdt_size;

  memset(&g_fb, 0, sizeof(g_fb));
  fb_begin(&g_fb, "");
  fb_prop_u32(&g_fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(g_fb.slen + 12u);
  fb_prop_u32(&g_fb, "crc32", 0u);
  fb_prop_bytes(&g_fb, "firmware-fingerprint",
                k_mtd_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&g_fb, "board", "mtd-xip-host");

  fb_begin(&g_fb, "chosen");
  fb_end(&g_fb);

  fb_begin(&g_fb, "aliases");
  fb_prop_str(&g_fb, "spi_flash", "spi_flash0");
  fb_prop_str(&g_fb, "ospi_flash", "ospi0");
  fb_end(&g_fb);

  fb_begin(&g_fb, "providers");
  fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);

  fb_begin(&g_fb, "devices");
  fb_prop_u32(&g_fb, "count", 2u);

  fb_begin(&g_fb, "spi_flash0");
  fb_prop_u32(&g_fb, "phandle", 10u);
  fb_prop_str(&g_fb, "compatible", "mock,spi-mtd");
  fb_prop_str(&g_fb, "family", "mtd");
  fb_prop_u32(&g_fb, "init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_begin(&g_fb, "resources");
  fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "family-config");
  fb_prop_u32(&g_fb, "flags", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "hw-config");
  fb_prop_u32(&g_fb, "id", 0u);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_begin(&g_fb, "ospi0");
  fb_prop_u32(&g_fb, "phandle", 11u);
  fb_prop_str(&g_fb, "compatible", "mock,ospi-mtd");
  fb_prop_str(&g_fb, "family", "mtd");
  fb_prop_u32(&g_fb, "init-level", OS_INIT_LEVEL_BUS);
  fb_begin(&g_fb, "resources");
  fb_prop_u32(&g_fb, "count", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "family-config");
  fb_prop_u32(&g_fb, "flags", 0u);
  fb_end(&g_fb);
  fb_begin(&g_fb, "hw-config");
  fb_prop_u32(&g_fb, "id", 1u);
  fb_end(&g_fb);
  fb_end(&g_fb);

  fb_end(&g_fb); /* devices */
  fb_end(&g_fb); /* root */
  fb_u32(&g_fb, FDT_END);

  off_strings = off_struct + (uint32_t)g_fb.slen;
  fdt_size = off_strings + (uint32_t)g_fb.str_len;
  if (fdt_size > cap)
    {
      return 0u;
    }

  memset(out, 0, fdt_size);
  wr_be32(out + 0u, FDT_MAGIC);
  wr_be32(out + 4u, fdt_size);
  wr_be32(out + 8u, off_struct);
  wr_be32(out + 12u, off_strings);
  wr_be32(out + 16u, off_mem);
  wr_be32(out + 20u, 17u);
  wr_be32(out + 24u, 16u);
  wr_be32(out + 28u, 0u);
  wr_be32(out + 32u, (uint32_t)g_fb.str_len);
  wr_be32(out + 36u, (uint32_t)g_fb.slen);
  memcpy(out + off_struct, g_fb.sblk, g_fb.slen);
  memcpy(out + off_strings, g_fb.strs, g_fb.str_len);

  wr_be32(out + off_struct + crc_sblk_off,
          crc32_ieee_zero_slot(out, fdt_size, off_struct + crc_sblk_off));
  return fdt_size;
}

static const os_dtb_field_desc g_mtd_hw_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_mtd_drv_cfg, id),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_mtd_fam_fields[] =
{
  { "flags", OS_DTB_FIELD_U32, offsetof(os_mtd_family_config_t, flags),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_driver_entry g_drivers[] =
{
  {
    .compatible = "mock,spi-mtd",
    .driver = &g_mock_spi_mtd_driver,
    .hw_fields = g_mtd_hw_fields,
    .hw_field_count = 1u,
    .family = OS_FAMILY_MTD
  },
  {
    .compatible = "mock,ospi-mtd",
    .driver = &g_mock_ospi_mtd_driver,
    .hw_fields = g_mtd_hw_fields,
    .hw_field_count = 1u,
    .family = OS_FAMILY_MTD
  }
};

static const os_family_entry g_families[] =
{
  {
    .name = "mtd",
    .family = OS_FAMILY_MTD,
    .family_config_size = sizeof(os_mtd_family_config_t),
    .family_config_align = _Alignof(os_mtd_family_config_t),
    .family_fields = g_mtd_fam_fields,
    .family_field_count = 1u,
    .flags = 0u,
    .dev_pool = (uint8_t *)g_mtd_devs,
    .dev_stride = sizeof(os_mtd_dev),
    .dev_align = _Alignof(os_mtd_dev),
    .dev_capacity = 2u,
    .reset = os_mtd_family_reset
  }
};

static os_alias_entry g_aliases[] =
{
  { .alias = "spi_flash",  .family = OS_FAMILY_MTD, .optional = false, .target = NULL, .compatible = NULL },
  { .alias = "ospi_flash", .family = OS_FAMILY_MTD, .optional = false, .target = NULL, .compatible = NULL }
};

static const os_mtd_alias g_alias_spi = { "spi_flash", false };
static const os_mtd_alias g_alias_ospi = { "ospi_flash", false };

static void close_hw_events(mock_mtd_hw *hw)
{
  if (hw->read_entered_ev != NULL)
    {
      CloseHandle(hw->read_entered_ev);
      hw->read_entered_ev = NULL;
    }
  if (hw->read_release_ev != NULL)
    {
      CloseHandle(hw->read_release_ev);
      hw->read_release_ev = NULL;
    }
  if (hw->xip_enter_started_ev != NULL)
    {
      CloseHandle(hw->xip_enter_started_ev);
      hw->xip_enter_started_ev = NULL;
    }
  if (hw->xip_enter_release_ev != NULL)
    {
      CloseHandle(hw->xip_enter_release_ev);
      hw->xip_enter_release_ev = NULL;
    }
  if (hw->xip_exit_started_ev != NULL)
    {
      CloseHandle(hw->xip_exit_started_ev);
      hw->xip_exit_started_ev = NULL;
    }
  if (hw->xip_exit_release_ev != NULL)
    {
      CloseHandle(hw->xip_exit_release_ev);
      hw->xip_exit_release_ev = NULL;
    }
}

static void reset_hw(mock_mtd_hw *hw)
{
  close_hw_events(hw);
  memset(hw, 0, sizeof(*hw));
  spin_lock_init(&hw->lock);
}

static int boot_test_platform(void)
{
  uint32_t dtb_len;
  os_result res;

  os_mtd_family_reset();
  os_platform_reset();
  reset_hw(&g_spi_mtd_hw);
  reset_hw(&g_ospi_mtd_hw);
  memset(g_flash_spi, 0xFF, sizeof(g_flash_spi));
  memset(g_flash_ospi, 0xFF, sizeof(g_flash_ospi));
  memset(g_mtd_devs, 0, sizeof(g_mtd_devs));
  memset(g_dev_descs, 0, sizeof(g_dev_descs));
  memset(g_cfg_arena, 0, sizeof(g_cfg_arena));
  g_aliases[0].target = NULL;
  g_aliases[1].target = NULL;
  memset(&g_boot_desc, 0, sizeof(g_boot_desc));

  dtb_len = build_mtd_test_dtb(g_dtb_blob, sizeof(g_dtb_blob));
  TEST_CHECK(dtb_len > 0u);

  g_boot_desc.drivers = g_drivers;
  g_boot_desc.driver_count = 2u;
  g_boot_desc.providers = NULL;
  g_boot_desc.provider_count = 0u;
  g_boot_desc.families = g_families;
  g_boot_desc.family_count = 1u;
  g_boot_desc.storage_pools = NULL;
  g_boot_desc.storage_pool_count = 0u;
  g_boot_desc.memory_windows = NULL;
  g_boot_desc.memory_window_count = 0u;
  g_boot_desc.devices = g_dev_descs;
  g_boot_desc.device_capacity = 2u;
  g_boot_desc.resource_pool = NULL;
  g_boot_desc.resource_capacity = 0u;
  g_boot_desc.config_arena = g_cfg_arena;
  g_boot_desc.config_arena_bytes = sizeof(g_cfg_arena);
  g_boot_desc.aliases = g_aliases;
  g_boot_desc.alias_count = 2u;
  g_boot_desc.system_clock_hz = UINT64_C(550000000);
  g_boot_desc.default_dtb = g_dtb_blob;
  g_boot_desc.default_dtb_size = dtb_len;
  memcpy(g_boot_desc.expected_fingerprint,
         k_mtd_test_fp,
         OS_DTB_FINGERPRINT_BYTES);

  res = os_platform_boot(g_dtb_blob, dtb_len, &g_boot_desc);
  TEST_CHECK(res.code == OS_OK);
  return 0;
}

static void teardown_test_platform(void)
{
  os_mtd_family_reset();
  os_platform_reset();
  close_hw_events(&g_spi_mtd_hw);
  close_hw_events(&g_ospi_mtd_hw);
}

/* Test 1: Backend without xip_enter/xip_exit returns OS_UNSUPPORTED,
 * plus handle / argument / ISR context validation.
 */
static int test_non_xip_backend_unsupported(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd_info info;
  os_mtd_xip_view view;
  uint8_t wr[16];
  uint8_t rd[16];

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_spi, &mtd).code == OS_OK);
  TEST_CHECK(mtd.v != OS_MTD_INVALID.v);

  TEST_CHECK(os_mtd_get_info(mtd, &info).code == OS_OK);
  TEST_CHECK(info.total_bytes == MOCK_FLASH_BYTES);
  TEST_CHECK(info.xip_base == 0u);
  TEST_CHECK(info.caps == (uint32_t)OS_MTD_CAP_NONE);

  /* Null out -> OS_INVALID_ARGUMENT */
  TEST_CHECK(os_mtd_xip_enter(mtd, NULL, OS_DEADLINE_MS(100)).code ==
             OS_INVALID_ARGUMENT);

  /* ISR context -> OS_INVALID_CONTEXT */
  memset(&view, 0xA5, sizeof(view));
  g_host_in_isr = true;
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code ==
             OS_INVALID_CONTEXT);
  TEST_CHECK(view.base == NULL && view.bus_addr == 0u &&
             view.size_bytes == 0u && !view.executable);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Invalid handle -> OS_NOT_FOUND */
  TEST_CHECK(os_mtd_xip_enter(OS_MTD_INVALID, &view, OS_DEADLINE_MS(100)).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_mtd_xip_exit(OS_MTD_INVALID).code == OS_NOT_FOUND);

  /* Non-XIP backend -> OS_UNSUPPORTED */
  memset(&view, 0x5A, sizeof(view));
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code ==
             OS_UNSUPPORTED);
  TEST_CHECK(view.base == NULL && view.bus_addr == 0u &&
             view.size_bytes == 0u && !view.executable);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_UNSUPPORTED);

  /* Normal Indirect IO unaffected */
  memset(wr, 0x3Cu, sizeof(wr));
  memset(rd, 0u, sizeof(rd));
  TEST_CHECK(os_mtd_erase(mtd, 0u, MOCK_SECTOR_SIZE, OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(os_mtd_write(mtd, 0u, wr, sizeof(wr), OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(memcmp(wr, rd, sizeof(wr)) == 0);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(100)).code == OS_OK);
  /* Stale handle rejected */
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code ==
             OS_NOT_FOUND);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_NOT_FOUND);

  teardown_test_platform();
  return 0;
}

/* Test 2: Full XIP enter/exit lifecycle, get_info allowed in XIP,
 * read/write/erase and double xip_enter immediately return OS_BUSY,
 * double xip_exit is idempotent OS_OK, Indirect IO recovers after exit.
 */
static int test_xip_normal_lifecycle_and_immediate_busy(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd_info info;
  os_mtd_xip_view view;
  os_mtd_xip_view view2;
  uint8_t wr[32];
  uint8_t rd[32];
  uint32_t i;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);

  for (i = 0u; i < sizeof(wr); i++)
    {
      wr[i] = (uint8_t)(0xA0u + i);
    }

  TEST_CHECK(os_mtd_erase(mtd, 0u, MOCK_SECTOR_SIZE, OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(os_mtd_write(mtd, 64u, wr, sizeof(wr), OS_DEADLINE_MS(100)).code ==
             OS_OK);

  /* Enter XIP */
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(view.base == g_flash_ospi);
  TEST_CHECK(view.bus_addr == MOCK_XIP_BUS);
  TEST_CHECK(view.size_bytes == MOCK_FLASH_BYTES);
  TEST_CHECK(view.executable);
  TEST_CHECK(memcmp(view.base + 64u, wr, sizeof(wr)) == 0);
  TEST_CHECK(g_ospi_mtd_hw.xip_enter_calls == 1u);

  /* get_info must remain usable during active XIP */
  TEST_CHECK(os_mtd_get_info(mtd, &info).code == OS_OK);
  TEST_CHECK(info.xip_base == MOCK_XIP_BUS);
  TEST_CHECK((info.caps & (uint32_t)OS_MTD_CAP_XIP) != 0u);

  /* Indirect read/write/erase must immediately return OS_BUSY (never block) */
  g_ospi_mtd_hw.read_calls = 0u;
  g_ospi_mtd_hw.write_calls = 0u;
  g_ospi_mtd_hw.erase_calls = 0u;
  TEST_CHECK(os_mtd_read(mtd, 64u, rd, sizeof(rd), OS_DEADLINE_INFINITE).code ==
             OS_BUSY);
  TEST_CHECK(os_mtd_write(mtd, 64u, wr, sizeof(wr), OS_DEADLINE_INFINITE).code ==
             OS_BUSY);
  TEST_CHECK(os_mtd_erase(mtd, 0u, MOCK_SECTOR_SIZE, OS_DEADLINE_INFINITE).code ==
             OS_BUSY);
  TEST_CHECK(g_ospi_mtd_hw.read_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.write_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.erase_calls == 0u);

  /* Second xip_enter must immediately return OS_BUSY */
  memset(&view2, 0xCC, sizeof(view2));
  TEST_CHECK(os_mtd_xip_enter(mtd, &view2, OS_DEADLINE_INFINITE).code ==
             OS_BUSY);
  TEST_CHECK(view2.base == NULL && view2.bus_addr == 0u &&
             view2.size_bytes == 0u && !view2.executable);
  TEST_CHECK(g_ospi_mtd_hw.xip_enter_calls == 1u);

  /* Exit XIP */
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);

  /* Second xip_exit must be idempotent OS_OK without calling backend again */
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);

  /* Indirect read/write/erase recover */
  memset(rd, 0u, sizeof(rd));
  TEST_CHECK(os_mtd_read(mtd, 64u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(memcmp(rd, wr, sizeof(wr)) == 0);
  TEST_CHECK(os_mtd_erase(mtd, MOCK_SECTOR_SIZE, MOCK_SECTOR_SIZE,
                          OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_mtd_write(mtd, MOCK_SECTOR_SIZE, wr, sizeof(wr),
                          OS_DEADLINE_MS(100)).code == OS_OK);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(100)).code == OS_OK);
  teardown_test_platform();
  return 0;
}

static bool mtd_state_xip_active(os_mtd mtd)
{
  os_mtd_state st;
  if (os_mtd_get_state(mtd, &st).code != OS_OK)
    {
      return false;
    }
  return st.xip_active;
}

/* Test 3: Backend xip_enter failure cleanly rolls back and zeroes *out;
 * backend xip_exit failure preserves xip_active and releases lock for retry.
 */
static int test_xip_failure_rollback_and_exit_retry(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd_xip_view view;
  uint8_t rd[16];

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);

  /* Fail xip_enter */
  g_ospi_mtd_hw.fail_next_xip_enter = true;
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code ==
             OS_IO_ERROR);
  TEST_CHECK(view.base == NULL && view.bus_addr == 0u &&
             view.size_bytes == 0u && !view.executable);
  TEST_CHECK(!mtd_state_xip_active(mtd));

  /* Subsequent read succeeds */
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);
  /* Idempotent exit when not active does not invoke backend */
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 0u);

  /* Enter XIP, fail first xip_exit -> remains active, then retry succeeds */
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  g_ospi_mtd_hw.fail_next_xip_exit = true;
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_IO_ERROR);
  TEST_CHECK(mtd_state_xip_active(mtd));
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_BUSY);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(!mtd_state_xip_active(mtd));
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(100)).code == OS_OK);
  teardown_test_platform();
  return 0;
}

typedef struct worker_args
{
  os_mtd mtd;
  os_mtd_xip_view view;
  uint8_t buf[32];
  os_result res;
} worker_args;

static DWORD WINAPI thread_read_fn(LPVOID p)
{
  worker_args *a = (worker_args *)p;
  a->res = os_mtd_read(a->mtd, 0u, a->buf, sizeof(a->buf),
                       OS_DEADLINE_MS(2000));
  return 0u;
}

static DWORD WINAPI thread_xip_enter_fn(LPVOID p)
{
  worker_args *a = (worker_args *)p;
  a->res = os_mtd_xip_enter(a->mtd, &a->view, OS_DEADLINE_MS(2000));
  return 0u;
}

static DWORD WINAPI thread_xip_exit_fn(LPVOID p)
{
  worker_args *a = (worker_args *)p;
  a->res = os_mtd_xip_exit(a->mtd);
  return 0u;
}

static DWORD WINAPI thread_write_fn(LPVOID p)
{
  worker_args *a = (worker_args *)p;
  a->res = os_mtd_write(a->mtd, 0u, a->buf, sizeof(a->buf),
                        OS_DEADLINE_MS(2000));
  return 0u;
}

static DWORD WINAPI thread_close_fn(LPVOID p)
{
  worker_args *a = (worker_args *)p;
  a->res = os_mtd_close(a->mtd, OS_DEADLINE_MS(2000));
  return 0u;
}

static bool wait_active_ops_at_least(os_mtd_port *port,
                                     uint32_t target,
                                     uint32_t timeout_ms)
{
  os_typed_dev_sync *sync =
    (os_typed_dev_sync *)(uintptr_t)port->sync_storage;
  os_typed_session *session = &sync->session;
  uint32_t elapsed = 0u;
  while (elapsed < timeout_ms)
    {
      irqstate_t flags = spin_lock_irqsave(&session->lock);
      uint32_t cur = session->active_ops;
      spin_unlock_irqrestore(&session->lock, flags);
      if (cur >= target)
        {
          return true;
        }
      Sleep(2u);
      elapsed += 2u;
    }
  return false;
}

/* Test 4: Multithreaded concurrency:
 * Indirect read in flight -> xip_enter queues to drain -> write queues behind
 * xip_enter -> read completes -> xip_enter wins and immediately wakes queued
 * write with OS_BUSY (not OS_CANCELLED!).
 */
static int test_concurrent_drain_and_waiter_busy_wakeup(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  worker_args rd_args;
  worker_args xip_args;
  worker_args wr_args;
  HANDLE h_rd;
  HANDLE h_xip;
  HANDLE h_wr;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);

  g_ospi_mtd_hw.read_entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.read_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.read_entered_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.read_release_ev != NULL);
  g_ospi_mtd_hw.stall_read = true;

  memset(&rd_args, 0, sizeof(rd_args));
  memset(&xip_args, 0, sizeof(xip_args));
  memset(&wr_args, 0, sizeof(wr_args));
  rd_args.mtd = mtd;
  xip_args.mtd = mtd;
  wr_args.mtd = mtd;
  memset(wr_args.buf, 0x55u, sizeof(wr_args.buf));

  /* 1. Start stalled Indirect read */
  h_rd = CreateThread(NULL, 0u, thread_read_fn, &rd_args, 0u, NULL);
  TEST_CHECK(h_rd != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.read_entered_ev, 2000u) ==
             WAIT_OBJECT_0);

  /* 2. Queue xip_enter behind read */
  h_xip = CreateThread(NULL, 0u, thread_xip_enter_fn, &xip_args, 0u, NULL);
  TEST_CHECK(h_xip != NULL);
  TEST_CHECK(wait_active_ops_at_least(g_ospi_mtd_hw.port, 2u, 1000u));
  Sleep(20u); /* Allow xip_enter to link onto wait_head */

  /* 3. Queue write behind xip_enter */
  h_wr = CreateThread(NULL, 0u, thread_write_fn, &wr_args, 0u, NULL);
  TEST_CHECK(h_wr != NULL);
  TEST_CHECK(wait_active_ops_at_least(g_ospi_mtd_hw.port, 3u, 1000u));
  Sleep(20u); /* Allow write to link onto wait_head behind xip_enter */

  TEST_CHECK(g_ospi_mtd_hw.xip_enter_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.write_calls == 0u);

  /* 4. Release read -> xip_enter drains & enters XIP -> write wakes OS_BUSY */
  SetEvent(g_ospi_mtd_hw.read_release_ev);

  TEST_CHECK(WaitForSingleObject(h_rd, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(h_xip, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(h_wr, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_rd);
  CloseHandle(h_xip);
  CloseHandle(h_wr);

  TEST_CHECK(rd_args.res.code == OS_OK);
  TEST_CHECK(xip_args.res.code == OS_OK);
  TEST_CHECK(xip_args.view.base == g_flash_ospi);
  TEST_CHECK(wr_args.res.code == OS_BUSY);
  TEST_CHECK(g_ospi_mtd_hw.write_calls == 0u);
  TEST_CHECK(mtd_state_xip_active(mtd));

  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200)).code == OS_OK);
  teardown_test_platform();
  return 0;
}

/* Test 5: os_mtd_close() while XIP active MUST NOT call abort(),
 * must automatically call xip_exit() BEFORE close(), and reopen starts clean.
 */
static int test_close_while_xip_active_no_abort_and_auto_exit(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd mtd2 = OS_MTD_INVALID;
  os_mtd_xip_view view;
  uint8_t rd[16];

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(mtd_state_xip_active(mtd));

  mock_trace_clear(&g_ospi_mtd_hw);
  g_ospi_mtd_hw.abort_calls = 0u;
  g_ospi_mtd_hw.xip_exit_calls = 0u;
  g_ospi_mtd_hw.close_calls = 0u;

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200)).code == OS_OK);

  TEST_CHECK(g_ospi_mtd_hw.abort_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.close_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.trace_len == 2u);
  TEST_CHECK(g_ospi_mtd_hw.trace[0] == EV_XIP_EXIT);
  TEST_CHECK(g_ospi_mtd_hw.trace[1] == EV_CLOSE);

  /* Re-open via path and verify clean Indirect state */
  TEST_CHECK(os_mtd_open_path("/dev/typed/ospi0", &mtd2).code == OS_OK);
  TEST_CHECK(mtd2.v != mtd.v);
  TEST_CHECK(!mtd_state_xip_active(mtd2));
  TEST_CHECK(os_mtd_read(mtd2, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);

  TEST_CHECK(os_mtd_close(mtd2, OS_DEADLINE_MS(200)).code == OS_OK);
  teardown_test_platform();
  return 0;
}

/* Test 6: os_mtd_close() while xip_enter is in-flight/stalled:
 * must NOT call abort(), must wait for active_ops == 0 drain,
 * then automatically call xip_exit() followed by close().
 */
static int test_close_while_xip_enter_in_flight_drains_then_auto_exit(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd mtd2 = OS_MTD_INVALID;
  worker_args xip_args;
  worker_args cls_args;
  uint8_t rd[16];
  HANDLE h_xip;
  HANDLE h_cls;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);

  g_ospi_mtd_hw.xip_enter_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.xip_enter_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_enter_started_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_enter_release_ev != NULL);
  g_ospi_mtd_hw.stall_xip_enter = true;

  mock_trace_clear(&g_ospi_mtd_hw);
  memset(&xip_args, 0, sizeof(xip_args));
  memset(&cls_args, 0, sizeof(cls_args));
  xip_args.mtd = mtd;
  cls_args.mtd = mtd;

  /* 1. Start stalled xip_enter */
  h_xip = CreateThread(NULL, 0u, thread_xip_enter_fn, &xip_args, 0u, NULL);
  TEST_CHECK(h_xip != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.xip_enter_started_ev, 2000u) ==
             WAIT_OBJECT_0);

  /* 2. Start close while xip_enter is in flight */
  h_cls = CreateThread(NULL, 0u, thread_close_fn, &cls_args, 0u, NULL);
  TEST_CHECK(h_cls != NULL);
  Sleep(30u);

  /* Close must still be waiting for active_ops == 0, and MUST NOT call abort */
  TEST_CHECK(WaitForSingleObject(h_cls, 0u) == WAIT_TIMEOUT);
  TEST_CHECK(g_ospi_mtd_hw.abort_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.close_calls == 0u);
  /* New ops blocked by closing state */
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(50)).code ==
             OS_NOT_FOUND);

  /* 3. Release xip_enter -> finishes -> close auto-exits XIP and closes */
  SetEvent(g_ospi_mtd_hw.xip_enter_release_ev);

  TEST_CHECK(WaitForSingleObject(h_xip, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(h_cls, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_xip);
  CloseHandle(h_cls);

  TEST_CHECK(xip_args.res.code == OS_OK);
  TEST_CHECK(cls_args.res.code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.abort_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.close_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.trace_len == 3u);
  TEST_CHECK(g_ospi_mtd_hw.trace[0] == EV_XIP_ENTER);
  TEST_CHECK(g_ospi_mtd_hw.trace[1] == EV_XIP_EXIT);
  TEST_CHECK(g_ospi_mtd_hw.trace[2] == EV_CLOSE);

  /* Re-open works cleanly */
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd2).code == OS_OK);
  TEST_CHECK(!mtd_state_xip_active(mtd2));
  TEST_CHECK(os_mtd_read(mtd2, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(os_mtd_close(mtd2, OS_DEADLINE_MS(100)).code == OS_OK);

  teardown_test_platform();
  return 0;
}

/* Test 7: os_mtd_close() during Indirect read (non-XIP) STILL invokes abort()
 * and does NOT invoke xip_exit().
 */
static int test_close_during_indirect_read_calls_abort(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  worker_args rd_args;
  HANDLE h_rd;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);

  g_ospi_mtd_hw.read_entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.read_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.read_entered_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.read_release_ev != NULL);
  g_ospi_mtd_hw.stall_read_until_abort = true;

  mock_trace_clear(&g_ospi_mtd_hw);
  memset(&rd_args, 0, sizeof(rd_args));
  rd_args.mtd = mtd;

  h_rd = CreateThread(NULL, 0u, thread_read_fn, &rd_args, 0u, NULL);
  TEST_CHECK(h_rd != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.read_entered_ev, 2000u) ==
             WAIT_OBJECT_0);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(2000)).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(h_rd, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_rd);

  TEST_CHECK(rd_args.res.code == OS_CANCELLED);
  TEST_CHECK(g_ospi_mtd_hw.abort_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.close_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.trace_len == 2u);
  TEST_CHECK(g_ospi_mtd_hw.trace[0] == EV_ABORT);
  TEST_CHECK(g_ospi_mtd_hw.trace[1] == EV_CLOSE);

  teardown_test_platform();
  return 0;
}

/* Test 8: Two threads concurrently call os_mtd_xip_exit():
 * first executes backend xip_exit, second waits and returns idempotent OS_OK;
 * backend xip_exit is invoked strictly once.
 */
static int test_concurrent_double_xip_exit(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd_xip_view view;
  worker_args exit1_args;
  worker_args exit2_args;
  uint8_t rd[16];
  HANDLE h_exit1;
  HANDLE h_exit2;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);

  g_ospi_mtd_hw.xip_exit_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.xip_exit_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_started_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_release_ev != NULL);
  g_ospi_mtd_hw.stall_xip_exit = true;
  g_ospi_mtd_hw.xip_exit_calls = 0u;

  memset(&exit1_args, 0, sizeof(exit1_args));
  memset(&exit2_args, 0, sizeof(exit2_args));
  exit1_args.mtd = mtd;
  exit2_args.mtd = mtd;

  /* 1. Thread 1 enters backend xip_exit and stalls */
  h_exit1 = CreateThread(NULL, 0u, thread_xip_exit_fn, &exit1_args, 0u, NULL);
  TEST_CHECK(h_exit1 != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.xip_exit_started_ev, 2000u) ==
             WAIT_OBJECT_0);

  /* 2. Thread 2 concurrently calls os_mtd_xip_exit and queues behind Thread 1 */
  h_exit2 = CreateThread(NULL, 0u, thread_xip_exit_fn, &exit2_args, 0u, NULL);
  TEST_CHECK(h_exit2 != NULL);
  TEST_CHECK(wait_active_ops_at_least(g_ospi_mtd_hw.port, 2u, 1000u));
  Sleep(20u);

  TEST_CHECK(WaitForSingleObject(h_exit2, 0u) == WAIT_TIMEOUT);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);

  /* Indirect read must immediately return OS_BUSY during xip_exiting */
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_INFINITE).code ==
             OS_BUSY);

  /* 3. Release Thread 1 -> both complete OS_OK, backend called strictly once */
  SetEvent(g_ospi_mtd_hw.xip_exit_release_ev);

  TEST_CHECK(WaitForSingleObject(h_exit1, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(h_exit2, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_exit1);
  CloseHandle(h_exit2);

  TEST_CHECK(exit1_args.res.code == OS_OK);
  TEST_CHECK(exit2_args.res.code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);
  TEST_CHECK(!mtd_state_xip_active(mtd));
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(100)).code == OS_OK);
  teardown_test_platform();
  return 0;
}

/* Test 9: Concurrent race between os_mtd_xip_enter() and os_mtd_xip_exit():
 * 9A) xip_exit arrives during in-flight xip_enter -> queues as XIP_EXIT,
 *     survives xip_enter wakeup filter, and cleanly exits XIP afterwards.
 * 9B) xip_enter arrives during in-flight xip_exit -> immediately returns
 *     OS_BUSY without queuing, then succeeds once xip_exit finishes.
 */
static int test_concurrent_xip_enter_and_xip_exit_race(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd_xip_view view;
  worker_args enter_args;
  worker_args exit_args;
  uint8_t wr[16];
  uint8_t rd[16];
  HANDLE h_enter;
  HANDLE h_exit;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);

  /* --- 9A: xip_exit arrives while xip_enter is in-flight --- */
  g_ospi_mtd_hw.xip_enter_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.xip_enter_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_enter_started_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_enter_release_ev != NULL);
  g_ospi_mtd_hw.stall_xip_enter = true;

  mock_trace_clear(&g_ospi_mtd_hw);
  memset(&enter_args, 0, sizeof(enter_args));
  memset(&exit_args, 0, sizeof(exit_args));
  enter_args.mtd = mtd;
  exit_args.mtd = mtd;

  h_enter = CreateThread(NULL, 0u, thread_xip_enter_fn, &enter_args, 0u, NULL);
  TEST_CHECK(h_enter != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.xip_enter_started_ev, 2000u) ==
             WAIT_OBJECT_0);

  h_exit = CreateThread(NULL, 0u, thread_xip_exit_fn, &exit_args, 0u, NULL);
  TEST_CHECK(h_exit != NULL);
  TEST_CHECK(wait_active_ops_at_least(g_ospi_mtd_hw.port, 2u, 1000u));
  Sleep(20u);

  /* Indirect write during xip_entering must immediately fail OS_BUSY */
  memset(wr, 0x77u, sizeof(wr));
  TEST_CHECK(os_mtd_write(mtd, 0u, wr, sizeof(wr), OS_DEADLINE_INFINITE).code ==
             OS_BUSY);

  SetEvent(g_ospi_mtd_hw.xip_enter_release_ev);
  TEST_CHECK(WaitForSingleObject(h_enter, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(h_exit, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_enter);
  CloseHandle(h_exit);

  TEST_CHECK(enter_args.res.code == OS_OK);
  TEST_CHECK(exit_args.res.code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.trace_len == 2u);
  TEST_CHECK(g_ospi_mtd_hw.trace[0] == EV_XIP_ENTER);
  TEST_CHECK(g_ospi_mtd_hw.trace[1] == EV_XIP_EXIT);
  TEST_CHECK(!mtd_state_xip_active(mtd));
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);

  /* --- 9B: xip_enter arrives while xip_exit is in-flight --- */
  g_ospi_mtd_hw.stall_xip_enter = false;
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);

  g_ospi_mtd_hw.xip_exit_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.xip_exit_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_started_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_release_ev != NULL);
  g_ospi_mtd_hw.stall_xip_exit = true;

  memset(&exit_args, 0, sizeof(exit_args));
  exit_args.mtd = mtd;
  h_exit = CreateThread(NULL, 0u, thread_xip_exit_fn, &exit_args, 0u, NULL);
  TEST_CHECK(h_exit != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.xip_exit_started_ev, 2000u) ==
             WAIT_OBJECT_0);

  /* Concurrent xip_enter during xip_exiting must immediately return OS_BUSY */
  memset(&view, 0xEE, sizeof(view));
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_INFINITE).code ==
             OS_BUSY);
  TEST_CHECK(view.base == NULL && view.bus_addr == 0u &&
             view.size_bytes == 0u && !view.executable);

  SetEvent(g_ospi_mtd_hw.xip_exit_release_ev);
  TEST_CHECK(WaitForSingleObject(h_exit, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_exit);
  TEST_CHECK(exit_args.res.code == OS_OK);
  TEST_CHECK(!mtd_state_xip_active(mtd));

  /* Re-entering XIP after xip_exit finishes works cleanly */
  g_ospi_mtd_hw.stall_xip_exit = false;
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(100)).code == OS_OK);
  teardown_test_platform();
  return 0;
}

/* Test 10: os_mtd_close() while xip_exit is stalled/in-flight:
 * must NOT call abort(), must wait for active_ops == 0 drain,
 * must NOT invoke xip_exit() a second time once already exited,
 * and then directly call close().
 */
static int test_close_while_xip_exit_in_flight_drains_without_double_exit(void)
{
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd mtd2 = OS_MTD_INVALID;
  os_mtd_xip_view view;
  worker_args exit_args;
  worker_args cls_args;
  uint8_t rd[16];
  HANDLE h_exit;
  HANDLE h_cls;

  TEST_CHECK(boot_test_platform() == 0);
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd).code == OS_OK);
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);

  g_ospi_mtd_hw.xip_exit_started_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_ospi_mtd_hw.xip_exit_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_started_ev != NULL);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_release_ev != NULL);
  g_ospi_mtd_hw.stall_xip_exit = true;

  mock_trace_clear(&g_ospi_mtd_hw);
  g_ospi_mtd_hw.abort_calls = 0u;
  g_ospi_mtd_hw.xip_exit_calls = 0u;
  g_ospi_mtd_hw.close_calls = 0u;

  memset(&exit_args, 0, sizeof(exit_args));
  memset(&cls_args, 0, sizeof(cls_args));
  exit_args.mtd = mtd;
  cls_args.mtd = mtd;

  /* 1. Start stalled xip_exit */
  h_exit = CreateThread(NULL, 0u, thread_xip_exit_fn, &exit_args, 0u, NULL);
  TEST_CHECK(h_exit != NULL);
  TEST_CHECK(WaitForSingleObject(g_ospi_mtd_hw.xip_exit_started_ev, 2000u) ==
             WAIT_OBJECT_0);

  /* 2. Start close while xip_exiting == true */
  h_cls = CreateThread(NULL, 0u, thread_close_fn, &cls_args, 0u, NULL);
  TEST_CHECK(h_cls != NULL);
  Sleep(30u);

  /* Close must wait for active_ops == 0, NEVER call abort or close yet */
  TEST_CHECK(WaitForSingleObject(h_cls, 0u) == WAIT_TIMEOUT);
  TEST_CHECK(g_ospi_mtd_hw.abort_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.close_calls == 0u);

  /* 3. Release xip_exit -> close drains and directly calls close() */
  SetEvent(g_ospi_mtd_hw.xip_exit_release_ev);

  TEST_CHECK(WaitForSingleObject(h_exit, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(h_cls, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_exit);
  CloseHandle(h_cls);

  TEST_CHECK(exit_args.res.code == OS_OK);
  TEST_CHECK(cls_args.res.code == OS_OK);
  TEST_CHECK(g_ospi_mtd_hw.abort_calls == 0u);
  TEST_CHECK(g_ospi_mtd_hw.xip_exit_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.close_calls == 1u);
  TEST_CHECK(g_ospi_mtd_hw.trace_len == 2u);
  TEST_CHECK(g_ospi_mtd_hw.trace[0] == EV_XIP_EXIT);
  TEST_CHECK(g_ospi_mtd_hw.trace[1] == EV_CLOSE);

  /* Re-open works cleanly */
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd2).code == OS_OK);
  TEST_CHECK(!mtd_state_xip_active(mtd2));
  TEST_CHECK(os_mtd_read(mtd2, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_OK);
  TEST_CHECK(os_mtd_close(mtd2, OS_DEADLINE_MS(100)).code == OS_OK);

  teardown_test_platform();
  return 0;
}

/* Test 11: os_mtd_open_device & os_mtd_get_state */
static int test_mtd_open_device_and_get_state(void)
{
  const os_device_desc *ospi_dev;
  os_device_desc wrong_dev;
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd mtd2 = OS_MTD_INVALID;
  os_mtd_state st;
  os_mtd_xip_view view;
  uint8_t wr[32];
  uint8_t rd[32];

  TEST_CHECK(boot_test_platform() == 0);
  ospi_dev = g_ospi_mtd_hw.port->dev;
  TEST_CHECK(ospi_dev != NULL);

  TEST_CHECK(os_mtd_open_device(NULL, &mtd).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(mtd.v == 0u);
  TEST_CHECK(os_mtd_open_device(ospi_dev, NULL).code == OS_INVALID_ARGUMENT);
  memset(&wrong_dev, 0, sizeof(wrong_dev));
  wrong_dev.family = OS_FAMILY_SPI;
  wrong_dev.state = OS_DEVICE_STATE_READY;
  TEST_CHECK(os_mtd_open_device(&wrong_dev, &mtd).code == OS_TYPE_MISMATCH);
  TEST_CHECK(mtd.v == 0u);
  TEST_CHECK(os_mtd_get_state(OS_MTD_INVALID, &st).code == OS_NOT_FOUND);

  TEST_CHECK(os_mtd_open_device(ospi_dev, &mtd).code == OS_OK);
  TEST_CHECK(mtd.v != 0u);
  TEST_CHECK(os_mtd_open_device(ospi_dev, &mtd2).code == OS_BUSY);
  TEST_CHECK(mtd2.v == 0u);
  TEST_CHECK(os_mtd_get_state(mtd, NULL).code == OS_INVALID_ARGUMENT);

  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_OK);
  TEST_CHECK(!st.xip_active);
  TEST_CHECK(st.read_bytes == 0u && st.write_bytes == 0u &&
             st.erase_bytes == 0u && st.error_count == 0u);

  memset(wr, 0x3Cu, sizeof(wr));
  TEST_CHECK(os_mtd_erase(mtd, 0u, MOCK_SECTOR_SIZE,
                          OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_mtd_write(mtd, 0u, wr, sizeof(wr),
                          OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd),
                         OS_DEADLINE_MS(200)).code == OS_OK);

  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_OK);
  TEST_CHECK(!st.xip_active);
  TEST_CHECK(st.erase_bytes == MOCK_SECTOR_SIZE);
  TEST_CHECK(st.write_bytes == sizeof(wr));
  TEST_CHECK(st.read_bytes == sizeof(rd));
  TEST_CHECK(st.error_count == 0u);

  /* Failed xip_enter increments error_count */
  g_ospi_mtd_hw.fail_next_xip_enter = true;
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code ==
             OS_IO_ERROR);
  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_OK);
  TEST_CHECK(!st.xip_active && st.error_count == 1u);

  /* Successful xip_enter sets xip_active=true; exit clears it */
  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_OK);
  TEST_CHECK(st.xip_active);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_OK);
  TEST_CHECK(!st.xip_active);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_NOT_FOUND);

  /* Re-open resets counters cleanly */
  TEST_CHECK(os_mtd_open_device(ospi_dev, &mtd2).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd2, &st).code == OS_OK);
  TEST_CHECK(!st.xip_active);
  TEST_CHECK(st.read_bytes == 0u && st.write_bytes == 0u &&
             st.erase_bytes == 0u && st.error_count == 0u);
  TEST_CHECK(os_mtd_close(mtd2, OS_DEADLINE_MS(200)).code == OS_OK);

  teardown_test_platform();
  return 0;
}

/* =========================================================================
 * Wave 4A Regression Tests: [T-W4-MTD-1], [T-W4-MTD-2], fifo_gate fault/baton
 * =========================================================================
 */

typedef struct w4_mtd_hw
{
  os_mtd_backend base;
  os_mtd_port   *port;
  uint32_t       get_info_calls;
  uint32_t       abort_calls;
  bool           fail_open_nodomain;
  bool           fail_info_nodomain;
  bool           fail_read_nodomain;
  bool           fail_write_nodomain;
  bool           fail_erase_nodomain;
  bool           fail_xip_enter_nodomain;
  bool           fail_xip_exit_nodomain;
  bool           stall_read;
  HANDLE         read_entered_ev;
  HANDLE         read_release_ev;
  uint8_t        xip_buf[64];
} w4_mtd_hw;

static os_result w4_mtd_open(os_mtd_backend *base)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  if (hw->fail_open_nodomain)
    {
      hw->fail_open_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x11u };
    }
  return OS_RESULT_OK;
}

static void w4_mtd_abort(os_mtd_backend *base)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  __atomic_fetch_add(&hw->abort_calls, 1u, __ATOMIC_RELAXED);
  if (hw->read_release_ev != NULL)
    {
      SetEvent(hw->read_release_ev);
    }
}

static os_result w4_mtd_get_info(os_mtd_backend *base, os_mtd_info *out)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  __atomic_fetch_add(&hw->get_info_calls, 1u, __ATOMIC_RELAXED);
  if (hw->fail_info_nodomain)
    {
      hw->fail_info_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x22u };
    }
  out->total_bytes = MOCK_FLASH_BYTES;
  out->erase_size = MOCK_SECTOR_SIZE;
  out->page_size = MOCK_PAGE_SIZE;
  out->jedec_id = UINT32_C(0x00EF4020);
  out->xip_base = MOCK_XIP_BUS;
  out->caps = (uint32_t)OS_MTD_CAP_XIP;
  return OS_RESULT_OK;
}

static os_result w4_mtd_read(os_mtd_backend *base,
                             uint64_t offset,
                             uint8_t *buf,
                             uint32_t len,
                             os_deadline deadline)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  (void)offset;
  (void)deadline;
  if (hw->fail_read_nodomain)
    {
      hw->fail_read_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x33u };
    }
  if (__atomic_load_n(&hw->stall_read, __ATOMIC_ACQUIRE))
    {
      if (hw->read_entered_ev != NULL)
        {
          SetEvent(hw->read_entered_ev);
        }
      if (hw->read_release_ev != NULL)
        {
          (void)WaitForSingleObject(hw->read_release_ev, 5000u);
        }
      if (os_mtd_backend_is_closing(hw->port))
        {
          return (os_result){ OS_CANCELLED, 0u, 0u, 0u };
        }
    }
  memset(buf, 0x5Au, len);
  return OS_RESULT_OK;
}

static os_result w4_mtd_write(os_mtd_backend *base,
                              uint64_t offset,
                              const uint8_t *buf,
                              uint32_t len,
                              os_deadline deadline)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  (void)offset;
  (void)buf;
  (void)len;
  (void)deadline;
  if (hw->fail_write_nodomain)
    {
      hw->fail_write_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x44u };
    }
  return OS_RESULT_OK;
}

static os_result w4_mtd_erase(os_mtd_backend *base,
                              uint64_t offset,
                              uint64_t len,
                              os_deadline deadline)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  (void)offset;
  (void)len;
  (void)deadline;
  if (hw->fail_erase_nodomain)
    {
      hw->fail_erase_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x55u };
    }
  return OS_RESULT_OK;
}

static os_result w4_mtd_xip_enter(os_mtd_backend *base,
                                  os_mtd_xip_view *out,
                                  os_deadline deadline)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  (void)deadline;
  if (hw->fail_xip_enter_nodomain)
    {
      hw->fail_xip_enter_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x66u };
    }
  out->base = hw->xip_buf;
  out->bus_addr = MOCK_XIP_BUS;
  out->size_bytes = sizeof(hw->xip_buf);
  out->executable = true;
  return OS_RESULT_OK;
}

static os_result w4_mtd_xip_exit(os_mtd_backend *base)
{
  w4_mtd_hw *hw = OS_CONTAINER_OF(base, w4_mtd_hw, base);
  if (hw->fail_xip_exit_nodomain)
    {
      hw->fail_xip_exit_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x77u };
    }
  return OS_RESULT_OK;
}

static const os_mtd_backend_ops g_w4_mtd_ops =
{
  .open      = w4_mtd_open,
  .abort     = w4_mtd_abort,
  .get_info  = w4_mtd_get_info,
  .read      = w4_mtd_read,
  .write     = w4_mtd_write,
  .erase     = w4_mtd_erase,
  .xip_enter = w4_mtd_xip_enter,
  .xip_exit  = w4_mtd_xip_exit
};

typedef struct w4_mtd_fault_ctx
{
  os_mtd          mtd;
  bool            do_xip_enter;
  bool            inject_init_enomem;
  bool            inject_wait_err;
  int             wait_err;
  os_deadline     deadline;
  os_result       res;
  uint32_t        worker_hits;
  os_mtd_xip_view view;
} w4_mtd_fault_ctx;

static DWORD WINAPI w4_mtd_fault_worker(LPVOID arg)
{
  w4_mtd_fault_ctx *ctx = (w4_mtd_fault_ctx *)arg;
  uint8_t buf[16];

  host_fault_inject_reset();
  if (ctx->inject_init_enomem)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
    }
  if (ctx->inject_wait_err)
    {
      host_fault_inject_sem_wait_err(ctx->wait_err, 1u);
    }

  if (ctx->do_xip_enter)
    {
      ctx->res = os_mtd_xip_enter(ctx->mtd, &ctx->view, ctx->deadline);
    }
  else
    {
      ctx->res = os_mtd_read(ctx->mtd, 0u, buf, sizeof(buf), ctx->deadline);
    }

  ctx->worker_hits = ctx->inject_init_enomem
                       ? host_fault_inject_sem_init_hits()
                       : host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return 0u;
}

typedef struct w4_mtd_stress_ctx
{
  os_mtd       mtd;
  os_mtd_port *port;
  uint32_t     kind;
  bool         stop;
} w4_mtd_stress_ctx;

static DWORD WINAPI w4_mtd_stress_worker(LPVOID arg)
{
  w4_mtd_stress_ctx *ctx = (w4_mtd_stress_ctx *)arg;
  uint8_t buf[16];
  os_mtd_xip_view view;

  memset(buf, 0x33u, sizeof(buf));
  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (ctx->kind == 0u)
        {
          (void)os_mtd_read(ctx->mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(20));
        }
      else if (ctx->kind == 1u)
        {
          (void)os_mtd_write(ctx->mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(20));
          (void)os_mtd_erase(ctx->mtd, 0u, MOCK_SECTOR_SIZE, OS_DEADLINE_MS(20));
        }
      else if (ctx->kind == 2u)
        {
          if (os_mtd_xip_enter(ctx->mtd, &view, OS_DEADLINE_MS(20)).code == OS_OK)
            {
              (void)os_mtd_xip_exit(ctx->mtd);
            }
        }
      else
        {
          (void)os_mtd_backend_is_closing(ctx->port);
        }
    }
  return 0u;
}

/* [T-W4-MTD-1] Concurrent read/write/erase + xip_enter/exit + is_closing vs
 * os_mtd_family_reset, plus busy re-registration rejection.
 */
static int test_mtd_concurrent_io_xip_and_family_reset(void)
{
  static os_mtd_dev mdev;
  static os_mtd_family_config_t fcfg;
  static os_device_desc dev;
  static w4_mtd_hw hw;
  uint32_t iter;

  for (iter = 0u; iter < 16u; iter++)
    {
      os_mtd mtd = OS_MTD_INVALID;
      w4_mtd_stress_ctx sctx[4];
      HANDLE th[4];
      uint32_t k;

      os_mtd_family_reset();
      memset(&mdev, 0, sizeof(mdev));
      memset(&fcfg, 0, sizeof(fcfg));
      memset(&dev, 0, sizeof(dev));
      memset(&hw, 0, sizeof(hw));

      dev.name = "mtd_w4_stress";
      dev.family = OS_FAMILY_MTD;
      dev.state = OS_DEVICE_STATE_READY;
      dev.runtime = (uint8_t *)&mdev;
      dev.family_config = (uint8_t *)&fcfg;
      hw.base.ops = &g_w4_mtd_ops;
      TEST_CHECK(os_mtd_register_device(&dev, &hw.base).code == OS_OK);
      hw.port = hw.base.owner;
      TEST_CHECK(hw.port != NULL);

      /* Idle re-registration succeeds; active-session re-registration fails */
      TEST_CHECK(os_mtd_register_device(&dev, &hw.base).code == OS_OK &&
                 hw.base.owner == hw.port);
      TEST_CHECK(os_mtd_open_device(&dev, &mtd).code == OS_OK);
      TEST_CHECK(os_mtd_register_device(&dev, &hw.base).code == OS_BUSY);

      for (k = 0u; k < 4u; k++)
        {
          sctx[k].mtd = mtd;
          sctx[k].port = hw.port;
          sctx[k].kind = k;
          sctx[k].stop = false;
          th[k] = CreateThread(NULL, 0u, w4_mtd_stress_worker, &sctx[k], 0u, NULL);
          TEST_CHECK(th[k] != NULL);
        }

      Sleep(2u);
      os_mtd_family_reset();
      TEST_CHECK(!os_mtd_backend_is_closing(hw.port));

      for (k = 0u; k < 4u; k++)
        {
          __atomic_store_n(&sctx[k].stop, true, __ATOMIC_RELEASE);
          TEST_CHECK(WaitForSingleObject(th[k], 2000u) == WAIT_OBJECT_0);
          CloseHandle(th[k]);
        }
    }

  os_mtd_family_reset();
  return 0;
}

/* [T-W4-MTD-2] All backend errors normalize to OS_DOMAIN_STORAGE; open()
 * caches immutable geometry without calling ops->get_info() again.
 */
static int test_mtd_domain_norm_and_cached_geometry(void)
{
  static os_mtd_dev mdev;
  static os_mtd_family_config_t fcfg;
  static os_device_desc dev;
  static w4_mtd_hw hw;
  os_mtd mtd = OS_MTD_INVALID;
  os_mtd_info info;
  os_mtd_xip_view view;
  uint8_t buf[16];
  os_result res;

  os_mtd_family_reset();
  memset(&mdev, 0, sizeof(mdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  dev.name = "mtd_w4_norm";
  dev.family = OS_FAMILY_MTD;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&mdev;
  dev.family_config = (uint8_t *)&fcfg;
  hw.base.ops = &g_w4_mtd_ops;
  TEST_CHECK(os_mtd_register_device(&dev, &hw.base).code == OS_OK);
  hw.port = hw.base.owner;
  TEST_CHECK(hw.port != NULL);

  hw.fail_open_nodomain = true;
  res = os_mtd_open_device(&dev, &mtd);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x11u && mtd.v == 0u);

  hw.fail_info_nodomain = true;
  res = os_mtd_open_device(&dev, &mtd);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x22u && mtd.v == 0u);

  hw.get_info_calls = 0u;
  TEST_CHECK(os_mtd_open_device(&dev, &mtd).code == OS_OK);
  TEST_CHECK(hw.get_info_calls == 1u);

  /* Subsequent get_info/read/write/erase/xip must NOT call ops->get_info() */
  memset(buf, 0xAAu, sizeof(buf));
  TEST_CHECK(os_mtd_get_info(mtd, &info).code == OS_OK);
  TEST_CHECK(info.total_bytes == MOCK_FLASH_BYTES &&
             info.erase_size == MOCK_SECTOR_SIZE &&
             info.page_size == MOCK_PAGE_SIZE);
  TEST_CHECK(os_mtd_read(mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_mtd_write(mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_mtd_erase(mtd, 0u, MOCK_SECTOR_SIZE, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.get_info_calls == 1u);

  hw.fail_read_nodomain = true;
  res = os_mtd_read(mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x33u);

  hw.fail_write_nodomain = true;
  res = os_mtd_write(mtd, 0u, buf, sizeof(buf), OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x44u);

  hw.fail_erase_nodomain = true;
  res = os_mtd_erase(mtd, 0u, MOCK_SECTOR_SIZE, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x55u);

  hw.fail_xip_enter_nodomain = true;
  res = os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x66u);

  TEST_CHECK(os_mtd_xip_enter(mtd, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_mtd_get_info(mtd, &info).code == OS_OK);
  hw.fail_xip_exit_nodomain = true;
  res = os_mtd_xip_exit(mtd);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x77u);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(hw.get_info_calls == 1u);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(100)).code == OS_OK);
  os_mtd_family_reset();
  return 0;
}

/* [W4A] fifo_gate TLS fault injection (-ENOMEM / -ECANCELED) inside real
 * blocked worker threads (asserting worker_hits > 0) + XIP timeout vs baton race.
 */
static int test_mtd_fifo_gate_xip_timeout_baton_and_fault_inject(void)
{
  static os_mtd_dev mdev;
  static os_mtd_family_config_t fcfg;
  static os_device_desc dev;
  static w4_mtd_hw hw;
  os_mtd mtd = OS_MTD_INVALID;
  worker_args holder;
  w4_mtd_fault_ctx fctx;
  HANDLE h_hold;
  HANDLE h_wait;
  uint8_t buf[16];
  uint32_t iter;

  os_mtd_family_reset();
  memset(&mdev, 0, sizeof(mdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  dev.name = "mtd_w4_gate";
  dev.family = OS_FAMILY_MTD;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&mdev;
  dev.family_config = (uint8_t *)&fcfg;
  hw.base.ops = &g_w4_mtd_ops;
  hw.read_entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.read_release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hw.read_entered_ev != NULL && hw.read_release_ev != NULL);

  TEST_CHECK(os_mtd_register_device(&dev, &hw.base).code == OS_OK);
  hw.port = hw.base.owner;
  TEST_CHECK(hw.port != NULL);
  TEST_CHECK(os_mtd_open_device(&dev, &mtd).code == OS_OK);

  /* Hold io_gate in worker thread */
  __atomic_store_n(&hw.stall_read, true, __ATOMIC_RELEASE);
  memset(&holder, 0, sizeof(holder));
  holder.mtd = mtd;
  h_hold = CreateThread(NULL, 0u, thread_read_fn, &holder, 0u, NULL);
  TEST_CHECK(h_hold != NULL);
  TEST_CHECK(WaitForSingleObject(hw.read_entered_ev, 2000u) == WAIT_OBJECT_0);

  /* 1) Contended fifo_gate nxsem_init -> -ENOMEM in blocked worker */
  memset(&fctx, 0, sizeof(fctx));
  fctx.mtd = mtd;
  fctx.do_xip_enter = true;
  fctx.inject_init_enomem = true;
  fctx.deadline = OS_DEADLINE_MS(500);
  h_wait = CreateThread(NULL, 0u, w4_mtd_fault_worker, &fctx, 0u, NULL);
  TEST_CHECK(h_wait != NULL);
  TEST_CHECK(WaitForSingleObject(h_wait, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_wait);
  TEST_CHECK(fctx.worker_hits > 0u);
  TEST_CHECK(fctx.res.code == OS_NO_MEMORY &&
             fctx.res.domain == OS_DOMAIN_STORAGE);

  /* 2) Contended fifo_gate nxsem_wait -> -ECANCELED in blocked worker */
  memset(&fctx, 0, sizeof(fctx));
  fctx.mtd = mtd;
  fctx.do_xip_enter = true;
  fctx.inject_wait_err = true;
  fctx.wait_err = -ECANCELED;
  fctx.deadline = OS_DEADLINE_MS(500);
  h_wait = CreateThread(NULL, 0u, w4_mtd_fault_worker, &fctx, 0u, NULL);
  TEST_CHECK(h_wait != NULL);
  TEST_CHECK(WaitForSingleObject(h_wait, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_wait);
  TEST_CHECK(fctx.worker_hits > 0u);
  TEST_CHECK(fctx.res.code == OS_IO_ERROR &&
             fctx.res.domain == OS_DOMAIN_STORAGE);

  SetEvent(hw.read_release_ev);
  TEST_CHECK(WaitForSingleObject(h_hold, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_hold);
  TEST_CHECK(holder.res.code == OS_OK);

  /* 3) XIP enter timeout colliding with baton-pass handoff */
  {
    uint32_t baton_timeout_hits = 0u;
    for (iter = 0u; iter < 16u; iter++)
      {
        ResetEvent(hw.read_entered_ev);
        ResetEvent(hw.read_release_ev);
        __atomic_store_n(&hw.stall_read, true, __ATOMIC_RELEASE);
        memset(&holder, 0, sizeof(holder));
        holder.mtd = mtd;
        h_hold = CreateThread(NULL, 0u, thread_read_fn, &holder, 0u, NULL);
        TEST_CHECK(h_hold != NULL);
        TEST_CHECK(WaitForSingleObject(hw.read_entered_ev, 2000u) == WAIT_OBJECT_0);

        memset(&fctx, 0, sizeof(fctx));
        fctx.mtd = mtd;
        fctx.do_xip_enter = true;
        fctx.inject_wait_err = ((iter & 1u) == 0u);
        fctx.wait_err = -ETIMEDOUT;
        fctx.deadline = fctx.inject_wait_err
                          ? OS_DEADLINE_MS(500)
                          : OS_DEADLINE_MS(2);
        h_wait = CreateThread(NULL, 0u, w4_mtd_fault_worker, &fctx, 0u, NULL);
        TEST_CHECK(h_wait != NULL);
        if ((iter & 3u) == 0u)
          {
            (void)wait_active_ops_at_least(hw.port, 2u, 20u);
          }
        SetEvent(hw.read_release_ev);

        TEST_CHECK(WaitForSingleObject(h_hold, 2000u) == WAIT_OBJECT_0);
        TEST_CHECK(WaitForSingleObject(h_wait, 2000u) == WAIT_OBJECT_0);
        CloseHandle(h_hold);
        CloseHandle(h_wait);
        TEST_CHECK(holder.res.code == OS_OK);
        baton_timeout_hits += fctx.worker_hits;

        if (fctx.res.code == OS_OK)
          {
            TEST_CHECK(mtd_state_xip_active(mtd));
            TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
          }
        else
          {
            TEST_CHECK(fctx.res.code == OS_TIMEOUT &&
                       fctx.res.domain == OS_DOMAIN_STORAGE);
            TEST_CHECK(!mtd_state_xip_active(mtd));
          }

        /* Gate must never leak */
        __atomic_store_n(&hw.stall_read, false, __ATOMIC_RELEASE);
        TEST_CHECK(os_mtd_read(mtd, 0u, buf, sizeof(buf),
                               OS_DEADLINE_MS(100)).code == OS_OK);
      }
    TEST_CHECK(baton_timeout_hits > 0u);
  }

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200)).code == OS_OK);
  os_mtd_family_reset();
  CloseHandle(hw.read_entered_ev);
  CloseHandle(hw.read_release_ev);
  return 0;
}

typedef struct gb_mtd_reg_ctx
{
  const os_device_desc *dev;
  os_mtd_backend       *hw;
  volatile bool        *started;
  os_mtd_port          *ret;
} gb_mtd_reg_ctx;

static DWORD WINAPI gb_mtd_reg_worker(LPVOID arg)
{
  gb_mtd_reg_ctx *ctx = (gb_mtd_reg_ctx *)arg;

  __atomic_store_n(ctx->started, true, __ATOMIC_RELEASE);
  ctx->ret = (os_mtd_register_device(ctx->dev, ctx->hw).code == OS_OK)
               ? __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE)
               : NULL;
  return 0u;
}

typedef struct gb_mtd_closing_ctx
{
  const os_mtd_port *port;
  volatile bool      stop;
  volatile uint32_t  worker_iters;
  volatile uint32_t  seen_true;
  volatile uint32_t  seen_false;
} gb_mtd_closing_ctx;

static DWORD WINAPI gb_mtd_is_closing_worker(LPVOID arg)
{
  gb_mtd_closing_ctx *ctx = (gb_mtd_closing_ctx *)arg;
  uint32_t local_iters = 0u;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      if (os_mtd_backend_is_closing(ctx->port))
        {
          __atomic_fetch_add(&ctx->seen_true, 1u, __ATOMIC_RELAXED);
        }
      else
        {
          __atomic_fetch_add(&ctx->seen_false, 1u, __ATOMIC_RELAXED);
        }
      local_iters = __atomic_fetch_add(&ctx->worker_iters, 1u,
                                       __ATOMIC_RELAXED) + 1u;
      if ((local_iters & 255u) == 0u)
        {
          YieldProcessor();
        }
      if ((local_iters & 4095u) == 0u)
        {
          Sleep(0u);
        }
    }
  return 0u;
}

/* [MTD-R2-P3-1] Post-reset os_mtd_register_device() (without memset) must
 * preserve session.lock via core slot_state/lock_initialized so concurrent
 * os_mtd_backend_is_closing() readers never race with spin_lock_init().
 */
static int test_mtd_reregister_preserves_session_lock(void)
{
  static os_mtd_dev s_mdev;
  static os_mtd_family_config_t s_fcfg;
  static os_device_desc s_dev;
  static w4_mtd_hw s_hw;
  os_typed_dev_sync *sync;
  gb_mtd_closing_ctx cctx;
  HANDLE h_close;
  uint8_t buf[16];
  uint32_t iter;

  os_mtd_family_reset();
  memset(&s_mdev, 0, sizeof(s_mdev));
  memset(&s_fcfg, 0, sizeof(s_fcfg));
  memset(&s_dev, 0, sizeof(s_dev));
  memset(&s_hw, 0, sizeof(s_hw));

  s_dev.name = "mtd_gb_lock";
  s_dev.family = OS_FAMILY_MTD;
  s_dev.state = OS_DEVICE_STATE_READY;
  s_dev.runtime = (uint8_t *)&s_mdev;
  s_dev.family_config = (uint8_t *)&s_fcfg;
  s_hw.base.ops = &g_w4_mtd_ops;
  sync = (os_typed_dev_sync *)(uintptr_t)s_mdev.port.sync_storage;

  TEST_CHECK(!os_typed_dev_is_ready_acq(&sync->slot_state));

  TEST_CHECK(os_mtd_register_device(&s_dev, &s_hw.base).code == OS_OK);
  s_hw.port = s_hw.base.owner;
  TEST_CHECK(s_hw.port == &s_mdev.port);
  TEST_CHECK(os_typed_dev_is_ready_acq(&sync->slot_state));

  /* Post-reset without memset clears pre-initialized fields, keeps lock */
  os_mtd_family_reset();
  TEST_CHECK(!os_typed_dev_is_ready_acq(&sync->slot_state));
  TEST_CHECK(s_mdev.port.dev == NULL && s_mdev.port.hw == NULL);
  TEST_CHECK(s_hw.base.owner == NULL);

  /* 1) Deterministic lock reuse check: holding session.lock across re-register
   *    MUST block os_mtd_register_device() instead of tearing the lock via
   *    spin_lock_init().
   */
  {
    volatile bool started = false;
    gb_mtd_reg_ctx rctx;
    HANDLE h_reg;
    DWORD mid_wait = WAIT_FAILED;
    bool did_start = false;
    irqstate_t flags;

    memset(&rctx, 0, sizeof(rctx));
    rctx.dev = &s_dev;
    rctx.hw = &s_hw.base;
    rctx.started = &started;

    flags = spin_lock_irqsave(&sync->session.lock);
    h_reg = CreateThread(NULL, 0u, gb_mtd_reg_worker, &rctx, 0u, NULL);
    if (h_reg != NULL)
      {
        for (iter = 0u; iter < 500u &&
             !__atomic_load_n(&started, __ATOMIC_ACQUIRE); iter++)
          {
            Sleep(1u);
          }
        did_start = __atomic_load_n(&started, __ATOMIC_ACQUIRE);
        if (did_start)
          {
            mid_wait = WaitForSingleObject(h_reg, 25u);
          }
      }
    spin_unlock_irqrestore(&sync->session.lock, flags);

    TEST_CHECK(h_reg != NULL);
    TEST_CHECK(WaitForSingleObject(h_reg, 2000u) == WAIT_OBJECT_0);
    CloseHandle(h_reg);
    TEST_CHECK(did_start);
    TEST_CHECK(mid_wait == WAIT_TIMEOUT);
    TEST_CHECK(rctx.ret == &s_mdev.port);
    TEST_CHECK(os_typed_dev_is_ready_acq(&sync->slot_state));
    os_mtd_family_reset();
    TEST_CHECK(!os_typed_dev_is_ready_acq(&sync->slot_state));
  }

  /* 2) Continuous concurrent os_mtd_backend_is_closing() across 48 cycles */
  memset(&cctx, 0, sizeof(cctx));
  cctx.port = &s_mdev.port;
  h_close = CreateThread(NULL, 0u, gb_mtd_is_closing_worker, &cctx, 0u, NULL);
  TEST_CHECK(h_close != NULL);

  while (__atomic_load_n(&cctx.worker_iters, __ATOMIC_ACQUIRE) == 0u)
    {
      Sleep(0u);
    }

  for (iter = 0u; iter < 48u; iter++)
    {
      os_mtd mtd = OS_MTD_INVALID;

      TEST_CHECK(os_mtd_register_device(&s_dev, &s_hw.base).code == OS_OK);
      s_hw.port = s_hw.base.owner;
      TEST_CHECK(s_hw.port == &s_mdev.port);

      if ((iter & 3u) == 0u)
        {
          TEST_CHECK(os_mtd_open_device(&s_dev, &mtd).code == OS_OK);
          TEST_CHECK(os_mtd_read(mtd, 0u, buf, sizeof(buf),
                                 OS_DEADLINE_MS(200u)).code == OS_OK);
          if ((iter & 7u) == 0u)
            {
              TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200u)).code == OS_OK);
            }
        }

      if ((iter & 7u) == 0u)
        {
          uint32_t before = __atomic_load_n(&cctx.worker_iters, __ATOMIC_RELAXED);
          while (__atomic_load_n(&cctx.worker_iters, __ATOMIC_RELAXED) == before)
            {
              Sleep(0u);
            }
        }

      os_mtd_family_reset();
      TEST_CHECK(!os_typed_dev_is_ready_acq(&sync->slot_state));
    }

  __atomic_store_n(&cctx.stop, true, __ATOMIC_RELEASE);
  TEST_CHECK(WaitForSingleObject(h_close, 2000u) == WAIT_OBJECT_0);
  CloseHandle(h_close);

  TEST_CHECK(__atomic_load_n(&cctx.worker_iters, __ATOMIC_ACQUIRE) > 0u);
  TEST_CHECK(!os_typed_dev_is_ready_acq(&sync->slot_state));
  return 0;
}

typedef struct v3_mtd_mock
{
  os_mtd_backend base;
  bool           fail_xip_exit;
  bool           xip_active;
  uint32_t       close_calls;
  uint32_t       xip_exit_calls;
} v3_mtd_mock;

static os_result v3_mtd_open(os_mtd_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static void v3_mtd_close(os_mtd_backend *hw)
{
  v3_mtd_mock *m = OS_CONTAINER_OF(hw, v3_mtd_mock, base);
  m->close_calls++;
}

static os_result v3_mtd_get_info(os_mtd_backend *hw, os_mtd_info *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  out->total_bytes = 4096u;
  out->erase_size = 4096u;
  out->page_size = 256u;
  out->xip_base = (uintptr_t)0x90000000u;
  out->caps = OS_MTD_CAP_XIP;
  return OS_RESULT_OK;
}

static os_result v3_mtd_read(os_mtd_backend *hw, uint64_t off, uint8_t *buf,
                             uint32_t len, os_deadline dl)
{
  (void)hw;
  (void)off;
  (void)dl;
  memset(buf, 0x5A, len);
  return OS_RESULT_OK;
}

static os_result v3_mtd_write(os_mtd_backend *hw, uint64_t off,
                              const uint8_t *buf, uint32_t len, os_deadline dl)
{
  (void)hw;
  (void)off;
  (void)buf;
  (void)len;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result v3_mtd_erase(os_mtd_backend *hw, uint64_t off, uint64_t len,
                              os_deadline dl)
{
  (void)hw;
  (void)off;
  (void)len;
  (void)dl;
  return OS_RESULT_OK;
}

static os_result v3_mtd_xip_enter(os_mtd_backend *hw, os_mtd_xip_view *out,
                                  os_deadline dl)
{
  v3_mtd_mock *m = OS_CONTAINER_OF(hw, v3_mtd_mock, base);
  (void)dl;
  m->xip_active = true;
  out->base = (const uint8_t *)(uintptr_t)0x90000000u;
  out->size_bytes = 4096u;
  out->executable = false;
  return OS_RESULT_OK;
}

static os_result v3_mtd_xip_exit(os_mtd_backend *hw)
{
  v3_mtd_mock *m = OS_CONTAINER_OF(hw, v3_mtd_mock, base);
  m->xip_exit_calls++;
  if (m->fail_xip_exit)
    {
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0x33u };
    }
  m->xip_active = false;
  return OS_RESULT_OK;
}

static int test_v3_mtd_xip_exit_fail_and_guards(void)
{
  static const os_mtd_backend_ops k_ops =
  {
    .open      = v3_mtd_open,
    .close     = v3_mtd_close,
    .get_info  = v3_mtd_get_info,
    .read      = v3_mtd_read,
    .write     = v3_mtd_write,
    .erase     = v3_mtd_erase,
    .xip_enter = v3_mtd_xip_enter,
    .xip_exit  = v3_mtd_xip_exit
  };
  os_mtd_backend_ops half_xip = k_ops;
  os_mtd_dev mdev1;
  os_mtd_dev mdev2;
  os_mtd_family_config_t fcfg;
  os_device_desc dev1;
  os_device_desc dev2;
  v3_mtd_mock hw;
  os_mtd h = OS_MTD_INVALID;
  os_mtd_xip_view view;
  os_mtd_state st;
  os_result res;

  os_mtd_family_reset();
  memset(&mdev1, 0, sizeof(mdev1));
  memset(&mdev2, 0, sizeof(mdev2));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev1, 0, sizeof(dev1));
  memset(&dev2, 0, sizeof(dev2));
  memset(&hw, 0, sizeof(hw));

  dev1.name = "v3_mtd1";
  dev1.family = OS_FAMILY_MTD;
  dev1.state = OS_DEVICE_STATE_READY;
  dev1.runtime = (uint8_t *)&mdev1;
  dev1.family_config = (uint8_t *)&fcfg;
  dev2 = dev1;
  dev2.name = "v3_mtd2";
  dev2.runtime = (uint8_t *)&mdev2;

  /* Unpaired xip_enter/xip_exit and non-zero fcfg.flags rejected (C3-P2-5) */
  half_xip.xip_exit = NULL;
  hw.base.ops = &half_xip;
  TEST_CHECK(os_mtd_register_device(&dev1, &hw.base).code == OS_INVALID_ARGUMENT);
  hw.base.ops = &k_ops;
  fcfg.flags = 1u;
  TEST_CHECK(os_mtd_register_device(&dev1, &hw.base).code == OS_INVALID_ARGUMENT);
  fcfg.flags = 0u;

  /* Duplicate hw->owner bind rejected with OS_BUSY */
  TEST_CHECK(os_mtd_register_device(&dev1, &hw.base).code == OS_OK);
  TEST_CHECK(os_mtd_register_device(&dev2, &hw.base).code == OS_BUSY);

  /* P0-2: xip_exit failure during close keeps XIP active, cancels close, skips hw->close */
  TEST_CHECK(os_mtd_open_device(&dev1, &h).code == OS_OK);
  TEST_CHECK(os_mtd_xip_enter(h, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  hw.fail_xip_exit = true;
  res = os_mtd_close(h, OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_STORAGE &&
             res.detail == 0x33u);
  TEST_CHECK(hw.close_calls == 0u);
  TEST_CHECK(os_mtd_get_state(h, &st).code == OS_OK && st.xip_active);

  /* Retry close succeeds once xip_exit clears */
  hw.fail_xip_exit = false;
  TEST_CHECK(os_mtd_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(hw.close_calls == 1u && !hw.xip_active);

  /* P0-2 + C-Q1: reset skips hw->close when xip_exit fails, retains hw->owner,
   * and latches sticky quarantine rejecting re-registration.
   */
  TEST_CHECK(os_mtd_open_device(&dev1, &h).code == OS_OK);
  TEST_CHECK(os_mtd_xip_enter(h, &view, OS_DEADLINE_MS(100)).code == OS_OK);
  hw.fail_xip_exit = true;
  os_mtd_family_reset();
  TEST_CHECK(hw.close_calls == 1u);
  TEST_CHECK(hw.base.owner == &mdev1.port);
  TEST_CHECK(os_mtd_register_device(&dev1, &hw.base).code == OS_BUSY);
  TEST_CHECK(os_mtd_register_device(&dev2, &hw.base).code == OS_BUSY);
  return 0;
}

int main(void)
{
  if (test_non_xip_backend_unsupported() != 0)
    {
      return 1;
    }

  if (test_xip_normal_lifecycle_and_immediate_busy() != 0)
    {
      return 1;
    }

  if (test_xip_failure_rollback_and_exit_retry() != 0)
    {
      return 1;
    }

  if (test_concurrent_drain_and_waiter_busy_wakeup() != 0)
    {
      return 1;
    }

  if (test_close_while_xip_active_no_abort_and_auto_exit() != 0)
    {
      return 1;
    }

  if (test_close_while_xip_enter_in_flight_drains_then_auto_exit() != 0)
    {
      return 1;
    }

  if (test_close_during_indirect_read_calls_abort() != 0)
    {
      return 1;
    }

  if (test_concurrent_double_xip_exit() != 0)
    {
      return 1;
    }

  if (test_concurrent_xip_enter_and_xip_exit_race() != 0)
    {
      return 1;
    }

  if (test_close_while_xip_exit_in_flight_drains_without_double_exit() != 0)
    {
      return 1;
    }

  if (test_mtd_open_device_and_get_state() != 0)
    {
      return 1;
    }

  if (test_mtd_concurrent_io_xip_and_family_reset() != 0)
    {
      return 1;
    }

  if (test_mtd_domain_norm_and_cached_geometry() != 0)
    {
      return 1;
    }

  if (test_mtd_fifo_gate_xip_timeout_baton_and_fault_inject() != 0)
    {
      return 1;
    }

  if (test_mtd_reregister_preserves_session_lock() != 0)
    {
      return 1;
    }

  if (test_v3_mtd_xip_exit_fail_and_guards() != 0)
    {
      return 1;
    }

  printf("typed_mtd_xip: ALL 16 TESTS PASSED\n");
  return 0;
}
