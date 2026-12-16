#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/core/shared_bus.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/spi_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>

static os_spi_bus *test_spi_reg(const os_device_desc *dev, os_spi_backend *hw)
{
  if (os_spi_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }
  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}
#include <nuttx/typed/provider.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/types.h>
#include <w25qxx/w25qxx.h>

#include <errno.h>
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

#define FDT_MAGIC      UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

#define MOCK_FLASH_BYTES (16u * 1024u)
#define CS_FLASH         0x0404u
#define CS_SENSOR        0x0403u

struct mock_clk_cfg
{
  uint32_t id;
};

static uint32_t g_bus_clk_enables;
static uint32_t g_bus_clk_disables;
static uint32_t g_probe_trace[8];
static uint32_t g_probe_trace_len;

static os_result mock_clk_enable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_bus_clk_enables++;
  return OS_RESULT_OK;
}

static os_result mock_clk_disable(const struct mock_clk_cfg *cfg)
{
  (void)cfg;
  g_bus_clk_disables++;
  return OS_RESULT_OK;
}

static os_result mock_clk_rate(const struct mock_clk_cfg *cfg, uint64_t *out)
{
  (void)cfg;
  *out = UINT64_C(137500000);
  return OS_RESULT_OK;
}

OS_CLOCK_PROVIDER(g_mock_clk_prov,
                  struct mock_clk_cfg,
                  mock_clk_enable,
                  mock_clk_disable,
                  mock_clk_rate);

typedef struct mock_spi_hw
{
  os_spi_backend base;
  os_spi_bus *bus;
  spinlock_t lock;
  os_spi_slave_config applied_slave;
  uint32_t configure_calls;
  uint32_t shutdown_calls;
  uint32_t stop_calls;
  uint32_t active_cs;
  uint32_t cs_assert_count;
  uint32_t cs_deassert_count;
  uint32_t poll_calls;
  uint32_t irq_calls;
  bool hold_next_transfer;
  bool stall_poll_transfer;
  HANDLE poll_enter_event;

  /* Simulated W25Q64 NOR flash state attached to CS_FLASH */
  uint8_t flash_mem[MOCK_FLASH_BYTES];
  bool flash_wel;
  uint8_t flash_busy_polls;
  uint8_t flash_phase;
  uint8_t flash_cmd;
  uint32_t flash_addr;
  uint8_t flash_addr_bytes;
} mock_spi_hw;

static mock_spi_hw g_mock_spi;

static void mock_flash_reset(mock_spi_hw *hw)
{
  memset(hw->flash_mem, 0xFF, sizeof(hw->flash_mem));
  hw->flash_wel = false;
  hw->flash_busy_polls = 0u;
  hw->flash_phase = 0u;
  hw->flash_cmd = 0u;
  hw->flash_addr = 0u;
  hw->flash_addr_bytes = 0u;
}

static uint8_t mock_flash_shift_byte(mock_spi_hw *hw, uint8_t mosi)
{
  if (hw->flash_phase == 0u)
    {
      hw->flash_cmd = mosi;
      hw->flash_addr = 0u;
      hw->flash_addr_bytes = 0u;
      if (mosi == 0x06u)
        {
          hw->flash_wel = true;
          hw->flash_phase = 99u;
        }
      else
        {
          hw->flash_phase = 1u;
        }
      return 0xFFu;
    }

  if (hw->flash_cmd == 0x9Fu)
    {
      uint8_t idx = hw->flash_phase - 1u;
      static const uint8_t k_jedec[3] = { 0xEFu, 0x40u, 0x17u }; /* W25Q64 8MB */
      hw->flash_phase++;
      return idx < 3u ? k_jedec[idx] : 0xFFu;
    }

  if (hw->flash_cmd == 0x05u)
    {
      if (hw->flash_busy_polls > 0u)
        {
          hw->flash_busy_polls--;
          return 0x01u; /* WIP=1 */
        }
      return hw->flash_wel ? 0x02u : 0x00u;
    }

  if (hw->flash_cmd == 0x03u || hw->flash_cmd == 0x02u || hw->flash_cmd == 0x20u)
    {
      if (hw->flash_addr_bytes < 3u)
        {
          hw->flash_addr = (hw->flash_addr << 8) | mosi;
          hw->flash_addr_bytes++;
          if (hw->flash_addr_bytes == 3u && hw->flash_cmd == 0x20u)
            {
              if (hw->flash_wel &&
                  (hw->flash_addr & 0xFFFu) == 0u &&
                  (hw->flash_addr + 4096u) <= MOCK_FLASH_BYTES)
                {
                  memset(&hw->flash_mem[hw->flash_addr], 0xFF, 4096u);
                  hw->flash_busy_polls = 2u;
                }
              hw->flash_wel = false;
            }
          return 0xFFu;
        }

      if (hw->flash_cmd == 0x03u)
        {
          uint8_t out = hw->flash_addr < MOCK_FLASH_BYTES ?
                        hw->flash_mem[hw->flash_addr] : 0xFFu;
          hw->flash_addr++;
          return out;
        }

      if (hw->flash_cmd == 0x02u)
        {
          if (hw->flash_wel && hw->flash_addr < MOCK_FLASH_BYTES)
            {
              hw->flash_mem[hw->flash_addr] &= mosi;
            }
          hw->flash_addr = (hw->flash_addr & ~0xFFu) |
                           ((hw->flash_addr + 1u) & 0xFFu);
          return 0xFFu;
        }
    }

  return 0xFFu;
}

static os_result mock_spi_configure(os_spi_backend *b,
                                    const os_spi_slave_config *slave,
                                    uint32_t *out_actual_hz)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->applied_slave = *slave;
  hw->configure_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
  if (out_actual_hz != NULL)
    {
      *out_actual_hz = slave->max_hz;
    }
  return OS_RESULT_OK;
}

static os_result mock_spi_set_cs(os_spi_backend *b, uint32_t cs_id, bool active)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);

  if (active)
    {
      hw->active_cs = cs_id;
      hw->cs_assert_count++;
      if (cs_id == CS_FLASH)
        {
          hw->flash_phase = 0u;
        }
    }
  else
    {
      if (cs_id == CS_FLASH && hw->flash_cmd == 0x02u && hw->flash_wel)
        {
          hw->flash_wel = false;
          hw->flash_busy_polls = 1u;
        }
      hw->active_cs = OS_SPI_CS_NONE;
      hw->cs_deassert_count++;
    }

  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_spi_xfer_poll(os_spi_backend *b,
                                    const uint8_t *tx_buf,
                                    uint8_t *rx_buf,
                                    uint32_t len,
                                    os_deadline deadline,
                                    const volatile bool *abort_flag)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags;
  uint32_t cs;
  uint32_t i;

  if (hw->poll_enter_event != NULL)
    {
      SetEvent(hw->poll_enter_event);
    }

  while (hw->stall_poll_transfer)
    {
      if (abort_flag != NULL && *abort_flag)
        {
          return (os_result){ OS_CANCELLED, OS_DOMAIN_SPI, 0u, 0u };
        }
      if (deadline.monotonic_ns == 0u ||
          (deadline.monotonic_ns != UINT64_MAX &&
           os_typed_now_ns() >= deadline.monotonic_ns))
        {
          return (os_result){ OS_TIMEOUT, OS_DOMAIN_SPI, 0u, 0u };
        }
      Sleep(1);
    }

  flags = spin_lock_irqsave(&hw->lock);
  hw->poll_calls++;
  cs = hw->active_cs;
  for (i = 0u; i < len; i++)
    {
      uint8_t mosi = tx_buf != NULL ? tx_buf[i] : 0xFFu;
      uint8_t miso = 0xA5u;

      if (cs == CS_FLASH)
        {
          miso = mock_flash_shift_byte(hw, mosi);
        }
      else if (cs == CS_SENSOR)
        {
          miso = (uint8_t)(mosi ^ 0x5Au);
        }
      else if (cs >= 0x1000u && cs < 0x1020u)
        {
          miso = (uint8_t)(mosi ^ (uint8_t)(cs & 0xFFu));
        }

      if (rx_buf != NULL)
        {
          rx_buf[i] = miso;
        }
    }
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_spi_xfer_irq(os_spi_backend *b,
                                   const uint8_t *tx_buf,
                                   uint8_t *rx_buf,
                                   uint32_t len)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  bool hold = hw->hold_next_transfer;
  uint32_t cs = hw->active_cs;
  uint32_t i;

  hw->irq_calls++;
  if (hold)
    {
      hw->hold_next_transfer = false;
      spin_unlock_irqrestore(&hw->lock, flags);
      return OS_RESULT_OK;
    }

  for (i = 0u; i < len; i++)
    {
      uint8_t mosi = tx_buf != NULL ? tx_buf[i] : 0xFFu;
      uint8_t miso = 0xA5u;

      if (cs == CS_FLASH)
        {
          miso = mock_flash_shift_byte(hw, mosi);
        }
      else if (cs == CS_SENSOR)
        {
          miso = (uint8_t)(mosi ^ 0x5Au);
        }
      else if (cs >= 0x1000u && cs < 0x1020u)
        {
          miso = (uint8_t)(mosi ^ (uint8_t)(cs & 0xFFu));
        }

      if (rx_buf != NULL)
        {
          rx_buf[i] = miso;
        }
    }

  spin_unlock_irqrestore(&hw->lock, flags);
  os_spi_backend_transfer_done(hw->bus, OS_RESULT_OK);
  return OS_RESULT_OK;
}

static void mock_spi_abort(os_spi_backend *b)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->stop_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
}

static os_result mock_spi_shutdown(os_spi_backend *b)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->shutdown_calls++;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static const os_spi_backend_ops g_mock_spi_ops =
{
  .configure = mock_spi_configure,
  .set_cs    = mock_spi_set_cs,
  .xfer_poll = mock_spi_xfer_poll,
  .xfer_irq  = mock_spi_xfer_irq,
  .xfer_dma  = NULL,
  .abort     = mock_spi_abort,
  .shutdown  = mock_spi_shutdown
};

struct mock_spi_drv_cfg
{
  uint32_t id;
};

static os_result mock_spi_probe(const os_device_desc *dev,
                                const struct mock_spi_drv_cfg *cfg)
{
  (void)cfg;
  if (g_probe_trace_len < 8u)
    {
      g_probe_trace[g_probe_trace_len++] = 1u;
    }
  g_mock_spi.base.ops = &g_mock_spi_ops;
  g_mock_spi.bus = test_spi_reg(dev, &g_mock_spi.base);
  return g_mock_spi.bus != NULL ?
         OS_RESULT_OK :
         ((os_result){ OS_CONFIG_CONFLICT, OS_DOMAIN_SPI, 0u, 0u });
}

OS_DRIVER(g_mock_spi_driver, struct mock_spi_drv_cfg, mock_spi_probe);

typedef struct waiter_ctx
{
  os_spi spi;
  os_deadline deadline;
  uint8_t tx[4];
  uint8_t rx[4];
  os_result res;
} waiter_ctx;

static DWORD WINAPI spi_transfer_thread(LPVOID arg)
{
  waiter_ctx *ctx = (waiter_ctx *)arg;
  ctx->res = os_spi_transfer(ctx->spi, ctx->tx, ctx->rx, 4u, ctx->deadline);
  return 0;
}

static int test_spi_multi_slave_arbitration_and_abort(void)
{
  os_spi_dev spi_storage;
  os_spi_family_config_t fam_cfg =
  {
    .max_hz = 20000000u,
    .max_sessions = 4u,
    .dma =
    {
      .tx_mode = OS_TRANSPORT_IRQ,
      .tx_master_id = 0u,
      .tx_align_bytes = 1u,
      .tx_max_step_bytes = 65535u,
      .rx_mode = OS_TRANSPORT_IRQ,
      .rx_master_id = 0u,
      .rx_align_bytes = 1u,
      .rx_max_step_bytes = 65535u
    }
  };
  struct mock_clk_cfg clk_cfg = { 1u };
  os_resource bus_res =
  {
    .kind        = OS_RESOURCE_CLOCK,
    .provider    = &g_mock_clk_prov.base,
    .config      = (const uint8_t *)&clk_cfg,
    .config_size = sizeof(clk_cfg)
  };
  os_device_desc bus_dev;
  os_spi_slave_config slv_a = { CS_SENSOR, 10000000u, OS_SPI_MODE_0, 8u, false };
  os_spi_slave_config slv_b = { 0x0402u, 5000000u, OS_SPI_MODE_3, 8u, false };
  os_spi h_a = { 0u };
  os_spi h_b = { 0u };
  os_spi h_dup = { 0u };
  waiter_ctx w1;
  waiter_ctx w2;
  HANDLE th1;
  HANDLE th2;
  uint8_t tx2[4] = { 0x10u, 0x20u, 0x30u, 0x40u };
  uint8_t rx2[4] = { 0u };

  os_spi_family_reset();
  g_bus_clk_enables = 0u;
  g_bus_clk_disables = 0u;
  memset(&g_mock_spi, 0, sizeof(g_mock_spi));
  g_mock_spi.active_cs = OS_SPI_CS_NONE;
  mock_flash_reset(&g_mock_spi);
  memset(&spi_storage, 0, sizeof(spi_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));

  bus_dev.name = "spi4";
  bus_dev.family = OS_FAMILY_SPI;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_spi_driver;
  bus_dev.family_config = (uint8_t *)&fam_cfg;
  bus_dev.runtime = (uint8_t *)&spi_storage;
  bus_dev.resources = &bus_res;
  bus_dev.resource_count = 1u;
  bus_dev.state = OS_DEVICE_STATE_READY;

  TEST_CHECK(mock_spi_probe(&bus_dev, NULL).code == OS_OK);

  /* 1. Concurrent multi-slave open + duplicate CS rejection */
  TEST_CHECK(os_spi_open_device(&bus_dev, &slv_a, &h_a).code == OS_OK);
  TEST_CHECK(g_bus_clk_enables == 1u);
  TEST_CHECK(os_spi_open_device(&bus_dev, &slv_b, &h_b).code == OS_OK);
  TEST_CHECK(g_bus_clk_enables == 1u);
  TEST_CHECK(os_spi_open_device(&bus_dev, &slv_a, &h_dup).code == OS_BUSY);

  /* 2. Per-transaction arbitration: Slave A holds bus; Slave B times out on
   * short deadline, then succeeds after Slave A completes and reconfigures
   * Mode3 / 5 MHz automatically.
   */
  memset(&w1, 0, sizeof(w1));
  w1.spi = h_a;
  w1.deadline = OS_DEADLINE_MS(1000);
  w1.tx[0] = 0x01u;
  w1.tx[1] = 0x02u;
  w1.tx[2] = 0x03u;
  w1.tx[3] = 0x04u;

  g_mock_spi.hold_next_transfer = true;
  th1 = CreateThread(NULL, 0, spi_transfer_thread, &w1, 0, NULL);
  TEST_CHECK(th1 != NULL);
  Sleep(25);

  TEST_CHECK(os_spi_transfer(h_b, tx2, rx2, 4u, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);
  TEST_CHECK(g_mock_spi.active_cs == CS_SENSOR);

  memset(&w2, 0, sizeof(w2));
  w2.spi = h_b;
  w2.deadline = OS_DEADLINE_MS(1000);
  memcpy(w2.tx, tx2, 4u);
  th2 = CreateThread(NULL, 0, spi_transfer_thread, &w2, 0, NULL);
  TEST_CHECK(th2 != NULL);
  Sleep(15);

  os_spi_backend_transfer_done(g_mock_spi.bus, OS_RESULT_OK);
  WaitForSingleObject(th1, 2000);
  WaitForSingleObject(th2, 2000);
  CloseHandle(th1);
  CloseHandle(th2);

  TEST_CHECK(w1.res.code == OS_OK);
  TEST_CHECK(w2.res.code == OS_OK);
  TEST_CHECK(g_mock_spi.applied_slave.mode == OS_SPI_MODE_3);
  TEST_CHECK(g_mock_spi.applied_slave.max_hz == 5000000u);
  TEST_CHECK(g_mock_spi.active_cs == OS_SPI_CS_NONE);

  /* 3. Abort wakes in-flight transfer with OS_CANCELLED & keeps session usable */
  g_mock_spi.hold_next_transfer = true;
  memset(&w1, 0, sizeof(w1));
  w1.spi = h_a;
  w1.deadline = OS_DEADLINE_MS(2000);
  w1.tx[0] = 0x11u;
  w1.tx[1] = 0x22u;
  w1.tx[2] = 0x33u;
  w1.tx[3] = 0x44u;

  th1 = CreateThread(NULL, 0, spi_transfer_thread, &w1, 0, NULL);
  TEST_CHECK(th1 != NULL);
  Sleep(25);
  TEST_CHECK(os_spi_abort(h_a).code == OS_OK);
  WaitForSingleObject(th1, 2000);
  CloseHandle(th1);
  TEST_CHECK(w1.res.code == OS_CANCELLED);
  TEST_CHECK(g_mock_spi.stop_calls >= 1u);
  TEST_CHECK(g_mock_spi.active_cs == OS_SPI_CS_NONE);

  TEST_CHECK(os_spi_transfer(h_a, tx2, rx2, 4u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(rx2[0] == (uint8_t)(0x10u ^ 0x5Au));
  TEST_CHECK(rx2[3] == (uint8_t)(0x40u ^ 0x5Au));

  /* 3b. Abort wakes a CONTENDED bus waiter (Slave B blocked on bus arbitration
   * while Slave A actively holds the bus) without disturbing Slave A!
   */
  g_mock_spi.hold_next_transfer = true;
  memset(&w1, 0, sizeof(w1));
  w1.spi = h_a;
  w1.deadline = OS_DEADLINE_MS(3000);
  w1.tx[0] = 0x51u;
  w1.tx[1] = 0x52u;
  w1.tx[2] = 0x53u;
  w1.tx[3] = 0x54u;

  memset(&w2, 0, sizeof(w2));
  w2.spi = h_b;
  w2.deadline = OS_DEADLINE_MS(3000);
  w2.tx[0] = 0x61u;
  w2.tx[1] = 0x62u;
  w2.tx[2] = 0x63u;
  w2.tx[3] = 0x64u;

  th1 = CreateThread(NULL, 0, spi_transfer_thread, &w1, 0, NULL);
  TEST_CHECK(th1 != NULL);
  Sleep(20); /* Slave A now holds bus */
  th2 = CreateThread(NULL, 0, spi_transfer_thread, &w2, 0, NULL);
  TEST_CHECK(th2 != NULL);
  Sleep(20); /* Slave B is queued waiting for bus */

  TEST_CHECK(os_spi_abort(h_b).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th2, 250) == WAIT_OBJECT_0);
  CloseHandle(th2);
  TEST_CHECK(w2.res.code == OS_CANCELLED);

  /* Now complete Slave A's undisturbed in-flight transfer */
  os_spi_backend_transfer_done(g_mock_spi.bus, OS_RESULT_OK);
  TEST_CHECK(WaitForSingleObject(th1, 2000) == WAIT_OBJECT_0);
  CloseHandle(th1);
  TEST_CHECK(w1.res.code == OS_OK);

  /* 4. Closing Slave A invalidates generation (OS_NOT_FOUND per DEC-4); bus stays active until Slave B closes */
  TEST_CHECK(os_spi_close(h_a, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_transfer(h_a, tx2, rx2, 4u, OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
  TEST_CHECK(os_spi_abort(h_a).code == OS_NOT_FOUND);
  TEST_CHECK(os_spi_close(h_a, OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
  TEST_CHECK(g_bus_clk_disables == 0u);
  TEST_CHECK(g_mock_spi.shutdown_calls == 0u);

  TEST_CHECK(os_spi_close(h_b, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_spi.shutdown_calls == 1u);
  TEST_CHECK(g_bus_clk_disables == 1u);
  os_spi_family_reset();
  return 0;
}

/* Minimal 2-stage DTB builder for full os_platform_boot Board A vs Board B test */
typedef struct fdt_buf
{
  uint8_t sblk[4096];
  size_t slen;
  uint8_t str[1024];
  size_t str_len;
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
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_clk_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_spi_hw_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_spi_drv_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_spi_dma_fields[] =
{
  { "tx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_mode), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "tx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, tx_master_id), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "tx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, tx_align_bytes), sizeof(uint16_t), NULL, 0u, 0u, 0u, 0u },
  { "tx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, tx_max_step_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_mode", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_mode), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_master_id", OS_DTB_FIELD_U8, offsetof(os_family_dma_caps, rx_master_id), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_align_bytes", OS_DTB_FIELD_U16, offsetof(os_family_dma_caps, rx_align_bytes), sizeof(uint16_t), NULL, 0u, 0u, 0u, 0u },
  { "rx_max_step_bytes", OS_DTB_FIELD_U32, offsetof(os_family_dma_caps, rx_max_step_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_spi_fam_fields[] =
{
  { "max_hz", OS_DTB_FIELD_U32, offsetof(os_spi_family_config_t, max_hz), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "max_sessions", OS_DTB_FIELD_U32, offsetof(os_spi_family_config_t, max_sessions), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "dma", OS_DTB_FIELD_STRUCT, offsetof(os_spi_family_config_t, dma), sizeof(os_family_dma_caps), g_spi_dma_fields, 8u, sizeof(os_family_dma_caps), 0u, 0u }
};

static const os_dtb_field_desc g_mtd_fam_fields[] =
{
  { "flags", OS_DTB_FIELD_U32, offsetof(os_mtd_family_config_t, flags), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_w25qxx_hw_fields[] =
{
  { "cs_id", OS_DTB_FIELD_U32, offsetof(struct w25qxx_driver_config, cs_id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "max_hz", OS_DTB_FIELD_U32, offsetof(struct w25qxx_driver_config, max_hz), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  { "spi_mode", OS_DTB_FIELD_U8, offsetof(struct w25qxx_driver_config, spi_mode), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  { "cs_active_low", OS_DTB_FIELD_BOOL, offsetof(struct w25qxx_driver_config, cs_active_low), sizeof(bool), NULL, 0u, 0u, 0u, 0u },
  { "capacity_bytes", OS_DTB_FIELD_U32, offsetof(struct w25qxx_driver_config, capacity_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u }
};

static const uint8_t k_spi_test_fp[OS_DTB_FINGERPRINT_BYTES] =
{
  0x51u, 0x52u, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u,
  0x59u, 0x5Au, 0x5Bu, 0x5Cu, 0x5Du, 0x5Eu, 0x5Fu, 0x60u,
  0x61u, 0x62u, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u,
  0x69u, 0x6Au, 0x6Bu, 0x6Cu, 0x6Du, 0x6Eu, 0x6Fu, 0x70u
};

static uint32_t build_board_dtb(bool with_spi_flash, uint8_t *out, size_t cap)
{
  fdt_buf fb;
  uint32_t crc_sblk_off;
  memset(&fb, 0, sizeof(fb));

  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = (uint32_t)(fb.slen + 12u);
  fb_prop_u32(&fb, "crc32", 0u);
  fb_prop_bytes(&fb, "firmware-fingerprint", k_spi_test_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str(&fb, "board", with_spi_flash ? "board-b" : "board-a");

  fb_begin(&fb, "chosen");
  fb_end(&fb);

  fb_begin(&fb, "aliases");
  if (with_spi_flash)
    {
      fb_prop_str(&fb, "storage", "flash0");
    }
  fb_end(&fb);

  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "g_mock_clk_prov");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "g_mock_clk_prov");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&fb);
  fb_end(&fb);

  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", with_spi_flash ? 2u : 0u);
  if (with_spi_flash)
    {
      /* Deliberately place child flash0 BEFORE parent spi4 in FDT to prove
       * os_platform_boot stages BUS (spi4) BEFORE EXTERNAL (flash0)!
       */
      fb_begin(&fb, "flash0");
      fb_prop_u32(&fb, "phandle", 11u);
      fb_prop_str(&fb, "compatible", "winbond,w25qxx");
      fb_prop_str(&fb, "family", "mtd");
      fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_EXTERNAL);
      fb_prop_u32(&fb, "parent", 10u);
      fb_begin(&fb, "resources");
      fb_prop_u32(&fb, "count", 0u);
      fb_end(&fb);
      fb_begin(&fb, "family-config");
      fb_prop_u32(&fb, "flags", 0u);
      fb_end(&fb);
      fb_begin(&fb, "hw-config");
      fb_prop_u32(&fb, "cs_id", CS_FLASH);
      fb_prop_u32(&fb, "max_hz", 20000000u);
      fb_prop_u32(&fb, "spi_mode", 0u);
      fb_prop_u32(&fb, "cs_active_low", 1u);
      fb_prop_u32(&fb, "capacity_bytes", 0u); /* Auto-detect 8MB from JEDEC 0x17 */
      fb_end(&fb);
      fb_end(&fb);

      fb_begin(&fb, "spi4");
      fb_prop_u32(&fb, "phandle", 10u);
      fb_prop_str(&fb, "compatible", "st,stm32h7-spi");
      fb_prop_str(&fb, "family", "spi");
      fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
      fb_begin(&fb, "resources");
      fb_prop_u32(&fb, "count", 1u);
      fb_begin(&fb, "item-0");
      fb_prop_u32(&fb, "provider", 1u);
      fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
      fb_begin(&fb, "config");
      fb_prop_u32(&fb, "id", 4u);
      fb_end(&fb);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "family-config");
      fb_prop_u32(&fb, "max_hz", 20000000u);
      fb_prop_u32(&fb, "max_sessions", 4u);
      fb_begin(&fb, "dma");
      fb_prop_u32(&fb, "tx_mode", OS_TRANSPORT_IRQ);
      fb_prop_u32(&fb, "tx_master_id", 0u);
      fb_prop_u32(&fb, "tx_align_bytes", 1u);
      fb_prop_u32(&fb, "tx_max_step_bytes", 65535u);
      fb_prop_u32(&fb, "rx_mode", OS_TRANSPORT_IRQ);
      fb_prop_u32(&fb, "rx_master_id", 0u);
      fb_prop_u32(&fb, "rx_align_bytes", 1u);
      fb_prop_u32(&fb, "rx_max_step_bytes", 65535u);
      fb_end(&fb);
      fb_end(&fb);
      fb_begin(&fb, "hw-config");
      fb_prop_u32(&fb, "id", 4u);
      fb_end(&fb);
      fb_end(&fb);
    }
  fb_end(&fb);

  fb_end(&fb);
  fb_w32(&fb, FDT_END);
  return finalize_fdt(&fb, crc_sblk_off, out, cap);
}

static int test_w25qxx_mtd_and_two_board_storage_alias(void)
{
  static const os_mtd_alias k_storage_alias = { "storage", true };
  os_spi_dev spi_devs[1];
  os_mtd_dev mtd_devs[1];
  os_device_desc dev_descs[2];
  os_resource res_pool[8];
  _Alignas(8) uint8_t cfg_arena[2048];
  os_alias_entry aliases[1] =
  {
    { .alias = "storage", .family = OS_FAMILY_MTD, .optional = true, .target = NULL, .compatible = NULL }
  };
  os_family_entry families[2] =
  {
    {
      .name = "spi",
      .family = OS_FAMILY_SPI,
      .family_config_size = sizeof(os_spi_family_config_t),
      .family_config_align = _Alignof(os_spi_family_config_t),
      .family_fields = g_spi_fam_fields,
      .family_field_count = 3u,
      .flags = OS_FAMILY_FLAG_SESSION_PARKED,
      .dev_pool = (uint8_t *)spi_devs,
      .dev_align = _Alignof(os_spi_dev),
      .dev_stride = sizeof(os_spi_dev),
      .dev_capacity = 1u,
      .reset = os_spi_family_reset
    },
    {
      .name = "mtd",
      .family = OS_FAMILY_MTD,
      .family_config_size = sizeof(os_mtd_family_config_t),
      .family_config_align = _Alignof(os_mtd_family_config_t),
      .family_fields = g_mtd_fam_fields,
      .family_field_count = 1u,
      .flags = 0u,
      .dev_pool = (uint8_t *)mtd_devs,
      .dev_align = _Alignof(os_mtd_dev),
      .dev_stride = sizeof(os_mtd_dev),
      .dev_capacity = 1u,
      .reset = os_mtd_family_reset
    }
  };
  static w25qxx_priv_storage w25qxx_priv_pool[1];
  const os_driver_entry drivers[2] =
  {
    {
      .compatible = "st,stm32h7-spi",
      .driver = &g_mock_spi_driver,
      .hw_fields = g_spi_hw_fields,
      .hw_field_count = 1u,
      .family = OS_FAMILY_SPI
    },
    {
      .compatible = "winbond,w25qxx",
      .driver = &w25qxx_driver,
      .hw_fields = g_w25qxx_hw_fields,
      .hw_field_count = 5u,
      .priv_pool = (uint8_t *)w25qxx_priv_pool,
      .priv_pool_cap = 1u,
      .priv_stride = (uint32_t)sizeof(w25qxx_priv_storage),
      .family = OS_FAMILY_MTD
    }
  };
  const os_provider_entry providers[1] =
  {
    { "g_mock_clk_prov", &g_mock_clk_prov.base, g_clk_fields, 1u }
  };
  os_platform_boot_desc boot_desc;
  uint8_t dtb_a[4096];
  uint8_t dtb_b[4096];
  uint32_t dtb_a_len;
  uint32_t dtb_b_len;
  os_mtd mtd = { 0u };
  os_mtd mtd_dup = { 0u };
  os_mtd_info info;
  os_spi sensor_spi = { 0u };
  os_spi_slave_config sensor_cfg =
      { CS_SENSOR, 8000000u, OS_SPI_MODE_0, 8u, false };
  uint8_t pattern[600];
  uint8_t verify[600];
  uint8_t sensor_tx[4] = { 0xAAu, 0x55u, 0x12u, 0x34u };
  uint8_t sensor_rx[4] = { 0u };
  uint32_t i;

  dtb_a_len = build_board_dtb(false, dtb_a, sizeof(dtb_a));
  dtb_b_len = build_board_dtb(true, dtb_b, sizeof(dtb_b));
  TEST_CHECK(dtb_a_len > 40u);
  TEST_CHECK(dtb_b_len > 40u);

  memset(&boot_desc, 0, sizeof(boot_desc));
  memcpy(boot_desc.expected_fingerprint, k_spi_test_fp, OS_DTB_FINGERPRINT_BYTES);
  boot_desc.drivers = drivers;
  boot_desc.driver_count = 2u;
  boot_desc.providers = providers;
  boot_desc.provider_count = 1u;
  boot_desc.families = families;
  boot_desc.family_count = 2u;
  boot_desc.aliases = aliases;
  boot_desc.alias_count = 1u;
  boot_desc.devices = dev_descs;
  boot_desc.device_capacity = 2u;
  boot_desc.resource_pool = res_pool;
  boot_desc.resource_capacity = 8u;
  boot_desc.config_arena = cfg_arena;
  boot_desc.config_arena_bytes = sizeof(cfg_arena);
  boot_desc.system_clock_hz = UINT64_C(550000000);
  boot_desc.default_dtb = dtb_a;
  boot_desc.default_dtb_size = dtb_a_len;

  /* 1. Boot SAME firmware descriptor with Board A DTB (no SPI/W25Qxx):
   *    opening OS_ALIAS_STORAGE MUST return OS_NOT_FOUND!
   */
  os_spi_family_reset();
  os_mtd_family_reset();
  memset(&g_mock_spi, 0, sizeof(g_mock_spi));
  g_mock_spi.active_cs = OS_SPI_CS_NONE;
  mock_flash_reset(&g_mock_spi);
  TEST_CHECK(os_platform_boot(dtb_a, dtb_a_len, &boot_desc).code == OS_OK);
  TEST_CHECK(os_mtd_open(&k_storage_alias, &mtd).code == OS_NOT_FOUND);

  /* 2. Boot SAME firmware descriptor with Board B DTB (spi4 + flash0):
   *    verify parent spi4 probes BEFORE child flash0, JEDEC ID is 0xEF4017,
   *    and flash0 + a second SPI slave session operate concurrently on spi4!
   */
  os_spi_family_reset();
  os_mtd_family_reset();
  g_probe_trace_len = 0u;
  memset(&g_mock_spi, 0, sizeof(g_mock_spi));
  g_mock_spi.active_cs = OS_SPI_CS_NONE;
  mock_flash_reset(&g_mock_spi);

  TEST_CHECK(os_platform_boot(dtb_b, dtb_b_len, &boot_desc).code == OS_OK);
  TEST_CHECK(g_probe_trace_len == 1u && g_probe_trace[0] == 1u);
  TEST_CHECK(os_platform_find_by_name("spi4") != NULL);
  TEST_CHECK(os_platform_find_by_name("flash0") != NULL);
  TEST_CHECK(os_platform_find_by_name("flash0")->state == OS_DEVICE_STATE_READY);

  TEST_CHECK(os_mtd_open(&k_storage_alias, &mtd).code == OS_OK);
  TEST_CHECK(os_mtd_open(&k_storage_alias, &mtd_dup).code == OS_BUSY);

  memset(&info, 0, sizeof(info));
  TEST_CHECK(os_mtd_get_info(mtd, &info).code == OS_OK);
  TEST_CHECK(info.jedec_id == UINT32_C(0xEF4017));
  TEST_CHECK(info.total_bytes == UINT64_C(8) * 1024u * 1024u);
  TEST_CHECK(info.erase_size == 4096u);
  TEST_CHECK(info.page_size == 256u);

  /* Open second SPI slave session on the SAME spi4 bus while mtd is open! */
  TEST_CHECK(os_spi_open_path("/dev/typed/spi4", &sensor_cfg, &sensor_spi).code == OS_OK);

  /* Erase sector 1 (offset 4096), write 600 bytes across 3 pages starting at
   * unaligned page offset 4096 + 200, interleave raw Slave 2 transfer, and
   * read back & verify!
   */
  for (i = 0u; i < sizeof(pattern); i++)
    {
      pattern[i] = (uint8_t)((i * 37u + 0x5Du) & 0xFFu);
    }

  TEST_CHECK(os_mtd_erase(mtd, 4096u, 4096u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_spi_transfer(sensor_spi, sensor_tx, sensor_rx, 4u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(sensor_rx[0] == (uint8_t)(0xAAu ^ 0x5Au));
  TEST_CHECK(sensor_rx[1] == (uint8_t)(0x55u ^ 0x5Au));

  TEST_CHECK(os_mtd_write(mtd, 4096u + 200u, pattern, sizeof(pattern), OS_DEADLINE_MS(500)).code == OS_OK);
  memset(verify, 0, sizeof(verify));
  TEST_CHECK(os_mtd_read(mtd, 4096u + 200u, verify, sizeof(verify), OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(memcmp(pattern, verify, sizeof(pattern)) == 0);

  /* Unaligned erase must be rejected with OS_ALIGNMENT_ERROR */
  TEST_CHECK(os_mtd_erase(mtd, 4097u, 4096u, OS_DEADLINE_MS(200)).code == OS_ALIGNMENT_ERROR);

  TEST_CHECK(os_spi_close(sensor_spi, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_mtd_get_info(mtd, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_mtd_close(mtd, OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
  os_mtd_family_reset();
  os_spi_family_reset();
  return 0;
}

#define SPI_TEST_CACHE_LINE 32u

typedef struct spi_dma_sram_view
{
  _Alignas(64) os_spi_dev spi_dev;
  _Alignas(32) uint8_t bounce_pool[4u * 128u];
  _Alignas(32) uint8_t wb_tx[128u];
  _Alignas(32) uint8_t wb_rx[128u];
} spi_dma_sram_view;

static _Alignas(64) spi_dma_sram_view g_spi_cpu_cache;
static _Alignas(64) uint8_t g_spi_phys_ram[sizeof(spi_dma_sram_view)];
static _Alignas(64) uint8_t g_spi_dtcm[512u];
static uint32_t g_spi_clean_calls;
static uint32_t g_spi_inval_calls;
static uint32_t g_spi_clean_inval_calls;

static void spi_sim_clean(uintptr_t addr, size_t len)
{
  uintptr_t cpu_base = (uintptr_t)&g_spi_cpu_cache;
  uintptr_t line_mask = (uintptr_t)SPI_TEST_CACHE_LINE - 1u;
  uintptr_t start;
  uintptr_t end;

  g_spi_clean_calls++;
  if (len == 0u || addr < cpu_base ||
      (addr - cpu_base) + len > sizeof(g_spi_cpu_cache))
    {
      return;
    }

  start = (addr - cpu_base) & ~line_mask;
  end = ((addr - cpu_base) + len + line_mask) & ~line_mask;
  if (end > sizeof(g_spi_cpu_cache))
    {
      end = sizeof(g_spi_cpu_cache);
    }
  memcpy(&g_spi_phys_ram[start],
         ((const uint8_t *)&g_spi_cpu_cache) + start,
         end - start);
}

static void spi_sim_inval(uintptr_t addr, size_t len)
{
  uintptr_t cpu_base = (uintptr_t)&g_spi_cpu_cache;
  uintptr_t line_mask = (uintptr_t)SPI_TEST_CACHE_LINE - 1u;
  uintptr_t start;
  uintptr_t end;

  g_spi_inval_calls++;
  if (len == 0u || addr < cpu_base ||
      (addr - cpu_base) + len > sizeof(g_spi_cpu_cache))
    {
      return;
    }

  start = (addr - cpu_base) & ~line_mask;
  end = ((addr - cpu_base) + len + line_mask) & ~line_mask;
  if (end > sizeof(g_spi_cpu_cache))
    {
      end = sizeof(g_spi_cpu_cache);
    }
  memcpy(((uint8_t *)&g_spi_cpu_cache) + start,
         &g_spi_phys_ram[start],
         end - start);
}

static void spi_sim_clean_inval(uintptr_t addr, size_t len)
{
  g_spi_clean_inval_calls++;
  spi_sim_clean(addr, len);
}

static const os_cache_ops g_spi_sim_cache_ops =
{
  .clean            = spi_sim_clean,
  .invalidate       = spi_sim_inval,
  .clean_invalidate = spi_sim_clean_inval
};

typedef struct mock_spi_dma_hw
{
  os_spi_backend base;
  os_spi_bus *bus;
  uint32_t dma_step_calls;
  uint32_t poll_calls;
  uint32_t abort_calls;
  uint32_t cs_assert_count;
  uint32_t cs_deassert_count;
  uint32_t fail_on_step;
  bool complete_in_isr;
  bool hold_step;
  bool last_tx_inc;
  bool last_rx_inc;
  bool saw_bad_bus_addr;
  bool saw_non_ff_dummy_tx;
  uint8_t captured_mosi[512u];
  uint32_t captured_mosi_len;
} mock_spi_dma_hw;

static mock_spi_dma_hw g_mock_spi_dma;

static os_result mock_spi_dma_configure(os_spi_backend *b,
                                        const os_spi_slave_config *slave,
                                        uint32_t *out_actual_hz)
{
  (void)b;
  if (out_actual_hz != NULL)
    {
      *out_actual_hz = slave->max_hz;
    }
  return OS_RESULT_OK;
}

static os_result mock_spi_dma_set_cs(os_spi_backend *b,
                                     uint32_t cs_id,
                                     bool active)
{
  mock_spi_dma_hw *hw = OS_CONTAINER_OF(b, mock_spi_dma_hw, base);
  (void)cs_id;
  if (active)
    {
      hw->cs_assert_count++;
    }
  else
    {
      hw->cs_deassert_count++;
    }
  return OS_RESULT_OK;
}

static os_result mock_spi_dma_xfer_poll(os_spi_backend *b,
                                        const uint8_t *tx_buf,
                                        uint8_t *rx_buf,
                                        uint32_t len,
                                        os_deadline deadline,
                                        const volatile bool *abort_flag)
{
  mock_spi_dma_hw *hw = OS_CONTAINER_OF(b, mock_spi_dma_hw, base);
  uint32_t i;

  (void)deadline;
  if (abort_flag != NULL && *abort_flag)
    {
      return (os_result){ OS_CANCELLED, OS_DOMAIN_SPI, 0u, 0u };
    }

  hw->poll_calls++;
  for (i = 0u; i < len; i++)
    {
      uint8_t mosi = tx_buf != NULL ? tx_buf[i] : 0xFFu;
      uint8_t miso = (uint8_t)(mosi ^ 0x5Au);

      if (hw->captured_mosi_len < sizeof(hw->captured_mosi))
        {
          hw->captured_mosi[hw->captured_mosi_len++] = mosi;
        }
      if (rx_buf != NULL)
        {
          rx_buf[i] = miso;
        }
    }
  return OS_RESULT_OK;
}

static os_result mock_spi_xfer_dma(os_spi_backend *b,
                                   uintptr_t tx_bus_addr,
                                   bool tx_inc,
                                   uintptr_t rx_bus_addr,
                                   bool rx_inc,
                                   uint32_t len,
                                   bool is_last)
{
  mock_spi_dma_hw *hw = OS_CONTAINER_OF(b, mock_spi_dma_hw, base);
  uintptr_t phys_base = (uintptr_t)g_spi_phys_ram;
  uintptr_t phys_end = phys_base + sizeof(g_spi_phys_ram);
  size_t tx_span = tx_inc ? (size_t)len : 1u;
  size_t rx_span = rx_inc ? (size_t)len : 1u;
  uint32_t i;

  (void)is_last;
  hw->dma_step_calls++;
  hw->last_tx_inc = tx_inc;
  hw->last_rx_inc = rx_inc;

  if (tx_bus_addr < phys_base || tx_bus_addr + tx_span > phys_end ||
      rx_bus_addr < phys_base || rx_bus_addr + rx_span > phys_end)
    {
      hw->saw_bad_bus_addr = true;
      return (os_result){ OS_DMA_UNREACHABLE, OS_DOMAIN_SPI, 0u, 0u };
    }

  if (hw->hold_step)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < len; i++)
    {
      uint8_t mosi = ((const uint8_t *)tx_bus_addr)[tx_inc ? i : 0u];
      uint8_t miso = (uint8_t)(mosi ^ 0x5Au);

      if (!tx_inc && mosi != 0xFFu)
        {
          hw->saw_non_ff_dummy_tx = true;
        }
      if (hw->captured_mosi_len < sizeof(hw->captured_mosi))
        {
          hw->captured_mosi[hw->captured_mosi_len++] = mosi;
        }
      ((uint8_t *)rx_bus_addr)[rx_inc ? i : 0u] = miso;
    }

  {
    os_result cb_res = (hw->fail_on_step > 0u &&
                        hw->dma_step_calls == hw->fail_on_step)
                         ? ((os_result){ OS_IO_ERROR, OS_DOMAIN_SPI, 0u, 0u })
                         : OS_RESULT_OK;
    if (hw->complete_in_isr)
      {
        bool prev_isr = g_host_in_isr;
        g_host_in_isr = true;
        os_spi_backend_transfer_done(hw->bus, cb_res);
        g_host_in_isr = prev_isr;
      }
    else
      {
        os_spi_backend_transfer_done(hw->bus, cb_res);
      }
  }
  return OS_RESULT_OK;
}

static void mock_spi_dma_abort(os_spi_backend *b)
{
  mock_spi_dma_hw *hw = OS_CONTAINER_OF(b, mock_spi_dma_hw, base);
  hw->abort_calls++;
}

static os_result mock_spi_dma_shutdown(os_spi_backend *b)
{
  (void)b;
  return OS_RESULT_OK;
}

static const os_spi_backend_ops g_dma_only_spi_ops =
{
  .configure = mock_spi_dma_configure,
  .set_cs    = mock_spi_dma_set_cs,
  .xfer_poll = NULL,
  .xfer_irq  = NULL,
  .xfer_dma  = mock_spi_xfer_dma,
  .abort     = mock_spi_dma_abort,
  .shutdown  = mock_spi_dma_shutdown
};

static const os_spi_backend_ops g_hybrid_spi_ops =
{
  .configure = mock_spi_dma_configure,
  .set_cs    = mock_spi_dma_set_cs,
  .xfer_poll = mock_spi_dma_xfer_poll,
  .xfer_irq  = NULL,
  .xfer_dma  = mock_spi_xfer_dma,
  .abort     = mock_spi_dma_abort,
  .shutdown  = mock_spi_dma_shutdown
};

static int test_spi_dma_ioc_split_ops_and_canaries(void)
{
  os_memory_window wins[4];
  os_dma_heap_desc heap;
  os_memory_topology topo;
  _Alignas(32) uint8_t tx7[7] = { 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u };
  _Alignas(32) uint8_t rx7[7] = { 0u };
  os_spi_family_config_t dma_cfg =
  {
    .max_hz = 25000000u,
    .max_sessions = 2u,
    .dma = { OS_TRANSPORT_DMA, 1u, 1u, 256u, OS_TRANSPORT_DMA, 1u, 1u, 256u, true }
  };
  os_spi_family_config_t irq_cfg =
  {
    .max_hz = 25000000u,
    .max_sessions = 2u,
    .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 256u, OS_TRANSPORT_IRQ, 0u, 1u, 256u, true }
  };
  os_spi_family_config_t asym_cfg =
  {
    .max_hz = 25000000u,
    .max_sessions = 2u,
    .dma = { OS_TRANSPORT_DMA, 1u, 1u, 256u, OS_TRANSPORT_IRQ, 0u, 1u, 256u, true }
  };
  os_device_desc bus_dev;
  os_spi_slave_config slv = { CS_SENSOR, 10000000u, OS_SPI_MODE_0, 8u, false };
  os_spi h = { 0u };
  uint32_t i;

  os_spi_family_reset();
  os_dma_reset();
  memset(&g_spi_cpu_cache, 0, sizeof(g_spi_cpu_cache));
  memset(g_spi_phys_ram, 0x77, sizeof(g_spi_phys_ram));
  memset(&g_mock_spi_dma, 0, sizeof(g_mock_spi_dma));
  g_spi_clean_calls = 0u;
  g_spi_inval_calls = 0u;
  g_spi_clean_inval_calls = 0u;

  wins[0].name = "axi_sram_wb";
  wins[0].cpu_base = (uintptr_t)&g_spi_cpu_cache;
  wins[0].dma_base = (uintptr_t)g_spi_phys_ram;
  wins[0].size = sizeof(g_spi_cpu_cache);
  wins[0].master_mask = (UINT64_C(1) << 1);
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = SPI_TEST_CACHE_LINE;

  wins[1].name = "dtcm";
  wins[1].cpu_base = (uintptr_t)g_spi_dtcm;
  wins[1].dma_base = (uintptr_t)g_spi_dtcm;
  wins[1].size = sizeof(g_spi_dtcm);
  wins[1].master_mask = 0ULL;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_NONE;
  wins[1].cache_line_bytes = 0u;

  wins[2].name = "dtcm_stack_tx7";
  wins[2].cpu_base = (uintptr_t)tx7;
  wins[2].dma_base = (uintptr_t)tx7;
  wins[2].size = 16u;
  wins[2].master_mask = 0ULL;
  wins[2].access = OS_MEMORY_ACCESS_RW;
  wins[2].cache_policy = OS_CACHE_POLICY_NONE;
  wins[2].cache_line_bytes = 0u;

  wins[3].name = "dtcm_stack_rx7";
  wins[3].cpu_base = (uintptr_t)rx7;
  wins[3].dma_base = (uintptr_t)rx7;
  wins[3].size = 16u;
  wins[3].master_mask = 0ULL;
  wins[3].access = OS_MEMORY_ACCESS_RW;
  wins[3].cache_policy = OS_CACHE_POLICY_NONE;
  wins[3].cache_line_bytes = 0u;

  memset(&heap, 0, sizeof(heap));
  heap.name = "axi_dma_heap";
  heap.cpu_base = (uintptr_t)g_spi_cpu_cache.bounce_pool;
  heap.size = sizeof(g_spi_cpu_cache.bounce_pool);
  heap.master_mask = (UINT64_C(1) << 1);
  heap.preference = 0u;
  heap.use_krn_heap = false;

  memset(&topo, 0, sizeof(topo));
  topo.windows = wins;
  topo.window_count = 4u;
  topo.cache_ops = &g_spi_sim_cache_ops;
  topo.heaps = &heap;
  topo.heap_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&bus_dev, 0, sizeof(bus_dev));
  bus_dev.name = "spi_dma0";
  bus_dev.family = OS_FAMILY_SPI;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_spi_driver;
  bus_dev.runtime = (uint8_t *)&g_spi_cpu_cache.spi_dev;
  bus_dev.state = OS_DEVICE_STATE_READY;

  /* 1. NULL backend slot & asymmetric DMA rejection */
  g_mock_spi.base.ops = &g_mock_spi_ops; /* xfer_dma == NULL */
  bus_dev.family_config = (uint8_t *)&dma_cfg;
  TEST_CHECK(test_spi_reg(&bus_dev, &g_mock_spi.base) == NULL);

  g_mock_spi_dma.base.ops = &g_dma_only_spi_ops; /* xfer_irq == NULL */
  bus_dev.family_config = (uint8_t *)&irq_cfg;
  TEST_CHECK(test_spi_reg(&bus_dev, &g_mock_spi_dma.base) == NULL);

  bus_dev.family_config = (uint8_t *)&asym_cfg;
  TEST_CHECK(test_spi_reg(&bus_dev, &g_mock_spi_dma.base) == NULL);

  /* 2. Valid DMA-only registration & open */
  bus_dev.family_config = (uint8_t *)&dma_cfg;
  g_mock_spi_dma.bus = test_spi_reg(&bus_dev, &g_mock_spi_dma.base);
  TEST_CHECK(g_mock_spi_dma.bus != NULL);
  TEST_CHECK(os_spi_open_device(&bus_dev, &slv, &h).code == OS_OK);

  /* 3. Half-duplex os_spi_recv into unaligned WB buffer [12..60):
   *    Dirty CPU cache lines with 0xC3 while phys_ram holds 0x77.
   *    Framework MUST supply 0xFF dummy TX (tx_inc=false), bounce unaligned
   *    RX edges, and preserve canary bytes [0..12) and [60..96)!
   */
  memset(g_spi_cpu_cache.wb_rx, 0xC3, 96u);
  g_mock_spi_dma.dma_step_calls = 0u;
  g_mock_spi_dma.saw_bad_bus_addr = false;
  g_mock_spi_dma.saw_non_ff_dummy_tx = false;
  TEST_CHECK(os_spi_recv(h, &g_spi_cpu_cache.wb_rx[12], 48u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(!g_mock_spi_dma.saw_bad_bus_addr);
  TEST_CHECK(!g_mock_spi_dma.saw_non_ff_dummy_tx);
  TEST_CHECK(!g_mock_spi_dma.last_tx_inc);
  TEST_CHECK(g_mock_spi_dma.last_rx_inc);

  for (i = 0u; i < 12u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == 0xC3u);
    }
  for (i = 12u; i < 60u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == (uint8_t)(0xFFu ^ 0x5Au));
    }
  for (i = 60u; i < 96u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == 0xC3u);
    }

  /* 4. Half-duplex os_spi_send of 400B from non-DMA DTCM:
   *    Framework streams 2 bounce chunks (256+144, capped by tx_max_step_bytes=256)
   *    using dynamic DMA heap and sinks RX into dummy_rx (rx_inc=false)!
   */
  for (i = 0u; i < 400u; i++)
    {
      g_spi_dtcm[i] = (uint8_t)((i * 19u + 0x31u) & 0xFFu);
    }
  g_mock_spi_dma.dma_step_calls = 0u;
  g_mock_spi_dma.captured_mosi_len = 0u;
  TEST_CHECK(os_spi_send(h, g_spi_dtcm, 400u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(!g_mock_spi_dma.saw_bad_bus_addr);
  TEST_CHECK(g_mock_spi_dma.dma_step_calls == 2u);
  TEST_CHECK(g_mock_spi_dma.last_tx_inc);
  TEST_CHECK(!g_mock_spi_dma.last_rx_inc);
  TEST_CHECK(g_mock_spi_dma.captured_mosi_len == 400u);
  TEST_CHECK(memcmp(g_mock_spi_dma.captured_mosi, g_spi_dtcm, 400u) == 0);

  /* 5. Full-duplex zero-copy os_spi_transfer of 64B in 32B-aligned WB SRAM */
  for (i = 0u; i < 64u; i++)
    {
      g_spi_cpu_cache.wb_tx[i] = (uint8_t)((i * 7u + 0xA2u) & 0xFFu);
      g_spi_cpu_cache.wb_rx[i] = 0x00u;
    }
  g_mock_spi_dma.dma_step_calls = 0u;
  TEST_CHECK(os_spi_transfer(h,
                             g_spi_cpu_cache.wb_tx,
                             g_spi_cpu_cache.wb_rx,
                             64u,
                             OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(!g_mock_spi_dma.saw_bad_bus_addr);
  TEST_CHECK(g_mock_spi_dma.dma_step_calls == 1u);
  TEST_CHECK(g_mock_spi_dma.last_tx_inc);
  TEST_CHECK(g_mock_spi_dma.last_rx_inc);
  for (i = 0u; i < 64u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] ==
                 (uint8_t)(g_spi_cpu_cache.wb_tx[i] ^ 0x5Au));
    }

  /* 6. Regression (ASan out-of-bounds guard): full-duplex os_spi_transfer of
   *    exact 7-byte stack arrays when tx_align_bytes=4, rx_align_bytes=4!
   */
  {
    g_spi_cpu_cache.spi_dev.bus.config.dma.tx_align_bytes = 4u;
    g_spi_cpu_cache.spi_dev.bus.config.dma.rx_align_bytes = 4u;
    g_mock_spi_dma.dma_step_calls = 0u;
    g_mock_spi_dma.captured_mosi_len = 0u;
    TEST_CHECK(os_spi_transfer(h, tx7, rx7, 7u, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(!g_mock_spi_dma.saw_bad_bus_addr);
    TEST_CHECK(g_mock_spi_dma.captured_mosi_len == 7u);
    TEST_CHECK(memcmp(g_mock_spi_dma.captured_mosi, tx7, 7u) == 0);
    for (i = 0u; i < 7u; i++)
      {
        TEST_CHECK(rx7[i] == (uint8_t)(tx7[i] ^ 0x5Au));
      }
    g_spi_cpu_cache.spi_dev.bus.config.dma.tx_align_bytes = 1u;
    g_spi_cpu_cache.spi_dev.bus.config.dma.rx_align_bytes = 1u;
  }

  TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_spi_family_reset();
  os_dma_reset();
  return 0;
}

static _Alignas(32) uint8_t g_spi_ro_flash[128];

static int test_spi_poll_tier_and_dma_micro_fastpath(void)
{
  os_memory_window wins[3];
  os_dma_heap_desc heap;
  os_memory_topology topo;
  os_spi_dev poll_dev;
  os_device_desc bus_dev;
  os_spi_slave_config slv = { CS_SENSOR, 10000000u, OS_SPI_MODE_0, 8u, false };
  os_spi h = { 0u };
  uint32_t i;

  /* Part A: Pure OS_TRANSPORT_POLL bus (0 IRQ resources, half-duplex, keep_cs_active,
   *         deadline timeout, and cross-thread os_spi_abort via abort_flag)
   */
  {
    os_spi_family_config_t poll_cfg =
    {
      .max_hz = 25000000u,
      .max_sessions = 2u,
      .dma = { OS_TRANSPORT_POLL, 0u, 1u, 0u, OS_TRANSPORT_POLL, 0u, 1u, 0u, true }
    };
    os_spi_backend_ops poll_only_ops = g_mock_spi_ops;
    uint8_t cmd[3] = { 0x9Fu, 0x00u, 0x00u };
    uint8_t rx_buf[16];
    os_spi_transfer_desc segs[2];

    poll_only_ops.xfer_irq = NULL;
    poll_only_ops.xfer_dma = NULL;
    poll_only_ops.abort = NULL;

    os_spi_family_reset();
    os_dma_reset();
    memset(&poll_dev, 0, sizeof(poll_dev));
    memset(&g_mock_spi, 0, sizeof(g_mock_spi));
    spin_lock_init(&g_mock_spi.lock);
    g_mock_spi.active_cs = OS_SPI_CS_NONE;
    g_mock_spi.base.ops = &poll_only_ops;

    memset(&bus_dev, 0, sizeof(bus_dev));
    bus_dev.name = "spi_poll0";
    bus_dev.family = OS_FAMILY_SPI;
    bus_dev.init_level = OS_INIT_LEVEL_BUS;
    bus_dev.driver = &g_mock_spi_driver;
    bus_dev.runtime = (uint8_t *)&poll_dev;
    bus_dev.family_config = (uint8_t *)&poll_cfg;
    bus_dev.state = OS_DEVICE_STATE_READY;

    g_mock_spi.bus = test_spi_reg(&bus_dev, &g_mock_spi.base);
    TEST_CHECK(g_mock_spi.bus != NULL);
    TEST_CHECK(os_spi_open_device(&bus_dev, &slv, &h).code == OS_OK);

    memset(rx_buf, 0, sizeof(rx_buf));
    segs[0] = (os_spi_transfer_desc){ cmd, NULL, 3u, true };
    segs[1] = (os_spi_transfer_desc){ NULL, rx_buf, 5u, false };
    TEST_CHECK(os_spi_transfer_seq(h, segs, 2u, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(g_mock_spi.poll_calls == 2u && g_mock_spi.irq_calls == 0u);
    TEST_CHECK(g_mock_spi.cs_assert_count == 1u && g_mock_spi.cs_deassert_count == 1u);
    for (i = 0u; i < 5u; i++)
      {
        TEST_CHECK(rx_buf[i] == (uint8_t)(0xFFu ^ 0x5Au));
      }

    /* Timeout during stalled Poll transfer must deassert CS and return OS_TIMEOUT */
    g_mock_spi.stall_poll_transfer = true;
    TEST_CHECK(os_spi_transfer(h, cmd, rx_buf, 3u, OS_DEADLINE_MS(15)).code == OS_TIMEOUT);
    TEST_CHECK(g_mock_spi.active_cs == OS_SPI_CS_NONE);

    /* Cross-thread os_spi_abort during Poll transfer must flip abort_flag -> OS_CANCELLED */
    {
      waiter_ctx wctx;
      HANDLE th;
      memset(&wctx, 0, sizeof(wctx));
      wctx.spi = h;
      wctx.deadline = OS_DEADLINE_MS(2000);
      wctx.tx[0] = 0xAAu;
      g_mock_spi.poll_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
      th = CreateThread(NULL, 0u, spi_transfer_thread, &wctx, 0u, NULL);
      TEST_CHECK(th != NULL);
      TEST_CHECK(WaitForSingleObject(g_mock_spi.poll_enter_event, 1000u) == WAIT_OBJECT_0);

      TEST_CHECK(os_spi_abort(h).code == OS_OK);
      TEST_CHECK(WaitForSingleObject(th, 1000u) == WAIT_OBJECT_0);
      CloseHandle(th);
      CloseHandle(g_mock_spi.poll_enter_event);
      g_mock_spi.poll_enter_event = NULL;
      g_mock_spi.stall_poll_transfer = false;
      TEST_CHECK(wctx.res.code == OS_CANCELLED);
      TEST_CHECK(g_mock_spi.active_cs == OS_SPI_CS_NONE);
    }

    TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    os_spi_family_reset();
  }

  /* Part B: OS_TRANSPORT_DMA bus with xfer_poll != NULL:
   *         - Micro-transfers (len <= OS_SPI_POLL_FASTPATH_BYTES == 8) automatically
   *           bypass DMA setup/bounce/IRQs via xfer_poll!
   *         - Bulk transfers (len > 8) dispatch to xfer_dma!
   *         - Multi-segment W25Qxx command(4B) + data(64B) seamlessly combines both under 1 CS!
   */
  {
    os_spi_family_config_t dma_cfg =
    {
      .max_hz = 25000000u,
      .max_sessions = 2u,
      .dma = { OS_TRANSPORT_DMA, 1u, 1u, 256u, OS_TRANSPORT_DMA, 1u, 1u, 256u, true }
    };
    uint8_t cmd4[4] = { 0x03u, 0x00u, 0x10u, 0x00u };
    uint8_t boundary8_tx[8] = { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
    uint8_t boundary8_rx[8] = { 0u };
    os_spi_transfer_desc segs[2];

    memset(&g_spi_cpu_cache, 0, sizeof(g_spi_cpu_cache));
    memset(g_spi_phys_ram, 0x77, sizeof(g_spi_phys_ram));
    memset(&g_mock_spi_dma, 0, sizeof(g_mock_spi_dma));

    wins[0].name = "axi_sram_wb";
    wins[0].cpu_base = (uintptr_t)&g_spi_cpu_cache;
    wins[0].dma_base = (uintptr_t)g_spi_phys_ram;
    wins[0].size = sizeof(g_spi_cpu_cache);
    wins[0].master_mask = (UINT64_C(1) << 1);
    wins[0].access = OS_MEMORY_ACCESS_RW;
    wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
    wins[0].cache_line_bytes = SPI_TEST_CACHE_LINE;

    wins[1].name = "dtcm";
    wins[1].cpu_base = (uintptr_t)g_spi_dtcm;
    wins[1].dma_base = (uintptr_t)g_spi_dtcm;
    wins[1].size = sizeof(g_spi_dtcm);
    wins[1].master_mask = 0ULL;
    wins[1].access = OS_MEMORY_ACCESS_RW;
    wins[1].cache_policy = OS_CACHE_POLICY_NONE;
    wins[1].cache_line_bytes = 0u;

    wins[2].name = "flash_ro";
    wins[2].cpu_base = (uintptr_t)(g_spi_ro_flash + 32u);
    wins[2].dma_base = (uintptr_t)(g_spi_ro_flash + 32u);
    wins[2].size = 64u;
    wins[2].master_mask = (UINT64_C(1) << 1);
    wins[2].access = OS_MEMORY_ACCESS_READ | OS_MEMORY_ACCESS_EXECUTE;
    wins[2].cache_policy = OS_CACHE_POLICY_NONE;
    wins[2].cache_line_bytes = 0u;

    memset(&heap, 0, sizeof(heap));
    heap.name = "axi_dma_heap";
    heap.cpu_base = (uintptr_t)g_spi_cpu_cache.bounce_pool;
    heap.size = sizeof(g_spi_cpu_cache.bounce_pool);
    heap.master_mask = (UINT64_C(1) << 1);
    heap.preference = 0u;
    heap.use_krn_heap = false;

    memset(&topo, 0, sizeof(topo));
    topo.windows = wins;
    topo.window_count = 3u;
    topo.cache_ops = &g_spi_sim_cache_ops;
    topo.heaps = &heap;
    topo.heap_count = 1u;
    TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

    memset(&bus_dev, 0, sizeof(bus_dev));
    bus_dev.name = "spi_hybrid0";
    bus_dev.family = OS_FAMILY_SPI;
    bus_dev.init_level = OS_INIT_LEVEL_BUS;
    bus_dev.driver = &g_mock_spi_driver;
    bus_dev.runtime = (uint8_t *)&g_spi_cpu_cache.spi_dev;
    bus_dev.family_config = (uint8_t *)&dma_cfg;
    bus_dev.state = OS_DEVICE_STATE_READY;

    g_mock_spi_dma.base.ops = &g_hybrid_spi_ops;
    g_mock_spi_dma.bus = test_spi_reg(&bus_dev, &g_mock_spi_dma.base);
    TEST_CHECK(g_mock_spi_dma.bus != NULL);
    TEST_CHECK(os_spi_open_device(&bus_dev, &slv, &h).code == OS_OK);

    /* Combined 4B command (fast-path Poll) + 64B data (DMA) under single CS */
    memset(g_spi_cpu_cache.wb_rx, 0, 64u);
    segs[0] = (os_spi_transfer_desc){ cmd4, NULL, 4u, true };
    segs[1] = (os_spi_transfer_desc){ NULL, g_spi_cpu_cache.wb_rx, 64u, false };
    TEST_CHECK(os_spi_transfer_seq(h, segs, 2u, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(g_mock_spi_dma.poll_calls == 1u);
    TEST_CHECK(g_mock_spi_dma.dma_step_calls == 1u);
    TEST_CHECK(g_mock_spi_dma.cs_assert_count == 1u && g_mock_spi_dma.cs_deassert_count == 1u);
    TEST_CHECK(memcmp(g_mock_spi_dma.captured_mosi, cmd4, 4u) == 0);
    for (i = 0u; i < 64u; i++)
      {
        TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == (uint8_t)(0xFFu ^ 0x5Au));
      }

    /* Exact boundary: len == 8 -> xfer_poll; len == 9 -> xfer_dma */
    g_mock_spi_dma.poll_calls = 0u;
    g_mock_spi_dma.dma_step_calls = 0u;
    TEST_CHECK(os_spi_transfer(h, boundary8_tx, boundary8_rx,
                               OS_SPI_POLL_FASTPATH_BYTES,
                               OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(g_mock_spi_dma.poll_calls == 1u && g_mock_spi_dma.dma_step_calls == 0u);
    for (i = 0u; i < 8u; i++)
      {
        TEST_CHECK(boundary8_rx[i] == (uint8_t)(boundary8_tx[i] ^ 0x5Au));
      }

    TEST_CHECK(os_spi_transfer(h, g_spi_cpu_cache.wb_tx, g_spi_cpu_cache.wb_rx,
                               OS_SPI_POLL_FASTPATH_BYTES + 1u,
                               OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(g_mock_spi_dma.poll_calls == 1u && g_mock_spi_dma.dma_step_calls == 1u);

    /* Read-only Flash window (contained + lower/upper boundary-straddling) on micro-transfer fast-path must fail OS_PERMISSION_DENIED */
    TEST_CHECK(os_spi_recv(h, g_spi_ro_flash + 32u, 4u, OS_DEADLINE_MS(200)).code == OS_PERMISSION_DENIED);
    TEST_CHECK(os_spi_recv(h, g_spi_ro_flash + 30u, 4u, OS_DEADLINE_MS(200)).code == OS_PERMISSION_DENIED);
    TEST_CHECK(os_spi_recv(h, g_spi_ro_flash + 94u, 4u, OS_DEADLINE_MS(200)).code == OS_PERMISSION_DENIED);

    TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    os_spi_family_reset();

    /* OS_TRANSPORT_IRQ bus must also reject read-only Flash rx_buf before invoking xfer_irq */
    {
      os_spi_family_config_t irq_cfg =
      {
        .max_hz = 25000000u,
        .max_sessions = 2u,
        .dma = { OS_TRANSPORT_IRQ, 0u, 1u, 0u, OS_TRANSPORT_IRQ, 0u, 1u, 0u, true }
      };
      memset(&poll_dev, 0, sizeof(poll_dev));
      memset(&g_mock_spi, 0, sizeof(g_mock_spi));
      spin_lock_init(&g_mock_spi.lock);
      g_mock_spi.active_cs = OS_SPI_CS_NONE;
      g_mock_spi.base.ops = &g_mock_spi_ops;

      memset(&bus_dev, 0, sizeof(bus_dev));
      bus_dev.name = "spi_irq0";
      bus_dev.family = OS_FAMILY_SPI;
      bus_dev.init_level = OS_INIT_LEVEL_BUS;
      bus_dev.driver = &g_mock_spi_driver;
      bus_dev.runtime = (uint8_t *)&poll_dev;
      bus_dev.family_config = (uint8_t *)&irq_cfg;
      bus_dev.state = OS_DEVICE_STATE_READY;

      g_mock_spi.bus = test_spi_reg(&bus_dev, &g_mock_spi.base);
      TEST_CHECK(g_mock_spi.bus != NULL);
      TEST_CHECK(os_spi_open_device(&bus_dev, &slv, &h).code == OS_OK);
      TEST_CHECK(os_spi_recv(h, g_spi_ro_flash + 32u, 16u, OS_DEADLINE_MS(200)).code == OS_PERMISSION_DENIED);
      TEST_CHECK(g_mock_spi.irq_calls == 0u);
      TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
      os_spi_family_reset();
    }

    os_dma_reset();
  }

  return 0;
}

static int test_spi_dma_isr_bounced_and_abort(void)
{
  os_memory_window wins[2];
  os_dma_heap_desc heap;
  os_memory_topology topo;
  os_dma_heap_info hinfo;
  os_spi_family_config_t dma_cfg =
  {
    .max_hz = 25000000u,
    .max_sessions = 2u,
    .dma = { OS_TRANSPORT_DMA, 1u, 1u, 96u, OS_TRANSPORT_DMA, 1u, 1u, 96u, true }
  };
  os_device_desc bus_dev;
  os_spi_slave_config slv = { CS_SENSOR, 10000000u, OS_SPI_MODE_0, 8u, false };
  os_spi h = { 0u };
  uint32_t i;

  os_spi_family_reset();
  os_dma_reset();
  memset(&g_spi_cpu_cache, 0, sizeof(g_spi_cpu_cache));
  memset(g_spi_phys_ram, 0x77, sizeof(g_spi_phys_ram));
  memset(&g_mock_spi_dma, 0, sizeof(g_mock_spi_dma));
  g_mock_spi_dma.complete_in_isr = true;

  wins[0].name = "axi_sram_wb";
  wins[0].cpu_base = (uintptr_t)&g_spi_cpu_cache;
  wins[0].dma_base = (uintptr_t)g_spi_phys_ram;
  wins[0].size = sizeof(g_spi_cpu_cache);
  wins[0].master_mask = (UINT64_C(1) << 1);
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = SPI_TEST_CACHE_LINE;

  wins[1].name = "dtcm";
  wins[1].cpu_base = (uintptr_t)g_spi_dtcm;
  wins[1].dma_base = (uintptr_t)g_spi_dtcm;
  wins[1].size = sizeof(g_spi_dtcm);
  wins[1].master_mask = 0ULL;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_NONE;
  wins[1].cache_line_bytes = 0u;

  memset(&heap, 0, sizeof(heap));
  heap.name = "axi_dma_heap";
  heap.cpu_base = (uintptr_t)g_spi_cpu_cache.bounce_pool;
  heap.size = sizeof(g_spi_cpu_cache.bounce_pool);
  heap.master_mask = (UINT64_C(1) << 1);
  heap.preference = 0u;
  heap.use_krn_heap = false;

  memset(&topo, 0, sizeof(topo));
  topo.windows = wins;
  topo.window_count = 2u;
  topo.cache_ops = &g_spi_sim_cache_ops;
  topo.heaps = &heap;
  topo.heap_count = 1u;
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  memset(&bus_dev, 0, sizeof(bus_dev));
  bus_dev.name = "spi_dma_isr0";
  bus_dev.family = OS_FAMILY_SPI;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_spi_driver;
  bus_dev.runtime = (uint8_t *)&g_spi_cpu_cache.spi_dev;
  bus_dev.family_config = (uint8_t *)&dma_cfg;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_spi_dma.base.ops = &g_dma_only_spi_ops;
  g_mock_spi_dma.bus = test_spi_reg(&bus_dev, &g_mock_spi_dma.base);
  TEST_CHECK(g_mock_spi_dma.bus != NULL);
  TEST_CHECK(os_spi_open_device(&bus_dev, &slv, &h).code == OS_OK);

  /* Case 1: Single-step bounced SPI DMA with g_host_in_isr = true during callback */
  for (i = 0u; i < 64u; i++)
    {
      g_spi_dtcm[i] = (uint8_t)(0x41u + i);
    }
  g_mock_spi_dma.dma_step_calls = 0u;
  g_mock_spi_dma.captured_mosi_len = 0u;
  TEST_CHECK(os_spi_send(h, g_spi_dtcm, 64u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_spi_dma.dma_step_calls == 1u);
  TEST_CHECK(g_mock_spi_dma.captured_mosi_len == 64u);
  TEST_CHECK(memcmp(g_mock_spi_dma.captured_mosi, g_spi_dtcm, 64u) == 0);
  TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
  /* Re-applying topology succeeds only when g_active_mappings == 0 */
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* Case 2: Multi-step unaligned WB RX (head 27B bounce + body 64B ZC + tail 15B bounce)
   *         completing in ISR context; canaries & payload verified, zero leaks.
   */
  memset(g_spi_cpu_cache.wb_rx, 0xD4, sizeof(g_spi_cpu_cache.wb_rx));
  g_mock_spi_dma.dma_step_calls = 0u;
  TEST_CHECK(os_spi_recv(h, &g_spi_cpu_cache.wb_rx[5], 106u,
                         OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_spi_dma.dma_step_calls == 3u);
  for (i = 0u; i < 5u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == 0xD4u);
    }
  for (i = 5u; i < 111u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == (uint8_t)(0xFFu ^ 0x5Au));
    }
  for (i = 111u; i < 128u; i++)
    {
      TEST_CHECK(g_spi_cpu_cache.wb_rx[i] == 0xD4u);
    }
  TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* Case 3: Multi-step full-duplex DTCM->DTCM (250B = 96+96+58, 3 bounced steps in ISR) */
  for (i = 0u; i < 250u; i++)
    {
      g_spi_dtcm[i] = (uint8_t)((i * 13u + 7u) & 0xFFu);
      g_spi_dtcm[256u + i] = 0x00u;
    }
  g_mock_spi_dma.dma_step_calls = 0u;
  g_mock_spi_dma.captured_mosi_len = 0u;
  TEST_CHECK(os_spi_transfer(h, g_spi_dtcm, g_spi_dtcm + 256u, 250u,
                             OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock_spi_dma.dma_step_calls == 3u);
  for (i = 0u; i < 250u; i++)
    {
      TEST_CHECK(g_spi_dtcm[256u + i] == (uint8_t)(g_spi_dtcm[i] ^ 0x5Au));
    }
  TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* Case 4: Mid-stream DMA error reported from ISR on step 2 -> OS_IO_ERROR, zero leaks */
  g_mock_spi_dma.dma_step_calls = 0u;
  g_mock_spi_dma.fail_on_step = 2u;
  TEST_CHECK(os_spi_transfer(h, g_spi_dtcm, g_spi_dtcm + 256u, 250u,
                             OS_DEADLINE_MS(200)).code == OS_IO_ERROR);
  g_mock_spi_dma.fail_on_step = 0u;
  TEST_CHECK(g_mock_spi_dma.dma_step_calls == 2u);
  TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  /* Case 5: Stalled bounced DMA step -> deadline timeout aborts HW & frees all mappings */
  g_mock_spi_dma.hold_step = true;
  g_mock_spi_dma.abort_calls = 0u;
  TEST_CHECK(os_spi_transfer(h, g_spi_dtcm, g_spi_dtcm + 256u, 64u,
                             OS_DEADLINE_MS(15)).code == OS_TIMEOUT);
  g_mock_spi_dma.hold_step = false;
  TEST_CHECK(g_mock_spi_dma.abort_calls == 1u);
  TEST_CHECK(os_dma_get_heap_info(0u, &hinfo, NULL, 0u).code == OS_OK && hinfo.alloc_count == 0u);
  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);

  TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_spi_family_reset();
  os_dma_reset();
  return 0;
}

typedef struct spi_16_worker_ctx
{
  os_spi h;
  uint32_t cs_id;
  uint32_t rounds;
  bool ok;
} spi_16_worker_ctx;

static DWORD WINAPI spi_16_worker_thread(LPVOID arg)
{
  spi_16_worker_ctx *ctx = (spi_16_worker_ctx *)arg;
  uint8_t tx[8];
  uint8_t rx[8];
  uint32_t r;
  uint32_t i;

  ctx->ok = true;
  for (r = 0u; r < ctx->rounds; r++)
    {
      for (i = 0u; i < sizeof(tx); i++)
        {
          tx[i] = (uint8_t)((ctx->cs_id * 7u + r * 13u + i) & 0xFFu);
          rx[i] = 0u;
        }
      if (os_spi_transfer(ctx->h, tx, rx, sizeof(tx),
                          OS_DEADLINE_MS(1000)).code != OS_OK)
        {
          ctx->ok = false;
          return 1u;
        }
      for (i = 0u; i < sizeof(tx); i++)
        {
          if (rx[i] != (uint8_t)(tx[i] ^ (uint8_t)(ctx->cs_id & 0xFFu)))
            {
              ctx->ok = false;
              return 1u;
            }
        }
    }
  return 0u;
}

static int test_spi_unlimited_16_slaves_stress(void)
{
  enum { SLAVE_COUNT = 16 };
  os_spi_dev spi_storage;
  os_spi_family_config_t fam_cfg =
  {
    .max_hz = 25000000u,
    .max_sessions = 0u, /* Unlimited dynamic intrusive session list */
    .dma =
    {
      .tx_mode = OS_TRANSPORT_IRQ,
      .tx_master_id = 0u,
      .tx_align_bytes = 1u,
      .tx_max_step_bytes = 0u,
      .rx_mode = OS_TRANSPORT_IRQ,
      .rx_master_id = 0u,
      .rx_align_bytes = 1u,
      .rx_max_step_bytes = 0u
    }
  };
  struct mock_clk_cfg clk_cfg = { 7u };
  os_resource clk_res =
  {
    .kind        = OS_RESOURCE_CLOCK,
    .provider    = &g_mock_clk_prov.base,
    .config      = (const uint8_t *)&clk_cfg,
    .config_size = sizeof(clk_cfg)
  };
  os_device_desc bus_dev;
  os_spi handles[SLAVE_COUNT];
  os_spi stale[SLAVE_COUNT];
  spi_16_worker_ctx workers[SLAVE_COUNT];
  HANDLE threads[SLAVE_COUNT];
  uint8_t tx[4];
  uint8_t rx[4];
  uint32_t i;
  uint32_t j;

  os_spi_family_reset();
  memset(&g_mock_spi, 0, sizeof(g_mock_spi));
  g_mock_spi.base.ops = &g_mock_spi_ops;
  g_mock_spi.lock = SP_UNLOCKED;
  g_mock_spi.active_cs = OS_SPI_CS_NONE;
  g_bus_clk_enables = 0u;
  g_bus_clk_disables = 0u;

  memset(&spi_storage, 0, sizeof(spi_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));
  bus_dev.name = "spi_unlimited";
  bus_dev.family = OS_FAMILY_SPI;
  bus_dev.init_level = OS_INIT_LEVEL_BUS;
  bus_dev.driver = &g_mock_spi_driver;
  bus_dev.family_config = (uint8_t *)&fam_cfg;
  bus_dev.runtime = (uint8_t *)&spi_storage;
  bus_dev.resources = &clk_res;
  bus_dev.resource_count = 1u;
  bus_dev.state = OS_DEVICE_STATE_READY;

  g_mock_spi.bus = test_spi_reg(&bus_dev, &g_mock_spi.base);
  TEST_CHECK(g_mock_spi.bus != NULL);

  /* Open 16 slave sessions simultaneously on the same SPI bus */
  for (i = 0u; i < SLAVE_COUNT; i++)
    {
      os_spi_slave_config cfg =
      {
        .cs_id = 0x1001u + i,
        .max_hz = 1000000u + i * 500000u,
        .mode = (os_spi_mode)(i & 3u),
        .bits_per_word = 8u,
        .lsb_first = false
      };
      handles[i].v = 0u;
      TEST_CHECK(os_spi_open_device(&bus_dev, &cfg, &handles[i]).code == OS_OK);
      TEST_CHECK(handles[i].v != 0u);
      stale[i] = handles[i];
      for (j = 0u; j < i; j++)
        {
          TEST_CHECK(handles[i].v != handles[j].v);
        }
    }
  TEST_CHECK(g_bus_clk_enables == 1u);

  /* Duplicate CS on an open slave must still be rejected with OS_BUSY */
  {
    os_spi_slave_config dup_cfg =
    {
      .cs_id = 0x1009u,
      .max_hz = 4000000u,
      .mode = OS_SPI_MODE_0,
      .bits_per_word = 8u,
      .lsb_first = false
    };
    os_spi dup_h = { 0u };
    TEST_CHECK(os_spi_open_device(&bus_dev, &dup_cfg, &dup_h).code == OS_BUSY);
    TEST_CHECK(dup_h.v == 0u);
  }

  /* Concurrent interleaved transfers from 16 worker threads */
  for (i = 0u; i < SLAVE_COUNT; i++)
    {
      workers[i].h = handles[i];
      workers[i].cs_id = 0x1001u + i;
      workers[i].rounds = 8u;
      workers[i].ok = false;
      threads[i] = CreateThread(NULL, 0u, spi_16_worker_thread,
                                &workers[i], 0u, NULL);
      TEST_CHECK(threads[i] != NULL);
    }

  for (i = 0u; i < SLAVE_COUNT; i++)
    {
      TEST_CHECK(WaitForSingleObject(threads[i], 5000u) == WAIT_OBJECT_0);
      CloseHandle(threads[i]);
      TEST_CHECK(workers[i].ok);
    }

  /* Out-of-order close: close even indices first */
  for (i = 0u; i < SLAVE_COUNT; i += 2u)
    {
      TEST_CHECK(os_spi_close(handles[i], OS_DEADLINE_MS(200)).code == OS_OK);
      TEST_CHECK(g_mock_spi.shutdown_calls == 0u);
      TEST_CHECK(g_bus_clk_disables == 0u);
    }

  /* Closed handles must be rejected by transfer/abort/close */
  for (i = 0u; i < SLAVE_COUNT; i += 2u)
    {
      tx[0] = 0x55u;
      TEST_CHECK(os_spi_transfer(stale[i], tx, rx, 1u,
                                 OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
      TEST_CHECK(os_spi_abort(stale[i]).code == OS_NOT_FOUND);
      TEST_CHECK(os_spi_close(stale[i], OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
    }

  /* Remaining odd handles still transfer cleanly */
  for (i = 1u; i < SLAVE_COUNT; i += 2u)
    {
      uint32_t cs = 0x1001u + i;
      for (j = 0u; j < sizeof(tx); j++)
        {
          tx[j] = (uint8_t)(0x30u + i + j);
          rx[j] = 0u;
        }
      TEST_CHECK(os_spi_transfer(handles[i], tx, rx, sizeof(tx),
                                 OS_DEADLINE_MS(200)).code == OS_OK);
      for (j = 0u; j < sizeof(tx); j++)
        {
          TEST_CHECK(rx[j] == (uint8_t)(tx[j] ^ (uint8_t)(cs & 0xFFu)));
        }
    }

  /* Re-open a previously closed CS: handle value must differ, stale still fails */
  {
    os_spi_slave_config reopen_cfg =
    {
      .cs_id = 0x1001u,
      .max_hz = 2000000u,
      .mode = OS_SPI_MODE_0,
      .bits_per_word = 8u,
      .lsb_first = false
    };
    os_spi_slave_config clamped_cfg =
    {
      .cs_id = 0x1003u,
      .max_hz = 100000000u, /* exceeds bus max_hz -> clamped */
      .mode = OS_SPI_MODE_3,
      .bits_per_word = 0u,  /* normalized to 8u */
      .lsb_first = true
    };
    os_spi reopened = { 0u };
    os_spi clamped = { 0u };
    os_spi_info info;

    TEST_CHECK(os_spi_get_info(OS_SPI_INVALID, &info).code == OS_NOT_FOUND);
    TEST_CHECK(os_spi_get_info(stale[0], &info).code == OS_NOT_FOUND);

    TEST_CHECK(os_spi_open_device(&bus_dev, &reopen_cfg, &reopened).code == OS_OK);
    TEST_CHECK(reopened.v != 0u && reopened.v != stale[0].v);
    TEST_CHECK(os_spi_get_info(reopened, NULL).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_spi_get_info(reopened, &info).code == OS_OK);
    TEST_CHECK(info.bus_max_hz == fam_cfg.max_hz);
    TEST_CHECK(info.max_hz == 2000000u);
    TEST_CHECK(info.cs_id == 0x1001u);
    TEST_CHECK(info.mode == OS_SPI_MODE_0);
    TEST_CHECK(info.bits_per_word == 8u);
    TEST_CHECK(!info.lsb_first);

    TEST_CHECK(os_spi_open_device(&bus_dev, &clamped_cfg, &clamped).code == OS_OK);
    TEST_CHECK(os_spi_get_info(clamped, &info).code == OS_OK);
    TEST_CHECK(info.bus_max_hz == fam_cfg.max_hz);
    TEST_CHECK(info.max_hz == fam_cfg.max_hz);
    TEST_CHECK(info.cs_id == 0x1003u);
    TEST_CHECK(info.mode == OS_SPI_MODE_3);
    TEST_CHECK(info.bits_per_word == 8u);
    TEST_CHECK(info.lsb_first);
    TEST_CHECK(os_spi_close(clamped, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(os_spi_get_info(clamped, &info).code == OS_NOT_FOUND);

    TEST_CHECK(os_spi_transfer(stale[0], tx, rx, 1u,
                               OS_DEADLINE_MS(50)).code == OS_NOT_FOUND);
    TEST_CHECK(os_spi_transfer(reopened, tx, rx, sizeof(tx),
                               OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(os_spi_close(reopened, OS_DEADLINE_MS(200)).code == OS_OK);
    TEST_CHECK(os_spi_get_info(reopened, &info).code == OS_NOT_FOUND);
  }

  /* Close remaining odd handles in reverse order -> last close shuts down bus */
  for (i = SLAVE_COUNT - 1u; i < SLAVE_COUNT; i -= 2u)
    {
      TEST_CHECK(os_spi_close(handles[i], OS_DEADLINE_MS(200)).code == OS_OK);
    }
  TEST_CHECK(g_mock_spi.shutdown_calls == 1u);
  TEST_CHECK(g_bus_clk_disables == 1u);

  /* Open 4 handles and reset without closing to verify ASan zero-leak teardown */
  for (i = 0u; i < 4u; i++)
    {
      os_spi_slave_config cfg =
      {
        .cs_id = 0x1001u + i,
        .max_hz = 2000000u,
        .mode = OS_SPI_MODE_0,
        .bits_per_word = 8u,
        .lsb_first = false
      };
      TEST_CHECK(os_spi_open_device(&bus_dev, &cfg, &handles[i]).code == OS_OK);
    }
  os_spi_family_reset();
  return 0;
}

typedef struct spi_state_busy_ctx
{
  os_spi h;
  uint8_t tx[4];
  uint8_t rx[4];
  os_result res;
} spi_state_busy_ctx;

static DWORD WINAPI spi_state_stalled_xfer_thread(LPVOID param)
{
  spi_state_busy_ctx *ctx = (spi_state_busy_ctx *)param;
  ctx->res = os_spi_transfer(ctx->h, ctx->tx, ctx->rx,
                             (uint32_t)sizeof(ctx->tx),
                             OS_DEADLINE_MS(2000));
  return 0u;
}

static int test_spi_get_state(void)
{
  static os_spi_dev bus_storage;
  static os_spi_family_config_t fam_cfg =
  {
    .max_hz = 20000000u,
    .max_sessions = 4u,
    .dma =
    {
      .tx_mode = OS_TRANSPORT_POLL,
      .rx_mode = OS_TRANSPORT_POLL
    }
  };
  os_device_desc bus_dev;
  os_resource clk_res;
  struct mock_clk_cfg clk_cfg = { .id = 1u };
  os_spi_slave_config cfg0 =
  {
    .cs_id = CS_SENSOR,
    .max_hz = 4000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 8u,
    .lsb_first = false
  };
  os_spi_slave_config cfg1 =
  {
    .cs_id = CS_FLASH,
    .max_hz = 8000000u,
    .mode = OS_SPI_MODE_3,
    .bits_per_word = 8u,
    .lsb_first = false
  };
  os_spi h0 = OS_SPI_INVALID;
  os_spi h1 = OS_SPI_INVALID;
  os_spi_state st;
  uint8_t tx[8] = { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
  uint8_t rx[8] = { 0u };
  os_spi_transfer_desc seq[2];
  spi_state_busy_ctx busy_ctx;
  HANDLE th;

  os_spi_family_reset();
  memset(&g_mock_spi, 0, sizeof(g_mock_spi));
  memset(&bus_storage, 0, sizeof(bus_storage));
  memset(&bus_dev, 0, sizeof(bus_dev));
  memset(&clk_res, 0, sizeof(clk_res));
  spin_lock_init(&g_mock_spi.lock);
  g_mock_spi.active_cs = OS_SPI_CS_NONE;
  g_mock_spi.base.ops = &g_mock_spi_ops;

  clk_res.provider = &g_mock_clk_prov.base;
  clk_res.kind = OS_RESOURCE_CLOCK;
  clk_res.config = (const uint8_t *)&clk_cfg;
  clk_res.config_size = sizeof(clk_cfg);

  bus_dev.name = "spi_state_test";
  bus_dev.family = OS_FAMILY_SPI;
  bus_dev.state = OS_DEVICE_STATE_READY;
  bus_dev.runtime = (uint8_t *)&bus_storage;
  bus_dev.family_config = (uint8_t *)&fam_cfg;
  bus_dev.resources = &clk_res;
  bus_dev.resource_count = 1u;

  g_mock_spi.bus = test_spi_reg(&bus_dev, &g_mock_spi.base);
  TEST_CHECK(g_mock_spi.bus != NULL);

  /* Invalid handle and NULL out-pointer guards */
  TEST_CHECK(os_spi_get_state(OS_SPI_INVALID, NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_spi_get_state(OS_SPI_INVALID, &st).code == OS_NOT_FOUND);

  TEST_CHECK(os_spi_open_device(&bus_dev, &cfg0, &h0).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h0, NULL).code == OS_INVALID_ARGUMENT);

  /* Initial clean state after first open */
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.tx_bytes == 0u);
  TEST_CHECK(st.rx_bytes == 0u);
  TEST_CHECK(st.transfers == 0u);
  TEST_CHECK(st.error_count == 0u);
  TEST_CHECK(st.actual_hz == 4000000u);
  TEST_CHECK(st.active_sessions == 1u);
  TEST_CHECK(!st.busy);

  /* Second session increments active_sessions */
  TEST_CHECK(os_spi_open_device(&bus_dev, &cfg1, &h1).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.active_sessions == 2u);

  /* Full-duplex transfer (4 TX + 4 RX, 1 transfer) */
  TEST_CHECK(os_spi_transfer(h0, tx, rx, 4u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.tx_bytes == 4u);
  TEST_CHECK(st.rx_bytes == 4u);
  TEST_CHECK(st.transfers == 1u);
  TEST_CHECK(st.error_count == 0u);

  /* TX-only send (5 TX, 0 RX) & RX-only recv (0 TX, 6 RX) */
  TEST_CHECK(os_spi_send(h0, tx, 5u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_recv(h0, rx, 6u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.tx_bytes == 9u);
  TEST_CHECK(st.rx_bytes == 10u);
  TEST_CHECK(st.transfers == 3u);

  /* Multi-segment sequence on second slave updates actual_hz and sums segments */
  seq[0].tx_buf = tx;
  seq[0].rx_buf = NULL;
  seq[0].len = 3u;
  seq[0].keep_cs_active = true;
  seq[1].tx_buf = NULL;
  seq[1].rx_buf = rx;
  seq[1].len = 7u;
  seq[1].keep_cs_active = false;
  TEST_CHECK(os_spi_transfer_seq(h1, seq, 2u, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.tx_bytes == 12u);
  TEST_CHECK(st.rx_bytes == 17u);
  TEST_CHECK(st.transfers == 4u);
  TEST_CHECK(st.actual_hz == 8000000u);
  TEST_CHECK(st.error_count == 0u);

  /* Timeout increments error_count */
  g_mock_spi.stall_poll_transfer = true;
  TEST_CHECK(os_spi_transfer(h0, tx, rx, 2u, OS_DEADLINE_MS(15)).code == OS_TIMEOUT);
  g_mock_spi.stall_poll_transfer = false;
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.transfers == 4u);
  TEST_CHECK(st.error_count == 1u);

  /* Live busy observation + explicit abort (OS_CANCELLED does NOT bump error_count) */
  g_mock_spi.poll_enter_event = CreateEventA(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(g_mock_spi.poll_enter_event != NULL);
  g_mock_spi.stall_poll_transfer = true;
  memset(&busy_ctx, 0, sizeof(busy_ctx));
  busy_ctx.h = h0;
  th = CreateThread(NULL, 0u, spi_state_stalled_xfer_thread, &busy_ctx, 0u, NULL);
  TEST_CHECK(th != NULL);
  TEST_CHECK(WaitForSingleObject(g_mock_spi.poll_enter_event, 2000u) == WAIT_OBJECT_0);

  TEST_CHECK(os_spi_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.busy);

  TEST_CHECK(os_spi_abort(h0).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  CloseHandle(g_mock_spi.poll_enter_event);
  g_mock_spi.poll_enter_event = NULL;
  g_mock_spi.stall_poll_transfer = false;
  TEST_CHECK(busy_ctx.res.code == OS_CANCELLED);

  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(!st.busy);
  TEST_CHECK(st.error_count == 1u);

  /* Close h1 -> active_sessions drops to 1, stale h1 returns OS_NOT_FOUND */
  TEST_CHECK(os_spi_close(h1, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h1, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.active_sessions == 1u);

  /* Last close + fresh reopen resets counters cleanly */
  TEST_CHECK(os_spi_close(h0, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_NOT_FOUND);

  TEST_CHECK(os_spi_open_device(&bus_dev, &cfg0, &h0).code == OS_OK);
  TEST_CHECK(os_spi_get_state(h0, &st).code == OS_OK);
  TEST_CHECK(st.tx_bytes == 0u);
  TEST_CHECK(st.rx_bytes == 0u);
  TEST_CHECK(st.transfers == 0u);
  TEST_CHECK(st.error_count == 0u);
  TEST_CHECK(st.active_sessions == 1u);
  TEST_CHECK(!st.busy);

  TEST_CHECK(os_spi_close(h0, OS_DEADLINE_MS(200)).code == OS_OK);
  os_spi_family_reset();
  return 0;
}

/* =========================================================================
 * Wave 4A Regression Tests: [T-W4-SPI-1], [T-W4-SPI-2], concurrent cs_id,
 *                           poll_abort isolation, TLS fault injection
 * =========================================================================
 */

typedef struct w4_spi_hw
{
  os_spi_backend base;
  os_spi_bus    *bus;
  bool           hold_configure;
  bool           stall_poll;
  bool           fail_cfg_nodomain;
  bool           fail_cs_nodomain;
  bool           fail_poll_nodomain;
  bool           fail_irq_nodomain;
  bool           fail_irq_done_nodomain;
  bool           saw_poll_abort;
  uint32_t       shutdown_calls;
  uint32_t       abort_calls;
  HANDLE         entered_ev;
  HANDLE         release_ev;
} w4_spi_hw;

static os_result w4_spi_configure(os_spi_backend *base,
                                  const os_spi_slave_config *slave,
                                  uint32_t *out_actual_hz)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  if (hw->hold_configure)
    {
      if (hw->entered_ev != NULL)
        {
          SetEvent(hw->entered_ev);
        }
      if (hw->release_ev != NULL)
        {
          (void)WaitForSingleObject(hw->release_ev, 5000u);
        }
    }
  if (hw->fail_cfg_nodomain)
    {
      hw->fail_cfg_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0xA1u };
    }
  if (out_actual_hz != NULL)
    {
      *out_actual_hz = slave->max_hz;
    }
  return OS_RESULT_OK;
}

static os_result w4_spi_set_cs(os_spi_backend *base, uint32_t cs_id, bool active)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  (void)cs_id;
  if (active && hw->fail_cs_nodomain)
    {
      hw->fail_cs_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0xA2u };
    }
  return OS_RESULT_OK;
}

static os_result w4_spi_xfer_poll(os_spi_backend *base,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t len,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  (void)tx_buf;
  (void)deadline;
  if (hw->fail_poll_nodomain)
    {
      hw->fail_poll_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0xA3u };
    }
  if (__atomic_load_n(&hw->stall_poll, __ATOMIC_ACQUIRE))
    {
      if (hw->entered_ev != NULL)
        {
          SetEvent(hw->entered_ev);
        }
      while (WaitForSingleObject(hw->release_ev, 2u) == WAIT_TIMEOUT)
        {
          if (abort_flag != NULL &&
              __atomic_load_n(abort_flag, __ATOMIC_ACQUIRE))
            {
              __atomic_store_n(&hw->saw_poll_abort, true, __ATOMIC_RELEASE);
              return (os_result){ OS_CANCELLED, 0u, 0u, 0u };
            }
        }
    }
  if (rx_buf != NULL)
    {
      memset(rx_buf, 0x42u, len);
    }
  return OS_RESULT_OK;
}

static os_result w4_spi_xfer_irq(os_spi_backend *base,
                                 const uint8_t *tx_buf,
                                 uint8_t *rx_buf,
                                 uint32_t len)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  (void)tx_buf;
  if (hw->fail_irq_nodomain)
    {
      hw->fail_irq_nodomain = false;
      return (os_result){ OS_IO_ERROR, 0u, 0u, 0xA4u };
    }
  if (hw->fail_irq_done_nodomain)
    {
      hw->fail_irq_done_nodomain = false;
      os_spi_backend_transfer_done(hw->bus,
                                   (os_result){ OS_IO_ERROR, 0u, 0u, 0xA5u });
      return OS_RESULT_OK;
    }
  if (rx_buf != NULL)
    {
      memset(rx_buf, 0x24u, len);
    }
  os_spi_backend_transfer_done(hw->bus, OS_RESULT_OK);
  return OS_RESULT_OK;
}

static os_result w4_spi_xfer_dma(os_spi_backend *base,
                                 uintptr_t tx_dma_addr,
                                 bool tx_inc,
                                 uintptr_t rx_dma_addr,
                                 bool rx_inc,
                                 uint32_t len,
                                 bool is_last_chunk)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  (void)tx_dma_addr;
  (void)tx_inc;
  (void)rx_dma_addr;
  (void)rx_inc;
  (void)len;
  (void)is_last_chunk;
  os_spi_backend_transfer_done(hw->bus, OS_RESULT_OK);
  return OS_RESULT_OK;
}

static void w4_spi_abort(os_spi_backend *base)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  __atomic_fetch_add(&hw->abort_calls, 1u, __ATOMIC_RELAXED);
}

static os_result w4_spi_shutdown(os_spi_backend *base)
{
  w4_spi_hw *hw = OS_CONTAINER_OF(base, w4_spi_hw, base);
  __atomic_fetch_add(&hw->shutdown_calls, 1u, __ATOMIC_RELAXED);
  return OS_RESULT_OK;
}

static const os_spi_backend_ops g_w4_spi_ops =
{
  .configure = w4_spi_configure,
  .set_cs    = w4_spi_set_cs,
  .xfer_poll = w4_spi_xfer_poll,
  .xfer_irq  = w4_spi_xfer_irq,
  .xfer_dma  = w4_spi_xfer_dma,
  .abort     = w4_spi_abort,
  .shutdown  = w4_spi_shutdown
};

typedef struct w4_spi_open_ctx
{
  const os_device_desc *dev;
  os_spi_slave_config   cfg;
  HANDLE                go_ev;
  os_spi                h;
  os_result             res;
} w4_spi_open_ctx;

static DWORD WINAPI w4_spi_open_thread(LPVOID arg)
{
  w4_spi_open_ctx *ctx = (w4_spi_open_ctx *)arg;
  if (ctx->go_ev != NULL)
    {
      (void)WaitForSingleObject(ctx->go_ev, 2000u);
    }
  ctx->res = os_spi_open_device(ctx->dev, &ctx->cfg, &ctx->h);
  return 0u;
}

static DWORD WINAPI w4_spi_delayed_set_event(LPVOID arg)
{
  HANDLE ev = (HANDLE)arg;
  Sleep(10u);
  SetEvent(ev);
  return 0u;
}

typedef struct w4_spi_xfer_ctx
{
  os_spi    h;
  bool      inject_enomem;
  bool      inject_ecanceled;
  os_result res;
  uint32_t  worker_hits;
} w4_spi_xfer_ctx;

static DWORD WINAPI w4_spi_xfer_thread(LPVOID arg)
{
  w4_spi_xfer_ctx *ctx = (w4_spi_xfer_ctx *)arg;
  uint8_t tx[4] = { 1u, 2u, 3u, 4u };
  uint8_t rx[4] = { 0u };

  if (ctx->inject_enomem || ctx->inject_ecanceled)
    {
      host_fault_inject_reset();
      if (ctx->inject_enomem)
        {
          host_fault_inject_sem_init_err(-ENOMEM, 1u);
        }
      else
        {
          host_fault_inject_sem_wait_err(-ECANCELED, 1u);
        }
    }

  ctx->res = os_spi_transfer(ctx->h, tx, rx, sizeof(tx), OS_DEADLINE_MS(1000));

  if (ctx->inject_enomem)
    {
      ctx->worker_hits = host_fault_inject_sem_init_hits();
      host_fault_inject_reset();
    }
  else if (ctx->inject_ecanceled)
    {
      ctx->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return 0u;
}

typedef struct w4_spi_close_ctx
{
  os_spi    h;
  HANDLE    go_ev;
  os_result res;
} w4_spi_close_ctx;

static DWORD WINAPI w4_spi_close_thread(LPVOID arg)
{
  w4_spi_close_ctx *ctx = (w4_spi_close_ctx *)arg;
  if (ctx->go_ev != NULL)
    {
      (void)WaitForSingleObject(ctx->go_ev, 2000u);
    }
  ctx->res = os_spi_close(ctx->h, OS_DEADLINE_MS(500));
  return 0u;
}

/* [T-W4-SPI-1] first_open blocked in configure() vs os_spi_family_reset():
 * must roll back hardware (shutdown + clock disable) and NEVER return OS_OK.
 */
static int test_spi_first_open_reset_rollback_and_reregister(void)
{
  static os_spi_dev sdev;
  static os_spi_family_config_t fcfg;
  static os_device_desc dev;
  static w4_spi_hw hw;
  struct mock_clk_cfg clk_cfg = { 1u };
  os_resource res_list[1];
  w4_spi_open_ctx octx;
  HANDLE th_open;
  HANDLE th_rel;
  os_spi h = OS_SPI_INVALID;
  const os_spi_slave_config scfg =
  {
    .cs_id = 1u,
    .max_hz = 1000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 8u,
    .lsb_first = false
  };

  os_spi_family_reset();
  memset(&sdev, 0, sizeof(sdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));
  memset(res_list, 0, sizeof(res_list));
  g_bus_clk_enables = 0u;
  g_bus_clk_disables = 0u;

  res_list[0].kind = OS_RESOURCE_CLOCK;
  res_list[0].provider = &g_mock_clk_prov.base;
  res_list[0].config = (const uint8_t *)&clk_cfg;
  res_list[0].config_size = sizeof(clk_cfg);

  fcfg.max_hz = 10000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

  dev.name = "spi_w4_rollback";
  dev.family = OS_FAMILY_SPI;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&sdev;
  dev.family_config = (uint8_t *)&fcfg;
  dev.resources = res_list;
  dev.resource_count = 1u;

  hw.base.ops = &g_w4_spi_ops;
  hw.hold_configure = true;
  hw.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hw.entered_ev != NULL && hw.release_ev != NULL);

  hw.bus = test_spi_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);

  memset(&octx, 0, sizeof(octx));
  octx.dev = &dev;
  octx.cfg = scfg;
  th_open = CreateThread(NULL, 0u, w4_spi_open_thread, &octx, 0u, NULL);
  TEST_CHECK(th_open != NULL);
  TEST_CHECK(WaitForSingleObject(hw.entered_ev, 2000u) == WAIT_OBJECT_0);

  th_rel = CreateThread(NULL, 0u, w4_spi_delayed_set_event, hw.release_ev, 0u, NULL);
  TEST_CHECK(th_rel != NULL);
  os_spi_family_reset();

  TEST_CHECK(WaitForSingleObject(th_rel, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_open, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_rel);
  CloseHandle(th_open);

  TEST_CHECK(octx.res.code == OS_UNAVAILABLE);
  TEST_CHECK(octx.h.v == 0u);
  TEST_CHECK(hw.shutdown_calls == 1u);
  TEST_CHECK(g_bus_clk_enables == 1u && g_bus_clk_disables == 1u);

  /* Re-register without zeroing sdev; verify busy rejection while open */
  hw.hold_configure = false;
  hw.bus = test_spi_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);
  TEST_CHECK(test_spi_reg(&dev, &hw.base) == hw.bus);
  TEST_CHECK(os_spi_open_device(&dev, &scfg, &h).code == OS_OK);
  TEST_CHECK(test_spi_reg(&dev, &hw.base) == NULL);
  TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(test_spi_reg(&dev, &hw.base) == hw.bus);

  os_spi_family_reset();
  CloseHandle(hw.entered_ev);
  CloseHandle(hw.release_ev);
  return 0;
}

/* [W4A] Concurrent same-cs_id open race (can_open_locked) + duplicate close */
static int test_spi_concurrent_cs_id_open_and_dup_close(void)
{
  static os_spi_dev sdev;
  static os_spi_family_config_t fcfg;
  static os_device_desc dev;
  static w4_spi_hw hw;
  uint32_t round;

  os_spi_family_reset();
  memset(&sdev, 0, sizeof(sdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.max_hz = 10000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
  dev.name = "spi_w4_cs";
  dev.family = OS_FAMILY_SPI;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&sdev;
  dev.family_config = (uint8_t *)&fcfg;
  hw.base.ops = &g_w4_spi_ops;
  hw.bus = test_spi_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);

  for (round = 0u; round < 16u; round++)
    {
      w4_spi_open_ctx octx[4];
      HANDLE th[4];
      HANDLE go_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
      os_spi winner = OS_SPI_INVALID;
      uint32_t ok_cnt = 0u;
      uint32_t busy_cnt = 0u;
      uint32_t i;

      TEST_CHECK(go_ev != NULL);
      for (i = 0u; i < 4u; i++)
        {
          memset(&octx[i], 0, sizeof(octx[i]));
          octx[i].dev = &dev;
          octx[i].cfg.cs_id = 7u;
          octx[i].cfg.max_hz = 1000000u;
          octx[i].cfg.mode = OS_SPI_MODE_0;
          octx[i].cfg.bits_per_word = 8u;
          octx[i].go_ev = go_ev;
          th[i] = CreateThread(NULL, 0u, w4_spi_open_thread, &octx[i], 0u, NULL);
          TEST_CHECK(th[i] != NULL);
        }

      SetEvent(go_ev);
      for (i = 0u; i < 4u; i++)
        {
          TEST_CHECK(WaitForSingleObject(th[i], 2000u) == WAIT_OBJECT_0);
          CloseHandle(th[i]);
          if (octx[i].res.code == OS_OK)
            {
              ok_cnt++;
              winner = octx[i].h;
            }
          else if (octx[i].res.code == OS_BUSY)
            {
              busy_cnt++;
            }
        }
      CloseHandle(go_ev);
      TEST_CHECK(ok_cnt == 1u && busy_cnt == 3u && winner.v != 0u);

      /* Concurrent duplicate os_spi_close -> 1 OS_OK + 1 OS_NOT_FOUND */
      {
        w4_spi_close_ctx cctx[2];
        HANDLE cth[2];
        HANDLE cgo = CreateEventW(NULL, TRUE, FALSE, NULL);
        uint32_t c_ok = 0u;
        uint32_t c_nf = 0u;

        TEST_CHECK(cgo != NULL);
        for (i = 0u; i < 2u; i++)
          {
            cctx[i].h = winner;
            cctx[i].go_ev = cgo;
            cth[i] = CreateThread(NULL, 0u, w4_spi_close_thread, &cctx[i], 0u, NULL);
            TEST_CHECK(cth[i] != NULL);
          }
        SetEvent(cgo);
        for (i = 0u; i < 2u; i++)
          {
            TEST_CHECK(WaitForSingleObject(cth[i], 2000u) == WAIT_OBJECT_0);
            CloseHandle(cth[i]);
            if (cctx[i].res.code == OS_OK)
              {
                c_ok++;
              }
            else if (cctx[i].res.code == OS_NOT_FOUND)
              {
                c_nf++;
              }
          }
        CloseHandle(cgo);
        TEST_CHECK(c_ok == 1u && c_nf == 1u);
      }
    }

  os_spi_family_reset();
  return 0;
}

/* [T-W4-SPI-2] poll_abort cross-session isolation, zero spurious xfer_done_sem
 * token on poll abort, OS_DOMAIN_SPI normalization, and worker TLS fault inject.
 */
static int test_spi_poll_abort_isolation_no_spurious_sem_and_domain_norm(void)
{
  static os_spi_dev sdev;
  static os_spi_family_config_t fcfg;
  static os_device_desc dev;
  static w4_spi_hw hw;
  os_typed_shared_bus *shared;
  os_spi h_a = OS_SPI_INVALID;
  os_spi h_b = OS_SPI_INVALID;
  const os_spi_slave_config cfg_a = { 1u, 1000000u, OS_SPI_MODE_0, 8u, false };
  const os_spi_slave_config cfg_b = { 2u, 1000000u, OS_SPI_MODE_0, 8u, false };
  w4_spi_xfer_ctx wa;
  w4_spi_xfer_ctx wf;
  HANDLE th_a;
  HANDLE th_f;
  uint8_t tx[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
  uint8_t rx[4] = { 0u };
  os_result res;

  os_spi_family_reset();
  memset(&sdev, 0, sizeof(sdev));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&dev, 0, sizeof(dev));
  memset(&hw, 0, sizeof(hw));

  fcfg.max_hz = 10000000u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;
  dev.name = "spi_w4_poll";
  dev.family = OS_FAMILY_SPI;
  dev.state = OS_DEVICE_STATE_READY;
  dev.runtime = (uint8_t *)&sdev;
  dev.family_config = (uint8_t *)&fcfg;
  hw.base.ops = &g_w4_spi_ops;
  hw.entered_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  hw.release_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
  TEST_CHECK(hw.entered_ev != NULL && hw.release_ev != NULL);

  hw.bus = test_spi_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);
  shared = (os_typed_shared_bus *)(uintptr_t)hw.bus->sync_storage;

  /* domain == 0 normalization on configure() */
  hw.fail_cfg_nodomain = true;
  res = os_spi_open_device(&dev, &cfg_a, &h_a);
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
             res.detail == 0xA1u);

  TEST_CHECK(os_spi_open_device(&dev, &cfg_a, &h_a).code == OS_OK);
  TEST_CHECK(os_spi_open_device(&dev, &cfg_b, &h_b).code == OS_OK);

  /* Start stalled poll transfer on h_a */
  __atomic_store_n(&hw.stall_poll, true, __ATOMIC_RELEASE);
  memset(&wa, 0, sizeof(wa));
  wa.h = h_a;
  th_a = CreateThread(NULL, 0u, w4_spi_xfer_thread, &wa, 0u, NULL);
  TEST_CHECK(th_a != NULL);
  TEST_CHECK(WaitForSingleObject(hw.entered_ev, 2000u) == WAIT_OBJECT_0);

  /* Abort OTHER session h_b: must NOT abort h_a's poll_abort or post sem */
  TEST_CHECK(os_spi_abort(h_b).code == OS_OK);
  Sleep(15u);
  TEST_CHECK(WaitForSingleObject(th_a, 0u) == WAIT_TIMEOUT);
  TEST_CHECK(!__atomic_load_n(&hw.saw_poll_abort, __ATOMIC_ACQUIRE));
  TEST_CHECK(nxsem_trywait(&shared->xfer_done_sem) != 0);

  /* TLS fault injection inside real blocked worker on contended h_b */
  memset(&wf, 0, sizeof(wf));
  wf.h = h_b;
  wf.inject_enomem = true;
  th_f = CreateThread(NULL, 0u, w4_spi_xfer_thread, &wf, 0u, NULL);
  TEST_CHECK(th_f != NULL);
  TEST_CHECK(WaitForSingleObject(th_f, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_f);
  TEST_CHECK(wf.worker_hits > 0u);
  TEST_CHECK(wf.res.code == OS_NO_MEMORY && wf.res.domain == OS_DOMAIN_SPI);

  memset(&wf, 0, sizeof(wf));
  wf.h = h_b;
  wf.inject_ecanceled = true;
  th_f = CreateThread(NULL, 0u, w4_spi_xfer_thread, &wf, 0u, NULL);
  TEST_CHECK(th_f != NULL);
  TEST_CHECK(WaitForSingleObject(th_f, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_f);
  TEST_CHECK(wf.worker_hits > 0u);
  TEST_CHECK(wf.res.code == OS_IO_ERROR && wf.res.domain == OS_DOMAIN_SPI);

  /* Abort owner h_a: sets poll_abort, MUST NOT leave stale xfer_done_sem token */
  TEST_CHECK(os_spi_abort(h_a).code == OS_OK);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_a);
  TEST_CHECK(__atomic_load_n(&hw.saw_poll_abort, __ATOMIC_ACQUIRE));
  TEST_CHECK(wa.res.code == OS_CANCELLED && wa.res.domain == OS_DOMAIN_SPI);
  TEST_CHECK(nxsem_trywait(&shared->xfer_done_sem) != 0);

  /* domain == 0 normalization on set_cs and xfer_poll */
  __atomic_store_n(&hw.stall_poll, false, __ATOMIC_RELEASE);
  hw.fail_cs_nodomain = true;
  res = os_spi_transfer(h_a, tx, rx, sizeof(tx), OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
             res.detail == 0xA2u);

  hw.fail_poll_nodomain = true;
  res = os_spi_transfer(h_a, tx, rx, sizeof(tx), OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
             res.detail == 0xA3u);

  TEST_CHECK(os_spi_close(h_a, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(os_spi_close(h_b, OS_DEADLINE_MS(200)).code == OS_OK);
  os_spi_family_reset();

  /* IRQ mode normalization (launch error & async transfer_done error) */
  memset(&sdev, 0, sizeof(sdev));
  fcfg.dma.tx_mode = OS_TRANSPORT_IRQ;
  fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  hw.bus = test_spi_reg(&dev, &hw.base);
  TEST_CHECK(hw.bus != NULL);
  TEST_CHECK(os_spi_open_device(&dev, &cfg_a, &h_a).code == OS_OK);

  hw.fail_irq_nodomain = true;
  res = os_spi_transfer(h_a, tx, rx, sizeof(tx), OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
             res.detail == 0xA4u);

  hw.fail_irq_done_nodomain = true;
  res = os_spi_transfer(h_a, tx, rx, sizeof(tx), OS_DEADLINE_MS(100));
  TEST_CHECK(res.code == OS_IO_ERROR && res.domain == OS_DOMAIN_SPI &&
             res.detail == 0xA5u);

  TEST_CHECK(os_spi_close(h_a, OS_DEADLINE_MS(200)).code == OS_OK);
  os_spi_family_reset();
  CloseHandle(hw.entered_ev);
  CloseHandle(hw.release_ev);
  return 0;
}

typedef struct v3_spi_q_hw
{
  os_spi_backend base;
  os_result      cfg_res;
  os_result      xfer_res;
  os_result      shutdown_res;
  uint32_t       cfg_calls;
  uint32_t       shutdown_calls;
} v3_spi_q_hw;

static os_result v3_spi_cfg(os_spi_backend *hw, const os_spi_slave_config *s,
                            uint32_t *actual_hz)
{
  v3_spi_q_hw *q = OS_CONTAINER_OF(hw, v3_spi_q_hw, base);
  if (actual_hz != NULL)
    {
      *actual_hz = s->max_hz;
    }
  q->cfg_calls++;
  return q->cfg_res;
}

static os_result v3_spi_xfer_poll(os_spi_backend *hw, const uint8_t *tx,
                                  uint8_t *rx, uint32_t len,
                                  os_deadline deadline,
                                  const volatile bool *abort_flag)
{
  v3_spi_q_hw *q = OS_CONTAINER_OF(hw, v3_spi_q_hw, base);
  (void)tx;
  (void)rx;
  (void)len;
  (void)deadline;
  (void)abort_flag;
  return q->xfer_res;
}

static os_result v3_spi_shutdown(os_spi_backend *hw)
{
  v3_spi_q_hw *q = OS_CONTAINER_OF(hw, v3_spi_q_hw, base);
  q->shutdown_calls++;
  return q->shutdown_res;
}

static int test_v3_spi_rt13_and_shutdown_quarantine(void)
{
  static const os_spi_backend_ops k_ops =
  {
    .configure = v3_spi_cfg,
    .set_cs    = NULL,
    .xfer_poll = v3_spi_xfer_poll,
    .shutdown  = v3_spi_shutdown
  };
  static os_spi_dev dev_store;
  v3_spi_q_hw hw;
  os_spi_family_config_t fcfg;
  os_device_desc desc;
  os_spi_slave_config slv_cs = { .cs_id = 1u, .max_hz = 1000000u, .bits_per_word = 8u };
  os_spi_slave_config slv16  = { .cs_id = OS_SPI_CS_NONE, .max_hz = 1000000u, .bits_per_word = 16u };
  os_spi h = OS_SPI_INVALID;
  uint8_t buf[4] = { 1u, 2u, 3u, 4u };

  os_spi_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&hw, 0, sizeof(hw));
  memset(&fcfg, 0, sizeof(fcfg));
  memset(&desc, 0, sizeof(desc));

  hw.base.ops = &k_ops;
  hw.cfg_res = OS_RESULT_OK;
  hw.xfer_res = OS_RESULT_OK;
  hw.shutdown_res = (os_result){ OS_BUSY, OS_DOMAIN_SPI, 0u, 0u };
  fcfg.max_hz = 10000000u;
  fcfg.max_sessions = 2u;
  fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg.dma.rx_mode = OS_TRANSPORT_POLL;

  desc.name = "v3_spi_q";
  desc.family = OS_FAMILY_SPI;
  desc.state = OS_DEVICE_STATE_READY;
  desc.family_config = (uint8_t *)&fcfg;
  desc.runtime = (uint8_t *)&dev_store;

  TEST_CHECK(os_spi_register_device(&desc, &hw.base).code == OS_OK);
  /* cs_id != OS_SPI_CS_NONE rejected when ops->set_cs == NULL */
  TEST_CHECK(os_spi_open_device(&desc, &slv_cs, &h).code == OS_UNSUPPORTED);
  TEST_CHECK(os_spi_open_device(&desc, &slv16, &h).code == OS_OK);
  /* Odd length rejected for 16-bit frame width */
  TEST_CHECK(os_spi_send(h, buf, 3u, OS_DEADLINE_MS(50)).code ==
             OS_INVALID_ARGUMENT);
  /* Transfer error clears has_applied_slave so next transfer re-configures */
  TEST_CHECK(os_spi_send(h, buf, 2u, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(hw.cfg_calls == 1u);
  hw.xfer_res = (os_result){ OS_IO_ERROR, OS_DOMAIN_SPI, 0u, 0u };
  TEST_CHECK(os_spi_send(h, buf, 2u, OS_DEADLINE_MS(50)).code == OS_IO_ERROR);
  hw.xfer_res = OS_RESULT_OK;
  TEST_CHECK(os_spi_send(h, buf, 2u, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(hw.cfg_calls == 2u);
  /* Last close with shutdown() == OS_BUSY latches sticky hw_shutdown_busy */
  TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(os_spi_open_device(&desc, &slv16, &h).code == OS_BUSY);
  TEST_CHECK(os_spi_register_device(&desc, &hw.base).code == OS_BUSY);
  TEST_CHECK(hw.base.owner == &dev_store.bus);
  /* Reset retry once shutdown() returns OS_OK clears quarantine and owner */
  hw.shutdown_res = OS_RESULT_OK;
  os_spi_family_reset();
  TEST_CHECK(hw.base.owner == NULL);
  TEST_CHECK(os_spi_register_device(&desc, &hw.base).code == OS_OK);
  os_spi_family_reset();
  TEST_CHECK(hw.base.owner == NULL);
  return 0;
}

typedef struct spi_clamp_hw
{
  os_spi_backend base;
  os_spi_bus    *bus;
  uint32_t       cfg_calls;
  uint32_t       last_cfg_hz;
  uint32_t       clamp_violations;
} spi_clamp_hw;

static os_result spi_clamp_cfg(os_spi_backend *hw,
                               const os_spi_slave_config *s,
                               uint32_t *actual_hz)
{
  spi_clamp_hw *ch = OS_CONTAINER_OF(hw, spi_clamp_hw, base);
  uint32_t live_bus_max = ch->bus->config.max_hz;

  if (s->max_hz == 0u || s->max_hz > live_bus_max)
    {
      __atomic_fetch_add(&ch->clamp_violations, 1u, __ATOMIC_RELAXED);
    }

  ch->last_cfg_hz = s->max_hz;
  ch->cfg_calls++;
  if (actual_hz != NULL)
    {
      *actual_hz = s->max_hz;
    }
  return OS_RESULT_OK;
}

static os_result spi_clamp_xfer_poll(os_spi_backend *hw, const uint8_t *tx,
                                     uint8_t *rx, uint32_t len,
                                     os_deadline deadline,
                                     const volatile bool *abort_flag)
{
  (void)hw;
  (void)tx;
  (void)rx;
  (void)len;
  (void)deadline;
  (void)abort_flag;
  return OS_RESULT_OK;
}

static os_result spi_clamp_shutdown(os_spi_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

typedef struct spi_rereg_race_ctx
{
  const os_device_desc *desc_hi;
  const os_device_desc *desc_lo;
  os_spi_backend       *hw;
  volatile bool         stop;
} spi_rereg_race_ctx;

static DWORD WINAPI spi_rereg_race_thread(LPVOID arg)
{
  spi_rereg_race_ctx *ctx = (spi_rereg_race_ctx *)arg;
  uint32_t iter = 0u;

  while (!__atomic_load_n(&ctx->stop, __ATOMIC_ACQUIRE))
    {
      const os_device_desc *d = (iter & 1u) != 0u ? ctx->desc_lo : ctx->desc_hi;
      (void)os_spi_register_device(d, ctx->hw);
      iter++;
      if ((iter & 31u) == 0u)
        {
          SwitchToThread();
        }
    }

  return 0u;
}

static int test_spi_live_rereg_max_hz_clamp_no_toctou(void)
{
  static const os_spi_backend_ops k_ops =
  {
    .configure = spi_clamp_cfg,
    .set_cs    = NULL,
    .xfer_poll = spi_clamp_xfer_poll,
    .shutdown  = spi_clamp_shutdown
  };
  static os_spi_dev dev_store;
  spi_clamp_hw hw;
  os_spi_family_config_t fcfg_hi;
  os_spi_family_config_t fcfg_lo;
  os_device_desc desc_hi;
  os_device_desc desc_lo;
  os_spi_slave_config slv =
  {
    .cs_id = OS_SPI_CS_NONE,
    .max_hz = 15000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 0u,
    .lsb_first = false
  };
  os_spi_slave_config slv_hi =
  {
    .cs_id = OS_SPI_CS_NONE,
    .max_hz = 20000000u,
    .mode = OS_SPI_MODE_0,
    .bits_per_word = 8u,
    .lsb_first = false
  };
  os_spi h = OS_SPI_INVALID;
  os_spi_info info;
  os_spi_state st;
  uint8_t buf[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
  spi_rereg_race_ctx rctx;
  HANDLE th;
  uint32_t i;

  os_spi_family_reset();
  memset(&dev_store, 0, sizeof(dev_store));
  memset(&hw, 0, sizeof(hw));
  memset(&fcfg_hi, 0, sizeof(fcfg_hi));
  memset(&fcfg_lo, 0, sizeof(fcfg_lo));
  memset(&desc_hi, 0, sizeof(desc_hi));
  memset(&desc_lo, 0, sizeof(desc_lo));

  hw.base.ops = &k_ops;
  hw.bus = &dev_store.bus;

  fcfg_hi.max_hz = 20000000u;
  fcfg_hi.max_sessions = 4u;
  fcfg_hi.dma.tx_mode = OS_TRANSPORT_POLL;
  fcfg_hi.dma.rx_mode = OS_TRANSPORT_POLL;

  fcfg_lo = fcfg_hi;
  fcfg_lo.max_hz = 5000000u;

  desc_hi.name = "spi_clamp_bus";
  desc_hi.family = OS_FAMILY_SPI;
  desc_hi.state = OS_DEVICE_STATE_READY;
  desc_hi.family_config = (uint8_t *)&fcfg_hi;
  desc_hi.runtime = (uint8_t *)&dev_store;

  desc_lo = desc_hi;
  desc_lo.family_config = (uint8_t *)&fcfg_lo;

  /* 1. Initial registration at 20 MHz: 15 MHz slave runs unclamped */
  TEST_CHECK(os_spi_register_device(&desc_hi, &hw.base).code == OS_OK);
  TEST_CHECK(os_spi_open_device(&desc_hi, &slv, &h).code == OS_OK);
  TEST_CHECK(hw.cfg_calls == 1u && hw.last_cfg_hz == 15000000u);
  TEST_CHECK(os_spi_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.bus_max_hz == 20000000u && info.max_hz == 15000000u &&
             info.bits_per_word == 8u);
  TEST_CHECK(os_spi_send(h, buf, sizeof(buf), OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(hw.cfg_calls == 1u);
  TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(50)).code == OS_OK);

  /* 2. Live bus re-registration lowers max_hz to 5 MHz:
   *    open + get_info + transfer all clamp cleanly against live 5 MHz.
   */
  TEST_CHECK(os_spi_register_device(&desc_lo, &hw.base).code == OS_OK);
  TEST_CHECK(os_spi_open_device(&desc_lo, &slv, &h).code == OS_OK);
  TEST_CHECK(hw.cfg_calls == 2u && hw.last_cfg_hz == 5000000u);
  TEST_CHECK(os_spi_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.bus_max_hz == 5000000u && info.max_hz == 5000000u);
  TEST_CHECK(os_spi_send(h, buf, sizeof(buf), OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(hw.cfg_calls == 2u);
  TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(__atomic_load_n(&hw.clamp_violations, __ATOMIC_RELAXED) == 0u);

  /* 3. Concurrent open/get_info/transfer/close vs live bus re-registration
   *    toggling 20 MHz <-> 5 MHz: zero pre-open TOCTOU clamp violations!
   */
  memset(&rctx, 0, sizeof(rctx));
  rctx.desc_hi = &desc_hi;
  rctx.desc_lo = &desc_lo;
  rctx.hw = &hw.base;
  rctx.stop = false;

  th = CreateThread(NULL, 0u, spi_rereg_race_thread, &rctx, 0u, NULL);
  TEST_CHECK(th != NULL);

  for (i = 0u; i < 200u; i++)
    {
      TEST_CHECK(os_spi_open_device(&desc_hi, &slv_hi, &h).code == OS_OK);
      TEST_CHECK(os_spi_get_info(h, &info).code == OS_OK);
      TEST_CHECK(info.bus_max_hz == 20000000u || info.bus_max_hz == 5000000u);
      TEST_CHECK(info.max_hz == info.bus_max_hz);
      TEST_CHECK(os_spi_get_state(h, &st).code == OS_OK);
      TEST_CHECK(st.actual_hz == info.bus_max_hz);
      TEST_CHECK(os_spi_send(h, buf, sizeof(buf), OS_DEADLINE_MS(100)).code ==
                 OS_OK);
      TEST_CHECK(os_spi_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
    }

  __atomic_store_n(&rctx.stop, true, __ATOMIC_RELEASE);
  TEST_CHECK(WaitForSingleObject(th, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th);
  TEST_CHECK(__atomic_load_n(&hw.clamp_violations, __ATOMIC_RELAXED) == 0u);

  os_spi_family_reset();
  return 0;
}

int main(void)
{
  if (test_spi_multi_slave_arbitration_and_abort() != 0)
    {
      return 1;
    }

  if (test_w25qxx_mtd_and_two_board_storage_alias() != 0)
    {
      return 1;
    }

  if (test_spi_dma_ioc_split_ops_and_canaries() != 0)
    {
      return 1;
    }

  if (test_spi_poll_tier_and_dma_micro_fastpath() != 0)
    {
      return 1;
    }

  if (test_spi_dma_isr_bounced_and_abort() != 0)
    {
      return 1;
    }

  if (test_spi_unlimited_16_slaves_stress() != 0)
    {
      return 1;
    }

  if (test_spi_get_state() != 0)
    {
      return 1;
    }

  if (test_spi_first_open_reset_rollback_and_reregister() != 0)
    {
      return 1;
    }

  if (test_spi_concurrent_cs_id_open_and_dup_close() != 0)
    {
      return 1;
    }

  if (test_spi_poll_abort_isolation_no_spurious_sem_and_domain_norm() != 0)
    {
      return 1;
    }

  if (test_v3_spi_rt13_and_shutdown_quarantine() != 0)
    {
      return 1;
    }

  if (test_spi_live_rereg_max_hz_clamp_no_toctou() != 0)
    {
      return 1;
    }

  printf("typed_spi_family: ALL TESTS PASSED\n");
  return 0;
}
