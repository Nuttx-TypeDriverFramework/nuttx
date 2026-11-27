#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/spi_storage.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/types.h>
#include <w25qxx/w25qxx.h>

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
  bool hold_next_transfer;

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

static os_result mock_spi_transfer_start(os_spi_backend *b,
                                         const uint8_t *tx_buf,
                                         uint8_t *rx_buf,
                                         uint32_t len)
{
  mock_spi_hw *hw = OS_CONTAINER_OF(b, mock_spi_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  bool hold = hw->hold_next_transfer;
  uint32_t cs = hw->active_cs;
  uint32_t i;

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

      if (rx_buf != NULL)
        {
          rx_buf[i] = miso;
        }
    }

  spin_unlock_irqrestore(&hw->lock, flags);
  os_spi_backend_transfer_done(hw->bus, OS_RESULT_OK);
  return OS_RESULT_OK;
}

static void mock_spi_transfer_stop(os_spi_backend *b)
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
  .configure      = mock_spi_configure,
  .set_cs         = mock_spi_set_cs,
  .transfer_start = mock_spi_transfer_start,
  .transfer_stop  = mock_spi_transfer_stop,
  .shutdown       = mock_spi_shutdown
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
  g_mock_spi.bus = os_spi_backend_register(dev, &g_mock_spi.base);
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
  os_spi_family_config_t fam_cfg = { 20000000u, 4u, false };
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

static void fb_prop_u64(fdt_buf *fb, const char *name, uint64_t v)
{
  uint32_t noff = fb_str_off(fb, name);
  fb_w32(fb, FDT_PROP);
  fb_w32(fb, 8u);
  fb_w32(fb, noff);
  fb_w32(fb, (uint32_t)(v >> 32));
  fb_w32(fb, (uint32_t)(v & 0xFFFFFFFFu));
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

static uint32_t wrap_two_stage(const fdt_buf *fb,
                               const uint8_t fp[OS_DTB_FINGERPRINT_BYTES],
                               uint8_t *out,
                               size_t out_cap)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + (uint32_t)fb->slen;
  uint32_t fdt_size = strings_off + (uint32_t)fb->str_len;
  uint32_t total = OS_DTB_EARLY_HEADER_SIZE + fdt_size;

  if (total > out_cap)
    {
      return 0u;
    }

  memset(out, 0, total);
  write_le32(out + 0x00u, OS_DTB_EARLY_MAGIC);
  write_le32(out + 0x04u, OS_DTB_FORMAT_VERSION);
  write_le32(out + 0x08u, OS_DTB_EARLY_HEADER_SIZE);
  write_le32(out + 0x0Cu, total);
  write_le32(out + 0x10u, 0u);
  write_le32(out + 0x14u, OS_DTB_EARLY_HEADER_SIZE);
  write_le32(out + 0x18u, fdt_size);
  write_le32(out + 0x1Cu, 0u);
  memcpy(out + 0x20u, fp, OS_DTB_FINGERPRINT_BYTES);

  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x00u, FDT_MAGIC);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x04u, fdt_size);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x08u, struct_off);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x0Cu, strings_off);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x10u, rsv_off);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x14u, 17u);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x18u, 16u);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x1Cu, 0u);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x20u, (uint32_t)fb->str_len);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x24u, (uint32_t)fb->slen);
  memcpy(out + OS_DTB_EARLY_HEADER_SIZE + struct_off, fb->sblk, fb->slen);
  memcpy(out + OS_DTB_EARLY_HEADER_SIZE + strings_off, fb->str, fb->str_len);

  write_le32(out + 0x10u, crc32_ieee(out, total));
  return total;
}

static const os_dtb_field_desc g_clk_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_clk_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_spi_hw_fields[] =
{
  { "id", OS_DTB_FIELD_U32, offsetof(struct mock_spi_drv_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_spi_fam_fields[] =
{
  { "max_hz", OS_DTB_FIELD_U32, offsetof(os_spi_family_config_t, max_hz), sizeof(uint32_t), NULL, 0u, 0u, 0u },
  { "max_sessions", OS_DTB_FIELD_U32, offsetof(os_spi_family_config_t, max_sessions), sizeof(uint32_t), NULL, 0u, 0u, 0u },
  { "use_dma", OS_DTB_FIELD_BOOL, offsetof(os_spi_family_config_t, use_dma), sizeof(bool), NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_mtd_fam_fields[] =
{
  { "flags", OS_DTB_FIELD_U32, offsetof(os_mtd_family_config_t, flags), sizeof(uint32_t), NULL, 0u, 0u, 0u }
};

static const os_dtb_field_desc g_w25qxx_hw_fields[] =
{
  { "cs_id", OS_DTB_FIELD_U32, offsetof(struct w25qxx_driver_config, cs_id), sizeof(uint32_t), NULL, 0u, 0u, 0u },
  { "max_hz", OS_DTB_FIELD_U32, offsetof(struct w25qxx_driver_config, max_hz), sizeof(uint32_t), NULL, 0u, 0u, 0u },
  { "spi_mode", OS_DTB_FIELD_U8, offsetof(struct w25qxx_driver_config, spi_mode), sizeof(uint8_t), NULL, 0u, 0u, 0u },
  { "cs_active_low", OS_DTB_FIELD_BOOL, offsetof(struct w25qxx_driver_config, cs_active_low), sizeof(bool), NULL, 0u, 0u, 0u },
  { "capacity_bytes", OS_DTB_FIELD_U32, offsetof(struct w25qxx_driver_config, capacity_bytes), sizeof(uint32_t), NULL, 0u, 0u, 0u }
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
  memset(&fb, 0, sizeof(fb));

  fb_begin(&fb, "");
  fb_prop_str(&fb, "board", with_spi_flash ? "board-b" : "board-a");
  fb_prop_u64(&fb, "system-clock-hz", UINT64_C(550000000));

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
      fb_prop_u32(&fb, "use_dma", 0u);
      fb_end(&fb);
      fb_begin(&fb, "hw-config");
      fb_prop_u32(&fb, "id", 4u);
      fb_end(&fb);
      fb_end(&fb);
    }
  fb_end(&fb);

  fb_end(&fb);
  fb_w32(&fb, FDT_END);
  return wrap_two_stage(&fb, k_spi_test_fp, out, cap);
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
    { "storage", OS_FAMILY_MTD, true, NULL }
  };
  os_family_entry families[2] =
  {
    {
      .family = OS_FAMILY_SPI,
      .family_config_size = sizeof(os_spi_family_config_t),
      .family_config_align = _Alignof(os_spi_family_config_t),
      .family_fields = g_spi_fam_fields,
      .family_field_count = 3u,
      .dev_pool = (uint8_t *)spi_devs,
      .dev_stride = sizeof(os_spi_dev),
      .dev_capacity = 1u
    },
    {
      .family = OS_FAMILY_MTD,
      .family_config_size = sizeof(os_mtd_family_config_t),
      .family_config_align = _Alignof(os_mtd_family_config_t),
      .family_fields = g_mtd_fam_fields,
      .family_field_count = 1u,
      .dev_pool = (uint8_t *)mtd_devs,
      .dev_stride = sizeof(os_mtd_dev),
      .dev_capacity = 1u
    }
  };
  const os_driver_entry drivers[2] =
  {
    { "st,stm32h7-spi", &g_mock_spi_driver, g_spi_hw_fields, 1u },
    { "winbond,w25qxx", &w25qxx_driver, g_w25qxx_hw_fields, 5u }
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
  TEST_CHECK(dtb_a_len > OS_DTB_EARLY_HEADER_SIZE);
  TEST_CHECK(dtb_b_len > OS_DTB_EARLY_HEADER_SIZE);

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

  printf("typed_spi_family: ALL TESTS PASSED\n");
  return 0;
}
