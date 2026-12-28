#ifndef _WIN32
#  ifndef _POSIX_C_SOURCE
#    define _POSIX_C_SOURCE 200809L
#  endif
#endif

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOGDI
#    define NOGDI
#  endif
#  include <Windows.h>
#  ifdef LC_NONE
#    undef LC_NONE
#  endif
#else
#  include <pthread.h>
#  include <time.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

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
#include <nuttx/typed/usb_spec.h>

#include <assert.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <stdatomic.h>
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

#define FDT_MAGIC      UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

/* Test provider & driver config types */
struct mock_clk_cfg
{
  uint32_t clk_id;
  uint64_t rate_hz;
};

struct mock_pin_item
{
  uintptr_t port_base;
  uint16_t pin_num;
  uint8_t af;
};

struct mock_pin_cfg
{
  const struct mock_pin_item *entries;
  uint32_t entry_count;
};

struct mock_irq_cfg
{
  int32_t irqn;
  uint8_t prio;
};

struct mock_dma_cfg
{
  uint32_t stream_id;
  uint32_t master_id;
};

struct mock_bus_hw_cfg
{
  uintptr_t reg_base;
  const char *label;
  const struct mock_dma_cfg *opt_dma;
  uint8_t *scratch;
};

struct mock_child_hw_cfg
{
  const os_device_desc *bus_ref;
  const os_provider *clk_prov_ref;
  int8_t signed_trim;
  bool fast_mode;
};

struct mock_uart_hw_cfg
{
  uintptr_t reg_base;
  const struct mock_dma_cfg *rx_dma;
};

struct mock_block_hw_cfg
{
  uintptr_t reg_base;
  uint8_t bus_width;
};

static int g_clk_active_count;
static int g_pin_active_count;
static int g_dma_active_count;
static uint32_t g_dma_reserved_mask;
static int g_irq_active_count;
static int g_irq_disable_calls;
static int g_irq_detach_calls;
static int g_irq_detach_saw_active;
static uint32_t g_probe_order[8];
static uint32_t g_probe_count;
static bool g_fail_uart_probe;
static bool g_fail_child_probe;
static bool g_fail_block_probe;
static struct mock_bus_hw_cfg g_captured_bus_cfg;
static struct mock_child_hw_cfg g_captured_child_cfg;
static struct mock_uart_hw_cfg g_captured_uart_cfg;
static struct mock_dma_cfg g_captured_uart_dma;
static struct mock_block_hw_cfg g_captured_block_cfg;
static const os_device_desc *g_captured_block_dev;

typedef enum lifecycle_event
{
  LC_NONE = 0u,
  LC_MEMORY_INIT,
  LC_MEMORY_SYNC,
  LC_PROBE_BUS_30,
  LC_PROBE_UART_30,
  LC_PROBE_CHILD_40,
  LC_CONSOLE_HANDOFF,
  LC_EARLY_RETIRE,
  LC_BOARD_LATE_HOOK
} lifecycle_event;

static lifecycle_event g_lifecycle_events[16];
static uint32_t g_lifecycle_count;
static bool g_trace_lifecycle;
static bool g_memory_windows_active;
static uint32_t g_synced_window_count;
static bool g_fail_memory_init;
static uint32_t g_reject_sync_window_count;
static bool g_fail_console_handoff;
static bool g_fail_board_late_hook;
static bool g_early_retired;
static int g_early_retire_clk_snapshot;
static bool g_stage0_early_claim_simulated;
static bool g_stage0_early_held;
static bool g_emergency_console_alive;
static os_uart g_lifecycle_console_uart;

static void record_lc(lifecycle_event ev)
{
  if (g_trace_lifecycle && g_lifecycle_count < 16u)
    {
      g_lifecycle_events[g_lifecycle_count++] = ev;
    }
}

static os_result mock_clk_en(const struct mock_clk_cfg *cfg)
{
  if (cfg == NULL || cfg->clk_id == 999u)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  g_clk_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_clk_dis(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_clk_active_count--;
  if (g_stage0_early_claim_simulated && g_clk_active_count <= 0)
    {
      g_emergency_console_alive = false;
    }
  return OS_RESULT_OK;
}

static os_result mock_clk_rate(const struct mock_clk_cfg *cfg, uint64_t *out)
{
  *out = cfg->rate_hz;
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_mock_clk_prov, struct mock_clk_cfg,
                  mock_clk_en, mock_clk_dis, mock_clk_rate);

static os_result mock_pin_apply(const struct mock_pin_cfg *cfg)
{
  if (cfg == NULL || cfg->entry_count == 0u || cfg->entries == NULL)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_GPIO, 0u, 0u };
    }
  g_pin_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_pin_rel(const struct mock_pin_cfg *cfg)
{
  (void)cfg;
  g_pin_active_count--;
  return OS_RESULT_OK;
}

OS_PIN_PROVIDER(g_mock_pin_prov, struct mock_pin_cfg,
                mock_pin_apply, mock_pin_rel);

static os_result mock_irq_en(const struct mock_irq_cfg *cfg)
{
  (void)cfg;
  g_irq_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_irq_dis(const struct mock_irq_cfg *cfg)
{
  (void)cfg;
  g_irq_disable_calls++;
  if (g_irq_active_count > 0)
    {
      g_irq_active_count--;
    }
  return OS_RESULT_OK;
}

static os_result mock_irq_att(const struct mock_irq_cfg *cfg, os_irq_listener *l)
{
  (void)cfg;
  if (l == NULL)
    {
      if (g_irq_active_count > 0)
        {
          g_irq_detach_saw_active++;
        }
      g_irq_detach_calls++;
    }
  return OS_RESULT_OK;
}

OS_IRQ_PROVIDER(g_mock_irq_prov, struct mock_irq_cfg,
                mock_irq_en, mock_irq_dis, mock_irq_att);

OS_DMA_PROVIDER_DECLARE(g_mock_dma_prov, struct mock_dma_cfg);

static os_result mock_dma_res(const struct mock_dma_cfg *cfg, os_dma_token *out)
{
  uint32_t bit;
  if (cfg == NULL || cfg->stream_id >= 32u)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  bit = 1u << cfg->stream_id;
  if ((g_dma_reserved_mask & bit) != 0u)
    {
      return (os_result){ OS_BUSY, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  g_dma_reserved_mask |= bit;
  out->provider = &g_mock_dma_prov.base;
  out->slot = cfg->stream_id;
  g_dma_active_count++;
  return OS_RESULT_OK;
}

static os_result mock_dma_rel(const os_dma_token *tok)
{
  if (tok != NULL && tok->slot < 32u)
    {
      g_dma_reserved_mask &= ~(1u << tok->slot);
    }
  g_dma_active_count--;
  return OS_RESULT_OK;
}

OS_DMA_PROVIDER(g_mock_dma_prov, struct mock_dma_cfg,
                mock_dma_res, mock_dma_rel);

static os_result noop_uart_cfg(os_uart_backend *hw, const os_uart_line *l, os_uart_line *a)
{
  (void)hw;
  if (g_stage0_early_claim_simulated && g_stage0_early_held)
    {
      g_stage0_early_held = false;
      g_clk_active_count--;
      if (g_clk_active_count <= 0)
        {
          g_emergency_console_alive = false;
        }
    }
  *a = *l;
  return OS_RESULT_OK;
}
static os_result noop_uart_rx_poll(os_uart_backend *hw,
                                   uint8_t *b,
                                   uint32_t c,
                                   os_deadline d,
                                   const volatile bool *af,
                                   os_uart_rx_info *o)
{
  (void)hw;
  (void)b;
  (void)c;
  (void)d;
  (void)af;
  if (o != NULL)
    {
      memset(o, 0, sizeof(*o));
    }
  return (os_result){ OS_TIMEOUT, OS_DOMAIN_UART, 0u, 0u };
}
static os_result noop_uart_rx_start_irq(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}
static os_result noop_uart_rx_start_dma(os_uart_backend *hw, uintptr_t r, uint32_t b)
{
  (void)hw;
  (void)r;
  (void)b;
  return OS_RESULT_OK;
}
static uint32_t noop_uart_rx_widx(os_uart_backend *hw)
{
  (void)hw;
  return 0u;
}
static os_result noop_uart_rx_stop(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}
static os_result noop_uart_tx_poll(os_uart_backend *hw,
                                   const uint8_t *b,
                                   uint32_t l,
                                   os_deadline d,
                                   const volatile bool *af,
                                   uint32_t *s)
{
  (void)hw;
  (void)b;
  (void)d;
  (void)af;
  if (s != NULL)
    {
      *s = l;
    }
  return OS_RESULT_OK;
}
static os_result noop_uart_tx_irq(os_uart_backend *hw, const uint8_t *b, uint32_t l)
{
  (void)hw;
  (void)b;
  (void)l;
  return OS_RESULT_OK;
}
static os_result noop_uart_tx_dma(os_uart_backend *hw, uintptr_t a, uint32_t l, bool last)
{
  (void)hw;
  (void)a;
  (void)l;
  (void)last;
  return OS_RESULT_OK;
}
static uint32_t noop_uart_tx_abort(os_uart_backend *hw)
{
  (void)hw;
  return 0u;
}
static os_result noop_uart_shutdown(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_noop_uart_ops =
{
  .configure = noop_uart_cfg,
  .tx_poll = noop_uart_tx_poll,
  .tx_irq = noop_uart_tx_irq,
  .tx_dma = noop_uart_tx_dma,
  .tx_abort = noop_uart_tx_abort,
  .rx_poll = noop_uart_rx_poll,
  .rx_start_irq = noop_uart_rx_start_irq,
  .rx_start_dma = noop_uart_rx_start_dma,
  .rx_write_index = noop_uart_rx_widx,
  .rx_stop = noop_uart_rx_stop,
  .shutdown = noop_uart_shutdown
};

static os_uart_backend g_noop_uart_hw = { .ops = &g_noop_uart_ops };

static os_result probe_bus(const os_device_desc *dev, const struct mock_bus_hw_cfg *cfg)
{
  (void)dev;
  if (g_trace_lifecycle && !g_memory_windows_active)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  g_captured_bus_cfg = *cfg;
  if (g_probe_count < 8u)
    {
      g_probe_order[g_probe_count++] = 1u;
    }
  record_lc(LC_PROBE_BUS_30);
  return OS_RESULT_OK;
}
OS_DRIVER(g_mock_bus_drv, struct mock_bus_hw_cfg, probe_bus);

static os_result probe_child(const os_device_desc *dev, const struct mock_child_hw_cfg *cfg)
{
  if (g_trace_lifecycle && !g_memory_windows_active)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  if (dev->parent == NULL || dev->parent->state != OS_DEVICE_STATE_READY)
    {
      return (os_result){ OS_DEPENDENCY_FAILED, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  if (g_fail_child_probe)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u };
    }
  g_captured_child_cfg = *cfg;
  if (g_probe_count < 8u)
    {
      g_probe_order[g_probe_count++] = 2u;
    }
  record_lc(LC_PROBE_CHILD_40);
  return OS_RESULT_OK;
}
OS_DRIVER_NO_MMIO_EX(g_mock_child_drv, struct mock_child_hw_cfg, probe_child, 0u, 1u);

static os_result probe_uart(const os_device_desc *dev, const struct mock_uart_hw_cfg *cfg)
{
  os_dma_token tok;
  if (g_trace_lifecycle && !g_memory_windows_active)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  if (g_fail_uart_probe)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
    }
  /* Verify DMA token was reserved prior to probe (line 414 & 445) */
  if (cfg->rx_dma != NULL && os_device_dma_token(dev, 0u, &tok).code != OS_OK)
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_UART, 0u, 0u };
    }
  g_captured_uart_cfg = *cfg;
  if (cfg->rx_dma != NULL)
    {
      g_captured_uart_dma = *cfg->rx_dma;
    }
  if (os_uart_register_device(dev, &g_noop_uart_hw).code != OS_OK)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
    }
  if (g_probe_count < 8u)
    {
      g_probe_order[g_probe_count++] = 3u;
    }
  record_lc(LC_PROBE_UART_30);
  return OS_RESULT_OK;
}
OS_DRIVER_NO_MMIO_EX(g_mock_uart_drv, struct mock_uart_hw_cfg, probe_uart, 0u, 1u);

static os_result noop_block_open(os_block_backend *hw,
                                 os_deadline deadline,
                                 uint32_t *out_media_gen)
{
  os_result res;
  (void)hw;
  (void)deadline;
  if (g_captured_block_dev != NULL)
    {
      res = os_device_clock_enable(g_captured_block_dev);
      if (res.code != OS_OK)
        {
          return res;
        }
      res = os_device_irq_enable(g_captured_block_dev);
      if (res.code != OS_OK)
        {
          os_device_clock_disable(g_captured_block_dev);
          return res;
        }
    }
  if (out_media_gen != NULL)
    {
      *out_media_gen = 1u;
    }
  return OS_RESULT_OK;
}
static void noop_block_close(os_block_backend *hw)
{
  (void)hw;
  if (g_captured_block_dev != NULL)
    {
      os_device_irq_disable(g_captured_block_dev);
      os_device_clock_disable(g_captured_block_dev);
    }
}
static void noop_block_abort(os_block_backend *hw)
{
  (void)hw;
}
static os_result noop_block_probe_media(os_block_backend *hw,
                                        bool allow_bus_xfer,
                                        os_deadline deadline,
                                        bool *out_present,
                                        bool *out_read_only,
                                        uint32_t *out_media_gen)
{
  (void)hw;
  (void)allow_bus_xfer;
  (void)deadline;
  *out_present = true;
  *out_read_only = false;
  *out_media_gen = 1u;
  return OS_RESULT_OK;
}
static os_result noop_block_get_info(os_block_backend *hw, os_block_info *out)
{
  (void)hw;
  memset(out, 0, sizeof(*out));
  out->sector_count = 65536u;
  out->sector_bytes = 512u;
  out->optimal_io_sectors = 8u;
  out->bus_hz = 50000000u;
  out->media_generation = 1u;
  out->flags = OS_BLOCK_FLAG_REMOVABLE | OS_BLOCK_FLAG_MEDIA_PRESENT |
               OS_BLOCK_FLAG_SUPPORTS_TRIM;
  out->media_kind = OS_BLOCK_MEDIA_SDHC;
  out->bus_width = 4u;
  out->manufacturer_id = 0x03u;
  memcpy(out->product_name, "SL16G", 6u);
  return OS_RESULT_OK;
}
static os_result noop_block_read(os_block_backend *hw,
                                 uint64_t start_lba,
                                 uint8_t *buf,
                                 uint32_t sector_count,
                                 os_deadline deadline)
{
  (void)hw;
  (void)start_lba;
  (void)deadline;
  memset(buf, 0x5Au, (size_t)sector_count * 512u);
  return OS_RESULT_OK;
}
static os_result noop_block_write(os_block_backend *hw,
                                  uint64_t start_lba,
                                  const uint8_t *buf,
                                  uint32_t sector_count,
                                  os_deadline deadline)
{
  (void)hw;
  (void)start_lba;
  (void)buf;
  (void)sector_count;
  (void)deadline;
  return OS_RESULT_OK;
}
static os_result noop_block_sync(os_block_backend *hw, os_deadline deadline)
{
  (void)hw;
  (void)deadline;
  return OS_RESULT_OK;
}
static os_result noop_block_trim(os_block_backend *hw,
                                 uint64_t start_lba,
                                 uint64_t sector_count,
                                 os_deadline deadline)
{
  (void)hw;
  (void)start_lba;
  (void)sector_count;
  (void)deadline;
  return OS_RESULT_OK;
}

static const os_block_backend_ops g_noop_block_ops =
{
  .open = noop_block_open,
  .close = noop_block_close,
  .abort = noop_block_abort,
  .probe_media = noop_block_probe_media,
  .get_info = noop_block_get_info,
  .read = noop_block_read,
  .write = noop_block_write,
  .sync = noop_block_sync,
  .trim = noop_block_trim
};

static os_block_backend g_noop_block_hw = { .ops = &g_noop_block_ops };

static os_result probe_block(const os_device_desc *dev, const struct mock_block_hw_cfg *cfg)
{
  if (g_trace_lifecycle && !g_memory_windows_active)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  if (g_fail_block_probe)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u };
    }
  g_captured_block_cfg = *cfg;
  g_captured_block_dev = dev;
  if (os_block_register_device(dev, &g_noop_block_hw).code != OS_OK)
    {
      g_captured_block_dev = NULL;
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_STORAGE, 0u, 0u };
    }
  if (g_probe_count < 8u)
    {
      g_probe_order[g_probe_count++] = 4u;
    }
  return OS_RESULT_OK;
}
OS_DRIVER_NO_MMIO_EX(g_mock_block_drv, struct mock_block_hw_cfg, probe_block, 0u, 1u);

/* Static decode tables */
static const os_dtb_field_desc g_clk_fields[] =
{
  { "clk_id", OS_DTB_FIELD_U32, offsetof(struct mock_clk_cfg, clk_id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "rate_hz", OS_DTB_FIELD_U64, offsetof(struct mock_clk_cfg, rate_hz), sizeof(uint64_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_pin_item_fields[] =
{
  { "port_base", OS_DTB_FIELD_UINTPTR, offsetof(struct mock_pin_item, port_base), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "pin_num", OS_DTB_FIELD_U16, offsetof(struct mock_pin_item, pin_num), sizeof(uint16_t), NULL, 0u, 0u, 0u, 0u },
  { "af", OS_DTB_FIELD_U8, offsetof(struct mock_pin_item, af), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_pin_fields[] =
{
  { "entries", OS_DTB_FIELD_ARRAY, offsetof(struct mock_pin_cfg, entries), sizeof(const struct mock_pin_item *),
    g_pin_item_fields, 3u, sizeof(struct mock_pin_item), 4u, 2u },
  { "entry_count", OS_DTB_FIELD_U32, offsetof(struct mock_pin_cfg, entry_count), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_irq_fields[] =
{
  { "irqn", OS_DTB_FIELD_I32, offsetof(struct mock_irq_cfg, irqn), sizeof(int32_t), NULL, 0u, 0u, 0u, 0u },
  { "prio", OS_DTB_FIELD_U8, offsetof(struct mock_irq_cfg, prio), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_dma_fields[] =
{
  { "stream_id", OS_DTB_FIELD_U32, offsetof(struct mock_dma_cfg, stream_id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "master_id", OS_DTB_FIELD_U32, offsetof(struct mock_dma_cfg, master_id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_bus_hw_fields[] =
{
  { "reg_base", OS_DTB_FIELD_UINTPTR, offsetof(struct mock_bus_hw_cfg, reg_base), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "label", OS_DTB_FIELD_STR, offsetof(struct mock_bus_hw_cfg, label), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "opt_dma", OS_DTB_FIELD_PTR_OR_NULL, offsetof(struct mock_bus_hw_cfg, opt_dma), sizeof(const struct mock_dma_cfg *),
    g_dma_fields, 2u, sizeof(struct mock_dma_cfg), 0u, 0u },
  { "scratch", OS_DTB_FIELD_REF_STORAGE, offsetof(struct mock_bus_hw_cfg, scratch), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_child_hw_fields[] =
{
  { "bus_ref", OS_DTB_FIELD_REF_NODE, offsetof(struct mock_child_hw_cfg, bus_ref), sizeof(const os_device_desc *), NULL, 0u, 0u, 0u, 0u },
  { "clk_prov_ref", OS_DTB_FIELD_REF_PROVIDER, offsetof(struct mock_child_hw_cfg, clk_prov_ref), sizeof(const os_provider *), NULL, 0u, 0u, 0u, 0u },
  { "signed_trim", OS_DTB_FIELD_I8, offsetof(struct mock_child_hw_cfg, signed_trim), sizeof(int8_t), NULL, 0u, 0u, 0u, 0u },
  { "fast_mode", OS_DTB_FIELD_BOOL, offsetof(struct mock_child_hw_cfg, fast_mode), sizeof(bool), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_uart_hw_fields[] =
{
  { "reg_base", OS_DTB_FIELD_UINTPTR, offsetof(struct mock_uart_hw_cfg, reg_base), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_dma", OS_DTB_FIELD_PTR_OR_NULL, offsetof(struct mock_uart_hw_cfg, rx_dma), sizeof(const struct mock_dma_cfg *),
    g_dma_fields, 2u, sizeof(struct mock_dma_cfg), 0u, 0u }
};

static const os_dtb_field_desc g_uart_line_fields[] =
{
  { "baudrate", OS_DTB_FIELD_U32, offsetof(os_uart_line, baudrate), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "data_bits", OS_DTB_FIELD_U8, offsetof(os_uart_line, data_bits), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "parity", OS_DTB_FIELD_U32, offsetof(os_uart_line, parity), sizeof(os_uart_parity), NULL, 0u, 0u, 0u, 0u },
  { "stop_half_bits", OS_DTB_FIELD_U8, offsetof(os_uart_line, stop_half_bits), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_family_dma_caps_fields[] =
{
  { "tx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_mode), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "tx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_master_id), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "tx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, tx_align_bytes), sizeof(uint16_t), NULL, 0u, 0u, 0u, 0u },
  { "tx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, tx_max_step_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_mode), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_master_id), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, rx_align_bytes), sizeof(uint16_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, rx_max_step_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "allow_bounce", OS_DTB_FIELD_BOOL, offsetof(os_family_dma_caps, allow_bounce), sizeof(bool), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_uart_fam_fields[] =
{
  { "initial_line", OS_DTB_FIELD_STRUCT, offsetof(os_uart_family_config_t, initial_line), sizeof(os_uart_line),
    g_uart_line_fields, 4u, sizeof(os_uart_line), 0u, 0u },
  { "rx_ring", OS_DTB_FIELD_REF_STORAGE, offsetof(os_uart_family_config_t, rx_ring), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "rx_ring_bytes", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, rx_ring_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, rx_mode), sizeof(os_uart_rx_mode), NULL, 0u, 0u, 0u, 0u },
  { "delimiter", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, delimiter), sizeof(os_uart_delimiter), NULL, 0u, 0u, 0u, 0u },
  { "max_packet_bytes", OS_DTB_FIELD_U32, offsetof(os_uart_family_config_t, max_packet_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_uart_family_config_t, dma), sizeof(os_family_dma_caps),
    g_family_dma_caps_fields, 9u, sizeof(os_family_dma_caps), 0u, 0u }
};

static const os_dtb_field_desc g_block_hw_fields[] =
{
  { "reg_base", OS_DTB_FIELD_UINTPTR, offsetof(struct mock_block_hw_cfg, reg_base), sizeof(uintptr_t), NULL, 0u, 0u, 0u, 0u },
  { "bus_width", OS_DTB_FIELD_U8, offsetof(struct mock_block_hw_cfg, bus_width), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_block_fam_fields[] =
{
  { "vfs_path", OS_DTB_FIELD_STR, offsetof(os_block_family_config_t, vfs_path), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_buf", OS_DTB_FIELD_REF_STORAGE, offsetof(os_block_family_config_t, bounce_buf), sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u },
  { "bounce_bytes", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, bounce_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "max_hz", OS_DTB_FIELD_U32, offsetof(os_block_family_config_t, max_hz), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_block_family_config_t, dma), sizeof(os_family_dma_caps),
    g_family_dma_caps_fields, 9u, sizeof(os_family_dma_caps), 0u, 0u }
};

static _Alignas(64) uint8_t g_test_d2_sram_arena[8192];
static _Alignas(64) uint8_t g_test_ro_arena[4096];

static os_memory_window g_test_windows[1];
static os_dma_heap_desc g_test_d2_heaps[1];
static os_memory_topology g_test_dma_topo;

static os_result install_test_dma_topology(void)
{
  memset(g_test_windows, 0, sizeof(g_test_windows));
  g_test_windows[0].name = "D2_SRAM1";
  g_test_windows[0].cpu_base = (uintptr_t)g_test_d2_sram_arena;
  g_test_windows[0].dma_base = (uintptr_t)g_test_d2_sram_arena;
  g_test_windows[0].size = sizeof(g_test_d2_sram_arena);
  g_test_windows[0].master_mask = 0x0Cu;
  g_test_windows[0].access = OS_MEMORY_ACCESS_RW;
  g_test_windows[0].cache_policy = OS_CACHE_POLICY_NONE;
  g_test_windows[0].cache_line_bytes = 32u;

  memset(g_test_d2_heaps, 0, sizeof(g_test_d2_heaps));
  g_test_d2_heaps[0].name = "test_d2_heap";
  g_test_d2_heaps[0].cpu_base = (uintptr_t)g_test_d2_sram_arena;
  g_test_d2_heaps[0].dma_base = (uintptr_t)g_test_d2_sram_arena;
  g_test_d2_heaps[0].size = sizeof(g_test_d2_sram_arena);
  g_test_d2_heaps[0].master_mask = 0x0Cu;
  g_test_d2_heaps[0].preference = OS_DMA_HEAP_ONCHIP_FAST;
  g_test_d2_heaps[0].use_krn_heap = false;

  memset(&g_test_dma_topo, 0, sizeof(g_test_dma_topo));
  g_test_dma_topo.windows = g_test_windows;
  g_test_dma_topo.window_count = 1u;
  g_test_dma_topo.heaps = g_test_d2_heaps;
  g_test_dma_topo.heap_count = 1u;
  return os_dma_set_memory_topology(&g_test_dma_topo);
}

static const os_family_entry g_test_families[] =
{
  {
    .name = "uart",
    .family = OS_FAMILY_UART,
    .family_config_size = sizeof(os_uart_family_config_t),
    .family_config_align = _Alignof(os_uart_family_config_t),
    .family_fields = g_uart_fam_fields,
    .family_field_count = 7u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED | OS_FAMILY_FLAG_CONSOLE_CAPABLE,
    .dev_align = _Alignof(os_uart_dev),
    .dev_stride = sizeof(os_uart_dev),
    .reset = os_uart_family_reset,
    .console_ops = &g_os_uart_console_ops
  },
  {
    .name = "block",
    .family = OS_FAMILY_BLOCK,
    .family_config_size = sizeof(os_block_family_config_t),
    .family_config_align = _Alignof(os_block_family_config_t),
    .family_fields = g_block_fam_fields,
    .family_field_count = 5u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_align = _Alignof(os_block_dev),
    .dev_stride = sizeof(os_block_dev),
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
    .dev_stride = 0u,
    .reset = NULL
  },
  {
    .name = "mtd",
    .family = OS_FAMILY_MTD,
    .family_config_size = 0u,
    .family_config_align = 1u,
    .family_fields = NULL,
    .family_field_count = 0u,
    .flags = 0u,
    .dev_align = 0u,
    .dev_stride = 0u,
    .reset = NULL
  }
};

static const os_driver_entry g_test_drivers[] =
{
  { .compatible = "test,bus",   .driver = &g_mock_bus_drv,   .hw_fields = g_bus_hw_fields,   .hw_field_count = 4u, .family = OS_FAMILY_SPI },
  { .compatible = "test,child", .driver = &g_mock_child_drv, .hw_fields = g_child_hw_fields, .hw_field_count = 4u, .family = OS_FAMILY_MTD },
  { .compatible = "test,uart",  .driver = &g_mock_uart_drv,  .hw_fields = g_uart_hw_fields,  .hw_field_count = 2u, .family = OS_FAMILY_UART },
  { .compatible = "test,block", .driver = &g_mock_block_drv, .hw_fields = g_block_hw_fields, .hw_field_count = 2u, .family = OS_FAMILY_BLOCK }
};

static const os_provider_entry g_test_providers[] =
{
  { "g_mock_clk_prov", &g_mock_clk_prov.base, g_clk_fields, 2u },
  { "g_mock_pin_prov", &g_mock_pin_prov.base, g_pin_fields, 2u },
  { "g_mock_irq_prov", &g_mock_irq_prov.base, g_irq_fields, 2u },
  { "g_mock_dma_prov", &g_mock_dma_prov.base, g_dma_fields, 2u }
};

static os_alias_entry g_test_aliases[] =
{
  { .alias = "debug",         .family = OS_FAMILY_UART,  .optional = false, .target = NULL, .compatible = NULL },
  { .alias = "storage",       .family = OS_FAMILY_MTD,   .optional = true,  .target = NULL, .compatible = NULL },
  { .alias = "optional_uart", .family = OS_FAMILY_UART,  .optional = true,  .target = NULL, .compatible = NULL },
  { .alias = "sdcard",        .family = OS_FAMILY_BLOCK, .optional = true,  .target = NULL, .compatible = NULL }
};

static const uint8_t k_test_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
  0x18u, 0x19u, 0x1Au, 0x1Bu, 0x1Cu, 0x1Du, 0x1Eu, 0x1Fu,
  0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u,
  0x28u, 0x29u, 0x2Au, 0x2Bu, 0x2Cu, 0x2Du, 0x2Eu, 0x2Fu
};

/* Minimal FDT builder for deterministic test & malformed vectors */
typedef struct fdt_buf
{
  uint8_t sblk[8192];
  size_t slen;
  uint8_t str[1024];
  size_t str_len;
  uint32_t crc_sblk_off;
  uint32_t fp_sblk_off;
} fdt_buf;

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
      const char *cur = (const char *)(fb->str + off);
      if (strcmp(cur, s) == 0)
        {
          return (uint32_t)off;
        }
      off += strlen(cur) + 1u;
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

static void fb_prop_empty(fdt_buf *fb, const char *name)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, 0u);
  fb_w32(fb, noff);
}

static void fb_prop_u32(fdt_buf *fb, const char *name, uint32_t v)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, 4u);
  fb_w32(fb, noff);
  fb_w32(fb, v);
}

static void fb_prop_u64(fdt_buf *fb, const char *name, uint64_t v)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, 8u);
  fb_w32(fb, noff);
  fb_w32(fb, (uint32_t)(v >> 32));
  fb_w32(fb, (uint32_t)(v & 0xFFFFFFFFu));
}

static void fb_prop_bytes(fdt_buf *fb, const char *name,
                          const uint8_t *data, size_t len)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, (uint32_t)len);
  fb_w32(fb, noff);
  memcpy(fb->sblk + fb->slen, data, len);
  fb->slen += len;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void fb_prop_str(fdt_buf *fb, const char *name, const char *s)
{
  fb_prop_bytes(fb, name, (const uint8_t *)s, strlen(s) + 1u);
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
          crc = (crc & 1u) != 0u ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static uint32_t finalize_fdt(const fdt_buf *fb,
                             uint8_t *out,
                             size_t out_cap,
                             uint32_t *out_crc_off,
                             uint32_t *out_fp_off)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + (uint32_t)fb->slen;
  uint32_t fdt_size = strings_off + (uint32_t)fb->str_len;
  uint32_t crc_off = struct_off + fb->crc_sblk_off;
  uint32_t fp_off = struct_off + fb->fp_sblk_off;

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
  if (out_crc_off != NULL)
    {
      *out_crc_off = crc_off;
    }
  if (out_fp_off != NULL)
    {
      *out_fp_off = fp_off;
    }
  return fdt_size;
}

typedef struct dtb_mut_opts
{
  const char *uart_compat;
  bool omit_debug_alias;
  bool mismatch_debug_family;
  bool cycle_parents;
  bool bad_bool_val;
  bool extra_unknown_prop;
  bool conflict_spi_uart_dma;
  bool emit_external_mem_windows;
  bool bad_legacy_dma_alloc_bit;
  bool overlap_mem_windows;
  bool non_uart_console;
  bool omit_chosen_console;
  bool tx_only_uart;
  uint32_t storage_bytes;
  uint32_t uart_rx_ring_bytes;
  uint32_t extra_devices;
  bool include_sd0;
  bool mismatch_sdcard_family;
  bool sd0_zero_bounce;
  const char *sd0_vfs_path;
  uint32_t sd0_bounce_slice_bytes;
  uint32_t sd0_bounce_cfg_bytes;
  uint32_t sd0_max_hz;
  bool flash0_full_resources;
} dtb_mut_opts;

static uint32_t g_last_crc_off;
static uint32_t g_last_fp_off;

static uint32_t build_test_dtb(const dtb_mut_opts *opt, uint8_t *out, size_t cap)
{
  fdt_buf fb;
  uint32_t dev_count = 3u + (opt->include_sd0 ? 1u : 0u) + opt->extra_devices;
  uint32_t e;

  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb.fp_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&fb, "board", "ics-stm32h723zg-test");

  if (opt->emit_external_mem_windows || opt->overlap_mem_windows ||
      opt->bad_legacy_dma_alloc_bit)
    {
      uint32_t item0_access = OS_MEMORY_ACCESS_RW;
      if (opt->bad_legacy_dma_alloc_bit)
        {
          item0_access = (uint32_t)(OS_MEMORY_ACCESS_RW | 0x8u);
        }

      fb_begin(&fb, "memory-windows");
      fb_prop_u32(&fb, "count", 3u);
      fb_begin(&fb, "item-0");
      fb_prop_str(&fb, "name", "D2_SRAM1");
      fb_prop_u64(&fb, "cpu-base", UINT64_C(0x30000000));
      fb_prop_u64(&fb, "dma-base", UINT64_C(0x30000000));
      fb_prop_u64(&fb, "size", UINT64_C(16384));
      fb_prop_u64(&fb, "master-mask", UINT64_C(0x0C));
      fb_prop_u32(&fb, "access", item0_access);
      fb_prop_u32(&fb, "cache-policy", OS_CACHE_POLICY_NONE);
      fb_prop_u32(&fb, "cache-line-bytes", 32u);
      fb_end(&fb);
      fb_begin(&fb, "item-1");
      fb_prop_str(&fb, "name", "FMC_SDRAM");
      fb_prop_u64(&fb, "cpu-base",
                  opt->overlap_mem_windows ? UINT64_C(0x30002000) : UINT64_C(0xC0000000));
      fb_prop_u64(&fb, "dma-base",
                  opt->overlap_mem_windows ? UINT64_C(0x30002000) : UINT64_C(0xC0000000));
      fb_prop_u64(&fb, "size", UINT64_C(0x02000000)); /* 32 MB */
      fb_prop_u64(&fb, "master-mask", UINT64_C(0x0C));
      fb_prop_u32(&fb, "access", OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE);
      fb_prop_u32(&fb, "cache-policy", OS_CACHE_POLICY_WRITE_BACK);
      fb_prop_u32(&fb, "cache-line-bytes", 32u);
      fb_end(&fb);
      fb_begin(&fb, "item-2");
      fb_prop_str(&fb, "name", "FLASH");
      fb_prop_u64(&fb, "cpu-base", UINT64_C(0x08000000));
      fb_prop_u64(&fb, "dma-base", UINT64_C(0x08000000));
      fb_prop_u64(&fb, "size", UINT64_C(0x00100000));
      fb_prop_u64(&fb, "master-mask", UINT64_C(0x0C));
      fb_prop_u32(&fb, "access", OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE);
      fb_prop_u32(&fb, "cache-policy", OS_CACHE_POLICY_WRITE_THROUGH);
      fb_prop_u32(&fb, "cache-line-bytes", 32u);
      fb_end(&fb);
      fb_end(&fb);
    }

  fb_begin(&fb, "chosen");
  if (!opt->omit_chosen_console)
    {
      fb_prop_str(&fb, "console", opt->non_uart_console ? "spi0" : "uart0");
      fb_prop_u32(&fb, "console-phandle", opt->non_uart_console ? 10u : 12u);
    }
  fb_end(&fb);

  fb_begin(&fb, "aliases");
  if (!opt->omit_debug_alias)
    {
      fb_prop_str(&fb, "debug", opt->mismatch_debug_family ? "spi0" : "uart0");
    }
  fb_prop_str(&fb, "storage", "flash0");
  if (opt->include_sd0 || opt->mismatch_sdcard_family)
    {
      fb_prop_str(&fb, "sdcard", opt->mismatch_sdcard_family ? "spi0" : "sd0");
    }
  fb_end(&fb);

  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 4u);
  fb_begin(&fb, "g_mock_clk_prov");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "g_mock_clk_prov");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&fb);
  fb_begin(&fb, "g_mock_pin_prov");
  fb_prop_u32(&fb, "phandle", 2u);
  fb_prop_str(&fb, "symbol", "g_mock_pin_prov");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_PIN);
  fb_end(&fb);
  fb_begin(&fb, "g_mock_irq_prov");
  fb_prop_u32(&fb, "phandle", 3u);
  fb_prop_str(&fb, "symbol", "g_mock_irq_prov");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_IRQ);
  fb_end(&fb);
  fb_begin(&fb, "g_mock_dma_prov");
  fb_prop_u32(&fb, "phandle", 4u);
  fb_prop_str(&fb, "symbol", "g_mock_dma_prov");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_DMA);
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", dev_count);

  /* Device 0: spi0 (stage 30) */
  fb_begin(&fb, "spi0");
  fb_prop_u32(&fb, "phandle", 10u);
  fb_prop_str(&fb, "compatible", "test,bus");
  fb_prop_str(&fb, "family", "spi");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  if (opt->cycle_parents)
    {
      fb_prop_u32(&fb, "parent", 11u);
    }
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", opt->conflict_spi_uart_dma ? 3u : 2u);
  fb_begin(&fb, "item-0");
  fb_prop_u32(&fb, "provider", 1u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "clk_id", 10u);
  fb_prop_u64(&fb, "rate_hz", UINT64_C(137500000));
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "item-1");
  fb_prop_u32(&fb, "provider", 2u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_PIN);
  fb_begin(&fb, "config");
  fb_begin(&fb, "entries");
  fb_prop_u32(&fb, "count", 2u);
  fb_begin(&fb, "item-0");
  fb_prop_u64(&fb, "port_base", UINT64_C(0x58021000));
  fb_prop_u32(&fb, "pin_num", 2u);
  fb_prop_u32(&fb, "af", 5u);
  fb_end(&fb);
  fb_begin(&fb, "item-1");
  fb_prop_u64(&fb, "port_base", UINT64_C(0x58021000));
  fb_prop_u32(&fb, "pin_num", 6u);
  fb_prop_u32(&fb, "af", 5u);
  fb_end(&fb);
  fb_end(&fb);
  fb_prop_u32(&fb, "entry_count", 2u);
  fb_end(&fb);
  fb_end(&fb);
  if (opt->conflict_spi_uart_dma)
    {
      fb_begin(&fb, "item-2");
      fb_prop_u32(&fb, "provider", 4u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_DMA);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "stream_id", 0u); /* Conflicts with uart0 stream_id 0! */
      fb_prop_u32(&fb, "master_id", 2u);
      fb_end(&fb);
      fb_end(&fb);
    }
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u64(&fb, "reg_base", UINT64_C(0x40013400));
  fb_prop_str(&fb, "label", "SPI4_BUS");
  fb_prop_empty(&fb, "opt_dma"); /* NULL pointer */
  fb_begin(&fb, "scratch");
  fb_prop_str(&fb, "storage-name", "spi0_scratch");
  fb_prop_u32(&fb, "bytes", opt->storage_bytes > 0u ? opt->storage_bytes : 256u);
  fb_prop_u32(&fb, "align", 32u);
  fb_prop_str(&fb, "memory-domain", "D2_SRAM1");
  fb_end(&fb);
  if (opt->extra_unknown_prop)
    {
      fb_prop_u32(&fb, "unexpected_field", 123u);
    }
  fb_end(&fb);
  fb_end(&fb);

  /* Device 1: flash0 (stage 40, parent = spi0) */
  fb_begin(&fb, "flash0");
  fb_prop_u32(&fb, "phandle", 11u);
  fb_prop_str(&fb, "compatible", "test,child");
  fb_prop_str(&fb, "family", "mtd");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_prop_u32(&fb, "parent", 10u);
  fb_begin(&fb, "resources");
  if (opt->flash0_full_resources)
    {
      fb_prop_u32(&fb, "count", 4u);
      fb_begin(&fb, "item-0");
      fb_prop_u32(&fb, "provider", 1u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "clk_id", 77u);
      fb_prop_u64(&fb, "rate_hz", UINT64_C(100000000));
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "item-1");
      fb_prop_u32(&fb, "provider", 2u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_PIN);
      fb_begin(&fb, "config");
      fb_begin(&fb, "entries");
      fb_prop_u32(&fb, "count", 1u);
      fb_begin(&fb, "item-0");
      fb_prop_u64(&fb, "port_base", UINT64_C(0x58021000));
      fb_prop_u32(&fb, "pin_num", 11u);
      fb_prop_u32(&fb, "af", 0u);
      fb_end(&fb);
      fb_end(&fb);
      fb_prop_u32(&fb, "entry_count", 1u);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "item-2");
      fb_prop_u32(&fb, "provider", 3u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_IRQ);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "irqn", 88u);
      fb_prop_u32(&fb, "prio", 9u);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "item-3");
      fb_prop_u32(&fb, "provider", 4u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_DMA);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "stream_id", 1u);
      fb_prop_u32(&fb, "master_id", 2u);
      fb_end(&fb);
      fb_end(&fb);
    }
  else
    {
      fb_prop_u32(&fb, "count", 0u);
    }
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u32(&fb, "bus_ref", 10u);
  fb_prop_u32(&fb, "clk_prov_ref", 1u);
  fb_prop_u32(&fb, "signed_trim", (uint32_t)(int32_t)-17);
  fb_prop_u32(&fb, "fast_mode", opt->bad_bool_val ? 2u : 1u);
  fb_end(&fb);
  fb_end(&fb);

  /* Device 2: uart0 (stage 30, with non-NULL rx_dma and D2_SRAM1 storage) */
  fb_begin(&fb, "uart0");
  fb_prop_u32(&fb, "phandle", 12u);
  fb_prop_str(&fb, "compatible", opt->uart_compat != NULL ? opt->uart_compat : "test,uart");
  fb_prop_str(&fb, "family", "uart");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 3u);
  fb_begin(&fb, "item-0");
  fb_prop_u32(&fb, "provider", 1u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "clk_id", 1u);
  fb_prop_u64(&fb, "rate_hz", UINT64_C(137500000));
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "item-1");
  fb_prop_u32(&fb, "provider", 3u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_IRQ);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "irqn", 37u);
  fb_prop_u32(&fb, "prio", 8u);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "item-2");
  fb_prop_u32(&fb, "provider", 4u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_DMA);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "stream_id", 0u);
  fb_prop_u32(&fb, "master_id", 2u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "family-config");
  fb_begin(&fb, "initial_line");
  fb_prop_u32(&fb, "baudrate", 115200u);
  fb_prop_u32(&fb, "data_bits", 8u);
  fb_prop_u32(&fb, "parity", OS_UART_PARITY_NONE);
  fb_prop_u32(&fb, "stop_half_bits", 2u);
  fb_end(&fb);
  if (opt->tx_only_uart)
    {
      fb_prop_empty(&fb, "rx_ring");
      fb_prop_u32(&fb, "rx_ring_bytes", 0u);
    }
  else
    {
      uint32_t rx_bytes = opt->uart_rx_ring_bytes > 0u ? opt->uart_rx_ring_bytes : 128u;
      fb_begin(&fb, "rx_ring");
      fb_prop_str(&fb, "storage-name", "uart0_rx_ring");
      fb_prop_u32(&fb, "bytes", rx_bytes);
      fb_prop_u32(&fb, "align", 32u);
      fb_prop_str(&fb, "memory-domain", "D2_SRAM1");
      fb_end(&fb);
      fb_prop_u32(&fb, "rx_ring_bytes", rx_bytes);
    }
  fb_prop_u32(&fb, "rx_mode", opt->tx_only_uart ? OS_UART_RX_DISABLED : OS_UART_RX_RAW);
  fb_prop_u32(&fb, "delimiter", OS_UART_DELIMITER_NONE);
  fb_prop_u32(&fb, "max_packet_bytes", 0u);
  fb_begin(&fb, "dma");
  fb_prop_u32(&fb, "tx_mode", OS_TRANSPORT_IRQ);
  fb_prop_u32(&fb, "tx_master_id", 0u);
  fb_prop_u32(&fb, "tx_align_bytes", 1u);
  fb_prop_u32(&fb, "tx_max_step_bytes", 0u);
  fb_prop_u32(&fb, "rx_mode", opt->tx_only_uart ? OS_TRANSPORT_POLL : OS_TRANSPORT_DMA);
  fb_prop_u32(&fb, "rx_master_id", opt->tx_only_uart ? 0u : 2u);
  fb_prop_u32(&fb, "rx_align_bytes", 1u);
  fb_prop_u32(&fb, "rx_max_step_bytes", opt->tx_only_uart ? 0u : 65535u);
  fb_prop_u32(&fb, "allow_bounce", 0u);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u64(&fb, "reg_base", UINT64_C(0x40011000));
  fb_begin(&fb, "rx_dma");
  fb_prop_u32(&fb, "stream_id", 0u);
  fb_prop_u32(&fb, "master_id", 2u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);

  /* Optional Device 3: sd0 (stage 30, OS_FAMILY_BLOCK, IDMA + 64B-aligned bounce slice) */
  if (opt->include_sd0)
    {
      const char *vfs_path = opt->sd0_vfs_path != NULL ? opt->sd0_vfs_path : "/dev/sd0";
      uint32_t b_slice = opt->sd0_bounce_slice_bytes > 0u ? opt->sd0_bounce_slice_bytes : 4096u;
      uint32_t b_cfg = opt->sd0_bounce_cfg_bytes > 0u ? opt->sd0_bounce_cfg_bytes : b_slice;
      uint32_t max_hz = opt->sd0_max_hz > 0u ? opt->sd0_max_hz : 50000000u;
      if (opt->sd0_max_hz == UINT32_MAX)
        {
          max_hz = 0u;
        }

      fb_begin(&fb, "sd0");
      fb_prop_u32(&fb, "phandle", 13u);
      fb_prop_str(&fb, "compatible", "test,block");
      fb_prop_str(&fb, "family", "block");
      fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
      fb_begin(&fb, "resources");
      fb_prop_u32(&fb, "count", 3u);
      fb_begin(&fb, "item-0");
      fb_prop_u32(&fb, "provider", 1u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "clk_id", 22u);
      fb_prop_u64(&fb, "rate_hz", UINT64_C(200000000));
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "item-1");
      fb_prop_u32(&fb, "provider", 2u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_PIN);
      fb_begin(&fb, "config");
      fb_begin(&fb, "entries");
      fb_prop_u32(&fb, "count", 1u);
      fb_begin(&fb, "item-0");
      fb_prop_u64(&fb, "port_base", UINT64_C(0x58020C00));
      fb_prop_u32(&fb, "pin_num", 6u);
      fb_prop_u32(&fb, "af", 11u);
      fb_end(&fb);
      fb_end(&fb);
      fb_prop_u32(&fb, "entry_count", 1u);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "item-2");
      fb_prop_u32(&fb, "provider", 3u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_IRQ);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "irqn", 124u);
      fb_prop_u32(&fb, "prio", 8u);
      fb_end(&fb);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "family-config");
      fb_prop_str(&fb, "vfs_path", vfs_path);
      if (opt->sd0_zero_bounce)
        {
          fb_prop_empty(&fb, "bounce_buf");
          fb_prop_u32(&fb, "bounce_bytes", 0u);
        }
      else
        {
          fb_begin(&fb, "bounce_buf");
          fb_prop_str(&fb, "storage-name", "sd0_bounce");
          fb_prop_u32(&fb, "bytes", b_slice);
          fb_prop_u32(&fb, "align", 64u);
          fb_prop_str(&fb, "memory-domain", "D2_SRAM1");
          fb_end(&fb);
          fb_prop_u32(&fb, "bounce_bytes", b_cfg);
        }
      fb_prop_u32(&fb, "max_hz", max_hz);
      fb_begin(&fb, "dma");
      fb_prop_u32(&fb, "tx_mode", OS_TRANSPORT_DMA);
      fb_prop_u32(&fb, "tx_master_id", 3u);
      fb_prop_u32(&fb, "tx_align_bytes", 4u);
      fb_prop_u32(&fb, "tx_max_step_bytes", 0x01FFFE00u);
      fb_prop_u32(&fb, "rx_mode", OS_TRANSPORT_DMA);
      fb_prop_u32(&fb, "rx_master_id", 3u);
      fb_prop_u32(&fb, "rx_align_bytes", 4u);
      fb_prop_u32(&fb, "rx_max_step_bytes", 0x01FFFE00u);
      fb_prop_u32(&fb, "allow_bounce", opt->sd0_zero_bounce ? 0u : 1u);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "hw-config");
      fb_prop_u64(&fb, "reg_base", UINT64_C(0x48022400));
      fb_prop_u32(&fb, "bus_width", 4u);
      fb_end(&fb);
      fb_end(&fb);
    }

  for (e = 0u; e < opt->extra_devices; e++)
    {
      char nm[16];
      snprintf(nm, sizeof(nm), "extra_%u", (unsigned)e);
      fb_begin(&fb, nm);
      fb_prop_u32(&fb, "phandle", 50u + e);
      fb_prop_str(&fb, "compatible", "test,bus");
      fb_prop_str(&fb, "family", "spi");
      fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
      fb_begin(&fb, "resources");
      fb_prop_u32(&fb, "count", 0u);
      fb_end(&fb);
      fb_begin(&fb, "hw-config");
      fb_prop_u64(&fb, "reg_base", UINT64_C(0x40000000));
      fb_prop_str(&fb, "label", "EXTRA");
      fb_prop_empty(&fb, "opt_dma");
      fb_begin(&fb, "scratch");
      fb_prop_str(&fb, "storage-name", "extra_scratch");
      fb_prop_u32(&fb, "bytes", 32u);
      fb_prop_u32(&fb, "align", 32u);
      fb_prop_str(&fb, "memory-domain", "D2_SRAM1");
      fb_end(&fb);
      fb_end(&fb);
      fb_end(&fb);
    }

  fb_end(&fb);
  fb_end(&fb);
  fb_w32(&fb, FDT_END);

  return finalize_fdt(&fb, out, cap, &g_last_crc_off, &g_last_fp_off);
}

static os_platform_boot_desc make_boot_desc(const uint8_t *default_dtb, uint32_t default_sz)
{
  os_platform_boot_desc bd;
  if (g_test_windows[0].name == NULL)
    {
      (void)install_test_dma_topology();
    }
  memset(&bd, 0, sizeof(bd));
  bd.drivers = g_test_drivers;
  bd.driver_count = 4u;
  bd.providers = g_test_providers;
  bd.provider_count = 4u;
  bd.families = g_test_families;
  bd.family_count = 4u;
  bd.memory_windows = g_test_windows;
  bd.memory_window_count = 1u;
  bd.aliases = g_test_aliases;
  bd.alias_count = 4u;
  bd.system_clock_hz = UINT64_C(550000000);
  bd.default_dtb = default_dtb;
  bd.default_dtb_size = default_sz;
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  return bd;
}

static void reset_counters(void)
{
  os_platform_reset();
  os_uart_family_reset();
  os_block_family_reset();
  os_dma_reset();
  (void)install_test_dma_topology();
  g_stage0_early_held = g_stage0_early_claim_simulated;
  g_emergency_console_alive = g_stage0_early_claim_simulated;
  g_clk_active_count = g_stage0_early_claim_simulated ? 1 : 0;
  g_pin_active_count = 0;
  g_dma_active_count = 0;
  g_dma_reserved_mask = 0u;
  g_irq_active_count = 0;
  g_irq_disable_calls = 0;
  g_irq_detach_calls = 0;
  g_irq_detach_saw_active = 0;
  g_probe_count = 0u;
  g_fail_uart_probe = false;
  g_fail_child_probe = false;
  g_fail_block_probe = false;
  memset(&g_captured_bus_cfg, 0, sizeof(g_captured_bus_cfg));
  memset(&g_captured_child_cfg, 0, sizeof(g_captured_child_cfg));
  memset(&g_captured_uart_cfg, 0, sizeof(g_captured_uart_cfg));
  memset(&g_captured_uart_dma, 0, sizeof(g_captured_uart_dma));
  memset(&g_captured_block_cfg, 0, sizeof(g_captured_block_cfg));
  g_captured_block_dev = NULL;
  memset(g_lifecycle_events, 0, sizeof(g_lifecycle_events));
  g_lifecycle_count = 0u;
  g_memory_windows_active = false;
  g_synced_window_count = 0u;
  g_early_retired = false;
  g_early_retire_clk_snapshot = -1;
  g_lifecycle_console_uart.v = 0u;
}

static os_result mock_memory_sync_hook(const os_memory_window *windows,
                                       uint32_t count)
{
  record_lc(LC_MEMORY_SYNC);
  /* memory_sync MUST execute strictly BEFORE any Stage 10..60 device probe! */
  if (g_probe_count != 0u)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  if (windows == NULL || count == 0u ||
      (g_reject_sync_window_count != 0u && count == g_reject_sync_window_count))
    {
      g_memory_windows_active = false;
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  {
    os_result tres = install_test_dma_topology();
    if (tres.code != OS_OK)
      {
        return tres;
      }
  }
  g_memory_windows_active = true;
  g_synced_window_count = count;
  return OS_RESULT_OK;
}

static os_result mock_memory_init_hook(const os_platform_boot_desc *boot_desc)
{
  record_lc(LC_MEMORY_INIT);
  /* memory_init MUST be the very first hook executed in os_platform_boot_late! */
  if (g_lifecycle_count != 1u || boot_desc == NULL ||
      boot_desc->memory_windows == NULL || boot_desc->memory_window_count == 0u)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  if (g_fail_memory_init)
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  /* Prior active boot MUST already be torn down before memory_init runs so
   * unconditional topology/heap re-init succeeds on both cold and hot reboot.
   */
  if (os_platform_device_count() != 0u)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  {
    os_result tres = install_test_dma_topology();
    if (tres.code != OS_OK)
      {
        return tres;
      }
  }
  os_platform_set_memory_sync_hook(mock_memory_sync_hook);
  g_memory_windows_active = true;
  g_synced_window_count = boot_desc->memory_window_count;
  return OS_RESULT_OK;
}

static os_result mock_console_handoff_hook(void)
{
  const os_device_desc *con_dev;
  os_result res;

  record_lc(LC_CONSOLE_HANDOFF);
  /* Console handoff MUST run AFTER all Stage 10..60 probes AND BEFORE early_retire! */
  if (g_probe_count != 3u || g_early_retired)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  con_dev = os_platform_chosen_console();
  if (con_dev == NULL)
    {
      /* Headless derived board DTB without chosen.console: release any boot
       * clock and return OS_OK so Step 4 early_retire releases Stage-0 console.
       */
      os_platform_release_console_boot_clock();
      return OS_RESULT_OK;
    }
  if (con_dev->state != OS_DEVICE_STATE_READY)
    {
      return (os_result){ OS_UNAVAILABLE, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  if (g_fail_console_handoff)
    {
      /* Deliberately do NOT call os_platform_release_console_boot_clock() here
       * so we verify os_platform_boot_late releases it deterministically!
       */
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0u, 0u };
    }
  /* Stage-0 early clock (+1) + chosen.console boot hold (+1) == 2 before open */
  if (g_clk_active_count != (g_stage0_early_claim_simulated ? 2 : 1) ||
      (g_stage0_early_claim_simulated && !g_emergency_console_alive))
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  res = os_uart_open_path("/dev/typed/uart0", &g_lifecycle_console_uart);
  if (res.code != OS_OK)
    {
      return res;
    }
  /* Opening session raised refcount 2 -> 3 and noop_uart_cfg retired Stage-0
   * early hold 3 -> 2 without ever gating clock to 0; now release boot hold -> 1!
   */
  if (g_clk_active_count != 2 ||
      (g_stage0_early_claim_simulated &&
       (g_stage0_early_held || !g_emergency_console_alive)))
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  os_platform_release_console_boot_clock();
  if (g_clk_active_count != 1 ||
      (g_stage0_early_claim_simulated && !g_emergency_console_alive))
    {
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  return OS_RESULT_OK;
}

static void mock_early_retire_hook(void)
{
  record_lc(LC_EARLY_RETIRE);
  if (g_stage0_early_claim_simulated && g_stage0_early_held)
    {
      g_stage0_early_held = false;
      g_clk_active_count--;
      if (g_clk_active_count <= 0)
        {
          g_emergency_console_alive = false;
        }
    }
  g_early_retired = true;
  g_early_retire_clk_snapshot = g_clk_active_count;
}

static os_result mock_board_late_hook(void)
{
  record_lc(LC_BOARD_LATE_HOOK);
  /* Board hook MUST run LAST, strictly after early_retire! */
  if (!g_early_retired)
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  if (g_fail_board_late_hook)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  return OS_RESULT_OK;
}

/* =========================================================================
 * Batch 1 tests: <nuttx/typed/usb_spec.h>, OS_DTB_FIELD_BYTES,
 *                OS_DTB_MAX_FAMILIES=32, and USB family name mapping
 * ========================================================================= */

struct mock_bytes_hw_cfg
{
  os_dtb_bytes desc;
  os_dtb_bytes ext;
};

static struct mock_bytes_hw_cfg g_captured_bytes_cfg;

static os_result probe_bytes_drv(const os_device_desc *dev,
                                 const struct mock_bytes_hw_cfg *cfg)
{
  (void)dev;
  g_captured_bytes_cfg = *cfg;
  return OS_RESULT_OK;
}
OS_DRIVER(g_mock_bytes_drv, struct mock_bytes_hw_cfg, probe_bytes_drv);

static const os_dtb_field_desc g_bytes_hw_fields[] =
{
  {
    "desc", OS_DTB_FIELD_BYTES,
    offsetof(struct mock_bytes_hw_cfg, desc), sizeof(os_dtb_bytes),
    NULL, 0u, 0u, 18u, 0u
  },
  {
    "ext", OS_DTB_FIELD_BYTES,
    offsetof(struct mock_bytes_hw_cfg, ext), sizeof(os_dtb_bytes),
    NULL, 0u, 0u, 0u, 0u
  }
};

typedef struct big_fdt_buf
{
  uint8_t sblk[24576];
  size_t slen;
  uint8_t str[1024];
  size_t str_len;
  uint32_t crc_sblk_off;
} big_fdt_buf;

static big_fdt_buf g_big_fb;
static uint8_t g_big_dtb[26624];
static uint8_t g_big_payload[16385];

static void bfb_w32(big_fdt_buf *fb, uint32_t v)
{
  write_be32(fb->sblk + fb->slen, v);
  fb->slen += 4u;
}

static uint32_t bfb_str_off(big_fdt_buf *fb, const char *s)
{
  size_t off = 0u;
  size_t nlen = strlen(s) + 1u;
  while (off < fb->str_len)
    {
      const char *cur = (const char *)(fb->str + off);
      if (strcmp(cur, s) == 0)
        {
          return (uint32_t)off;
        }
      off += strlen(cur) + 1u;
    }
  memcpy(fb->str + fb->str_len, s, nlen);
  off = fb->str_len;
  fb->str_len += nlen;
  return (uint32_t)off;
}

static void bfb_begin(big_fdt_buf *fb, const char *name)
{
  size_t nlen = strlen(name) + 1u;
  bfb_w32(fb, FDT_BEGIN_NODE);
  memcpy(fb->sblk + fb->slen, name, nlen);
  fb->slen += nlen;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void bfb_end(big_fdt_buf *fb)
{
  bfb_w32(fb, FDT_END_NODE);
}

static void bfb_prop_bytes(big_fdt_buf *fb, const char *name,
                           const uint8_t *data, size_t len)
{
  uint32_t noff = bfb_str_off(fb, name);
  bfb_w32(fb, FDT_PROP);
  bfb_w32(fb, (uint32_t)len);
  bfb_w32(fb, noff);
  if (len > 0u)
    {
      memcpy(fb->sblk + fb->slen, data, len);
      fb->slen += len;
    }
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void bfb_prop_u32(big_fdt_buf *fb, const char *name, uint32_t v)
{
  uint32_t noff = bfb_str_off(fb, name);
  bfb_w32(fb, FDT_PROP);
  bfb_w32(fb, 4u);
  bfb_w32(fb, noff);
  bfb_w32(fb, v);
}

static void bfb_prop_str(big_fdt_buf *fb, const char *name, const char *s)
{
  bfb_prop_bytes(fb, name, (const uint8_t *)s, strlen(s) + 1u);
}

static uint32_t build_bytes_test_dtb(const char *family_name,
                                     const uint8_t *desc_data, size_t desc_len,
                                     const uint8_t *ext_data, size_t ext_len)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off;
  uint32_t fdt_size;
  uint32_t crc_off;

  memset(&g_big_fb, 0, sizeof(g_big_fb));
  bfb_begin(&g_big_fb, "");
  bfb_prop_u32(&g_big_fb, "format-version", OS_DTB_FORMAT_VERSION);
  g_big_fb.crc_sblk_off = (uint32_t)(g_big_fb.slen + 12u);
  bfb_prop_u32(&g_big_fb, "crc32", 0u);
  bfb_prop_bytes(&g_big_fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  bfb_prop_str(&g_big_fb, "board", "bytes-test-board");

  bfb_begin(&g_big_fb, "chosen");
  bfb_end(&g_big_fb);

  bfb_begin(&g_big_fb, "aliases");
  bfb_end(&g_big_fb);

  bfb_begin(&g_big_fb, "providers");
  bfb_prop_u32(&g_big_fb, "count", 0u);
  bfb_end(&g_big_fb);

  bfb_begin(&g_big_fb, "devices");
  bfb_prop_u32(&g_big_fb, "count", 1u);

  bfb_begin(&g_big_fb, "usb0");
  bfb_prop_u32(&g_big_fb, "phandle", 1u);
  bfb_prop_str(&g_big_fb, "compatible", "test,bytes");
  bfb_prop_str(&g_big_fb, "family", family_name);
  bfb_prop_u32(&g_big_fb, "init-level", OS_INIT_LEVEL_BUS);

  bfb_begin(&g_big_fb, "resources");
  bfb_prop_u32(&g_big_fb, "count", 0u);
  bfb_end(&g_big_fb);

  bfb_prop_bytes(&g_big_fb, "family-config", NULL, 0u);

  bfb_begin(&g_big_fb, "hw-config");
  bfb_prop_bytes(&g_big_fb, "desc", desc_data, desc_len);
  bfb_prop_bytes(&g_big_fb, "ext", ext_data, ext_len);
  bfb_end(&g_big_fb);

  bfb_end(&g_big_fb); /* usb0 */
  bfb_end(&g_big_fb); /* devices */
  bfb_end(&g_big_fb); /* root */
  bfb_w32(&g_big_fb, FDT_END);

  strings_off = struct_off + (uint32_t)g_big_fb.slen;
  fdt_size = strings_off + (uint32_t)g_big_fb.str_len;
  crc_off = struct_off + g_big_fb.crc_sblk_off;
  if (fdt_size > sizeof(g_big_dtb))
    {
      return 0u;
    }

  memset(g_big_dtb, 0, fdt_size);
  write_be32(g_big_dtb + 0x00u, FDT_MAGIC);
  write_be32(g_big_dtb + 0x04u, fdt_size);
  write_be32(g_big_dtb + 0x08u, struct_off);
  write_be32(g_big_dtb + 0x0Cu, strings_off);
  write_be32(g_big_dtb + 0x10u, rsv_off);
  write_be32(g_big_dtb + 0x14u, 17u);
  write_be32(g_big_dtb + 0x18u, 16u);
  write_be32(g_big_dtb + 0x1Cu, 0u);
  write_be32(g_big_dtb + 0x20u, (uint32_t)g_big_fb.str_len);
  write_be32(g_big_dtb + 0x24u, (uint32_t)g_big_fb.slen);
  memcpy(g_big_dtb + struct_off, g_big_fb.sblk, g_big_fb.slen);
  memcpy(g_big_dtb + strings_off, g_big_fb.str, g_big_fb.str_len);
  write_be32(g_big_dtb + crc_off, crc32_ieee_slot(g_big_dtb, fdt_size, crc_off));
  return fdt_size;
}

static int test_dtb_bytes_and_families_capacity(void)
{
  static os_driver_entry bytes_drvs[] =
  {
    {
      .compatible = "test,bytes",
      .driver = &g_mock_bytes_drv,
      .hw_fields = g_bytes_hw_fields,
      .hw_field_count = 2u,
      .family = OS_FAMILY_USB_DEV
    }
  };
  static os_family_entry fam33[33];
  static const char *const usb_fam_names[5] =
  {
    "usb_dev", "usb_serial", "usb_bulk", "usb_msc", "usb_net"
  };
  static const os_family_kind usb_fam_kinds[5] =
  {
    OS_FAMILY_USB_DEV, OS_FAMILY_USB_SERIAL, OS_FAMILY_USB_BULK,
    OS_FAMILY_USB_MSC, OS_FAMILY_USB_NET
  };
  const uint8_t sample_desc[18] =
  {
    0x12u, 0x01u, 0x01u, 0x02u, 0xEFu, 0x02u, 0x01u, 0x40u,
    0x09u, 0x12u, 0x30u, 0x72u, 0x00u, 0x01u, 0x01u, 0x02u,
    0x03u, 0x01u
  };
  const uint8_t raw_setup[8] =
  {
    0x80u, 0x06u, 0x00u, 0x01u, 0x00u, 0x00u, 0x12u, 0x00u
  };
  os_usb_setup_packet setup;
  uint8_t endian_buf[4];
  os_platform_boot_desc bd;
  uint32_t dtb_len;
  uint32_t i;

  /* 1. Verify usb_spec.h, types.h, platform.h constants & helpers */
  TEST_CHECK(OS_DISCONNECTED == 22u);
  TEST_CHECK(OS_FAMILY_USB_DEV == 6u && OS_FAMILY_USB_NET == 10u);
  TEST_CHECK(OS_DTB_FIELD_BYTES == 19u);
  TEST_CHECK(sizeof(os_usb_setup_packet) == 8u);
  os_usb_parse_setup(raw_setup, &setup);
  TEST_CHECK(setup.bm_request_type == 0x80u &&
             setup.b_request == OS_USB_REQ_GET_DESCRIPTOR &&
             setup.w_value == 0x0100u &&
             setup.w_index == 0u &&
             setup.w_length == 18u);
  os_usb_put_le32(endian_buf, OS_USB_MSC_CBW_SIG);
  TEST_CHECK(os_usb_get_le32(endian_buf) == OS_USB_MSC_CBW_SIG);
  os_usb_put_be32(endian_buf, UINT32_C(0x12345678));
  TEST_CHECK(os_usb_get_be32(endian_buf) == UINT32_C(0x12345678));
  TEST_CHECK(os_usb_ep_num(os_usb_ep_addr_in(3u)) == 3u &&
             os_usb_ep_is_in(os_usb_ep_addr_in(3u)) &&
             !os_usb_ep_is_in(os_usb_ep_addr_out(3u)));

  /* Prepare 33 family entries (first 5 are the 5 USB families, index 5 is display, rest are valid kinds) */
  memset(fam33, 0, sizeof(fam33));
  for (i = 0u; i < 5u; i++)
    {
      fam33[i].name = usb_fam_names[i];
      fam33[i].family = usb_fam_kinds[i];
      fam33[i].family_config_align = 1u;
    }
  fam33[5].name = "display";
  fam33[5].family = OS_FAMILY_DISPLAY;
  fam33[5].family_config_align = 1u;
  for (i = 6u; i < 33u; i++)
    {
      fam33[i].name = "spi";
      fam33[i].family = OS_FAMILY_SPI;
      fam33[i].family_config_align = 1u;
    }

  memset(&bd, 0, sizeof(bd));
  bd.drivers = bytes_drvs;
  bd.driver_count = 1u;
  bd.families = fam33;
  bd.family_count = 32u; /* Exact OS_DTB_MAX_FAMILIES = 32 */
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

  /* 2. Normal 18B CBytes + empty 0B CBytes + 32 families capacity + all 5 USB family names */
  for (i = 0u; i < 5u; i++)
    {
      bytes_drvs[0].family = usb_fam_kinds[i];
      memset(&g_captured_bytes_cfg, 0, sizeof(g_captured_bytes_cfg));
      dtb_len = build_bytes_test_dtb(usb_fam_names[i], sample_desc, sizeof(sample_desc), NULL, 0u);
      TEST_CHECK(dtb_len > 0u);
      TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
      TEST_CHECK(g_captured_bytes_cfg.desc.len == sizeof(sample_desc));
      TEST_CHECK(g_captured_bytes_cfg.desc.data != NULL);
      TEST_CHECK(((uintptr_t)g_captured_bytes_cfg.desc.data & 3u) == 0u);
      TEST_CHECK(memcmp(g_captured_bytes_cfg.desc.data, sample_desc, sizeof(sample_desc)) == 0);
      TEST_CHECK(g_captured_bytes_cfg.ext.data == NULL && g_captured_bytes_cfg.ext.len == 0u);
      TEST_CHECK(os_platform_find_by_name("usb0") != NULL &&
                 os_platform_find_by_name("usb0")->family == usb_fam_kinds[i]);
    }

  /* 3. Positive: 33 families (> old OS_DTB_MAX_FAMILIES=32) now succeeds via
   *    dynamic decode_ctx allocation, while NULL pointer with count > 0 fails!
   */
  bytes_drvs[0].family = OS_FAMILY_USB_DEV;
  bd.family_count = 33u;
  dtb_len = build_bytes_test_dtb("usb_dev", sample_desc, sizeof(sample_desc), NULL, 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  bd.families = NULL;
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);
  bd.families = fam33;
  bd.family_count = 32u;

  /* 4. Negative: exceeding field max_count (19 > 18) -> OS_INVALID_ARGUMENT */
  for (i = 0u; i < sizeof(g_big_payload); i++)
    {
      g_big_payload[i] = (uint8_t)(i & 0xFFu);
    }
  dtb_len = build_bytes_test_dtb("usb_dev", g_big_payload, 19u, NULL, 0u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  /* 5. Boundary positive: exact 16384B hard limit succeeds */
  memset(&g_captured_bytes_cfg, 0, sizeof(g_captured_bytes_cfg));
  dtb_len = build_bytes_test_dtb("usb_dev", NULL, 0u, g_big_payload, OS_DTB_BYTES_MAX_LEN);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_captured_bytes_cfg.desc.data == NULL && g_captured_bytes_cfg.desc.len == 0u);
  TEST_CHECK(g_captured_bytes_cfg.ext.len == OS_DTB_BYTES_MAX_LEN &&
             g_captured_bytes_cfg.ext.data != NULL &&
             g_captured_bytes_cfg.ext.data[0] == g_big_payload[0] &&
             g_captured_bytes_cfg.ext.data[OS_DTB_BYTES_MAX_LEN - 1u] ==
               g_big_payload[OS_DTB_BYTES_MAX_LEN - 1u]);

  /* 6. Negative: exceeding 16384B hard limit (16385B) -> OS_INVALID_ARGUMENT */
  dtb_len = build_bytes_test_dtb("usb_dev", NULL, 0u, g_big_payload, OS_DTB_BYTES_MAX_LEN + 1u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  /* 7. Data-driven family table lookup: "display" and "none" succeed; unregistered fails */
  memset(&g_captured_bytes_cfg, 0, sizeof(g_captured_bytes_cfg));
  dtb_len = build_bytes_test_dtb("display", sample_desc, sizeof(sample_desc), NULL, 0u);
  TEST_CHECK(dtb_len > 0u);
  /* Driver family mismatch (USB_DEV vs DISPLAY) rejected with OS_TYPE_MISMATCH */
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_TYPE_MISMATCH);
  bytes_drvs[0].family = OS_FAMILY_DISPLAY;
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(os_platform_find_by_name("usb0") != NULL &&
             os_platform_find_by_name("usb0")->family == OS_FAMILY_DISPLAY);

  bytes_drvs[0].family = OS_FAMILY_NONE;
  dtb_len = build_bytes_test_dtb("none", sample_desc, sizeof(sample_desc), NULL, 0u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(os_platform_find_by_name("usb0") != NULL &&
             os_platform_find_by_name("usb0")->family == OS_FAMILY_NONE);

  dtb_len = build_bytes_test_dtb("unregistered_family", sample_desc, sizeof(sample_desc), NULL, 0u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_NOT_FOUND);

  os_platform_reset();
  return 0;
}

struct mock_priv_hw_cfg
{
  uint32_t instance_id;
};

struct mock_priv_state
{
  uint64_t magic;
  uint32_t instance_id;
  uint32_t probe_calls;
};

static uint32_t g_priv_probe_seen;
static bool g_priv_was_zeroed;

static os_result probe_priv_drv(const os_device_desc *dev,
                                const struct mock_priv_hw_cfg *cfg)
{
  struct mock_priv_state *st;
  const uint8_t *raw;
  size_t k;

  if (dev == NULL || cfg == NULL || dev->drv_priv == 0u)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }

  raw = (const uint8_t *)dev->drv_priv;
  for (k = 0u; k < sizeof(struct mock_priv_state); k++)
    {
      if (raw[k] != 0u)
        {
          g_priv_was_zeroed = false;
        }
    }

  st = (struct mock_priv_state *)dev->drv_priv;
  st->magic = UINT64_C(0xCAFEBABE00000000) | cfg->instance_id;
  st->instance_id = cfg->instance_id;
  st->probe_calls++;
  g_priv_probe_seen++;
  return OS_RESULT_OK;
}

OS_DRIVER_WITH_PRIV(g_mock_priv_drv,
                    struct mock_priv_hw_cfg,
                    struct mock_priv_state,
                    probe_priv_drv);

static os_result probe_priv_noop(const os_device_desc *dev,
                                 const uint8_t *raw_cfg)
{
  (void)dev;
  (void)raw_cfg;
  return OS_RESULT_OK;
}

static const os_driver g_bad_align_priv_drv =
{
  .name = "g_bad_align_priv_drv",
  .probe = probe_priv_noop,
  .hw_config_size = sizeof(struct mock_priv_hw_cfg),
  .hw_config_align = _Alignof(struct mock_priv_hw_cfg),
  .priv_size = sizeof(struct mock_priv_state),
  .priv_align = 0u
};

static const os_dtb_field_desc g_priv_hw_fields[] =
{
  {
    "instance_id",
    OS_DTB_FIELD_U32,
    offsetof(struct mock_priv_hw_cfg, instance_id),
    sizeof(uint32_t),
    NULL, 0u, 0u, 0u, 0u
  }
};

static uint32_t g_dyn_dma_reserved_count;

static os_result dyn_dma_res(const struct mock_dma_cfg *cfg, os_dma_token *out);
static os_result dyn_dma_rel(const os_dma_token *tok);
OS_DMA_PROVIDER_DECLARE(g_dyn_dma_prov, struct mock_dma_cfg);

static os_result dyn_dma_res(const struct mock_dma_cfg *cfg, os_dma_token *out)
{
  if (cfg == NULL)
    {
      return (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  out->provider = &g_dyn_dma_prov.base;
  out->slot = cfg->stream_id;
  g_dyn_dma_reserved_count++;
  return OS_RESULT_OK;
}

static os_result dyn_dma_rel(const os_dma_token *tok)
{
  (void)tok;
  if (g_dyn_dma_reserved_count > 0u)
    {
      g_dyn_dma_reserved_count--;
    }
  return OS_RESULT_OK;
}

OS_DMA_PROVIDER(g_dyn_dma_prov, struct mock_dma_cfg, dyn_dma_res, dyn_dma_rel);

static uint32_t build_priv_and_dma_dtb(uint32_t dev_count,
                                       uint32_t dma_per_dev)
{
  uint32_t crc_sblk_off;
  uint32_t struct_off;
  uint32_t strings_off;
  uint32_t fdt_size;
  uint32_t crc_off;
  uint32_t d;
  uint32_t r;

  memset(&g_big_fb, 0, sizeof(g_big_fb));
  bfb_begin(&g_big_fb, "");
  bfb_prop_u32(&g_big_fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)g_big_fb.slen + 12u;
  bfb_prop_u32(&g_big_fb, "crc32", 0u);
  bfb_prop_bytes(&g_big_fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  bfb_prop_str(&g_big_fb, "board", "priv-dma-test");

  bfb_begin(&g_big_fb, "chosen");
  bfb_end(&g_big_fb);

  bfb_begin(&g_big_fb, "aliases");
  bfb_end(&g_big_fb);

  bfb_begin(&g_big_fb, "providers");
  bfb_prop_u32(&g_big_fb, "count", dma_per_dev > 0u ? 1u : 0u);
  if (dma_per_dev > 0u)
    {
      bfb_begin(&g_big_fb, "g_dyn_dma_prov");
      bfb_prop_u32(&g_big_fb, "phandle", 10u);
      bfb_prop_str(&g_big_fb, "symbol", "g_dyn_dma_prov");
      bfb_prop_u32(&g_big_fb, "kind", OS_RESOURCE_DMA);
      bfb_end(&g_big_fb);
    }
  bfb_end(&g_big_fb);

  bfb_begin(&g_big_fb, "devices");
  bfb_prop_u32(&g_big_fb, "count", dev_count);
  for (d = 0u; d < dev_count; d++)
    {
      char dname[16];
      snprintf(dname, sizeof(dname), "pdev%u", (unsigned)d);
      bfb_begin(&g_big_fb, dname);
      bfb_prop_u32(&g_big_fb, "phandle", 100u + d);
      bfb_prop_str(&g_big_fb, "compatible", "test,priv");
      bfb_prop_str(&g_big_fb, "family", "none");
      bfb_prop_u32(&g_big_fb, "init-level", OS_INIT_LEVEL_BUS);
      bfb_begin(&g_big_fb, "resources");
      bfb_prop_u32(&g_big_fb, "count", dma_per_dev);
      for (r = 0u; r < dma_per_dev; r++)
        {
          char rname[16];
          snprintf(rname, sizeof(rname), "item-%u", (unsigned)r);
          bfb_begin(&g_big_fb, rname);
          bfb_prop_u32(&g_big_fb, "provider", 10u);
          bfb_prop_u32(&g_big_fb, "kind", OS_RESOURCE_DMA);
          bfb_begin(&g_big_fb, "config");
          bfb_prop_u32(&g_big_fb, "stream_id", d * dma_per_dev + r);
          bfb_prop_u32(&g_big_fb, "master_id", 1u);
          bfb_end(&g_big_fb);
          bfb_end(&g_big_fb);
        }
      bfb_end(&g_big_fb);
      bfb_begin(&g_big_fb, "family-config");
      bfb_end(&g_big_fb);
      bfb_begin(&g_big_fb, "hw-config");
      bfb_prop_u32(&g_big_fb, "instance_id", 1000u + d);
      bfb_end(&g_big_fb);
      bfb_end(&g_big_fb);
    }
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_w32(&g_big_fb, FDT_END);

  struct_off = 56u;
  strings_off = struct_off + (uint32_t)g_big_fb.slen;
  fdt_size = strings_off + (uint32_t)g_big_fb.str_len;
  if (fdt_size > sizeof(g_big_dtb))
    {
      return 0u;
    }

  memset(g_big_dtb, 0, fdt_size);
  write_be32(g_big_dtb + 0x00u, FDT_MAGIC);
  write_be32(g_big_dtb + 0x04u, fdt_size);
  write_be32(g_big_dtb + 0x08u, struct_off);
  write_be32(g_big_dtb + 0x0Cu, strings_off);
  write_be32(g_big_dtb + 0x10u, 40u);
  write_be32(g_big_dtb + 0x14u, 17u);
  write_be32(g_big_dtb + 0x18u, 16u);
  write_be32(g_big_dtb + 0x20u, (uint32_t)g_big_fb.str_len);
  write_be32(g_big_dtb + 0x24u, (uint32_t)g_big_fb.slen);
  memcpy(g_big_dtb + struct_off, g_big_fb.sblk, g_big_fb.slen);
  memcpy(g_big_dtb + strings_off, g_big_fb.str, g_big_fb.str_len);
  crc_off = struct_off + crc_sblk_off;
  write_be32(g_big_dtb + crc_off, crc32_ieee_slot(g_big_dtb, fdt_size, crc_off));
  return fdt_size;
}

static int test_drv_priv_pool_and_dynamic_caps(void)
{
  static const os_provider_entry pprovs[] =
  {
    { "g_dyn_dma_prov", &g_dyn_dma_prov.base, g_dma_fields, 2u }
  };
  os_driver_entry drvs[1];
  os_platform_boot_desc bd;
  uint32_t dtb_len;
  const os_device_desc *d0;
  const os_device_desc *d1;
  const os_device_desc *d2;
  const os_device_desc *d3;
  const struct mock_priv_state *st0;
  const struct mock_priv_state *st1;
  uint32_t iter;

  /* 1. Verify OS_DRIVER vs OS_DRIVER_WITH_PRIV metadata */
  TEST_CHECK(g_mock_bus_drv.priv_size == 0u && g_mock_bus_drv.priv_align == 0u);
  TEST_CHECK(g_mock_priv_drv.priv_size == sizeof(struct mock_priv_state));
  TEST_CHECK(g_mock_priv_drv.priv_align == _Alignof(struct mock_priv_state));

  memset(drvs, 0, sizeof(drvs));
  drvs[0].compatible = "test,priv";
  drvs[0].driver = &g_mock_priv_drv;
  drvs[0].hw_fields = g_priv_hw_fields;
  drvs[0].hw_field_count = 1u;
  drvs[0].family = OS_FAMILY_NONE;

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 1u;
  bd.providers = pprovs;
  bd.provider_count = 1u;
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

  /* 2. Dynamic 2-instance drv_priv allocation + alignment + zero-init */
  g_priv_probe_seen = 0u;
  g_priv_was_zeroed = true;
  dtb_len = build_priv_and_dma_dtb(2u, 0u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_priv_probe_seen == 2u);
  TEST_CHECK(g_priv_was_zeroed);

  d0 = os_platform_find_by_name("pdev0");
  d1 = os_platform_find_by_name("pdev1");
  TEST_CHECK(d0 != NULL && d1 != NULL);
  TEST_CHECK(d0->drv_priv != 0u && d1->drv_priv != 0u);
  TEST_CHECK(d0->drv_priv != d1->drv_priv);
  TEST_CHECK((d0->drv_priv & (_Alignof(struct mock_priv_state) - 1u)) == 0u);
  TEST_CHECK((d1->drv_priv & (_Alignof(struct mock_priv_state) - 1u)) == 0u);
  st0 = (const struct mock_priv_state *)d0->drv_priv;
  st1 = (const struct mock_priv_state *)d1->drv_priv;
  TEST_CHECK(st0->magic == UINT64_C(0xCAFEBABE000003E8) && st0->instance_id == 1000u && st0->probe_calls == 1u);
  TEST_CHECK(st1->magic == UINT64_C(0xCAFEBABE000003E9) && st1->instance_id == 1001u && st1->probe_calls == 1u);

  /* 3. Dynamic scaling beyond prior static cap (4 instances without any priv_pool!) */
  g_priv_probe_seen = 0u;
  g_priv_was_zeroed = true;
  dtb_len = build_priv_and_dma_dtb(4u, 0u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_priv_probe_seen == 4u && g_priv_was_zeroed);
  d2 = os_platform_find_by_name("pdev2");
  d3 = os_platform_find_by_name("pdev3");
  TEST_CHECK(d2 != NULL && d3 != NULL && d2->drv_priv != 0u && d3->drv_priv != 0u &&
             d2->drv_priv != d3->drv_priv);

  /* 4. Zero priv_align in driver -> OS_ALIGNMENT_ERROR */
  drvs[0].driver = &g_bad_align_priv_drv;
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_ALIGNMENT_ERROR);
  drvs[0].driver = &g_mock_priv_drv;

  /* 5. Dynamic DMA binding table > 64 streams (70 DMA resources across 2 devices!) */
  g_dyn_dma_reserved_count = 0u;
  dtb_len = build_priv_and_dma_dtb(2u, 35u);
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_dma_reserved_count == 70u);
  {
    os_dma_token tok;
    d1 = os_platform_find_by_name("pdev1");
    TEST_CHECK(d1 != NULL);
    TEST_CHECK(os_device_dma_token(d1, 34u, &tok).code == OS_OK);
    TEST_CHECK(tok.slot == 69u);
  }
  os_platform_reset();
  TEST_CHECK(g_dyn_dma_reserved_count == 0u);

  /* 6. Repeated decode/boot cycles (both success & failure) -> 0 ASan leaks */
  for (iter = 0u; iter < 12u; iter++)
    {
      TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
      TEST_CHECK(g_dyn_dma_reserved_count == 70u);
      drvs[0].driver = &g_bad_align_priv_drv;
      TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_ALIGNMENT_ERROR);
      TEST_CHECK(g_dyn_dma_reserved_count == 0u);
      drvs[0].driver = &g_mock_priv_drv;
    }

  os_platform_reset();
  return 0;
}

struct mock_scalar_arr_hw_cfg
{
  const uint8_t  *u8_items;
  uint32_t        u8_count;
  const int8_t   *i8_items;
  uint32_t        i8_count;
  const uint16_t *u16_items;
  uint32_t        u16_count;
  const uint32_t *u32_items;
  uint32_t        u32_count;
  const uint64_t *u64_items;
  uint32_t        u64_count;
  const bool     *bool_items;
  uint32_t        bool_count;
};

static struct mock_scalar_arr_hw_cfg g_captured_sarr_cfg;

static os_result probe_sarr_drv(const os_device_desc *dev,
                                const struct mock_scalar_arr_hw_cfg *cfg)
{
  (void)dev;
  g_captured_sarr_cfg = *cfg;
  return OS_RESULT_OK;
}
OS_DRIVER(g_mock_sarr_drv, struct mock_scalar_arr_hw_cfg, probe_sarr_drv);

static const os_dtb_field_desc g_sarr_hw_fields[] =
{
  { "u8_items", OS_DTB_FIELD_ARRAY_U8, offsetof(struct mock_scalar_arr_hw_cfg, u8_items),
    sizeof(const uint8_t *), NULL, 0u, sizeof(uint8_t), 4u, 2u },
  { "u8_count", OS_DTB_FIELD_U32, offsetof(struct mock_scalar_arr_hw_cfg, u8_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "i8_items", OS_DTB_FIELD_ARRAY_I8, offsetof(struct mock_scalar_arr_hw_cfg, i8_items),
    sizeof(const int8_t *), NULL, 0u, sizeof(int8_t), 4u, 4u },
  { "i8_count", OS_DTB_FIELD_U32, offsetof(struct mock_scalar_arr_hw_cfg, i8_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "u16_items", OS_DTB_FIELD_ARRAY_U16, offsetof(struct mock_scalar_arr_hw_cfg, u16_items),
    sizeof(const uint16_t *), NULL, 0u, sizeof(uint16_t), 4u, 6u },
  { "u16_count", OS_DTB_FIELD_U32, offsetof(struct mock_scalar_arr_hw_cfg, u16_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "u32_items", OS_DTB_FIELD_ARRAY_U32, offsetof(struct mock_scalar_arr_hw_cfg, u32_items),
    sizeof(const uint32_t *), NULL, 0u, sizeof(uint32_t), 4u, 8u },
  { "u32_count", OS_DTB_FIELD_U32, offsetof(struct mock_scalar_arr_hw_cfg, u32_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "u64_items", OS_DTB_FIELD_ARRAY_U64, offsetof(struct mock_scalar_arr_hw_cfg, u64_items),
    sizeof(const uint64_t *), NULL, 0u, sizeof(uint64_t), 4u, 10u },
  { "u64_count", OS_DTB_FIELD_U32, offsetof(struct mock_scalar_arr_hw_cfg, u64_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "bool_items", OS_DTB_FIELD_ARRAY_BOOL, offsetof(struct mock_scalar_arr_hw_cfg, bool_items),
    sizeof(const bool *), NULL, 0u, sizeof(bool), 4u, 12u },
  { "bool_count", OS_DTB_FIELD_U32, offsetof(struct mock_scalar_arr_hw_cfg, bool_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static uint32_t build_sarr_dtb(const uint8_t *u8_raw, size_t u8_len, uint32_t u8_cnt,
                               const uint8_t *i8_raw, size_t i8_len, uint32_t i8_cnt,
                               const uint8_t *u16_raw, size_t u16_len, uint32_t u16_cnt,
                               const uint8_t *u32_raw, size_t u32_len, uint32_t u32_cnt,
                               const uint8_t *u64_raw, size_t u64_len, uint32_t u64_cnt,
                               const uint8_t *bool_raw, size_t bool_len, uint32_t bool_cnt,
                               uint8_t *out_dtb, size_t out_cap)
{
  memset(&g_big_fb, 0, sizeof(g_big_fb));
  bfb_begin(&g_big_fb, "");
  bfb_prop_u32(&g_big_fb, "format-version", OS_DTB_FORMAT_VERSION);
  g_big_fb.crc_sblk_off = (uint32_t)g_big_fb.slen + 12u;
  bfb_prop_u32(&g_big_fb, "crc32", 0u);
  bfb_prop_bytes(&g_big_fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  bfb_prop_str(&g_big_fb, "board", "sarr-board");
  bfb_begin(&g_big_fb, "chosen"); bfb_end(&g_big_fb);
  bfb_begin(&g_big_fb, "aliases"); bfb_end(&g_big_fb);
  bfb_begin(&g_big_fb, "providers"); bfb_prop_u32(&g_big_fb, "count", 0u); bfb_end(&g_big_fb);
  bfb_begin(&g_big_fb, "devices");
  bfb_prop_u32(&g_big_fb, "count", 1u);
  bfb_begin(&g_big_fb, "sarr0");
  bfb_prop_u32(&g_big_fb, "phandle", 1u);
  bfb_prop_str(&g_big_fb, "compatible", "mock,sarr");
  bfb_prop_str(&g_big_fb, "family", "none");
  bfb_prop_str(&g_big_fb, "driver-symbol", "g_mock_sarr_drv");
  bfb_prop_u32(&g_big_fb, "init-level", OS_INIT_LEVEL_BUS);
  bfb_begin(&g_big_fb, "resources"); bfb_prop_u32(&g_big_fb, "count", 0u); bfb_end(&g_big_fb);
  bfb_prop_bytes(&g_big_fb, "family-config", NULL, 0u);
  bfb_begin(&g_big_fb, "hw-config");
  bfb_prop_bytes(&g_big_fb, "u8_items", u8_raw, u8_len);
  bfb_prop_u32(&g_big_fb, "u8_count", u8_cnt);
  bfb_prop_bytes(&g_big_fb, "i8_items", i8_raw, i8_len);
  bfb_prop_u32(&g_big_fb, "i8_count", i8_cnt);
  bfb_prop_bytes(&g_big_fb, "u16_items", u16_raw, u16_len);
  bfb_prop_u32(&g_big_fb, "u16_count", u16_cnt);
  bfb_prop_bytes(&g_big_fb, "u32_items", u32_raw, u32_len);
  bfb_prop_u32(&g_big_fb, "u32_count", u32_cnt);
  bfb_prop_bytes(&g_big_fb, "u64_items", u64_raw, u64_len);
  bfb_prop_u32(&g_big_fb, "u64_count", u64_cnt);
  bfb_prop_bytes(&g_big_fb, "bool_items", bool_raw, bool_len);
  bfb_prop_u32(&g_big_fb, "bool_count", bool_cnt);
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_w32(&g_big_fb, FDT_END);

  {
    uint32_t rsv_off = 40u;
    uint32_t struct_off = 56u;
    uint32_t strings_off = struct_off + (uint32_t)g_big_fb.slen;
    uint32_t fdt_size = strings_off + (uint32_t)g_big_fb.str_len;
    uint32_t crc_off = struct_off + g_big_fb.crc_sblk_off;
    if (fdt_size > out_cap)
      {
        return 0u;
      }
    memset(out_dtb, 0, fdt_size);
    write_be32(out_dtb + 0x00u, FDT_MAGIC);
    write_be32(out_dtb + 0x04u, fdt_size);
    write_be32(out_dtb + 0x08u, struct_off);
    write_be32(out_dtb + 0x0Cu, strings_off);
    write_be32(out_dtb + 0x10u, rsv_off);
    write_be32(out_dtb + 0x14u, 17u);
    write_be32(out_dtb + 0x18u, 16u);
    write_be32(out_dtb + 0x1Cu, 0u);
    write_be32(out_dtb + 0x20u, (uint32_t)g_big_fb.str_len);
    write_be32(out_dtb + 0x24u, (uint32_t)g_big_fb.slen);
    memcpy(out_dtb + struct_off, g_big_fb.sblk, g_big_fb.slen);
    memcpy(out_dtb + strings_off, g_big_fb.str, g_big_fb.str_len);
    write_be32(out_dtb + crc_off, crc32_ieee_slot(out_dtb, fdt_size, crc_off));
    return fdt_size;
  }
}

static int test_scalar_cell_array_decoding(void)
{
  static const os_driver_entry sarr_drivers[] =
  {
    {
      .compatible = "mock,sarr",
      .driver = &g_mock_sarr_drv,
      .hw_fields = g_sarr_hw_fields,
      .hw_field_count = (uint16_t)(sizeof(g_sarr_hw_fields) / sizeof(g_sarr_hw_fields[0])),
      .family = OS_FAMILY_NONE
    }
  };
  os_platform_boot_desc bd;
  uint8_t u8_cells[12];
  uint8_t i8_cells[8];
  uint8_t u16_cells[12];
  uint8_t u32_cells[8];
  uint8_t u64_cells[16];
  uint8_t bool_cells[8];
  uint8_t bad_cells[20];
  uint32_t dtb_len;

  memset(&bd, 0, sizeof(bd));
  bd.drivers = sarr_drivers;
  bd.driver_count = 1u;
  bd.system_clock_hz = 100000000ULL;
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

  /* 1. Empty scalar cell arrays (0-byte properties) -> NULL pointers + 0 counts */
  memset(&g_captured_sarr_cfg, 0xA5, sizeof(g_captured_sarr_cfg));
  dtb_len = build_sarr_dtb(NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_captured_sarr_cfg.u8_items == NULL && g_captured_sarr_cfg.u8_count == 0u);
  TEST_CHECK(g_captured_sarr_cfg.i8_items == NULL && g_captured_sarr_cfg.i8_count == 0u);
  TEST_CHECK(g_captured_sarr_cfg.u16_items == NULL && g_captured_sarr_cfg.u16_count == 0u);
  TEST_CHECK(g_captured_sarr_cfg.u32_items == NULL && g_captured_sarr_cfg.u32_count == 0u);
  TEST_CHECK(g_captured_sarr_cfg.u64_items == NULL && g_captured_sarr_cfg.u64_count == 0u);
  TEST_CHECK(g_captured_sarr_cfg.bool_items == NULL && g_captured_sarr_cfg.bool_count == 0u);

  /* 2. Multi-element valid scalar cell arrays across u8/i8/u16/u32/u64/bool */
  write_be32(u8_cells + 0u, 0u);
  write_be32(u8_cells + 4u, 42u);
  write_be32(u8_cells + 8u, 255u);
  write_be32(i8_cells + 0u, (uint32_t)(int32_t)-128);
  write_be32(i8_cells + 4u, 127u);
  write_be32(u16_cells + 0u, 16u);
  write_be32(u16_cells + 4u, 224u);
  write_be32(u16_cells + 8u, 65535u);
  write_be32(u32_cells + 0u, 0x0007C309u);
  write_be32(u32_cells + 4u, 0x003FFFFFu);
  write_be32(u64_cells + 0u, 0x11223344u);
  write_be32(u64_cells + 4u, 0x55667788u);
  write_be32(u64_cells + 8u, 0xCAFEBABEu);
  write_be32(u64_cells + 12u, 0xDEADBEEFu);
  write_be32(bool_cells + 0u, 0u);
  write_be32(bool_cells + 4u, 1u);

  dtb_len = build_sarr_dtb(u8_cells, sizeof(u8_cells), 3u,
                           i8_cells, sizeof(i8_cells), 2u,
                           u16_cells, sizeof(u16_cells), 3u,
                           u32_cells, sizeof(u32_cells), 2u,
                           u64_cells, sizeof(u64_cells), 2u,
                           bool_cells, sizeof(bool_cells), 2u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_captured_sarr_cfg.u8_count == 3u &&
             g_captured_sarr_cfg.u8_items[0] == 0u &&
             g_captured_sarr_cfg.u8_items[1] == 42u &&
             g_captured_sarr_cfg.u8_items[2] == 255u);
  TEST_CHECK(g_captured_sarr_cfg.i8_count == 2u &&
             g_captured_sarr_cfg.i8_items[0] == -128 &&
             g_captured_sarr_cfg.i8_items[1] == 127);
  TEST_CHECK(g_captured_sarr_cfg.u16_count == 3u &&
             g_captured_sarr_cfg.u16_items[0] == 16u &&
             g_captured_sarr_cfg.u16_items[1] == 224u &&
             g_captured_sarr_cfg.u16_items[2] == 65535u);
  TEST_CHECK(g_captured_sarr_cfg.u32_count == 2u &&
             g_captured_sarr_cfg.u32_items[0] == 0x0007C309u &&
             g_captured_sarr_cfg.u32_items[1] == 0x003FFFFFu);
  TEST_CHECK(g_captured_sarr_cfg.u64_count == 2u &&
             g_captured_sarr_cfg.u64_items[0] == 0x1122334455667788ULL &&
             g_captured_sarr_cfg.u64_items[1] == 0xCAFEBABEDEADBEEFULL);
  TEST_CHECK(g_captured_sarr_cfg.bool_count == 2u &&
             g_captured_sarr_cfg.bool_items[0] == false &&
             g_captured_sarr_cfg.bool_items[1] == true);

  /* 3. Misaligned byte length rejection (5 bytes for 32-bit cells, 12 bytes for 64-bit cells) */
  memset(bad_cells, 0, sizeof(bad_cells));
  dtb_len = build_sarr_dtb(bad_cells, 5u, 1u, NULL, 0u, 0u, NULL, 0u, 0u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_TYPE_MISMATCH);

  dtb_len = build_sarr_dtb(NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           NULL, 0u, 0u, bad_cells, 12u, 1u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_TYPE_MISMATCH);

  /* 4. Out-of-range cell rejection: u8=256, u16=65536, i8=128, bool=2 */
  write_be32(bad_cells, 256u);
  dtb_len = build_sarr_dtb(bad_cells, 4u, 1u, NULL, 0u, 0u, NULL, 0u, 0u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  write_be32(bad_cells, 65536u);
  dtb_len = build_sarr_dtb(NULL, 0u, 0u, NULL, 0u, 0u, bad_cells, 4u, 1u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  write_be32(bad_cells, 128u);
  dtb_len = build_sarr_dtb(NULL, 0u, 0u, bad_cells, 4u, 1u, NULL, 0u, 0u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  write_be32(bad_cells, 2u);
  dtb_len = build_sarr_dtb(NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           NULL, 0u, 0u, NULL, 0u, 0u, bad_cells, 4u, 1u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  /* 5. max_count exceeded rejection (5 cells > max_count=4) */
  memset(bad_cells, 0, sizeof(bad_cells));
  dtb_len = build_sarr_dtb(NULL, 0u, 0u, NULL, 0u, 0u, bad_cells, 20u, 5u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_NO_MEMORY);

  /* 6. Companion *_count mismatch rejection (2 cells in property, count=3) */
  dtb_len = build_sarr_dtb(NULL, 0u, 0u, NULL, 0u, 0u, u16_cells, 8u, 3u,
                           NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                           g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_CONFIG_CONFLICT);

  os_platform_reset();
  return 0;
}

struct mock_sarr_ext_cfg
{
  const uint32_t  *empty_cap0;
  uint32_t         empty_cap0_count;
  const int16_t   *i16_items;
  uint32_t         i16_count;
  const int32_t   *i32_items;
  uint32_t         i32_count;
  const int64_t   *i64_items;
  uint32_t         i64_count;
  const size_t    *size_items;
  uint32_t         size_count;
  const uintptr_t *uptr_items;
  uint32_t         uptr_count;
};

static struct mock_sarr_ext_cfg g_captured_sarr_ext_cfg;

static os_result probe_sarr_ext_drv(const os_device_desc *dev,
                                    const struct mock_sarr_ext_cfg *cfg)
{
  (void)dev;
  g_captured_sarr_ext_cfg = *cfg;
  return OS_RESULT_OK;
}
OS_DRIVER(g_mock_sarr_ext_drv, struct mock_sarr_ext_cfg, probe_sarr_ext_drv);

static const os_dtb_field_desc g_sarr_ext_hw_fields[] =
{
  { "empty_cap0", OS_DTB_FIELD_ARRAY_U32, offsetof(struct mock_sarr_ext_cfg, empty_cap0),
    sizeof(const uint32_t *), NULL, 0u, sizeof(uint32_t), 0u, 2u },
  { "empty_cap0_count", OS_DTB_FIELD_U32, offsetof(struct mock_sarr_ext_cfg, empty_cap0_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "i16_items", OS_DTB_FIELD_ARRAY_I16, offsetof(struct mock_sarr_ext_cfg, i16_items),
    sizeof(const int16_t *), NULL, 0u, sizeof(int16_t), 4u, 4u },
  { "i16_count", OS_DTB_FIELD_U32, offsetof(struct mock_sarr_ext_cfg, i16_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "i32_items", OS_DTB_FIELD_ARRAY_I32, offsetof(struct mock_sarr_ext_cfg, i32_items),
    sizeof(const int32_t *), NULL, 0u, sizeof(int32_t), 4u, 6u },
  { "i32_count", OS_DTB_FIELD_U32, offsetof(struct mock_sarr_ext_cfg, i32_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "i64_items", OS_DTB_FIELD_ARRAY_I64, offsetof(struct mock_sarr_ext_cfg, i64_items),
    sizeof(const int64_t *), NULL, 0u, sizeof(int64_t), 4u, 8u },
  { "i64_count", OS_DTB_FIELD_U32, offsetof(struct mock_sarr_ext_cfg, i64_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "size_items", OS_DTB_FIELD_ARRAY_SIZE, offsetof(struct mock_sarr_ext_cfg, size_items),
    sizeof(const size_t *), NULL, 0u, sizeof(size_t), 4u, 10u },
  { "size_count", OS_DTB_FIELD_U32, offsetof(struct mock_sarr_ext_cfg, size_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "uptr_items", OS_DTB_FIELD_ARRAY_UINTPTR, offsetof(struct mock_sarr_ext_cfg, uptr_items),
    sizeof(const uintptr_t *), NULL, 0u, sizeof(uintptr_t), 4u, 12u },
  { "uptr_count", OS_DTB_FIELD_U32, offsetof(struct mock_sarr_ext_cfg, uptr_count),
    sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static uint32_t build_sarr_ext_dtb(const uint8_t *cap0_raw, size_t cap0_len, uint32_t cap0_cnt,
                                   const uint8_t *i16_raw, size_t i16_len, uint32_t i16_cnt,
                                   const uint8_t *i32_raw, size_t i32_len, uint32_t i32_cnt,
                                   const uint8_t *i64_raw, size_t i64_len, uint32_t i64_cnt,
                                   const uint8_t *sz_raw, size_t sz_len, uint32_t sz_cnt,
                                   const uint8_t *up_raw, size_t up_len, uint32_t up_cnt,
                                   uint8_t *out_dtb, size_t out_cap)
{
  memset(&g_big_fb, 0, sizeof(g_big_fb));
  bfb_begin(&g_big_fb, "");
  bfb_prop_u32(&g_big_fb, "format-version", OS_DTB_FORMAT_VERSION);
  g_big_fb.crc_sblk_off = (uint32_t)g_big_fb.slen + 12u;
  bfb_prop_u32(&g_big_fb, "crc32", 0u);
  bfb_prop_bytes(&g_big_fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  bfb_prop_str(&g_big_fb, "board", "sarr-ext-board");
  bfb_begin(&g_big_fb, "chosen"); bfb_end(&g_big_fb);
  bfb_begin(&g_big_fb, "aliases"); bfb_end(&g_big_fb);
  bfb_begin(&g_big_fb, "providers"); bfb_prop_u32(&g_big_fb, "count", 0u); bfb_end(&g_big_fb);
  bfb_begin(&g_big_fb, "devices");
  bfb_prop_u32(&g_big_fb, "count", 1u);
  bfb_begin(&g_big_fb, "sarr_ext0");
  bfb_prop_u32(&g_big_fb, "phandle", 1u);
  bfb_prop_str(&g_big_fb, "compatible", "mock,sarr-ext");
  bfb_prop_str(&g_big_fb, "family", "none");
  bfb_prop_str(&g_big_fb, "driver-symbol", "g_mock_sarr_ext_drv");
  bfb_prop_u32(&g_big_fb, "init-level", OS_INIT_LEVEL_BUS);
  bfb_begin(&g_big_fb, "resources"); bfb_prop_u32(&g_big_fb, "count", 0u); bfb_end(&g_big_fb);
  bfb_prop_bytes(&g_big_fb, "family-config", NULL, 0u);
  bfb_begin(&g_big_fb, "hw-config");
  bfb_prop_bytes(&g_big_fb, "empty_cap0", cap0_raw, cap0_len);
  bfb_prop_u32(&g_big_fb, "empty_cap0_count", cap0_cnt);
  bfb_prop_bytes(&g_big_fb, "i16_items", i16_raw, i16_len);
  bfb_prop_u32(&g_big_fb, "i16_count", i16_cnt);
  bfb_prop_bytes(&g_big_fb, "i32_items", i32_raw, i32_len);
  bfb_prop_u32(&g_big_fb, "i32_count", i32_cnt);
  bfb_prop_bytes(&g_big_fb, "i64_items", i64_raw, i64_len);
  bfb_prop_u32(&g_big_fb, "i64_count", i64_cnt);
  bfb_prop_bytes(&g_big_fb, "size_items", sz_raw, sz_len);
  bfb_prop_u32(&g_big_fb, "size_count", sz_cnt);
  bfb_prop_bytes(&g_big_fb, "uptr_items", up_raw, up_len);
  bfb_prop_u32(&g_big_fb, "uptr_count", up_cnt);
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_end(&g_big_fb);
  bfb_w32(&g_big_fb, FDT_END);

  {
    uint32_t rsv_off = 0x28u;
    uint32_t struct_off = 0x38u;
    uint32_t strings_off = struct_off + (uint32_t)g_big_fb.slen;
    uint32_t fdt_size = strings_off + (uint32_t)g_big_fb.str_len;
    uint32_t crc_off = struct_off + g_big_fb.crc_sblk_off;
    if (fdt_size > out_cap)
      {
        return 0u;
      }
    memset(out_dtb, 0, fdt_size);
    write_be32(out_dtb + 0x00u, 0xD00DFEEDu);
    write_be32(out_dtb + 0x04u, fdt_size);
    write_be32(out_dtb + 0x08u, struct_off);
    write_be32(out_dtb + 0x0Cu, strings_off);
    write_be32(out_dtb + 0x10u, rsv_off);
    write_be32(out_dtb + 0x14u, 17u);
    write_be32(out_dtb + 0x18u, 16u);
    write_be32(out_dtb + 0x1Cu, 0u);
    write_be32(out_dtb + 0x20u, (uint32_t)g_big_fb.str_len);
    write_be32(out_dtb + 0x24u, (uint32_t)g_big_fb.slen);
    memcpy(out_dtb + struct_off, g_big_fb.sblk, g_big_fb.slen);
    memcpy(out_dtb + strings_off, g_big_fb.str, g_big_fb.str_len);
    write_be32(out_dtb + crc_off, crc32_ieee_slot(out_dtb, fdt_size, crc_off));
    return fdt_size;
  }
}

static int test_scalar_cell_array_extended(void)
{
  static const os_driver_entry ext_drivers[] =
  {
    {
      .compatible = "mock,sarr-ext",
      .driver = &g_mock_sarr_ext_drv,
      .hw_fields = g_sarr_ext_hw_fields,
      .hw_field_count = (uint16_t)(sizeof(g_sarr_ext_hw_fields) / sizeof(g_sarr_ext_hw_fields[0])),
      .family = OS_FAMILY_NONE
    }
  };
  os_platform_boot_desc bd;
  uint8_t i16_cells[8];
  uint8_t i32_cells[8];
  uint8_t i64_cells[16];
  uint8_t sz_cells[16];
  uint8_t up_cells[16];
  uint8_t bad_cell[4];
  uint32_t dtb_len;

  memset(&bd, 0, sizeof(bd));
  bd.drivers = ext_drivers;
  bd.driver_count = 1u;
  bd.system_clock_hz = 100000000ULL;
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

  /* 1. Empty scalar array with schema max_count == 0u must succeed (NULL + 0) */
  write_be32(i16_cells + 0u, (uint32_t)(int32_t)-32768);
  write_be32(i16_cells + 4u, 32767u);
  write_be32(i32_cells + 0u, UINT32_C(0x80000000)); /* INT32_MIN */
  write_be32(i32_cells + 4u, UINT32_C(0xFFFFFFFF)); /* -1 */
  write_be32(i64_cells + 0u, UINT32_C(0xFFFFFFFF));
  write_be32(i64_cells + 4u, UINT32_C(0xFFFFFFFF)); /* -1LL */
  write_be32(i64_cells + 8u, UINT32_C(0x80000000));
  write_be32(i64_cells + 12u, 0u);                  /* INT64_MIN */
  write_be32(sz_cells + 0u, 0u);
  write_be32(sz_cells + 4u, 4096u);
  write_be32(sz_cells + 8u, 0u);
  write_be32(sz_cells + 12u, 65536u);
  write_be32(up_cells + 0u, 0u);
  write_be32(up_cells + 4u, UINT32_C(0x24000000));
  write_be32(up_cells + 8u, 0u);
  write_be32(up_cells + 12u, UINT32_C(0x90000000));

  memset(&g_captured_sarr_ext_cfg, 0xA5, sizeof(g_captured_sarr_ext_cfg));
  dtb_len = build_sarr_ext_dtb(NULL, 0u, 0u,
                               i16_cells, sizeof(i16_cells), 2u,
                               i32_cells, sizeof(i32_cells), 2u,
                               i64_cells, sizeof(i64_cells), 2u,
                               sz_cells, sizeof(sz_cells), 2u,
                               up_cells, sizeof(up_cells), 2u,
                               g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(g_captured_sarr_ext_cfg.empty_cap0 == NULL &&
             g_captured_sarr_ext_cfg.empty_cap0_count == 0u);
  TEST_CHECK(g_captured_sarr_ext_cfg.i16_count == 2u &&
             g_captured_sarr_ext_cfg.i16_items[0] == INT16_MIN &&
             g_captured_sarr_ext_cfg.i16_items[1] == INT16_MAX);
  TEST_CHECK(g_captured_sarr_ext_cfg.i32_count == 2u &&
             g_captured_sarr_ext_cfg.i32_items[0] == INT32_MIN &&
             g_captured_sarr_ext_cfg.i32_items[1] == -1);
  TEST_CHECK(g_captured_sarr_ext_cfg.i64_count == 2u &&
             g_captured_sarr_ext_cfg.i64_items[0] == -1LL &&
             g_captured_sarr_ext_cfg.i64_items[1] == INT64_MIN);
  TEST_CHECK(g_captured_sarr_ext_cfg.size_count == 2u &&
             g_captured_sarr_ext_cfg.size_items[0] == 4096u &&
             g_captured_sarr_ext_cfg.size_items[1] == 65536u);
  TEST_CHECK(g_captured_sarr_ext_cfg.uptr_count == 2u &&
             g_captured_sarr_ext_cfg.uptr_items[0] == (uintptr_t)0x24000000u &&
             g_captured_sarr_ext_cfg.uptr_items[1] == (uintptr_t)0x90000000u);

  /* 2. Non-empty DTB array when schema max_count == 0u must fail OS_NO_MEMORY */
  write_be32(bad_cell, 1u);
  dtb_len = build_sarr_ext_dtb(bad_cell, 4u, 1u,
                               NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u,
                               NULL, 0u, 0u, NULL, 0u, 0u,
                               g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_NO_MEMORY);

  /* 3. Out-of-range i16 (32768 and -32769) must fail OS_INVALID_ARGUMENT */
  write_be32(bad_cell, 32768u);
  dtb_len = build_sarr_ext_dtb(NULL, 0u, 0u,
                               bad_cell, 4u, 1u, NULL, 0u, 0u, NULL, 0u, 0u,
                               NULL, 0u, 0u, NULL, 0u, 0u,
                               g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  write_be32(bad_cell, (uint32_t)(int32_t)-32769);
  dtb_len = build_sarr_ext_dtb(NULL, 0u, 0u,
                               bad_cell, 4u, 1u, NULL, 0u, 0u, NULL, 0u, 0u,
                               NULL, 0u, 0u, NULL, 0u, 0u,
                               g_big_dtb, sizeof(g_big_dtb));
  TEST_CHECK(dtb_len > 0u);
  TEST_CHECK(os_platform_boot(g_big_dtb, dtb_len, &bd).code == OS_INVALID_ARGUMENT);

  os_platform_reset();
  return 0;
}

/* =========================================================================
 * Wave 6C Regression Tests: [T-W6-BOOT-1] .. [T-W6-BOOT-4]
 * ========================================================================= */

#ifdef _WIN32
typedef HANDLE w6_thread_t;
typedef DWORD (WINAPI *w6_thread_fn)(LPVOID arg);
#  define W6_THREAD_RET DWORD WINAPI
#  define W6_THREAD_ARG LPVOID
#  define W6_THREAD_OK  0u

static bool w6_thread_start(w6_thread_t *t, w6_thread_fn fn, void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static void w6_thread_join(w6_thread_t t)
{
  (void)WaitForSingleObject(t, INFINITE);
  (void)CloseHandle(t);
}

static void w6_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t w6_thread_t;
typedef void *(*w6_thread_fn)(void *arg);
#  define W6_THREAD_RET void *
#  define W6_THREAD_ARG void *
#  define W6_THREAD_OK  NULL

static bool w6_thread_start(w6_thread_t *t, w6_thread_fn fn, void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static void w6_thread_join(w6_thread_t t)
{
  (void)pthread_join(t, NULL);
}

static void w6_sleep_ms(uint32_t ms)
{
  struct timespec ts;
  ts.tv_sec = (time_t)(ms / 1000u);
  ts.tv_nsec = (long)((ms % 1000u) * 1000000u);
  (void)nanosleep(&ts, NULL);
}
#endif

static void w6_clear_all_hooks(void)
{
  os_platform_set_memory_init_hook(NULL);
  os_platform_set_memory_sync_hook(NULL);
  os_platform_set_console_ops(NULL);
  os_platform_set_early_retire_hook(NULL);
  os_platform_set_board_late_hook(NULL);
  os_platform_set_console_boot_clock_hold(false);
  g_trace_lifecycle = false;
  g_stage0_early_claim_simulated = false;
}

/* [T-W6-BOOT-1] g_boot_running atomic entry/exit gate across all stages */

static atomic_int g_w6_gate_entered;
static atomic_int g_w6_gate_release;
static atomic_uint g_w6_gate_hits;
static atomic_int g_w6_gate_stage; /* 1=mem_init, 2=mem_sync, 3=console, 4=board */
static atomic_bool g_w6_gate_fail_mem_init;

static void w6_wait_gate(int stage)
{
  if (atomic_load(&g_w6_gate_stage) == stage)
    {
      atomic_fetch_add(&g_w6_gate_hits, 1u);
      atomic_store(&g_w6_gate_entered, 1);
      while (atomic_load(&g_w6_gate_release) == 0)
        {
          w6_sleep_ms(1u);
        }
    }
}

static os_result w6_gate_mem_init(const os_platform_boot_desc *bd)
{
  (void)bd;
  w6_wait_gate(1);
  if (atomic_load(&g_w6_gate_fail_mem_init))
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  return OS_RESULT_OK;
}

static os_result w6_gate_mem_sync(const os_memory_window *wins, uint32_t count)
{
  (void)wins;
  (void)count;
  w6_wait_gate(2);
  return install_test_dma_topology();
}

static os_result w6_gate_console(void)
{
  w6_wait_gate(3);
  return OS_RESULT_OK;
}

static os_result w6_gate_board(void)
{
  w6_wait_gate(4);
  return OS_RESULT_OK;
}

struct w6_boot_job
{
  const uint8_t               *blob;
  uint32_t                     len;
  const os_platform_boot_desc *bd;
  bool                         use_partition;
  os_result                    res;
};

static W6_THREAD_RET w6_boot_worker(W6_THREAD_ARG raw)
{
  struct w6_boot_job *job = (struct w6_boot_job *)raw;
  job->res = job->use_partition
    ? os_platform_boot_partition(job->blob, job->len, job->bd)
    : os_platform_boot_late(job->blob, job->len, job->bd);
  return W6_THREAD_OK;
}

static int test_w6_boot_1_running_gate_toctou(void)
{
  static uint8_t dtb_buf[16384];
  dtb_mut_opts opts;
  uint32_t dtb_len;
  os_platform_boot_desc bd;
  int stage;

  w6_clear_all_hooks();
  memset(&opts, 0, sizeof(opts));
  opts.tx_only_uart = true;
  opts.emit_external_mem_windows = true;
  dtb_len = build_test_dtb(&opts, dtb_buf, sizeof(dtb_buf));
  TEST_CHECK(dtb_len > 40u);
  bd = make_boot_desc(dtb_buf, dtb_len);

  static const os_platform_console_ops w6_console_ops =
  {
    .handoff = w6_gate_console,
    .quiesce = NULL
  };

  os_platform_set_memory_init_hook(w6_gate_mem_init);
  os_platform_set_memory_sync_hook(w6_gate_mem_sync);
  os_platform_set_console_ops(&w6_console_ops);
  os_platform_set_board_late_hook(w6_gate_board);
  atomic_store(&g_w6_gate_fail_mem_init, false);

  for (stage = 1; stage <= 4; stage++)
    {
      struct w6_boot_job job = { dtb_buf, dtb_len, &bd, stage == 2, OS_RESULT_OK };
      w6_thread_t th;

      reset_counters();
      atomic_store(&g_w6_gate_stage, stage);
      atomic_store(&g_w6_gate_entered, 0);
      atomic_store(&g_w6_gate_release, 0);
      atomic_store(&g_w6_gate_hits, 0u);

      TEST_CHECK(w6_thread_start(&th, w6_boot_worker, &job));
      while (atomic_load(&g_w6_gate_entered) == 0)
        {
          w6_sleep_ms(1u);
        }

      /* All concurrent boot/reset entrypoints must see g_boot_running == true! */
      TEST_CHECK(os_platform_boot_late(dtb_buf, dtb_len, &bd).code == OS_BUSY);
      TEST_CHECK(os_platform_boot_partition(dtb_buf, dtb_len, &bd).code == OS_BUSY);
      TEST_CHECK(os_platform_boot(dtb_buf, dtb_len, &bd).code == OS_BUSY);
      os_platform_reset(); /* Must no-op while boot holds g_boot_running */
      TEST_CHECK(atomic_load(&g_w6_gate_hits) == 1u);

      atomic_store(&g_w6_gate_release, 1);
      w6_thread_join(th);
      TEST_CHECK(job.res.code == OS_OK);
      TEST_CHECK(os_platform_device_count() == 3u);
    }

  /* Verify error exit inside memory_init properly resets g_boot_running */
  reset_counters();
  atomic_store(&g_w6_gate_stage, 0);
  atomic_store(&g_w6_gate_fail_mem_init, true);
  TEST_CHECK(os_platform_boot_late(dtb_buf, dtb_len, &bd).code == OS_IO_ERROR);
  atomic_store(&g_w6_gate_fail_mem_init, false);
  TEST_CHECK(os_platform_boot_late(dtb_buf, dtb_len, &bd).code == OS_OK);

  w6_clear_all_hooks();
  reset_counters();
  return 0;
}

/* [T-W6-BOOT-2] Lock-protected metadata readers & resolve_alias/resolve_path parity */

static atomic_int g_w6_meta_stop;
static atomic_int g_w6_meta_bad;

static W6_THREAD_RET w6_meta_reader_worker(W6_THREAD_ARG raw)
{
  const os_device_alias da = { "debug", "test,uart", false };
  (void)raw;

  while (atomic_load_explicit(&g_w6_meta_stop, memory_order_acquire) == 0)
    {
      uint32_t wcnt = 0u;
      const os_device_desc *d = NULL;
      os_result r;

      (void)os_platform_memory_windows(&wcnt);
      (void)os_platform_board_name();
      (void)os_platform_system_clock_hz();
      (void)os_platform_current_boot_desc();
      (void)os_platform_device_count();
      (void)os_platform_device_at(0u);
      (void)os_platform_find_by_name("uart0");
      (void)os_platform_find_family(OS_FAMILY_UART);
      (void)os_platform_chosen_console();
      (void)os_platform_chosen_console_ops();

      r = os_platform_resolve_alias("debug", false, OS_FAMILY_UART, &d);
      if (r.code != OS_OK && r.code != OS_UNAVAILABLE)
        {
          atomic_store(&g_w6_meta_bad, 1);
        }
      r = os_platform_resolve_path("/dev/typed/debug", OS_FAMILY_UART, &d);
      if (r.code != OS_OK && r.code != OS_UNAVAILABLE)
        {
          atomic_store(&g_w6_meta_bad, 2);
        }
      r = os_platform_resolve_path("/dev/typed/uart0", OS_FAMILY_UART, &d);
      if (r.code != OS_OK && r.code != OS_UNAVAILABLE && r.code != OS_NOT_FOUND)
        {
          atomic_store(&g_w6_meta_bad, 3);
        }
      r = os_platform_resolve_device_alias(&da, "test,uart", &d);
      if (r.code != OS_OK && r.code != OS_UNAVAILABLE)
        {
          atomic_store(&g_w6_meta_bad, 4);
        }
      r = os_platform_resolve_device_path("/dev/typed/uart0", "test,uart", &d);
      if (r.code != OS_OK && r.code != OS_UNAVAILABLE && r.code != OS_NOT_FOUND)
        {
          atomic_store(&g_w6_meta_bad, 5);
        }
    }

  return W6_THREAD_OK;
}

static int test_w6_boot_2_metadata_concurrency_and_resolve_order(void)
{
  static uint8_t dtb_buf[16384];
  dtb_mut_opts opts;
  uint32_t dtb_len;
  os_platform_boot_desc bd;
  const os_device_desc *resolved = NULL;
  const os_device_alias da_ok = { "debug", "test,uart", false };
  const os_device_alias da_bad = { "debug", "test,wrong", false };
  w6_thread_t r0;
  w6_thread_t r1;
  uint32_t iter;

  w6_clear_all_hooks();
  reset_counters();
  memset(&opts, 0, sizeof(opts));
  opts.tx_only_uart = true;
  dtb_len = build_test_dtb(&opts, dtb_buf, sizeof(dtb_buf));
  TEST_CHECK(dtb_len > 40u);
  bd = make_boot_desc(dtb_buf, dtb_len);

  /* Before boot: both resolve_alias and resolve_path return OS_UNAVAILABLE */
  TEST_CHECK(os_platform_resolve_alias("debug", false, OS_FAMILY_UART, &resolved).code == OS_UNAVAILABLE);
  TEST_CHECK(os_platform_resolve_path("/dev/typed/debug", OS_FAMILY_UART, &resolved).code == OS_UNAVAILABLE);

  TEST_CHECK(os_platform_boot(dtb_buf, dtb_len, &bd).code == OS_OK);

  /* Unbound optional alias ("optional_uart", family=UART, target=NULL):
   * family check MUST precede target==NULL check in BOTH resolve_alias & resolve_path!
   */
  TEST_CHECK(os_platform_resolve_alias("optional_uart", true, OS_FAMILY_SPI, &resolved).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_platform_resolve_path("/dev/typed/optional_uart", OS_FAMILY_SPI, &resolved).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_platform_resolve_alias("optional_uart", true, OS_FAMILY_UART, &resolved).code == OS_NOT_FOUND);
  TEST_CHECK(os_platform_resolve_path("/dev/typed/optional_uart", OS_FAMILY_UART, &resolved).code == OS_NOT_FOUND);

  /* Physical device fallback & compatible matching */
  TEST_CHECK(os_platform_resolve_path("/dev/typed/uart0", OS_FAMILY_SPI, &resolved).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_platform_resolve_path("/dev/typed/no_such", OS_FAMILY_UART, &resolved).code == OS_NOT_FOUND);
  TEST_CHECK(os_platform_resolve_device_alias(&da_ok, "test,uart", &resolved).code == OS_OK);
  TEST_CHECK(os_platform_resolve_device_alias(&da_bad, "test,uart", &resolved).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_platform_resolve_device_alias(&da_ok, "test,bus", &resolved).code == OS_TYPE_MISMATCH);
  TEST_CHECK(os_platform_resolve_device_path("/dev/typed/uart0", "test,uart", &resolved).code == OS_OK);
  TEST_CHECK(os_platform_resolve_device_path("/dev/typed/uart0", "test,bus", &resolved).code == OS_TYPE_MISMATCH);

  /* Concurrent readers vs repeated boot/reset cycles */
  atomic_store(&g_w6_meta_stop, 0);
  atomic_store(&g_w6_meta_bad, 0);
  TEST_CHECK(w6_thread_start(&r0, w6_meta_reader_worker, NULL));
  TEST_CHECK(w6_thread_start(&r1, w6_meta_reader_worker, NULL));
  for (iter = 0u; iter < 60u; iter++)
    {
      TEST_CHECK(os_platform_boot(dtb_buf, dtb_len, &bd).code == OS_OK);
      os_platform_reset();
      TEST_CHECK(install_test_dma_topology().code == OS_OK);
    }
  atomic_store_explicit(&g_w6_meta_stop, 1, memory_order_release);
  w6_thread_join(r0);
  w6_thread_join(r1);
  TEST_CHECK(atomic_load(&g_w6_meta_bad) == 0);

  reset_counters();
  return 0;
}

/* [T-W6-BOOT-3] Concurrent os_device_dma_reserve TOCTOU & worker TLS -ECANCELED */

struct w6_dma_cfg
{
  uint32_t stream;
};

static const os_dtb_field_desc g_w6_dma_cfg_fields[] =
{
  { "stream", OS_DTB_FIELD_U32, offsetof(struct w6_dma_cfg, stream), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

OS_DMA_PROVIDER_DECLARE(g_w6_idem_dma_prov, struct w6_dma_cfg);

static atomic_uint g_w6_dma_res_calls;
static atomic_uint g_w6_dma_rel_calls;
static atomic_bool g_w6_dma_live;
static atomic_bool g_w6_dma_exclusive;
static atomic_bool g_w6_dma_stall_armed;
static atomic_int g_w6_dma_in_reserve;
static atomic_int g_w6_dma_allow_exit;

static os_result w6_idem_dma_res(const struct w6_dma_cfg *cfg, os_dma_token *out)
{
  uint32_t slot = cfg != NULL ? cfg->stream : 7u;

  atomic_fetch_add(&g_w6_dma_res_calls, 1u);
  if (atomic_load(&g_w6_dma_stall_armed))
    {
      atomic_store(&g_w6_dma_in_reserve, 1);
      while (atomic_load(&g_w6_dma_allow_exit) == 0)
        {
          w6_sleep_ms(1u);
        }
    }

  if (atomic_load(&g_w6_dma_exclusive) && atomic_exchange(&g_w6_dma_live, true))
    {
      return (os_result){ OS_BUSY, OS_DOMAIN_PLATFORM, 0u, 0u };
    }
  atomic_store(&g_w6_dma_live, true);
  out->provider = &g_w6_idem_dma_prov.base;
  out->slot = slot;
  return OS_RESULT_OK;
}

static os_result w6_idem_dma_rel(const os_dma_token *tok)
{
  (void)tok;
  atomic_fetch_add(&g_w6_dma_rel_calls, 1u);
  atomic_store(&g_w6_dma_live, false);
  return OS_RESULT_OK;
}

OS_DMA_PROVIDER(g_w6_idem_dma_prov, struct w6_dma_cfg, w6_idem_dma_res, w6_idem_dma_rel);

struct w6_noop_hw_cfg
{
  uint32_t id;
};

static os_result w6_noop_probe(const os_device_desc *dev, const struct w6_noop_hw_cfg *cfg)
{
  (void)dev;
  (void)cfg;
  return OS_RESULT_OK;
}
OS_DRIVER(g_w6_noop_drv, struct w6_noop_hw_cfg, w6_noop_probe);

static const os_dtb_field_desc g_w6_noop_hw_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct w6_noop_hw_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

struct w6_dma_worker_ctx
{
  const os_device_desc *dev;
  bool                  inject_tls_faults;
  atomic_int            started;
  os_result             res;
  uint32_t              sem_init_hits;
  uint32_t              sem_wait_hits;
};

static W6_THREAD_RET w6_dma_reserve_worker(W6_THREAD_ARG raw)
{
  struct w6_dma_worker_ctx *c = (struct w6_dma_worker_ctx *)raw;

  host_fault_inject_reset();
  if (c->inject_tls_faults)
    {
      host_fault_inject_sem_init_err(-ENOMEM, 1u);
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&c->started, 1);
  c->res = os_device_dma_reserve(c->dev);
  c->sem_init_hits = host_fault_inject_sem_init_hits();
  c->sem_wait_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return W6_THREAD_OK;
}

static int test_w6_boot_3_dma_reserve_toctou_and_tls_ecanceled(void)
{
  static fdt_buf fb;
  static uint8_t blob[4096];
  static const os_provider_entry provs[] =
  {
    { "g_w6_idem_dma_prov", &g_w6_idem_dma_prov.base, g_w6_dma_cfg_fields, 1u }
  };
  static const os_driver_entry drvs[] =
  {
    {
      .compatible = "test,w6-noop",
      .driver = &g_w6_noop_drv,
      .hw_fields = g_w6_noop_hw_fields,
      .hw_field_count = 1u,
      .family = OS_FAMILY_SPI
    }
  };
  static const os_family_entry fams[] =
  {
    {
      .name = "spi",
      .family = OS_FAMILY_SPI,
      .family_config_size = 0u,
      .family_config_align = 1u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED
    }
  };
  os_platform_boot_desc bd;
  uint32_t blen;
  const os_device_desc *dev;
  int mode;

  w6_clear_all_hooks();
  reset_counters();
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb.fp_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_begin(&fb, "chosen"); fb_end(&fb);
  fb_begin(&fb, "aliases"); fb_end(&fb);
  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "g_w6_idem_dma_prov");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "g_w6_idem_dma_prov");
  fb_prop_str(&fb, "resource-kind", "dma");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_DMA);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "d0");
  fb_prop_u32(&fb, "phandle", 2u);
  fb_prop_str(&fb, "compatible", "test,w6-noop");
  fb_prop_str(&fb, "family", "spi");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "item-0");
  fb_prop_u32(&fb, "provider", 1u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_DMA);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "stream", 7u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u32(&fb, "id", 1u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_w32(&fb, FDT_END);
  blen = finalize_fdt(&fb, blob, sizeof(blob), NULL, NULL);
  TEST_CHECK(blen > 40u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs; bd.driver_count = 1u;
  bd.providers = provs; bd.provider_count = 1u;
  bd.families = fams; bd.family_count = 1u;
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

  atomic_store(&g_w6_dma_stall_armed, false);
  atomic_store(&g_w6_dma_exclusive, false);
  TEST_CHECK(os_platform_boot(blob, blen, &bd).code == OS_OK);
  dev = os_platform_find_by_name("d0");
  TEST_CHECK(dev != NULL);

  /* Mode 0: idempotent same-token provider; Mode 1: strict exclusive provider */
  for (mode = 0; mode < 2; mode++)
    {
      struct w6_dma_worker_ctx wa = { dev, false, 0, OS_RESULT_OK, 0u, 0u };
      struct w6_dma_worker_ctx wb = { dev, mode == 0, 0, OS_RESULT_OK, 0u, 0u };
      w6_thread_t ta;
      w6_thread_t tb;
      os_dma_token tok = { NULL, 0u };

      atomic_store(&g_w6_dma_res_calls, 0u);
      atomic_store(&g_w6_dma_rel_calls, 0u);
      atomic_store(&g_w6_dma_live, false);
      atomic_store(&g_w6_dma_exclusive, mode == 1);
      atomic_store(&g_w6_dma_in_reserve, 0);
      atomic_store(&g_w6_dma_allow_exit, 0);
      atomic_store(&g_w6_dma_stall_armed, true);

      TEST_CHECK(w6_thread_start(&ta, w6_dma_reserve_worker, &wa));
      while (atomic_load(&g_w6_dma_in_reserve) == 0)
        {
          w6_sleep_ms(1u);
        }

      TEST_CHECK(w6_thread_start(&tb, w6_dma_reserve_worker, &wb));
      while (atomic_load(&wb.started) == 0)
        {
          w6_sleep_ms(1u);
        }
      w6_sleep_ms(40u); /* Let worker B hit dma_op_lock + TLS faults */
      atomic_store(&g_w6_dma_allow_exit, 1);

      w6_thread_join(ta);
      w6_thread_join(tb);

      TEST_CHECK(wa.res.code == OS_OK && wb.res.code == OS_OK);
      TEST_CHECK(atomic_load(&g_w6_dma_res_calls) == 1u);
      TEST_CHECK(atomic_load(&g_w6_dma_rel_calls) == 0u);
      TEST_CHECK(atomic_load(&g_w6_dma_live));
      if (mode == 0)
        {
          TEST_CHECK(wb.sem_init_hits >= 1u);
          TEST_CHECK(wb.sem_wait_hits >= 2u);
        }
      TEST_CHECK(os_device_dma_token(dev, 0u, &tok).code == OS_OK && tok.slot == 7u);

      /* First release drops refcount 2 -> 1 without releasing hardware token */
      os_device_dma_release(dev);
      TEST_CHECK(atomic_load(&g_w6_dma_rel_calls) == 0u && atomic_load(&g_w6_dma_live));
      /* Second release drops refcount 1 -> 0 and calls dp->release once */
      os_device_dma_release(dev);
      TEST_CHECK(atomic_load(&g_w6_dma_rel_calls) == 1u && !atomic_load(&g_w6_dma_live));
    }

  atomic_store(&g_w6_dma_stall_armed, false);
  os_platform_reset();
  return 0;
}

/* [T-W6-BOOT-4] Wraparound guards, single CRC32, strict node schema & companion count */

static uint8_t *g_w6_repair_blob;
static uint32_t g_w6_repair_off;

static void w6_repair_crc_on_reset(void)
{
  if (g_w6_repair_blob != NULL)
    {
      g_w6_repair_blob[g_w6_repair_off] ^= 0x01u;
      g_w6_repair_blob = NULL;
    }
}

struct w6_cc_cfg
{
  const uint32_t *channels;
  uint32_t        retry_count;   /* unrelated *_count right after array! */
  uint32_t        channel_count; /* non-adjacent companion count (like adc_stream)! */
  const uint32_t *pins;
  const uint32_t *pin_flags;
  uint32_t        pin_count;     /* rank-2 match to pins, NOT rank-1 pin_flags! */
};

static struct w6_cc_cfg g_w6_cc_out;

static os_result w6_cc_probe(const os_device_desc *dev, const struct w6_cc_cfg *cfg)
{
  (void)dev;
  g_w6_cc_out = *cfg;
  return OS_RESULT_OK;
}
OS_DRIVER(g_w6_cc_drv, struct w6_cc_cfg, w6_cc_probe);

static const os_dtb_field_desc g_w6_cc_fields[] =
{
  { "channels", OS_DTB_FIELD_ARRAY_U32, offsetof(struct w6_cc_cfg, channels), sizeof(const uint32_t *), NULL, 0u, 4u, 4u, 3u },
  { "retry_count", OS_DTB_FIELD_U32, offsetof(struct w6_cc_cfg, retry_count), 4u, NULL, 0u, 0u, 0u, 0u },
  { "channel_count", OS_DTB_FIELD_U32, offsetof(struct w6_cc_cfg, channel_count), 4u, NULL, 0u, 0u, 0u, 0u },
  { "pins", OS_DTB_FIELD_ARRAY_U32, offsetof(struct w6_cc_cfg, pins), sizeof(const uint32_t *), NULL, 0u, 4u, 4u, 6u },
  { "pin_flags", OS_DTB_FIELD_ARRAY_U32, offsetof(struct w6_cc_cfg, pin_flags), sizeof(const uint32_t *), NULL, 0u, 4u, 8u, 0u },
  { "pin_count", OS_DTB_FIELD_U32, offsetof(struct w6_cc_cfg, pin_count), 4u, NULL, 0u, 0u, 0u, 0u }
};

static uint32_t w6_build_strict_dtb(int inject_case, uint8_t *out, size_t cap)
{
  static fdt_buf fb;
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb.fp_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  if (inject_case == 1) fb_prop_u32(&fb, "bogus-root", 1u);
  if (inject_case == 2) { fb_begin(&fb, "bogus-root-node"); fb_end(&fb); }

  fb_begin(&fb, "chosen");
  if (inject_case == 3) fb_prop_u32(&fb, "bogus-chosen", 1u);
  if (inject_case == 4) { fb_begin(&fb, "bogus-chosen-sub"); fb_end(&fb); }
  fb_end(&fb);

  fb_begin(&fb, "aliases");
  fb_end(&fb);

  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 1u);
  if (inject_case == 5) fb_prop_u32(&fb, "bogus-provs", 1u);
  fb_begin(&fb, "g_mock_clk_prov");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "g_mock_clk_prov");
  fb_prop_str(&fb, "resource-kind", inject_case == 13 ? "dma" : "clock");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  if (inject_case == 6) fb_prop_u32(&fb, "bogus-prov-prop", 1u);
  if (inject_case == 7) { fb_begin(&fb, "bogus-prov-sub"); fb_end(&fb); }
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 1u);
  if (inject_case == 8) fb_prop_u32(&fb, "bogus-devs", 1u);
  fb_begin(&fb, "d0");
  fb_prop_u32(&fb, "phandle", 2u);
  fb_prop_str(&fb, "compatible", "test,w6-noop");
  fb_prop_str(&fb, "family", "none");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  if (inject_case == 9) fb_prop_u32(&fb, "bogus-dev-prop", 1u);
  if (inject_case == 10) { fb_begin(&fb, "bogus-dev-sub"); fb_end(&fb); }
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 1u);
  if (inject_case == 14) fb_prop_u32(&fb, "bogus-res", 1u);
  fb_begin(&fb, "item-0");
  fb_prop_u32(&fb, "provider", 1u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  if (inject_case == 11) fb_prop_u32(&fb, "bogus-ritem-prop", 1u);
  if (inject_case == 12) { fb_begin(&fb, "bogus-ritem-sub"); fb_end(&fb); }
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "clk_id", 1u);
  fb_prop_u64(&fb, "rate_hz", UINT64_C(1000000));
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u32(&fb, "id", 42u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_w32(&fb, FDT_END);
  return finalize_fdt(&fb, out, cap, NULL, NULL);
}

static uint32_t w6_build_cc_dtb(uint32_t ch_cnt, uint32_t retry_cnt,
                                uint32_t pin_cnt, uint8_t *out, size_t cap)
{
  static fdt_buf fb;
  uint8_t two_u32[8];
  uint8_t four_u32[16];

  write_be32(two_u32 + 0u, 10u);
  write_be32(two_u32 + 4u, 20u);
  write_be32(four_u32 + 0u, 1u);
  write_be32(four_u32 + 4u, 2u);
  write_be32(four_u32 + 8u, 3u);
  write_be32(four_u32 + 12u, 4u);

  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb.fp_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_begin(&fb, "chosen"); fb_end(&fb);
  fb_begin(&fb, "aliases"); fb_end(&fb);
  fb_begin(&fb, "providers"); fb_prop_u32(&fb, "count", 0u); fb_end(&fb);
  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "cc0");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "compatible", "test,w6-cc");
  fb_prop_str(&fb, "family", "none");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fb_begin(&fb, "resources"); fb_prop_u32(&fb, "count", 0u); fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_bytes(&fb, "channels", two_u32, sizeof(two_u32));
  fb_prop_u32(&fb, "retry_count", retry_cnt);
  fb_prop_u32(&fb, "channel_count", ch_cnt);
  fb_prop_bytes(&fb, "pins", two_u32, sizeof(two_u32));
  fb_prop_bytes(&fb, "pin_flags", four_u32, sizeof(four_u32));
  fb_prop_u32(&fb, "pin_count", pin_cnt);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_w32(&fb, FDT_END);
  return finalize_fdt(&fb, out, cap, NULL, NULL);
}

static int test_w6_boot_4_wrap_single_crc_strict_schema_and_companion_count(void)
{
  static uint8_t dtb_buf[16384];
  static uint8_t part_buf[16384];
  dtb_mut_opts opts;
  uint32_t dtb_len;
  uint32_t crc_off;
  uint32_t fp_off;
  os_platform_boot_desc bd;

  w6_clear_all_hooks();
  reset_counters();
  memset(&opts, 0, sizeof(opts));
  opts.tx_only_uart = true;
  dtb_len = build_test_dtb(&opts, dtb_buf, sizeof(dtb_buf));
  crc_off = g_last_crc_off;
  fp_off = g_last_fp_off;
  TEST_CHECK(dtb_len > 40u);
  bd = make_boot_desc(dtb_buf, dtb_len);

  /* 4a. High-address pointer / aliases table wraparound rejections (zero deref) */
  TEST_CHECK(!os_dtb_valid((const uint8_t *)(uintptr_t)(UINTPTR_MAX - 16u), 64u, k_test_fp));

  {
    os_platform_boot_desc wbd = bd;
    wbd.aliases = (os_alias_entry *)(uintptr_t)(UINTPTR_MAX - 8u);
    wbd.alias_count = 2u;
    TEST_CHECK(os_platform_boot(dtb_buf, dtb_len, &wbd).code == OS_NO_MEMORY);
  }

  /* Truncated FDT_PROP with prop_len = 0xFFFFFFFCu (would wrap 32-bit padded add!) */
  {
    uint8_t bad_fdt[80];
    memset(bad_fdt, 0, sizeof(bad_fdt));
    write_be32(bad_fdt + 0x00u, FDT_MAGIC);
    write_be32(bad_fdt + 0x04u, sizeof(bad_fdt));
    write_be32(bad_fdt + 0x08u, 56u); /* off_struct */
    write_be32(bad_fdt + 0x0Cu, 76u); /* off_strings */
    write_be32(bad_fdt + 0x10u, 40u); /* off_rsvmap */
    write_be32(bad_fdt + 0x14u, 17u);
    write_be32(bad_fdt + 0x18u, 16u);
    write_be32(bad_fdt + 0x20u, 4u);  /* size_strings */
    write_be32(bad_fdt + 0x24u, 20u); /* size_struct */
    write_be32(bad_fdt + 56u, FDT_BEGIN_NODE);
    write_be32(bad_fdt + 60u, 0u);
    write_be32(bad_fdt + 64u, FDT_PROP);
    write_be32(bad_fdt + 68u, UINT32_C(0xFFFFFFFC));
    write_be32(bad_fdt + 72u, 0u);
    bad_fdt[76] = 'a';
    TEST_CHECK(!os_dtb_valid(bad_fdt, sizeof(bad_fdt), k_test_fp));
  }

  /* 4b. Partition boot, fallback flags, and black-box single-pass CRC proofs */
  reset_counters();
  TEST_CHECK(os_platform_boot_partition(dtb_buf, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_NONE);

  reset_counters();
  TEST_CHECK(os_platform_boot_late(dtb_buf, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_NONE);

  /* Erased 0xFF fallback: fast-reject external and boot embedded default */
  memset(part_buf, 0xFF, 256u);
  reset_counters();
  TEST_CHECK(os_platform_boot_partition(part_buf, 256u, &bd).code == OS_OK);
  TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);

  /* Corrupt CRC fallback */
  memcpy(part_buf, dtb_buf, dtb_len);
  part_buf[crc_off] ^= 0x01u;
  reset_counters();
  TEST_CHECK(os_platform_boot_partition(part_buf, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);

  /* Fingerprint mismatch fallback */
  memcpy(part_buf, dtb_buf, dtb_len);
  part_buf[fp_off] ^= 0x5Au;
  write_be32(part_buf + crc_off, crc32_ieee_slot(part_buf, dtb_len, crc_off));
  reset_counters();
  TEST_CHECK(os_platform_boot_partition(part_buf, dtb_len, &bd).code == OS_OK);
  TEST_CHECK(os_platform_get_boot_flags() ==
             (OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH));

  /* Hot-reboot black-box proof: no pre-teardown os_dtb_check() runs before reset() */
  {
    os_family_entry repair_fams[4];
    os_platform_boot_desc rbd = bd;
    memcpy(repair_fams, g_test_families, sizeof(g_test_families));
    repair_fams[2].reset = w6_repair_crc_on_reset;
    rbd.families = repair_fams;
    reset_counters();
    TEST_CHECK(os_platform_boot(dtb_buf, dtb_len, &rbd).code == OS_OK);
    memcpy(part_buf, dtb_buf, dtb_len);
    part_buf[crc_off] ^= 0x01u; /* Repaired during teardown reset()! */
    g_w6_repair_blob = part_buf;
    g_w6_repair_off = crc_off;
    TEST_CHECK(os_platform_boot_partition(part_buf, dtb_len, &rbd).code == OS_OK);
    TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_NONE);
    g_w6_repair_blob = NULL;
    os_platform_reset();
  }

  /* 4c. Strict rejection of unexpected properties/subnodes on structural nodes */
  {
    static const os_driver_entry sdrvs[] =
    {
      {
        .compatible = "test,w6-noop",
        .driver = &g_w6_noop_drv,
        .hw_fields = g_w6_noop_hw_fields,
        .hw_field_count = 1u,
        .family = OS_FAMILY_NONE
      }
    };
    os_platform_boot_desc sbd;
    int c;

    memset(&sbd, 0, sizeof(sbd));
    sbd.drivers = sdrvs; sbd.driver_count = 1u;
    sbd.providers = g_test_providers; sbd.provider_count = 1u;
    memcpy(sbd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

    for (c = 0; c <= 14; c++)
      {
        uint32_t slen = w6_build_strict_dtb(c, part_buf, sizeof(part_buf));
        os_result sres;
        TEST_CHECK(slen > 40u);
        reset_counters();
        sres = os_platform_boot(part_buf, slen, &sbd);
        if (c == 0)
          {
            TEST_CHECK(sres.code == OS_OK);
          }
        else if (c == 4)
          {
            TEST_CHECK(sres.code == OS_INVALID_ARGUMENT);
          }
        else
          {
            TEST_CHECK(sres.code == OS_TYPE_MISMATCH);
          }
      }
  }

  /* 4d. Order-independent, stem-ranked companion count validation */
  {
    static const os_driver_entry cdrvs[] =
    {
      {
        .compatible = "test,w6-cc",
        .driver = &g_w6_cc_drv,
        .hw_fields = g_w6_cc_fields,
        .hw_field_count = 6u,
        .family = OS_FAMILY_NONE
      }
    };
    os_platform_boot_desc cbd;
    uint32_t clen;

    memset(&cbd, 0, sizeof(cbd));
    cbd.drivers = cdrvs; cbd.driver_count = 1u;
    memcpy(cbd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

    /* Valid: retry_count=7 unrelated to channels(2); pin_count=2 matches pins(2), not pin_flags(4) */
    clen = w6_build_cc_dtb(2u, 7u, 2u, part_buf, sizeof(part_buf));
    reset_counters();
    TEST_CHECK(os_platform_boot(part_buf, clen, &cbd).code == OS_OK);
    TEST_CHECK(g_w6_cc_out.retry_count == 7u && g_w6_cc_out.channel_count == 2u &&
               g_w6_cc_out.pin_count == 2u);

    /* Non-adjacent channel_count mismatch MUST be rejected (fixes adc_stream blind spot) */
    clen = w6_build_cc_dtb(3u, 7u, 2u, part_buf, sizeof(part_buf));
    reset_counters();
    TEST_CHECK(os_platform_boot(part_buf, clen, &cbd).code == OS_CONFIG_CONFLICT);

    /* pin_count matching pin_flags(4) instead of rank-2 pins(2) MUST be rejected */
    clen = w6_build_cc_dtb(2u, 7u, 4u, part_buf, sizeof(part_buf));
    reset_counters();
    TEST_CHECK(os_platform_boot(part_buf, clen, &cbd).code == OS_CONFIG_CONFLICT);
  }

  reset_counters();
  return 0;
}

/* =========================================================================
 * Unified Dynamic DTB Bundle & pre_alloc_mem_sync Contract Tests
 * ========================================================================= */

struct dyn_sref_hw_cfg
{
  uint8_t *buf;
};

static uint8_t *g_dyn_sref_captured_buf;
static uint32_t g_dyn_sync_calls;
static bool g_dyn_sync_fail_next;
static bool g_dyn_sync_saw_zero_probes;
static bool g_dyn_sync_topo_ok;
static os_memory_window g_dyn_wins[3];
static os_dma_heap_desc g_dyn_heaps[1];
static os_memory_topology g_dyn_topo;
static _Alignas(64) uint8_t g_dyn_noheap_arena[4096];

static os_result dyn_sref_probe(const os_device_desc *dev,
                                const struct dyn_sref_hw_cfg *cfg)
{
  (void)dev;
  g_dyn_sref_captured_buf = cfg->buf;
  g_probe_count++;
  return OS_RESULT_OK;
}

OS_DRIVER(g_dyn_sref_drv, struct dyn_sref_hw_cfg, dyn_sref_probe);

static const os_dtb_field_desc g_dyn_sref_fields[] =
{
  { "buf", OS_DTB_FIELD_REF_STORAGE, offsetof(struct dyn_sref_hw_cfg, buf),
    sizeof(uint8_t *), NULL, 0u, 0u, 0u, 0u }
};

static os_result dyn_install_multi_win_topo(void)
{
  memset(g_dyn_wins, 0, sizeof(g_dyn_wins));
  g_dyn_wins[0].name = "D2_SRAM1";
  g_dyn_wins[0].cpu_base = (uintptr_t)g_test_d2_sram_arena;
  g_dyn_wins[0].dma_base = (uintptr_t)g_test_d2_sram_arena;
  g_dyn_wins[0].size = sizeof(g_test_d2_sram_arena);
  g_dyn_wins[0].master_mask = 0x0Cu;
  g_dyn_wins[0].access = OS_MEMORY_ACCESS_RW;
  g_dyn_wins[0].cache_policy = OS_CACHE_POLICY_NONE;
  g_dyn_wins[0].cache_line_bytes = 32u;

  g_dyn_wins[1].name = "NO_HEAP_WIN";
  g_dyn_wins[1].cpu_base = (uintptr_t)g_dyn_noheap_arena;
  g_dyn_wins[1].dma_base = (uintptr_t)g_dyn_noheap_arena;
  g_dyn_wins[1].size = sizeof(g_dyn_noheap_arena);
  g_dyn_wins[1].master_mask = 0x0Cu;
  g_dyn_wins[1].access = OS_MEMORY_ACCESS_RW;
  g_dyn_wins[1].cache_policy = OS_CACHE_POLICY_NONE;
  g_dyn_wins[1].cache_line_bytes = 32u;

  g_dyn_wins[2].name = "RO_FLASH";
  g_dyn_wins[2].cpu_base = (uintptr_t)g_test_ro_arena;
  g_dyn_wins[2].dma_base = (uintptr_t)g_test_ro_arena;
  g_dyn_wins[2].size = sizeof(g_test_ro_arena);
  g_dyn_wins[2].master_mask = 0x0Cu;
  g_dyn_wins[2].access = OS_MEMORY_ACCESS_READ;
  g_dyn_wins[2].cache_policy = OS_CACHE_POLICY_NONE;
  g_dyn_wins[2].cache_line_bytes = 32u;

  memset(g_dyn_heaps, 0, sizeof(g_dyn_heaps));
  g_dyn_heaps[0].name = "dyn_d2_heap";
  g_dyn_heaps[0].cpu_base = (uintptr_t)g_test_d2_sram_arena;
  g_dyn_heaps[0].dma_base = (uintptr_t)g_test_d2_sram_arena;
  g_dyn_heaps[0].size = sizeof(g_test_d2_sram_arena);
  g_dyn_heaps[0].master_mask = 0x0Cu;
  g_dyn_heaps[0].preference = OS_DMA_HEAP_ONCHIP_FAST;
  g_dyn_heaps[0].use_krn_heap = false;

  memset(&g_dyn_topo, 0, sizeof(g_dyn_topo));
  g_dyn_topo.windows = g_dyn_wins;
  g_dyn_topo.window_count = 3u;
  g_dyn_topo.heaps = g_dyn_heaps;
  g_dyn_topo.heap_count = 1u;
  return os_dma_set_memory_topology(&g_dyn_topo);
}

static os_result dyn_pre_alloc_mem_sync_hook(const os_memory_window *windows,
                                             uint32_t count)
{
  os_result res;
  (void)windows;
  (void)count;
  g_dyn_sync_calls++;
  g_dyn_sync_saw_zero_probes = (g_probe_count == 0u);
  if (g_dyn_sync_fail_next)
    {
      g_dyn_sync_fail_next = false;
      return (os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_MEMORY, 0u, 0u };
    }
  res = dyn_install_multi_win_topo();
  g_dyn_sync_topo_ok = (res.code == OS_OK);
  return res;
}

static uint32_t g_dyn_init_calls = 0u;
static bool     g_dyn_init_saw_zero_devs = false;
static bool     g_dyn_init_base_topo_ok = false;

static os_result dyn_boot_late_mem_init_hook(const os_platform_boot_desc *boot_desc)
{
  os_memory_topology base_only;
  os_result res;
  (void)boot_desc;

  g_dyn_init_calls++;
  g_dyn_init_saw_zero_devs = (os_platform_device_count() == 0u);

  /* Mirror stm32h7_memory_initialize(): install base topology (zero derived
   * heaps — fails with OS_BUSY if prior D2_SRAM1 CRefStorage slices were not
   * torn down before mem_init_fn!) then re-add the D2_SRAM1 derived heap.
   */
  base_only = g_dyn_topo;
  base_only.heaps = NULL;
  base_only.heap_count = 0u;
  res = os_dma_set_memory_topology(&base_only);
  g_dyn_init_base_topo_ok = (res.code == OS_OK);
  if (res.code != OS_OK)
    {
      return res;
    }
  res = os_dma_register_heap(&g_dyn_heaps[0]);
  if (res.code != OS_OK)
    {
      return res;
    }
  os_platform_set_memory_sync_hook(dyn_pre_alloc_mem_sync_hook);
  return OS_RESULT_OK;
}

static uint32_t build_dyn_sref_dtb(const char *domain,
                                   uint32_t bytes,
                                   uint32_t align,
                                   bool omit_req_alias,
                                   uint8_t *out,
                                   size_t cap)
{
  static fdt_buf fb;
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb.fp_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&fb, "board", "dyn-bundle-board");

  fb_begin(&fb, "memory-windows");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "item-0");
  fb_prop_str(&fb, "name", "D2_SRAM1");
  fb_prop_u64(&fb, "cpu-base", (uint64_t)(uintptr_t)g_test_d2_sram_arena);
  fb_prop_u64(&fb, "dma-base", (uint64_t)(uintptr_t)g_test_d2_sram_arena);
  fb_prop_u64(&fb, "size", (uint64_t)sizeof(g_test_d2_sram_arena));
  fb_prop_u64(&fb, "master-mask", UINT64_C(0x0C));
  fb_prop_u32(&fb, "access", OS_MEMORY_ACCESS_RW);
  fb_prop_u32(&fb, "cache-policy", OS_CACHE_POLICY_NONE);
  fb_prop_u32(&fb, "cache-line-bytes", 32u);
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "chosen");
  fb_end(&fb);

  fb_begin(&fb, "aliases");
  fb_prop_str(&fb, "opt_a", "sref0");
  if (!omit_req_alias)
    {
      fb_prop_str(&fb, "req_a", "sref0");
    }
  fb_end(&fb);

  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 0u);
  fb_end(&fb);

  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "sref0");
  fb_prop_u32(&fb, "phandle", 10u);
  fb_prop_str(&fb, "compatible", "test,dyn-sref");
  fb_prop_str(&fb, "family", "none");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 0u);
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_begin(&fb, "buf");
  fb_prop_str(&fb, "storage-name", "sref0_buf");
  fb_prop_u32(&fb, "bytes", bytes);
  fb_prop_u32(&fb, "align", align);
  if (domain != NULL)
    {
      fb_prop_str(&fb, "memory-domain", domain);
    }
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);

  fb_end(&fb);
  fb_w32(&fb, FDT_END);
  return finalize_fdt(&fb, out, cap, NULL, NULL);
}

static int test_unified_dynamic_dtb_bundle_contracts(void)
{
  static uint8_t dtb_ok[4096];
  static uint8_t dtb_bad[4096];
  static const os_driver_entry drvs[] =
  {
    {
      .compatible = "test,dyn-sref",
      .driver = &g_dyn_sref_drv,
      .hw_fields = g_dyn_sref_fields,
      .hw_field_count = 1u,
      .family = OS_FAMILY_NONE
    }
  };
  os_alias_entry aliases[2];
  os_platform_boot_desc bd;
  uint32_t ok_len;
  uint32_t bad_len;

  w6_clear_all_hooks();
  os_platform_reset();
  os_dma_reset();

  memset(aliases, 0, sizeof(aliases));
  aliases[0].alias = "opt_a";
  aliases[0].family = OS_FAMILY_NONE;
  aliases[0].optional = true;
  aliases[1].alias = "req_a";
  aliases[1].family = OS_FAMILY_NONE;
  aliases[1].optional = false;

  ok_len = build_dyn_sref_dtb("D2_SRAM1", 256u, 64u, false, dtb_ok, sizeof(dtb_ok));
  TEST_CHECK(ok_len > 40u);

  memset(&bd, 0, sizeof(bd));
  bd.drivers = drvs;
  bd.driver_count = 1u;
  bd.aliases = aliases;
  bd.alias_count = 2u;
  bd.default_dtb = dtb_ok;
  bd.default_dtb_size = ok_len;
  memcpy(bd.expected_fingerprint, k_test_fp, OS_DTB_FINGERPRINT_BYTES);

  /* 1. pre_alloc_mem_sync runs AFTER /memory-windows and STRICTLY BEFORE /devices
   *    while DMA alloc_count == 0 (starting from zero DMA topology!).
   */
  g_dyn_sync_calls = 0u;
  g_dyn_sync_fail_next = false;
  g_dyn_sync_saw_zero_probes = false;
  g_dyn_sync_topo_ok = false;
  g_dyn_sref_captured_buf = NULL;
  g_probe_count = 0u;
  os_platform_set_memory_sync_hook(dyn_pre_alloc_mem_sync_hook);
  TEST_CHECK(os_platform_boot(dtb_ok, ok_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_sync_calls == 1u && g_dyn_sync_saw_zero_probes && g_dyn_sync_topo_ok);
  TEST_CHECK(g_dyn_sref_captured_buf != NULL);
  TEST_CHECK((((uintptr_t)g_dyn_sref_captured_buf) & 63u) == 0u);
  TEST_CHECK((uintptr_t)g_dyn_sref_captured_buf >= (uintptr_t)g_test_d2_sram_arena &&
             (uintptr_t)g_dyn_sref_captured_buf + 256u <=
             (uintptr_t)g_test_d2_sram_arena + sizeof(g_test_d2_sram_arena));
  /* Active DMA slice blocks retiring dyn_d2_heap while booted (alloc_count > 0) */
  {
    os_memory_topology no_heap_topo = g_dyn_topo;
    no_heap_topo.heaps = NULL;
    no_heap_topo.heap_count = 0u;
    TEST_CHECK(os_dma_set_memory_topology(&no_heap_topo).code == OS_BUSY);
  }

  /* 2. Hot-reboot without manual reset: teardown frees prior DMA slices BEFORE
   *    os_dma_reset_heaps(), then pre_alloc_mem_sync restores DMA heaps cleanly.
   */
  g_probe_count = 0u;
  g_dyn_sync_topo_ok = false;
  TEST_CHECK(os_platform_boot(dtb_ok, ok_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_sync_calls == 2u && g_dyn_sync_saw_zero_probes && g_dyn_sync_topo_ok);

  /* Explicit os_platform_reset() + os_dma_reset_heaps() followed by reboot */
  os_platform_reset();
  os_dma_reset_heaps();
  g_probe_count = 0u;
  g_dyn_sync_topo_ok = false;
  TEST_CHECK(os_platform_boot(dtb_ok, ok_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_sync_calls == 3u && g_dyn_sync_topo_ok);

  /* 3a. mem_sync_fn failure on partition DTB cleanly falls back to default_dtb */
  os_platform_reset();
  g_dyn_sync_fail_next = true;
  TEST_CHECK(os_platform_boot_partition(dtb_ok, ok_len, &bd).code == OS_OK);
  TEST_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_FALLBACK_DTB) != 0u);
  TEST_CHECK(aliases[0].target != NULL && aliases[1].target != NULL);

  /* 3b. Failure AFTER /devices allocated DMA CRefStorage & bound opt_a alias
   *     (missing required alias req_a) MUST roll back:
   *     - zero dangling aliases[].target pointers
   *     - DMA alloc_count == 0 (os_dma_set_memory_topology succeeds!)
   *     - os_platform_boot_partition falls back cleanly to default_dtb
   */
  bad_len = build_dyn_sref_dtb("D2_SRAM1", 256u, 64u, true, dtb_bad, sizeof(dtb_bad));
  TEST_CHECK(bad_len > 40u);
  TEST_CHECK(os_platform_boot(dtb_bad, bad_len, &bd).code == OS_NOT_FOUND);
  TEST_CHECK(aliases[0].target == NULL && aliases[1].target == NULL);
  {
    os_memory_topology no_heap_topo = g_dyn_topo;
    no_heap_topo.heaps = NULL;
    no_heap_topo.heap_count = 0u;
    TEST_CHECK(os_dma_set_memory_topology(&no_heap_topo).code == OS_OK);
  }
  TEST_CHECK(dyn_install_multi_win_topo().code == OS_OK);

  TEST_CHECK(os_platform_boot_partition(dtb_bad, bad_len, &bd).code == OS_OK);
  TEST_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_FALLBACK_DTB) != 0u);
  TEST_CHECK(aliases[0].target != NULL && aliases[1].target != NULL);

  /* 4. Omitted memory-domain CRefStorage:
   *    (a) With live DMA topology -> allocates from Tier-0 ONCHIP_FAST DMA heap
   *        (is_dma_alloc == true: blocks topology swap while active, freed on reset)
   *    (b) Without live DMA topology (NULL) -> allocates from os_typed_zalloc_aligned
   */
  os_platform_set_memory_sync_hook(NULL);
  os_platform_reset();
  os_dma_reset();
  TEST_CHECK(dyn_install_multi_win_topo().code == OS_OK);

  bad_len = build_dyn_sref_dtb(NULL, 192u, 32u, false, dtb_bad, sizeof(dtb_bad));
  TEST_CHECK(bad_len > 40u);
  g_dyn_sref_captured_buf = NULL;
  TEST_CHECK(os_platform_boot(dtb_bad, bad_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_sref_captured_buf != NULL);
  TEST_CHECK((((uintptr_t)g_dyn_sref_captured_buf) & 31u) == 0u);
  TEST_CHECK((uintptr_t)g_dyn_sref_captured_buf >= (uintptr_t)g_test_d2_sram_arena &&
             (uintptr_t)g_dyn_sref_captured_buf + 192u <=
             (uintptr_t)g_test_d2_sram_arena + sizeof(g_test_d2_sram_arena));
  {
    os_memory_topology no_heap_topo = g_dyn_topo;
    no_heap_topo.heaps = NULL;
    no_heap_topo.heap_count = 0u;
    TEST_CHECK(os_dma_set_memory_topology(&no_heap_topo).code == OS_BUSY);
    os_platform_reset();
    TEST_CHECK(os_dma_set_memory_topology(&no_heap_topo).code == OS_OK);
  }

  /* (b) Without live DMA topology -> primary RAM fallback */
  os_dma_reset();
  TEST_CHECK(os_dma_get_memory_topology() == NULL);
  g_dyn_sref_captured_buf = NULL;
  TEST_CHECK(os_platform_boot(dtb_bad, bad_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_sref_captured_buf != NULL);
  TEST_CHECK((((uintptr_t)g_dyn_sref_captured_buf) & 31u) == 0u);
  memset(g_dyn_sref_captured_buf, 0x5A, 192u);
  os_platform_reset();

  /* 5. Explicit memory-domain CRefStorage fail-closed contracts:
   *    (a) Live DMA topology absent -> OS_DMA_UNREACHABLE
   *    (b) Live RW window with no covering DMA heap -> OS_DMA_UNREACHABLE
   *    (c) Live read-only window -> OS_PERMISSION_DENIED
   */
  os_dma_reset();
  TEST_CHECK(os_platform_boot(dtb_ok, ok_len, &bd).code == OS_DMA_UNREACHABLE);

  TEST_CHECK(dyn_install_multi_win_topo().code == OS_OK);
  bad_len = build_dyn_sref_dtb("NO_HEAP_WIN", 128u, 32u, false, dtb_bad, sizeof(dtb_bad));
  TEST_CHECK(bad_len > 40u);
  TEST_CHECK(os_platform_boot(dtb_bad, bad_len, &bd).code == OS_DMA_UNREACHABLE);

  bad_len = build_dyn_sref_dtb("RO_FLASH", 128u, 32u, false, dtb_bad, sizeof(dtb_bad));
  TEST_CHECK(bad_len > 40u);
  TEST_CHECK(os_platform_boot(dtb_bad, bad_len, &bd).code == OS_PERMISSION_DENIED);

  /* 6. [F1] Hot re-boot via os_platform_boot_late() with active derived-heap
   *    CRefStorage slice MUST tear down prior devices & DMA allocations
   *    STRICTLY BEFORE calling mem_init_fn (so base topology reset + MPU
   *    reprogramming succeeds with OS_OK instead of OS_BUSY).
   */
  os_platform_reset();
  os_dma_reset();
  w6_clear_all_hooks();
  TEST_CHECK(dyn_install_multi_win_topo().code == OS_OK);
  os_dma_reset();

  bd.memory_windows = &g_dyn_wins[0];
  bd.memory_window_count = 1u;
  g_dyn_init_calls = 0u;
  g_dyn_init_saw_zero_devs = false;
  g_dyn_init_base_topo_ok = false;
  g_dyn_sync_calls = 0u;
  g_dyn_sref_captured_buf = NULL;
  os_platform_set_memory_init_hook(dyn_boot_late_mem_init_hook);

  /* Cold boot via os_platform_boot_late() */
  TEST_CHECK(os_platform_boot_late(dtb_ok, ok_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_init_calls == 1u && g_dyn_init_saw_zero_devs &&
             g_dyn_init_base_topo_ok && g_dyn_sync_calls == 0u);
  TEST_CHECK(g_dyn_sref_captured_buf != NULL);

  /* Hot re-boot WITHOUT os_platform_reset() while D2_SRAM1 slice is active! */
  g_dyn_init_saw_zero_devs = false;
  g_dyn_init_base_topo_ok = false;
  g_dyn_sref_captured_buf = NULL;
  TEST_CHECK(os_platform_boot_late(dtb_ok, ok_len, &bd).code == OS_OK);
  TEST_CHECK(g_dyn_init_calls == 2u && g_dyn_init_saw_zero_devs &&
             g_dyn_init_base_topo_ok && g_dyn_sync_calls == 0u);
  TEST_CHECK(g_dyn_sref_captured_buf != NULL);
  TEST_CHECK((uintptr_t)g_dyn_sref_captured_buf >= (uintptr_t)g_test_d2_sram_arena &&
             (uintptr_t)g_dyn_sref_captured_buf + 256u <=
             (uintptr_t)g_test_d2_sram_arena + sizeof(g_test_d2_sram_arena));
  w6_clear_all_hooks();
  bd.memory_windows = NULL;
  bd.memory_window_count = 0u;

  /* 7. [F2] Decoding CRefStorage (explicit AND omitted memory-domain) MUST NOT
   *    call os_dma_get_memory_topology() or pin g_os_dma_view->exposed.
   *    In-place os_dma_update_window_policy() succeeds even in ISR context iff
   *    !exposed, and returns OS_INVALID_CONTEXT once exposed == true.
   */
  os_platform_reset();
  os_dma_reset();
  TEST_CHECK(dyn_install_multi_win_topo().code == OS_OK);
  TEST_CHECK(os_platform_boot(dtb_ok, ok_len, &bd).code == OS_OK);
  g_host_in_isr = true;
  TEST_CHECK(os_dma_update_window_policy(
               (uintptr_t)g_dyn_noheap_arena, sizeof(g_dyn_noheap_arena),
               OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE,
               OS_CACHE_POLICY_NONE, 32u).code == OS_OK);
  g_host_in_isr = false;

  os_platform_reset();
  os_dma_reset();
  TEST_CHECK(dyn_install_multi_win_topo().code == OS_OK);
  bad_len = build_dyn_sref_dtb(NULL, 192u, 32u, false, dtb_bad, sizeof(dtb_bad));
  TEST_CHECK(bad_len > 40u);
  TEST_CHECK(os_platform_boot(dtb_bad, bad_len, &bd).code == OS_OK);
  g_host_in_isr = true;
  TEST_CHECK(os_dma_update_window_policy(
               (uintptr_t)g_dyn_noheap_arena, sizeof(g_dyn_noheap_arena),
               OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE,
               OS_CACHE_POLICY_NONE, 32u).code == OS_OK);
  g_host_in_isr = false;

  /* Positive control: explicit os_dma_get_memory_topology() pins exposed == true */
  TEST_CHECK(os_dma_get_memory_topology() != NULL);
  g_host_in_isr = true;
  TEST_CHECK(os_dma_update_window_policy(
               (uintptr_t)g_dyn_noheap_arena, sizeof(g_dyn_noheap_arena),
               OS_MEMORY_ACCESS_RW, OS_CACHE_POLICY_NONE, 32u).code ==
             OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  os_platform_reset();
  os_dma_reset();
  return 0;
}

/* [F3] Verify allocate_dma_bindings() OOM in os_platform_boot_partition()
 * marks decode_failed and cleanly falls back to boot_desc->default_dtb.
 */
static int test_dma_bindings_oom_fallback(const uint8_t *valid_dtb,
                                          uint32_t valid_len)
{
  os_platform_boot_desc bd = make_boot_desc(valid_dtb, valid_len);
  uint32_t skip;
  uint32_t dma_binding_skip = UINT32_MAX;
  os_result res;

  w6_clear_all_hooks();
  for (skip = 0u; skip < 64u; skip++)
    {
      reset_counters();
      host_fault_inject_reset();
      host_fault_inject_zalloc_fail(skip, 1u);
      res = os_platform_boot(valid_dtb, valid_len, &bd);
      host_fault_inject_reset();
      if (res.code == OS_NO_MEMORY &&
          strstr(os_platform_last_boot_error(), "DMA binding table") != NULL)
        {
          dma_binding_skip = skip;
          break;
        }
    }
  TEST_CHECK(dma_binding_skip != UINT32_MAX);

  reset_counters();
  host_fault_inject_reset();
  host_fault_inject_zalloc_fail(dma_binding_skip, 1u);
  res = os_platform_boot_partition(valid_dtb, valid_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(host_fault_inject_zalloc_hits() == 1u);
  TEST_CHECK((os_platform_get_boot_flags() & OS_BOOT_FLAG_FALLBACK_DTB) != 0u);
  TEST_CHECK(os_platform_device_count() == 3u);
  host_fault_inject_reset();
  os_platform_reset();
  return 0;
}

int main(void)
{
  uint8_t valid_dtb[16384];
  uint8_t mut_dtb[16384];
  uint32_t valid_crc_off;
  uint32_t valid_fp_off;
  dtb_mut_opts opts;
  uint32_t valid_len;
  os_platform_boot_desc bd;
  os_result res;
  const os_device_desc *resolved = NULL;

  memset(&opts, 0, sizeof(opts));
  valid_len = build_test_dtb(&opts, valid_dtb, sizeof(valid_dtb));
  valid_crc_off = g_last_crc_off;
  valid_fp_off = g_last_fp_off;
  TEST_CHECK(valid_len > 40u);
  TEST_CHECK(valid_dtb[0] == 0xd0u && valid_dtb[1] == 0x0du &&
             valid_dtb[2] == 0xfeu && valid_dtb[3] == 0xedu);

  bd = make_boot_desc(valid_dtb, valid_len);

  /* 1. Happy-path full boot + field-by-field verification (§8.1 Test 3) */
  reset_counters();
  TEST_CHECK(os_dtb_valid(valid_dtb, valid_len, bd.expected_fingerprint));
  res = os_platform_boot(valid_dtb, valid_len, &bd);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(strcmp(os_platform_board_name(), "ics-stm32h723zg-test") == 0);
  TEST_CHECK(os_platform_system_clock_hz() == UINT64_C(550000000));
  TEST_CHECK(os_platform_device_count() == 3u);

  /* Stage 30 devices (spi0, uart0) probed BEFORE Stage 40 child (flash0) */
  TEST_CHECK(g_probe_count == 3u);
  TEST_CHECK(g_probe_order[2] == 2u);

  /* Session-parked devices (spi0, uart0) parked clocks & DMA after probe! */
  TEST_CHECK(g_clk_active_count == 0);
  TEST_CHECK(g_dma_active_count == 0);
  TEST_CHECK(g_irq_active_count == 0);
  TEST_CHECK(g_pin_active_count == 1);

  /* Verify decoded struct fields match 100% */
  TEST_CHECK(g_captured_bus_cfg.reg_base == (uintptr_t)0x40013400u);
  TEST_CHECK(g_captured_bus_cfg.label != NULL && strcmp(g_captured_bus_cfg.label, "SPI4_BUS") == 0);
  TEST_CHECK(g_captured_bus_cfg.opt_dma == NULL);
  TEST_CHECK(g_captured_bus_cfg.scratch != NULL);
  TEST_CHECK((((uintptr_t)g_captured_bus_cfg.scratch) & 31u) == 0u);
  TEST_CHECK((uintptr_t)g_captured_bus_cfg.scratch >= (uintptr_t)g_test_d2_sram_arena &&
             (uintptr_t)g_captured_bus_cfg.scratch + 256u <=
             (uintptr_t)g_test_d2_sram_arena + sizeof(g_test_d2_sram_arena));

  TEST_CHECK(g_captured_child_cfg.bus_ref == os_platform_find_by_name("spi0"));
  TEST_CHECK(g_captured_child_cfg.clk_prov_ref == &g_mock_clk_prov.base);
  TEST_CHECK(g_captured_child_cfg.signed_trim == -17);
  TEST_CHECK(g_captured_child_cfg.fast_mode == true);

  TEST_CHECK(g_captured_uart_cfg.reg_base == (uintptr_t)0x40011000u);
  TEST_CHECK(g_captured_uart_cfg.rx_dma != NULL);
  TEST_CHECK(g_captured_uart_dma.stream_id == 0u && g_captured_uart_dma.master_id == 2u);

  {
    const os_device_desc *udev = os_platform_find_by_name("uart0");
    const os_uart_family_config_t *ufc;
    const struct mock_pin_cfg *pcfg;
    TEST_CHECK(udev != NULL && udev->family_config != NULL);
    ufc = (const os_uart_family_config_t *)(uintptr_t)udev->family_config;
    TEST_CHECK(ufc->initial_line.baudrate == 115200u);
    TEST_CHECK(ufc->rx_ring != NULL);
    TEST_CHECK((((uintptr_t)ufc->rx_ring) & 31u) == 0u);
    TEST_CHECK((uintptr_t)ufc->rx_ring >= (uintptr_t)g_test_d2_sram_arena &&
               (uintptr_t)ufc->rx_ring + 128u <=
               (uintptr_t)g_test_d2_sram_arena + sizeof(g_test_d2_sram_arena));
    TEST_CHECK((uintptr_t)ufc->rx_ring + 128u <= (uintptr_t)g_captured_bus_cfg.scratch ||
               (uintptr_t)g_captured_bus_cfg.scratch + 256u <= (uintptr_t)ufc->rx_ring);
    TEST_CHECK(ufc->rx_ring_bytes == 128u);
    TEST_CHECK(ufc->dma.tx_mode == OS_TRANSPORT_IRQ);
    TEST_CHECK(ufc->dma.rx_mode == OS_TRANSPORT_DMA);
    TEST_CHECK(ufc->dma.rx_master_id == 2u);
    TEST_CHECK(ufc->dma.rx_max_step_bytes == 65535u);

    const os_device_desc *sdev = os_platform_find_by_name("spi0");
    TEST_CHECK(sdev != NULL && sdev->resource_count == 2u);
    pcfg = (const struct mock_pin_cfg *)(uintptr_t)sdev->resources[1].config;
    TEST_CHECK(pcfg->entry_count == 2u);
    TEST_CHECK(pcfg->entries[0].port_base == (uintptr_t)0x58021000u);
    TEST_CHECK(pcfg->entries[0].pin_num == 2u && pcfg->entries[0].af == 5u);
    TEST_CHECK(pcfg->entries[1].pin_num == 6u && pcfg->entries[1].af == 5u);
  }

  /* Verify alias & /dev/typed path resolution */
  TEST_CHECK(os_platform_resolve_alias("debug", false, OS_FAMILY_UART, &resolved).code == OS_OK);
  TEST_CHECK(resolved == os_platform_find_by_name("uart0"));
  TEST_CHECK(os_platform_resolve_alias("storage", true, OS_FAMILY_MTD, &resolved).code == OS_OK);
  TEST_CHECK(resolved == os_platform_find_by_name("flash0"));
  TEST_CHECK(os_platform_resolve_alias("optional_uart", true, OS_FAMILY_UART, &resolved).code == OS_NOT_FOUND);
  TEST_CHECK(os_platform_resolve_path("/dev/typed/debug", OS_FAMILY_UART, &resolved).code == OS_OK);
  TEST_CHECK(resolved == os_platform_find_by_name("uart0"));
  TEST_CHECK(os_platform_resolve_path("/dev/typed/uart0", OS_FAMILY_UART, &resolved).code == OS_OK);
  TEST_CHECK(os_platform_resolve_path("/dev/uart0", OS_FAMILY_UART, &resolved).code == OS_INVALID_ARGUMENT);

  /* 2. Malformed DTB vectors (§8.1 Test 4) */
  /* 2a. Truncated */
  reset_counters();
  TEST_CHECK(!os_dtb_valid(valid_dtb, 24u, bd.expected_fingerprint));
  TEST_CHECK(os_platform_boot(valid_dtb, valid_len - 4u, &bd).code != OS_OK);

  /* 2b. Bad CRC */
  memcpy(mut_dtb, valid_dtb, valid_len);
  mut_dtb[valid_len - 1u] ^= 0xFFu;
  TEST_CHECK(!os_dtb_valid(mut_dtb, valid_len, bd.expected_fingerprint));
  TEST_CHECK(os_platform_boot(mut_dtb, valid_len, &bd).code != OS_OK);

  /* 2c. Fingerprint mismatch */
  memcpy(mut_dtb, valid_dtb, valid_len);
  mut_dtb[valid_fp_off + 5u] ^= 0x01u;
  write_be32(mut_dtb + valid_crc_off, crc32_ieee_slot(mut_dtb, valid_len, valid_crc_off));
  TEST_CHECK(!os_dtb_valid(mut_dtb, valid_len, bd.expected_fingerprint));
  TEST_CHECK(os_platform_boot(mut_dtb, valid_len, &bd).code != OS_OK);

  /* 2d. Unincluded driver compatible */
  memset(&opts, 0, sizeof(opts));
  opts.uart_compat = "vendor,unincluded-uart";
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_NOT_FOUND);
  }

  /* 2e. Dynamic device scaling beyond old static capacity (5 devices -> OS_OK) */
  memset(&opts, 0, sizeof(opts));
  opts.extra_devices = 2u; /* 3 + 2 = 5 devices dynamically allocated */
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_OK);
    TEST_CHECK(os_platform_device_count() == 5u);
  }

  /* 2f. CRefStorage exceeding D2_SRAM1 DMA heap -> OS_NO_MEMORY */
  memset(&opts, 0, sizeof(opts));
  opts.storage_bytes = 16384u; /* > 8192B D2_SRAM1 DMA heap */
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_NO_MEMORY);
  }

  /* 2g. Parent phandle cycle */
  memset(&opts, 0, sizeof(opts));
  opts.cycle_parents = true;
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_CONFIG_CONFLICT);
  }

  /* 2h. Invalid BOOL value (2) & unexpected unknown property */
  memset(&opts, 0, sizeof(opts));
  opts.bad_bool_val = true;
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_INVALID_ARGUMENT);
  }

  memset(&opts, 0, sizeof(opts));
  opts.extra_unknown_prop = true;
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_TYPE_MISMATCH);
  }

  /* 2i. Out-of-bounds field offset in decode table */
  {
    os_dtb_field_desc bad_field = g_bus_hw_fields[0];
    os_driver_entry bad_drv_entries[4];
    os_platform_boot_desc bad_bd = bd;
    bad_field.offset = (uint16_t)(sizeof(struct mock_bus_hw_cfg) + 8u);
    memcpy(bad_drv_entries, g_test_drivers, sizeof(g_test_drivers));
    bad_drv_entries[0].hw_fields = &bad_field;
    bad_drv_entries[0].hw_field_count = 1u;
    bad_bd.drivers = bad_drv_entries;
    reset_counters();
    TEST_CHECK(os_platform_boot(valid_dtb, valid_len, &bad_bd).code == OS_CONFIG_CONFLICT);
  }

  /* 2j. Missing required alias & mismatched alias family */
  memset(&opts, 0, sizeof(opts));
  opts.omit_debug_alias = true;
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_NOT_FOUND);
  }

  memset(&opts, 0, sizeof(opts));
  opts.mismatch_debug_family = true;
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_TYPE_MISMATCH);
  }

  /* 2k. Probe failure rolls back resources & fails boot when required alias fails */
  reset_counters();
  g_fail_uart_probe = true;
  res = os_platform_boot(valid_dtb, valid_len, &bd);
  TEST_CHECK(res.code == OS_DEPENDENCY_FAILED);
  /* uart0's clock and DMA must have been rolled back on probe failure! */
  TEST_CHECK(g_clk_active_count == 0);
  TEST_CHECK(g_dma_active_count == 0);

  /* 2l. Cross-device DMA stream conflict between session-parked peripherals
   * (spi0 and uart0 both declaring stream_id=0) MUST be caught at boot!
   */
  memset(&opts, 0, sizeof(opts));
  opts.conflict_spi_uart_dma = true;
  {
    uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_DEPENDENCY_FAILED);
    TEST_CHECK(os_platform_find_by_name("uart0") != NULL);
    TEST_CHECK(os_platform_find_by_name("uart0")->state == OS_DEVICE_STATE_FAILED);
    /* spi0's boot-time DMA hold must still be parked cleanly at end of boot! */
    TEST_CHECK(g_dma_active_count == 0);
    TEST_CHECK(g_dma_reserved_mask == 0u);
  }

  /* 2m. Standard FDT check & os_platform_boot_partition fallback verification */
  {
    uint32_t bflags = 0u;
    TEST_CHECK(os_dtb_check(valid_dtb, valid_len, bd.expected_fingerprint, &bflags));
    TEST_CHECK(bflags == OS_BOOT_FLAG_NONE);

    /* Valid external DTB inside 16KB 0xFF-erased Flash partition -> boots external */
    memset(mut_dtb, 0xFF, sizeof(mut_dtb));
    memcpy(mut_dtb, valid_dtb, valid_len);
    reset_counters();
    TEST_CHECK(os_platform_boot_partition(mut_dtb, sizeof(mut_dtb), &bd).code == OS_OK);
    TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_NONE);

    /* Erased 0xFF Flash partition -> falls back to default_dtb */
    memset(mut_dtb, 0xFF, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot_partition(mut_dtb, sizeof(mut_dtb), &bd).code == OS_OK);
    TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);

    /* Fingerprint mismatch in external Flash partition -> falls back with FINGERPRINT_MISMATCH */
    memcpy(mut_dtb, valid_dtb, valid_len);
    mut_dtb[valid_fp_off] ^= 0xFFu;
    write_be32(mut_dtb + valid_crc_off, crc32_ieee_slot(mut_dtb, valid_len, valid_crc_off));
    TEST_CHECK(!os_dtb_check(mut_dtb, valid_len, bd.expected_fingerprint, &bflags));
    TEST_CHECK(bflags == (OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH));
    reset_counters();
    TEST_CHECK(os_platform_boot_partition(mut_dtb, valid_len, &bd).code == OS_OK);
    TEST_CHECK(os_platform_get_boot_flags() ==
               (OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH));

    /* CRC corruption -> falls back with OS_BOOT_FLAG_FALLBACK_DTB */
    memcpy(mut_dtb, valid_dtb, valid_len);
    mut_dtb[valid_len - 1u] ^= 0x01u;
    TEST_CHECK(!os_dtb_check(mut_dtb, valid_len, bd.expected_fingerprint, &bflags));
    TEST_CHECK(bflags == OS_BOOT_FLAG_FALLBACK_DTB);
    reset_counters();
    TEST_CHECK(os_platform_boot_partition(mut_dtb, valid_len, &bd).code == OS_OK);
    TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);

    /* Schema decode error (e.g. unincluded driver) in external partition -> falls back to default_dtb */
    memset(&opts, 0, sizeof(opts));
    opts.uart_compat = "vendor,unincluded-uart";
    {
      uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
      reset_counters();
      TEST_CHECK(os_platform_boot_partition(mut_dtb, mlen, &bd).code == OS_OK);
      TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);
    }

    /* Non-UART /chosen/console ("spi0") rejected at decode time -> falls back to default_dtb */
    memset(&opts, 0, sizeof(opts));
    opts.non_uart_console = true;
    {
      uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
      reset_counters();
      TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_TYPE_MISMATCH);
      reset_counters();
      TEST_CHECK(os_platform_boot_partition(mut_dtb, mlen, &bd).code == OS_OK);
      TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);
      TEST_CHECK(os_platform_chosen_console() == os_platform_find_by_name("uart0"));
    }
  }

  /* 2n. Pure /memory-windows decode & legacy 0x8 bit rejection */
  {
    uint32_t wcount = 0u;
    const os_memory_window *wins;

    memset(&opts, 0, sizeof(opts));
    opts.emit_external_mem_windows = true;
    opts.tx_only_uart = true;
    {
      uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
      reset_counters();
      TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_OK);
      wins = os_platform_memory_windows(&wcount);
      TEST_CHECK(wins != NULL && wcount == 3u);
      TEST_CHECK(strcmp(wins[1].name, "FMC_SDRAM") == 0);
      TEST_CHECK(wins[1].cpu_base == (uintptr_t)0xC0000000u);
      TEST_CHECK(wins[1].size == (size_t)0x02000000u);
      {
        const os_device_desc *udev = os_platform_find_by_name("uart0");
        const os_uart_family_config_t *ufc =
          (const os_uart_family_config_t *)(uintptr_t)udev->family_config;
        TEST_CHECK(ufc->rx_ring == NULL && ufc->rx_ring_bytes == 0u);
      }
    }

    memset(&opts, 0, sizeof(opts));
    opts.overlap_mem_windows = true;
    {
      uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
      reset_counters();
      TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_CONFIG_CONFLICT);
    }

    /* Deleted legacy 0x8 bit (OS_MEMORY_ACCESS_DMA_ALLOC) MUST be rejected! */
    memset(&opts, 0, sizeof(opts));
    opts.bad_legacy_dma_alloc_bit = true;
    opts.tx_only_uart = true;
    {
      uint32_t mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
      reset_counters();
      TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_INVALID_ARGUMENT);
    }
  }

  /* 2o. chosen_console boot-handoff clock refcount balance (0 -> 1 -> 2 -> 1 -> 0) & rollback */
  {
    uint32_t mlen;
    os_uart console_uart = { 0u };

    memset(&opts, 0, sizeof(opts));
    opts.tx_only_uart = true;
    mlen = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));

    os_platform_set_console_boot_clock_hold(true);
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_OK);
    /* chosen.console ("uart0") keeps +1 boot clock reference while spi0 parks */
    TEST_CHECK(g_clk_active_count == 1);

    TEST_CHECK(os_uart_open_path("/dev/typed/uart0", &console_uart).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 2);

    os_platform_release_console_boot_clock();
    TEST_CHECK(g_clk_active_count == 1);
    /* Idempotent second call must not underflow */
    os_platform_release_console_boot_clock();
    TEST_CHECK(g_clk_active_count == 1);

    TEST_CHECK(os_uart_close(console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 0);

    /* Failed late console handoff rollback drops boot-held reference cleanly */
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 1);
    /* Re-boot before late console handoff releases prior boot clock (1 -> 0 -> 1) */
    os_uart_family_reset();
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 1);
    os_platform_release_console_boot_clock();
    TEST_CHECK(g_clk_active_count == 0);

    /* Failed chosen.console probe must not hold or underflow boot clock */
    reset_counters();
    g_fail_uart_probe = true;
    TEST_CHECK(os_platform_boot(mut_dtb, mlen, &bd).code == OS_DEPENDENCY_FAILED);
    TEST_CHECK(g_clk_active_count == 0);
    os_platform_release_console_boot_clock();
    TEST_CHECK(g_clk_active_count == 0);

    os_platform_set_console_boot_clock_hold(false);
  }

  /* 3. Standardized os_platform_boot_late causal initialization order & failure/fallback paths */
  {
    uint32_t tx_only_len;
    uint32_t ext_mem_len;
    uint8_t ext_mem_dtb[16384];

    memset(&opts, 0, sizeof(opts));
    opts.tx_only_uart = true;
    tx_only_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    TEST_CHECK(tx_only_len > 40u);

    memset(&opts, 0, sizeof(opts));
    opts.tx_only_uart = true;
    opts.emit_external_mem_windows = true;
    ext_mem_len = build_test_dtb(&opts, ext_mem_dtb, sizeof(ext_mem_dtb));
    TEST_CHECK(ext_mem_len > 40u);

    bd = make_boot_desc(mut_dtb, tx_only_len);

    g_trace_lifecycle = true;
    g_stage0_early_claim_simulated = true;
    g_fail_memory_init = false;
    g_reject_sync_window_count = 0u;
    g_fail_console_handoff = false;
    g_fail_board_late_hook = false;

    static const os_platform_console_ops mock_console_ops =
    {
      .handoff = mock_console_handoff_hook,
      .quiesce = NULL
    };

    os_platform_set_console_boot_clock_hold(true);
    os_platform_set_memory_init_hook(mock_memory_init_hook);
    os_platform_set_memory_sync_hook(NULL);
    os_platform_set_console_ops(&mock_console_ops);
    os_platform_set_early_retire_hook(mock_early_retire_hook);
    os_platform_set_board_late_hook(mock_board_late_hook);

    /* 3a. Exact happy-path sequence on valid external DTB:
     * memory_init -> memory_sync -> Stage 30 probes (spi0, uart0)
     * -> Stage 40 child probe (flash0) -> console_handoff -> early_retire -> board_late_hook
     */
    reset_counters();
    TEST_CHECK(os_platform_boot_late(ext_mem_dtb, ext_mem_len, &bd).code == OS_OK);
    TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_NONE);
    TEST_CHECK(g_synced_window_count == 3u);
    TEST_CHECK(g_lifecycle_count == 8u);
    TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
    TEST_CHECK(g_lifecycle_events[1] == LC_MEMORY_SYNC);
    TEST_CHECK(g_lifecycle_events[2] == LC_PROBE_BUS_30);
    TEST_CHECK(g_lifecycle_events[3] == LC_PROBE_UART_30);
    TEST_CHECK(g_lifecycle_events[4] == LC_PROBE_CHILD_40);
    TEST_CHECK(g_lifecycle_events[5] == LC_CONSOLE_HANDOFF);
    TEST_CHECK(g_lifecycle_events[6] == LC_EARLY_RETIRE);
    TEST_CHECK(g_lifecycle_events[7] == LC_BOARD_LATE_HOOK);
    TEST_CHECK(!g_stage0_early_held);
    TEST_CHECK(g_emergency_console_alive);
    TEST_CHECK(g_early_retire_clk_snapshot == 1);
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(g_dma_active_count == 1);
    TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(!g_emergency_console_alive);
    TEST_CHECK(g_dma_active_count == 0);

    /* 3b. Default weak/no-op os_board_late_hook() when no custom board hook registered
     * (cold boot with identical memory windows skips redundant memory_sync!)
     */
    os_platform_set_board_late_hook(NULL);
    reset_counters();
    TEST_CHECK(os_board_late_hook().code == OS_OK);
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_OK);
    TEST_CHECK(g_lifecycle_count == 6u);
    TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
    TEST_CHECK(g_lifecycle_events[1] == LC_PROBE_BUS_30);
    TEST_CHECK(g_lifecycle_events[2] == LC_PROBE_UART_30);
    TEST_CHECK(g_lifecycle_events[3] == LC_PROBE_CHILD_40);
    TEST_CHECK(g_lifecycle_events[4] == LC_CONSOLE_HANDOFF);
    TEST_CHECK(g_lifecycle_events[5] == LC_EARLY_RETIRE);
    TEST_CHECK(g_emergency_console_alive);
    TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(!g_emergency_console_alive);
    os_platform_set_board_late_hook(mock_board_late_hook);

    /* 3c. Fallback paths:
     *   (i)  0xFF erased Flash partition -> fallback to embedded default DTB
     *        (cold boot, identical memory windows -> no redundant memory_sync)
     *   (ii) External DTB /memory-windows rejected by memory_sync_hook BEFORE any
     *        device probe -> zero probes on external DTB, clean fallback to default DTB!
     */
    {
      uint8_t erased_part[512];
      memset(erased_part, 0xFF, sizeof(erased_part));
      reset_counters();
      TEST_CHECK(os_platform_boot_late(erased_part, sizeof(erased_part), &bd).code == OS_OK);
      TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);
      TEST_CHECK(g_lifecycle_count == 7u);
      TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
      TEST_CHECK(g_lifecycle_events[1] == LC_PROBE_BUS_30);
      TEST_CHECK(g_lifecycle_events[4] == LC_CONSOLE_HANDOFF);
      TEST_CHECK(g_lifecycle_events[5] == LC_EARLY_RETIRE);
      TEST_CHECK(g_lifecycle_events[6] == LC_BOARD_LATE_HOOK);
      TEST_CHECK(g_emergency_console_alive);
      TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
      TEST_CHECK(g_clk_active_count == 0);

      g_reject_sync_window_count = 3u; /* Reject ext_mem_dtb (3 windows), accept default_dtb (1 window) */
      reset_counters();
      TEST_CHECK(os_platform_boot_late(ext_mem_dtb, ext_mem_len, &bd).code == OS_OK);
      TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_FALLBACK_DTB);
      TEST_CHECK(g_synced_window_count == 1u);
      TEST_CHECK(g_lifecycle_count == 9u);
      TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
      TEST_CHECK(g_lifecycle_events[1] == LC_MEMORY_SYNC); /* Rejected external /memory-windows */
      TEST_CHECK(g_lifecycle_events[2] == LC_MEMORY_SYNC); /* Synced fallback default_dtb */
      TEST_CHECK(g_lifecycle_events[3] == LC_PROBE_BUS_30);
      TEST_CHECK(g_lifecycle_events[4] == LC_PROBE_UART_30);
      TEST_CHECK(g_lifecycle_events[5] == LC_PROBE_CHILD_40);
      TEST_CHECK(g_lifecycle_events[6] == LC_CONSOLE_HANDOFF);
      TEST_CHECK(g_lifecycle_events[7] == LC_EARLY_RETIRE);
      TEST_CHECK(g_lifecycle_events[8] == LC_BOARD_LATE_HOOK);
      TEST_CHECK(g_emergency_console_alive);
      TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
      TEST_CHECK(g_clk_active_count == 0);
      g_reject_sync_window_count = 0u;
    }

    /* 3d. Failure & deterministic resource cleanup paths (verifying Stage-0 emergency
     *     UART clock stays alive for [TYPED-BOOT] Fatal boot failure + PANIC()!)
     */
    /* (i) memory_init fails -> clears stale boot_flags, aborts before decode/probe/retire,
     *     and preserves Stage-0 emergency UART (+1 early clock)!
     */
    g_fail_memory_init = true;
    reset_counters();
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_CONFIG_CONFLICT);
    TEST_CHECK(os_platform_get_boot_flags() == OS_BOOT_FLAG_NONE);
    TEST_CHECK(g_lifecycle_count == 1u);
    TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
    TEST_CHECK(!g_early_retired);
    TEST_CHECK(g_stage0_early_held && g_emergency_console_alive);
    TEST_CHECK(g_clk_active_count == 1);
    g_fail_memory_init = false;

    /* (ii) Stage 30 chosen.console ("uart0") probes READY holding +1 boot clock
     *      (total clk = 2: +1 Stage-0 early + +1 boot hold), then Stage 40 required
     *      alias ("storage") fails probe -> os_platform_boot_late deterministically
     *      releases console_boot_clock (2 -> 1) WITHOUT gating Stage-0 emergency UART!
     */
    g_test_aliases[1].optional = false; /* Make "storage" -> flash0 required */
    reset_counters();
    g_fail_child_probe = true;
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_DEPENDENCY_FAILED);
    TEST_CHECK(g_lifecycle_count == 3u);
    TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
    TEST_CHECK(g_lifecycle_events[1] == LC_PROBE_BUS_30);
    TEST_CHECK(g_lifecycle_events[2] == LC_PROBE_UART_30);
    TEST_CHECK(g_stage0_early_held && g_emergency_console_alive);
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(g_dma_active_count == 0);
    TEST_CHECK(!g_early_retired);
    g_test_aliases[1].optional = true;

    /* (ii-b) Stage 30 chosen.console ("uart0") itself fails probe -> device clock
     *        rolls back (2 -> 1) while Stage-0 emergency UART stays alive for PANIC!
     */
    reset_counters();
    g_fail_uart_probe = true;
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_DEPENDENCY_FAILED);
    TEST_CHECK(g_stage0_early_held && g_emergency_console_alive);
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(g_dma_active_count == 0);
    TEST_CHECK(!g_early_retired);

    /* (iii) console_handoff fails -> deterministically releases console_boot_clock (2 -> 1),
     *       skips early_retire, and keeps Stage-0 emergency UART alive for PANIC!
     */
    g_fail_console_handoff = true;
    reset_counters();
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_IO_ERROR);
    TEST_CHECK(g_lifecycle_count == 5u);
    TEST_CHECK(g_lifecycle_events[4] == LC_CONSOLE_HANDOFF);
    TEST_CHECK(g_stage0_early_held && g_emergency_console_alive);
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(!g_early_retired);
    g_fail_console_handoff = false;

    /* (iv) Console disabled (console_handoff == NULL) -> releases boot-held console clock
     *      (2 -> 1) BEFORE early_retire runs, and early_retire gates off unclaimed Stage-0
     *      UART clock cleanly (1 -> 0)!
     */
    os_platform_set_console_ops(NULL);
    reset_counters();
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_OK);
    TEST_CHECK(g_lifecycle_count == 6u);
    TEST_CHECK(g_lifecycle_events[3] == LC_PROBE_CHILD_40);
    TEST_CHECK(g_lifecycle_events[4] == LC_EARLY_RETIRE);
    TEST_CHECK(g_lifecycle_events[5] == LC_BOARD_LATE_HOOK);
    TEST_CHECK(!g_stage0_early_held && !g_emergency_console_alive);
    TEST_CHECK(g_early_retire_clk_snapshot == 0);
    TEST_CHECK(g_clk_active_count == 0);
    os_platform_set_console_ops(&mock_console_ops);

    /* (v) Custom board_late_hook failure propagates cleanly after early_retire
     *     while active console UART session stays alive for PANIC!
     */
    g_fail_board_late_hook = true;
    reset_counters();
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_IO_ERROR);
    TEST_CHECK(g_lifecycle_count == 7u);
    TEST_CHECK(g_lifecycle_events[5] == LC_EARLY_RETIRE);
    TEST_CHECK(g_lifecycle_events[6] == LC_BOARD_LATE_HOOK);
    TEST_CHECK(g_early_retired && g_emergency_console_alive);
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(!g_emergency_console_alive);
    g_fail_board_late_hook = false;

    /* (vi) NULL boot_desc rejected cleanly */
    TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, NULL).code == OS_INVALID_ARGUMENT);

    /* (vii) Cold-boot zero-churn vs hot re-boot teardown+sync path */
    {
      reset_counters();
      TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_OK);
      /* Cold boot with identical windows skips redundant memory_sync */
      TEST_CHECK(g_lifecycle_count == 7u);
      TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
      TEST_CHECK(g_lifecycle_events[1] == LC_PROBE_BUS_30);
      TEST_CHECK(g_lifecycle_events[2] == LC_PROBE_UART_30);
      TEST_CHECK(g_lifecycle_events[3] == LC_PROBE_CHILD_40);
      TEST_CHECK(g_lifecycle_events[4] == LC_CONSOLE_HANDOFF);
      TEST_CHECK(g_lifecycle_events[5] == LC_EARLY_RETIRE);
      TEST_CHECK(g_lifecycle_events[6] == LC_BOARD_LATE_HOOK);
      TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
      TEST_CHECK(g_clk_active_count == 0);

      /* Hot re-boot (without os_platform_reset) MUST tear down prior devices
       * BEFORE LC_MEMORY_INIT; with identical windows, zero redundant
       * LC_MEMORY_SYNC runs after fresh LC_MEMORY_INIT.
       */
      g_lifecycle_count = 0u;
      g_probe_count = 0u;
      g_early_retired = false;
      g_stage0_early_held = g_stage0_early_claim_simulated;
      g_emergency_console_alive = g_stage0_early_claim_simulated;
      g_clk_active_count = g_stage0_early_claim_simulated ? 1 : 0;
      g_lifecycle_console_uart.v = 0u;
      TEST_CHECK(os_platform_boot_late(mut_dtb, tx_only_len, &bd).code == OS_OK);
      TEST_CHECK(g_lifecycle_count == 7u);
      TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
      TEST_CHECK(g_lifecycle_events[1] == LC_PROBE_BUS_30);
      TEST_CHECK(g_lifecycle_events[2] == LC_PROBE_UART_30);
      TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
      TEST_CHECK(g_clk_active_count == 0);

      /* Hot re-boot with different /memory-windows (3 vs 1) MUST still run LC_MEMORY_SYNC once */
      g_lifecycle_count = 0u;
      g_probe_count = 0u;
      g_early_retired = false;
      g_stage0_early_held = g_stage0_early_claim_simulated;
      g_emergency_console_alive = g_stage0_early_claim_simulated;
      g_clk_active_count = g_stage0_early_claim_simulated ? 1 : 0;
      g_lifecycle_console_uart.v = 0u;
      TEST_CHECK(os_platform_boot_late(ext_mem_dtb, ext_mem_len, &bd).code == OS_OK);
      TEST_CHECK(g_synced_window_count == 3u);
      TEST_CHECK(g_lifecycle_count == 8u);
      TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
      TEST_CHECK(g_lifecycle_events[1] == LC_MEMORY_SYNC);
      TEST_CHECK(g_lifecycle_events[2] == LC_PROBE_BUS_30);
      TEST_CHECK(os_uart_close(g_lifecycle_console_uart, OS_DEADLINE_MS(100)).code == OS_OK);
      TEST_CHECK(g_clk_active_count == 0);
    }

    /* (viii) Stage 1 headless derived board DTB (chosen/console absent):
     *        os_platform_chosen_console() == NULL, console_handoff returns OS_OK
     *        without opening any UART, and Step 4 early_retire cleanly releases
     *        Stage-0 early console pins & clocks (v2-requirements.md §6.4 Step 4).
     */
    {
      uint8_t headless_dtb[16384];
      uint32_t headless_len;

      memset(&opts, 0, sizeof(opts));
      opts.tx_only_uart = true;
      opts.omit_chosen_console = true;
      headless_len = build_test_dtb(&opts, headless_dtb, sizeof(headless_dtb));
      TEST_CHECK(headless_len > 40u);

      os_platform_reset();
      reset_counters();
      TEST_CHECK(os_platform_boot_late(headless_dtb, headless_len, &bd).code == OS_OK);
      TEST_CHECK(os_platform_chosen_console() == NULL);
      TEST_CHECK(g_lifecycle_count == 7u);
      TEST_CHECK(g_lifecycle_events[0] == LC_MEMORY_INIT);
      TEST_CHECK(g_lifecycle_events[4] == LC_CONSOLE_HANDOFF);
      TEST_CHECK(g_lifecycle_events[5] == LC_EARLY_RETIRE);
      TEST_CHECK(g_lifecycle_events[6] == LC_BOARD_LATE_HOOK);
      TEST_CHECK(g_early_retired);
      TEST_CHECK(!g_stage0_early_held);
      TEST_CHECK(!g_emergency_console_alive);
      TEST_CHECK(g_early_retire_clk_snapshot == 0);
      TEST_CHECK(g_clk_active_count == 0);
      TEST_CHECK(g_dma_active_count == 0);
    }

    g_stage0_early_claim_simulated = false;
    g_trace_lifecycle = false;
    os_platform_set_memory_init_hook(NULL);
    os_platform_set_memory_sync_hook(NULL);
    os_platform_set_console_ops(NULL);
    os_platform_set_early_retire_hook(NULL);
    os_platform_set_board_late_hook(NULL);
    os_platform_set_console_boot_clock_hold(false);
  }

  /* 4. OS_FAMILY_BLOCK ("block") roundtrip, vfs_path validation & dynamic DMA CRefStorage */
  {
    uint32_t blk_len;
    os_platform_boot_desc blk_bd;
    const os_device_desc *bdev;
    const os_block_family_config_t *bfc;
    os_block blk_h = { 0u };
    os_block_info binfo;
    const char *const bad_vfs_paths[] =
    {
      "sd0",
      "/dev/typed",
      "/dev/typed/sd0",
      "/dev/sd0/",
      "/dev/../sd0",
      "/dev//sd0"
    };
    size_t vi;

    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    TEST_CHECK(blk_len > 40u);

    blk_bd = make_boot_desc(mut_dtb, blk_len);

    /* 4a. Happy-path OS_FAMILY_BLOCK decode, probe, VFS node, session-parked Clock/IRQ & alias/open */
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_OK);
    TEST_CHECK(os_platform_device_count() == 4u);
    TEST_CHECK(g_probe_count == 4u);
    /* Stage 30 (spi0=1, uart0=3, sd0=4) probed strictly before Stage 40 child (flash0=2) */
    TEST_CHECK(g_probe_order[3] == 2u);
    /* Session-parked Clock & IRQ gated off after probe; spi0 + sd0 pins remain applied */
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(g_irq_active_count == 0);
    TEST_CHECK(g_dma_active_count == 0);
    TEST_CHECK(g_pin_active_count == 2);

    bdev = os_platform_find_by_name("sd0");
    TEST_CHECK(bdev != NULL && bdev->family == OS_FAMILY_BLOCK);
    TEST_CHECK(bdev->state == OS_DEVICE_STATE_READY);
    TEST_CHECK(g_captured_block_cfg.reg_base == (uintptr_t)0x48022400u);
    TEST_CHECK(g_captured_block_cfg.bus_width == 4u);

    bfc = (const os_block_family_config_t *)(uintptr_t)bdev->family_config;
    TEST_CHECK(bfc != NULL);
    TEST_CHECK(bfc->vfs_path != NULL && strcmp(bfc->vfs_path, "/dev/sd0") == 0);
    TEST_CHECK(bfc->bounce_buf != NULL);
    TEST_CHECK((((uintptr_t)bfc->bounce_buf) & 63u) == 0u);
    TEST_CHECK((uintptr_t)bfc->bounce_buf >= (uintptr_t)g_test_d2_sram_arena &&
               (uintptr_t)bfc->bounce_buf + 4096u <=
               (uintptr_t)g_test_d2_sram_arena + sizeof(g_test_d2_sram_arena));
    TEST_CHECK(bfc->bounce_bytes == 4096u);
    TEST_CHECK(bfc->max_hz == 50000000u);
    TEST_CHECK(bfc->dma.tx_mode == OS_TRANSPORT_DMA);
    TEST_CHECK(bfc->dma.tx_master_id == 3u);
    TEST_CHECK(bfc->dma.tx_align_bytes == 4u);
    TEST_CHECK(bfc->dma.tx_max_step_bytes == 0x01FFFE00u);

    TEST_CHECK(os_platform_resolve_alias("sdcard", false, OS_FAMILY_BLOCK, &resolved).code == OS_OK);
    TEST_CHECK(resolved == bdev);
    TEST_CHECK(os_platform_resolve_path("/dev/typed/sdcard", OS_FAMILY_BLOCK, &resolved).code == OS_OK);
    TEST_CHECK(resolved == bdev);

    TEST_CHECK(os_block_open_path("/dev/typed/sdcard", &blk_h).code == OS_OK);
    /* Opening block session activates sd0 Clock (+1) and IRQ (+1) */
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(g_irq_active_count == 1);
    memset(&binfo, 0, sizeof(binfo));
    TEST_CHECK(os_block_get_info(blk_h, &binfo).code == OS_OK);
    TEST_CHECK(binfo.sector_count == 65536u && binfo.sector_bytes == 512u);
    TEST_CHECK(os_block_close(blk_h, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(g_irq_active_count == 0);

    /* Empty vfs_path ("") + zero bounce_buf (empty prop) also boots & registers cleanly */
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_vfs_path = "";
    opts.sd0_zero_bounce = true;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_OK);
    bdev = os_platform_find_by_name("sd0");
    bfc = (const os_block_family_config_t *)(uintptr_t)bdev->family_config;
    TEST_CHECK(bfc->vfs_path != NULL && bfc->vfs_path[0] == '\0');
    TEST_CHECK(bfc->bounce_buf == NULL && bfc->bounce_bytes == 0u);

    /* 4b. Dynamic DMA heap exhaustion for explicit-domain CRefStorage */
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_bounce_slice_bytes = 8192u; /* Exceeds remaining 8192B D2_SRAM1 DMA heap */
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_NO_MEMORY);

    /* 4c. Malformed block DTB vectors: invalid vfs_path, unaligned bounce_bytes, zero max_hz,
     *     and mismatched sdcard alias family!
     */
    g_test_aliases[3].optional = false; /* Require "sdcard" -> sd0 */
    for (vi = 0u; vi < sizeof(bad_vfs_paths) / sizeof(bad_vfs_paths[0]); vi++)
      {
        memset(&opts, 0, sizeof(opts));
        opts.include_sd0 = true;
        opts.sd0_vfs_path = bad_vfs_paths[vi];
        blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
        reset_counters();
        TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_DEPENDENCY_FAILED);
        TEST_CHECK(os_platform_find_by_name("sd0") != NULL);
        TEST_CHECK(os_platform_find_by_name("sd0")->state == OS_DEVICE_STATE_FAILED);
        /* Failed sd0 probe must roll back Clock, Pin, and IRQ cleanly */
        TEST_CHECK(g_clk_active_count == 0);
        TEST_CHECK(g_irq_active_count == 0);
        TEST_CHECK(g_pin_active_count == 1); /* Only spi0 pin remains active */
      }

    /* bounce_bytes not multiple of 512u -> rejected */
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_bounce_slice_bytes = 1024u;
    opts.sd0_bounce_cfg_bytes = 500u;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_DEPENDENCY_FAILED);
    TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);

    /* max_hz == 0 -> rejected */
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_max_hz = UINT32_MAX; /* sentinel for 0u */
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_DEPENDENCY_FAILED);
    TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0);

    g_test_aliases[3].optional = true;

    /* Mismatched sdcard alias pointing to spi0 ("spi" != "block") -> OS_TYPE_MISMATCH */
    memset(&opts, 0, sizeof(opts));
    opts.mismatch_sdcard_family = true;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    reset_counters();
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_TYPE_MISMATCH);

    /* 4d. [EXP-14] Back-to-back os_platform_boot() WITHOUT manual reset_counters():
     *   - Boot #1 claims non-parked Clock/Pin/IRQ/DMA(stream 1) on flash0 (MTD) +
     *     pins on spi0 & sd0 (/dev/sd0);
     *   - Boot #2 (/dev/mmc0, flash0 0 resources) tears down Boot #1 in reverse
     *     probe order before re-decoding, leaving zero leaked Clock/Pin/IRQ/DMA;
     *   - Boot #3 re-claims flash0 DMA stream 1 cleanly (proving g_dma_reserved_mask
     *     bit 1 was released during Boot #2 teardown)!
     */
    reset_counters();
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_vfs_path = "/dev/sd0";
    opts.flash0_full_resources = true;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 1);
    TEST_CHECK(g_irq_active_count == 1);
    TEST_CHECK(g_dma_active_count == 1 && (g_dma_reserved_mask & (1u << 1)) != 0u);
    TEST_CHECK(g_pin_active_count == 3); /* spi0 + sd0 + flash0 */

    /* Boot #2 directly without reset_counters()! */
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_vfs_path = "/dev/mmc0";
    opts.flash0_full_resources = false;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 0);
    TEST_CHECK(g_irq_active_count == 0);
    TEST_CHECK(g_dma_active_count == 0 && g_dma_reserved_mask == 0u);
    TEST_CHECK(g_pin_active_count == 2); /* Only spi0 + sd0 from Boot #2! */
    /* Verify os_uart_family_reset() ran during Boot #2 teardown: walking
     * g_uart_ports_head for a non-matching slot must return OS_NOT_FOUND
     * immediately instead of hanging in a self-loop on g_uart_devs[0]!
     */
    TEST_CHECK(os_uart_close((os_uart){ 0x00010005u },
                             OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

    /* Boot #3 re-claims flash0 DMA stream 1 without reset_counters()! */
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_vfs_path = "/dev/sd0";
    opts.flash0_full_resources = true;
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_OK);
    TEST_CHECK(g_clk_active_count == 1 && g_irq_active_count == 1);
    TEST_CHECK(g_dma_active_count == 1 && g_pin_active_count == 3);
    g_irq_disable_calls = 0;
    g_irq_detach_calls = 0;
    g_irq_detach_saw_active = 0;
    os_platform_reset();
    TEST_CHECK(g_clk_active_count == 0 && g_irq_active_count == 0 &&
               g_dma_active_count == 0 && g_pin_active_count == 0 &&
               g_irq_disable_calls >= 1 && g_irq_detach_calls >= 1 &&
               g_irq_detach_saw_active == 0);

    /* [F2] Parked-device reset MUST disable IRQ before detaching even if
     * family shutdown() failed and left the parked device's IRQ enabled.
     */
    reset_counters();
    memset(&opts, 0, sizeof(opts));
    opts.include_sd0 = true;
    opts.sd0_vfs_path = "/dev/sd0";
    blk_len = build_test_dtb(&opts, mut_dtb, sizeof(mut_dtb));
    TEST_CHECK(os_platform_boot(mut_dtb, blk_len, &blk_bd).code == OS_OK);
    bdev = os_platform_find_by_name("sd0");
    TEST_CHECK(bdev != NULL);
    TEST_CHECK(g_irq_active_count == 0);
    /* Simulate parked sd0 IRQ left active after failed shutdown() */
    TEST_CHECK(os_device_irq_enable(bdev).code == OS_OK);
    TEST_CHECK(g_irq_active_count == 1);
    g_irq_disable_calls = 0;
    g_irq_detach_calls = 0;
    g_irq_detach_saw_active = 0;
    os_platform_reset();
    TEST_CHECK(g_irq_active_count == 0 &&
               g_irq_disable_calls >= 1 &&
               g_irq_detach_calls >= 1 &&
               g_irq_detach_saw_active == 0);
  }

  TEST_CHECK(test_dtb_bytes_and_families_capacity() == 0);
  TEST_CHECK(test_drv_priv_pool_and_dynamic_caps() == 0);
  TEST_CHECK(test_scalar_cell_array_decoding() == 0);
  TEST_CHECK(test_scalar_cell_array_extended() == 0);
  TEST_CHECK(test_w6_boot_1_running_gate_toctou() == 0);
  TEST_CHECK(test_w6_boot_2_metadata_concurrency_and_resolve_order() == 0);
  TEST_CHECK(test_w6_boot_3_dma_reserve_toctou_and_tls_ecanceled() == 0);
  TEST_CHECK(test_w6_boot_4_wrap_single_crc_strict_schema_and_companion_count() == 0);
  TEST_CHECK(test_unified_dynamic_dtb_bundle_contracts() == 0);
  TEST_CHECK(test_dma_bindings_oom_fallback(valid_dtb, valid_len) == 0);

  os_platform_reset();
  os_uart_family_reset();
  os_block_family_reset();
  os_dma_reset();
  printf("typed_dtb_robustness: PASS\n");
  return 0;
}
