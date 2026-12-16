#include <nuttx/config.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#endif

#include <drivers/typed/core/internal.h>
#include <drivers/typed/platform/platform_internal.h>
#ifdef CONFIG_OS_DMA
#  include <nuttx/typed/dma.h>
#endif
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t g_failures = 0u;

#define OV_CHECK(cond)                                                     \
  do                                                                       \
    {                                                                      \
      if (!(cond))                                                         \
        {                                                                  \
          fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
          g_failures++;                                                    \
        }                                                                  \
    }                                                                      \
  while (0)

/* =========================================================================
 * Minimal FDT Builder for Base & Overlay DTBs
 * =========================================================================
 */

#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

typedef struct ov_fdt
{
  uint8_t  sblk[12288];
  size_t   slen;
  uint8_t  str[2048];
  size_t   str_len;
  uint32_t crc_sblk_off;
  bool     has_crc;
} ov_fdt;

static void write_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static void write_be64(uint8_t *p, uint64_t v)
{
  write_be32(p, (uint32_t)(v >> 32));
  write_be32(p + 4u, (uint32_t)(v & UINT32_C(0xFFFFFFFF)));
}

static uint32_t crc32_zeroed_slot(const uint8_t *buf, uint32_t total,
                                  uint32_t crc_off)
{
  static const uint8_t zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  crc = os_typed_crc32_ieee_update(crc, buf, crc_off);
  crc = os_typed_crc32_ieee_update(crc, zeros, 4u);
  crc = os_typed_crc32_ieee_update(crc, buf + crc_off + 4u,
                                   total - crc_off - 4u);
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static void fdt_init(ov_fdt *fb)
{
  memset(fb, 0, sizeof(*fb));
}

static void fdt_word(ov_fdt *fb, uint32_t w)
{
  write_be32(fb->sblk + fb->slen, w);
  fb->slen += 4u;
}

static uint32_t fdt_str_off(ov_fdt *fb, const char *s)
{
  size_t off = 0u;
  size_t nlen = strlen(s) + 1u;

  while (off < fb->str_len)
    {
      const char *cur = (const char *)(fb->str + off);
      size_t clen = strlen(cur) + 1u;
      if (strcmp(cur, s) == 0) return (uint32_t)off;
      off += clen;
    }
  memcpy(fb->str + fb->str_len, s, nlen);
  off = fb->str_len;
  fb->str_len += nlen;
  return (uint32_t)off;
}

static void fdt_begin(ov_fdt *fb, const char *name)
{
  size_t nlen = strlen(name) + 1u;
  fdt_word(fb, FDT_BEGIN_NODE);
  memcpy(fb->sblk + fb->slen, name, nlen);
  fb->slen += nlen;
  while ((fb->slen & 3u) != 0u) fb->sblk[fb->slen++] = 0u;
}

static void fdt_end(ov_fdt *fb)
{
  fdt_word(fb, FDT_END_NODE);
}

static void fdt_prop_raw(ov_fdt *fb, const char *name,
                         const uint8_t *data, size_t len)
{
  uint32_t soff = fdt_str_off(fb, name);
  fdt_word(fb, FDT_PROP);
  fdt_word(fb, (uint32_t)len);
  fdt_word(fb, soff);
  if (len > 0u)
    {
      memcpy(fb->sblk + fb->slen, data, len);
      fb->slen += len;
      while ((fb->slen & 3u) != 0u) fb->sblk[fb->slen++] = 0u;
    }
}

static void fdt_prop_u32(ov_fdt *fb, const char *name, uint32_t v)
{
  uint8_t b[4];
  write_be32(b, v);
  fdt_prop_raw(fb, name, b, 4u);
}

static void fdt_prop_u64(ov_fdt *fb, const char *name, uint64_t v)
{
  uint8_t b[8];
  write_be64(b, v);
  fdt_prop_raw(fb, name, b, 8u);
}

static void fdt_prop_str(ov_fdt *fb, const char *name, const char *s)
{
  fdt_prop_raw(fb, name, (const uint8_t *)s, strlen(s) + 1u);
}

static void fdt_prop_empty(ov_fdt *fb, const char *name)
{
  fdt_prop_raw(fb, name, NULL, 0u);
}

static void fdt_prop_crc_slot(ov_fdt *fb)
{
  fb->crc_sblk_off = (uint32_t)(fb->slen + 12u);
  fb->has_crc = true;
  fdt_prop_u32(fb, "crc32", 0u);
}

static uint32_t fdt_finish(ov_fdt *fb, uint8_t *out, size_t cap)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off;
  uint32_t total;

  fdt_word(fb, FDT_END);
  strings_off = struct_off + (uint32_t)fb->slen;
  total = strings_off + (uint32_t)fb->str_len;
  if (total > cap) return 0u;

  memset(out, 0, total);
  write_be32(out + 0x00u, OS_DTB_FDT_MAGIC);
  write_be32(out + 0x04u, total);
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

  if (fb->has_crc)
    {
      uint32_t crc_off = struct_off + fb->crc_sblk_off;
      write_be32(out + crc_off, crc32_zeroed_slot(out, total, crc_off));
    }
  return total;
}

/* =========================================================================
 * Mock Providers (with validate_config / conflicts & resource accounting)
 * =========================================================================
 */

struct ov_clk_cfg
{
  uint32_t id;
};

struct ov_pin_cfg
{
  uint32_t pin;  /* [7:0] port, [15:8] line, [22] exti, [31:23] reserved */
};

struct ov_dma_cfg
{
  uint32_t stream;
  uint32_t request;
};

struct ov_irq_cfg
{
  uint32_t irqn; /* >= 100 simulates chip-internal dispatcher (EXTI/DMA/MDMA/ADC) */
};

static int32_t  g_clk_balance;
static uint32_t g_clk_en_calls;
static uint32_t g_clk_dis_calls;
static int32_t  g_pin_balance;
static int32_t  g_dma_balance;
static bool     g_irq_enabled[128];
static bool     g_irq_attached[128];
static int32_t  g_irq_en_balance;
static uint32_t g_irq_dis_calls;
static uint32_t g_post_boot_calls;
static uint32_t g_fam_reset_calls;

/* Concurrency hooks for testing OVERLAY_VALIDATING and OVERLAY_PROBING */
static volatile int g_val_gate_armed;
static volatile int g_val_gate_entered;
static volatile int g_val_gate_release;

static volatile int g_probe_gate_armed;
static volatile int g_probe_gate_entered;
static volatile int g_probe_gate_release;

static void host_sleep_ms(uint32_t ms)
{
#ifdef _WIN32
  Sleep(ms);
#else
  usleep(ms * 1000u);
#endif
}

static os_result ov_clk_en(const struct ov_clk_cfg *c)
{
  (void)c;
  g_clk_en_calls++;
  g_clk_balance++;
  return OS_RESULT_OK;
}
static os_result ov_clk_dis(const struct ov_clk_cfg *c)
{
  (void)c;
  g_clk_dis_calls++;
  g_clk_balance--;
  return OS_RESULT_OK;
}
static os_result ov_clk_rate(const struct ov_clk_cfg *c, uint64_t *o)
{
  (void)c;
  *o = UINT64_C(100000000);
  return OS_RESULT_OK;
}
static bool ov_clk_val(const struct ov_clk_cfg *c)
{
  return c != NULL && c->id > 0u && c->id < 100u; /* 0 or >= 100: protected/invalid clock */
}
static bool ov_clk_conf(const struct ov_clk_cfg *a, const struct ov_clk_cfg *b)
{
  return a->id == b->id;
}
OS_CLOCK_PROVIDER_VALIDATE(g_ov_clk, struct ov_clk_cfg, ov_clk_en, ov_clk_dis,
                           ov_clk_rate, ov_clk_val);
OS_CLOCK_PROVIDER_EX(g_ov_clk_ex, struct ov_clk_cfg, ov_clk_en, ov_clk_dis,
                     ov_clk_rate, ov_clk_val, ov_clk_conf);

static os_result ov_pin_apply(const struct ov_pin_cfg *c)
{
  (void)c;
  g_pin_balance++;
  return OS_RESULT_OK;
}
static os_result ov_pin_rel(const struct ov_pin_cfg *c)
{
  (void)c;
  g_pin_balance--;
  return OS_RESULT_OK;
}
static bool ov_pin_val(const struct ov_pin_cfg *c)
{
  if (__atomic_load_n(&g_val_gate_armed, __ATOMIC_ACQUIRE))
    {
      __atomic_store_n(&g_val_gate_entered, 1, __ATOMIC_RELEASE);
      while (!__atomic_load_n(&g_val_gate_release, __ATOMIC_ACQUIRE))
        {
          host_sleep_ms(1u);
        }
    }
  return c != NULL && (c->pin & UINT32_C(0xFF800000)) == 0u;
}
static bool ov_pin_conf(const struct ov_pin_cfg *a, const struct ov_pin_cfg *b)
{
  uint32_t pa = a->pin & 0xFFu;
  uint32_t la = (a->pin >> 8u) & 0xFFu;
  bool ea = (a->pin & (UINT32_C(1) << 22u)) != 0u;
  uint32_t pb = b->pin & 0xFFu;
  uint32_t lb = (b->pin >> 8u) & 0xFFu;
  bool eb = (b->pin & (UINT32_C(1) << 22u)) != 0u;
  return (pa == pb && la == lb) || (ea && eb && la == lb);
}
OS_PIN_PROVIDER_EX(g_ov_pin, struct ov_pin_cfg, ov_pin_apply, ov_pin_rel,
                   ov_pin_val, ov_pin_conf);

OS_DMA_PROVIDER_DECLARE(g_ov_dma, struct ov_dma_cfg);
static os_result ov_dma_res(const struct ov_dma_cfg *c, os_dma_token *t)
{
  t->provider = &g_ov_dma.base;
  t->slot = c->stream;
  g_dma_balance++;
  return OS_RESULT_OK;
}
static os_result ov_dma_rel(const os_dma_token *t)
{
  (void)t;
  g_dma_balance--;
  return OS_RESULT_OK;
}
static bool ov_dma_val(const struct ov_dma_cfg *c)
{
  return c != NULL && c->stream < 24u;
}
static bool ov_dma_conf(const struct ov_dma_cfg *a, const struct ov_dma_cfg *b)
{
  return a->stream == b->stream; /* Regardless of request */
}
OS_DMA_PROVIDER_EX(g_ov_dma, struct ov_dma_cfg, ov_dma_res, ov_dma_rel,
                   ov_dma_val, ov_dma_conf);

static os_result ov_irq_en(const struct ov_irq_cfg *c)
{
  if (c == NULL || c->irqn >= 128u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u);
    }
  if (!g_irq_attached[c->irqn])
    {
      return os_typed_res(OS_INVALID_CONTEXT, OS_DOMAIN_PLATFORM, 0u, 0u);
    }
  if (!g_irq_enabled[c->irqn])
    {
      g_irq_enabled[c->irqn] = true;
      g_irq_en_balance++;
    }
  return OS_RESULT_OK;
}
static os_result ov_irq_dis(const struct ov_irq_cfg *c)
{
  g_irq_dis_calls++;
  if (c != NULL && c->irqn < 128u && g_irq_enabled[c->irqn])
    {
      g_irq_enabled[c->irqn] = false;
      g_irq_en_balance--;
    }
  return OS_RESULT_OK;
}
static os_result ov_irq_att(const struct ov_irq_cfg *c, os_irq_listener *l)
{
  if (c == NULL || c->irqn >= 128u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u);
    }
  g_irq_attached[c->irqn] = (l != NULL);
  return OS_RESULT_OK;
}
static bool ov_irq_val(const struct ov_irq_cfg *c)
{
  return c != NULL && c->irqn < 100u; /* >= 100: dispatcher hijack rejected */
}
static bool ov_irq_conf(const struct ov_irq_cfg *a, const struct ov_irq_cfg *b)
{
  return a->irqn == b->irqn;
}
OS_IRQ_PROVIDER_EX(g_ov_irq, struct ov_irq_cfg, ov_irq_en, ov_irq_dis,
                   ov_irq_att, ov_irq_val, ov_irq_conf);

/* =========================================================================
 * Mock Drivers (exclusive MMIO, NO_OVERLAY, 64B align, failing, USB, gate)
 * =========================================================================
 */

struct ov_drv_cfg
{
  uintptr_t              mmio_base;
  const char            *label;
  uint8_t               *storage_buf;
  const os_device_desc  *ref_dev;
  uint32_t               fail_code;
};

typedef struct ov_drv_priv64
{
  _Alignas(64) uint8_t bytes[64];
} ov_drv_priv64;

typedef struct ov_fam_rt64
{
  _Alignas(64) uint8_t bytes[64];
} ov_fam_rt64;

static uint32_t g_probe_calls;

static void ov_dummy_isr(os_irq_listener *self) { (void)self; }
static os_irq_listener g_ov_irq_listener = { .on_irq = ov_dummy_isr };

static uintptr_t ov_drv_mmio(const struct ov_drv_cfg *c)
{
  return c->mmio_base;
}

static os_result ov_drv_probe(const os_device_desc *d, const struct ov_drv_cfg *c)
{
  g_probe_calls++;
  if (__atomic_load_n(&g_probe_gate_armed, __ATOMIC_ACQUIRE))
    {
      __atomic_store_n(&g_probe_gate_entered, 1, __ATOMIC_RELEASE);
      while (!__atomic_load_n(&g_probe_gate_release, __ATOMIC_ACQUIRE))
        {
          host_sleep_ms(1u);
        }
    }
  if (d->drv_priv != 0u && (d->drv_priv % 64u) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, OS_DOMAIN_SPI, 0u, 0u);
    }
  if (d->runtime != NULL && ((uintptr_t)d->runtime % 64u) != 0u)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, OS_DOMAIN_SPI, 0u, 0u);
    }
  if (c != NULL && c->fail_code != 0u)
    {
      return os_typed_res((uint16_t)c->fail_code, OS_DOMAIN_SPI, 0u, 0u);
    }
  if (d->resources != NULL)
    {
      uint32_t irq_idx = 0u;
      uint32_t r;
      for (r = 0u; r < d->resource_count; r++)
        {
          if (d->resources[r].kind == OS_RESOURCE_IRQ)
            {
              OS_TRY(os_device_irq_attach(d, irq_idx, &g_ov_irq_listener));
              irq_idx++;
            }
        }
    }
  return OS_RESULT_OK;
}

OS_DRIVER_WITH_PRIV_EX(g_drv_bus, struct ov_drv_cfg, ov_drv_priv64,
                       ov_drv_probe, 0u, 1u, ov_drv_mmio);
OS_DRIVER_EX(g_drv_alt, struct ov_drv_cfg, ov_drv_probe, 0u, 1u, ov_drv_mmio);
OS_DRIVER(g_drv_shared, struct ov_drv_cfg, ov_drv_probe);
OS_DRIVER_EX(g_drv_no_ov, struct ov_drv_cfg, ov_drv_probe,
             OS_DRIVER_FLAG_NO_OVERLAY, 0u, ov_drv_mmio);
OS_DRIVER_WITH_PRIV_NO_MMIO_EX(g_drv_priv_no_mmio, struct ov_drv_cfg,
                               ov_drv_priv64, ov_drv_probe, 0u, 1u);

static os_result ov_bad_align_probe(const os_device_desc *d, const uint8_t *raw)
{
  (void)d;
  (void)raw;
  return OS_RESULT_OK;
}

static const os_driver g_drv_bad_align =
{
  .name = "drv_bad_align",
  .probe = ov_bad_align_probe,
  .hw_config_size = sizeof(struct ov_drv_cfg),
  .hw_config_align = _Alignof(struct ov_drv_cfg),
  .priv_size = 16u,
  .priv_align = 3u, /* Non-power-of-two -> must trigger OS_ALIGNMENT_ERROR */
  .exclusive_mmio_base = NULL,
  .flags = 0u
};

/* Schema tables */
static const os_dtb_field_desc k_clk_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct ov_clk_cfg, id), 4u, NULL, 0u, 0u, 0u, 0u }
};
static const os_dtb_field_desc k_pin_fields[] =
{
  { "pin", OS_DTB_FIELD_U32, offsetof(struct ov_pin_cfg, pin), 4u, NULL, 0u, 0u, 0u, 0u }
};
static const os_dtb_field_desc k_dma_fields[] =
{
  { "stream", OS_DTB_FIELD_U32, offsetof(struct ov_dma_cfg, stream), 4u, NULL, 0u, 0u, 0u, 0u },
  { "request", OS_DTB_FIELD_U32, offsetof(struct ov_dma_cfg, request), 4u, NULL, 0u, 0u, 0u, 0u }
};
static const os_dtb_field_desc k_irq_fields[] =
{
  { "irqn", OS_DTB_FIELD_U32, offsetof(struct ov_irq_cfg, irqn), 4u, NULL, 0u, 0u, 0u, 0u }
};
static const os_dtb_field_desc k_drv_fields[] =
{
  { "mmio_base", OS_DTB_FIELD_UINTPTR, offsetof(struct ov_drv_cfg, mmio_base), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "label", OS_DTB_FIELD_STR, offsetof(struct ov_drv_cfg, label), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "storage_buf", OS_DTB_FIELD_REF_STORAGE, offsetof(struct ov_drv_cfg, storage_buf), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "ref_dev", OS_DTB_FIELD_REF_NODE, offsetof(struct ov_drv_cfg, ref_dev), sizeof(const os_device_desc *), NULL, 0u, 0u, 0u, 0u },
  { "fail_code", OS_DTB_FIELD_U32, offsetof(struct ov_drv_cfg, fail_code), 4u, NULL, 0u, 0u, 0u, 0u }
};

/* Base boot static pools */
static ov_drv_priv64 g_base_priv_pool[8];
static ov_fam_rt64   g_base_spi_rt[8];
static ov_fam_rt64   g_base_gpio_rt[8];
static os_device_desc g_base_devs[8];
static os_resource    g_base_res[32];
static _Alignas(8) uint8_t g_base_arena[4096];
static _Alignas(64) uint8_t g_base_spool[1024];

/* Memory windows & DMA arenas */
#ifdef CONFIG_OS_DMA
static _Alignas(64) uint8_t g_axi_mem[16384];
#endif
static _Alignas(64) uint8_t g_d3_mem[4096];
static _Alignas(64) uint8_t g_d2_mem[4096];
static _Alignas(64) uint8_t g_ro_mem[4096];
static _Alignas(64) uint8_t g_dyn_mem[4096];

static os_memory_window g_mem_wins[5];
static os_storage_pool_desc g_base_spools[1];

static void fam_reset_cb(void) { g_fam_reset_calls++; }
static void fam_post_boot_cb(void) { g_post_boot_calls++; }

static const os_family_entry k_fams[] =
{
  {
    .name = "spi",
    .family = OS_FAMILY_SPI,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_align = _Alignof(ov_fam_rt64),
    .dev_pool = (uint8_t *)g_base_spi_rt,
    .dev_stride = sizeof(ov_fam_rt64),
    .dev_capacity = 8u,
    .reset = fam_reset_cb,
    .post_boot = fam_post_boot_cb
  },
  {
    .name = "gpio",
    .family = OS_FAMILY_GPIO,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .flags = 0u,
    .dev_align = _Alignof(ov_fam_rt64),
    .dev_pool = (uint8_t *)g_base_gpio_rt,
    .dev_stride = sizeof(ov_fam_rt64),
    .dev_capacity = 8u,
    .reset = fam_reset_cb,
    .post_boot = fam_post_boot_cb
  },
  {
    .name = "usb_dev",
    .family = OS_FAMILY_USB_DEV,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .flags = 0u,
    .dev_align = 0u,
    .dev_pool = NULL,
    .dev_stride = 0u,
    .dev_capacity = 0u,
    .reset = NULL,
    .post_boot = NULL
  },
  {
    .name = "usb_serial",
    .family = OS_FAMILY_USB_SERIAL,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .flags = 0u,
    .dev_align = 0u,
    .dev_pool = NULL,
    .dev_stride = 0u,
    .dev_capacity = 0u,
    .reset = NULL,
    .post_boot = NULL
  }
};

static const os_driver_entry k_drvs[] =
{
  { .compatible = "test,bus",        .driver = &g_drv_bus,       .hw_fields = k_drv_fields, .hw_field_count = 5u, .priv_pool = (uint8_t *)g_base_priv_pool, .priv_pool_cap = 8u, .priv_stride = sizeof(ov_drv_priv64), .family = OS_FAMILY_SPI },
  { .compatible = "test,gpio",       .driver = &g_drv_alt,       .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_GPIO },
  { .compatible = "test,usb_dev",    .driver = &g_drv_alt,       .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_USB_DEV },
  { .compatible = "test,usb_serial", .driver = &g_drv_shared,    .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_USB_SERIAL },
  { .compatible = "test,alt",        .driver = &g_drv_alt,       .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_NONE },
  { .compatible = "test,shared",     .driver = &g_drv_shared,    .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_NONE },
  { .compatible = "test,no-ov",      .driver = &g_drv_no_ov,     .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_NONE },
  { .compatible = "test,bad-align",  .driver = &g_drv_bad_align, .hw_fields = k_drv_fields, .hw_field_count = 5u, .family = OS_FAMILY_NONE }
};

static const os_provider_entry k_provs[] =
{
  { "ov_clk", &g_ov_clk.base, k_clk_fields, 1u },
  { "ov_pin", &g_ov_pin.base, k_pin_fields, 1u },
  { "ov_dma", &g_ov_dma.base, k_dma_fields, 2u },
  { "ov_irq", &g_ov_irq.base, k_irq_fields, 1u }
};

static os_alias_entry g_base_aliases[4];

static const uint8_t k_fp_v1[OS_DTB_FINGERPRINT_BYTES] =
{
  0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u,
  0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u,
  0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u,
  0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u
};

static const uint8_t k_fp_v2[OS_DTB_FINGERPRINT_BYTES] =
{
  0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu, 0x01u, 0x02u,
  0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu, 0x01u, 0x02u,
  0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu, 0x01u, 0x02u,
  0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu, 0x01u, 0x02u
};

static const uint8_t k_clock_hash[OS_DTB_CLOCK_HASH_BYTES] =
{
  0xC0u, 0xC1u, 0xC2u, 0xC3u, 0xC4u, 0xC5u, 0xC6u, 0xC7u,
  0xC8u, 0xC9u, 0xCAu, 0xCBu, 0xCCu, 0xCDu, 0xCEu, 0xCFu,
  0xD0u, 0xD1u, 0xD2u, 0xD3u, 0xD4u, 0xD5u, 0xD6u, 0xD7u,
  0xD8u, 0xD9u, 0xDAu, 0xDBu, 0xDCu, 0xDDu, 0xDEu, 0xDFu
};

static os_platform_boot_desc g_boot_desc;

static void init_windows_and_desc(const uint8_t fp[OS_DTB_FINGERPRINT_BYTES])
{
#ifdef CONFIG_OS_DMA
  g_mem_wins[0] = (os_memory_window){ "AXI_SRAM", (uintptr_t)g_axi_mem, (uintptr_t)g_axi_mem, sizeof(g_axi_mem), 0xFFu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u };
#else
  /* In !CONFIG_OS_DMA mode, cover the entire host virtual space for HOST_RAM
   * so os_typed_zalloc_aligned() falls inside the explicit window, while
   * D3_SRAM4 covers only g_d3_mem so heap pointers fall outside D3_SRAM4.
   */
  g_mem_wins[0] = (os_memory_window){ "HOST_RAM", (uintptr_t)0x1000u, (uintptr_t)0x1000u, (size_t)(UINTPTR_MAX - (uintptr_t)0x2000u), 0xFFu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 0u };
#endif
  g_mem_wins[1] = (os_memory_window){ "D3_SRAM4", (uintptr_t)g_d3_mem, (uintptr_t)g_d3_mem, sizeof(g_d3_mem), 0xFFu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u };
  g_mem_wins[2] = (os_memory_window){ "D2_SRAM", (uintptr_t)g_d2_mem, (uintptr_t)g_d2_mem, sizeof(g_d2_mem), 0xFFu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u };
  g_mem_wins[3] = (os_memory_window){ "ITCM_RO", (uintptr_t)g_ro_mem, (uintptr_t)g_ro_mem, sizeof(g_ro_mem), 0xFFu, OS_MEMORY_ACCESS_READ, OS_CACHE_POLICY_NONE, 32u };
  g_mem_wins[4] = (os_memory_window){ "D2_DYNAMIC", (uintptr_t)g_dyn_mem, (uintptr_t)g_dyn_mem, sizeof(g_dyn_mem), 0xFFu, OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u };

  g_base_spools[0] = (os_storage_pool_desc){ "base_sp", NULL, g_base_spool, sizeof(g_base_spool), 64u, 0xFFu, OS_FAMILY_NONE };

  g_base_aliases[0] = (os_alias_entry){ .alias = "base_spi",    .family = OS_FAMILY_SPI,  .optional = false, .target = NULL, .compatible = NULL };
  g_base_aliases[1] = (os_alias_entry){ .alias = "opt_gpio",    .family = OS_FAMILY_GPIO, .optional = true,  .target = NULL, .compatible = NULL };
  g_base_aliases[2] = (os_alias_entry){ .alias = "opt_custom",  .family = OS_FAMILY_NONE, .optional = true,  .target = NULL, .compatible = "test,shared" };
  g_base_aliases[3] = (os_alias_entry){ .alias = "opt_spi_aux", .family = OS_FAMILY_SPI,  .optional = true,  .target = NULL, .compatible = NULL };

  memset(&g_boot_desc, 0, sizeof(g_boot_desc));
  g_boot_desc.drivers             = k_drvs;
  g_boot_desc.driver_count        = (uint32_t)(sizeof(k_drvs) / sizeof(k_drvs[0]));
  g_boot_desc.providers           = k_provs;
  g_boot_desc.provider_count      = (uint32_t)(sizeof(k_provs) / sizeof(k_provs[0]));
  g_boot_desc.families            = k_fams;
  g_boot_desc.family_count        = (uint32_t)(sizeof(k_fams) / sizeof(k_fams[0]));
  g_boot_desc.storage_pools       = g_base_spools;
  g_boot_desc.storage_pool_count  = 1u;
  g_boot_desc.memory_windows      = g_mem_wins;
  g_boot_desc.memory_window_count = 5u;
  g_boot_desc.devices             = g_base_devs;
  g_boot_desc.device_capacity     = 8u;
  g_boot_desc.resource_pool       = g_base_res;
  g_boot_desc.resource_capacity   = 32u;
  g_boot_desc.config_arena        = g_base_arena;
  g_boot_desc.config_arena_bytes  = sizeof(g_base_arena);
  g_boot_desc.aliases             = g_base_aliases;
  g_boot_desc.alias_count         = 4u;
  g_boot_desc.system_clock_hz     = UINT64_C(480000000);
  memcpy(g_boot_desc.expected_fingerprint, fp, OS_DTB_FINGERPRINT_BYTES);
}

#ifdef CONFIG_OS_DMA
static void setup_dma_topology(void)
{
  static const os_dma_heap_desc k_heaps[2] =
  {
    {
      .name         = "axi_heap",
      .cpu_base     = (uintptr_t)g_axi_mem,
      .dma_base     = (uintptr_t)g_axi_mem,
      .size         = sizeof(g_axi_mem),
      .master_mask  = 0xFFu,
      .preference   = OS_DMA_HEAP_ONCHIP_FAST,
      .use_krn_heap = true
    },
    {
      .name         = "d3_heap",
      .cpu_base     = (uintptr_t)g_d3_mem,
      .dma_base     = (uintptr_t)g_d3_mem,
      .size         = sizeof(g_d3_mem),
      .master_mask  = 0xFFu,
      .preference   = OS_DMA_HEAP_ONCHIP_DEDICATED,
      .use_krn_heap = false
    }
  };
  os_memory_topology topo;
  os_dma_reset();
  memset(&topo, 0, sizeof(topo));
  topo.windows      = g_mem_wins;
  topo.window_count = 5u;
  topo.heaps        = k_heaps;
  topo.heap_count   = 2u;
  OV_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
}
#endif

/* Helpers to emit FDT resources & device configs */
static void fdt_add_providers(ov_fdt *fb)
{
  fdt_begin(fb, "providers");
  fdt_prop_u32(fb, "count", 4u);

  fdt_begin(fb, "ov_clk");
  fdt_prop_u32(fb, "phandle", 1u);
  fdt_prop_str(fb, "symbol", "ov_clk");
  fdt_prop_u32(fb, "kind", OS_RESOURCE_CLOCK);
  fdt_end(fb);

  fdt_begin(fb, "ov_pin");
  fdt_prop_u32(fb, "phandle", 2u);
  fdt_prop_str(fb, "symbol", "ov_pin");
  fdt_prop_u32(fb, "kind", OS_RESOURCE_PIN);
  fdt_end(fb);

  fdt_begin(fb, "ov_dma");
  fdt_prop_u32(fb, "phandle", 3u);
  fdt_prop_str(fb, "symbol", "ov_dma");
  fdt_prop_u32(fb, "kind", OS_RESOURCE_DMA);
  fdt_end(fb);

  fdt_begin(fb, "ov_irq");
  fdt_prop_u32(fb, "phandle", 4u);
  fdt_prop_str(fb, "symbol", "ov_irq");
  fdt_prop_u32(fb, "kind", OS_RESOURCE_IRQ);
  fdt_end(fb);

  fdt_end(fb);
}

static void fdt_add_res_clk(ov_fdt *fb, uint32_t idx, uint32_t id)
{
  char nm[16];
  snprintf(nm, sizeof(nm), "item-%u", idx);
  fdt_begin(fb, nm);
  fdt_prop_u32(fb, "provider", 1u);
  fdt_prop_u32(fb, "kind", OS_RESOURCE_CLOCK);
  fdt_begin(fb, "config");
  fdt_prop_u32(fb, "id", id);
  fdt_end(fb);
  fdt_end(fb);
}

static void fdt_add_res_pin(ov_fdt *fb, uint32_t idx, uint32_t pin)
{
  char nm[16];
  snprintf(nm, sizeof(nm), "item-%u", idx);
  fdt_begin(fb, nm);
  fdt_prop_u32(fb, "provider", 2u);
  fdt_prop_u32(fb, "kind", OS_RESOURCE_PIN);
  fdt_begin(fb, "config");
  fdt_prop_u32(fb, "pin", pin);
  fdt_end(fb);
  fdt_end(fb);
}

static void fdt_add_res_dma(ov_fdt *fb, uint32_t idx, uint32_t stream, uint32_t req)
{
  char nm[16];
  snprintf(nm, sizeof(nm), "item-%u", idx);
  fdt_begin(fb, nm);
  fdt_prop_u32(fb, "provider", 3u);
  fdt_prop_u32(fb, "kind", OS_RESOURCE_DMA);
  fdt_begin(fb, "config");
  fdt_prop_u32(fb, "stream", stream);
  fdt_prop_u32(fb, "request", req);
  fdt_end(fb);
  fdt_end(fb);
}

static void fdt_add_res_irq(ov_fdt *fb, uint32_t idx, uint32_t irqn)
{
  char nm[16];
  snprintf(nm, sizeof(nm), "item-%u", idx);
  fdt_begin(fb, nm);
  fdt_prop_u32(fb, "provider", 4u);
  fdt_prop_u32(fb, "kind", OS_RESOURCE_IRQ);
  fdt_begin(fb, "config");
  fdt_prop_u32(fb, "irqn", irqn);
  fdt_end(fb);
  fdt_end(fb);
}

static void fdt_add_hw_cfg(ov_fdt *fb, uintptr_t mmio, const char *label,
                           const char *storage_domain, uint32_t storage_bytes,
                           uint32_t storage_align, uint32_t ref_ph,
                           uint32_t fail_code)
{
  fdt_begin(fb, "hw-config");
  fdt_prop_u64(fb, "mmio_base", (uint64_t)mmio);
  fdt_prop_str(fb, "label", label);
  if (storage_bytes > 0u)
    {
      fdt_begin(fb, "storage_buf");
      fdt_prop_str(fb, "storage-name", "ov_buf");
      fdt_prop_u32(fb, "bytes", storage_bytes);
      fdt_prop_u32(fb, "align", storage_align);
      if (storage_domain != NULL)
        {
          fdt_prop_str(fb, "memory-domain", storage_domain);
        }
      fdt_end(fb);
    }
  else
    {
      fdt_prop_empty(fb, "storage_buf");
    }
  if (ref_ph != 0u)
    {
      fdt_prop_u32(fb, "ref_dev", ref_ph);
    }
  else
    {
      fdt_prop_empty(fb, "ref_dev");
    }
  fdt_prop_u32(fb, "fail_code", fail_code);
  fdt_end(fb);
}

/* Build standard base DTB with:
 *   - spi1 (READY, session-parked, mmio=0x40013000, pin=PA5, dma=stream0, irq=35)
 *   - gpio_btn (READY, non-parked, pin=PB1|EXTI)
 *   - usb0 (READY, family=usb_dev, mmio=0x40040000)
 *   - broken0 (FAILED during base probe, mmio=0x40009999, pin=PC9, dma=stream9, irq=50)
 */
static uint32_t build_base_dtb(uint8_t *out, size_t cap,
                               const uint8_t fp[OS_DTB_FINGERPRINT_BYTES],
                               bool with_clock_hash)
{
  ov_fdt fb;
  fdt_init(&fb);
  fdt_begin(&fb, "");
  fdt_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fdt_prop_crc_slot(&fb);
  fdt_prop_raw(&fb, "firmware-fingerprint", fp, OS_DTB_FINGERPRINT_BYTES);
  if (with_clock_hash)
    {
      fdt_prop_raw(&fb, "clock-hash", k_clock_hash, OS_DTB_CLOCK_HASH_BYTES);
    }
  fdt_prop_str(&fb, "board", "test-h7-board");
  fdt_prop_str(&fb, "part", "stm32h723zg");
  fdt_prop_str(&fb, "architecture", "arm-cortex-m7");
  fdt_prop_str(&fb, "compatible", "ics,test-h7-board");

  fdt_begin(&fb, "chosen");
  fdt_end(&fb);

  fdt_begin(&fb, "aliases");
  fdt_prop_str(&fb, "base_spi", "spi1");
  fdt_end(&fb);

  fdt_add_providers(&fb);

  fdt_begin(&fb, "devices");
  fdt_prop_u32(&fb, "count", 4u);

  /* spi1 (READY, session-parked, holds pin PA5, dma stream 0, irq 35, mmio 0x40013000) */
  fdt_begin(&fb, "spi1");
  fdt_prop_u32(&fb, "phandle", 10u);
  fdt_prop_str(&fb, "compatible", "test,bus");
  fdt_prop_str(&fb, "family", "spi");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 4u);
  fdt_add_res_clk(&fb, 0u, 1u);
  fdt_add_res_pin(&fb, 1u, (0u | (5u << 8u))); /* PA5 */
  fdt_add_res_dma(&fb, 2u, 0u, 37u);           /* Stream 0 */
  fdt_add_res_irq(&fb, 3u, 35u);               /* IRQn 35 */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, UINT32_C(0x40013000), "base_spi1", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb);

  /* gpio_btn (READY, non-parked, PB1 with EXTI bit 22) */
  fdt_begin(&fb, "gpio_btn");
  fdt_prop_u32(&fb, "phandle", 11u);
  fdt_prop_str(&fb, "compatible", "test,gpio");
  fdt_prop_str(&fb, "family", "gpio");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 2u);
  fdt_add_res_clk(&fb, 0u, 2u);
  fdt_add_res_pin(&fb, 1u, (1u | (1u << 8u) | (UINT32_C(1) << 22u))); /* PB1 EXTI */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "base_btn", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb);

  /* usb0 (READY, usb_dev, mmio 0x40040000) */
  fdt_begin(&fb, "usb0");
  fdt_prop_u32(&fb, "phandle", 12u);
  fdt_prop_str(&fb, "compatible", "test,usb_dev");
  fdt_prop_str(&fb, "family", "usb_dev");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_clk(&fb, 0u, 3u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, UINT32_C(0x40040000), "base_usb0", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb);

  /* broken0 (FAILED during probe -> holds no hardware, but name still reserved!) */
  fdt_begin(&fb, "broken0");
  fdt_prop_u32(&fb, "phandle", 13u);
  fdt_prop_str(&fb, "compatible", "test,gpio");
  fdt_prop_str(&fb, "family", "gpio");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 4u);
  fdt_add_res_clk(&fb, 0u, 4u);
  fdt_add_res_pin(&fb, 1u, (2u | (9u << 8u))); /* PC9 */
  fdt_add_res_dma(&fb, 2u, 9u, 11u);           /* Stream 9 */
  fdt_add_res_irq(&fb, 3u, 50u);               /* IRQn 50 */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, UINT32_C(0x40009999), "broken", NULL, 0u, 0u, 0u, OS_IO_ERROR);
  fdt_end(&fb);

  fdt_end(&fb);
  fdt_end(&fb);
  return fdt_finish(&fb, out, cap);
}

static void boot_clean_base(const uint8_t fp[OS_DTB_FINGERPRINT_BYTES],
                            bool with_clock_hash)
{
  uint8_t blob[4096];
  uint32_t len;

  os_platform_reset();
  g_clk_balance = 0;
  g_clk_en_calls = 0u;
  g_clk_dis_calls = 0u;
  g_pin_balance = 0;
  g_dma_balance = 0;
  memset(g_irq_enabled, 0, sizeof(g_irq_enabled));
  memset(g_irq_attached, 0, sizeof(g_irq_attached));
  g_irq_en_balance = 0;
  g_irq_dis_calls = 0u;
  g_post_boot_calls = 0u;
  g_fam_reset_calls = 0u;
  g_probe_calls = 0u;

  init_windows_and_desc(fp);
#ifdef CONFIG_OS_DMA
  setup_dma_topology();
#endif
  len = build_base_dtb(blob, sizeof(blob), fp, with_clock_hash);
  OV_CHECK(len > 0u);
  OV_CHECK(os_platform_boot(blob, len, &g_boot_desc).code == OS_OK);
  OV_CHECK(os_platform_device_count() == 4u);
  OV_CHECK(os_platform_find_by_name("spi1")->state == OS_DEVICE_STATE_READY);
  OV_CHECK(os_platform_find_by_name("broken0")->state == OS_DEVICE_STATE_FAILED);
}

static void fdt_begin_overlay_root(ov_fdt *fb, const char *board,
                                   const char *part, const char *arch,
                                   const uint8_t *ch)
{
  fdt_init(fb);
  fdt_begin(fb, "");
  fdt_prop_u32(fb, "format-version", OS_DTB_FORMAT_VERSION);
  fdt_prop_crc_slot(fb);
  fdt_prop_u32(fb, "is-overlay", 1u);
  if (ch != NULL)
    {
      fdt_prop_raw(fb, "clock-hash", ch, OS_DTB_CLOCK_HASH_BYTES);
    }
  if (board != NULL) fdt_prop_str(fb, "board", board);
  if (part != NULL)  fdt_prop_str(fb, "part", part);
  if (arch != NULL)  fdt_prop_str(fb, "architecture", arch);
  fdt_prop_str(fb, "compatible", "ics,user-overlay");
}

/* =========================================================================
 * Test 1: Happy path, multi-level parents, base-parent, REF_NODE, CRefStorage,
 *         aliases + compatible, immediate free(blob), cross-release portability,
 *         Apply-Once OS_ALREADY_EXISTS, and 7-step reset teardown.
 * =========================================================================
 */

static uint32_t build_happy_overlay(uint8_t *out, size_t cap)
{
  ov_fdt fb;
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg",
                         "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);

  fdt_begin(&fb, "base-devices");
  fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "spi1");
  fdt_prop_u32(&fb, "phandle", 100u);
  fdt_prop_str(&fb, "family", "spi");
  fdt_prop_str(&fb, "compatible", "test,bus");
  fdt_end(&fb);
  fdt_end(&fb);

  fdt_begin(&fb, "devices");
  fdt_prop_u32(&fb, "count", 4u);

  /* ov_spi2: Stage 30, session-parked, DMA + IRQ + CRefStorage in explicit domain */
  fdt_begin(&fb, "ov_spi2");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,bus");
  fdt_prop_str(&fb, "family", "spi");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 4u);
  fdt_add_res_clk(&fb, 0u, 10u);
  fdt_add_res_pin(&fb, 1u, (0u | (6u << 8u))); /* PA6 */
  fdt_add_res_dma(&fb, 2u, 2u, 40u);           /* Stream 2 */
  fdt_add_res_irq(&fb, 3u, 36u);               /* IRQn 36 */
  fdt_end(&fb);
#ifdef CONFIG_OS_DMA
  fdt_add_hw_cfg(&fb, UINT32_C(0x40003800), "ov_spi2_lbl", "D3_SRAM4", 256u, 64u, 100u, 0u);
#else
  fdt_add_hw_cfg(&fb, UINT32_C(0x40003800), "ov_spi2_lbl", "HOST_RAM", 256u, 64u, 100u, 0u);
#endif
  fdt_end(&fb);

  /* ov_gpio0: Stage 30, non-parked, omitted memory-domain (primary RAM / Tier-0) */
  fdt_begin(&fb, "ov_gpio0");
  fdt_prop_u32(&fb, "phandle", 201u);
  fdt_prop_str(&fb, "compatible", "test,gpio");
  fdt_prop_str(&fb, "family", "gpio");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 2u);
  fdt_add_res_clk(&fb, 0u, 11u);
  fdt_add_res_pin(&fb, 1u, (3u | (2u << 8u) | (UINT32_C(1) << 22u))); /* PD2 EXTI */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "ov_gpio0_lbl", NULL, 128u, 32u, 200u, 0u);
  fdt_end(&fb);

  /* ov_sensor_on_base: Stage 40, parent = base spi1 (100), family = none */
  fdt_begin(&fb, "ov_sensor_on_base");
  fdt_prop_u32(&fb, "phandle", 202u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_EXTERNAL);
  fdt_prop_u32(&fb, "parent", 100u);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 0u);
  fdt_end(&fb);
#ifdef CONFIG_OS_DMA
  fdt_add_hw_cfg(&fb, 0u, "ov_sensor_base", "AXI_SRAM", 256u, 64u, 200u, 0u);
#else
  fdt_add_hw_cfg(&fb, 0u, "ov_sensor_base", NULL, 256u, 64u, 200u, 0u);
#endif
  fdt_end(&fb);

  /* ov_child_on_ov: Stage 40, multi-level parent = overlay ov_spi2 (200), family = none */
  fdt_begin(&fb, "ov_child_on_ov");
  fdt_prop_u32(&fb, "phandle", 203u);
  fdt_prop_str(&fb, "compatible", "test,alt");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_EXTERNAL);
  fdt_prop_u32(&fb, "parent", 200u);
  fdt_begin(&fb, "resources");
  fdt_prop_u32(&fb, "count", 0u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, UINT32_C(0x40007700), "ov_child_lbl", NULL, 0u, 0u, 202u, 0u);
  fdt_end(&fb);

  fdt_end(&fb);

  fdt_begin(&fb, "aliases");
  fdt_prop_str(&fb, "opt_gpio", "ov_gpio0");           /* binds unbound base OptionalAlias */
  fdt_prop_str(&fb, "opt_custom", "ov_sensor_on_base"); /* binds unbound base compat OptionalAlias */
  fdt_prop_str(&fb, "ext_spi", "ov_spi2");             /* net-new family alias */
  fdt_prop_str(&fb, "ext_alt", "ov_child_on_ov");      /* net-new OS_FAMILY_NONE alias */
  fdt_end(&fb);

  fdt_end(&fb);
  return fdt_finish(&fb, out, cap);
}

static void test_happy_portability_and_reset(void)
{
  uint8_t ov_template[4096];
  uint32_t ov_len = build_happy_overlay(ov_template, sizeof(ov_template));
  uint8_t *heap_blob;
  const os_device_desc *base0_ptr;
  const os_device_desc *d_spi2;
  const os_device_desc *d_gpio0;
  const os_device_desc *d_sens;
  const os_device_desc *d_child;
  const os_device_desc *resolved = NULL;
  const struct ov_drv_cfg *cfg;
  os_alias_entry ae;
  char err[128];

  OV_CHECK(ov_len > 0u);

  /* Base boot #1 with firmware fingerprint v1 */
  boot_clean_base(k_fp_v1, true);
  base0_ptr = os_platform_device_at(0u);

  /* Base-mode os_dtb_check() / os_dtb_valid() / os_platform_boot() MUST reject is-overlay! */
  {
    uint32_t bflags = 0u;
    OV_CHECK(!os_dtb_check(ov_template, ov_len, k_fp_v1, &bflags));
    OV_CHECK(!os_dtb_valid(ov_template, ov_len, k_fp_v1));
  }

  /* Copy overlay into heap buffer, apply, immediately poison & free(blob)! */
  heap_blob = (uint8_t *)malloc(ov_len);
  OV_CHECK(heap_blob != NULL);
  memcpy(heap_blob, ov_template, ov_len);

  OV_CHECK(os_platform_apply_dtb(heap_blob, ov_len).code == OS_OK);
  memset(heap_blob, 0xDD, ov_len);
  free(heap_blob);

  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) != 0u);
  OV_CHECK(os_platform_last_overlay_error(err, sizeof(err)) == 0u);
  OV_CHECK(g_post_boot_calls == 0u); /* post_boot never re-invoked */
  OV_CHECK(os_platform_device_count() == 8u);
  OV_CHECK(os_platform_device_at(0u) == base0_ptr); /* Base pointers immutable */

  d_spi2  = os_platform_find_by_name("ov_spi2");
  d_gpio0 = os_platform_find_by_name("ov_gpio0");
  d_sens  = os_platform_find_by_name("ov_sensor_on_base");
  d_child = os_platform_find_by_name("ov_child_on_ov");
  OV_CHECK(d_spi2 != NULL && d_spi2->state == OS_DEVICE_STATE_READY);
  OV_CHECK(d_gpio0 != NULL && d_gpio0->state == OS_DEVICE_STATE_READY);
  OV_CHECK(d_sens != NULL && d_sens->state == OS_DEVICE_STATE_READY);
  OV_CHECK(d_child != NULL && d_child->state == OS_DEVICE_STATE_READY);
  OV_CHECK(d_sens->parent == os_platform_find_by_name("spi1"));
  OV_CHECK(d_child->parent == d_spi2);
  OV_CHECK(os_platform_device_at(4u) == d_spi2);
  OV_CHECK(os_platform_device_at(7u) == d_child);

  /* Verify strings, REF_NODE, 64B align, and CRefStorage pointers survived free(blob) */
  cfg = (const struct ov_drv_cfg *)(uintptr_t)d_spi2->hw_config;
  OV_CHECK(strcmp(cfg->label, "ov_spi2_lbl") == 0);
  OV_CHECK(cfg->ref_dev == os_platform_find_by_name("spi1"));
  OV_CHECK(cfg->storage_buf != NULL && ((uintptr_t)cfg->storage_buf % 64u) == 0u);
#ifdef CONFIG_OS_DMA
  OV_CHECK((uintptr_t)cfg->storage_buf >= (uintptr_t)g_d3_mem &&
           (uintptr_t)cfg->storage_buf + 256u <= (uintptr_t)g_d3_mem + sizeof(g_d3_mem));
#endif

  cfg = (const struct ov_drv_cfg *)(uintptr_t)d_gpio0->hw_config;
  OV_CHECK(strcmp(cfg->label, "ov_gpio0_lbl") == 0);
  OV_CHECK(cfg->ref_dev == d_spi2);
  OV_CHECK(cfg->storage_buf != NULL && ((uintptr_t)cfg->storage_buf % 32u) == 0u);
#ifdef CONFIG_OS_DMA
  OV_CHECK((uintptr_t)cfg->storage_buf >= (uintptr_t)g_axi_mem &&
           (uintptr_t)cfg->storage_buf + 128u <= (uintptr_t)g_axi_mem + sizeof(g_axi_mem));
#endif

  cfg = (const struct ov_drv_cfg *)(uintptr_t)d_sens->hw_config;
  OV_CHECK(cfg->storage_buf != NULL && ((uintptr_t)cfg->storage_buf % 64u) == 0u);
#ifdef CONFIG_OS_DMA
  OV_CHECK((uintptr_t)cfg->storage_buf >= (uintptr_t)g_axi_mem &&
           (uintptr_t)cfg->storage_buf + 256u <= (uintptr_t)g_axi_mem + sizeof(g_axi_mem));
#endif

  /* Verify aliases & snapshot os_platform_alias_count / os_platform_alias_at */
  OV_CHECK(os_platform_alias_count() == 6u); /* 4 base + 2 net-new */
  OV_CHECK(os_platform_resolve_alias("opt_gpio", true, OS_FAMILY_GPIO, &resolved).code == OS_OK &&
           resolved == d_gpio0);
  OV_CHECK(os_platform_resolve_alias("ext_spi", true, OS_FAMILY_SPI, &resolved).code == OS_OK &&
           resolved == d_spi2);
  OV_CHECK(os_platform_resolve_path("/dev/typed/ext_spi", OS_FAMILY_SPI, &resolved).code == OS_OK &&
           resolved == d_spi2);
  {
    os_device_alias da_custom = { "opt_custom", "test,shared", true };
    os_device_alias da_alt = { "ext_alt", "test,alt", true };
    OV_CHECK(os_platform_resolve_device_alias(&da_custom, "test,shared", &resolved).code == OS_OK &&
             resolved == d_sens);
    OV_CHECK(os_platform_resolve_device_alias(&da_alt, "test,alt", &resolved).code == OS_OK &&
             resolved == d_child);
  }
  OV_CHECK(os_platform_alias_at(4u, &ae) && strcmp(ae.alias, "ext_spi") == 0 &&
           ae.optional && ae.family == OS_FAMILY_SPI && ae.compatible == NULL &&
           ae.target == d_spi2);
  OV_CHECK(os_platform_alias_at(5u, &ae) && strcmp(ae.alias, "ext_alt") == 0 &&
           ae.optional && ae.family == OS_FAMILY_NONE &&
           ae.compatible != NULL && strcmp(ae.compatible, "test,alt") == 0 &&
           ae.target == d_child);
  OV_CHECK(!os_platform_alias_at(6u, &ae));

  /* Apply-Once latch: second call returns OS_ALREADY_EXISTS */
  OV_CHECK(os_platform_apply_dtb(ov_template, ov_len).code == OS_ALREADY_EXISTS);

  /* 7-step reset teardown: clears OVERLAY_APPLIED, clears error, restores base aliases,
   * zero clock underflow (parked vs non-parked), zero DMA leaks!
   */
  os_platform_reset();
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);
  OV_CHECK(os_platform_last_overlay_error(err, sizeof(err)) == 0u);
  OV_CHECK(g_base_aliases[1].target == NULL);
  OV_CHECK(g_base_aliases[2].target == NULL);
  OV_CHECK(g_clk_balance == 0);
  OV_CHECK(g_pin_balance == 0);
  OV_CHECK(g_dma_balance == 0);
  OV_CHECK(g_irq_en_balance == 0);
  OV_CHECK(os_platform_device_count() == 0u);

  /* Cross-release portability: reboot with DIFFERENT firmware fingerprint v2,
   * apply the EXACT same overlay bytes -> MUST succeed!
   */
  boot_clean_base(k_fp_v2, true);
  OV_CHECK(os_platform_apply_dtb(ov_template, ov_len).code == OS_OK);
  OV_CHECK(os_platform_find_by_name("ov_spi2")->state == OS_DEVICE_STATE_READY);
  os_platform_reset();
  OV_CHECK(g_clk_balance == 0 && g_pin_balance == 0 && g_dma_balance == 0);
}

/* =========================================================================
 * Test 2: Identity / root-rule rejections, rollback + retry without burning latch
 * =========================================================================
 */

static void test_identity_and_rollback_retry(void)
{
  uint8_t blob[4096];
  uint32_t len;
  ov_fdt fb;
  char err[128];
  uint8_t bad_hash[OS_DTB_CLOCK_HASH_BYTES];

  memset(bad_hash, 0x99, sizeof(bad_hash));

  /* Entry guards before base boot */
  os_platform_reset();
  OV_CHECK(os_platform_apply_dtb(NULL, 16u).code == OS_INVALID_ARGUMENT);
  OV_CHECK(os_platform_apply_dtb(blob, 0u).code == OS_INVALID_ARGUMENT);
  OV_CHECK(os_platform_apply_dtb(blob, OS_PLATFORM_OVERLAY_MAX_BYTES + 1u).code == OS_INVALID_ARGUMENT);
  OV_CHECK(os_platform_apply_dtb(blob, 64u).code == OS_UNAVAILABLE);

  boot_clean_base(k_fp_v1, true);

  /* 1. Wrong board -> OS_TYPE_MISMATCH */
  fdt_begin_overlay_root(&fb, "other-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);
  OV_CHECK(os_platform_last_overlay_error(err, sizeof(err)) > 0u);

  /* 2. Wrong part -> OS_TYPE_MISMATCH */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h743zi", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* 3. Wrong clock-hash -> OS_TYPE_MISMATCH */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", bad_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* 4. Missing clock-hash when base recorded has_clock_hash -> OS_TYPE_MISMATCH */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", NULL);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* 5. Forbidden firmware-fingerprint / is-derived / /memory-windows / /chosen */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_prop_raw(&fb, "firmware-fingerprint", k_fp_v1, OS_DTB_FINGERPRINT_BYTES);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_prop_u32(&fb, "is-derived", 1u);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_begin(&fb, "memory-windows"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_begin(&fb, "chosen"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* Latch was NEVER burned by Phase 1 errors -> retry with valid overlay succeeds! */
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);
  len = build_happy_overlay(blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_OK);
  OV_CHECK(os_platform_last_overlay_error(err, sizeof(err)) == 0u);
  os_platform_reset();
}

/* =========================================================================
 * Test 3: Complete 4-Layer Conflict Matrix + Alignment + Storage Edge Cases
 * =========================================================================
 */

static void emit_simple_ov_dev(ov_fdt *fb, const char *name, uint32_t ph,
                               const char *compat, const char *fam,
                               uint32_t init_lvl, uint32_t parent_ph,
                               uintptr_t mmio, uint32_t ref_ph)
{
  fdt_begin(fb, name);
  fdt_prop_u32(fb, "phandle", ph);
  fdt_prop_str(fb, "compatible", compat);
  fdt_prop_str(fb, "family", fam);
  fdt_prop_u32(fb, "init-level", init_lvl);
  if (parent_ph != 0u) fdt_prop_u32(fb, "parent", parent_ph);
  fdt_begin(fb, "resources"); fdt_prop_u32(fb, "count", 0u); fdt_end(fb);
  fdt_add_hw_cfg(fb, mmio, name, NULL, 0u, 0u, ref_ph, 0u);
  fdt_end(fb);
}

static void test_four_layer_conflicts_and_storage(void)
{
  uint8_t blob[4096];
  uint32_t len;
  ov_fdt fb;

  boot_clean_base(k_fp_v1, true);

  /* Layer 1: Device name colliding with FAILED base device ("broken0") -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "broken0", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 1: Alias colliding with bound base alias ("base_spi") -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_a", 200u, "test,bus", "spi", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "base_spi", "ov_a"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 1: Alias binding unbound base OptionalAlias with wrong compatible -> OS_TYPE_MISMATCH */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_alt0", 200u, "test,alt", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "opt_custom", "ov_alt0"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* Layer 2: OS_DRIVER_FLAG_NO_OVERLAY rejected even with forged init-level 30 */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_ltdc", 200u, "test,no-ov", "none", OS_INIT_LEVEL_BUS, 0u, UINT32_C(0x50001000), 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* Layer 2: init-level = SOC_CORE (10) rejected */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_early", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_SOC_CORE, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* Layer 2: Non-pow2 priv_align rejected with OS_ALIGNMENT_ERROR */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_balign", 200u, "test,bad-align", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_ALIGNMENT_ERROR);

  /* Layer 2: /base-devices importing FAILED base device -> OS_UNAVAILABLE */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "base-devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "broken0");
  fdt_prop_u32(&fb, "phandle", 100u);
  fdt_prop_str(&fb, "family", "gpio");
  fdt_prop_str(&fb, "compatible", "test,gpio");
  fdt_end(&fb); fdt_end(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_x", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_UNAVAILABLE);

  /* Layer 2: Overlay USB function parented to BASE UsbDev -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "base-devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "usb0");
  fdt_prop_u32(&fb, "phandle", 100u);
  fdt_prop_str(&fb, "family", "usb_dev");
  fdt_prop_str(&fb, "compatible", "test,usb_dev");
  fdt_end(&fb); fdt_end(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_cdc", 200u, "test,usb_serial", "usb_serial", OS_INIT_LEVEL_EXTERNAL, 100u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 2: Unified strict (init_level, idx) order for overlay parent AND REF_NODE */
  /* 2a: same-stage parent at later index (dev 0 -> parent dev 1) -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "ov_first", 200u, "test,shared", "none", OS_INIT_LEVEL_BUS, 201u, 0u, 0u);
  emit_simple_ov_dev(&fb, "ov_second", 201u, "test,shared", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* 2b: REF_NODE targeting later-index same-stage overlay device -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "ov_first", 200u, "test,shared", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 201u);
  emit_simple_ov_dev(&fb, "ov_second", 201u, "test,shared", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* 2c: REF_NODE targeting higher init-level overlay device -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "ov_hi", 200u, "test,shared", "none", OS_INIT_LEVEL_EXTERNAL, 0u, 0u, 0u);
  emit_simple_ov_dev(&fb, "ov_lo", 201u, "test,shared", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 200u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 3: validate_config failure (dispatcher IRQ hijack >= 100 & reserved pin bit) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_hijack");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,alt");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_irq(&fb, 0u, 122u); /* Dispatcher hijack */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "hijack", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_INVALID_ARGUMENT);

  /* Layer 3: Intra-device (r_a < r_b) pin conflict on same overlay device */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_intra");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 2u);
  fdt_add_res_pin(&fb, 0u, (4u | (3u << 8u)));
  fdt_add_res_pin(&fb, 1u, (4u | (3u << 8u))); /* Same pin in same device */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "intra", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 3: Base pin conflict (PA5 held by spi1) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_pinconf");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_pin(&fb, 0u, (0u | (5u << 8u))); /* PA5 conflicts with base spi1 */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "pinconf", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 3: Cross-port EXTI line conflict (PC1|EXTI vs base PB1|EXTI) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_exticonf");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_pin(&fb, 0u, (2u | (1u << 8u) | (UINT32_C(1) << 22u))); /* PC1 EXTI */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "exticonf", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 3: Parked base DMA stream conflict (stream 0 held by parked spi1, diff request) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_dmaconf");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_dma(&fb, 0u, 0u, 99u); /* Same stream 0, different request */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "dmaconf", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 3: Parked base IRQ conflict (IRQn 35 held by parked spi1) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_irqconf");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,alt");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_irq(&fb, 0u, 35u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "irqconf", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Layer 4: Cross-driver exclusive MMIO conflict ("test,alt" vs base "test,bus" at 0x40013000) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_mmio_dup", 200u, "test,alt", "none", OS_INIT_LEVEL_BUS, 0u, UINT32_C(0x40013000), 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);

  /* Storage edge cases */
  /* 1. RO window -> OS_PERMISSION_DENIED */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_ro");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "ro", "ITCM_RO", 64u, 32u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_PERMISSION_DENIED);

  /* 2. Unknown domain -> OS_DMA_UNREACHABLE */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_unk");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "unk", "NONEXISTENT_RAM", 64u, 32u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_DMA_UNREACHABLE);

  /* 3. Uncovered window D2_SRAM (or D3_SRAM4 in !CONFIG_OS_DMA) -> OS_DMA_UNREACHABLE */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_unreach");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "unreach", "D2_SRAM", 64u, 32u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_DMA_UNREACHABLE);

#ifdef CONFIG_OS_DMA
  /* 4. Live MPU policy change on D2_DYNAMIC -> OS_PERMISSION_DENIED (live topology wins!) */
  OV_CHECK(os_dma_update_window_policy((uintptr_t)g_dyn_mem, sizeof(g_dyn_mem),
                                       OS_MEMORY_ACCESS_READ,
                                       OS_CACHE_POLICY_NONE, 32u).code == OS_OK);
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_dynro");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "dynro", "D2_DYNAMIC", 64u, 32u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_PERMISSION_DENIED);

  /* 5. Fixed-range heap (D3_SRAM4 = 4096 B) OOM -> OS_NO_MEMORY (NEVER spills to axi_heap!) */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_d3oom");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "d3oom", "D3_SRAM4", 4096u, 32u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_NO_MEMORY);

  /* 6. Omitted domain allocates strictly Tier-0 (axi_heap) -> OOM when axi_heap full,
   *    NEVER spills to ONCHIP_DEDICATED (d3_heap)!
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_t0oom");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "t0oom", NULL, 16384u, 32u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_NO_MEMORY);
#endif

  /* Standalone overlay UsbDev + overlay USB function + reusing FAILED base's resources -> OS_OK! */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  fdt_begin(&fb, "ov_usb1");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,usb_dev");
  fdt_prop_str(&fb, "family", "usb_dev");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 3u);
  /* Resources from FAILED base device broken0 are NOT held -> allowed! */
  fdt_add_res_pin(&fb, 0u, (2u | (9u << 8u)));
  fdt_add_res_dma(&fb, 1u, 9u, 11u);
  fdt_add_res_irq(&fb, 2u, 50u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, UINT32_C(0x40009999), "ov_usb1", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb);
  emit_simple_ov_dev(&fb, "ov_cdc1", 201u, "test,usb_serial", "usb_serial", OS_INIT_LEVEL_EXTERNAL, 200u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_OK);
  OV_CHECK(os_platform_find_by_name("ov_cdc1")->state == OS_DEVICE_STATE_READY);

  os_platform_reset();
  OV_CHECK(g_clk_balance == 0 && g_pin_balance == 0 && g_dma_balance == 0 && g_irq_en_balance == 0);
}

/* =========================================================================
 * Test 4: Phase 2 OS_PARTIAL_FAILURE, All-Fail, and Phase 2 last_overlay_error
 * =========================================================================
 */

static void test_phase2_partial_and_all_fail(void)
{
  uint8_t blob[4096];
  uint32_t len;
  ov_fdt fb;
  char err[128];

  /* Partial failure: dev 0 READY, dev 1 FAILED -> OS_PARTIAL_FAILURE + diagnostic */
  boot_clean_base(k_fp_v1, true);
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "ov_good", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_begin(&fb, "ov_bad");
  fdt_prop_u32(&fb, "phandle", 201u);
  fdt_prop_str(&fb, "compatible", "test,gpio");
  fdt_prop_str(&fb, "family", "gpio");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_clk(&fb, 0u, 20u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "bad", NULL, 0u, 0u, 0u, OS_IO_ERROR);
  fdt_end(&fb);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));

  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_PARTIAL_FAILURE);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) != 0u);
  OV_CHECK(os_platform_find_by_name("ov_good")->state == OS_DEVICE_STATE_READY);
  OV_CHECK(os_platform_find_by_name("ov_bad")->state == OS_DEVICE_STATE_FAILED);
  OV_CHECK(os_platform_last_overlay_error(err, sizeof(err)) > 0u);
  OV_CHECK(strstr(err, "ov_bad") != NULL);
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_ALREADY_EXISTS);
  os_platform_reset();
  OV_CHECK(g_clk_balance == 0 && g_pin_balance == 0 && g_dma_balance == 0);

  /* All-fail: 0 READY -> returns exact failing device's os_result (OS_IO_ERROR, OS_DOMAIN_SPI) */
  boot_clean_base(k_fp_v1, true);
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_allfail");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,gpio");
  fdt_prop_str(&fb, "family", "gpio");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "allfail", NULL, 0u, 0u, 0u, OS_IO_ERROR);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  {
    os_result r = os_platform_apply_dtb(blob, len);
    OV_CHECK(r.code == OS_IO_ERROR && r.domain == OS_DOMAIN_SPI);
    OV_CHECK(os_platform_last_overlay_error(err, sizeof(err)) > 0u);
    OV_CHECK(strstr(err, "ov_allfail") != NULL);
    OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_ALREADY_EXISTS);
  }
  os_platform_reset();
}

/* =========================================================================
 * Test 5: Real Multi-Threaded Concurrency (OVERLAY_VALIDATING & OVERLAY_PROBING)
 * =========================================================================
 */

typedef struct apply_thread_arg
{
  const uint8_t *blob;
  uint32_t       len;
  os_result      res;
} apply_thread_arg;

#ifdef _WIN32
static DWORD WINAPI apply_worker(LPVOID p)
#else
static void *apply_worker(void *p)
#endif
{
  apply_thread_arg *arg = (apply_thread_arg *)p;
  arg->res = os_platform_apply_dtb(arg->blob, arg->len);
#ifdef _WIN32
  return 0;
#else
  return NULL;
#endif
}

static void test_concurrency_guards(void)
{
  uint8_t ov_blob[4096];
  uint32_t ov_len = build_happy_overlay(ov_blob, sizeof(ov_blob));
  uint8_t base_blob[4096];
  uint32_t base_len = build_base_dtb(base_blob, sizeof(base_blob), k_fp_v1, true);
  apply_thread_arg arg;
  os_alias_entry ae;
  char err[128];

  boot_clean_base(k_fp_v1, true);

  /* Hold worker inside Phase 1 validate_config (OVERLAY_VALIDATING) AND Phase 2 probe (OVERLAY_PROBING) */
  __atomic_store_n(&g_val_gate_entered, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&g_val_gate_release, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&g_val_gate_armed, 1, __ATOMIC_RELEASE);
  __atomic_store_n(&g_probe_gate_entered, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&g_probe_gate_release, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&g_probe_gate_armed, 1, __ATOMIC_RELEASE);

  arg.blob = ov_blob;
  arg.len  = ov_len;
  arg.res  = OS_RESULT_OK;

#ifdef _WIN32
  HANDLE th = CreateThread(NULL, 0, apply_worker, &arg, 0, NULL);
  OV_CHECK(th != NULL);
#else
  pthread_t th;
  OV_CHECK(pthread_create(&th, NULL, apply_worker, &arg) == 0);
#endif

  /* Wait until worker is inside OVERLAY_VALIDATING */
  while (!__atomic_load_n(&g_val_gate_entered, __ATOMIC_ACQUIRE))
    {
      host_sleep_ms(1u);
    }

  /* Concurrent apply -> OS_BUSY; concurrent boot -> OS_BUSY; reset rejected */
  OV_CHECK(os_platform_apply_dtb(ov_blob, ov_len).code == OS_BUSY);
  OV_CHECK(os_platform_boot(base_blob, base_len, &g_boot_desc).code == OS_BUSY);
  os_platform_reset(); /* Must be rejected by boot_try_begin()! */
  OV_CHECK(os_platform_device_count() == 4u);

  /* Release Phase 1 -> worker commits and enters OVERLAY_PROBING */
  __atomic_store_n(&g_val_gate_armed, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&g_val_gate_release, 1, __ATOMIC_RELEASE);

  while (!__atomic_load_n(&g_probe_gate_entered, __ATOMIC_ACQUIRE))
    {
      host_sleep_ms(1u);
    }

  /* In OVERLAY_PROBING: concurrent apply -> OS_ALREADY_EXISTS; boot -> OS_BUSY;
   * reset rejected; concurrent readers & snapshot APIs remain race-free!
   */
  OV_CHECK(os_platform_apply_dtb(ov_blob, ov_len).code == OS_ALREADY_EXISTS);
  OV_CHECK(os_platform_boot(base_blob, base_len, &g_boot_desc).code == OS_BUSY);
  os_platform_reset(); /* Must be rejected! */
  OV_CHECK(os_platform_device_count() == 8u);
  OV_CHECK(os_platform_alias_count() == 6u);
  OV_CHECK(os_platform_alias_at(4u, &ae));
  (void)os_platform_last_overlay_error(err, sizeof(err));
  {
    const os_device_desc *d = NULL;
    /* Unprobed newly bound base alias returns OS_UNAVAILABLE until READY */
    OV_CHECK(os_platform_resolve_alias("opt_gpio", true, OS_FAMILY_GPIO, &d).code == OS_UNAVAILABLE);
    {
      os_dma_token tok;
      (void)os_device_dma_token(os_platform_device_at(0u), 0u, &tok);
    }
  }

  /* Release Phase 2 and join */
  __atomic_store_n(&g_probe_gate_armed, 0, __ATOMIC_RELEASE);
  __atomic_store_n(&g_probe_gate_release, 1, __ATOMIC_RELEASE);

#ifdef _WIN32
  WaitForSingleObject(th, INFINITE);
  CloseHandle(th);
#else
  pthread_join(th, NULL);
#endif

  OV_CHECK(arg.res.code == OS_OK);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) != 0u);
  os_platform_reset();
  OV_CHECK(g_clk_balance == 0 && g_pin_balance == 0 && g_dma_balance == 0 && g_irq_en_balance == 0);
}

/* =========================================================================
 * Test 6: Security Regressions (P1-1 Alias Hijack, P1-2 Driver<->Family,
 *         P1-3 Clock validate_config) & Alias.BindSelf Positive Verification
 * =========================================================================
 */

static void test_security_regressions_and_bindself(void)
{
  uint8_t blob[4096];
  uint32_t len;
  ov_fdt fb;
  const os_device_desc *resolved = NULL;
  uint32_t probes_before;
  uint32_t clk_before;

  /* P1-2 (Base DTB): forged driver<->family mismatch rejected in base boot */
  os_platform_reset();
  init_windows_and_desc(k_fp_v1);
#ifdef CONFIG_OS_DMA
  setup_dma_topology();
#endif
  fdt_init(&fb);
  fdt_begin(&fb, "");
  fdt_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fdt_prop_crc_slot(&fb);
  fdt_prop_raw(&fb, "firmware-fingerprint", k_fp_v1, OS_DTB_FINGERPRINT_BYTES);
  fdt_prop_str(&fb, "board", "test-h7-board");
  fdt_begin(&fb, "chosen"); fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_end(&fb);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "forged_base", 10u, "test,bus", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_boot(blob, len, &g_boot_desc).code == OS_TYPE_MISMATCH);

  boot_clean_base(k_fp_v1, true);
  probes_before = g_probe_calls;
  clk_before = g_clk_en_calls;

  /* P1-1: Net-new overlay alias colliding with READY base device name ("spi1") -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_hijack_base", 200u, "test,bus", "spi", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "spi1", "ov_hijack_base"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* P1-1: Net-new overlay alias colliding with FAILED base device name ("broken0") -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_hijack_fail", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "broken0", "ov_hijack_fail"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* P1-1: Net-new overlay alias colliding with peer overlay device name -> OS_CONFIG_CONFLICT */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "ov_peer_a", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  emit_simple_ov_dev(&fb, "ov_peer_b", 201u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "ov_peer_a", "ov_peer_b"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* P1-2: Forged drv_entry->family != fam_kind rejected in Phase 1 (latch unburned) */
  /* 2a: SPI driver forged as GPIO */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_forge_spi", 200u, "test,bus", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* 2b: OS_FAMILY_NONE driver forged as GPIO */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_forge_none", 200u, "test,shared", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);

  /* 2c: GPIO driver forged as OS_FAMILY_NONE */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "ov_forge_gpio", 200u, "test,gpio", "none", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_TYPE_MISMATCH);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* P1-3: Protected/invalid clock resource rejected in Phase 1 via provider->validate_config */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_bad_clk");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_clk(&fb, 0u, 100u); /* >= 100 rejected by ov_clk_val */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "bad_clk", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_INVALID_ARGUMENT);

  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_zero_clk");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_clk(&fb, 0u, 0u); /* 0 rejected by ov_clk_val */
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "zero_clk", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_INVALID_ARGUMENT);

  /* [P2-1] Overlay device name colliding with bound base alias ("base_spi")
   * MUST fail with OS_CONFIG_CONFLICT both WITHOUT and WITH /aliases!
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "base_spi", 200u, "test,bus", "spi", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "base_spi", 200u, "test,bus", "spi", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  emit_simple_ov_dev(&fb, "ov_aux", 201u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "ext_aux", "ov_aux"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* [P2-1] Overlay device name colliding with unbound optional base alias
   * ("opt_gpio") WITHOUT Alias.BindSelf -> OS_CONFIG_CONFLICT (latch unburned).
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  emit_simple_ov_dev(&fb, "opt_gpio", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* [P2-1] Overlay device named "opt_gpio" when /aliases binds "opt_gpio" to
   * a DIFFERENT overlay device "ov_other" -> OS_CONFIG_CONFLICT (latch unburned).
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "opt_gpio", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  emit_simple_ov_dev(&fb, "ov_other", 201u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, "opt_gpio", "ov_other"); fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* [P3-1] Malformed overlay alias names (space, control char, '/', DEL)
   * rejected with OS_INVALID_ARGUMENT (1:1 parity with IsValidAliasName).
   */
  {
    static const char *const k_bad_aliases[] =
    {
      "bad alias",
      "\x1b[31m",
      "bad/alias",
      "bad\x7f"
    };
    size_t bi;

    for (bi = 0u; bi < sizeof(k_bad_aliases) / sizeof(k_bad_aliases[0]); bi++)
      {
        fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
        fdt_add_providers(&fb);
        fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
        emit_simple_ov_dev(&fb, "ov_a", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
        fdt_end(&fb);
        fdt_begin(&fb, "aliases"); fdt_prop_str(&fb, k_bad_aliases[bi], "ov_a"); fdt_end(&fb);
        fdt_end(&fb);
        len = fdt_finish(&fb, blob, sizeof(blob));
        OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_INVALID_ARGUMENT);
        OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);
      }
  }

  /* Verify genuine NULL fast-path on OS_CLOCK_PROVIDER_VALIDATE and
   * orthogonal driver descriptors (max_irqs & genuine NULL exclusive_mmio_base).
   */
  OV_CHECK(g_ov_clk.base.validate_config != NULL);
  OV_CHECK(g_ov_clk.base.conflicts == NULL);
  OV_CHECK(g_ov_clk_ex.base.validate_config != NULL);
  OV_CHECK(g_ov_clk_ex.base.conflicts != NULL);
  {
    struct ov_clk_cfg c1 = { 1u };
    struct ov_clk_cfg c2 = { 2u };
    OV_CHECK(g_ov_clk_ex.base.conflicts(&g_ov_clk_ex.base,
                                        (const uint8_t *)&c1,
                                        (const uint8_t *)&c1));
    OV_CHECK(!g_ov_clk_ex.base.conflicts(&g_ov_clk_ex.base,
                                         (const uint8_t *)&c1,
                                         (const uint8_t *)&c2));
  }
  OV_CHECK(g_drv_shared.max_irqs == 0u && g_drv_shared.exclusive_mmio_base == NULL);
  OV_CHECK(g_drv_bus.max_irqs == 1u && g_drv_bus.exclusive_mmio_base != NULL);
  OV_CHECK(g_drv_priv_no_mmio.max_irqs == 1u &&
           g_drv_priv_no_mmio.exclusive_mmio_base == NULL &&
           g_drv_priv_no_mmio.priv_size == sizeof(ov_drv_priv64));
  {
    struct ov_irq_cfg unattached_irq = { 42u };
    OV_CHECK(ov_irq_en(&unattached_irq).code == OS_INVALID_CONTEXT);
  }

  /* [P1-1] Spurious OS_RESOURCE_IRQ on max_irqs == 0 non-parked driver MUST be
   * rejected in Phase 1 (OS_CONFIG_CONFLICT), probe() never invoked, latch unburned.
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_spurious_irq");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 1u);
  fdt_add_res_irq(&fb, 0u, 42u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "spurious_irq", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK(g_probe_calls == probes_before);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* [P1-1] Excess (2) OS_RESOURCE_IRQs on max_irqs == 1 non-parked driver MUST
   * be rejected in Phase 1 (OS_CONFIG_CONFLICT), probe() never invoked, latch unburned.
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
  fdt_begin(&fb, "ov_excess_irq");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,alt");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 2u);
  fdt_add_res_irq(&fb, 0u, 42u);
  fdt_add_res_irq(&fb, 1u, 43u);
  fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "excess_irq", NULL, 0u, 0u, 0u, 0u);
  fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_CONFIG_CONFLICT);
  OV_CHECK(g_probe_calls == probes_before);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

  /* Latch STILL unburned and ZERO Phase 2 probes/clock enables occurred! */
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);
  OV_CHECK(g_probe_calls == probes_before);
  OV_CHECK(g_clk_en_calls == clk_before);

  /* Positive Alias.BindSelf: both net-new self-named alias (ov_self -> ov_self)
   * AND optional base alias self-named device (opt_gpio -> opt_gpio) succeed!
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);
  emit_simple_ov_dev(&fb, "ov_self", 200u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  emit_simple_ov_dev(&fb, "opt_gpio", 201u, "test,gpio", "gpio", OS_INIT_LEVEL_BUS, 0u, 0u, 0u);
  fdt_end(&fb);
  fdt_begin(&fb, "aliases");
  fdt_prop_str(&fb, "ov_self", "ov_self");
  fdt_prop_str(&fb, "opt_gpio", "opt_gpio");
  fdt_end(&fb);
  fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_OK);
  OV_CHECK(os_platform_resolve_alias("ov_self", true, OS_FAMILY_GPIO, &resolved).code == OS_OK &&
           resolved == os_platform_find_by_name("ov_self"));
  OV_CHECK(os_platform_resolve_path("/dev/typed/ov_self", OS_FAMILY_GPIO, &resolved).code == OS_OK &&
           resolved == os_platform_find_by_name("ov_self"));
  OV_CHECK(os_platform_resolve_alias("opt_gpio", true, OS_FAMILY_GPIO, &resolved).code == OS_OK &&
           resolved == os_platform_find_by_name("opt_gpio"));
  OV_CHECK(os_platform_resolve_path("/dev/typed/opt_gpio", OS_FAMILY_GPIO, &resolved).code == OS_OK &&
           resolved == os_platform_find_by_name("opt_gpio"));

  os_platform_reset();
  OV_CHECK(g_clk_balance == 0 && g_pin_balance == 0 && g_dma_balance == 0 && g_irq_en_balance == 0);
}

/* =========================================================================
 * Test 7: Phase 1 Partial-Storage OOM Rollback (Zero DMA/Aligned Heap Leaks)
 * =========================================================================
 */

static void test_phase1_partial_storage_oom_rollback(void)
{
  uint8_t blob[4096];
  uint32_t len;
  ov_fdt fb;

  boot_clean_base(k_fp_v1, true);

#ifdef CONFIG_OS_DMA
  {
    os_dma_heap_info before[2];
    uint32_t heap_cnt = os_dma_heap_count();
    uint32_t h;

    OV_CHECK(heap_cnt == 2u);
    for (h = 0u; h < heap_cnt; h++)
      {
        OV_CHECK(os_dma_get_heap_info(h, &before[h], NULL, 0u).code == OS_OK);
        OV_CHECK(before[h].alloc_count == 0u);
      }

    /* Case A: 1st CRefStorage succeeds in D3_SRAM4 (512 B), 2nd hits OOM (3600 B)
     * inside the same 4096 B heap -> Phase 1 rollback frees 1st buffer cleanly.
     */
    fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
    fdt_add_providers(&fb);
    fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);

    fdt_begin(&fb, "ov_st1");
    fdt_prop_u32(&fb, "phandle", 200u);
    fdt_prop_str(&fb, "compatible", "test,shared");
    fdt_prop_str(&fb, "family", "none");
    fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
    fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
    fdt_add_hw_cfg(&fb, 0u, "st1", "D3_SRAM4", 512u, 64u, 0u, 0u);
    fdt_end(&fb);

    fdt_begin(&fb, "ov_st2");
    fdt_prop_u32(&fb, "phandle", 201u);
    fdt_prop_str(&fb, "compatible", "test,shared");
    fdt_prop_str(&fb, "family", "none");
    fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
    fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
    fdt_add_hw_cfg(&fb, 0u, "st2", "D3_SRAM4", 3600u, 64u, 0u, 0u);
    fdt_end(&fb);

    fdt_end(&fb); fdt_end(&fb);
    len = fdt_finish(&fb, blob, sizeof(blob));
    OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_NO_MEMORY);
    OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

    for (h = 0u; h < heap_cnt; h++)
      {
        os_dma_heap_info after;
        OV_CHECK(os_dma_get_heap_info(h, &after, NULL, 0u).code == OS_OK);
        OV_CHECK(after.alloc_count == 0u);
        OV_CHECK(after.used_bytes == before[h].used_bytes);
        OV_CHECK(after.free_bytes == before[h].free_bytes);
        OV_CHECK(after.largest_free_bytes == before[h].largest_free_bytes);
      }

    /* Case B: 1st CRefStorage succeeds in AXI_SRAM (Tier-0), 2nd hits OOM in
     * D3_SRAM4 -> Phase 1 rollback frees 1st buffer across heaps cleanly.
     */
    fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
    fdt_add_providers(&fb);
    fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);

    fdt_begin(&fb, "ov_st_axi");
    fdt_prop_u32(&fb, "phandle", 200u);
    fdt_prop_str(&fb, "compatible", "test,shared");
    fdt_prop_str(&fb, "family", "none");
    fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
    fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
    fdt_add_hw_cfg(&fb, 0u, "st_axi", NULL, 512u, 64u, 0u, 0u);
    fdt_end(&fb);

    fdt_begin(&fb, "ov_st_d3fail");
    fdt_prop_u32(&fb, "phandle", 201u);
    fdt_prop_str(&fb, "compatible", "test,shared");
    fdt_prop_str(&fb, "family", "none");
    fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
    fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
    fdt_add_hw_cfg(&fb, 0u, "st_d3fail", "D3_SRAM4", 4096u, 64u, 0u, 0u);
    fdt_end(&fb);

    fdt_end(&fb); fdt_end(&fb);
    len = fdt_finish(&fb, blob, sizeof(blob));
    OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_NO_MEMORY);
    OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);

    for (h = 0u; h < heap_cnt; h++)
      {
        os_dma_heap_info after;
        OV_CHECK(os_dma_get_heap_info(h, &after, NULL, 0u).code == OS_OK);
        OV_CHECK(after.alloc_count == 0u);
        OV_CHECK(after.used_bytes == before[h].used_bytes);
        OV_CHECK(after.free_bytes == before[h].free_bytes);
        OV_CHECK(after.largest_free_bytes == before[h].largest_free_bytes);
      }

    /* Prove D3_SRAM4 is genuinely unfragmented & usable for 3600 B after rollback */
    fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
    fdt_add_providers(&fb);
    fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 1u);
    fdt_begin(&fb, "ov_st_big");
    fdt_prop_u32(&fb, "phandle", 200u);
    fdt_prop_str(&fb, "compatible", "test,shared");
    fdt_prop_str(&fb, "family", "none");
    fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
    fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
    fdt_add_hw_cfg(&fb, 0u, "st_big", "D3_SRAM4", 3600u, 64u, 0u, 0u);
    fdt_end(&fb); fdt_end(&fb); fdt_end(&fb);
    len = fdt_finish(&fb, blob, sizeof(blob));
    OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_OK);
    {
      os_dma_heap_info active_d3;
      OV_CHECK(os_dma_get_heap_info(1u, &active_d3, NULL, 0u).code == OS_OK);
      OV_CHECK(active_d3.alloc_count == 1u);
      OV_CHECK(active_d3.used_bytes > before[1].used_bytes);
    }

    os_platform_reset();
    OV_CHECK(os_dma_heap_count() == 0u);
  }
#else
  /* !CONFIG_OS_DMA: 1st CRefStorage succeeds via aligned heap, 2nd fails ->
   * rollback releases 1st buffer (verified leak-free under ASan).
   */
  fdt_begin_overlay_root(&fb, "test-h7-board", "stm32h723zg", "arm-cortex-m7", k_clock_hash);
  fdt_add_providers(&fb);
  fdt_begin(&fb, "devices"); fdt_prop_u32(&fb, "count", 2u);

  fdt_begin(&fb, "ov_st1");
  fdt_prop_u32(&fb, "phandle", 200u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "st1", "HOST_RAM", 256u, 64u, 0u, 0u);
  fdt_end(&fb);

  fdt_begin(&fb, "ov_st2");
  fdt_prop_u32(&fb, "phandle", 201u);
  fdt_prop_str(&fb, "compatible", "test,shared");
  fdt_prop_str(&fb, "family", "none");
  fdt_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fdt_begin(&fb, "resources"); fdt_prop_u32(&fb, "count", 0u); fdt_end(&fb);
  fdt_add_hw_cfg(&fb, 0u, "st2", "D3_SRAM4", 256u, 64u, 0u, 0u);
  fdt_end(&fb);

  fdt_end(&fb); fdt_end(&fb);
  len = fdt_finish(&fb, blob, sizeof(blob));
  OV_CHECK(os_platform_apply_dtb(blob, len).code == OS_DMA_UNREACHABLE);
  OV_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_OVERLAY_APPLIED) == 0u);
  os_platform_reset();
#endif
}

int main(void)
{
  test_happy_portability_and_reset();
  test_identity_and_rollback_retry();
  test_four_layer_conflicts_and_storage();
  test_phase2_partial_and_all_fail();
  test_concurrency_guards();
  test_security_regressions_and_bindself();
  test_phase1_partial_storage_oom_rollback();

  if (g_failures != 0u)
    {
      fprintf(stderr, "typed_dtb_overlay: FAIL (%u failures)\n", g_failures);
      return 1;
    }

#ifdef CONFIG_OS_DMA
  printf("typed_dtb_overlay (CONFIG_OS_DMA=1): PASS\n");
#else
  printf("typed_dtb_overlay_nodma (!CONFIG_OS_DMA): PASS\n");
#endif
  return 0;
}
