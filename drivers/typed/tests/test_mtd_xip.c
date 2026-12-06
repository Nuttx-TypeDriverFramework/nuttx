#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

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
  g_spi_mtd_hw.port = os_mtd_backend_register(dev, &g_spi_mtd_hw.base);
  return g_spi_mtd_hw.port != NULL
         ? OS_RESULT_OK
         : os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_STORAGE, 0u, 0u);
}

static os_result mock_xip_probe(const os_device_desc *dev,
                                const struct mock_mtd_drv_cfg *cfg)
{
  (void)cfg;
  g_ospi_mtd_hw.base.ops = &g_xip_ops;
  g_ospi_mtd_hw.supports_xip = true;
  g_ospi_mtd_hw.port = os_mtd_backend_register(dev, &g_ospi_mtd_hw.base);
  return g_ospi_mtd_hw.port != NULL
         ? OS_RESULT_OK
         : os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_STORAGE, 0u, 0u);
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
    sizeof(uint32_t), NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_mtd_fam_fields[] =
{
  { "flags", OS_DTB_FIELD_U32, offsetof(os_mtd_family_config_t, flags),
    sizeof(uint32_t), NULL, 0u, 0u, 0u }
};

static const os_driver_entry g_drivers[] =
{
  {
    "mock,spi-mtd", &g_mock_spi_mtd_driver, g_mtd_hw_fields, 1u, NULL, 0u, 0u
  },
  {
    "mock,ospi-mtd", &g_mock_ospi_mtd_driver, g_mtd_hw_fields, 1u, NULL, 0u, 0u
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
    .dev_capacity = 2u,
    .reset = os_mtd_family_reset
  }
};

static os_alias_entry g_aliases[] =
{
  { "spi_flash", OS_FAMILY_MTD, false, NULL },
  { "ospi_flash", OS_FAMILY_MTD, false, NULL }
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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);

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
  TEST_CHECK(g_ospi_mtd_hw.port->xip_active);
  TEST_CHECK(os_mtd_read(mtd, 0u, rd, sizeof(rd), OS_DEADLINE_MS(100)).code ==
             OS_BUSY);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);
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
  os_typed_session *session =
    (os_typed_session *)(uintptr_t)port->sync_storage;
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
  TEST_CHECK(g_ospi_mtd_hw.port->xip_active);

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
  TEST_CHECK(g_ospi_mtd_hw.port->xip_active);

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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);

  /* Re-open via path and verify clean Indirect state */
  TEST_CHECK(os_mtd_open_path("/dev/typed/ospi0", &mtd2).code == OS_OK);
  TEST_CHECK(mtd2.v != mtd.v);
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);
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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);

  /* Re-open works cleanly */
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd2).code == OS_OK);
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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);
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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);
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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);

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
  TEST_CHECK(!g_ospi_mtd_hw.port->xip_active);

  /* Re-open works cleanly */
  TEST_CHECK(os_mtd_open(&g_alias_ospi, &mtd2).code == OS_OK);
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
  TEST_CHECK(st.open && !st.xip_active);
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
  TEST_CHECK(st.open && !st.xip_active);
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
  TEST_CHECK(st.open && st.xip_active);
  TEST_CHECK(os_mtd_xip_exit(mtd).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_OK);
  TEST_CHECK(st.open && !st.xip_active);

  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd, &st).code == OS_NOT_FOUND);

  /* Re-open resets counters cleanly */
  TEST_CHECK(os_mtd_open_device(ospi_dev, &mtd2).code == OS_OK);
  TEST_CHECK(os_mtd_get_state(mtd2, &st).code == OS_OK);
  TEST_CHECK(st.open && !st.xip_active);
  TEST_CHECK(st.read_bytes == 0u && st.write_bytes == 0u &&
             st.erase_bytes == 0u && st.error_count == 0u);
  TEST_CHECK(os_mtd_close(mtd2, OS_DEADLINE_MS(200)).code == OS_OK);

  teardown_test_platform();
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

  printf("typed_mtd_xip: ALL 11 TESTS PASSED\n");
  return 0;
}
